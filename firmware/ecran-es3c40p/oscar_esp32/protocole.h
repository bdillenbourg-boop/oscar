// ─────────────────────────────────────────────────────────────────────────────
//  OSCAR · décodage des commandes texte reçues du téléphone.
//  Une commande = une ligne : une lettre, un espace, des arguments.
//  Voir docs/protocole.md. Sans dépendance Arduino : testé sur ordinateur.
// ─────────────────────────────────────────────────────────────────────────────
#pragma once
#include <string>
#include <cstdlib>
#include <cstring>

namespace protocole {

enum class Type { Inconnue, Cible, Repos, Couple, Humeur, Dire, Minuteur, SupprMinuteur, Note, Heure, Ping };

struct Commande {
  Type type = Type::Inconnue;
  float a = 0, b = 0, c = 0;   // valeurs numériques
  long id = 0;                 // identifiant de minuteur
  std::string texte;           // libellé, phrase, note, humeur
};

// Lit un nombre et avance le curseur ; renvoie false si rien n'est lisible.
inline bool nombre(const char*& p, float& v) {
  while (*p == ' ') ++p;
  char* fin = nullptr; v = strtof(p, &fin);
  if (fin == p) return false;
  p = fin; return true;
}

inline std::string reste(const char* p) {
  while (*p == ' ') ++p;
  std::string s(p);
  while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
  return s;
}

inline Commande decoder(const std::string& ligne) {
  Commande c;
  if (ligne.empty()) return c;
  const char* p = ligne.c_str() + 1;
  float x;
  switch (ligne[0]) {
    case 'T':  // T <rotation°> <inclinaison°> <vitesse 1-100>
      if (nombre(p, c.a) && nombre(p, c.b)) {
        c.c = nombre(p, x) ? x : 50;
        c.type = Type::Cible;
      }
      break;
    case 'R': c.type = Type::Repos; break;
    case 'X': if (nombre(p, x)) { c.a = x; c.type = Type::Couple; } break;
    case 'E': c.texte = reste(p); c.type = Type::Humeur; break;
    case 'D': c.texte = reste(p); c.type = Type::Dire; break;
    case 'N': c.texte = reste(p); c.type = Type::Note; break;
    case 'P': c.type = Type::Ping; break;
    case 'H': if (nombre(p, x)) { c.a = x; c.type = Type::Heure; } break;
    case 'K': if (nombre(p, x)) { c.id = (long)x; c.type = Type::SupprMinuteur; } break;
    case 'M':  // M <id> <restant s> <total s> <libellé>
      if (nombre(p, x)) { c.id = (long)x;
        if (nombre(p, c.a) && nombre(p, c.b)) { c.texte = reste(p); c.type = Type::Minuteur; } }
      break;
  }
  return c;
}

// Conversion degrés → pas servo (4096 pas par tour), avec butées.
inline int degresVersPas(float deg, float mini, float maxi, int centre, int sens) {
  if (deg < mini) deg = mini;
  if (deg > maxi) deg = maxi;
  float pas = centre + sens * deg * 4096.0f / 360.0f;
  return (int)(pas + (pas >= 0 ? 0.5f : -0.5f));
}
inline float pasVersDegres(int pas, int centre, int sens) {
  return sens * (pas - centre) * 360.0f / 4096.0f;
}

}  // namespace protocole
