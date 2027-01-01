#pragma once
// Mascotte: 7 personaggi disegnati via codice (nessuna immagine), con antialiasing, piu' le frasi che dicono.
// Le coordinate dei disegni sono su una griglia 120x120; McTarget le porta alla dimensione voluta.
// Non dipende dal display: scrive in un buffer RGB565 qualsiasi (si riusa quello del canvas).
//   b = respiro 0..1 (0 = sgonfia, 1 = piena)   s = agitazione 0..1 (0 = serena)   t = tempo in secondi
// Per aggiungerne una: funzione di disegno + voce in MASCOT_NAME, MASCOT_ID (codice nuovo), MASCOT_SAY e nello
// switch di mascotDraw, poi lo stesso nell'app (Mascots.kt).
#include "types.h"
#include "theme.h"

constexpr uint8_t MASCOT_N = 7;
const char *MASCOT_NAME[MASCOT_N] = {"Ranocchio", "Germoglio", "Gattino", "Pesce palla", "Fiammella", "Fantasmino", "Squalo"};
// Codice fisso di ogni mascotte: e' quello salvato in NVS e scambiato con l'app. Non riusare mai un codice
// (0 Nuvoletta, 1 Goccia e 3 Medusa: tolte nella v5.3). L'ordine nel menu invece si puo' cambiare.
const uint8_t MASCOT_ID[MASCOT_N] = {6, 7, 8, 2, 4, 5, 9};
inline uint8_t mascotFromId(uint8_t id) { for (uint8_t i = 0; i < MASCOT_N; i++) if (MASCOT_ID[i] == id) return i; return 0xFF; }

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
// Occhi e bocca sciolti, per i musetti che non usano mcFace
void mcEyes(float x, float y, float d, float s, float t, float r0 = 3.0f) {
  if (s < 0.35f || fmodf(t, 3.7f) < 0.14f) { mcA(x - d, y, 4, 0.1f, 0.9f, 2.2f, MC_INK); mcA(x + d, y, 4, 0.1f, 0.9f, 2.2f, MC_INK); }
  else { const float r = r0 + s * 1.5f; for (int i = -1; i <= 1; i += 2) { mcC(x + i * d, y, r, MC_INK); mcC(x + i * d + 1.2f, y - 1.4f, 1.3f, MC_WHITE); } }
}
void mcMouth(float x, float y, float w, float s, float t) {
  if (mcTalk) mcE(x, y + 3, 3.2f, 1.2f + 2.6f * fabsf(sinf(t * 9)), MC_INK);
  else if (s > 0.65f) mcA(x, y + w, w, 1.2f, 1.8f, 2.2f, MC_INK);
  else mcA(x, y - w * 0.4f, w, 0.15f, 0.85f, 2.2f, MC_INK);
}
void mcRana(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(74, 200, 110), RGB565(110, 165, 110), s), d = RGB565(46, 150, 84), l = RGB565(206, 246, 180);
  mcE(60, 106, 36, 4, mcShadow());
  mcE(31, 98, 14, 8, d); mcE(89, 98, 14, 8, d); mcE(60, 86, 31, 20, c);
  mcE(42, 104, 9, 4, c); mcE(78, 104, 9, 4, c);
  mcE(60, 56, 36, 23, c); mcC(40, 36, 12, c); mcC(80, 36, 12, c);
  mcC(40, 36, 8.5f, MC_WHITE); mcC(80, 36, 8.5f, MC_WHITE);
  mcE(60, 78 + 3 * b, 13 + 15 * b, 7 + 12 * b, l); mcE(53 - 4 * b, 73, 3 + 2 * b, 2 + b, MC_WHITE);
  mcEyes(60, 37, 20, s, t, 3.6f);
  if (mcTalk || s > 0.65f) mcMouth(60, 56, 7, s, t); else mcA(60, 47, 15, 0.15f, 0.85f, 2.4f, MC_INK);
  mcE(30, 56, 4.5f, 2.8f, MC_PINK); mcE(90, 56, 4.5f, 2.8f, MC_PINK);
}
void mcGermoglio(float b, float s, float t) {
  const uint16_t pot = RGB565(226, 124, 84), rim = RGB565(242, 150, 106), g = mcMix(RGB565(84, 204, 110), RGB565(160, 170, 90), s), g2 = RGB565(50, 160, 84);
  const float H = 24 + 14 * b, tip = 62 - H, bend = s * 12 + sinf(t * 1.1f) * 1.5f, x = 60 + bend, L = 15 + 9 * b, dr = s * 14 - 5 * b;
  mcE(60, 109, 28, 4, mcShadow());
  mcL(60, 66, 60 + bend * 0.35f, 62 - H * 0.5f, 4.5f, g2); mcL(60 + bend * 0.35f, 62 - H * 0.5f, x, tip + 4, 4, g2);
  const float my = 62 - H * 0.45f, mx = 60 + bend * 0.35f;
  for (int i = -1; i <= 1; i += 2) for (int k = 0; k < 7; k++) { const float u = k / 6.0f; mcC(mx + i * (3 + L * 1.25f * u), my - 5 * sinf(u * 3.14f) - 4 * u * (1 + b) + dr * u, 1.5f + 6.2f * sinf(0.25f + u * 2.65f), g); }
  // bocciolo; con la calma il fiore si apre poco a poco (negli esercizi si vede sbocciare)
  const float fl = constrain((0.42f - s) / 0.2f, 0.0f, 1.0f);
  if (fl < 1) {
    mcE(x, tip - 1, 5 + 2 * b, 7.5f + 3 * b, mcMix(RGB565(252, 150, 195), RGB565(214, 150, 170), s));
    mcClipY = tip + 12; mcE(x, tip + 5 + 2 * b, 5.5f + 2 * b, 4 + b, g2); mcClipY = 1e6f;
  }
  if (fl > 0) {
    for (int i = 0; i < 6; i++) { const float a = i * 1.0472f + t * 0.15f, q = (6 + 2 * b) * fl; mcC(x + cosf(a) * q, tip + sinf(a) * q, (4.5f + 1.5f * b) * (0.4f + 0.6f * fl), RGB565(252, 170, 205)); }
    mcC(x, tip, (4.5f + b) * fl, RGB565(253, 212, 80));
  }
  const float p[8] = {34, 70, 86, 70, 80, 106, 40, 106}; mcPoly(p, 4, pot); mcR(30, 64, 60, 12, 4, rim);
  mcFace(60, 86, 11, s, t, RGB565(255, 176, 150));
}
void mcGattino(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(250, 176, 92), RGB565(206, 156, 110), s), d = RGB565(222, 132, 54), w = RGB565(255, 243, 222);
  const float tw = s > 0.65f ? 11 : 7, sw = sinf(t * (1.3f + s * 5)) * 5, hy = 47 - 2 * b;
  mcE(60, 107, 34, 4, mcShadow());
  float px = 82, py = 98; for (int i = 1; i <= 7; i++) { const float u = i / 7.0f, x = 82 + 22 * sinf(u * 2.0f) + sw * u, y = 98 - 42 * u * u; mcL(px, py, x, y, tw, i > 5 ? d : c); px = x; py = y; }
  mcE(60, 88, 23 + 6 * b, 20 + 2 * b, c); mcE(60, 92, 13 + 6 * b, 14 + 2 * b, w);
  mcE(48, 104, 8, 4.5f, w); mcE(72, 104, 8, 4.5f, w);
  const float ex = s > 0.65f ? 9 : 0;
  for (int i = -1; i <= 1; i += 2) { mcT(60 + i * 29, hy - 2, 60 + i * (27 + ex), hy - 32 + ex * 1.3f, 60 + i * 8, hy - 20, c); mcT(60 + i * 24, hy - 8, 60 + i * (24 + ex * 0.8f), hy - 25 + ex * 1.2f, 60 + i * 13, hy - 18, MC_PINK); }
  mcE(60, hy, 31, 25, c);
  mcL(60, hy - 23, 60, hy - 15, 3.5f, d); mcL(51, hy - 21, 52, hy - 15, 3, d); mcL(69, hy - 21, 68, hy - 15, 3, d);
  mcE(60, hy + 12, 12, 8, w); mcEyes(60, hy, 13, s, t); mcT(57, hy + 6, 63, hy + 6, 60, hy + 9.5f, RGB565(236, 110, 130));
  if (s > 0.65f || mcTalk) mcMouth(60, hy + 12, 3.5f, s, t); else { mcA(57, hy + 10, 3, 0.05f, 0.95f, 1.8f, MC_INK); mcA(63, hy + 10, 3, 0.05f, 0.95f, 1.8f, MC_INK); }
  const uint16_t wh = darkMode ? w : d; for (int i = -1; i <= 1; i += 2) { mcL(60 + i * 23, hy + 9, 60 + i * 38, hy + 6, 1.2f, wh); mcL(60 + i * 23, hy + 13, 60 + i * 37, hy + 15, 1.2f, wh); }
}
// Di profilo, guarda a sinistra
void mcSqualo(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(112, 176, 230), RGB565(138, 158, 182), s), d = mcMix(RGB565(78, 140, 200), RGB565(106, 126, 152), s), w = darkMode ? RGB565(244, 250, 255) : RGB565(214, 229, 246);
  const float v = 1.6f + s * 5, tl = sinf(t * v) * 2.5f, rx = 32 + 3 * b, ry = 23 + 6 * b, y = 67 - 4 * b, top = y - ry;
  mcE(56, 109, 31 - 4 * b, 3.5f, mcShadow());
  // coda a mezzaluna, punte tonde
  const float ex = 95, ey = y - 7 + tl;
  { const float p[12] = {ex - 3, ey - 2, ex + 7, ey - 9, ex + 14, ey - 24 + tl, ex + 18, ey - 23 + tl, ex + 16, ey - 8, ex + 9, ey + 2}; mcPoly(p, 6, d); mcC(ex + 16, ey - 23 + tl, 2, d); }
  { const float p[10] = {ex - 3, ey - 1, ex + 9, ey - 4, ex + 13, ey + 4, ex + 15, ey + 14 + tl, ex + 11, ey + 15 + tl}; mcPoly(p, 5, d); mcC(ex + 13, ey + 14.5f + tl, 2, d); }
  // pinna sul dorso: bordo davanti curvo, punta tonda piegata indietro
  { const float p[16] = {42, top + 7, 48, top - 3, 55, top - 11, 64, top - 17, 69, top - 17, 67, top - 9, 68, top - 1, 73, top + 9}; mcPoly(p, 8, d); mcC(66.8f, top - 16, 2.6f, d); }
  // corpo: testa grande che si assottiglia verso la coda
  for (int i = 0; i <= 12; i++) { const float u = i / 12.0f; mcC(54 + 43 * u, y - 7 * u * u + tl * u * u, (ry - 1) * (1 - u) * (1 - 0.1f * u) + 4.5f * u, c); }
  mcE(48, y, rx, ry, c);
  mcE(27, y - 1, 17, 12 + b, c);                                          // muso a punta
  mcE(47, y + ry * 0.52f, rx * 0.76f, ry * 0.45f, w);                     // pancia
  for (int k = 0; k < 3; k++) mcA(61 + k * 5, y - 3, 6, 0.8f, 1.2f, 1.7f, d);   // branchie
  // pinna davanti
  { const float f = tl - 5 * b, p[8] = {54, y + 7, 66, y + 6, 76, y + 21 + f, 72, y + 23 + f}; mcPoly(p, 4, d); mcC(73.8f, y + 21.5f + f, 2.3f, d); mcE(60, y + 7, 6, 3, d); }
  // musetto
  const float ox = 36, oy = y - 5;
  if (s < 0.35f || fmodf(t, 3.7f) < 0.14f) mcA(ox, oy - 1, 5.5f, 0.1f, 0.9f, 2.6f, MC_INK);
  else { mcE(ox, oy, 5.4f + s, 6.4f + s, MC_INK); mcC(ox - 1.8f, oy - 2.4f, 2.3f, MC_WHITE); mcC(ox + 2, oy + 2.4f, 1.1f, MC_WHITE); }
  if (s > 0.65f) mcL(ox - 5, oy - 12, ox + 4, oy - 10, 2, MC_INK);
  if (mcTalk) mcE(27, y + 10, 3.6f, 1.4f + 2.8f * fabsf(sinf(t * 9)), MC_INK);
  else if (s > 0.65f) mcA(28, y + 14, 4.5f, 1.15f, 1.85f, 2.2f, MC_INK);
  else {                                                                  // sorriso aperto con due dentini
    const float m = y + 6.5f, p[12] = {19.5f, m, 36.5f, m, 35, m + 4.5f, 31, m + 7.6f, 26, m + 7.6f, 21.5f, m + 4.5f}; mcPoly(p, 6, RGB565(150, 50, 80));
    mcE(28.5f, m + 6, 3.6f, 1.6f, RGB565(250, 130, 150));
    mcT(21.5f, m, 26, m, 23.7f, m + 3.6f, MC_WHITE); mcT(30, m, 34.5f, m, 32.2f, m + 3.6f, MC_WHITE);
    mcL(19.5f, m, 35.5f, m, 1.5f, MC_INK); mcL(35.5f, m, 38.5f, m - 2.6f, 1.5f, MC_INK);   // angolo all'insu'
  }
  if (s < 0.65f) mcE(46, y + 5, 4.4f, 2.8f, MC_PINK);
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

uint8_t mascot = 0;                                // posizione 0..MASCOT_N-1 (in NVS e all'app va MASCOT_ID[mascot])

// Disegna la mascotte nel buffer: centro (cx, cy) in pixel, sc = pixel per unita' della griglia
void mascotDraw(uint16_t *buf, int w, int h, float cx, float cy, float sc, float b, float s, float t) {
  mc = {buf, w, h, sc, cx - 60 * sc, cy - 60 * sc};
  mcClipY = 1e6f;
  b = constrain(b, 0.0f, 1.0f); s = constrain(s, 0.0f, 1.0f);
  switch (mascot) {
    case 1: mcGermoglio(b, s, t); break;
    case 2: mcGattino(b, s, t); break;
    case 3: mcPesce(b, s, t); break;
    case 4: mcFiammella(b, s, t); break;
    case 5: mcFantasmino(b, s, t); break;
    case 6: mcSqualo(b, s, t); break;
    default: mcRana(b, s, t); break;
  }
}

// ======================= Frasi =======================
// Solo nel menu: negli esercizi niente frasi, solo istruzioni. ASCII, max 2 righe da ~126 px
// (lo controlla il test in host_test). Neutre nel genere e senza promesse ("passera' tra poco").
const char *MASCOT_SAY[MASCOT_N][3] = {
  {"Un salto\nalla volta", "Cra cra!", "Gonfio la gola,\npoi la sgonfio"},
  {"Si cresce\npiano piano", "Una foglia\nal giorno", "Con la calma\nfiorisco"},
  {"Prrr...", "Fusa in\narrivo", "Mi acciambello\nqui con te"},
  {"Mi gonfio, poi\nmi sgonfio", "Niente spine,\npromesso", "Blub blub"},
  {"Basta una\npiccola luce", "Ti scaldo\nun po'?", "Resto accesa\nper te"},
  {"Io, far paura?\nMacche'!", "Ci sono, anche\nin silenzio", "Fluttuare\nrilassa molto"},
  {"Tanti denti,\nzero morsi", "Nuoto piano,\nrespiro piano", "Un giro\nal largo?"}};
const char *SAY_MENU[6] = {
  "Partiamo\nsubito", "Rallentiamo\ninsieme", "Scegli tu\nl'esercizio", "Ascolto il\ntuo battito", "Guarda quanta\nstrada fatta", "Luci, suoni\ne mascotte"};
