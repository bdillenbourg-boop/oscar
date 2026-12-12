// ─────────────────────────────────────────────────────────────────────────────
//  OSCAR · réseau de la maison : Wi-Fi, page de réglages, lecture des appareils
//  Shelly par l'API cloud v2, têtes thermostatiques par leur passerelle locale,
//  commandes locales avec repli sur le cloud. Repris du compagnon d'Ophélie.
//
//  Tout tourne dans une tâche sur le cœur 0 (avec le Bluetooth) : la boucle des
//  servos et l'affichage, sur le cœur 1, ne sont jamais bloqués.
//
//  Secrets : le mot de passe Wi-Fi et la clé cloud sont saisis dans la page de
//  réglages et gardés dans la mémoire de la carte. La page ne les renvoie
//  jamais, et ils n'apparaissent ni dans les journaux ni dans les messages BLE.
// ─────────────────────────────────────────────────────────────────────────────
#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include "config.h"
#include "appareils.h"

namespace reseau {

using namespace maison;

// ── État partagé (protégé par verrou()) ──
Mesure mesures[NB_APPAREILS];
uint32_t changeMs[NB_APPAREILS];          // dernier changement significatif (pour le téléphone)
uint32_t boostJusqua[NB_APPAREILS];       // fin d'un Boost lancé depuis l'écran (millis)

enum class Cloud : uint8_t { NON_CONFIGURE, ATTENTE, OK, CLE_REFUSEE, ERREUR };
volatile Cloud etatCloud = Cloud::NON_CONFIGURE;
volatile bool wifiOk = false, modePortail = false;
volatile int pagePrioritaire = -1;        // pièce affichée : rafraîchie plus souvent
char adresseIP[20] = "";
volatile uint32_t derniereReponseCloudMs = 0;

static SemaphoreHandle_t verrouMaison = nullptr;

// Le TLS ne peut prendre que la mémoire interne (réglage du cœur ESP32) : tout le reste,
// documents JSON et réponses, va dans la PSRAM pour ne pas la fragmenter.
struct AllocPsram : ArduinoJson::Allocator {
  void* allocate(size_t n) override { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }
  void deallocate(void* p) override { heap_caps_free(p); }
  void* reallocate(void* p, size_t n) override { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM); }
  static ArduinoJson::Allocator* instance() { static AllocPsram a; return &a; }
};
#define DOC_PSRAM(nom) JsonDocument nom(AllocPsram::instance())
inline void verrou() { xSemaphoreTake(verrouMaison, portMAX_DELAY); }
inline void deverrou() { xSemaphoreGive(verrouMaison); }

// ── Ordres venus de l'écran ──
enum class Ordre : uint8_t { BASCULER, CONSIGNE, BOOST };
struct Demande { int16_t appareil; Ordre ordre; float valeur; };
static QueueHandle_t fileOrdres = nullptr;

inline void demander(int appareil, Ordre o, float valeur = 0) {
  Demande d{(int16_t)appareil, o, valeur};
  if (fileOrdres) xQueueSend(fileOrdres, &d, 0);
}

// ── Réglages gardés dans la carte ──
struct Reglages { String ssid, mdp, serveur, cle; };
static Reglages R;
static bool wifiAChanger = false;

static void chargerReglages() {
  Preferences p;
  p.begin("oscar", true);   // mêmes clés que la commande « Y » du téléphone
  R.ssid = p.getString("reseau", "");
  R.mdp = p.getString("mdp", "");
  p.end();
  p.begin("shelly", true);
  R.serveur = p.getString("serveur", "shelly-103-eu.shelly.cloud");
  R.cle = p.getString("cle", "");
  p.end();
  etatCloud = R.cle.length() ? Cloud::ATTENTE : Cloud::NON_CONFIGURE;
}

static void sauverReglages() {
  Preferences p;
  p.begin("oscar", false); p.putString("reseau", R.ssid); p.putString("mdp", R.mdp); p.end();
  p.begin("shelly", false); p.putString("serveur", R.serveur); p.putString("cle", R.cle); p.end();
}

// Appelé par la commande « Y » du téléphone
inline void changerWifi(const String& ssid, const String& mdp) {
  R.ssid = ssid; R.mdp = mdp;
  sauverReglages();
  wifiAChanger = true;
}

// ── HTTP ──
static bool httpGet(const String& url, String& corps, int delai = 2500) {
  HTTPClient http;
  WiFiClient client;
  if (!http.begin(client, url)) return false;
  http.setTimeout(delai);
  http.setConnectTimeout(delai);
  int code = http.GET();
  if (code == 200) corps = http.getString();
  http.end();
  return code == 200;
}

static int httpPost(const String& url, const String& json, String& corps, int delai = 6000) {
  HTTPClient http;
  WiFiClient client;
  WiFiClientSecure clientS;
  bool ok;
  if (url.startsWith("https")) { clientS.setInsecure(); ok = http.begin(clientS, url); }
  else ok = http.begin(client, url);
  if (!ok) return -1;
  http.setTimeout(delai);
  http.setConnectTimeout(delai);
  http.addHeader("Content-Type", "application/json");
  http.useHTTP10(true);   // longueur annoncée : la réponse est réservée d'un coup (en PSRAM)
  int code = http.POST(json);
  if (code > 0) corps = http.getString();
  else {
    // Diagnostic sans la clé : on n'écrit que l'hôte
    char tls[100] = "";
    if (url.startsWith("https")) clientS.lastError(tls, sizeof tls);
    String hote = url.substring(url.indexOf("//") + 2);
    hote = hote.substring(0, hote.indexOf('/'));
    Serial.printf("[http] %s : %s · TLS : %s · mémoire interne libre %u (bloc max %u)\n", hote.c_str(),
                  HTTPClient::errorToString(code).c_str(), tls,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
  }
  http.end();
  return code;
}

// Adresse du cloud ; la clé n'est jamais écrite dans les journaux
static String urlCloud(const char* chemin) {
  String s = R.serveur;
  s.trim();
  if (!s.startsWith("http")) s = "https://" + s;
  if (s.endsWith("/")) s.remove(s.length() - 1);
  return s + chemin + "?auth_key=" + R.cle;
}

static uint32_t heureUtc() { time_t t = time(nullptr); return t > 1700000000 ? (uint32_t)t : 0; }

// Dernière réponse brute du cloud par identifiant (diagnostic, page /brut)
constexpr size_t TAILLE_BRUT = 6000;
static char* brut[NB_IDS_CLOUD];   // tampons en PSRAM, alloués à la première lecture

// ── Lecture cloud ──
static uint32_t lectureMs[NB_IDS_CLOUD];   // dernière lecture réussie de chaque identifiant
static uint32_t pauseJusqua = 0, pauseMs = 2000;

static bool dansPiece(const char* id, int piece) {
  for (auto& a : APPAREILS) if (a.piece == piece && !strcmp(a.idCloud, id)) return true;
  return false;
}

static void appliquerStatut(const char* id, bool enLigne, JsonObjectConst st) {
  uint32_t ms = millis(), h = heureUtc();
  verrou();
  for (int i = 0; i < NB_APPAREILS; ++i) {
    const Appareil& a = APPAREILS[i];
    if (strcmp(a.idCloud, id) || a.type == appareil::RADIATEUR) continue;
    Mesure avant = mesures[i];
    if (!st.isNull()) lireStatut(st, mesures[i], a.type, a.composant, ms, h);
    mesures[i].enLigne = enLigne;
    mesures[i].connu = true;
    mesures[i].majMs = ms;
    Mesure& m = mesures[i];
    bool change = avant.relais != m.relais || avant.ouvert != m.ouvert || avant.fumee != m.fumee ||
                  avant.enLigne != m.enLigne || avant.alarme != m.alarme ||
                  (std::isnan(avant.temp) != std::isnan(m.temp)) || fabsf(avant.temp - m.temp) >= 0.3f;
    if (change) changeMs[i] = ms;
  }
  deverrou();
}

static void lireCloud() {
  if (!R.cle.length() || millis() < pauseJusqua) return;
  // Choix des identifiants : la pièce affichée toutes les 10 s, le reste toutes les 30 s
  uint32_t ms = millis();
  int choix[10], n = 0;
  int piece = pagePrioritaire;
  // Troisième passe : on complète le lot avec les appareils bientôt dus (moins de requêtes)
  for (int passe = 0; passe < 3 && n < 10; ++passe) {
    if (passe == 2 && n == 0) break;
    for (int k = 0; k < NB_IDS_CLOUD && n < 10; ++k) {
      uint32_t age = lectureMs[k] ? ms - lectureMs[k] : UINT32_MAX;
      bool prioritaire = piece >= 0 && dansPiece(IDS_CLOUD[k], piece);
      bool du = passe == 0 ? (prioritaire && age > 10000) : passe == 1 ? (age > 30000) : (age > 18000);
      bool deja = false;
      for (int j = 0; j < n; ++j) if (choix[j] == k) deja = true;
      if (du && !deja) choix[n++] = k;
    }
  }
  if (!n) return;

  String json = "{\"ids\":[";
  for (int j = 0; j < n; ++j) { if (j) json += ','; json += '"'; json += IDS_CLOUD[choix[j]]; json += '"'; }
  json += "],\"select\":[\"status\"]}";
  String corps;
  int code = httpPost(urlCloud("/v2/devices/api/get"), json, corps);
  Serial.printf("[cloud] %d appareil(s) -> HTTP %d, %u octets · bloc interne max %u\n", n, code, corps.length(),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));

  if (code == 401 || code == 403 || (code >= 400 && corps.indexOf("nauthorized") >= 0)) {
    etatCloud = Cloud::CLE_REFUSEE;
    pauseJusqua = millis() + 60000;
    return;
  }
  if (code == 429 || code != 200) {
    etatCloud = code == 429 ? etatCloud : Cloud::ERREUR;
    pauseJusqua = millis() + pauseMs;
    pauseMs = min<uint32_t>(pauseMs * 2, 60000);
    return;
  }
  pauseMs = 2000;
  DOC_PSRAM(d);
  if (deserializeJson(d, corps)) { etatCloud = Cloud::ERREUR; return; }
  etatCloud = Cloud::OK;
  derniereReponseCloudMs = millis();
  lireReponseCloud(d.as<JsonVariantConst>(), [&](const char* id, bool enLigne, JsonObjectConst st) {
    appliquerStatut(id, enLigne, st);
  });
  // Réponse brute conservée pour le diagnostic, et identifiants marqués comme lus
  for (int j = 0; j < n; ++j) {
    int k = choix[j];
    lectureMs[k] = millis();
    for (JsonVariantConst dev : d.as<JsonArrayConst>()) {
      if (strcmp(dev["id"] | "", IDS_CLOUD[k])) continue;
      if (!brut[k]) brut[k] = (char*)heap_caps_malloc(TAILLE_BRUT, MALLOC_CAP_SPIRAM);
      if (brut[k]) serializeJson(dev, brut[k], TAILLE_BRUT);
    }
  }
}

// ── Têtes thermostatiques : lues par leur passerelle locale ──
static uint32_t trvMs[NB_APPAREILS];

static void lireTrv(int i) {
  const Appareil& a = APPAREILS[i];
  String corps;
  bool ok = httpGet(String("http://") + a.ip + "/rpc/BluTrv.GetStatus?id=" + a.composant, corps);
  trvMs[i] = millis();
  DOC_PSRAM(d);
  verrou();
  if (ok && !deserializeJson(d, corps)) {
    float avant = mesures[i].consigne;
    if (maison::lireTrv(d.as<JsonObjectConst>(), mesures[i], millis()) && avant != mesures[i].consigne) changeMs[i] = millis();
  } else if (mesures[i].connu) {
    mesures[i].enLigne = false;
  }
  deverrou();
}

static void lireTrvs() {
  for (int i = 0; i < NB_APPAREILS; ++i) {
    const Appareil& a = APPAREILS[i];
    if (a.type != appareil::RADIATEUR || !*a.ip) continue;
    uint32_t delai = (pagePrioritaire == a.piece) ? 10000 : 30000;
    if (trvMs[i] == 0 || millis() - trvMs[i] > delai) { lireTrv(i); return; }   // un seul par tour
  }
}

static bool appelTrv(int i, const char* methode, const String& params) {
  const Appareil& a = APPAREILS[i];
  String json = String("{\"id\":1,\"method\":\"BluTrv.Call\",\"params\":{\"id\":") + a.composant +
                ",\"method\":\"" + methode + "\",\"params\":" + params + "}}";
  String corps;
  int code = httpPost(String("http://") + a.ip + "/rpc", json, corps, 10000);
  Serial.printf("[radiateur %s] %s -> %d\n", a.nom, methode, code);
  return code == 200 && corps.indexOf("\"error\"") < 0;
}

// ── Commande d'un relais, d'une prise ou d'une ampoule ──
static bool commandeLocale(const Appareil& a, bool allumer) {
  if (!*a.ip) return false;
  String base = String("http://") + a.ip, corps;
  const char* on = allumer ? "on" : "off";
  if (a.generation == 1) {
    const char* type = a.type == appareil::AMPOULE ? "light" : "relay";
    return httpGet(base + "/" + type + "/" + a.composant + "?turn=" + on, corps);
  }
  const char* comp = a.type == appareil::AMPOULE ? "Light" : "Switch";
  return httpGet(base + "/rpc/" + comp + ".Set?id=" + a.composant + "&on=" + (allumer ? "true" : "false"), corps);
}

static bool commandeCloud(const Appareil& a, bool allumer) {
  if (!R.cle.length()) return false;
  String json = String("{\"id\":\"") + a.idCloud + "\",\"channel\":" + a.composant + ",\"on\":" + (allumer ? "true" : "false") + "}";
  String corps;
  const char* chemin = a.type == appareil::AMPOULE ? "/v2/devices/api/set/light" : "/v2/devices/api/set/switch";
  int code = httpPost(urlCloud(chemin), json, corps);
  Serial.printf("[commande cloud %s] HTTP %d\n", a.nom, code);
  return code == 200;
}

// Relecture locale de l'état réel après un ordre
static void relireLocal(int i) {
  const Appareil& a = APPAREILS[i];
  if (!*a.ip) return;
  String corps;
  String url = String("http://") + a.ip + (a.generation == 1 ? "/status" : "/rpc/Shelly.GetStatus");
  if (!httpGet(url, corps, 3000)) return;
  DOC_PSRAM(d);
  if (deserializeJson(d, corps)) return;
  verrou();
  lireStatut(d.as<JsonObjectConst>(), mesures[i], a.type, a.composant, millis(), heureUtc());
  mesures[i].enLigne = true;
  changeMs[i] = millis();
  deverrou();
}

static int indiceId(const char* id) {
  for (int k = 0; k < NB_IDS_CLOUD; ++k) if (!strcmp(IDS_CLOUD[k], id)) return k;
  return -1;
}

static void executer(const Demande& d) {
  if (d.appareil < 0 || d.appareil >= NB_APPAREILS) return;
  const Appareil& a = APPAREILS[d.appareil];
  if (d.ordre == Ordre::BASCULER && commandable(a.type)) {
    verrou(); bool allumer = mesures[d.appareil].relais != 1; deverrou();
    bool ok = commandeLocale(a, allumer);
    Serial.printf("[commande %s] %s en local : %s\n", a.nom, allumer ? "marche" : "arrêt", ok ? "ok" : "échec");
    if (!ok) ok = commandeCloud(a, allumer);
    delay(400);
    relireLocal(d.appareil);
    int k = indiceId(a.idCloud);
    if (k >= 0) lectureMs[k] = 0;   // relecture cloud au prochain tour
  } else if (d.ordre == Ordre::CONSIGNE && a.type == appareil::RADIATEUR) {
    float cible = constrain(d.valeur, 4.0f, 30.0f);
    if (appelTrv(d.appareil, "TRV.SetTarget", String("{\"id\":0,\"target_C\":") + String(cible, 1) + "}")) {
      verrou(); mesures[d.appareil].consigne = cible; deverrou();
    }
    delay(500);
    lireTrv(d.appareil);
  } else if (d.ordre == Ordre::BOOST && a.type == appareil::RADIATEUR) {
    bool actif = boostJusqua[d.appareil] && (int32_t)(boostJusqua[d.appareil] - millis()) > 0;
    if (actif) { if (appelTrv(d.appareil, "TRV.ClearBoost", "{\"id\":0}")) boostJusqua[d.appareil] = 0; }
    else if (appelTrv(d.appareil, "TRV.SetBoost", "{\"id\":0,\"duration\":1800}")) boostJusqua[d.appareil] = millis() + 1800000UL;
    delay(800);
    lireTrv(d.appareil);
  }
}

// ── Page de réglages ──
WebServer serveur(80);
DNSServer dns;

static String echapper(const String& s) {
  String o;
  for (size_t i = 0; i < s.length(); ++i) {
    char c = s[i];
    if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else if (c == '&') o += "&amp;";
    else if (c == '"' || c == '\'') o += "&#39;"; else o += c;
  }
  return o;
}

static const char STYLE[] PROGMEM = R"(<style>
body{font-family:Georgia,serif;background:#111;color:#e6e3dc;max-width:700px;margin:auto;padding:16px;line-height:1.45}
h1,h2{color:#b9a679;font-weight:normal}h2{border-bottom:1px solid #444;padding-bottom:4px;margin-top:28px}
label{display:block;margin-top:12px;color:#aaa}input{width:100%;box-sizing:border-box;padding:8px;background:#1d1e21;color:#fff;border:1px solid #444;border-radius:6px;font-size:16px}
button{margin-top:22px;width:100%;padding:14px;background:#55595f;color:#fff;border:0;border-radius:8px;font-size:17px}
.aide{font-size:14px;color:#888}table{width:100%;border-collapse:collapse;font-size:14px}td,th{border-bottom:1px solid #2a2a2a;padding:5px;text-align:left}
.ok{color:#8fd3b4}.ko{color:#e08070}</style>)";

static void pageReglages() {
  String h;
  h.reserve(12000);
  h += F("<!doctype html><html lang='fr'><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>OSCAR</title>");
  h += FPSTR(STYLE);
  h += F("</head><body><h1>OSCAR · réglages</h1>");
  if (!modePortail) {
    h += F("<h2>Appareils</h2><p>Cloud Shelly : ");
    switch (etatCloud) {
      case Cloud::OK: h += F("<span class='ok'>connecté</span>"); break;
      case Cloud::CLE_REFUSEE: h += F("<span class='ko'>clé cloud Shelly à renouveler</span>"); break;
      case Cloud::NON_CONFIGURE: h += F("<span class='ko'>clé non renseignée</span>"); break;
      case Cloud::ATTENTE: h += F("en attente"); break;
      default: h += F("<span class='ko'>erreur de lecture</span>"); break;
    }
    h += F("</p><table><tr><th>Pièce</th><th>Appareil</th><th>État</th></tr>");
    verrou();
    for (int i = 0; i < NB_APPAREILS; ++i) {
      const Appareil& a = APPAREILS[i];
      const Mesure& m = mesures[i];
      h += "<tr><td>" + String(PIECES[a.piece]) + "</td><td>" + echapper(a.nom) + "</td><td class='" + (m.connu && m.enLigne ? "ok'>" : "ko'>");
      if (!m.connu) h += F("pas encore lu");
      else {
        if (!m.enLigne) h += F("hors ligne ");
        if (!isnan(m.temp)) h += String(m.temp, 1) + " °C ";
        if (!isnan(m.hum)) h += String(m.hum, 0) + " % ";
        if (m.relais >= 0) h += m.relais ? "marche " : "arrêt ";
        if (!isnan(m.puissance)) h += String(m.puissance, 0) + " W ";
        if (!isnan(m.consigne)) h += "consigne " + String(m.consigne, 1) + " °C ";
        if (m.ouvert >= 0) h += m.ouvert ? "ouvert " : "fermé ";
        if (m.fumee >= 0) h += m.fumee ? "FUMÉE " : "pas de fumée ";
        if (!isnan(m.bat)) h += "pile " + String(m.bat, 0) + " % ";
        h += "(il y a " + String((millis() - m.majMs) / 1000) + " s)";
      }
      h += F("</td></tr>");
    }
    deverrou();
    h += F("</table><p class='aide'>Réponses brutes du cloud, sans la clé : <a href='/brut' style='color:#b9a679'>/brut</a> · état en JSON : <a href='/etat' style='color:#b9a679'>/etat</a></p>");
  }
  h += F("<form method='post' action='/enregistrer'><h2>Wi-Fi</h2>");
  h += "<label>Nom du réseau</label><input name='ssid' value='" + echapper(R.ssid) + "'>";
  h += F("<label>Mot de passe Wi-Fi</label><input type='password' name='mdp' placeholder='inchangé si vide' autocomplete='off'>");
  h += F("<h2>Cloud Shelly</h2>");
  h += "<label>Serveur cloud</label><input name='serveur' value='" + echapper(R.serveur) + "'>";
  h += F("<label>Clé d’autorisation cloud</label><input type='password' name='cle' autocomplete='off' placeholder='");
  h += R.cle.length() ? F("enregistrée · inchangée si vide") : F("à coller ici");
  h += F("'><p class='aide'>Application Shelly › Réglages utilisateur › Clé d’autorisation cloud. Elle reste dans OSCAR et n’est jamais affichée.</p>");
  h += F("<button type='submit'>Enregistrer</button></form></body></html>");
  serveur.send(200, "text/html; charset=utf-8", h);
}

static void enregistrer() {
  auto arg = [](const char* n) { String v = serveur.arg(n); v.trim(); return v; };
  if (arg("ssid").length()) R.ssid = arg("ssid");
  if (serveur.arg("mdp").length()) R.mdp = serveur.arg("mdp");
  if (arg("serveur").length()) R.serveur = arg("serveur");
  bool nouvelleCle = arg("cle").length() > 0;
  if (nouvelleCle) R.cle = arg("cle");
  sauverReglages();
  if (nouvelleCle) { etatCloud = Cloud::ATTENTE; pauseJusqua = 0; for (auto& l : lectureMs) l = 0; }
  serveur.send(200, "text/html; charset=utf-8",
               "<!doctype html><meta charset='utf-8'><meta name='viewport' content='width=device-width'>"
               "<body style='font-family:Georgia;background:#111;color:#eee;padding:30px'><h2>C’est enregistré.</h2>"
               "<p><a href='/' style='color:#b9a679'>Retour</a></p>");
  wifiAChanger = modePortail;   // depuis le portail : on rejoint le réseau de la maison
}

static void pageBrut() {
  String o;
  o.reserve(64000);
  for (int k = 0; k < NB_IDS_CLOUD; ++k) {
    o += "=== "; o += IDS_CLOUD[k]; o += "\n";
    o += brut[k] ? brut[k] : "(pas encore lu)";
    o += "\n\n";
  }
  serveur.send(200, "text/plain; charset=utf-8", o);
}

static void pageEtat() {
  DOC_PSRAM(d);
  verrou();
  for (int i = 0; i < NB_APPAREILS; ++i) {
    const Mesure& m = mesures[i];
    JsonObject o = d.add<JsonObject>();
    o["nom"] = APPAREILS[i].nom;
    o["en_ligne"] = m.enLigne;
    o["lu_il_y_a_s"] = m.connu ? (long)((millis() - m.majMs) / 1000) : -1;
    auto mettre = [&](const char* k, float v) { if (!isnan(v)) o[k] = v; };
    mettre("temp", m.temp); mettre("hum", m.hum); mettre("pile", m.bat); mettre("puissance", m.puissance);
    mettre("consigne", m.consigne); mettre("vanne", m.vanne); mettre("vent", m.vent); mettre("rafales", m.rafales);
    mettre("pluie", m.pluie); mettre("uv", m.uv); mettre("lux", m.lux);
    if (m.relais >= 0) o["relais"] = m.relais;
    if (m.ouvert >= 0) o["ouvert"] = m.ouvert;
    if (m.fumee >= 0) o["fumee"] = m.fumee;
    if (m.alarme >= 0) o["alarme"] = m.alarme;
    if (m.rssi) o["rssi"] = m.rssi;
  }
  deverrou();
  String s;
  serializeJsonPretty(d, s);
  serveur.send(200, "application/json; charset=utf-8", s);
}

static void installerServeur() {
  serveur.on("/", HTTP_GET, pageReglages);
  serveur.on("/enregistrer", HTTP_POST, enregistrer);
  serveur.on("/brut", HTTP_GET, pageBrut);
  serveur.on("/etat", HTTP_GET, pageEtat);
  serveur.onNotFound([]() {
    if (modePortail) { serveur.sendHeader("Location", "http://192.168.4.1/", true); serveur.send(302, "text/plain", ""); }
    else serveur.send(404, "text/plain", "introuvable");
  });
  serveur.begin();
}

// ── Wi-Fi ──
static void demarrerPortail() {
  modePortail = true;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("OSCAR-reglages");
  delay(200);
  dns.start(53, "*", WiFi.softAPIP());
  strlcpy(adresseIP, WiFi.softAPIP().toString().c_str(), sizeof adresseIP);
  Serial.println("[wifi] portail de réglages ouvert : réseau « OSCAR-reglages », http://192.168.4.1");
}

static bool connecter() {
  if (!R.ssid.length()) return false;
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("oscar");
  WiFi.setAutoReconnect(true);
  for (int essai = 1; essai <= 3 && WiFi.status() != WL_CONNECTED; ++essai) {
    if (essai > 1) { WiFi.disconnect(); vTaskDelay(pdMS_TO_TICKS(1500)); }
    WiFi.begin(R.ssid.c_str(), R.mdp.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) vTaskDelay(pdMS_TO_TICKS(200));
    Serial.printf("[wifi] essai %d sur « %s » : statut %d\n", essai, R.ssid.c_str(), (int)WiFi.status());
  }
  if (WiFi.status() != WL_CONNECTED) return false;
  if (modePortail) { dns.stop(); WiFi.softAPdisconnect(true); modePortail = false; }
  strlcpy(adresseIP, WiFi.localIP().toString().c_str(), sizeof adresseIP);
  MDNS.begin("oscar");
  MDNS.addService("http", "tcp", 80);
  configTzTime(FUSEAU, "pool.ntp.org", "time.google.com");
  Serial.printf("[wifi] connecté : http://%s ou http://oscar.local\n", adresseIP);
  return true;
}

static void tache(void*) {
  if (!connecter()) demarrerPortail();
  installerServeur();
  uint32_t dernierCloud = 0, dernierEssaiWifi = millis();
  for (;;) {
    serveur.handleClient();
    if (modePortail) dns.processNextRequest();

    if (wifiAChanger) {
      wifiAChanger = false;
      WiFi.disconnect();
      if (!connecter() && !modePortail) demarrerPortail();
    }
    if (WiFi.status() != WL_CONNECTED) {
      wifiOk = false;
      // Portail ouvert mais Wi-Fi déjà connu : nouvel essai toutes les 5 minutes
      if (modePortail && R.ssid.length() && millis() - dernierEssaiWifi > 300000 && WiFi.softAPgetStationNum() == 0) {
        dernierEssaiWifi = millis();
        connecter();
      }
      vTaskDelay(pdMS_TO_TICKS(20));
      continue;
    }
    wifiOk = true;

    Demande d;
    while (xQueueReceive(fileOrdres, &d, 0) == pdTRUE) { executer(d); serveur.handleClient(); }

    if (millis() - dernierCloud >= 1500) { dernierCloud = millis(); lireCloud(); serveur.handleClient(); }
    lireTrvs();
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

inline void demarrer() {
  verrouMaison = xSemaphoreCreateMutex();
  fileOrdres = xQueueCreate(8, sizeof(Demande));
  chargerReglages();
  xTaskCreatePinnedToCore(tache, "reseau", 16384, nullptr, 1, nullptr, 0);
}

// Copie des mesures pour l'affichage (sans garder le verrou pendant le dessin)
inline void copier(Mesure* dest) {
  verrou();
  memcpy((void*)dest, (const void*)mesures, sizeof mesures);
  deverrou();
}

}  // namespace reseau
