// Tests sur ordinateur de la liste des appareils Shelly et de la lecture de leurs statuts.
// Il faut l'en-tête unique d'ArduinoJson 7 (ArduinoJson.h) dans ce dossier ou dans le chemin d'inclusion :
//   g++ -std=c++17 -I. -I../firmware/ecran-es3c40p/oscar_esp32 test_maison.cpp -o test_maison && ./test_maison
#include <cassert>
#include <cstdio>
#include <cmath>
#include <set>
#include <string>
#include "appareils.h"
using namespace maison;

static bool proche(float a, float b) { return fabsf(a - b) < 0.01f; }

static Mesure lire(const char* json, Type type, uint16_t composant = 0, uint32_t ms = 1000, uint32_t heure = 0, Mesure m = {}) {
  JsonDocument d;
  assert(!deserializeJson(d, json));
  lireStatut(d.as<JsonObjectConst>(), m, type, composant, ms, heure);
  return m;
}

int main() {
  // ── Liste générée depuis le relevé ──
  assert(NB_APPAREILS == 42);
  assert(NB_PIECES == 8);
  assert(NB_IDS_CLOUD == 34);
  for (int p = 0; p < NB_PIECES; ++p) {
    int refs = 0;
    for (auto& a : APPAREILS) if (a.piece == p && a.reference) ++refs;
    assert(refs == 1);   // un capteur de référence par pièce
  }
  std::set<std::string> ids(IDS_CLOUD, IDS_CLOUD + NB_IDS_CLOUD);
  assert((int)ids.size() == NB_IDS_CLOUD);
  int radiateurs = 0, aConfirmer = 0;
  for (auto& a : APPAREILS) {
    assert(a.piece < NB_PIECES);
    if (a.type == appareil::RADIATEUR) {
      ++radiateurs;
      assert(*a.ip && a.composant >= 2200);           // lus par leur passerelle
      assert(!ids.count(a.idPropre));                  // jamais interrogés directement
    } else {
      assert(ids.count(a.idCloud));
    }
    if (a.confirmer) { ++aConfirmer; assert(commandable(a.type)); }
  }
  assert(radiateurs == 7);
  assert(aConfirmer == 3);   // Portail, Porte Garage, Chaudière

  // ── Relais Gen2 avec mesure de puissance et signal faible ──
  Mesure m = lire(R"({"switch:0":{"id":0,"output":true,"apower":42.5,"temperature":{"tC":48}},"wifi":{"rssi":-84}})",
                  appareil::RELAIS_MESURE);
  assert(m.relais == 1 && proche(m.puissance, 42.5f) && m.rssi == -84);
  assert(std::isnan(m.temp));   // la température interne du relais n'est pas celle de la pièce
  assert(alertes(APPAREILS[0], m, 1000) & A_SIGNAL);

  // Changement d'état daté
  m = lire(R"({"switch:0":{"output":false}})", appareil::RELAIS, 0, 2000, 1797000000, m);
  assert(m.relais == 0 && m.changement == 1797000000);

  // ── Ampoule Gen1 et ampoule Gen3 ──
  assert(lire(R"({"lights":[{"ison":false,"brightness":80}]})", appareil::AMPOULE).relais == 0);
  assert(lire(R"({"light:0":{"output":true,"brightness":50}})", appareil::AMPOULE).relais == 1);

  // ── H&T Gen3 : température, humidité, pile faible ──
  m = lire(R"({"temperature:0":{"id":0,"tC":19.4},"humidity:0":{"id":0,"rh":52.1},"devicepower:0":{"battery":{"V":2.6,"percent":18}}})",
           appareil::THERMO);
  assert(proche(m.temp, 19.4f) && proche(m.hum, 52.1f) && proche(m.bat, 18));
  Appareil pile{"Test", 0, appareil::THERMO, "x", "", "x", 3, 0, true, false, false};
  assert(alertes(pile, m, 1000) & A_PILE);

  // ── Capteur BLU vu par le cloud : grandeurs cherchées par leur nom ──
  m = lire(R"({"bthome":{"temperature":20.5,"humidity":40,"battery":90}})", appareil::THERMO);
  assert(proche(m.temp, 20.5f) && proche(m.hum, 40) && proche(m.bat, 90));

  // ── Détecteur de fumée ──
  m = lire(R"({"smoke:0":{"id":0,"alarm":true,"mute":false},"devicepower:0":{"battery":{"percent":95}}})", appareil::FUMEE);
  assert(m.fumee == 1 && (alertes(pile, m, 1000) & A_FUMEE));

  // ── Porte (format Gen2 et format cherché) ──
  assert(lire(R"({"window:0":{"open":true}})", appareil::PORTE).ouvert == 1);
  assert(lire(R"({"sensor":{"state":"closed"}})", appareil::PORTE).ouvert == 0);

  // ── Station météo BLU (format du cloud, repris du compagnon) ──
  m = lire(R"({"temperature:0":{"tC":8.5},"humidity:0":{"rh":81},"speed:0":{"value":5},"speed:1":{"value":10},)"
           R"("direction:0":{"value":270},"UV:0":{"value":2},"illuminance:0":{"lux":12000},"precipitation:0":{"value":3.2}})",
           appareil::METEO);
  assert(proche(m.temp, 8.5f) && proche(m.vent, 18) && proche(m.rafales, 36) && proche(m.dirVent, 270));
  assert(proche(m.uv, 2) && proche(m.lux, 12000) && proche(m.pluie, 3.2f));

  // ── Alarme du Wall Display (groupe virtuel) ──
  assert(lire(R"({"group:200":{"value":true}})", appareil::ALARME, 200).alarme == 1);
  assert(lire(R"({"boolean:200":{"value":false}})", appareil::ALARME, 200).alarme == 0);

  // ── Tête thermostatique lue par sa passerelle ──
  {
    JsonDocument d;
    deserializeJson(d, R"({"id":2200,"current_C":19.5,"target_C":21,"pos":40,"battery":85,"connected":true})");
    Mesure t;
    assert(lireTrv(d.as<JsonObjectConst>(), t, 500));
    assert(proche(t.temp, 19.5f) && proche(t.consigne, 21) && proche(t.vanne, 40) && proche(t.bat, 85) && t.enLigne);
    JsonDocument vide;
    deserializeJson(vide, R"({"id":2200})");
    Mesure u;
    assert(!lireTrv(vide.as<JsonObjectConst>(), u, 500) && !u.connu);
  }

  // ── Réponse groupée du cloud ──
  {
    JsonDocument d;
    deserializeJson(d, R"([{"id":"abc","type":"relay","gen":"G2","online":1,"status":{"switch:0":{"output":true}}},)"
                       R"({"id":"def","online":false,"status":{}},{"type":"sans id"}])");
    int vus = 0, enLigne = 0;
    int n = lireReponseCloud(d.as<JsonVariantConst>(), [&](const char* id, bool ok, JsonObjectConst st) {
      ++vus; if (ok) ++enLigne;
      if (!strcmp(id, "abc")) assert(st["switch:0"]["output"].as<bool>());
    });
    assert(n == 2 && vus == 2 && enLigne == 1);
  }

  // ── Valeurs anciennes : 5 minutes sur secteur, 2 heures sur pile ──
  {
    Appareil secteur{"Prise", 0, appareil::PRISE, "x", "", "x", 2, 0, false, false, false};
    Mesure v; v.connu = true; v.enLigne = true; v.majMs = 0;
    assert(!ancienne(secteur, v, 4 * 60 * 1000) && ancienne(secteur, v, 6 * 60 * 1000));
    assert(!ancienne(pile, v, 60 * 60 * 1000) && ancienne(pile, v, 3 * 60 * 60 * 1000));
    v.enLigne = false;
    assert(alertes(secteur, v, 1000) & A_HORS_LIGNE);
  }

  // ── Couleurs des températures (comme les yeux d'OSCAR) ──
  assert(couleurTemperature(12) == 0x6FA8DC && couleurTemperature(20) == 0x9FE1CB && couleurTemperature(27) == 0xF0A050);

  printf("test_maison : tout est bon\n");
  return 0;
}
