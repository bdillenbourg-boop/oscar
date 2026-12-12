//  OSCAR · programme de l'ESP32-S3 (carte ES3C40P)
//
//  Rôle : exécuter les ordres du téléphone (le « cerveau ») reçus en Bluetooth
//  basse consommation, piloter les deux servos ST3215, surveiller tension et
//  température, et afficher l'atelier (heure, minuteurs, note) sur l'écran.
//
//  Bibliothèques : NimBLE-Arduino 2.x, LovyanGFX 1.x
//  Carte : « ESP32S3 Dev Module », PSRAM « OPI PSRAM », Flash 16 Mo,
//          USB CDC On Boot « Enabled ».
// ─────────────────────────────────────────────────────────────────────────────
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <sys/time.h>
#include "config.h"
#include "protocole.h"
#include "sts.h"
#include "ecran.h"
#include "shelly.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>

using protocole::Type;

// ── État partagé ────────────────────────────────────────────────────────────
static sts::Bus bus;
static Ecran ecran;
static EtatEcran etat;

static NimBLECharacteristic* caracEtat = nullptr;
static QueueHandle_t fileCommandes;            // lignes reçues, traitées dans loop()
struct Ligne { char txt[200]; };

static float cibleRotation = POSE_REPOS_ROTATION, cibleInclin = POSE_REPOS_INCLIN;
static float vitessePct = 30;
static bool aEnvoyer = true, coupleActif = true, enRepos = false;
static uint32_t derniereCommandeMs = 0, deconnexionMs = 0;
static float rotationMesuree = 0, inclinMesuree = 0;

static void notifier(const char* txt);
static void allerAuRepos();

// ── Bluetooth ───────────────────────────────────────────────────────────────
class RappelsServeur : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* s, NimBLEConnInfo& info) override {
    etat.connecte = true;
    s->updateConnParams(info.getConnHandle(), 12, 24, 0, 400);  // 15-30 ms
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
    etat.connecte = false;
    deconnexionMs = millis();
    NimBLEDevice::startAdvertising();
  }
};

class RappelsCommande : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo&) override {
    std::string v = c->getValue();
    // Plusieurs commandes peuvent arriver dans une même écriture, séparées par \n
    size_t debut = 0;
    while (debut < v.size()) {
      size_t fin = v.find('\n', debut);
      if (fin == std::string::npos) fin = v.size();
      if (fin > debut) {
        Ligne l; size_t n = std::min(fin - debut, sizeof(l.txt) - 1);
        memcpy(l.txt, v.data() + debut, n); l.txt[n] = 0;
        xQueueSend(fileCommandes, &l, 0);
      }
      debut = fin + 1;
    }
  }
};

static void notifier(const char* txt) {
  if (caracEtat && etat.connecte) { caracEtat->setValue((const uint8_t*)txt, strlen(txt)); caracEtat->notify(); }
}

static void demarrerBLE() {
  NimBLEDevice::init(OSCAR_NOM_BLE);
  NimBLEDevice::setMTU(247);
  NimBLEServer* serveur = NimBLEDevice::createServer();
  serveur->setCallbacks(new RappelsServeur());
  NimBLEService* service = serveur->createService(OSCAR_UUID_SERVICE);
  NimBLECharacteristic* cmd = service->createCharacteristic(
      OSCAR_UUID_COMMANDE, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
  cmd->setCallbacks(new RappelsCommande());
  caracEtat = service->createCharacteristic(OSCAR_UUID_ETAT, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  service->start();
  NimBLEAdvertising* pub = NimBLEDevice::getAdvertising();
  pub->addServiceUUID(OSCAR_UUID_SERVICE);
  pub->setName(OSCAR_NOM_BLE);
  pub->enableScanResponse(true);
  pub->start();
}

// ── Wi-Fi et prises Shelly ──────────────────────────────────────────────────
// Les requêtes HTTP partent d'une tâche séparée : les servos ne sont jamais bloqués.
struct DemandeShelly { long id; int generation; int canal; char ip[40]; char action[8]; };
static QueueHandle_t fileShelly;
static bool wifiAnnonce = false;
static uint32_t debutWifiMs = 0;

static void connecterWifi(const String& reseau, const String& motDePasse) {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(reseau.c_str(), motDePasse.c_str());
  wifiAnnonce = false;
  debutWifiMs = millis();
}

static String requeteHttp(const char* ip, const std::string& chemin) {
  HTTPClient http;
  http.setTimeout(2500);
  http.setConnectTimeout(2500);
  if (!http.begin(String("http://") + ip + chemin.c_str())) return "";
  int code = http.GET();
  String corps = code == 200 ? http.getString() : "";
  http.end();
  return corps;
}

static void tacheShelly(void*) {
  DemandeShelly d;
  for (;;) {
    if (xQueueReceive(fileShelly, &d, portMAX_DELAY) != pdTRUE) continue;
    char rep[48];
    if (WiFi.status() != WL_CONNECTED) {
      snprintf(rep, sizeof rep, "w %ld pas de Wi-Fi", d.id);
    } else {
      shelly::Requetes r = shelly::requetes(d.generation, d.canal, d.action);
      String corps;
      if (!r.ordre.empty()) corps = requeteHttp(d.ip, r.ordre);
      // La génération 1 renvoie l'état dans la réponse à l'ordre ; sinon on le relit
      int etat = (d.generation == 1 && corps.length()) ? shelly::lireEtat(1, corps.c_str()) : -1;
      if (etat < 0) etat = shelly::lireEtat(d.generation, requeteHttp(d.ip, r.etat).c_str());
      snprintf(rep, sizeof rep, "w %ld %s", d.id, etat == 1 ? "on" : etat == 0 ? "off" : "injoignable");
    }
    notifier(rep);
  }
}

// ── Servos ──────────────────────────────────────────────────────────────────
static void envoyerCible() {
  int pR = protocole::degresVersPas(cibleRotation, ROTATION_MIN_DEG, ROTATION_MAX_DEG, ROTATION_CENTRE, ROTATION_SENS);
  int pI = protocole::degresVersPas(cibleInclin, INCLINAISON_MIN_DEG, INCLINAISON_MAX_DEG, INCLINAISON_CENTRE, INCLINAISON_SENS);
  uint16_t v = (uint16_t)constrain(VITESSE_MAX_PAS_S * vitessePct / 100.0f, 40.0f, (float)VITESSE_MAX_PAS_S);
  bus.positions2(SERVO_ID_ROTATION, pR, SERVO_ID_INCLINAISON, pI, v, ACCELERATION);
}

static void reglerCouple(bool actif) {
  coupleActif = actif;
  bus.couple(SERVO_ID_ROTATION, actif);
  bus.couple(SERVO_ID_INCLINAISON, actif);
  if (actif) aEnvoyer = true;
}

static void allerAuRepos() {
  cibleRotation = POSE_REPOS_ROTATION; cibleInclin = POSE_REPOS_INCLIN;
  vitessePct = 15; aEnvoyer = true; enRepos = true;
  strlcpy(etat.humeur, "endormi", sizeof etat.humeur);
}

// Lecture de l'état réel et sécurité thermique, deux fois par seconde.
static void surveiller() {
  int32_t p;
  if (bus.lirePosition(SERVO_ID_ROTATION, p)) rotationMesuree = protocole::pasVersDegres(p, ROTATION_CENTRE, ROTATION_SENS);
  if (bus.lirePosition(SERVO_ID_INCLINAISON, p)) inclinMesuree = protocole::pasVersDegres(p, INCLINAISON_CENTRE, INCLINAISON_SENS);
  float v1 = 0, v2 = 0; int t1 = 0, t2 = 0;
  bool ok1 = bus.lireTensionTemp(SERVO_ID_ROTATION, v1, t1);
  bool ok2 = bus.lireTensionTemp(SERVO_ID_INCLINAISON, v2, t2);
  if (ok1 || ok2) {
    etat.tension = (ok1 && ok2) ? min(v1, v2) : (ok1 ? v1 : v2);
    etat.temperature = max(t1, t2);
  }
  etat.alerte = (etat.tension > 0 && etat.tension < TENSION_MIN_V) || etat.temperature >= TEMPERATURE_MAX_C;
  if (etat.temperature >= TEMPERATURE_MAX_C && coupleActif) reglerCouple(false);  // on relâche

  char s[64];
  snprintf(s, sizeof s, "S %.1f %.1f %.1f %d %d", rotationMesuree, inclinMesuree, etat.tension, etat.temperature, coupleActif ? 1 : 0);
  notifier(s);
}

// ── Minuteurs affichés ──────────────────────────────────────────────────────
static MinuteurAffiche* trouverMinuteur(long id, bool creer) {
  for (auto& m : etat.minuteurs) if (m.actif && m.id == id) return &m;
  if (!creer) return nullptr;
  for (auto& m : etat.minuteurs) if (!m.actif) return &m;
  return nullptr;  // plus de place : le téléphone garde la liste complète
}

// ── Traitement d'une commande ───────────────────────────────────────────────
static void traiter(const char* txt) {
  protocole::Commande c = protocole::decoder(txt);
  derniereCommandeMs = millis();
  switch (c.type) {
    case Type::Cible:
      cibleRotation = c.a; cibleInclin = c.b; vitessePct = constrain(c.c, 1.0f, 100.0f);
      aEnvoyer = true; enRepos = false;
      break;
    case Type::Repos: allerAuRepos(); break;
    case Type::Couple:
      if (c.a > 0 && etat.temperature >= TEMPERATURE_MAX_C - 5) notifier("! temperature");
      else reglerCouple(c.a > 0);
      break;
    case Type::Humeur: strlcpy(etat.humeur, c.texte.c_str(), sizeof etat.humeur); break;
    case Type::Dire:   strlcpy(etat.phrase, c.texte.c_str(), sizeof etat.phrase); break;
    case Type::Note:   strlcpy(etat.note, c.texte.c_str(), sizeof etat.note); break;
    case Type::Heure: {
      struct timeval tv = {(time_t)c.a, 0};
      settimeofday(&tv, nullptr);
      etat.heureConnue = true;
      break; }
    case Type::Minuteur:
      if (MinuteurAffiche* m = trouverMinuteur(c.id, true)) {
        m->actif = true; m->id = c.id;
        m->finMs = millis() + (uint32_t)(c.a * 1000);
        m->totalS = (uint32_t)c.b;
        strlcpy(m->libelle, c.texte.c_str(), sizeof m->libelle);
      }
      break;
    case Type::SupprMinuteur:
      if (MinuteurAffiche* m = trouverMinuteur(c.id, false)) m->actif = false;
      break;
    case Type::Ping: notifier("P"); break;
    case Type::Wifi: {
      Preferences prefs; prefs.begin("oscar", false);
      bool memes = prefs.getString("reseau", "") == c.texte.c_str() && prefs.getString("mdp", "") == c.texte2.c_str();
      prefs.putString("reseau", c.texte.c_str()); prefs.putString("mdp", c.texte2.c_str());
      prefs.end();
      // Mêmes identifiants et déjà connecté : on se contente de redonner l'adresse au téléphone
      if (memes && WiFi.status() == WL_CONNECTED) wifiAnnonce = false;
      else connecterWifi(c.texte.c_str(), c.texte2.c_str());
      break; }
    case Type::Shelly: {
      DemandeShelly d{};
      d.id = c.id; d.generation = (int)c.a; d.canal = (int)c.b;
      strlcpy(d.ip, c.adresse.c_str(), sizeof d.ip); strlcpy(d.action, c.texte2.c_str(), sizeof d.action);
      if (xQueueSend(fileShelly, &d, 0) != pdTRUE) { char r[32]; snprintf(r, sizeof r, "w %ld occupé", c.id); notifier(r); }
      break; }
    case Type::Inconnue: break;
  }
}

// ── Console USB (moniteur série à 115200 bauds) pour la mise en service ─────
//   scan            liste les servos présents sur le bus (identifiants 1 à 20)
//   id 1 2          change l'identifiant du servo 1 en 2 (un seul servo branché !)
//   calage          relâche les servos et affiche leurs positions brutes
//   couple          remet les servos sous couple
static void console() {
  static String ligne;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') { ligne += c; continue; }
    ligne.trim();
    if (ligne == "scan") {
      for (uint8_t i = 1; i <= 20; ++i) if (bus.ping(i)) Serial.printf("Servo trouvé : identifiant %u\n", i);
      Serial.println("Fin du scan.");
    } else if (ligne.startsWith("id ")) {
      int a = 0, n = 0;
      if (sscanf(ligne.c_str(), "id %d %d", &a, &n) == 2 && a > 0 && n > 0 && a < 254 && n < 254)
        Serial.println(bus.changerId(a, n) ? "Identifiant changé." : "Échec : servo absent ?");
    } else if (ligne == "calage") {
      reglerCouple(false);
      int32_t r = 0, i = 0;
      bus.lirePosition(SERVO_ID_ROTATION, r); bus.lirePosition(SERVO_ID_INCLINAISON, i);
      Serial.printf("Positions brutes : rotation %ld, inclinaison %ld (à reporter dans config.h)\n", (long)r, (long)i);
    } else if (ligne == "couple") {
      reglerCouple(true);
      Serial.println("Servos sous couple.");
    } else if (ligne.length()) {
      Serial.println("Commandes : scan | id <ancien> <nouveau> | calage | couple");
    }
    ligne = "";
  }
}

// ── Programme principal ─────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  setenv("TZ", FUSEAU, 1); tzset();
  fileCommandes = xQueueCreate(24, sizeof(Ligne));

  ecran.begin();
  ecran.dessiner(etat);

  Serial1.begin(BUS_VITESSE, SERIAL_8N1, BUS_RX_PIN, BUS_TX_PIN);
  bus.begin(Serial1, BUS_ECHO);
  bool r = bus.ping(SERVO_ID_ROTATION), i = bus.ping(SERVO_ID_INCLINAISON);
  Serial.printf("OSCAR : servo rotation %s, servo inclinaison %s\n", r ? "OK" : "ABSENT", i ? "OK" : "ABSENT");
  if (!r || !i) strlcpy(etat.phrase, "Servo absent : v\xC3\xA9rifier le bus et les identifiants.", sizeof etat.phrase);

  reglerCouple(true);
  allerAuRepos();

  // Wi-Fi mémorisé (envoyé une première fois depuis les réglages du téléphone)
  fileShelly = xQueueCreate(6, sizeof(DemandeShelly));
  xTaskCreatePinnedToCore(tacheShelly, "shelly", 6144, nullptr, 1, nullptr, 0);
  Preferences prefs; prefs.begin("oscar", true);
  String reseau = prefs.getString("reseau", ""), mdp = prefs.getString("mdp", "");
  prefs.end();
  if (reseau.length()) connecterWifi(reseau, mdp);
  deconnexionMs = millis();
  demarrerBLE();
}

void loop() {
  static uint32_t dernierEnvoi = 0, derniereSurveillance = 0, dernierDessin = 0;
  uint32_t maintenant = millis();

  console();

  Ligne l;
  while (xQueueReceive(fileCommandes, &l, 0) == pdTRUE) traiter(l.txt);

  // Ordres de position : au plus 50 par seconde
  if (aEnvoyer && coupleActif && maintenant - dernierEnvoi >= 20) {
    envoyerCible(); aEnvoyer = false; dernierEnvoi = maintenant;
  }

  // Téléphone absent depuis trop longtemps : OSCAR baisse la tête
  if (!etat.connecte && !enRepos && maintenant - deconnexionMs > DELAI_REPOS_MS) allerAuRepos();

  if (maintenant - derniereSurveillance >= 500) { surveiller(); derniereSurveillance = maintenant; }

  // Le téléphone est prévenu quand le Wi-Fi se connecte
  if (!wifiAnnonce && WiFi.status() == WL_CONNECTED) {
    char r[40]; snprintf(r, sizeof r, "y ok %s", WiFi.localIP().toString().c_str());
    notifier(r); wifiAnnonce = true;
  } else if (!wifiAnnonce && debutWifiMs && maintenant - debutWifiMs > 20000) {
    notifier("y err"); wifiAnnonce = true;   // mauvais mot de passe ou réseau hors de portée
  }

  long touche = ecran.toucher(etat);
  if (touche) {
    char s[24]; snprintf(s, sizeof s, "A %ld", touche); notifier(s);
    if (MinuteurAffiche* m = trouverMinuteur(touche, false)) m->actif = false;
  }

  if (maintenant - dernierDessin >= 250) { ecran.dessiner(etat); dernierDessin = maintenant; }
  delay(2);
}
