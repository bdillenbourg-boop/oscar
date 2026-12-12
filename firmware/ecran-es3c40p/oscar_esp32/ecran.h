// ─────────────────────────────────────────────────────────────────────────────
//  OSCAR · écran 4 pouces de la face (ES3C40P, ST7796S 480 × 320, FT6336U)
//  Affiche l'heure, les minuteurs d'atelier, la note épinglée et la dernière
//  phrase d'OSCAR. Un appui sur un minuteur l'arrête.
// ─────────────────────────────────────────────────────────────────────────────
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"

class LGFX_ES3C40P : public lgfx::LGFX_Device {
  lgfx::Panel_ST7796 panel_;
  lgfx::Bus_SPI bus_;
  lgfx::Light_PWM lumiere_;
  lgfx::Touch_FT5x06 tactile_;

 public:
  LGFX_ES3C40P() {
    { auto c = bus_.config();
      c.spi_host = SPI2_HOST; c.spi_mode = 0;
      c.freq_write = 40000000; c.freq_read = 16000000;
      c.pin_sclk = LCD_SCLK; c.pin_mosi = LCD_MOSI; c.pin_miso = LCD_MISO; c.pin_dc = LCD_DC;
      c.dma_channel = SPI_DMA_CH_AUTO;
      bus_.config(c); panel_.setBus(&bus_); }
    { auto c = panel_.config();
      c.pin_cs = LCD_CS; c.pin_rst = LCD_RST; c.pin_busy = -1;
      c.panel_width = 320; c.panel_height = 480;
      c.invert = true;           // dalle IPS
      c.rgb_order = false; c.readable = true; c.bus_shared = false;
      panel_.config(c); }
    { auto c = lumiere_.config();
      c.pin_bl = LCD_BL; c.invert = false; c.freq = 44100; c.pwm_channel = 7;
      lumiere_.config(c); panel_.setLight(&lumiere_); }
    { auto c = tactile_.config();
      c.x_min = 0; c.x_max = 319; c.y_min = 0; c.y_max = 479;
      c.pin_int = TOUCH_INT; c.pin_rst = TOUCH_RST; c.bus_shared = false;
      c.offset_rotation = 0;
      c.i2c_port = 0; c.i2c_addr = 0x38; c.pin_sda = TOUCH_SDA; c.pin_scl = TOUCH_SCL; c.freq = 400000;
      tactile_.config(c); panel_.setTouch(&tactile_); }
    setPanel(&panel_);
  }
};

// Couleurs de la charte MAISON SIGNÉ, adaptées à l'écran sombre
namespace teinte {
  constexpr uint32_t FOND = 0x111111, CARTE = 0x1E1D1B, TRAIT = 0x34312C;
  constexpr uint32_t OR = 0x9C7A3C, OR_CLAIR = 0xC9A45F, TEXTE = 0xECEAE4, DISCRET = 0xA8A49B;
  constexpr uint32_t MENTHE = 0x9FE1CB, ALERTE = 0xB26A00, CRITIQUE = 0xC62828;
}

struct MinuteurAffiche {
  long id = 0;
  bool actif = false;
  uint32_t finMs = 0;      // instant de fin (millis)
  uint32_t totalS = 0;
  char libelle[48] = "";
};

struct EtatEcran {
  bool connecte = false;
  bool heureConnue = false;
  float tension = 0;
  int temperature = 0;
  bool alerte = false;
  char humeur[24] = "";
  char note[120] = "";
  char phrase[160] = "";
  static const int NB_MINUTEURS = 3;
  MinuteurAffiche minuteurs[NB_MINUTEURS];
};

// ── Page de réglage des servos (appui long sur le bandeau de l'écran principal) ──
enum class Action : uint8_t { Rien, OngletInclinaison, OngletRotation, Fermer, Moins10, Moins1, Plus1, Plus10,
                              Couple, Origine, Sens, ButeeBasse, ButeeHaute, Tester };

struct Bouton { int16_t x, y, w, h; Action action; };

// Ce que la page affiche ; rempli par oscar.cpp
struct VueReglage {
  bool inclinaison = true;      // onglet choisi
  bool present = false;         // le servo répond
  float angle = 0;              // angle mesuré, par rapport à l'origine (deg)
  float cible = 0;
  int32_t pas = 0;              // position brute (0 à 4095)
  int centre = 2048;            // origine, en pas
  int sens = 1;
  float mini = 0, maxi = 0;     // butées (deg)
  bool couple = true;
  bool test = false;            // essai des butées en cours
  char message[64] = "";
};

// ── Menu et page de luminosité ──
enum class Choix : uint8_t { Rien, Infos, Reglage, Lumiere, Retour, Moins, Plus, Nuit, Maison };
struct Tuile { int16_t x, y, w, h; Choix choix; const char* titre; const char* detail; };

// Un appui sur l'écran tactile.
//  nouveau : le doigt vient de se poser (x, y) ; long_ : signalé une fois après 0,7 s ;
//  relache : le doigt vient de se lever ; x0, y0 : point de départ ; dx, dy : déplacement total.
struct Appui {
  bool nouveau = false, long_ = false, relache = false;
  int32_t x = 0, y = 0, x0 = 0, y0 = 0, dx = 0, dy = 0;
  uint32_t duree = 0;
  bool glisse() const { return abs(dx) > 40 || abs(dy) > 40; }
  bool tape() const { return relache && !glisse() && duree < 700; }
};

class Ecran {
 public:
  // Boutons de la page de réglage (écran 480 × 320 en paysage)
  static constexpr Bouton BOUTONS[] = {
    {150, 6, 116, 32, Action::OngletInclinaison}, {272, 6, 100, 32, Action::OngletRotation}, {384, 6, 88, 32, Action::Fermer},
    {10, 142, 110, 50, Action::Moins10}, {128, 142, 110, 50, Action::Moins1}, {246, 142, 110, 50, Action::Plus1}, {364, 142, 106, 50, Action::Plus10},
    {10, 200, 148, 52, Action::Couple}, {166, 200, 148, 52, Action::Origine}, {322, 200, 148, 52, Action::Sens},
    {10, 260, 148, 52, Action::ButeeBasse}, {166, 260, 148, 52, Action::ButeeHaute}, {322, 260, 148, 52, Action::Tester},
  };

  static Action actionA(int32_t x, int32_t y) {
    for (auto& b : BOUTONS) if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return b.action;
    return Action::Rien;
  }

  // Lit le tactile : « nouveau » au moment où le doigt se pose, « long_ » une fois après 2 s d'appui.
  Appui lireAppui() {
    Appui a;
    int32_t x, y;
    bool touche = lcd_.getTouch(&x, &y);
    if (!touche) {
      // Le contrôleur perd parfois le doigt une image : on attend 60 ms avant de conclure
      if (appuye_ && millis() - dernierContact_ > 60) {
        appuye_ = false;
        a.relache = true;
        a.x = derX_; a.y = derY_; a.x0 = x0_; a.y0 = y0_;
        a.dx = derX_ - x0_; a.dy = derY_ - y0_;
        a.duree = millis() - debutAppui_;
        a.long_ = false;
      }
      return a;
    }
    dernierContact_ = millis();
    derX_ = x; derY_ = y;
    a.x = x; a.y = y;
    if (!appuye_) { appuye_ = true; debutAppui_ = millis(); longSignale_ = false; x0_ = x; y0_ = y; a.nouveau = true; }
    else if (!longSignale_ && millis() - debutAppui_ > 700 && abs(x - x0_) < 25 && abs(y - y0_) < 25) { longSignale_ = true; a.long_ = true; }
    a.x0 = x0_; a.y0 = y0_; a.dx = x - x0_; a.dy = y - y0_; a.duree = millis() - debutAppui_;
    return a;
  }
  bool appuiLongSignale() const { return longSignale_; }

  // Minuteur affiché à la hauteur y, ou 0
  static long minuteurA(const EtatEcran& e, int32_t y) {
    for (int i = 0; i < EtatEcran::NB_MINUTEURS; ++i) {
      int y0 = Y_MINUTEURS + i * H_CARTE;
      if (e.minuteurs[i].actif && y >= y0 && y < y0 + H_CARTE - 6) return e.minuteurs[i].id;
    }
    return 0;
  }

  static constexpr Tuile MENU[] = {
    {12, 56, 148, 118, Choix::Maison, "Maison", "Pièces, Shelly"},
    {166, 56, 148, 118, Choix::Infos, "Infos", "Heure, tension"},
    {320, 56, 148, 118, Choix::Reglage, "Servos", "Origine, butées"},
    {12, 186, 148, 118, Choix::Lumiere, "Luminosité", "Jour, nuit"},
    {320, 186, 148, 118, Choix::Retour, "Retour", "Au cœur"},
  };
  static constexpr Tuile LUMIERE[] = {
    {16, 200, 140, 104, Choix::Moins, "-", ""},
    {170, 200, 140, 104, Choix::Nuit, "Nuit", ""},
    {324, 200, 140, 104, Choix::Plus, "+", ""},
    {372, 6, 100, 32, Choix::Retour, "Retour", ""},
  };

  template <size_t N>
  static Choix choixA(const Tuile (&tuiles)[N], int32_t x, int32_t y) {
    for (auto& b : tuiles) if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return b.choix;
    return Choix::Rien;
  }

  LGFX_Sprite& toile() { return toile_; }
  bool pret() const { return pret_; }
  void pousser() { if (pret_) toile_.pushSprite(&lcd_, 0, 0); }
  void luminosite(uint8_t v) { lcd_.setBrightness(v); }

  void dessinerMenu() {
    if (!pret_) return;
    auto& t = toile_;
    t.fillScreen(teinte::FOND);
    titre("Menu");
    for (auto& b : MENU) {
      t.fillRoundRect(b.x, b.y, b.w, b.h, 10, b.choix == Choix::Retour ? teinte::FOND : teinte::CARTE);
      t.drawRoundRect(b.x, b.y, b.w, b.h, 10, b.choix == Choix::Retour ? teinte::TRAIT : teinte::OR);
      t.setTextDatum(textdatum_t::middle_center);
      t.setFont(&fonts::efontJA_24);
      t.setTextColor(teinte::TEXTE);
      t.drawString(b.titre, b.x + b.w / 2, b.y + b.h / 2 - 14);
      t.setFont(&fonts::efontJA_16);
      t.setTextColor(teinte::DISCRET);
      t.drawString(b.detail, b.x + b.w / 2, b.y + b.h / 2 + 20);
    }
    t.pushSprite(&lcd_, 0, 0);
  }

  void dessinerLumiere(uint8_t niveau, bool nuit) {
    if (!pret_) return;
    auto& t = toile_;
    const int W = t.width();
    t.fillScreen(teinte::FOND);
    titre("Luminosité");
    // Jauge
    int larg = (W - 64) * niveau / 255;
    t.fillRoundRect(32, 100, W - 64, 40, 8, teinte::CARTE);
    t.fillRoundRect(32, 100, larg, 40, 8, nuit ? 0x6A4E22 : teinte::OR);
    char s[24]; snprintf(s, sizeof s, "%d %%", niveau * 100 / 255);
    t.setFont(&fonts::efontJA_24);
    t.setTextDatum(textdatum_t::middle_center);
    t.setTextColor(teinte::TEXTE);
    t.drawString(s, W / 2, 166);
    for (auto& b : LUMIERE) {
      bool actif = b.choix == Choix::Nuit && nuit;
      t.fillRoundRect(b.x, b.y, b.w, b.h, 10, actif ? teinte::OR : teinte::CARTE);
      t.drawRoundRect(b.x, b.y, b.w, b.h, 10, teinte::TRAIT);
      t.setFont(b.h > 40 ? &fonts::efontJA_24 : &fonts::efontJA_16);
      if (b.choix == Choix::Moins || b.choix == Choix::Plus) t.setTextSize(2);
      t.setTextColor(actif ? teinte::FOND : teinte::TEXTE);
      t.drawString(b.titre, b.x + b.w / 2, b.y + b.h / 2);
      t.setTextSize(1);
    }
    t.pushSprite(&lcd_, 0, 0);
  }

  void dessinerReglage(const VueReglage& v) {
    if (!pret_) return;
    auto& t = toile_;
    const int W = t.width();
    t.fillScreen(teinte::FOND);
    t.setFont(&fonts::efontJA_24);
    t.setTextDatum(textdatum_t::middle_left);
    t.setTextColor(teinte::OR);
    t.drawString("Réglage", 12, 22);
    for (auto& b : BOUTONS) {
      const char* txt = ""; bool actif = false; bool fort = false;
      char tmp[24];
      switch (b.action) {
        case Action::OngletInclinaison: txt = "Inclinaison"; actif = v.inclinaison; break;
        case Action::OngletRotation: txt = "Rotation"; actif = !v.inclinaison; break;
        case Action::Fermer: txt = "Fermer"; break;
        case Action::Moins10: txt = "-10°"; break;
        case Action::Moins1: txt = "-1°"; break;
        case Action::Plus1: txt = "+1°"; break;
        case Action::Plus10: txt = "+10°"; break;
        case Action::Couple: txt = v.couple ? "Relâcher" : "Bloquer"; actif = !v.couple; break;
        case Action::Origine: txt = "Origine ici"; fort = true; break;
        case Action::Sens: txt = "Inverser sens"; break;
        case Action::ButeeBasse: snprintf(tmp, sizeof tmp, "Butée basse"); txt = tmp; break;
        case Action::ButeeHaute: txt = "Butée haute"; break;
        case Action::Tester: txt = v.test ? "Arrêter" : "Tester"; actif = v.test; break;
        default: break;
      }
      uint32_t fond = actif ? teinte::OR : (fort ? 0x2C4A40 : teinte::CARTE);
      t.fillRoundRect(b.x, b.y, b.w, b.h, 8, fond);
      t.drawRoundRect(b.x, b.y, b.w, b.h, 8, teinte::TRAIT);
      t.setFont(b.h < 40 ? &fonts::efontJA_16 : &fonts::efontJA_16);
      t.setTextDatum(textdatum_t::middle_center);
      t.setTextColor(actif ? teinte::FOND : teinte::TEXTE);
      t.drawString(txt, b.x + b.w / 2, b.y + b.h / 2);
    }
    t.drawFastHLine(0, 44, W, teinte::OR);

    // Angle mesuré, en grand
    char b[48];
    t.setTextDatum(textdatum_t::middle_left);
    t.setFont(&fonts::efontJA_24);
    t.setTextSize(2);
    t.setTextColor(v.present ? teinte::MENTHE : teinte::CRITIQUE);
    if (v.present) snprintf(b, sizeof b, "%+.1f°", v.angle); else snprintf(b, sizeof b, "absent");
    t.drawString(b, 12, 84);
    t.setTextSize(1);

    // Détails
    t.setFont(&fonts::efontJA_16);
    t.setTextColor(teinte::DISCRET);
    t.setTextDatum(textdatum_t::top_left);
    snprintf(b, sizeof b, "Position %ld pas · origine %d", (long)v.pas, v.centre); t.drawString(b, 230, 54);
    snprintf(b, sizeof b, "Butées %+.0f° à %+.0f°", v.mini, v.maxi);              t.drawString(b, 230, 74);
    snprintf(b, sizeof b, "Sens %s · couple %s", v.sens > 0 ? "normal" : "inversé", v.couple ? "actif" : "relâché");
    t.drawString(b, 230, 94);
    t.setTextColor(teinte::OR_CLAIR);
    t.drawString(v.message, 12, 118);
    t.pushSprite(&lcd_, 0, 0);
  }
  void begin() {
    lcd_.init();
    lcd_.setRotation(ECRAN_ROTATION);
    lcd_.setBrightness(200);
    toile_.setPsram(true);
    toile_.setColorDepth(16);
    pret_ = toile_.createSprite(lcd_.width(), lcd_.height()) != nullptr;
    if (!pret_) lcd_.fillScreen(teinte::FOND);
  }

  void dessiner(const EtatEcran& e) {
    if (!pret_) return;
    auto& t = toile_;
    const int W = t.width();
    t.fillScreen(teinte::FOND);

    // Bandeau
    t.setFont(&fonts::efontJA_24);
    t.setTextDatum(textdatum_t::middle_left);
    t.setTextColor(teinte::OR);
    t.drawString("OSCAR", 14, 22);
    t.setTextDatum(textdatum_t::middle_center);
    t.setTextColor(teinte::TEXTE);
    t.drawString(heure(false).c_str(), W / 2, 22);
    t.fillCircle(W - 20, 22, 7, e.connecte ? teinte::MENTHE : teinte::CRITIQUE);
    if (e.tension > 0) {
      char v[16]; snprintf(v, sizeof v, "%.1f V", e.tension);
      t.setFont(&fonts::efontJA_16);
      t.setTextDatum(textdatum_t::middle_right);
      t.setTextColor(e.alerte ? teinte::ALERTE : teinte::DISCRET);
      t.drawString(v, W - 36, 22);
    }
    t.drawFastHLine(0, 44, W, teinte::OR);

    // Minuteurs, ou grande horloge s'il n'y en a aucun
    int nb = 0;
    for (int i = 0; i < EtatEcran::NB_MINUTEURS; ++i) if (e.minuteurs[i].actif) ++nb;
    if (nb == 0) {
      t.setFont(&fonts::Font7);
      t.setTextDatum(textdatum_t::middle_center);
      t.setTextColor(teinte::TEXTE);
      t.drawString(e.heureConnue ? heure(false).c_str() : "--:--", W / 2, 130);
      t.setFont(&fonts::efontJA_16);
      t.setTextColor(teinte::DISCRET);
      t.drawString(e.connecte ? "Aucun minuteur en cours" : "En attente du t\xC3\xA9l\xC3\xA9phone", W / 2, 192);
    } else {
      for (int i = 0; i < EtatEcran::NB_MINUTEURS; ++i)
        if (e.minuteurs[i].actif) carte(e.minuteurs[i], Y_MINUTEURS + i * H_CARTE);
    }

    // Note et dernière phrase
    t.drawFastHLine(0, 238, W, teinte::TRAIT);
    t.setFont(&fonts::efontJA_16);
    t.setTextDatum(textdatum_t::top_left);
    if (e.note[0]) {
      t.setTextColor(teinte::OR_CLAIR); t.drawString("Note", 14, 248);
      t.setTextColor(teinte::TEXTE);    t.drawString(e.note, 64, 248);
    }
    if (e.phrase[0]) {
      t.setTextColor(teinte::DISCRET);
      t.setClipRect(14, 276, W - 28, 40);
      t.setCursor(14, 278); t.print(e.phrase);   // retour à la ligne automatique
      t.clearClipRect();
    }
    t.pushSprite(&lcd_, 0, 0);
  }

 private:
  static const int Y_MINUTEURS = 54, H_CARTE = 60;
  LGFX_ES3C40P lcd_;
  LGFX_Sprite toile_{&lcd_};
  bool pret_ = false, appuye_ = false, longSignale_ = false;
  uint32_t debutAppui_ = 0, dernierContact_ = 0;
  int32_t x0_ = 0, y0_ = 0, derX_ = 0, derY_ = 0;

  void titre(const char* txt) {
    auto& t = toile_;
    t.setFont(&fonts::efontJA_24);
    t.setTextDatum(textdatum_t::middle_left);
    t.setTextColor(teinte::OR);
    t.drawString(txt, 14, 22);
    t.drawFastHLine(0, 44, t.width(), teinte::OR);
  }

  static std::string heure(bool secondes) {
    time_t n = time(nullptr); struct tm l; localtime_r(&n, &l);
    char b[12]; strftime(b, sizeof b, secondes ? "%H:%M:%S" : "%H:%M", &l);
    return b;
  }

  void carte(const MinuteurAffiche& m, int y) {
    auto& t = toile_;
    const int W = t.width();
    long restant = (long)(m.finMs - millis()) / 1000;
    bool fini = (int32_t)(m.finMs - millis()) <= 0;
    if (fini) restant = 0;
    t.fillRoundRect(10, y, W - 20, H_CARTE - 6, 6, fini ? teinte::ALERTE : teinte::CARTE);
    t.setFont(&fonts::efontJA_24);
    t.setTextDatum(textdatum_t::middle_left);
    t.setTextColor(teinte::TEXTE);
    t.drawString(m.libelle, 24, y + 22);
    char b[16];
    if (restant >= 3600) snprintf(b, sizeof b, "%ld:%02ld:%02ld", restant / 3600, (restant / 60) % 60, restant % 60);
    else snprintf(b, sizeof b, "%02ld:%02ld", restant / 60, restant % 60);
    t.setTextDatum(textdatum_t::middle_right);
    t.setTextColor(fini ? teinte::TEXTE : teinte::MENTHE);
    t.drawString(fini ? "Termin\xC3\xA9" : b, W - 24, y + 22);
    if (m.totalS > 0 && !fini) {
      int larg = (int)((W - 48) * (1.0f - (float)restant / m.totalS));
      t.fillRect(24, y + 42, W - 48, 4, teinte::TRAIT);
      t.fillRect(24, y + 42, larg, 4, teinte::OR);
    }
  }
};
