// ─────────────────────────────────────────────────────────────────────────────
//  OSCAR · le tableau de bord de la maison sur l'écran de la face (480 × 320).
//  Pages : Accueil (une tuile par pièce), une page par pièce, Alertes ; on passe
//  de l'une à l'autre en glissant à gauche ou à droite ; après Alertes vient le
//  réglage des servos. Fumée détectée : plein écran rouge, prioritaire.
//  Commandes : appui long sur une tuile (confirmation pour le portail, la porte
//  du garage et la chaudière) ; radiateurs : − et + pour la consigne (0,5 °C),
//  appui long pour un Boost de 30 minutes.
// ─────────────────────────────────────────────────────────────────────────────
#pragma once
#include "reseau.h"

namespace tableau {

using namespace maison;

constexpr int W = 480, H = 320;
constexpr int Y_CONTENU = 46, Y_BANDEAU = 290;
constexpr int PAGE_ACCUEIL = 0, PAGE_ALERTES = NB_PIECES + 1, NB_PAGES = NB_PIECES + 2;

// Palette sombre, lisible de loin
constexpr uint32_t FOND = 0x101113, CARTE = 0x1E2024, CARTE_ACTIVE = 0x3A3426, TRAIT = 0x34373C;
constexpr uint32_t TEXTE = 0xE8E6E1, DISCRET = 0x9A9EA4, ETEINT = 0x5C6066, MARCHE = 0xE0B060;
constexpr uint32_t ROUGE = 0xD0453A, ORANGE = 0xE08A3A, JAUNE = 0xD8C060, VERT = 0x8FD3B4;

enum class Retour : uint8_t { RIEN, SERVOS, COEUR };

struct Bandeau { bool telephone; reseau::Cloud cloud; bool wifi; };

// Nombre décimal à la française
inline String fr(float v, int dec = 1) {
  if (isnan(v)) return "--";
  String s = String(v, dec);
  s.replace(".", ",");
  return s;
}

inline const char* direction(float deg) {
  static const char* const D[] = {"N", "NE", "E", "SE", "S", "SO", "O", "NO"};
  if (isnan(deg)) return "";
  return D[((int)((deg + 22.5f) / 45.0f)) % 8];
}

inline int trouver(const char* nom) {
  for (int i = 0; i < NB_APPAREILS; ++i) if (!strcmp(APPAREILS[i].nom, nom)) return i;
  return -1;
}

inline int reference(int piece) {
  for (int i = 0; i < NB_APPAREILS; ++i) if (APPAREILS[i].piece == piece && APPAREILS[i].reference) return i;
  return -1;
}

class Tableau {
 public:
  int page = PAGE_ACCUEIL;

  void ouvrir(int p) { page = p; defil_ = 0; confirmer_ = -1; }

  // Fumée détectée et non acquittée : indice de l'appareil, sinon -1
  int fumee(const Mesure* m, uint32_t ms) const {
    if (acquitFumee_ && (int32_t)(acquitFumee_ - ms) > 0) return -1;
    for (int i = 0; i < NB_APPAREILS; ++i) if (m[i].fumee == 1) return i;
    return -1;
  }

  Retour toucher(const Appui& a, const Mesure* m, uint32_t ms) {
    // Plein écran fumée : un appui l'acquitte pour 5 minutes
    if (fumee(m, ms) >= 0) { if (a.tape()) acquitFumee_ = ms + 300000; return Retour::RIEN; }

    // Fenêtre de confirmation
    if (confirmer_ >= 0) {
      if (a.tape()) {
        if (a.y >= 200 && a.y < 260 && a.x >= 250 && a.x < 440) { reseau::demander(confirmer_, reseau::Ordre::BASCULER); attente_[confirmer_] = ms; }
        confirmer_ = -1;
      }
      return Retour::RIEN;
    }

    // Glissement horizontal : page suivante ou précédente ; vertical : défilement
    if (a.relache && a.glisse()) {
      if (abs(a.dx) > abs(a.dy)) {
        if (a.dx < 0) {
          if (page == PAGE_ALERTES) return Retour::SERVOS;
          ouvrir(page + 1);
        } else if (page > 0) ouvrir(page - 1);
        else return Retour::COEUR;
      } else {
        defil_ += a.dy < 0 ? 1 : -1;
        if (defil_ < 0) defil_ = 0;
        if (defil_ > defilMax_) defil_ = defilMax_;
      }
      return Retour::RIEN;
    }

    // Bandeau du haut : à gauche, retour à l'accueil ; à droite, retour au cœur
    if (a.tape() && a.y < Y_CONTENU) {
      if (a.x > W - 60) return Retour::COEUR;
      if (a.x < 200) ouvrir(PAGE_ACCUEIL);
      return Retour::RIEN;
    }

    if (page == PAGE_ACCUEIL) {
      if (a.tape()) {
        int p = pieceA(a.x, a.y);
        if (p >= 0) ouvrir(p + 1);
      }
      return Retour::RIEN;
    }

    if (page >= 1 && page <= NB_PIECES) {
      int k = tuileA(a.x, a.y);
      if (k < 0) return Retour::RIEN;
      int i = tuiles_[k];
      const Appareil& ap = APPAREILS[i];
      if (ap.type == appareil::RADIATEUR) {
        int bx, by, bw, bh;
        rectTuile(k, bx, by, bw, bh);
        if (a.tape() && a.x >= bx + bw - 96) {
          float c = isnan(m[i].consigne) ? 20 : m[i].consigne;
          c += a.x >= bx + bw - 48 ? 0.5f : -0.5f;
          reseau::demander(i, reseau::Ordre::CONSIGNE, c);
          attente_[i] = ms;
        } else if (a.long_) {
          reseau::demander(i, reseau::Ordre::BOOST);
          attente_[i] = ms;
        }
      } else if (commandable(ap.type) && a.long_) {
        if (ap.confirmer) confirmer_ = i;
        else { reseau::demander(i, reseau::Ordre::BASCULER); attente_[i] = ms; }
      }
    }
    return Retour::RIEN;
  }

  void dessiner(LGFX_Sprite& t, const Mesure* m, const Bandeau& b, reseau::Cloud cloud, uint32_t ms) {
    t.fillScreen(FOND);
    int f = fumee(m, ms);
    if (f >= 0) { pleinEcranFumee(t, f, ms); return; }
    if (page == PAGE_ACCUEIL) accueil(t, m, ms);
    else if (page == PAGE_ALERTES) alertes(t, m, cloud, ms);
    else pagePiece(t, page - 1, m, ms);
    bandeau(t, m, b);
    if (confirmer_ >= 0) confirmation(t, m);
  }

 private:
  int defil_ = 0, defilMax_ = 0, confirmer_ = -1;
  uint32_t acquitFumee_ = 0;
  uint32_t attente_[NB_APPAREILS] = {};
  int tuiles_[NB_APPAREILS];
  int nbTuiles_ = 0;

  // ── En-tête ──
  void entete(LGFX_Sprite& t, const char* titre, const char* droite = nullptr) {
    t.setFont(&fonts::efontJA_24);
    t.setTextDatum(textdatum_t::middle_left);
    t.setTextColor(TEXTE);
    t.drawString(titre, 12, 22);
    // Points de pagination
    int x0 = W - 60 - NB_PAGES * 11;
    for (int p = 0; p < NB_PAGES; ++p) t.fillCircle(x0 + p * 11, 22, p == page ? 4 : 2, p == page ? TEXTE : ETEINT);
    // Fermer : retour au cœur
    t.drawLine(W - 30, 14, W - 16, 28, DISCRET);
    t.drawLine(W - 30, 28, W - 16, 14, DISCRET);
    if (droite) {
      t.setFont(&fonts::efontJA_16);
      t.setTextDatum(textdatum_t::middle_right);
      t.setTextColor(DISCRET);
      t.drawString(droite, x0 - 12, 22);
    }
    t.drawFastHLine(0, 42, W, TRAIT);
  }

  // ── Bandeau permanent du bas ──
  void bandeau(LGFX_Sprite& t, const Mesure* m, const Bandeau& b) {
    t.fillRect(0, Y_BANDEAU, W, H - Y_BANDEAU, 0x17181B);
    t.drawFastHLine(0, Y_BANDEAU, W, TRAIT);
    t.setFont(&fonts::efontJA_16);
    t.setTextDatum(textdatum_t::middle_left);
    int ch = trouver("Chaudière");
    if (ch >= 0) {
      int r = m[ch].relais;
      t.fillCircle(14, 305, 6, r == 1 ? MARCHE : r == 0 ? ETEINT : TRAIT);
      t.setTextColor(r == 1 ? MARCHE : DISCRET);
      t.drawString(r == 1 ? "Chaudière en marche" : r == 0 ? "Chaudière arrêtée" : "Chaudière ?", 26, 305);
    }
    int ext = reference(NB_PIECES - 1);
    if (ext >= 0) {
      t.setTextDatum(textdatum_t::middle_center);
      t.setTextColor(couleurTemperature(m[ext].temp));
      t.drawString(("Ext. " + fr(m[ext].temp) + " °C").c_str(), 276, 305);
    }
    // Téléphone et cloud
    t.setTextDatum(textdatum_t::middle_right);
    t.setTextColor(b.cloud == reseau::Cloud::OK ? VERT : b.cloud == reseau::Cloud::CLE_REFUSEE ? ROUGE : DISCRET);
    t.drawString(!b.wifi ? "sans Wi-Fi" : b.cloud == reseau::Cloud::OK ? "cloud" : b.cloud == reseau::Cloud::CLE_REFUSEE ? "clé refusée" : "cloud ?", W - 40, 305);
    t.fillCircle(W - 22, 305, 6, b.telephone ? VERT : ROUGE);
  }

  // ── Accueil : une tuile par pièce ──
  void rectPiece(int p, int& x, int& y, int& w, int& h) const {
    w = 230; h = 56;
    x = 8 + (p % 2) * 236;
    y = Y_CONTENU + 6 + (p / 2) * 60;
  }
  int pieceA(int32_t x, int32_t y) const {
    for (int p = 0; p < NB_PIECES; ++p) {
      int bx, by, bw, bh; rectPiece(p, bx, by, bw, bh);
      if (x >= bx && x < bx + bw && y >= by && y < by + bh) return p;
    }
    return -1;
  }

  void accueil(LGFX_Sprite& t, const Mesure* m, uint32_t ms) {
    entete(t, "Maison");
    for (int p = 0; p < NB_PIECES; ++p) {
      int x, y, w, h; rectPiece(p, x, y, w, h);
      t.fillRoundRect(x, y, w, h, 8, CARTE);
      t.setFont(&fonts::efontJA_16);
      t.setTextDatum(textdatum_t::top_left);
      t.setTextColor(DISCRET);
      t.drawString(PIECES[p], x + 10, y + 6);
      int r = reference(p);
      if (r >= 0) {
        const Mesure& mr = m[r];
        bool vieux = ancienne(APPAREILS[r], mr, ms) || !mr.connu;
        t.setFont(&fonts::efontJA_24);
        t.setTextColor(vieux ? ETEINT : couleurTemperature(mr.temp));
        t.drawString((fr(mr.temp) + "°").c_str(), x + 10, y + 26);
        if (!isnan(mr.hum)) {
          t.setFont(&fonts::efontJA_16);
          t.setTextColor(vieux ? ETEINT : DISCRET);
          t.drawString((fr(mr.hum, 0) + " %").c_str(), x + 100, y + 32);
        }
      }
      // Pastilles d'alerte de la pièce
      uint16_t al = 0;
      for (int i = 0; i < NB_APPAREILS; ++i) if (APPAREILS[i].piece == p) al |= maison::alertes(APPAREILS[i], m[i], ms);
      int px = x + w - 14;
      auto pastille = [&](uint16_t bit, uint32_t c) { if (al & bit) { t.fillCircle(px, y + h - 14, 6, c); px -= 16; } };
      pastille(A_FUMEE, ROUGE);
      pastille(A_OUVERT, ORANGE);
      pastille(A_PILE, JAUNE);
      pastille(A_HORS_LIGNE, 0x9A5048);
      pastille(A_ANCIENNE, ETEINT);
    }
  }

  // ── Page d'une pièce ──
  void rectTuile(int k, int& x, int& y, int& w, int& h) const {
    w = 230; h = 54;
    x = 8 + (k % 2) * 236;
    y = 104 + (k / 2 - defil_) * 60;
  }
  int tuileA(int32_t x, int32_t y) const {
    for (int k = 0; k < nbTuiles_; ++k) {
      int bx, by, bw, bh; rectTuile(k, bx, by, bw, bh);
      if (by < 100 || by + bh > Y_BANDEAU) continue;
      if (x >= bx && x < bx + bw && y >= by && y < by + bh) return k;
    }
    return -1;
  }

  void pagePiece(LGFX_Sprite& t, int p, const Mesure* m, uint32_t ms) {
    entete(t, PIECES[p]);
    int r = reference(p);
    // Température de référence en grand
    if (r >= 0) {
      const Mesure& mr = m[r];
      bool vieux = ancienne(APPAREILS[r], mr, ms) || !mr.connu;
      t.setFont(&fonts::efontJA_24);
      t.setTextSize(2);
      t.setTextDatum(textdatum_t::middle_left);
      t.setTextColor(vieux ? ETEINT : couleurTemperature(mr.temp));
      t.drawString((fr(mr.temp) + "°").c_str(), 12, 74);
      t.setTextSize(1);
      t.setFont(&fonts::efontJA_16);
      t.setTextColor(vieux ? ETEINT : DISCRET);
      String d = isnan(mr.hum) ? String("") : fr(mr.hum, 0) + " % d’humidité";
      if (APPAREILS[r].type == appareil::METEO && !isnan(mr.ressenti)) d += " · ressenti " + fr(mr.ressenti) + "°";
      if (vieux && mr.connu) d += " · ancienne";
      t.drawString(d.c_str(), 180, 74);
    }
    // Tuiles des appareils (le capteur de référence est déjà en haut, sauf la station météo)
    nbTuiles_ = 0;
    for (int i = 0; i < NB_APPAREILS; ++i) {
      const Appareil& a = APPAREILS[i];
      if (a.piece != p) continue;
      if (a.reference && a.type != appareil::METEO) continue;
      tuiles_[nbTuiles_++] = i;
    }
    int lignes = (nbTuiles_ + 1) / 2;
    defilMax_ = lignes > 3 ? lignes - 3 : 0;
    if (defil_ > defilMax_) defil_ = defilMax_;
    for (int k = 0; k < nbTuiles_; ++k) {
      int x, y, w, h; rectTuile(k, x, y, w, h);
      if (y < 100 || y + h > Y_BANDEAU) continue;
      tuile(t, tuiles_[k], m[tuiles_[k]], x, y, w, h, ms);
    }
    // Flèches de défilement
    if (defil_ > 0) t.fillTriangle(W / 2 - 8, 100, W / 2 + 8, 100, W / 2, 94, DISCRET);
    if (defil_ < defilMax_) t.fillTriangle(W / 2 - 8, Y_BANDEAU - 6, W / 2 + 8, Y_BANDEAU - 6, W / 2, Y_BANDEAU, DISCRET);
  }

  void tuile(LGFX_Sprite& t, int i, const Mesure& m, int x, int y, int w, int h, uint32_t ms) {
    const Appareil& a = APPAREILS[i];
    bool vieux = !m.connu || ancienne(a, m, ms);
    bool allume = commandable(a.type) && m.relais == 1;
    t.fillRoundRect(x, y, w, h, 8, allume ? CARTE_ACTIVE : CARTE);
    if (m.fumee == 1) t.drawRoundRect(x, y, w, h, 8, ROUGE);
    t.setFont(&fonts::efontJA_16);
    t.setTextDatum(textdatum_t::top_left);
    t.setTextColor(DISCRET);
    t.drawString(a.nom, x + 10, y + 5);

    String v, d;
    uint32_t c = vieux ? ETEINT : TEXTE;
    switch (a.type) {
      case appareil::THERMO:
        v = fr(m.temp) + "° · " + fr(m.hum, 0) + " %";
        c = vieux ? ETEINT : couleurTemperature(m.temp);
        break;
      case appareil::METEO:
        v = "Vent " + fr(m.vent, 0) + " km/h " + direction(m.dirVent);
        d = "rafales " + fr(m.rafales, 0) + " · pluie " + fr(m.pluie) + " mm · UV " + fr(m.uv, 0);
        break;
      case appareil::RADIATEUR:
        v = fr(m.temp) + "° → " + fr(m.consigne);
        d = "vanne " + fr(m.vanne, 0) + " %";
        if (reseau::boostJusqua[i] && (int32_t)(reseau::boostJusqua[i] - ms) > 0)
          d += " · Boost " + String((reseau::boostJusqua[i] - ms) / 60000 + 1) + " min";
        c = vieux ? ETEINT : couleurTemperature(m.temp);
        break;
      case appareil::RELAIS: case appareil::RELAIS_MESURE: case appareil::PRISE:
      case appareil::AMPOULE: case appareil::ECRAN_MURAL:
        v = m.relais == 1 ? "Marche" : m.relais == 0 ? "Arrêt" : "?";
        if (!isnan(m.puissance) && m.relais == 1) v += " · " + fr(m.puissance, 0) + " W";
        if (a.type == appareil::ECRAN_MURAL && !isnan(m.temp)) v += " · " + fr(m.temp) + "°";
        if (m.changement) {
          time_t tc = m.changement; struct tm l; localtime_r(&tc, &l);
          char b[24]; snprintf(b, sizeof b, "depuis %d h %02d", l.tm_hour, l.tm_min);
          d = b;
        }
        c = vieux ? ETEINT : m.relais == 1 ? MARCHE : TEXTE;
        break;
      case appareil::FUMEE:
        v = m.fumee == 1 ? "FUMÉE !" : m.fumee == 0 ? "Pas de fumée" : "?";
        c = m.fumee == 1 ? ROUGE : c;
        break;
      case appareil::PORTE:
        v = m.ouvert == 1 ? "Ouvert" : m.ouvert == 0 ? "Fermé" : "?";
        c = m.ouvert == 1 ? ORANGE : c;
        break;
      case appareil::ALARME:
        v = m.alarme == 1 ? "Activée" : m.alarme == 0 ? "Désactivée" : "?";
        break;
      case appareil::BOUTON:
        v = "Télécommande";
        break;
      default:
        v = m.connu ? (m.enLigne ? "En ligne" : "Hors ligne") : "?";
        c = m.connu && !m.enLigne ? ROUGE : c;
        break;
    }
    if (m.connu && !m.enLigne && a.type != appareil::PASSERELLE && a.type != appareil::CAMERA) { v = "Hors ligne"; c = 0x9A5048; }
    if (!m.connu) v = "pas encore lu";
    if (a.pile && !isnan(m.bat)) d += (d.length() ? " · pile " : "pile ") + fr(m.bat, 0) + " %";
    if (m.rssi && m.rssi < SIGNAL_FAIBLE) d += (d.length() ? " · " : "") + String("signal faible");
    if (m.connu && vieux) d += (d.length() ? " · " : "") + String("ancienne");
    if (attente_[i] && ms - attente_[i] < 4000) d = "envoi…";

    t.setFont(&fonts::efontJA_16);
    t.setTextColor(c);
    t.drawString(v.c_str(), x + 10, y + 23);
    if (d.length()) {
      t.setTextColor(!isnan(m.bat) && m.bat < PILE_FAIBLE ? JAUNE : ETEINT);
      t.setClipRect(x + 6, y, w - 12, h);
      t.drawString(d.c_str(), x + 10, y + 39);
      t.clearClipRect();
    }
    if (a.type == appareil::RADIATEUR) {
      for (int b = 0; b < 2; ++b) {
        int bx = x + w - 96 + b * 48;
        t.fillRoundRect(bx + 4, y + 8, 40, h - 16, 6, TRAIT);
        t.setFont(&fonts::efontJA_24);
        t.setTextDatum(textdatum_t::middle_center);
        t.setTextColor(TEXTE);
        t.drawString(b ? "+" : "-", bx + 24, y + h / 2);
      }
      t.setTextDatum(textdatum_t::top_left);
    }
    if (commandable(a.type) && a.confirmer) {
      t.setFont(&fonts::efontJA_16);
      t.setTextDatum(textdatum_t::top_right);
      t.setTextColor(ETEINT);
      t.drawString("appui long", x + w - 8, y + 5);
      t.setTextDatum(textdatum_t::top_left);
    }
  }

  // ── Alertes ──
  void alertes(LGFX_Sprite& t, const Mesure* m, reseau::Cloud cloud, uint32_t ms) {
    entete(t, "Alertes");
    t.setFont(&fonts::efontJA_16);
    t.setTextDatum(textdatum_t::top_left);
    int y = Y_CONTENU + 6 - defil_ * 22 * 4, n = 0;
    auto ligne = [&](uint32_t c, const String& s) {
      if (y >= Y_CONTENU && y < Y_BANDEAU - 20) {
        t.fillCircle(18, y + 8, 5, c);
        t.setTextColor(TEXTE);
        t.drawString(s.c_str(), 32, y);
      }
      y += 22; ++n;
    };
    if (cloud == reseau::Cloud::CLE_REFUSEE) ligne(ROUGE, "Clé cloud Shelly à renouveler (page de réglages)");
    if (cloud == reseau::Cloud::NON_CONFIGURE) ligne(ORANGE, String("Clé cloud à saisir sur http://") + reseau::adresseIP);
    for (int i = 0; i < NB_APPAREILS; ++i) {
      const Appareil& a = APPAREILS[i];
      uint16_t al = maison::alertes(a, m[i], ms);
      String nom = String(PIECES[a.piece]) + " · " + a.nom + " : ";
      if (al & A_FUMEE) ligne(ROUGE, nom + "fumée détectée");
      if (al & A_OUVERT) ligne(ORANGE, nom + "ouvert");
      if (al & A_PILE) ligne(JAUNE, nom + "pile faible (" + fr(m[i].bat, 0) + " %)");
      if (al & A_HORS_LIGNE) ligne(0x9A5048, nom + "hors ligne");
      if (al & A_SIGNAL) ligne(ETEINT, nom + "signal Wi-Fi faible (" + String(m[i].rssi) + " dBm)");
      if (al & A_ANCIENNE) ligne(ETEINT, nom + "valeur ancienne");
    }
    if (!n) { t.setTextColor(VERT); t.drawString("Rien à signaler.", 32, Y_CONTENU + 6); }
    int lignesVisibles = (Y_BANDEAU - Y_CONTENU - 20) / 22;
    defilMax_ = n > lignesVisibles ? (n - lignesVisibles + 3) / 4 : 0;
  }

  // ── Fumée : plein écran rouge ──
  void pleinEcranFumee(LGFX_Sprite& t, int i, uint32_t ms) {
    bool clair = (ms / 500) % 2;
    t.fillScreen(clair ? 0xB02020 : 0x701010);
    t.setTextDatum(textdatum_t::middle_center);
    t.setFont(&fonts::efontJA_24);
    t.setTextSize(3);
    t.setTextColor(0xFFFFFF);
    t.drawString("FUMÉE", W / 2, 110);
    t.setTextSize(1);
    t.drawString((String(PIECES[APPAREILS[i].piece]) + " · " + APPAREILS[i].nom).c_str(), W / 2, 190);
    t.setFont(&fonts::efontJA_16);
    t.drawString("Toucher l’écran pour masquer 5 minutes", W / 2, 260);
  }

  // ── Confirmation d'une commande sensible ──
  void confirmation(LGFX_Sprite& t, const Mesure* m) {
    const Appareil& a = APPAREILS[confirmer_];
    t.fillRoundRect(30, 70, W - 60, 200, 12, 0x24262B);
    t.drawRoundRect(30, 70, W - 60, 200, 12, MARCHE);
    t.setFont(&fonts::efontJA_24);
    t.setTextDatum(textdatum_t::middle_center);
    t.setTextColor(TEXTE);
    t.drawString(a.nom, W / 2, 110);
    t.setFont(&fonts::efontJA_16);
    t.setTextColor(DISCRET);
    const char* q = m[confirmer_].relais == 1 ? "Arrêter ?" : "Mettre en marche ?";
    if (!strcmp(a.nom, "Portail") || !strcmp(a.nom, "Porte Garage")) q = "Actionner ?";
    t.drawString(q, W / 2, 150);
    t.fillRoundRect(40, 200, 190, 60, 10, TRAIT);
    t.fillRoundRect(250, 200, 190, 60, 10, 0x6A5530);
    t.setFont(&fonts::efontJA_24);
    t.setTextColor(TEXTE);
    t.drawString("Annuler", 135, 230);
    t.drawString("Confirmer", 345, 230);
  }
};

}  // namespace tableau
