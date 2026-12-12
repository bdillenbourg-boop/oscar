// ─────────────────────────────────────────────────────────────────────────────
//  OSCAR · le corps : un cœur mécanique sur une plaque d'acier rivetée.
//  Le cœur bat, les engrenages tournent à l'intérieur, les tuyaux lâchent un
//  peu de vapeur à chaque battement, le manomètre indique la tension du 12 V.
//  Le rythme suit l'humeur envoyée par le téléphone (ligne « E <humeur> »).
//  Tout est dessiné par la carte : aucune image importée.
// ─────────────────────────────────────────────────────────────────────────────
#pragma once
#include <math.h>
#include <string.h>

namespace corps {

// Teintes : acier, laiton, cuivre
constexpr uint32_t ACIER = 0x23252A, ACIER_CLAIR = 0x34373D, ACIER_SOMBRE = 0x16171A;
constexpr uint32_t LAITON = 0xB08A45, LAITON_CLAIR = 0xE0BE72, LAITON_SOMBRE = 0x6E5427;
constexpr uint32_t CUIVRE = 0xB0643A, CUIVRE_SOMBRE = 0x6A3520;
constexpr uint32_t COEUR = 0x8E2219, COEUR_CLAIR = 0xC4392A, COEUR_SOMBRE = 0x4E0F0B;
constexpr uint32_t VAPEUR = 0xD8DCE0, VERT = 0x5FD39A, ROUGE = 0xE0473A;

inline uint32_t melange(uint32_t a, uint32_t b, float t) {
  if (t < 0) t = 0; if (t > 1) t = 1;
  auto c = [&](int s) { return (uint32_t)(((a >> s) & 0xFF) * (1 - t) + ((b >> s) & 0xFF) * t) << s; };
  return c(16) | c(8) | c(0);
}

class Coeur {
 public:
  // Battement « toum-toum » : deux impulsions par cycle ; renvoie 0 à 1
  static float battement(float f) {
    if (f < 0.12f) return sinf(f / 0.12f * PI);
    if (f >= 0.20f && f < 0.32f) return 0.6f * sinf((f - 0.20f) / 0.12f * PI);
    return 0;
  }

  void dessiner(LGFX_Sprite& t, float tension, bool connecte, const char* humeur, uint32_t ms) {
    // Rythme selon l'humeur
    bool dort = strcmp(humeur, "endormi") == 0 || humeur[0] == 0;
    float bpm = dort ? 42 : strcmp(humeur, "content") == 0 ? 84 : strcmp(humeur, "surpris") == 0 ? 110
              : strcmp(humeur, "ecoute") == 0 ? 72 : strcmp(humeur, "triste") == 0 ? 50 : 64;
    float dt = dernierMs_ ? (ms - dernierMs_) / 1000.0f : 0;
    if (dt > 0.5f) dt = 0.5f;
    dernierMs_ = ms;
    float ancienne = phase_;
    phase_ += dt * bpm / 60.0f;
    float f = phase_ - floorf(phase_);
    float b = battement(f);
    if (floorf(phase_) != floorf(ancienne)) lancerVapeur();
    // Les rouages tournent en continu, avec un petit coup à chaque battement
    angle_ += dt * (dort ? 0.25f : 0.8f) * (bpm / 64.0f) * (1 + 1.5f * b);

    const int W = t.width(), H = t.height();
    plaque(t, W, H);
    tuyaux(t, b);
    vapeur(t, dt);
    float echelle = 7.2f * (1 + 0.06f * b);
    coeur(t, W / 2, 168, echelle, b);
    manometre(t, 62, H - 62, tension);
    voyant(t, W - 34, 34, connecte, ms);
    if (dort) zzz(t, ms);
  }

 private:
  uint32_t dernierMs_ = 0;
  float phase_ = 0, angle_ = 0;
  struct Bouffee { float x, y, r, vie, vx; };
  Bouffee bouffees_[10] = {};

  // ── Décor ──
  static void rivet(LGFX_Sprite& t, int x, int y, int r) {
    t.fillCircle(x + 1, y + 1, r, ACIER_SOMBRE);
    t.fillCircle(x, y, r, 0x55595F);
    t.fillCircle(x - r / 3, y - r / 3, r / 3 + 1, 0x8A8F96);
  }

  static void boulon(LGFX_Sprite& t, int x, int y, int r, float a = 0.3f) {
    // Tête hexagonale avec reflet
    int px[6], py[6];
    for (int i = 0; i < 6; ++i) { px[i] = x + r * cosf(a + i * PI / 3); py[i] = y + r * sinf(a + i * PI / 3); }
    t.fillCircle(x + 1, y + 2, r, ACIER_SOMBRE);
    for (int i = 0; i < 6; ++i) t.fillTriangle(x, y, px[i], py[i], px[(i + 1) % 6], py[(i + 1) % 6], i < 3 ? 0x7C8087 : 0x5A5E64);
    t.fillCircle(x, y, r / 2, 0x4A4D52);
    t.drawCircle(x, y, r / 2, 0x9DA2A8);
  }

  static void plaque(LGFX_Sprite& t, int W, int H) {
    t.fillScreen(ACIER);
    // Deux panneaux, joints sombres et reflets
    t.fillRect(0, 0, W, 3, ACIER_CLAIR);
    t.drawFastVLine(W / 2 - 150, 0, H, ACIER_SOMBRE);
    t.drawFastVLine(W / 2 + 150, 0, H, ACIER_SOMBRE);
    t.drawFastVLine(W / 2 - 149, 0, H, ACIER_CLAIR);
    t.drawFastVLine(W / 2 + 151, 0, H, ACIER_CLAIR);
    for (int x = 14; x < W; x += 38) { rivet(t, x, 10, 3); rivet(t, x, H - 10, 3); }
    for (int y = 48; y < H - 30; y += 38) { rivet(t, 10, y, 3); rivet(t, W - 10, y, 3); }
    boulon(t, W / 2 - 150, 40, 8); boulon(t, W / 2 + 150, 40, 8);
    boulon(t, W / 2 - 150, H - 40, 8); boulon(t, W / 2 + 150, H - 40, 8);
  }

  static void tuyaux(LGFX_Sprite& t, float b) {
    // Deux tuyaux de cuivre sortent du haut du cœur, avec brides boulonnées
    const int xs[2] = {196, 268};
    for (int i = 0; i < 2; ++i) {
      int x = xs[i];
      int l = 22 + (int)(2 * b);
      t.fillRect(x - 11, 0, 22, 120, CUIVRE_SOMBRE);
      t.fillRect(x - 9, 0, 18, 120, CUIVRE);
      t.fillRect(x - 5, 0, 4, 120, 0xD9895A);
      for (int y : {24, 70}) {
        t.fillRoundRect(x - 16, y, 32, 8, 2, LAITON_SOMBRE);
        t.fillRoundRect(x - 15, y, 30, 6, 2, LAITON);
        t.fillCircle(x - 11, y + 3, 2, ACIER_SOMBRE); t.fillCircle(x + 11, y + 3, 2, ACIER_SOMBRE);
      }
      (void)l;
      // Soupape sur le côté extérieur du tuyau
      int sx = i ? x + 13 : x - 19;
      t.fillRect(sx, 46, 6, 9, LAITON_SOMBRE);
      t.fillRect(sx + (i ? 0 : 1), 47, 5, 7, LAITON);
    }
  }

  void lancerVapeur() {
    for (int k = 0; k < 2; ++k)
      for (auto& p : bouffees_)
        if (p.vie <= 0) { p = {(float)(k ? 268 + 18 : 196 - 18), 50, 4, 1, k ? 30.0f : -30.0f}; break; }
  }

  void vapeur(LGFX_Sprite& t, float dt) {
    for (auto& p : bouffees_) {
      if (p.vie <= 0) continue;
      p.vie -= dt * 0.9f;
      p.r += dt * 26;
      p.y -= dt * 22;           // la vapeur monte et s'écarte du tuyau
      p.x += dt * p.vx;
      if (p.vie > 0) t.fillCircle(p.x, p.y, p.r, melange(ACIER, VAPEUR, p.vie * 0.7f));
    }
  }

  // ── Engrenage : couronne dentée, rayons, moyeu ──
  static void engrenage(LGFX_Sprite& t, int cx, int cy, int r, int dents, float a, uint32_t c, uint32_t cs, uint32_t cc) {
    const float h = r * 0.22f + 2;
    for (int i = 0; i < dents; ++i) {
      float m = a + i * 2 * PI / dents, d = PI / dents * 0.55f, e = PI / dents * 0.35f;
      int x1 = cx + (r - 1) * cosf(m - d), y1 = cy + (r - 1) * sinf(m - d);
      int x2 = cx + (r - 1) * cosf(m + d), y2 = cy + (r - 1) * sinf(m + d);
      int x3 = cx + (r + h) * cosf(m + e), y3 = cy + (r + h) * sinf(m + e);
      int x4 = cx + (r + h) * cosf(m - e), y4 = cy + (r + h) * sinf(m - e);
      t.fillTriangle(x1, y1, x2, y2, x3, y3, c);
      t.fillTriangle(x1, y1, x3, y3, x4, y4, c);
    }
    t.fillCircle(cx, cy, r, c);
    t.fillCircle(cx, cy, r * 0.72f, cs);
    // Rayons
    for (int i = 0; i < 4; ++i) {
      float m = a + i * PI / 2;
      t.drawWideLine(cx, cy, cx + r * 0.72f * cosf(m), cy + r * 0.72f * sinf(m), r * 0.09f + 1, c);
    }
    t.fillCircle(cx, cy, r * 0.26f, c);
    t.fillCircle(cx, cy, r * 0.12f, ACIER_SOMBRE);
    t.drawCircle(cx, cy, r, cc);
  }

  // ── Le cœur ──
  void coeur(LGFX_Sprite& t, int cx, int cy, float k, float b) {
    // Contour paramétrique classique, 72 points
    static const int N = 72;
    int px[N], py[N];
    for (int i = 0; i < N; ++i) {
      float s = i * 2 * PI / N;
      float x = 16 * powf(sinf(s), 3);
      float y = 13 * cosf(s) - 5 * cosf(2 * s) - 2 * cosf(3 * s) - cosf(4 * s);
      px[i] = cx + x * k; py[i] = cy - (y + 2) * k;
    }
    // Ombre portée, corps sombre, puis corps éclairé un peu plus petit
    int ox = cx, oy = cy - 2 * k;
    for (int i = 0; i < N; ++i) t.fillTriangle(ox + 6, oy + 8, px[i] + 6, py[i] + 8, px[(i + 1) % N] + 6, py[(i + 1) % N] + 8, ACIER_SOMBRE);
    for (int i = 0; i < N; ++i) t.fillTriangle(ox, oy, px[i], py[i], px[(i + 1) % N], py[(i + 1) % N], COEUR_SOMBRE);
    uint32_t chair = melange(COEUR, COEUR_CLAIR, b);
    for (int i = 0; i < N; ++i) {
      int ax = ox + (px[i] - ox) * 0.93f, ay = oy + (py[i] - oy) * 0.93f;
      int bx = ox + (px[(i + 1) % N] - ox) * 0.93f, by = oy + (py[(i + 1) % N] - oy) * 0.93f;
      t.fillTriangle(ox - 3, oy - 4, ax - 3, ay - 4, bx - 3, by - 4, chair);
    }

    // Engrenages qui s'engrènent : grand, moyen, petit
    float a = angle_;
    int gx = cx - 34, gy = cy - 6;
    engrenage(t, gx, gy, (int)(5.6f * k), 12, a, LAITON, LAITON_SOMBRE, LAITON_CLAIR);
    engrenage(t, gx + (int)(9.7f * k), gy - (int)(3.5f * k), (int)(3.6f * k), 8, -a * 12 / 8 + 0.2f, CUIVRE, CUIVRE_SOMBRE, 0xE09A6A);
    engrenage(t, gx + (int)(5.7f * k), gy + (int)(6.8f * k), (int)(2.4f * k), 6, -a * 12 / 6 + 0.5f, LAITON, LAITON_SOMBRE, LAITON_CLAIR);

    // Cerclage de laiton
    for (int i = 0; i < N; ++i) t.drawWideLine(px[i], py[i], px[(i + 1) % N], py[(i + 1) % N], 2.2f, LAITON);
    for (int i = 0; i < N; i += 2) t.drawLine(px[i] - 1, py[i] - 1, px[(i + 1) % N] - 1, py[(i + 1) % N] - 1, LAITON_CLAIR);
    // Boulons sur le cerclage
    for (int i : {4, 14, 24, 34, 38, 48, 58, 68}) boulon(t, px[i], py[i], 7, a * 0.2f);
    // Reflet sur le lobe gauche
    t.fillEllipse(cx - 7 * k, cy - 9 * k, 1.4f * k, 0.7f * k, melange(chair, 0xFFFFFF, 0.35f));
  }

  // ── Manomètre : tension du 12 V ──
  static void manometre(LGFX_Sprite& t, int cx, int cy, float v) {
    const int r = 40;
    t.fillCircle(cx + 2, cy + 3, r + 6, ACIER_SOMBRE);
    t.fillCircle(cx, cy, r + 6, LAITON_SOMBRE);
    t.fillCircle(cx, cy, r + 3, LAITON);
    t.fillCircle(cx, cy, r, 0xE9E3D3);
    // Graduations de 10 à 14 V sur 240°
    for (int i = 0; i <= 8; ++i) {
      float m = (150 + i * 30) * PI / 180;
      int l = i % 2 ? 5 : 9;
      t.drawLine(cx + (r - 2) * cosf(m), cy + (r - 2) * sinf(m), cx + (r - 2 - l) * cosf(m), cy + (r - 2 - l) * sinf(m), 0x3A3A3A);
    }
    // Zone rouge sous 11 V
    for (float d = 150; d < 210; d += 3) {
      float m = d * PI / 180;
      t.fillCircle(cx + (r - 4) * cosf(m), cy + (r - 4) * sinf(m), 2, 0xC0392B);
    }
    float frac = v <= 0 ? 0 : (v - 10) / 4.0f;
    if (frac < 0) frac = 0; if (frac > 1) frac = 1;
    float m = (150 + frac * 240) * PI / 180;
    t.drawWideLine(cx, cy, cx + (r - 8) * cosf(m), cy + (r - 8) * sinf(m), 1.6f, 0xA01E14);
    t.fillCircle(cx, cy, 5, LAITON_SOMBRE);
    char s[12];
    if (v > 0) snprintf(s, sizeof s, "%.1f V", v); else snprintf(s, sizeof s, "-- V");
    for (char* c = s; *c; ++c) if (*c == '.') *c = ',';
    t.setFont(&fonts::efontJA_16);
    t.setTextDatum(textdatum_t::middle_center);
    t.setTextColor(0x3A3A3A);
    t.drawString(s, cx, cy + 20);
  }

  // ── Voyant de liaison avec le téléphone ──
  static void voyant(LGFX_Sprite& t, int x, int y, bool ok, uint32_t ms) {
    t.fillCircle(x, y, 15, LAITON_SOMBRE);
    t.fillCircle(x, y, 13, LAITON);
    uint32_t c = ok ? VERT : ROUGE;
    float lueur = ok ? 0.85f + 0.15f * sinf(ms / 700.0f) : ((ms / 600) % 2 ? 1.0f : 0.35f);
    t.fillCircle(x, y, 10, melange(0x101010, c, lueur));
    t.fillCircle(x - 3, y - 3, 3, melange(c, 0xFFFFFF, 0.6f * lueur));
  }

  // ── Sommeil ──
  static void zzz(LGFX_Sprite& t, uint32_t ms) {
    t.setFont(&fonts::efontJA_24);
    t.setTextDatum(textdatum_t::middle_center);
    for (int i = 0; i < 3; ++i) {
      float p = fmodf(ms / 3000.0f + i / 3.0f, 1.0f);
      int x = 360 + p * 50 + 6 * sinf(p * 6);
      int y = 140 - p * 90;
      t.setTextSize(0.7f + p * 0.8f);
      t.setTextColor(melange(ACIER, 0xDDE3EA, 1 - p));
      t.drawString("Z", x, y);
    }
    t.setTextSize(1);
  }
};

}  // namespace corps
