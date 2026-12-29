#pragma once
// Mascotte: 6 personaggi disegnati via codice (nessuna immagine), con antialiasing, piu' le frasi che dicono.
// Le coordinate dei disegni sono su una griglia 120x120; McTarget le porta alla dimensione voluta.
// Non dipende dal display: scrive in un buffer RGB565 qualsiasi (si riusa quello del canvas).
//   b = respiro 0..1 (0 = sgonfia, 1 = piena)   s = agitazione 0..1 (0 = serena)   t = tempo in secondi
// Per aggiungerne una: funzione di disegno + voce in MASCOT_NAME, MASCOT_SAY e nello switch di mascotDraw,
// poi lo stesso indice nell'app (Mascots.kt).
#include "types.h"
#include "theme.h"

constexpr uint8_t MASCOT_N = 6;
const char *MASCOT_NAME[MASCOT_N] = {"Nuvoletta", "Goccia", "Pesce palla", "Medusa", "Fiammella", "Fantasmino"};

uint16_t blend565(uint16_t fg, uint16_t bg, uint8_t alpha);      // in ui.h
uint16_t lerp565(uint16_t a, uint16_t b, uint8_t t);

// ======================= Primitive antialias =======================
struct McTarget { uint16_t *buf; int w, h; float sc, ox, oy; };
McTarget mc = {nullptr, 0, 0, 1, 0, 0};
float mcClipY = 1e6f;                              // taglia tutto cio' che sta sotto (coordinate griglia)

inline float mcX(float x) { return mc.ox + x * mc.sc; }
inline float mcY(float y) { return mc.oy + y * mc.sc; }

// Una riga: 4 sotto-righe, ognuna con un intervallo [a,b) (vuoto se b <= a)
void mcRow(int py, const float *a, const float *b, uint16_t c) {
  float lo = 1e6f, hi = -1e6f, sl = -1e6f, sr = 1e6f; bool full = true;
  for (int k = 0; k < 4; k++) {
    if (b[k] <= a[k]) { full = false; continue; }
    if (a[k] < lo) lo = a[k];
    if (b[k] > hi) hi = b[k];
    if (a[k] > sl) sl = a[k];
    if (b[k] < sr) sr = b[k];
  }
  if (hi <= lo || hi <= 0 || lo >= mc.w) return;
  int x0 = lo < 0 ? 0 : (int)lo, x1 = hi >= mc.w ? mc.w : (int)ceilf(hi);
  int s0 = x1, s1 = x1;                            // tratto pieno, senza sfumatura
  if (full && sr > sl) {
    s0 = sl < 0 ? 0 : (int)ceilf(sl); s1 = sr > mc.w ? mc.w : (int)floorf(sr);
    if (s1 <= s0) { s0 = s1 = x1; }
  }
  uint16_t *row = mc.buf + py * mc.w;
  for (int x = x0; x < x1; x++) {
    if (x == s0) { for (; x < s1; x++) row[x] = c; if (x >= x1) break; }
    float cov = 0;
    for (int k = 0; k < 4; k++) {
      float l = a[k] > x ? a[k] : x, r = b[k] < x + 1 ? b[k] : x + 1;
      if (r > l) cov += r - l;
    }
    if (cov > 0.02f) row[x] = blend565(c, row[x], (uint8_t)(cov * 63.75f));
  }
}
inline void mcRange(float y0, float y1, int &p0, int &p1) {
  float cl = mcY(mcClipY);
  if (y1 > cl) y1 = cl;
  p0 = y0 < 0 ? 0 : (int)y0; p1 = y1 >= mc.h ? mc.h : (int)ceilf(y1);
}
// Ellisse (coordinate griglia)
void mcE(float x, float y, float rx, float ry, uint16_t c) {
  x = mcX(x); y = mcY(y); rx *= mc.sc; ry *= mc.sc;
  if (rx < 0.3f || ry < 0.3f) return;
  int p0, p1; mcRange(y - ry, y + ry, p0, p1);
  const float cl = mcY(mcClipY);
  for (int p = p0; p < p1; p++) {
    float a[4], b[4];
    for (int k = 0; k < 4; k++) {
      float yy = p + 0.125f + 0.25f * k, d = (yy - y) / ry, q = 1.0f - d * d;
      if (q <= 0 || yy > cl) { a[k] = b[k] = 0; continue; }
      q = rx * sqrtf(q); a[k] = x - q; b[k] = x + q;
    }
    mcRow(p, a, b, c);
  }
}
inline void mcC(float x, float y, float r, uint16_t c) { mcE(x, y, r, r, c); }
// Poligono: per ogni riga riempie dal bordo piu' a sinistra al piu' a destra (va bene per forme senza rientranze laterali)
void mcPoly(const float *pt, int n, uint16_t c) {
  float y0 = 1e6f, y1 = -1e6f;
  for (int i = 0; i < n; i++) { float y = mcY(pt[2 * i + 1]); if (y < y0) y0 = y; if (y > y1) y1 = y; }
  int p0, p1; mcRange(y0, y1, p0, p1);
  for (int p = p0; p < p1; p++) {
    float a[4], b[4];
    for (int k = 0; k < 4; k++) {
      const float yy = p + 0.125f + 0.25f * k;
      a[k] = 1e6f; b[k] = -1e6f;
      for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n;
        const float ya = mcY(pt[2 * i + 1]), yb = mcY(pt[2 * j + 1]);
        if ((ya <= yy) == (yb <= yy)) continue;
        const float xa = mcX(pt[2 * i]), xb = mcX(pt[2 * j]);
        const float x = xa + (xb - xa) * (yy - ya) / (yb - ya);
        if (x < a[k]) a[k] = x;
        if (x > b[k]) b[k] = x;
      }
    }
    mcRow(p, a, b, c);
  }
}
void mcT(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) {
  const float p[6] = {x0, y0, x1, y1, x2, y2}; mcPoly(p, 3, c);
}
// Rettangolo arrotondato
void mcR(float x, float y, float w, float h, float r, uint16_t c) {
  float X0 = mcX(x), X1 = mcX(x + w), Y0 = mcY(y), Y1 = mcY(y + h); r *= mc.sc;
  int p0, p1; mcRange(Y0, Y1, p0, p1);
  for (int p = p0; p < p1; p++) {
    float a[4], b[4];
    for (int k = 0; k < 4; k++) {
      const float yy = p + 0.125f + 0.25f * k;
      if (yy < Y0 || yy > Y1) { a[k] = b[k] = 0; continue; }
      float d = yy < Y0 + r ? Y0 + r - yy : (yy > Y1 - r ? yy - (Y1 - r) : 0), in = 0;
      if (d > 0) in = r - sqrtf(r * r - d * d > 0 ? r * r - d * d : 0);
      a[k] = X0 + in; b[k] = X1 - in;
    }
    mcRow(p, a, b, c);
  }
}
// Segmento spesso con estremita' tonde
void mcL(float x0, float y0, float x1, float y1, float w, uint16_t c) {
  const float r = w * 0.5f, dx = x1 - x0, dy = y1 - y0, L = sqrtf(dx * dx + dy * dy);
  if (L > 0.01f) {
    const float nx = -dy / L * r, ny = dx / L * r;
    const float p[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    mcPoly(p, 4, c);
  }
  mcC(x0, y0, r, c); mcC(x1, y1, r, c);
}
// Arco sottile (occhi chiusi, bocca): angoli in multipli di pi greco, senso orario da destra
void mcA(float x, float y, float r, float a0, float a1, float w, uint16_t c) {
  float px = 0, py = 0;
  for (int i = 0; i <= 6; i++) {
    const float a = (a0 + (a1 - a0) * i / 6.0f) * 3.14159f, qx = x + r * cosf(a), qy = y + r * sinf(a);
    if (i) mcL(px, py, qx, qy, w, c);
    px = qx; py = qy;
  }
}

// ======================= Faccia =======================
const uint16_t MC_INK = RGB565(20, 26, 44), MC_WHITE = RGB565(255, 255, 255);
bool mcTalk = false;                               // la bocca si muove mentre parla
void mcFace(float x, float y, float d, float s, float t, uint16_t cheek) {
  const bool blink = fmodf(t, 3.7f) < 0.14f;
  if (s < 0.35f || blink) {
    mcA(x - d, y, 4, 0.1f, 0.9f, 2.2f, MC_INK); mcA(x + d, y, 4, 0.1f, 0.9f, 2.2f, MC_INK);
  } else {
    const float r = 3.0f + s * 1.5f;
    mcC(x - d, y, r, MC_INK); mcC(x + d, y, r, MC_INK);
    mcC(x - d + 1.2f, y - 1.4f, 1.3f, MC_WHITE); mcC(x + d + 1.2f, y - 1.4f, 1.3f, MC_WHITE);
  }
  if (s > 0.65f) { mcL(x - d - 4, y - 6, x - d + 3, y - 9, 2, MC_INK); mcL(x + d + 4, y - 6, x + d - 3, y - 9, 2, MC_INK); }
  if (mcTalk)          mcE(x, y + 8, 3.2f, 1.2f + 2.6f * fabsf(sinf(t * 9.0f)), MC_INK);
  else if (s > 0.65f)  mcA(x, y + 12, 4, 1.15f, 1.85f, 2.2f, MC_INK);
  else                 mcA(x, y + 5, 4.5f, 0.15f, 0.85f, 2.2f, MC_INK);
  if (s < 0.65f) { mcE(x - d - 6, y + 6, 3.5f, 2.2f, cheek); mcE(x + d + 6, y + 6, 3.5f, 2.2f, cheek); }
}
inline uint16_t mcMix(uint16_t a, uint16_t b, float s) { return lerp565(a, b, (uint8_t)(constrain(s, 0.0f, 1.0f) * 255)); }
#define MC_PINK RGB565(249, 168, 192)
inline uint16_t mcShadow() { return darkMode ? RGB565(28, 42, 58) : RGB565(208, 216, 230); }

// ======================= Personaggi =======================
void mcNuvoletta(float b, float s, float t) {
  const float k = 0.82f + 0.2f * b;
  // sul tema chiaro la nuvola bianca sparirebbe: tinta piu' scura
  const uint16_t c = darkMode ? mcMix(RGB565(238, 244, 255), RGB565(139, 150, 179), s)
                              : mcMix(RGB565(176, 200, 238), RGB565(125, 137, 170), s);
  if (s < 0.35f) {                                 // arcobaleno: semicerchi uno dentro l'altro
    const uint16_t rb[4] = {RGB565(248, 113, 113), RGB565(251, 191, 36), RGB565(52, 211, 153), RGB565(96, 165, 250)};
    mcClipY = 74;
    for (int i = 0; i < 4; i++) mcC(60, 74, 54 - i * 4, rb[i]);
    mcC(60, 74, 38, COL_BG);
    mcClipY = 1e6f;
  } else if (s > 0.5f) {                           // pioggia solo se agitata
    for (int i = 0; i < 5; i++) { const float y = fmodf(t * 45 + i * 17, 34); mcL(36 + i * 12, 82 + y, 34 + i * 12, 87 + y, 2.2f, RGB565(96, 165, 250)); }
    if (s > 0.8f && fmodf(t, 2.6f) < 0.3f) {
      mcT(64, 78, 52, 98, 66, 94, RGB565(251, 191, 36)); mcT(56, 95, 73, 91, 55, 114, RGB565(251, 191, 36));
    }
  }
  mcC(60 - 25 * k, 64, 16 * k, c); mcC(60 + 25 * k, 64, 16 * k, c);
  mcC(60 - 9 * k, 52, 20 * k, c);  mcC(60 + 13 * k, 54, 17 * k, c);
  mcR(60 - 38 * k, 60, 76 * k, 21 * k, 10 * k, c);
  mcFace(60, 62, 10, s, t, MC_PINK);
}
void mcGoccia(float b, float s, float t) {
  const float j = s > 0.65f ? sinf(t * 38) * 1.6f * s : 0, w = 36 - 7 * b + (1 - s) * 4, h = 22 + 13 * b, y = 100 - h, x = 60 + j;
  const uint16_t c = RGB565(45, 212, 191);
  mcE(60, 102, w + 3, 4, mcShadow());
  mcE(x, y, w, h, c); mcT(x - 12, y - h + 5, x, y - h - 13, x + 12, y - h + 5, c); mcC(x, y - h - 10, 3, c);
  mcE(x - w * 0.5f, y - h * 0.45f, 5, 3.5f, RGB565(184, 255, 242));
  mcFace(x, y - 2, 11, s, t, MC_PINK);
}
void mcPesce(float b, float s, float t) {
  const float r = 23 + 13 * b, sp = 3 + 9 * s;
  mcT(60 + r - 4, 60, 60 + r + 13, 48, 60 + r + 13, 74, RGB565(245, 158, 11));
  for (int i = 0; i < 14; i++) {
    const float a = i / 14.0f * 6.28318f + 0.2f;
    mcT(60 + cosf(a - 0.12f) * r, 60 + sinf(a - 0.12f) * r, 60 + cosf(a) * (r + sp), 60 + sinf(a) * (r + sp),
        60 + cosf(a + 0.12f) * r, 60 + sinf(a + 0.12f) * r, RGB565(217, 119, 6));
  }
  mcC(60, 60, r, RGB565(251, 191, 36)); mcE(60, 60 + r * 0.55f, r * 0.72f, r * 0.4f, RGB565(255, 243, 209));
  mcFace(56, 56, 10, s, t, RGB565(251, 146, 60));
  for (int i = 0; i < 3; i++) {                    // bollicine
    const float y = 44 - fmodf(t * 9 + i * 11, 33), x = 30 - i * 3, q = 2.0f + i * 0.8f;
    mcC(x, y, q, RGB565(125, 211, 252)); mcC(x, y, q - 1.2f, COL_BG);
  }
}
void mcMedusa(float b, float s, float t) {
  const float w = 25 + 9 * b, v = 1.5f + s * 5;
  const uint16_t c = mcMix(RGB565(196, 181, 253), RGB565(139, 123, 216), s);
  for (int i = 0; i < 5; i++) {
    float px = 0, py = 0;
    for (int q = 0; q < 8; q++) {
      const float x = 60 + (i - 2) * w * 0.38f + sinf(t * v + q * 0.7f + i) * (1 + q * 0.55f), y = 60 + q * (5.0f + b);
      if (q) mcL(px, py, x, y, 3.4f, (i & 1) ? RGB565(240, 171, 252) : RGB565(167, 139, 250));
      px = x; py = y;
    }
  }
  mcClipY = 62; mcE(60, 60, w, 32, c); mcClipY = 1e6f;
  for (int i = 0; i < 5; i++) mcC(60 + (i - 2) * w * 0.4f, 61, w * 0.2f, c);
  mcE(60 - w * 0.45f, 41, 5, 3, RGB565(241, 236, 255));
  mcFace(60, 49, 9, s, t, RGB565(240, 171, 252));
}
void mcFlame(float k, float h, float b, float f, uint16_t c) {
  const float H = 78 * h * k, W = 27 * k * (0.9f + 0.1f * b), B = 102;
  const float q[4][8] = {                          // 4 curve di Bezier: punta, fianco destro, base, fianco sinistro
    {60 + f * k, B - H, 60 + W * 0.3f + f * 0.5f, B - H * 0.7f, 60 + W * 1.25f, B - H * 0.5f, 60 + W, B - H * 0.22f},
    {60 + W, B - H * 0.22f, 60 + W * 0.9f, B - H * 0.06f, 60 + W * 0.45f, B, 60, B},
    {60, B, 60 - W * 0.45f, B, 60 - W * 0.9f, B - H * 0.06f, 60 - W, B - H * 0.22f},
    {60 - W, B - H * 0.22f, 60 - W * 1.25f, B - H * 0.5f, 60 - W * 0.3f + f * 0.5f, B - H * 0.7f, 60 + f * k, B - H}};
  float p[48];
  for (int j = 0; j < 4; j++) for (int i = 0; i < 6; i++) {
    const float u = i / 6.0f, v = 1 - u, a0 = v * v * v, a1 = 3 * v * v * u, a2 = 3 * v * u * u, a3 = u * u * u;
    for (int d = 0; d < 2; d++) p[(j * 6 + i) * 2 + d] = a0 * q[j][d] + a1 * q[j][2 + d] + a2 * q[j][4 + d] + a3 * q[j][6 + d];
  }
  mcPoly(p, 24, c);
}
void mcFiammella(float b, float s, float t) {
  const float h = 0.8f + 0.28f * b, f = sinf(t * (3 + s * 12)) * (1 + s * 5);
  mcFlame(1, h, b, f, RGB565(249, 115, 22)); mcFlame(0.78f, h, b, f, RGB565(251, 191, 36)); mcFlame(0.5f, h, b, f, RGB565(255, 240, 184));
  mcFace(60, 82, 9, s, t, RGB565(251, 113, 133));
  mcR(38, 104, 44, 6, 3, RGB565(139, 94, 60));
}
void mcFantasmino(float b, float s, float t) {
  const float y = 20 - 16 * b, x = 60 + (s > 0.65f ? sinf(t * 30) * 1.5f : 0);
  const uint16_t c = darkMode ? mcMix(RGB565(243, 246, 255), RGB565(170, 184, 220), s)
                              : mcMix(RGB565(190, 200, 238), RGB565(140, 152, 200), s);
  mcE(60, 109, 20 - 5 * b, 3, mcShadow());
  mcC(x, 44 + y, 25, c); mcR(x - 25, 44 + y, 50, 34, 0, c);
  for (int i = 0; i < 4; i++) mcC(x - 18.7f + i * 12.5f, 78 + y + sinf(t * 3 + i) * 1.5f, 6.3f, c);
  mcE(x - 26, 58 + y, 5, 8, c); mcE(x + 26, 58 + y, 5, 8, c);
  mcFace(x, 46 + y, 9, s, t, MC_PINK);
}

uint8_t mascot = 0;                                // personaggio scelto (salvato in NVS, sincronizzato con l'app)

// Disegna la mascotte nel buffer: centro (cx, cy) in pixel, sc = pixel per unita' della griglia
void mascotDraw(uint16_t *buf, int w, int h, float cx, float cy, float sc, float b, float s, float t) {
  mc = {buf, w, h, sc, cx - 60 * sc, cy - 60 * sc};
  mcClipY = 1e6f;
  b = constrain(b, 0.0f, 1.0f); s = constrain(s, 0.0f, 1.0f);
  switch (mascot) {
    case 1: mcGoccia(b, s, t); break;
    case 2: mcPesce(b, s, t); break;
    case 3: mcMedusa(b, s, t); break;
    case 4: mcFiammella(b, s, t); break;
    case 5: mcFantasmino(b, s, t); break;
    default: mcNuvoletta(b, s, t); break;
  }
}

// ======================= Frasi =======================
// Solo ASCII. Nei fumetti piccoli max 2 righe da ~126 px, nelle frasi di respiro una riga da ~230 px
// (lo controlla il test in host_test). Neutre nel genere e senza promesse ("passera' tra poco").
const char *MASCOT_SAY[MASCOT_N][3] = {
  {"Le nuvole\npassano", "Che tempo fa\nli' dentro?", "Oggi volo\nbassa bassa"},
  {"Una goccia\nalla volta", "Mi adatto\na tutto", "Plic!"},
  {"Mi gonfio, poi\nmi sgonfio", "Niente spine,\npromesso", "Blub blub"},
  {"Segui la\ncorrente", "Fluttuo qui\ncon te", "Senza fretta,\ncome il mare"},
  {"Basta una\npiccola luce", "Ti scaldo\nun po'?", "Resto accesa\nper te"},
  {"Io, far paura?\nMacche'!", "Ci sono, anche\nin silenzio", "Fluttuare\nrilassa molto"}};
const char *SAY_MENU[5] = {
  "Partiamo\nsubito", "Rallentiamo\ninsieme", "Scegli tu\nl'esercizio", "Ascolto il\ntuo battito", "Luci, suoni\ne mascotte"};
constexpr uint8_t SAY_BREATH_N = 8;
const char *SAY_BREATH[SAY_BREATH_N] = {
  "Respira con me", "Sono qui con te", "Piano, senza fretta", "Un respiro alla volta",
  "Spalle morbide", "Senti i piedi a terra", "Va bene cosi'", "Continuiamo insieme"};
