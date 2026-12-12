// ─────────────────────────────────────────────────────────────────────────────
//  OSCAR · le corps, version steampunk en gris sombres : un cœur fait
//  d'engrenages, cerclé d'une sangle de fer rivetée, et des artères en
//  plomberie (tuyaux, coudes, brides, vannes à volant). À chaque battement,
//  les rouages donnent un coup, une onde de pression parcourt les tuyaux et
//  la vapeur s'échappe des vannes. Manomètres : tension du 12 V et pression.
//  Le rythme suit l'humeur envoyée par le téléphone (ligne « E <humeur> »).
//  Tout est dessiné par la carte : aucune image importée.
// ─────────────────────────────────────────────────────────────────────────────
#pragma once
#include <math.h>
#include <string.h>

namespace corps {

// Gris sombres ; laiton et cuivre très patinés, presque gris
constexpr uint32_t FER = 0x16171A, FER_CLAIR = 0x24262A, FER_SOMBRE = 0x0B0C0D, FER_MOYEN = 0x3A3D42;
constexpr uint32_t ACIER = 0x55595F, ACIER_CLAIR = 0x8A9097, ACIER_SOMBRE = 0x2E3035;
constexpr uint32_t PLOMB = 0x44474C, PLOMB_CLAIR = 0x6C7076, PLOMB_SOMBRE = 0x25272B;
constexpr uint32_t BRONZE = 0x5E5748, BRONZE_CLAIR = 0x8C846F, BRONZE_SOMBRE = 0x34302A;
constexpr uint32_t CUIVRE = 0x5A4840, CUIVRE_CLAIR = 0x857066, CUIVRE_SOMBRE = 0x302622;
constexpr uint32_t VAPEUR = 0xC4C8CC, CADRAN = 0xA9A69E, ENCRE = 0x1E1F22, AIGUILLE = 0x9A2A1E, LUEUR = 0xE08A3A;

inline uint32_t melange(uint32_t a, uint32_t b, float t) {
  if (t < 0) t = 0; if (t > 1) t = 1;
  auto c = [&](int s) { return (uint32_t)(((a >> s) & 0xFF) * (1 - t) + ((b >> s) & 0xFF) * t) << s; };
  return c(16) | c(8) | c(0);
}

struct Metal { uint32_t base, clair, sombre; };
constexpr Metal M_BRONZE{BRONZE, BRONZE_CLAIR, BRONZE_SOMBRE};
constexpr Metal M_CUIVRE{CUIVRE, CUIVRE_CLAIR, CUIVRE_SOMBRE};
constexpr Metal M_ACIER{ACIER, ACIER_CLAIR, ACIER_SOMBRE};
constexpr Metal M_PLOMB{PLOMB, PLOMB_CLAIR, PLOMB_SOMBRE};

// Un tuyau : ligne brisée à angles droits
struct Tuyau { int n; int16_t x[5], y[5]; Metal m; int8_t larg; };

class Coeur {
 public:
  // Battement « toum-toum » : deux impulsions par cycle ; renvoie 0 à 1
  static float battement(float f) {
    if (f < 0.12f) return sinf(f / 0.12f * PI);
    if (f >= 0.20f && f < 0.32f) return 0.6f * sinf((f - 0.20f) / 0.12f * PI);
    return 0;
  }

  // Température extérieure (manomètre de gauche) et de l'atelier (à droite) ; NAN si inconnue
  void dessiner(LGFX_Sprite& t, float tempExt, float tempAtelier, bool connecte, const char* humeur, uint32_t ms) {
    bool dort = strcmp(humeur, "endormi") == 0 || humeur[0] == 0;
    float bpm = dort ? 40 : strcmp(humeur, "content") == 0 ? 80 : strcmp(humeur, "surpris") == 0 ? 108
              : strcmp(humeur, "ecoute") == 0 ? 70 : strcmp(humeur, "triste") == 0 ? 48 : 62;
    float dt = dernierMs_ ? (ms - dernierMs_) / 1000.0f : 0;
    if (dt > 0.5f) dt = 0.5f;
    dernierMs_ = ms;
    float ancienne = phase_;
    phase_ += dt * bpm / 60.0f;
    float f = phase_ - floorf(phase_);
    float b = battement(f);
    if (floorf(phase_) != floorf(ancienne)) lancerVapeur();
    angle_ += dt * (dort ? 0.3f : 0.7f) * (bpm / 62.0f) * (1 + 2.0f * b);
    volant_ += dt * 0.15f;

    plaque(t);
    // Onde de pression : part du cœur juste après le battement et parcourt les tuyaux
    float onde = f < 0.7f ? f / 0.7f : -1;
    for (auto& p : TUYAUX) tuyau(t, p, onde);
    for (auto& v : VANNES) vanneVolant(t, v[0], v[1], v[2]);
    coeur(t, 240, 166, 1 + 0.035f * b);
    // Échelles : extérieur de −10 à 40 °C, atelier de 0 à 40 °C ; l'aiguille frémit au battement
    manometre(t, 62, 258, isnan(tempExt) ? -1 : (tempExt + 10) / 50.0f + 0.006f * b, "EXTÉRIEUR", tempExt, (0 + 10) / 50.0f, (30 + 10) / 50.0f);
    manometre(t, 418, 258, isnan(tempAtelier) ? -1 : tempAtelier / 40.0f + 0.006f * b, "ATELIER", tempAtelier, 12 / 40.0f, 28 / 40.0f);
    lampe(t, 446, 92, connecte, ms);
    vapeur(t, dt);
    if (dort) zzz(t, ms);
  }

 private:
  uint32_t dernierMs_ = 0;
  float phase_ = 0, angle_ = 0, volant_ = 0;
  struct Bouffee { float x, y, r, vie, vx; };
  Bouffee bouffees_[12] = {};

  // Les artères : sortent du cœur vers les manomètres et les bords
  static constexpr Tuyau TUYAUX[] = {
    {4, {228, 228, 40, 40}, {120, 24, 24, 206}, M_CUIVRE, 16},       // vers le manomètre de tension
    {4, {256, 256, 380, 380}, {120, 54, 54, -10}, M_PLOMB, 14},      // vers le haut
    {3, {330, 418, 418}, {176, 176, 206}, M_CUIVRE, 14},             // vers le manomètre de pression
    {2, {240, 240}, {270, 330}, M_ACIER, 16},                        // vers le bas
    {3, {150, 120, 120}, {176, 176, 330}, M_PLOMB, 12},              // vers le bas, à gauche
  };
  static constexpr int16_t VANNES[][3] = {{134, 24, 15}, {380, 176, 14}, {240, 306, 15}};

  // ── Décor ──
  static void rivet(LGFX_Sprite& t, int x, int y, int r) {
    t.fillCircle(x + 1, y + 1, r, FER_SOMBRE);
    t.fillCircle(x, y, r, FER_MOYEN);
    t.fillCircle(x - r / 3, y - r / 3, max(1, r / 3), 0x5E6268);
  }

  static void boulon(LGFX_Sprite& t, int x, int y, int r, float a = 0.3f) {
    int px[6], py[6];
    for (int i = 0; i < 6; ++i) { px[i] = x + r * cosf(a + i * PI / 3); py[i] = y + r * sinf(a + i * PI / 3); }
    t.fillCircle(x + 1, y + 2, r, FER_SOMBRE);
    for (int i = 0; i < 6; ++i) t.fillTriangle(x, y, px[i], py[i], px[(i + 1) % 6], py[(i + 1) % 6], i < 3 ? ACIER_CLAIR : ACIER);
    t.fillCircle(x, y, r / 2, ACIER_SOMBRE);
  }

  static void plaque(LGFX_Sprite& t) {
    const int W = t.width(), H = t.height();
    t.fillScreen(FER);
    // Tôles assemblées : joints et rivets
    for (int y = 0; y < H; y += 80) { t.drawFastHLine(0, y, W, FER_SOMBRE); t.drawFastHLine(0, y + 1, W, FER_CLAIR); }
    for (int x = 0; x < W; x += 160) { t.drawFastVLine(x, 0, H, FER_SOMBRE); t.drawFastVLine(x + 1, 0, H, FER_CLAIR); }
    for (int y = 6; y < H; y += 80) for (int x = 8; x < W; x += 20) rivet(t, x, y, 2);
    for (int x = 6; x < W; x += 160) for (int y = 20; y < H; y += 20) rivet(t, x, y, 2);
  }

  // ── Plomberie ──
  static void segment(LGFX_Sprite& t, int x0, int y0, int x1, int y1, const Metal& m, int w) {
    int h = w / 2;
    if (y0 == y1) {
      int a = min(x0, x1), b = max(x0, x1);
      t.fillRect(a, y0 - h, b - a, w, m.sombre);
      t.fillRect(a, y0 - h + 2, b - a, w - 5, m.base);
      t.fillRect(a, y0 - h + 3, b - a, 2, m.clair);
    } else {
      int a = min(y0, y1), b = max(y0, y1);
      t.fillRect(x0 - h, a, w, b - a, m.sombre);
      t.fillRect(x0 - h + 2, a, w - 5, b - a, m.base);
      t.fillRect(x0 - h + 3, a, 2, b - a, m.clair);
    }
  }

  static void bride(LGFX_Sprite& t, int x, int y, bool horizontale, int w) {
    // Collier boulonné autour du tuyau
    int e = 6, l = w + 8;
    if (horizontale) { t.fillRect(x - e / 2, y - l / 2, e, l, FER_SOMBRE); t.fillRect(x - e / 2 + 1, y - l / 2, e - 2, l - 1, ACIER); }
    else { t.fillRect(x - l / 2, y - e / 2, l, e, FER_SOMBRE); t.fillRect(x - l / 2, y - e / 2 + 1, l - 1, e - 2, ACIER); }
  }

  static void tuyau(LGFX_Sprite& t, const Tuyau& p, float onde) {
    float total = 0;
    for (int i = 0; i + 1 < p.n; ++i) total += abs(p.x[i + 1] - p.x[i]) + abs(p.y[i + 1] - p.y[i]);
    for (int i = 0; i + 1 < p.n; ++i) segment(t, p.x[i], p.y[i], p.x[i + 1], p.y[i + 1], p.m, p.larg);
    // Coudes : raccord rond boulonné
    for (int i = 1; i + 1 < p.n; ++i) {
      t.fillCircle(p.x[i], p.y[i], p.larg / 2 + 3, p.m.sombre);
      t.fillCircle(p.x[i], p.y[i], p.larg / 2 + 1, p.m.base);
      t.drawCircle(p.x[i], p.y[i], p.larg / 2 - 2, p.m.clair);
      boulon(t, p.x[i], p.y[i], 4);
    }
    // Brides tous les 70 px environ
    for (int i = 0; i + 1 < p.n; ++i) {
      int l = abs(p.x[i + 1] - p.x[i]) + abs(p.y[i + 1] - p.y[i]);
      bool hz = p.y[i] == p.y[i + 1];
      for (int d = 35; d < l - 15; d += 70) {
        float r = (float)d / l;
        bride(t, p.x[i] + (p.x[i + 1] - p.x[i]) * r, p.y[i] + (p.y[i + 1] - p.y[i]) * r, hz, p.larg);
      }
    }
    // Onde de pression : un renflement plus clair qui file le long du tuyau
    if (onde >= 0) {
      float cible = onde * total, acc = 0;
      for (int i = 0; i + 1 < p.n; ++i) {
        int l = abs(p.x[i + 1] - p.x[i]) + abs(p.y[i + 1] - p.y[i]);
        if (cible <= acc + l) {
          float r = (cible - acc) / l;
          int x = p.x[i] + (p.x[i + 1] - p.x[i]) * r, y = p.y[i] + (p.y[i + 1] - p.y[i]) * r;
          float force = 1 - onde;
          t.fillCircle(x, y, p.larg / 2 + 2, melange(p.m.base, p.m.clair, 0.3f + 0.6f * force));
          t.fillCircle(x - 2, y - 2, p.larg / 4, melange(p.m.clair, 0xD0D4D8, 0.5f * force));
          break;
        }
        acc += l;
      }
    }
  }

  void vanneVolant(LGFX_Sprite& t, int x, int y, int r) {
    // Corps de vanne et volant à rayons
    t.fillRect(x - 9, y - 11, 18, 22, FER_SOMBRE);
    t.fillRect(x - 8, y - 10, 16, 20, ACIER_SOMBRE);
    t.fillCircle(x, y, r + 2, FER_SOMBRE);
    t.drawCircle(x, y, r, ACIER_CLAIR);
    t.drawCircle(x, y, r - 1, ACIER);
    t.drawCircle(x, y, r - 2, ACIER);
    for (int i = 0; i < 5; ++i) {
      float a = volant_ + i * 2 * PI / 5;
      t.drawWideLine(x, y, x + (r - 2) * cosf(a), y + (r - 2) * sinf(a), 1.3f, ACIER);
    }
    t.fillCircle(x, y, 3, BRONZE_CLAIR);
  }

  void lancerVapeur() {
    for (auto& v : VANNES) {
      for (auto& p : bouffees_)
        if (p.vie <= 0) { p = {(float)v[0] + random(-3, 4), (float)v[1] - v[2], 4, 1, (float)random(-14, 15)}; break; }
    }
    // Et une bouffée qui sort du tuyau du haut
    for (auto& p : bouffees_) if (p.vie <= 0) { p = {380, 6, 6, 1, 0}; break; }
  }

  void vapeur(LGFX_Sprite& t, float dt) {
    for (auto& p : bouffees_) {
      if (p.vie <= 0) continue;
      p.vie -= dt * 0.8f;
      p.r += dt * 24;
      p.y -= dt * 26;
      p.x += dt * p.vx;
      if (p.vie > 0) t.fillCircle(p.x, p.y, p.r, melange(FER, VAPEUR, p.vie * 0.5f));
    }
  }

  // ── Engrenage : dents, jante, trous ou rayons, moyeu ──
  static void engrenage(LGFX_Sprite& t, int cx, int cy, int r, int dents, float a, const Metal& m, int style) {
    const float h = r * 0.2f + 2;
    t.fillCircle(cx + 3, cy + 4, r + h * 0.6f, FER_SOMBRE);   // ombre
    for (int i = 0; i < dents; ++i) {
      float c = a + i * 2 * PI / dents, d = PI / dents * 0.55f, e = PI / dents * 0.32f;
      int x1 = cx + (r - 1) * cosf(c - d), y1 = cy + (r - 1) * sinf(c - d);
      int x2 = cx + (r - 1) * cosf(c + d), y2 = cy + (r - 1) * sinf(c + d);
      int x3 = cx + (r + h) * cosf(c + e), y3 = cy + (r + h) * sinf(c + e);
      int x4 = cx + (r + h) * cosf(c - e), y4 = cy + (r + h) * sinf(c - e);
      t.fillTriangle(x1, y1, x2, y2, x3, y3, m.base);
      t.fillTriangle(x1, y1, x3, y3, x4, y4, m.base);
    }
    t.fillCircle(cx, cy, r, m.base);
    t.drawCircle(cx, cy, r - 1, m.clair);
    t.fillCircle(cx, cy, r * 0.78f, m.sombre);
    if (style == 0) {
      // Rayons
      t.fillCircle(cx, cy, r * 0.70f, FER_SOMBRE);
      for (int i = 0; i < 5; ++i) {
        float c = a + i * 2 * PI / 5;
        t.drawWideLine(cx, cy, cx + r * 0.74f * cosf(c), cy + r * 0.74f * sinf(c), r * 0.08f + 1, m.base);
      }
    } else {
      // Disque percé
      t.fillCircle(cx, cy, r * 0.70f, m.base);
      for (int i = 0; i < 6; ++i) {
        float c = a + i * PI / 3;
        t.fillCircle(cx + r * 0.47f * cosf(c), cy + r * 0.47f * sinf(c), r * 0.13f, FER_SOMBRE);
      }
    }
    t.fillCircle(cx, cy, r * 0.24f + 2, m.base);
    t.drawCircle(cx, cy, r * 0.24f + 2, m.clair);
    t.fillCircle(cx, cy, r * 0.10f + 1, FER_SOMBRE);
  }

  // ── Le cœur d'engrenages ──
  void coeur(LGFX_Sprite& t, int cx, int cy, float s) {
    const float k = 7.2f * s;
    static const int N = 72;
    int px[N], py[N];
    for (int i = 0; i < N; ++i) {
      float u = i * 2 * PI / N;
      float x = 16 * powf(sinf(u), 3);
      float y = 13 * cosf(u) - 5 * cosf(2 * u) - 2 * cosf(3 * u) - cosf(4 * u);
      px[i] = cx + x * k; py[i] = cy - (y + 2) * k;
    }
    // Fond sombre du boîtier
    int ox = cx, oy = cy - 2 * k;
    for (int i = 0; i < N; ++i) t.fillTriangle(ox, oy, px[i], py[i], px[(i + 1) % N], py[(i + 1) % N], FER_SOMBRE);

    // Engrenages : position (px depuis le centre), rayon, dents, métal, sens, style
    struct G { int16_t x, y, r, dents; const Metal* m; int8_t sens, style; };
    static const G gs[] = {
      {-56, -52, 40, 14, &M_ACIER, 1, 0},
      {56, -50, 36, 12, &M_BRONZE, -1, 1},
      {-92, -18, 14, 7, &M_PLOMB, -1, 1},
      {92, -16, 14, 7, &M_PLOMB, 1, 1},
      {0, -6, 30, 10, &M_CUIVRE, -1, 0},
      {-46, 30, 24, 9, &M_BRONZE, 1, 1},
      {46, 30, 22, 9, &M_ACIER, 1, 0},
      {0, 66, 16, 7, &M_PLOMB, -1, 1},
      {0, -52, 10, 6, &M_CUIVRE, 1, 1},
    };
    for (auto& g : gs) {
      float a = angle_ * g.sens * 36.0f / g.r + g.x * 0.01f;
      engrenage(t, cx + g.x * s, cy + g.y * s, g.r * s, g.dents, a, *g.m, g.style);
    }

    // Sangle de fer rivetée tout autour
    for (int i = 0; i < N; ++i) t.drawWideLine(px[i], py[i], px[(i + 1) % N], py[(i + 1) % N], 4.0f, FER_MOYEN);
    for (int i = 0; i < N; ++i) t.drawLine(px[i], py[i] - 2, px[(i + 1) % N], py[(i + 1) % N] - 2, ACIER);
    for (int i = 0; i < N; i += 4) rivet(t, px[i], py[i], 3);
    // Plaque gravée au bas du cœur
    t.fillRoundRect(cx - 34, cy + 82 * s - 9, 68, 18, 3, FER_SOMBRE);
    t.fillRoundRect(cx - 33, cy + 82 * s - 8, 66, 16, 3, BRONZE);
    t.setFont(&fonts::efontJA_16);
    t.setTextDatum(textdatum_t::middle_center);
    t.setTextColor(BRONZE_SOMBRE);
    t.drawString("OSCAR", cx, cy + 82 * s + 1);
  }

  // ── Manomètre de température (fraction 0 à 1 ; négative = pas de mesure).
  //    Zone froide sous « froid », zone chaude au-dessus de « chaud » (fractions).
  static void manometre(LGFX_Sprite& t, int cx, int cy, float frac, const char* nom, float valeur, float froid, float chaud) {
    const int r = 40;
    t.fillCircle(cx + 3, cy + 4, r + 7, FER_SOMBRE);
    t.fillCircle(cx, cy, r + 7, ACIER_SOMBRE);
    t.fillCircle(cx, cy, r + 5, ACIER);
    t.drawCircle(cx, cy, r + 3, ACIER_CLAIR);
    t.fillCircle(cx, cy, r, CADRAN);
    // Zones froide et chaude, en teintes sourdes
    for (float d = 150; d < 150 + froid * 240; d += 3) {
      float m = d * PI / 180;
      t.fillCircle(cx + (r - 5) * cosf(m), cy + (r - 5) * sinf(m), 2, 0x3E5A78);
    }
    for (float d = 150 + chaud * 240; d < 390; d += 3) {
      float m = d * PI / 180;
      t.fillCircle(cx + (r - 5) * cosf(m), cy + (r - 5) * sinf(m), 2, 0x7A2A22);
    }
    for (int i = 0; i <= 8; ++i) {
      float m = (150 + i * 30) * PI / 180;
      int l = i % 2 ? 5 : 9;
      t.drawLine(cx + (r - 3) * cosf(m), cy + (r - 3) * sinf(m), cx + (r - 3 - l) * cosf(m), cy + (r - 3 - l) * sinf(m), ENCRE);
    }
    if (frac >= 0) {
      if (frac > 1) frac = 1;
      float m = (150 + frac * 240) * PI / 180;
      t.drawWideLine(cx, cy, cx + (r - 9) * cosf(m), cy + (r - 9) * sinf(m), 1.6f, AIGUILLE);
    }
    t.fillCircle(cx, cy, 5, ACIER_SOMBRE);
    t.fillCircle(cx - 1, cy - 1, 2, ACIER_CLAIR);
    t.setFont(&fonts::efontJA_16);
    t.setTextDatum(textdatum_t::middle_center);
    t.setTextColor(ENCRE);
    char s[16];
    if (!isnan(valeur)) snprintf(s, sizeof s, "%.1f°", valeur); else snprintf(s, sizeof s, "--°");
    for (char* c = s; *c; ++c) if (*c == '.') *c = ',';
    t.drawString(s, cx, cy + 20);
    // Étiquette sous le cadran
    int lw = t.textWidth(nom) + 12;
    t.fillRoundRect(cx - lw / 2, cy + r + 4, lw, 16, 3, FER_SOMBRE);
    t.setTextColor(ACIER_CLAIR);
    t.drawString(nom, cx, cy + r + 12);
  }

  // ── Lampe de liaison : ampoule à filament dans une cage de fer ──
  static void lampe(LGFX_Sprite& t, int x, int y, bool ok, uint32_t ms) {
    float lueur = ok ? 0.8f + 0.2f * sinf(ms / 500.0f) : ((ms / 700) % 2 ? 0.8f : 0.1f);
    uint32_t c = ok ? LUEUR : 0xB0362A;
    t.fillCircle(x, y, 22, melange(FER, c, 0.18f * lueur));          // halo
    t.fillCircle(x, y, 13, melange(0x1E1B18, c, 0.6f * lueur));      // verre
    uint32_t fil = melange(c, 0xFFE0B0, lueur * 0.7f);
    t.drawLine(x - 5, y + 4, x - 2, y - 4, fil);
    t.drawLine(x - 2, y - 4, x + 2, y + 4, fil);
    t.drawLine(x + 2, y + 4, x + 5, y - 4, fil);
    for (int i = -1; i <= 1; ++i) t.drawFastVLine(x + i * 7, y - 13, 26, ACIER);   // cage
    t.drawCircle(x, y, 14, ACIER);
    t.fillRect(x - 8, y + 13, 16, 8, ACIER_SOMBRE);                  // culot
    t.fillRect(x - 7, y + 14, 14, 2, ACIER_CLAIR);
    t.fillRect(x - 3, y - 26, 6, 12, FER_MOYEN);                      // fixation sur la plaque
  }

  static void zzz(LGFX_Sprite& t, uint32_t ms) {
    t.setFont(&fonts::efontJA_24);
    t.setTextDatum(textdatum_t::middle_center);
    for (int i = 0; i < 3; ++i) {
      float p = fmodf(ms / 3200.0f + i / 3.0f, 1.0f);
      int x = 318 + p * 60 + 6 * sinf(p * 6);
      int y = 120 - p * 80;
      t.setTextSize(0.7f + p * 0.8f);
      t.setTextColor(melange(FER, 0xA8AEB4, 1 - p));
      t.drawString("Z", x, y);
    }
    t.setTextSize(1);
  }
};

}  // namespace corps
