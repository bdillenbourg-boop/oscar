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
#include "corps.h"
#include "reseau.h"
#include "pages_maison.h"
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

// ── Réglage des servos : origine, sens et butées, modifiables sur l'écran ───
// Les valeurs de config.h servent de réglages d'usine ; celles de l'écran sont
// gardées dans la mémoire permanente de l'ESP32 (espace « servos »).
struct Axe { uint8_t id; int centre; int sens; float mini, maxi; const char* cle; };
static Axe axes[2] = {
  {SERVO_ID_ROTATION, ROTATION_CENTRE, ROTATION_SENS, ROTATION_MIN_DEG, ROTATION_MAX_DEG, "rot"},
  {SERVO_ID_INCLINAISON, INCLINAISON_CENTRE, INCLINAISON_SENS, INCLINAISON_MIN_DEG, INCLINAISON_MAX_DEG, "inc"},
};
static Axe& axeRotation = axes[0];
static Axe& axeInclinaison = axes[1];

static void chargerAxes() {
  Preferences p; p.begin("servos", true);
  for (auto& a : axes) {
    String k = a.cle;
    a.centre = p.getInt((k + "_c").c_str(), a.centre);
    a.sens = p.getInt((k + "_s").c_str(), a.sens) >= 0 ? 1 : -1;
    a.mini = p.getFloat((k + "_min").c_str(), a.mini);
    a.maxi = p.getFloat((k + "_max").c_str(), a.maxi);
  }
  p.end();
}

static void sauverAxe(const Axe& a) {
  Preferences p; p.begin("servos", false);
  String k = a.cle;
  p.putInt((k + "_c").c_str(), a.centre);
  p.putInt((k + "_s").c_str(), a.sens);
  p.putFloat((k + "_min").c_str(), a.mini);
  p.putFloat((k + "_max").c_str(), a.maxi);
  p.end();
}

static void reglagesUsine() {
  Preferences p; p.begin("servos", false); p.clear(); p.end();
  axes[0] = {SERVO_ID_ROTATION, ROTATION_CENTRE, ROTATION_SENS, ROTATION_MIN_DEG, ROTATION_MAX_DEG, "rot"};
  axes[1] = {SERVO_ID_INCLINAISON, INCLINAISON_CENTRE, INCLINAISON_SENS, INCLINAISON_MIN_DEG, INCLINAISON_MAX_DEG, "inc"};
}

static int versPas(const Axe& a, float deg) {
  int p = protocole::degresVersPas(deg, a.mini, a.maxi, a.centre, a.sens);
  return constrain(p, 0, 4095);   // jamais au-delà d'un tour : la tête ne peut pas s'enrouler
}
static float versDegres(const Axe& a, int32_t pas) {
  int32_t d = pas - a.centre;
  while (d >= 2048) d -= 4096;
  while (d < -2048) d += 4096;
  return protocole::pasVersDegres(a.centre + d, a.centre, a.sens);
}

// Origine : le servo est recentré (position actuelle = 2048), puis l'ESP32 note 2048 comme origine.
static bool fixerOrigine(Axe& a) {
  bool coupleAvant = coupleActif;
  if (!bus.recentrer(a.id)) return false;
  delay(100);
  int32_t p = -1;
  if (!bus.lirePosition(a.id, p)) return false;
  Serial.printf("Recentrage du servo %d : position lue %ld (attendu 2048)\n", a.id, (long)p);
  a.centre = 2048;
  sauverAxe(a);
  if (&a == &axeRotation) cibleRotation = 0; else cibleInclin = 0;
  if (coupleAvant) aEnvoyer = true;
  return true;
}

// Pages de l'écran : le cœur par défaut ; un appui ouvre le menu
enum class Page : uint8_t { Coeur, Menu, Infos, Reglage, Lumiere, Maison };
static tableau::Tableau tableauMaison;
static maison::Mesure mesuresEcran[maison::NB_APPAREILS];   // copie pour l'affichage
static uint32_t envoiMaisonMs[maison::NB_APPAREILS];        // dernier envoi au téléphone
static Page page = Page::Coeur;
static uint32_t dernierAppuiMs = 0;
static corps::Coeur coeur;
static uint8_t lumiere = 200;
static bool nuit = false;
static constexpr uint8_t LUMIERE_NUIT = 25;

static void appliquerLumiere() { ecran.luminosite(nuit ? LUMIERE_NUIT : lumiere); }
static void sauverLumiere() {
  Preferences p; p.begin("ecran", false); p.putUChar("lum", lumiere); p.putBool("nuit", nuit); p.end();
}

// Page de réglage affichée sur l'écran (les ordres du téléphone sont alors ignorés)
static bool modeReglage = false;
static VueReglage vue;
static uint8_t etapeTest = 0;
static uint32_t debutEtapeMs = 0;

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
  int pR = versPas(axeRotation, cibleRotation);
  int pI = versPas(axeInclinaison, cibleInclin);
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
  if (bus.lirePosition(SERVO_ID_ROTATION, p)) rotationMesuree = versDegres(axeRotation, p);
  if (bus.lirePosition(SERVO_ID_INCLINAISON, p)) inclinMesuree = versDegres(axeInclinaison, p);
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
      if (modeReglage) break;
      cibleRotation = c.a; cibleInclin = c.b; vitessePct = constrain(c.c, 1.0f, 100.0f);
      aEnvoyer = true; enRepos = false;
      break;
    case Type::Repos: if (!modeReglage) allerAuRepos(); break;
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
    case Type::Wifi:
      // Le Wi-Fi est géré par la tâche réseau (reseau.h), qui garde les identifiants
      reseau::changerWifi(c.texte.c_str(), c.texte2.c_str());
      wifiAnnonce = false; debutWifiMs = millis();
      break;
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
//   origine 2       la position actuelle du servo 2 devient son origine (enregistrée dans l'ESP32)
//   position        positions brutes et en degrés
//   incl -20        envoie l'inclinaison à −20° (rotation inchangée)
//   usine           efface les réglages faits sur l'écran (retour à config.h)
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
    } else if (ligne.startsWith("reg ")) {
      // reg <id> <registre> : lit un octet d'un registre du servo (diagnostic)
      int id = ligne.substring(4).toInt();
      int reg = ligne.substring(ligne.lastIndexOf(' ') + 1).toInt();
      uint8_t v = 0;
      if (bus.lireOctet(id, reg, v)) Serial.printf("Servo %d, registre %d = %d\n", id, reg, v);
      else Serial.println("Pas de réponse.");
    } else if (ligne == "couple") {
      reglerCouple(true);
      Serial.println("Servos sous couple.");
    } else if (ligne.startsWith("origine ")) {
      int id = ligne.substring(8).toInt();
      Axe* a = id == axeRotation.id ? &axeRotation : id == axeInclinaison.id ? &axeInclinaison : nullptr;
      if (!a) Serial.println("Usage : origine <identifiant>");
      else if (!fixerOrigine(*a)) Serial.println("Échec : servo absent ?");
    } else if (ligne == "reseau") {
      static const char* const NOMS[] = {"clé non renseignée", "en attente", "connecté", "clé refusée", "erreur"};
      Serial.printf("Wi-Fi : %s · %s · adresse %s · cloud Shelly : %s\n",
                    reseau::modePortail ? "portail « OSCAR-reglages » ouvert" : "portail fermé",
                    reseau::wifiOk ? "connecté" : "non connecté", reseau::adresseIP, NOMS[(int)reseau::etatCloud]);
    } else if (ligne == "usine") {
      reglagesUsine();
      Serial.println("Origines, sens et butées remis aux valeurs de config.h.");
    } else if (ligne == "position") {
      int32_t r = 0, i = 0;
      bool okR = bus.lirePosition(SERVO_ID_ROTATION, r), okI = bus.lirePosition(SERVO_ID_INCLINAISON, i);
      if (okR) Serial.printf("Rotation : %ld pas, %.1f°\n", (long)r, versDegres(axeRotation, r));
      else Serial.println("Rotation : servo absent");
      if (okI) Serial.printf("Inclinaison : %ld pas, %.1f°\n", (long)i, versDegres(axeInclinaison, i));
      else Serial.println("Inclinaison : servo absent");
    } else if (ligne.startsWith("incl ")) {
      cibleInclin = ligne.substring(5).toFloat();
      vitessePct = 20; aEnvoyer = true; enRepos = false;
      if (!coupleActif) Serial.println("Couple relâché : tape « couple » pour que le servo bouge.");
      Serial.printf("Inclinaison demandée : %.1f° (butées %.0f° à %.0f°)\n", cibleInclin, axeInclinaison.mini, axeInclinaison.maxi);
    } else if (ligne.length()) {
      Serial.println("Commandes : scan | id <ancien> <nouveau> | calage | couple | origine <id> | position | incl <degrés> | usine | reseau");
    }
    ligne = "";
  }
}

// ── Page de réglage des servos ──────────────────────────────────────────────
static Axe& axeChoisi() { return vue.inclinaison ? axeInclinaison : axeRotation; }
static float& cibleChoisie() { return vue.inclinaison ? cibleInclin : cibleRotation; }

static void message(const char* m) { strlcpy(vue.message, m, sizeof vue.message); }

static void ouvrirReglage() {
  modeReglage = true;
  page = Page::Reglage;
  etapeTest = 0;
  vue.test = false;
  message("Choisis le servo, puis règle son origine et ses butées.");
}

static void fermerReglage() {
  modeReglage = false;
  page = Page::Coeur;
  etapeTest = 0;
  vue.test = false;
  aEnvoyer = true;
}

static void deplacer(float delta) {
  Axe& a = axeChoisi();
  float& c = cibleChoisie();
  c = constrain(c + delta, a.mini, a.maxi);
  if (!coupleActif) reglerCouple(true);
  vitessePct = 15; aEnvoyer = true; enRepos = false;
  char m[64];
  if (c <= a.mini || c >= a.maxi) snprintf(m, sizeof m, "Butée atteinte : %+.0f°. Pour aller plus loin, relâche et bouge à la main.", c);
  else snprintf(m, sizeof m, "Cible %+.1f°", c);
  message(m);
}

// Position mesurée du servo choisi, en degrés ; false si le servo ne répond pas
static bool mesurer(float& deg, int32_t& pas) {
  if (!bus.lirePosition(axeChoisi().id, pas)) return false;
  deg = versDegres(axeChoisi(), pas);
  return true;
}

static void actionReglage(Action act) {
  Axe& a = axeChoisi();
  float deg = 0; int32_t pas = 0;
  bool mesure = mesurer(deg, pas);
  char m[64];
  switch (act) {
    case Action::OngletInclinaison: vue.inclinaison = true; etapeTest = 0; message("Servo d'inclinaison."); break;
    case Action::OngletRotation: vue.inclinaison = false; etapeTest = 0; message("Servo de rotation."); break;
    case Action::Fermer: fermerReglage(); break;
    case Action::Moins10: deplacer(-10); break;
    case Action::Moins1: deplacer(-1); break;
    case Action::Plus1: deplacer(+1); break;
    case Action::Plus10: deplacer(+10); break;
    case Action::Couple:
      Serial.printf("Écran : bouton Couple, couple %s\n", coupleActif ? "actif -> relâché" : "relâché -> actif");
      if (coupleActif) { reglerCouple(false); message("Servos relâchés : tu peux bouger la tête à la main."); }
      else {
        // On reprend là où se trouve le servo, sans à-coup
        if (mesure) cibleChoisie() = constrain(deg, a.mini, a.maxi);
        reglerCouple(true); message("Servos bloqués.");
      }
      break;
    case Action::Origine:
      if (!mesure) { message("Le servo ne répond pas."); break; }
      if (fixerOrigine(a)) message("Origine enregistrée : la tête est à 0°.");
      else message("Échec de l'enregistrement de l'origine.");
      break;
    case Action::Sens: {
      // L'origine reste la même ; les butées sont retournées pour protéger la même zone
      a.sens = -a.sens;
      float mi = a.mini; a.mini = -a.maxi; a.maxi = -mi;
      cibleChoisie() = -cibleChoisie();
      sauverAxe(a);
      message(a.sens > 0 ? "Sens normal." : "Sens inversé.");
      break; }
    case Action::ButeeBasse:
      if (!mesure) { message("Le servo ne répond pas."); break; }
      if (deg >= a.maxi - 2) { message("La butée basse doit rester sous la butée haute."); break; }
      a.mini = roundf(deg); sauverAxe(a);
      snprintf(m, sizeof m, "Butée basse : %+.0f°", a.mini); message(m);
      break;
    case Action::ButeeHaute:
      if (!mesure) { message("Le servo ne répond pas."); break; }
      if (deg <= a.mini + 2) { message("La butée haute doit rester au-dessus de la butée basse."); break; }
      a.maxi = roundf(deg); sauverAxe(a);
      snprintf(m, sizeof m, "Butée haute : %+.0f°", a.maxi); message(m);
      break;
    case Action::Tester:
      if (etapeTest) { etapeTest = 0; message("Essai arrêté."); break; }
      if (!coupleActif) reglerCouple(true);
      etapeTest = 1; debutEtapeMs = 0;
      message("Essai : butée haute, butée basse, puis origine.");
      break;
    case Action::Rien: break;
  }
}

// Essai des butées : haute, basse, origine, à vitesse réduite
static void avancerTest() {
  if (!etapeTest) return;
  uint32_t t = millis();
  if (debutEtapeMs && t - debutEtapeMs < 2500) return;
  Axe& a = axeChoisi();
  if (etapeTest > 3) { etapeTest = 0; message("Essai terminé."); return; }
  cibleChoisie() = etapeTest == 1 ? a.maxi : etapeTest == 2 ? a.mini : 0;
  vitessePct = 12; aEnvoyer = true; enRepos = false;
  debutEtapeMs = t;
  ++etapeTest;
}

static void majVue() {
  Axe& a = axeChoisi();
  float deg; int32_t pas;
  vue.present = mesurer(deg, pas);
  if (vue.present) { vue.angle = deg; vue.pas = pas; }
  vue.cible = cibleChoisie();
  vue.centre = a.centre; vue.sens = a.sens; vue.mini = a.mini; vue.maxi = a.maxi;
  vue.couple = coupleActif;
  vue.test = etapeTest != 0;
}

// ── Maison : capteurs de référence du cœur et envoi au téléphone ───────────
static const int REF_EXTERIEUR = tableau::reference(maison::NB_PIECES - 1);
static const int REF_ATELIER = tableau::trouver("H&T BT Atelier");
static_assert(maison::NB_APPAREILS > 0, "liste des appareils vide");

// « C <n°> clé=valeur ... : nom » à chaque changement, au plus toutes les 5 s par appareil
static void envoyerMaison(uint32_t ms) {
  for (int i = 0; i < maison::NB_APPAREILS; ++i) {
    uint32_t ch = reseau::changeMs[i];
    if (!ch || (envoiMaisonMs[i] && (int32_t)(ch - envoiMaisonMs[i]) <= 0)) continue;
    if (envoiMaisonMs[i] && ms - envoiMaisonMs[i] < 5000) continue;
    const maison::Mesure& m = mesuresEcran[i];
    char s[180];
    int n = snprintf(s, sizeof s, "C %d l=%d", i, m.enLigne ? 1 : 0);
    auto ajouter = [&](const char* k, float v, int dec) { if (!isnan(v) && n < (int)sizeof s - 20) n += snprintf(s + n, sizeof s - n, " %s=%.*f", k, dec, v); };
    ajouter("t", m.temp, 1); ajouter("h", m.hum, 0); ajouter("b", m.bat, 0); ajouter("c", m.consigne, 1);
    if (m.relais >= 0) n += snprintf(s + n, sizeof s - n, " r=%d", m.relais);
    if (m.ouvert >= 0) n += snprintf(s + n, sizeof s - n, " o=%d", m.ouvert);
    if (m.fumee >= 0) n += snprintf(s + n, sizeof s - n, " f=%d", m.fumee);
    snprintf(s + n, sizeof s - n, " : %s", maison::APPAREILS[i].nom);
    notifier(s);
    envoiMaisonMs[i] = ms;
  }
}

// ── Programme principal ─────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  setenv("TZ", FUSEAU, 1); tzset();
  fileCommandes = xQueueCreate(24, sizeof(Ligne));

  ecran.begin();
  { Preferences p; p.begin("ecran", true); lumiere = p.getUChar("lum", 200); nuit = p.getBool("nuit", false); p.end(); }
  appliquerLumiere();

  chargerAxes();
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
  // Wi-Fi, page de réglages et lecture des appareils Shelly (tâche sur le cœur 0)
  reseau::demarrer();
  debutWifiMs = millis();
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
  // (sauf pendant le réglage des servos sur l'écran)
  if (!modeReglage && !etat.connecte && !enRepos && maintenant - deconnexionMs > DELAI_REPOS_MS) allerAuRepos();

  if (maintenant - derniereSurveillance >= 500) { surveiller(); derniereSurveillance = maintenant; }

  // Le téléphone est prévenu quand le Wi-Fi se connecte
  if (!wifiAnnonce && WiFi.status() == WL_CONNECTED) {
    char r[40]; snprintf(r, sizeof r, "y ok %s", WiFi.localIP().toString().c_str());
    notifier(r); wifiAnnonce = true;
  } else if (!wifiAnnonce && debutWifiMs && maintenant - debutWifiMs > 20000) {
    notifier("y err"); wifiAnnonce = true;   // mauvais mot de passe ou réseau hors de portée
  }

  Appui a = ecran.lireAppui();
  if (a.nouveau) { dernierAppuiMs = maintenant; Serial.printf("Écran : doigt posé en %ld,%ld\n", (long)a.x, (long)a.y); }
  // Sans appui pendant 30 s (2 min sur les pages de la maison), retour au cœur, sauf pendant un réglage de servo
  uint32_t inactif = page == Page::Maison ? 120000 : 30000;
  if (page != Page::Coeur && page != Page::Reglage && maintenant - dernierAppuiMs > inactif) page = Page::Coeur;

  // Mesures de la maison : copie pour l'affichage, fumée prioritaire, envoi des changements au téléphone
  static uint32_t derniereCopie = 0;
  if (maintenant - derniereCopie >= 1000) {
    derniereCopie = maintenant;
    reseau::copier(mesuresEcran);
    if (tableauMaison.fumee(mesuresEcran, maintenant) >= 0 && page != Page::Maison) { page = Page::Maison; dernierDessin = 0; }
    if (etat.connecte) envoyerMaison(maintenant);
  }
  reseau::pagePrioritaire = (page == Page::Maison && tableauMaison.page >= 1 && tableauMaison.page <= maison::NB_PIECES)
                              ? tableauMaison.page - 1 : -1;

  switch (page) {
    case Page::Coeur:
      if (a.nouveau) { page = Page::Menu; dernierDessin = 0; }
      else if (maintenant - dernierDessin >= 80) {
        coeur.dessiner(ecran.toile(), mesuresEcran[REF_EXTERIEUR].temp, mesuresEcran[REF_ATELIER].temp,
                       etat.connecte, etat.humeur, maintenant);
        ecran.pousser();
        dernierDessin = maintenant;
      }
      break;

    case Page::Menu:
      if (a.nouveau) {
        switch (Ecran::choixA(Ecran::MENU, a.x, a.y)) {
          case Choix::Infos: page = Page::Infos; break;
          case Choix::Maison: page = Page::Maison; tableauMaison.ouvrir(tableau::PAGE_ACCUEIL); break;
          case Choix::Reglage: ouvrirReglage(); break;
          case Choix::Lumiere: page = Page::Lumiere; break;
          case Choix::Retour: page = Page::Coeur; break;
          default: break;
        }
        dernierDessin = 0;
      }
      if (page == Page::Menu && maintenant - dernierDessin >= 500) { ecran.dessinerMenu(); dernierDessin = maintenant; }
      break;

    case Page::Infos:
      if (a.nouveau) {
        long touche = Ecran::minuteurA(etat, a.y);
        if (touche) {
          char s[24]; snprintf(s, sizeof s, "A %ld", touche); notifier(s);
          if (MinuteurAffiche* m = trouverMinuteur(touche, false)) m->actif = false;
        } else page = Page::Coeur;   // un appui ailleurs ramène au cœur
        dernierDessin = 0;
      }
      if (page == Page::Infos && maintenant - dernierDessin >= 250) { ecran.dessiner(etat); dernierDessin = maintenant; }
      break;

    case Page::Lumiere:
      if (a.nouveau) {
        switch (Ecran::choixA(Ecran::LUMIERE, a.x, a.y)) {
          case Choix::Moins: nuit = false; lumiere = (uint8_t)constrain((int)lumiere - 25, 20, 255); break;
          case Choix::Plus: nuit = false; lumiere = (uint8_t)constrain((int)lumiere + 25, 20, 255); break;
          case Choix::Nuit: nuit = !nuit; break;
          case Choix::Retour: page = Page::Menu; break;
          default: break;
        }
        appliquerLumiere(); sauverLumiere();
        dernierDessin = 0;
      }
      if (page == Page::Lumiere && maintenant - dernierDessin >= 500) { ecran.dessinerLumiere(nuit ? LUMIERE_NUIT : lumiere, nuit); dernierDessin = maintenant; }
      break;

    case Page::Maison: {
      if (a.nouveau || a.relache || a.long_) {
        tableau::Retour r = tableauMaison.toucher(a, mesuresEcran, maintenant);
        if (r == tableau::Retour::SERVOS) ouvrirReglage();
        else if (r == tableau::Retour::COEUR) page = Page::Coeur;
        dernierDessin = 0;
      }
      if (page == Page::Maison && maintenant - dernierDessin >= 400) {
        tableau::Bandeau b{etat.connecte, reseau::etatCloud, reseau::wifiOk};
        tableauMaison.dessiner(ecran.toile(), mesuresEcran, b, reseau::etatCloud, maintenant);
        ecran.pousser();
        dernierDessin = maintenant;
      }
      break; }

    case Page::Reglage:
      if (a.nouveau) actionReglage(Ecran::actionA(a.x, a.y));
      avancerTest();
      if (modeReglage && maintenant - dernierDessin >= 120) { majVue(); ecran.dessinerReglage(vue); dernierDessin = maintenant; }
      break;
  }
  delay(2);
}
