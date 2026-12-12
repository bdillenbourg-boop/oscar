// ─────────────────────────────────────────────────────────────────────────────
//  OSCAR · adresses de l'API locale des prises Shelly et lecture de leur état.
//  Génération 1 : /relay/<canal>?turn=on|off|toggle      → « "ison":true »
//  Génération 2 et suivantes : /rpc/Switch.Set, Switch.Toggle, Switch.GetStatus → « "output":true »
//  Sans dépendance Arduino : testé sur ordinateur (tests/test_esp32.cpp).
// ─────────────────────────────────────────────────────────────────────────────
#pragma once
#include <string>
#include <cstring>

namespace shelly {

struct Requetes {
  std::string ordre;   // requête d'action (vide pour une simple lecture)
  std::string etat;    // requête de lecture de l'état
};

// action : "on", "off", "toggle" ou "etat"
inline Requetes requetes(int generation, int canal, const std::string& action) {
  const std::string c = std::to_string(canal);
  Requetes r;
  if (generation == 1) {
    r.etat = "/relay/" + c;
    if (action == "on" || action == "off" || action == "toggle") r.ordre = "/relay/" + c + "?turn=" + action;
  } else {
    r.etat = "/rpc/Switch.GetStatus?id=" + c;
    if (action == "on") r.ordre = "/rpc/Switch.Set?id=" + c + "&on=true";
    else if (action == "off") r.ordre = "/rpc/Switch.Set?id=" + c + "&on=false";
    else if (action == "toggle") r.ordre = "/rpc/Switch.Toggle?id=" + c;
  }
  return r;
}

// Renvoie 1 (allumé), 0 (éteint) ou -1 (réponse illisible)
inline int lireEtat(int generation, const std::string& reponse) {
  const char* cle = generation == 1 ? "\"ison\"" : "\"output\"";
  size_t i = reponse.find(cle);
  if (i == std::string::npos) return -1;
  i = reponse.find(':', i);
  if (i == std::string::npos) return -1;
  while (++i < reponse.size() && reponse[i] == ' ') {}
  if (reponse.compare(i, 4, "true") == 0) return 1;
  if (reponse.compare(i, 5, "false") == 0) return 0;
  return -1;
}

}  // namespace shelly
