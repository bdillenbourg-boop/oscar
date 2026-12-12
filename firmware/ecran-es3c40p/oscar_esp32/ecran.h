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

class Ecran {
 public:
  void begin() {
    lcd_.init();
    lcd_.setRotation(ECRAN_ROTATION);
    lcd_.setBrightness(200);
    toile_.setPsram(true);
    toile_.setColorDepth(16);
    pret_ = toile_.createSprite(lcd_.width(), lcd_.height()) != nullptr;
    if (!pret_) lcd_.fillScreen(teinte::FOND);
  }

  // Renvoie l'id du minuteur touché, ou 0.
  long toucher(const EtatEcran& e) {
    int32_t x, y;
    if (!lcd_.getTouch(&x, &y)) { appuye_ = false; return 0; }
    if (appuye_) return 0;  // un seul événement par appui
    appuye_ = true;
    for (int i = 0; i < EtatEcran::NB_MINUTEURS; ++i) {
      int y0 = Y_MINUTEURS + i * H_CARTE;
      if (e.minuteurs[i].actif && y >= y0 && y < y0 + H_CARTE - 6) return e.minuteurs[i].id;
    }
    return 0;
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
  bool pret_ = false, appuye_ = false;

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
