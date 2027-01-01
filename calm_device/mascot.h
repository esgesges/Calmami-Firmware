#pragma once
// Mascotte: 12 personaggi disegnati via codice (nessuna immagine), con antialiasing, piu' le frasi che dicono.
// Le coordinate dei disegni sono su una griglia 120x120; McTarget le porta alla dimensione voluta.
// Non dipende dal display: scrive in un buffer RGB565 qualsiasi (si riusa quello del canvas).
//   b = respiro 0..1 (0 = sgonfia, 1 = piena)   s = agitazione 0..1 (0 = serena)   t = tempo in secondi
// Per aggiungerne una: funzione di disegno + voce in MASCOT_NAME, MASCOT_ID (codice nuovo), MASCOT_SAY e nello
// switch di mascotDraw, poi lo stesso nell'app (Mascots.kt).
#include "types.h"
#include "theme.h"

constexpr uint8_t MASCOT_N = 12;
const char *MASCOT_NAME[MASCOT_N] = {"Ranocchio", "Germoglio", "Gattino", "Pesce palla", "Fiammella", "Fantasmino", "Squalo",
  "Panda", "Stella", "Luna", "Koala", "Tartaruga"};
// Codice fisso di ogni mascotte: e' quello salvato in NVS e scambiato con l'app. Non riusare mai un codice
// (0 Nuvoletta, 1 Goccia e 3 Medusa: tolte nella v5.3). L'ordine nel menu invece si puo' cambiare.
const uint8_t MASCOT_ID[MASCOT_N] = {6, 7, 8, 2, 4, 5, 9, 10, 11, 12, 13, 14};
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

// ======================= Posa =======================
// Cio' che si vede insegue i valori richiesti: nessuna parte cambia di colpo, nemmeno passando da una schermata all'altra.
// t riparte da 0 ogni MC_LOOP secondi (200 pi greco): con velocita' multiple di 0.01 rad/s la ripartenza non si nota.
constexpr float MC_LOOP = 628.31853f;
struct McPose {
  float t = -1, b = 0, late = 0, s = 0;            // late = respiro in ritardo, per le parti leggere (code, pinne, foglie)
  float calm = 0, worry = 0, talk = 0;             // 0..1: occhi chiusi sereni, faccia preoccupata, bocca che parla
  float sp = 0;                                    // integrale di s: sin(t * v + sp * k) cambia velocita' senza salti
  bool isCalm = false, isWorry = false;
};
McPose mp;
bool mcTalk = false;                               // la bocca si muove mentre parla
inline float mcLerp(float a, float b, float k) { return a + (b - a) * k; }
inline float mcEase(float k) { k = constrain(k, 0.0f, 1.0f); return k * k * (3 - 2 * k); }
void mcPoseTo(float b, float s, float t) {
  float dt = t - mp.t; if (dt < 0 && mp.t >= 0) dt += MC_LOOP;
  const bool snap = mp.t < 0 || dt > 0.6f;         // era fuori scena: riparte gia' nella posa giusta
  if (dt > 0.2f) dt = 0.2f;
  mp.t = t;
  auto to = [&](float &v, float want, float tau) { v = snap ? want : v + (want - v) * (1 - expf(-dt / tau)); };
  to(mp.b, b, 0.08f); to(mp.late, b, 0.30f); to(mp.s, s, 0.35f);
  mp.isCalm = s < (mp.isCalm ? 0.38f : 0.35f); mp.isWorry = s > (mp.isWorry ? 0.62f : 0.65f);      // soglie con margine
  to(mp.calm, mp.isCalm, 0.16f); to(mp.worry, mp.isWorry, 0.16f); to(mp.talk, mcTalk, 0.07f);
  mp.sp = fmodf(mp.sp + mp.s * dt, MC_LOOP);
}
// Palpebra 0..1: si chiude in fretta, si riapre piu' piano, a intervalli irregolari (ogni tanto due volte)
float mcBlink(float t) {
  const float P = MC_LOOP / 170; const int n = (int)(t / P);
  float u = t - n * P - 0.3f - 2.4f * ((n * 37) % 100) / 100.0f;
  if (n % 5 == 2 && u > 0.30f) u -= 0.30f;
  if (u <= 0 || u >= 0.26f) return 0;
  return u < 0.08f ? mcEase(u / 0.08f) : 1 - mcEase((u - 0.11f) / 0.15f);
}
float mcSyl(float t) { return (0.5f - 0.5f * cosf(t * 17)) * (0.75f + 0.25f * sinf(t * 5.3f)); }    // apertura della bocca, a sillabe

// ======================= Faccia =======================
const uint16_t MC_INK = RGB565(20, 26, 44), MC_WHITE = RGB565(255, 255, 255);
// Linea curva: d = freccia (positiva = sorriso), d2 = doppia curva da gatto
void mcCurve(float x, float y, float hw, float d, float d2, float w, uint16_t c) {
  const int n = d2 != 0 ? 12 : 8; float px = 0, py = 0;
  for (int i = 0; i <= n; i++) {
    const float u = 2.0f * i / n - 1, v = 2 * fabsf(u) - 1, qx = x + hw * u, qy = y + d * (1 - u * u) + d2 * (1 - v * v);
    if (i) mcL(px, py, qx, qy, w, c);
    px = qx; py = qy;
  }
}
// Un occhio: aperto -> si schiaccia fino a una linea -> la linea si incurva. Ritorna l'apertura (serve ai riflessi).
float mcEye(float x, float y, float rx, float ry, float R, float w, float t) {
  const float o = (1 - mp.calm) * (1 - mcBlink(t)), hw = 0.95f * R, q = 0.3f;
  if (o > q) {
    const float k = (o - q) / (1 - q);
    mcE(x, y + 1.5f * (1 - k), mcLerp(hw + w * 0.5f, rx, mcEase(k * 2)), mcLerp(w * 0.5f, ry, k), MC_INK);
    return k;
  }
  const float k = 1 - o / q; mcCurve(x, mcLerp(y + 1.5f, y + 0.31f * R, k), hw, 0.69f * R * k, 0, w, MC_INK);
  return 0;
}
void mcGlint(float x, float y, float r, float k) { if (k > 0.25f) mcE(x, y, r * mcEase(k * 1.5f), r * k, MC_WHITE); }
void mcEyes(float x, float y, float d, float s, float t, float r0 = 3.0f) {
  const float r = r0 + s * 1.5f;
  for (int i = -1; i <= 1; i += 2) { const float k = mcEye(x + i * d, y, r, r, 4, 2.2f, t); mcGlint(x + i * d + 1.2f, y - 1.4f * k, 1.3f, k); }
}
// Bocca: da serena (0) a preoccupata (1); parlando si chiude in un ovale che si apre a sillabe, centrato su yt
void mcMouth(float x, float y0, float hw0, float d0, float d2, float y1, float hw1, float d1, float yt, float w, float t) {
  const float k = mp.worry, e = mp.talk;
  if (e < 0.97f) mcCurve(x, mcLerp(mcLerp(y0, y1, k), yt, e), mcLerp(mcLerp(hw0, hw1, k), 2.1f, e), mcLerp(d0, d1, k) * (1 - e), d2 * (1 - k) * (1 - e), w, MC_INK);
  if (e > 0.03f) mcE(x, yt, 3.2f * mcEase(e * 1.5f), e * (1.2f + 2.6f * mcSyl(t)), MC_INK);
}
void mcFace(float x, float y, float d, float s, float t, uint16_t cheek) {
  const float k = mp.worry, c = 1 - k;
  mcEyes(x, y, d, s, t);
  if (k > 0.05f) for (int i = -1; i <= 1; i += 2) mcL(x + i * (d + 0.5f + 3.5f * k), y - 7.5f + 1.5f * k, x + i * (d + 0.5f - 3.5f * k), y - 7.5f - 1.5f * k, 2 * k, MC_INK);
  mcMouth(x, y + 7, 4, 2.5f, 0, y + 10.2f, 3.6f, -2.2f, y + 8, 2.2f, t);
  if (c > 0.05f) for (int i = -1; i <= 1; i += 2) mcE(x + i * (d + 6), y + 6, 3.5f * c, 2.2f * c, cheek);
}
inline uint16_t mcMix(uint16_t a, uint16_t b, float s) { return lerp565(a, b, (uint8_t)(constrain(s, 0.0f, 1.0f) * 255)); }
#define MC_PINK RGB565(249, 168, 192)
inline uint16_t mcShadow() { return darkMode ? RGB565(28, 42, 58) : RGB565(208, 216, 230); }

// ======================= Personaggi =======================
void mcRana(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(74, 200, 110), RGB565(110, 165, 110), s), d = RGB565(46, 150, 84), l = RGB565(206, 246, 180);
  mcE(60, 106, 36, 4, mcShadow());
  mcE(31, 98, 14, 8, d); mcE(89, 98, 14, 8, d); mcE(60, 86, 31, 20, c);
  mcE(42, 104, 9, 4, c); mcE(78, 104, 9, 4, c);
  mcE(60, 56, 36, 23, c); mcC(40, 36, 12, c); mcC(80, 36, 12, c);
  mcC(40, 36, 8.5f, MC_WHITE); mcC(80, 36, 8.5f, MC_WHITE);
  mcE(60, 78 + 3 * b, 13 + 15 * b, 7 + 12 * b, l); mcE(53 - 4 * b, 73, 3 + 2 * b, 2 + b, MC_WHITE);
  mcEyes(60, 37, 20, s, t, 3.6f);
  mcMouth(60, 53.8f, 13.4f, 8.2f, 0, 58.9f, 5.7f, -2.9f, 59, 2.4f, t);
  mcE(30, 56, 4.5f, 2.8f, MC_PINK); mcE(90, 56, 4.5f, 2.8f, MC_PINK);
}
void mcGermoglio(float b, float s, float t) {
  const uint16_t pot = RGB565(226, 124, 84), rim = RGB565(242, 150, 106), g = mcMix(RGB565(84, 204, 110), RGB565(160, 170, 90), s), g2 = RGB565(50, 160, 84);
  const float H = 24 + 14 * b, tip = 62 - H, bend = s * 12 + sinf(t * 1.1f) * 2, x = 60 + s * 12 + sinf(t * 1.1f - 0.5f) * 2.6f, L = 15 + 9 * mp.late, dr = s * 14 - 5 * mp.late;
  mcE(60, 109, 28, 4, mcShadow());
  mcL(60, 66, 60 + bend * 0.35f, 62 - H * 0.5f, 4.5f, g2); mcL(60 + bend * 0.35f, 62 - H * 0.5f, x, tip + 4, 4, g2);
  const float my = 62 - H * 0.45f, mx = 60 + bend * 0.35f;
  for (int i = -1; i <= 1; i += 2) for (int k = 0; k < 7; k++) { const float u = k / 6.0f; mcC(mx + i * (3 + L * 1.25f * u), my - 5 * sinf(u * 3.14f) - 4 * u * (1 + mp.late) + (dr + sinf(t * 1.1f - 0.9f + i * 0.5f) * 1.8f) * u, 1.5f + 6.2f * sinf(0.25f + u * 2.65f), g); }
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
  const float tw = 7 + 4 * mp.worry, ph = t * 1.3f + mp.sp * 5, hy = 47 - 2.5f * mp.late;
  mcE(60, 107, 34, 4, mcShadow());
  float px = 82, py = 98; for (int i = 1; i <= 10; i++) { const float u = i / 10.0f, x = 82 + 22 * sinf(u * 2.0f) + 5.5f * u * sinf(ph - 1.6f * u), y = 98 - 42 * u * u; mcL(px, py, x, y, tw, i > 7 ? d : c); px = x; py = y; }
  mcE(60, 88, 23 + 6 * b, 20 + 2 * b, c); mcE(60, 92, 13 + 6 * b, 14 + 2 * b, w);
  mcE(48, 104, 8, 4.5f, w); mcE(72, 104, 8, 4.5f, w);
  const float ex = 9 * mp.worry;
  for (int i = -1; i <= 1; i += 2) { mcT(60 + i * 29, hy - 2, 60 + i * (27 + ex), hy - 32 + ex * 1.3f, 60 + i * 8, hy - 20, c); mcT(60 + i * 24, hy - 8, 60 + i * (24 + ex * 0.8f), hy - 25 + ex * 1.2f, 60 + i * 13, hy - 18, MC_PINK); }
  mcE(60, hy, 31, 25, c);
  mcL(60, hy - 23, 60, hy - 15, 3.5f, d); mcL(51, hy - 21, 52, hy - 15, 3, d); mcL(69, hy - 21, 68, hy - 15, 3, d);
  mcE(60, hy + 12, 12, 8, w); mcEyes(60, hy, 13, s, t); mcT(57, hy + 6, 63, hy + 6, 60, hy + 9.5f, RGB565(236, 110, 130));
  mcMouth(60, hy + 10.5f, 6, 0, 2.5f, hy + 13.4f, 2.8f, -1.5f, hy + 14, 1.9f, t);
  const uint16_t wh = darkMode ? w : d; for (int i = -1; i <= 1; i += 2) { mcL(60 + i * 23, hy + 9, 60 + i * 38, hy + 6, 1.2f, wh); mcL(60 + i * 23, hy + 13, 60 + i * 37, hy + 15, 1.2f, wh); }
}
// Di profilo, guarda a sinistra
void mcSqualo(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(112, 176, 230), RGB565(138, 158, 182), s), d = mcMix(RGB565(78, 140, 200), RGB565(106, 126, 152), s), w = darkMode ? RGB565(244, 250, 255) : RGB565(214, 229, 246);
  const float ph = t * 1.6f + mp.sp * 5, tl = sinf(ph) * 2.5f, tt = sinf(ph - 0.8f) * 3.2f, rx = 32 + 3 * b, ry = 23 + 6 * b, y = 67 - 4 * b, top = y - ry;
  mcE(56, 109, 31 - 4 * b, 3.5f, mcShadow());
  // coda a mezzaluna, punte tonde
  const float ex = 95, ey = y - 7 + tl;       // le punte seguono in ritardo (tt)
  { const float p[12] = {ex - 3, ey - 2, ex + 7, ey - 9, ex + 14, ey - 24 + tt, ex + 18, ey - 23 + tt, ex + 16, ey - 8, ex + 9, ey + 2}; mcPoly(p, 6, d); mcC(ex + 16, ey - 23 + tt, 2, d); }
  { const float p[10] = {ex - 3, ey - 1, ex + 9, ey - 4, ex + 13, ey + 4, ex + 15, ey + 14 + tt, ex + 11, ey + 15 + tt}; mcPoly(p, 5, d); mcC(ex + 13, ey + 14.5f + tt, 2, d); }
  // pinna sul dorso: bordo davanti curvo, punta tonda piegata indietro
  { const float p[16] = {42, top + 7, 48, top - 3, 55, top - 11, 64, top - 17, 69, top - 17, 67, top - 9, 68, top - 1, 73, top + 9}; mcPoly(p, 8, d); mcC(66.8f, top - 16, 2.6f, d); }
  // corpo: testa grande che si assottiglia verso la coda
  for (int i = 0; i <= 12; i++) { const float u = i / 12.0f; mcC(54 + 43 * u, y - 7 * u * u + tl * u * u, (ry - 1) * (1 - u) * (1 - 0.1f * u) + 4.5f * u, c); }
  mcE(48, y, rx, ry, c);
  mcE(27, y - 1, 17, 12 + b, c);                                          // muso a punta
  mcE(47, y + ry * 0.52f, rx * 0.76f, ry * 0.45f, w);                     // pancia
  for (int k = 0; k < 3; k++) mcA(61 + k * 5, y - 3, 6, 0.8f, 1.2f, 1.7f, d);   // branchie
  // pinna davanti
  { const float f = sinf(ph - 1.2f) * 2.5f - 5 * mp.late, p[8] = {54, y + 7, 66, y + 6, 76, y + 21 + f, 72, y + 23 + f}; mcPoly(p, 4, d); mcC(73.8f, y + 21.5f + f, 2.3f, d); mcE(60, y + 7, 6, 3, d); }
  // musetto
  const float ox = 36, oy = y - 5;
  const float k = mcEye(ox, oy, 5.4f + s, 6.4f + s, 5.5f, 2.6f, t), g = 1 - mp.worry;
  mcGlint(ox - 1.8f, oy - 2.4f * k, 2.3f, k); mcGlint(ox + 2, oy + 2.4f * k, 1.1f, k);
  if (g < 0.95f) mcL(ox - 0.5f - 4.5f * (1 - g), oy - 11 - (1 - g), ox - 0.5f + 4.5f * (1 - g), oy - 11 + (1 - g), 2 * (1 - g), MC_INK);
  // sorriso aperto con due dentini: parlando la mascella sale e scende; se si preoccupa si richiude in una linea
  const float m = y + 6.5f, q = g * mcLerp(1, 0.25f + 0.9f * mcSyl(t), mp.talk), hx = 0.5f + 0.5f * g;
  if (q > 0.06f) {
    const float p[12] = {28 - 8.5f * hx, m, 28 + 8.5f * hx, m, 28 + 7 * hx, m + 4.5f * q, 28 + 3 * hx, m + 7.6f * q, 28 - 2 * hx, m + 7.6f * q, 28 - 6.5f * hx, m + 4.5f * q}; mcPoly(p, 6, RGB565(150, 50, 80));
    mcE(28.5f, m + 6 * q, 3.6f * hx, 1.6f * q, RGB565(250, 130, 150));
    const float z = 3.6f * (q < 1 ? q : 1); mcT(28 - 6.5f * hx, m, 28 - 2 * hx, m, 28 - 4.3f * hx, m + z, MC_WHITE); mcT(28 + 2 * hx, m, 28 + 6.5f * hx, m, 28 + 4.2f * hx, m + z, MC_WHITE);
  }
  mcCurve(28, mcLerp(y + 12, m, g), mcLerp(4, 8, g), -2.5f * (1 - g), 0, mcLerp(2.2f, 1.5f, g), MC_INK);
  if (g > 0.5f) mcL(36, m, 36 + 2.5f * (2 * g - 1), m - 2.6f * (2 * g - 1), 1.5f, MC_INK);                   // angolo all'insu'
  if (mp.talk * (1 - g) > 0.03f) mcE(28, y + 11, 3.4f, mp.talk * (1 - g) * (1.2f + 2.6f * mcSyl(t)), MC_INK);
  if (g > 0.05f) mcE(46, y + 5, 4.4f * g, 2.8f * g, MC_PINK);
}
void mcPesce(float b, float s, float t) {
  const float r = 23 + 13 * b, sp = 3 + 9 * s;
  const float wg = sinf(t * 2.2f + mp.sp * 4) * 3;                                         // la coda sventola
  mcT(60 + r - 4, 60, 60 + r + 13 - fabsf(wg) * 0.4f, 48 + wg, 60 + r + 13 - fabsf(wg) * 0.4f, 74 + wg, RGB565(245, 158, 11));
  for (int i = 0; i < 14; i++) {
    const float a = i / 14.0f * 6.28318f + 0.2f;
    mcT(60 + cosf(a - 0.12f) * r, 60 + sinf(a - 0.12f) * r, 60 + cosf(a) * (r + sp), 60 + sinf(a) * (r + sp),
        60 + cosf(a + 0.12f) * r, 60 + sinf(a + 0.12f) * r, RGB565(217, 119, 6));
  }
  mcC(60, 60, r, RGB565(251, 191, 36)); mcE(60, 60 + r * 0.55f, r * 0.72f, r * 0.4f, RGB565(255, 243, 209));
  mcFace(56, 56, 10, s, t, RGB565(251, 146, 60));
  for (int i = 0; i < 3; i++) {                    // bollicine: nascono piccole, ondeggiano e svaniscono
    float u = t * 1.71f / 6.283185f + i / 3.0f; u -= floorf(u);
    const float q = (2.0f + i * 0.8f) * mcEase(u * 5) * mcEase((1 - u) * 5), x = 30 - i * 3 + 1.5f * sinf(u * 9 + i), y = 46 - 35 * u;
    if (q > 0.5f) { mcC(x, y, q, RGB565(125, 211, 252)); mcC(x, y, q - 1.2f, COL_BG); }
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
  const float h = 0.8f + 0.28f * b + 0.012f * sinf(t * 4.3f), ph = t * 3 + mp.sp * 12, a = 1.5f + s * 4.5f;
  auto f = [&](float lag) { return a * (0.75f * sinf(ph - lag) + 0.25f * sinf(ph * 2 - lag + 1)); };      // l'esterno segue il cuore della fiamma
  mcFlame(1, h, b, f(0.9f), RGB565(249, 115, 22)); mcFlame(0.78f, h, b, f(0.45f), RGB565(251, 191, 36)); mcFlame(0.5f, h, b, f(0), RGB565(255, 240, 184));
  mcFace(60, 82, 9, s, t, RGB565(251, 113, 133));
  mcR(38, 104, 44, 6, 3, RGB565(139, 94, 60));
}
void mcFantasmino(float b, float s, float t) {
  const float y = 20 - 16 * b, yl = 20 - 16 * mp.late, x = 60 + sinf(t * 0.8f) * 1.5f + sinf(t * 16) * 1.1f * mp.worry, xl = 60 + sinf(t * 0.8f - 0.7f) * 2;   // l'orlo resta indietro
  const uint16_t c = darkMode ? mcMix(RGB565(243, 246, 255), RGB565(170, 184, 220), s)
                              : mcMix(RGB565(190, 200, 238), RGB565(140, 152, 200), s);
  mcE(60, 109, 20 - 5 * b, 3, mcShadow());
  mcC(x, 44 + y, 25, c); { const float p[8] = {x - 25, 44 + y, x + 25, 44 + y, xl + 25, 78 + yl, xl - 25, 78 + yl}; mcPoly(p, 4, c); }
  for (int i = 0; i < 4; i++) mcC(xl - 18.7f + i * 12.5f, 78 + yl + sinf(t * 2.4f - i * 0.9f) * 1.6f, 6.3f, c);
  mcE(x - 26, 58 + (y + yl) * 0.5f, 5, 8, c); mcE(x + 26, 58 + (y + yl) * 0.5f, 5, 8, c);
  mcFace(x, 46 + y, 9, s, t, MC_PINK);
}
// Bambu' in mano, che ondeggia
void mcPanda(float b, float s, float t) {
  const uint16_t w = mcMix(darkMode ? RGB565(246, 249, 255) : RGB565(218, 226, 240), RGB565(196, 204, 218), s * 0.7f), k = RGB565(62, 68, 90), g = RGB565(96, 190, 104), g2 = RGB565(60, 150, 80);
  const float hy = 46 - 2.5f * mp.late, hx = 60 + sinf(t * 0.9f) * 1.2f, q = 4 * mp.worry, sw = sinf(t * 1.1f - 0.6f) * 3;
  mcE(60, 107, 34, 4, mcShadow());
  mcE(60, 86, 25 + 6 * b, 20 + 2 * b, w);
  for (int i = -1; i <= 1; i += 2) { mcE(60 + i * 20, 101, 12, 8, k); mcE(60 + i * 20, 101, 5.5f, 3.6f, RGB565(150, 150, 172)); }
  mcL(92, 104, 93 + sw * 0.4f, 80, 4.5f, g); mcL(93 + sw * 0.4f, 80, 94 + sw, 56, 4, g); mcL(90.5f + sw * 0.4f, 80, 95.5f + sw * 0.4f, 80, 1.6f, g2);
  mcL(94 + sw, 57, 103 + sw * 1.6f, 49, 4.5f, g2); mcL(94 + sw, 60, 86 + sw * 1.6f, 51, 4, g);
  mcL(36 - 4 * b, 75, 45 - 3 * b, 90, 11, k); mcL(84 + 4 * b, 75, 92 + sw * 0.3f, 86, 11, k);
  for (int i = -1; i <= 1; i += 2) mcC(hx + i * (24 + q * 0.6f), hy - 19 + q + 0.8f * sinf(t * 0.9f - 0.8f) * i, 9.5f, k);
  mcE(hx, hy, 31, 25, w);
  for (int i = -1; i <= 1; i += 2) { mcE(hx + i * 14, hy + 1, 9, 9.5f, k); mcE(hx + i * 16, hy + 4, 8.5f, 8, k); mcC(hx + i * 13.5f, hy, 6.4f, MC_WHITE); }
  mcEyes(hx, hy, 13.5f, s, t, 3.2f);
  mcE(hx, hy + 10, 3.8f, 2.5f, MC_INK);
  mcMouth(hx, hy + 13.5f, 5.5f, 0, 2.4f, hy + 17.3f, 3, -1.6f, hy + 17, 1.9f, t);
  for (int i = -1; i <= 1; i += 2) mcE(hx + i * 24, hy + 13, 3.6f, 2.3f, MC_PINK);
}
// Cinque punte morbide che si muovono una dopo l'altra, e piccole scintille intorno
void mcStella(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(255, 208, 76), RGB565(206, 190, 140), s), d = mcMix(RGB565(240, 168, 48), RGB565(172, 154, 116), s);
  const float cy = 60 - 3 * b + 1.5f * sinf(t * 0.8f), rock = sinf(t * 0.7f) * 0.07f;
  float x[10], y[10];
  for (int i = 0; i < 10; i++) {
    const float a = -1.5708f + i * 0.628319f + rock + (i & 1 ? 0 : 0.05f * sinf(t * 1.3f - i * 0.6f));
    const float r = i & 1 ? 20 + 5 * b : 33 + 7 * b + 1.2f * sinf(t * 1.3f - i * 0.6f) - 3 * mp.worry; x[i] = 60 + cosf(a) * r; y[i] = cy + sinf(a) * r;
  }
  mcE(60, 110, 20 - 4 * b, 3, mcShadow());
  for (int z = 0; z < 2; z++) {                    // z = 0: bordo piu' scuro, spunta sotto
    const float o = z ? 0 : 3; const uint16_t f = z ? c : d;
    if (z) for (int i = 0; i < 10; i += 2) { const int l = (i + 9) % 10, r = i + 1; const float p[8] = {60, cy + o, x[l], y[l] + o, x[i], y[i] + o, x[r], y[r] + o}; mcPoly(p, 4, f); }
    for (int i = 0; i < 10; i++) { const int j = (i + 1) % 10; mcL(x[i], y[i] + o, x[j], y[j] + o, 11, f); if (z && i & 1) mcL(60, cy + o, x[i], y[i] + o, 4, f); }      // l'ultima copre le giunzioni
  }
  mcE(51, cy - 17 - 3 * b, 3.4f, 2.2f, RGB565(255, 240, 184));
  mcFace(60, cy + 1, 10, s, t, RGB565(251, 146, 100));
  const float px[3] = {16, 104, 98}, py[3] = {30, 24, 96};
  for (int i = 0; i < 3; i++) {
    const float k = 0.5f + 0.5f * sinf(t * (0.9f + 0.2f * i) + i * 2.1f), r = 5.5f * mcEase(k); if (r < 0.8f) continue;
    mcT(px[i] - r * 0.3f, py[i], px[i] + r * 0.3f, py[i], px[i], py[i] - r, c); mcT(px[i] - r * 0.3f, py[i], px[i] + r * 0.3f, py[i], px[i], py[i] + r, c);
    mcT(px[i], py[i] - r * 0.3f, px[i], py[i] + r * 0.3f, px[i] - r, py[i], c); mcT(px[i], py[i] - r * 0.3f, px[i], py[i] + r * 0.3f, px[i] + r, py[i], c);
  }
}
// Falce di luna; una stellina pende dalla punta e dondola in ritardo
void mcLuna(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(252, 230, 150), RGB565(190, 192, 206), s), d = mcMix(RGB565(232, 200, 112), RGB565(160, 164, 184), s), st = mcMix(RGB565(255, 200, 70), RGB565(196, 186, 150), s);
  const float k = 1 + 0.17f * b, tl = 0.16f + sinf(t * 0.8f) * 0.05f, cx = 76, cy = 57 - 2 * b + sinf(t * 0.8f - 0.5f), R = 27 * k;
  mcE(60, 110, 24 - 4 * b, 3, mcShadow());
  constexpr int N = 36; float ox[N + 1], oy[N + 1], ix[N + 1], iy[N + 1];       // bordo esterno e interno
  for (int i = 0; i <= N; i++) {
    const float u = i / (float)N, a = 3.14159f + tl + (u - 0.5f) * 4.5f, r = (2 + 18 * powf(sinf(0.04f + u * 3.06f), 0.9f)) * k, ca = cosf(a), sa = sinf(a);
    ox[i] = cx + ca * (R + r); oy[i] = cy + sa * (R + r); ix[i] = cx + ca * (R - r); iy[i] = cy + sa * (R - r);
  }
  const float hx = (ox[N] + ix[N]) * 0.5f, hy = (oy[N] + iy[N]) * 0.5f;
  for (int z = 0; z < 2; z++) {                    // z = 0: bordo piu' scuro, spunta sotto. Spicchi sovrapposti: niente giunzioni
    const float o = z ? 0 : 2.5f; const uint16_t f = z ? c : d;
    for (int i = 0; i < N; i += 3) {
      const int n = i + 4 <= N ? 4 : N - i; float p[20];
      for (int q = 0; q <= n; q++) { p[2 * q] = ox[i + q]; p[2 * q + 1] = oy[i + q] + o; p[4 * n + 2 - 2 * q] = ix[i + q]; p[4 * n + 3 - 2 * q] = iy[i + q] + o; }
      mcPoly(p, 2 * n + 2, f);
    }
    mcC((ox[0] + ix[0]) * 0.5f, (oy[0] + iy[0]) * 0.5f + o, 3.2f * k, f); mcC(hx, hy + o, 3.2f * k, f);
  }
  // crateri
  mcE(cx + cosf(4.3f + tl) * R, cy + sinf(4.3f + tl) * R, 4 * k, 3 * k, d); mcC(cx + cosf(2.05f + tl) * R, cy + sinf(2.05f + tl) * R, 3.2f * k, d); mcC(cx + cosf(4.75f + tl) * R, cy + sinf(4.75f + tl) * R - 1, 1.9f * k, d);
  const float an = sinf(t * 1.1f - 0.9f) * (0.16f + 0.1f * mp.worry), sx = hx + sinf(an) * 21, sy = hy + cosf(an) * 21;
  mcL(hx, hy, sx, sy - 5, 1.2f, d);
  for (int i = 0; i < 5; i++) { const float a = -1.5708f + i * 1.256637f - an; mcT(sx + cosf(a) * 7.5f, sy + sinf(a) * 7.5f, sx + cosf(a + 1.9f) * 3.6f, sy + sinf(a + 1.9f) * 3.6f, sx + cosf(a - 1.9f) * 3.6f, sy + sinf(a - 1.9f) * 3.6f, st); }
  mcFace(cx - R * 0.98f, cy - 3, 8, s, t, RGB565(250, 170, 140));
}
// Orecchie grandi e morbide che seguono la testa
void mcKoala(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(158, 172, 196), RGB565(140, 146, 160), s), d = mcMix(RGB565(124, 138, 166), RGB565(112, 118, 134), s), w = darkMode ? RGB565(238, 243, 252) : RGB565(218, 226, 240);
  const float hy = 48 - 2.5f * mp.late, hx = 60 + sinf(t * 0.8f) * 1.2f, q = 5 * mp.worry;
  mcE(60, 107, 32, 4, mcShadow());
  mcE(60, 87, 23 + 6 * b, 19 + 2 * b, c); mcE(60, 91, 14 + 6 * b, 14 + 2 * b, w);
  for (int i = -1; i <= 1; i += 2) { mcE(60 + i * 18, 102, 11, 7, d); mcL(60 + i * (22 + 5 * b), 78, 60 + i * (14 + 3 * b), 90, 9.5f, d); }
  for (int i = -1; i <= 1; i += 2) {
    const float ex = hx + i * (30 + 0.5f * q) + sinf(t * 0.8f - 0.7f) * 0.8f, ey = hy - 13 + q + 1.2f * sinf(t * 1.6f - 0.5f) + 3 * (mp.late - b);
    mcC(ex, ey, 15, c); mcC(ex + i * 8, ey + 7, 6.5f, c); mcC(ex + i, ey + 1, 9, RGB565(244, 190, 206));
  }
  mcE(hx, hy, 29, 25, c); mcL(hx - 4, hy - 23, hx - 5, hy - 27, 3, c); mcL(hx + 2, hy - 24, hx + 3, hy - 29, 3, c);
  mcEyes(hx, hy - 2, 15, s, t, 3.2f);
  mcE(hx, hy + 5, 6, 8.5f, RGB565(62, 68, 90)); mcE(hx - 1.8f, hy + 0.5f, 1.8f, 2.4f, RGB565(150, 158, 182));
  mcMouth(hx, hy + 15.5f, 4.5f, 2.6f, 0, hy + 19, 3.2f, -1.8f, hy + 18, 2, t);
  for (int i = -1; i <= 1; i += 2) mcE(hx + i * 21, hy + 8, 3.8f, 2.4f, MC_PINK);
}
// Guarda a sinistra; il guscio si gonfia, la testa si allunga col respiro e rientra un po' se si preoccupa
void mcTartaruga(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(142, 208, 112), RGB565(150, 176, 126), s), d = mcMix(RGB565(104, 172, 88), RGB565(116, 142, 100), s);
  const uint16_t g = mcMix(RGB565(70, 150, 120), RGB565(96, 130, 118), s), g2 = mcMix(RGB565(104, 186, 148), RGB565(126, 160, 146), s), r = RGB565(240, 214, 150);
  const float H = 41 + 11 * b, hx = 29 - 3 * mp.late + 7 * mp.worry + sinf(t * 0.8f), hy = 57 - 5 * mp.late + 5 * mp.worry, st = sinf(t * 1.1f) * 1.2f;
  mcE(64, 109, 42, 4, mcShadow());
  mcT(100, 90, 101, 99, 113, 97 + sinf(t * 1.4f - 0.6f) * 3, d);                            // codina
  mcE(54, 100, 9, 8.5f, d); mcE(88, 100, 9, 8.5f, d);
  mcL(46, 88, hx + 4, hy + 6, 15, c);
  mcE(70, 92, 34, 9, r);
  mcClipY = 92;
  mcE(70, 92, 35 + b, H, g);
  mcE(70, 92 - H * 0.52f, 11, H * 0.26f, g2);
  for (int i = -1; i <= 1; i += 2) { mcE(70 + i * 21, 92 - H * 0.38f, 6.5f, H * 0.22f, g2); mcE(70 + i * 11, 93, 7.5f, H * 0.16f, g2); }
  mcClipY = 1e6f;
  mcL(37 - b, 92, 103 + b, 92, 6, r);
  mcE(44 + st, 101, 10, 8, c); mcE(96 - st, 101, 10, 8, c);
  mcE(hx, hy, 19, 17.5f, c); mcE(hx - 5, hy - 11, 5, 2.4f, mcMix(c, MC_WHITE, 0.45f));
  mcFace(hx - 2, hy - 2, 7.5f, s, t, RGB565(248, 160, 140));
}

uint8_t mascot = 0;                                // posizione 0..MASCOT_N-1 (in NVS e all'app va MASCOT_ID[mascot])

// Disegna la mascotte nel buffer: centro (cx, cy) in pixel, sc = pixel per unita' della griglia
void mascotDraw(uint16_t *buf, int w, int h, float cx, float cy, float sc, float b, float s, float t) {
  mc = {buf, w, h, sc, cx - 60 * sc, cy - 60 * sc};
  mcClipY = 1e6f;
  mcPoseTo(constrain(b, 0.0f, 1.0f), constrain(s, 0.0f, 1.0f), t);
  b = mp.b; s = mp.s;
  switch (mascot) {
    case 1: mcGermoglio(b, s, t); break;
    case 2: mcGattino(b, s, t); break;
    case 3: mcPesce(b, s, t); break;
    case 4: mcFiammella(b, s, t); break;
    case 5: mcFantasmino(b, s, t); break;
    case 6: mcSqualo(b, s, t); break;
    case 7: mcPanda(b, s, t); break;
    case 8: mcStella(b, s, t); break;
    case 9: mcLuna(b, s, t); break;
    case 10: mcKoala(b, s, t); break;
    case 11: mcTartaruga(b, s, t); break;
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
  {"Tanti denti,\nzero morsi", "Nuoto piano,\nrespiro piano", "Un giro\nal largo?"},
  {"Un morso di\nbambu'?", "Una capriola?\nDopo", "Morbido fuori\ne anche dentro"},
  {"Brillo piano\nper te", "Un desiderio?\nRespira", "Anche di giorno\nsono qui"},
  {"Anch'io ho\nle mie fasi", "Luce piccola,\nnotte calma", "Cresco e calo,\ncome il respiro"},
  {"Un abbraccio?", "Foglioline\ne pisolini", "Resto qui,\ntu respira"},
  {"Piano piano\nsi arriva", "Nessuna\nfretta", "La mia casa\ne' qui con me"}};
const char *SAY_MENU[6] = {
  "Partiamo\nsubito", "Rallentiamo\ninsieme", "Scegli tu\nl'esercizio", "Ascolto il\ntuo battito", "Guarda quanta\nstrada fatta", "Luci, suoni\ne mascotte"};
