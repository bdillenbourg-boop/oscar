// ─────────────────────────────────────────────────────────────────────────────
//  OSCAR · la maison : appareils Shelly, mesures et lecture de leurs statuts.
//  Fonctions pures (ArduinoJson seulement) : testées sur ordinateur dans
//  tests/test_maison.cpp. L'analyse des statuts reprend celle du compagnon
//  d'Ophélie (Gen1, Gen2+, appareils BLU vus par le cloud, station météo,
//  têtes thermostatiques BLU TRV lues par leur passerelle).
// ─────────────────────────────────────────────────────────────────────────────
#pragma once
#include <ArduinoJson.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>

namespace maison {

namespace appareil {
enum Type : uint8_t {
  PASSERELLE, RELAIS, RELAIS_MESURE, PRISE, AMPOULE, ECRAN_MURAL, ALARME,
  RADIATEUR, THERMO, FUMEE, PORTE, BOUTON, METEO, CAMERA,
};
}
using Type = appareil::Type;

struct Appareil {
  const char* nom;
  uint8_t piece;
  Type type;
  const char* idCloud;     // identifiant à interroger (la passerelle pour un radiateur)
  const char* ip;          // adresse locale, vide si inconnue
  const char* idPropre;    // identifiant cloud de l'appareil lui-même
  uint8_t generation;      // 1, 2, 3, ou 0 pour un appareil BLU
  uint16_t composant;      // canal, ou numéro de composant (blutrv:2200, group:200)
  bool pile;               // appareil sur pile (valeurs plus espacées)
  bool confirmer;          // commande à confirmer à l'écran
  bool reference;          // capteur de référence de la pièce
};

inline bool commandable(Type t) {
  return t == appareil::RELAIS || t == appareil::RELAIS_MESURE || t == appareil::PRISE ||
         t == appareil::AMPOULE || t == appareil::ECRAN_MURAL;
}

// Dernières valeurs connues d'un appareil (NAN ou -1 : inconnue)
struct Mesure {
  bool connu = false;          // au moins une lecture réussie
  bool enLigne = false;
  uint32_t majMs = 0;          // instant de la dernière lecture réussie (millis)
  float temp = NAN, hum = NAN, bat = NAN, puissance = NAN;
  float consigne = NAN, vanne = NAN;
  float ressenti = NAN, vent = NAN, rafales = NAN, dirVent = NAN, pluie = NAN, uv = NAN, lux = NAN;
  int8_t relais = -1, ouvert = -1, fumee = -1, alarme = -1;
  int16_t rssi = 0;            // signal Wi-Fi (dBm), 0 si inconnu
  uint32_t changement = 0;     // heure (UTC) du dernier changement d'état du relais
  uint32_t appui = 0;          // heure (UTC) du dernier appui d'un bouton, si le cloud la donne
};

// ── Outils JSON ──
inline bool nombre(JsonVariantConst v, float& out) {
  if (v.is<float>() || v.is<long>() || v.is<int>()) { out = v.as<float>(); return true; }
  return false;
}

// Cherche un nombre portant l'un des noms donnés, jusqu'à 4 niveaux de profondeur.
// Les clés du niveau courant passent d'abord.
inline bool chercherNombre(JsonVariantConst v, const char* const* noms, float& out, int prof = 0) {
  if (prof > 4) return false;
  if (v.is<JsonObjectConst>()) {
    JsonObjectConst o = v.as<JsonObjectConst>();
    for (const char* const* n = noms; *n; ++n) {
      JsonVariantConst x = o[*n];
      if (nombre(x, out)) return true;
      if (x.is<JsonObjectConst>() && (nombre(x["value"], out) || nombre(x["percent"], out))) return true;
    }
    for (JsonPairConst kv : o) if (chercherNombre(kv.value(), noms, out, prof + 1)) return true;
  } else if (v.is<JsonArrayConst>()) {
    for (JsonVariantConst e : v.as<JsonArrayConst>()) if (chercherNombre(e, noms, out, prof + 1)) return true;
  }
  return false;
}

// Cherche un booléen (ou « open » / « closed ») portant l'un des noms donnés
inline int chercherEtat(JsonVariantConst v, const char* const* noms, int prof = 0) {
  if (prof > 4) return -1;
  if (v.is<JsonObjectConst>()) {
    JsonObjectConst o = v.as<JsonObjectConst>();
    for (const char* const* n = noms; *n; ++n) {
      JsonVariantConst x = o[*n];
      if (x.is<bool>()) return x.as<bool>() ? 1 : 0;
      if (x.is<const char*>()) {
        const char* s = x.as<const char*>();
        if (!strcmp(s, "open") || !strcmp(s, "opened") || !strcmp(s, "true")) return 1;
        if (!strcmp(s, "close") || !strcmp(s, "closed") || !strcmp(s, "false")) return 0;
      }
    }
    for (JsonPairConst kv : o) { int r = chercherEtat(kv.value(), noms, prof + 1); if (r >= 0) return r; }
  }
  return -1;
}

// ── Statut d'un appareil (format local Gen1, Gen2+, ou cloud v2) ──
// heureUtc : heure actuelle (pour dater un changement de relais), 0 si inconnue
inline void lireStatut(JsonObjectConst st, Mesure& m, Type type, uint16_t composant, uint32_t ms, uint32_t heureUtc = 0) {
  bool aTemp = false, aHum = false, aBat = false, aPuiss = false, aRel = false;
  float temp = NAN, hum = NAN, bat = NAN, puiss = 0;
  bool rel = false;
  int fen = -1, fumee = -1, alarme = -1;
  char cle[24];

  // Gen2, Gen3 : composants « type:id »
  for (JsonPairConst kv : st) {
    const char* k = kv.key().c_str();
    JsonVariantConst v = kv.value();
    if (!strncmp(k, "temperature:", 12) && !aTemp && nombre(v["tC"], temp)) aTemp = true;
    else if (!strncmp(k, "humidity:", 9) && !aHum && nombre(v["rh"], hum)) aHum = true;
    else if (!strncmp(k, "devicepower:", 12) && nombre(v["battery"]["percent"], bat)) aBat = true;
    else if (!strncmp(k, "switch:", 7) || !strncmp(k, "light:", 6)) {
      if (!aRel && v["output"].is<bool>()) { rel = v["output"]; aRel = true; }
      float p;
      if (nombre(v["apower"], p)) { puiss += p; aPuiss = true; }
    }
    else if (!strncmp(k, "window:", 7) && v["open"].is<bool>()) fen = v["open"].as<bool>() ? 1 : 0;
    else if (!strncmp(k, "smoke:", 6) && v["alarm"].is<bool>()) fumee = v["alarm"].as<bool>() ? 1 : 0;
  }
  // Groupe virtuel (alarme du Wall Display) : group:200 ou boolean:200
  if (type == appareil::ALARME) {
    snprintf(cle, sizeof cle, "group:%u", composant);
    JsonVariantConst g = st[cle];
    if (g.isNull()) { snprintf(cle, sizeof cle, "boolean:%u", composant); g = st[cle]; }
    if (g["value"].is<bool>()) alarme = g["value"].as<bool>() ? 1 : 0;
    else if (g["output"].is<bool>()) alarme = g["output"].as<bool>() ? 1 : 0;
  }

  // Gen1
  if (!aTemp && st["relays"].isNull() && st["lights"].isNull() && !st["tmp"].isNull()) {
    if (nombre(st["tmp"]["tC"], temp) || nombre(st["tmp"]["value"], temp)) aTemp = true;
  }
  if (!aHum && nombre(st["hum"]["value"], hum)) aHum = true;
  if (!aBat && nombre(st["bat"]["value"], bat)) aBat = true;
  if (!aRel && st["relays"][0]["ison"].is<bool>()) { rel = st["relays"][0]["ison"]; aRel = true; }
  if (!aRel && st["lights"][0]["ison"].is<bool>()) { rel = st["lights"][0]["ison"]; aRel = true; }
  for (JsonVariantConst mt : st["meters"].as<JsonArrayConst>()) { float p; if (nombre(mt["power"], p)) { puiss += p; aPuiss = true; } }
  if (st["sensor"]["state"].is<const char*>()) fen = strcmp(st["sensor"]["state"], "open") == 0 ? 1 : 0;

  // Signal Wi-Fi
  float rssi;
  if (nombre(st["wifi"]["rssi"], rssi) || nombre(st["wifi_sta"]["rssi"], rssi)) m.rssi = (int16_t)rssi;

  // Station météo et capteurs BLU vus par le cloud : grandeurs cherchées par leur nom
  static const char* const N_TEMP[] = {"tC", "temperature", "temp", nullptr};
  static const char* const N_HUM[] = {"rh", "humidity", nullptr};
  static const char* const N_BAT[] = {"battery", "battery_percent", nullptr};
  static const char* const N_OUVERT[] = {"open", "window", "state", "is_open", nullptr};
  bool capteur = type == appareil::THERMO || type == appareil::METEO || type == appareil::PORTE ||
                 type == appareil::BOUTON || type == appareil::FUMEE;
  if (capteur && !aRel && !aPuiss) {
    if (type == appareil::METEO) {
      // BLU Weather Station : speed:0 vent, speed:1 rafales (m/s), direction:0 (deg),
      // UV:0, precipitation:0 (mm), illuminance:0 (lux)
      float x;
      if (nombre(st["speed:0"]["value"], x)) m.vent = x * 3.6f;
      if (nombre(st["speed:1"]["value"], x)) m.rafales = x * 3.6f;
      if (nombre(st["direction:0"]["value"], x)) m.dirVent = x;
      if (nombre(st["UV:0"]["value"], x)) m.uv = x;
      if (nombre(st["illuminance:0"]["lux"], x) || nombre(st["illuminance:0"]["value"], x)) m.lux = x;
      if (nombre(st["precipitation:0"]["last_24h"], x) || nombre(st["precipitation:0"]["value"], x)) m.pluie = x;
      static const char* const N_RESS[] = {"feels_like", "apparent_temperature", "feelslike", nullptr};
      if (chercherNombre(st, N_RESS, x)) m.ressenti = x;
    }
    if (!aTemp && chercherNombre(st, N_TEMP, temp)) aTemp = true;
    if (!aHum && chercherNombre(st, N_HUM, hum)) aHum = true;
    if (!aBat && chercherNombre(st, N_BAT, bat)) aBat = true;
    if (type == appareil::PORTE && fen < 0) fen = chercherEtat(st, N_OUVERT);
  }

  if (aTemp && type != appareil::RELAIS && type != appareil::RELAIS_MESURE && type != appareil::PRISE) m.temp = temp;
  if (aHum) m.hum = hum;
  if (aBat) m.bat = bat;
  if (aPuiss) m.puissance = puiss;
  if (aRel) {
    int8_t nouveau = rel ? 1 : 0;
    if (m.relais >= 0 && m.relais != nouveau && heureUtc) m.changement = heureUtc;
    m.relais = nouveau;
  }
  if (fen >= 0) m.ouvert = fen;
  if (fumee >= 0) m.fumee = fumee;
  if (alarme >= 0) m.alarme = alarme;
  m.connu = true;
  m.majMs = ms;
}

// ── Tête thermostatique lue par sa passerelle (BluTrv.GetStatus?id=<composant>) ──
inline bool lireTrv(JsonObjectConst d, Mesure& m, uint32_t ms) {
  float x;
  bool ok = false;
  if (nombre(d["current_C"], x)) { m.temp = x; ok = true; }
  if (nombre(d["target_C"], x)) { m.consigne = x; ok = true; }
  if (nombre(d["pos"], x)) m.vanne = x;
  if (nombre(d["battery"], x)) m.bat = x;
  if (!ok) return false;
  m.enLigne = d["connected"].is<bool>() ? d["connected"].as<bool>() : true;
  m.connu = true;
  m.majMs = ms;
  return true;
}

// ── Réponse groupée du cloud (/v2/devices/api/get) ──
// Appelle f(id, enLigne, statut) pour chaque appareil de la réponse.
template <typename F>
inline int lireReponseCloud(JsonVariantConst rep, F f) {
  int n = 0;
  for (JsonVariantConst dev : rep.as<JsonArrayConst>()) {
    const char* id = dev["id"] | "";
    if (!*id) continue;
    bool enLigne = dev["online"].is<bool>() ? dev["online"].as<bool>() : (dev["online"] | 0) != 0;
    f(id, enLigne, dev["status"].as<JsonObjectConst>());
    ++n;
  }
  return n;
}

// ── Alertes ──
enum Alerte : uint16_t {
  A_AUCUNE = 0, A_HORS_LIGNE = 1, A_PILE = 2, A_ANCIENNE = 4, A_FUMEE = 8, A_OUVERT = 16, A_SIGNAL = 32,
};
constexpr uint32_t ANCIENNE_SECTEUR_MS = 5UL * 60 * 1000;
constexpr uint32_t ANCIENNE_PILE_MS = 2UL * 60 * 60 * 1000;
constexpr float PILE_FAIBLE = 20;
constexpr int SIGNAL_FAIBLE = -80;

inline bool ancienne(const Appareil& a, const Mesure& m, uint32_t ms) {
  return m.connu && ms - m.majMs > (a.pile ? ANCIENNE_PILE_MS : ANCIENNE_SECTEUR_MS);
}

inline uint16_t alertes(const Appareil& a, const Mesure& m, uint32_t ms) {
  uint16_t r = 0;
  if (m.connu && !m.enLigne) r |= A_HORS_LIGNE;
  if (!std::isnan(m.bat) && m.bat < PILE_FAIBLE) r |= A_PILE;
  if (ancienne(a, m, ms)) r |= A_ANCIENNE;
  if (m.fumee == 1) r |= A_FUMEE;
  if (m.ouvert == 1) r |= A_OUVERT;
  if (m.rssi && m.rssi < SIGNAL_FAIBLE) r |= A_SIGNAL;
  return r;
}

// Échelle des températures, cohérente avec les yeux d'OSCAR : froid bleu, confort menthe, chaud orangé
inline uint32_t couleurTemperature(float t) {
  if (std::isnan(t)) return 0x8A8F96;
  if (t < 17) return 0x6FA8DC;
  if (t <= 24) return 0x9FE1CB;
  return 0xF0A050;
}

}  // namespace maison
