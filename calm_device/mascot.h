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

// ---- Stile pixel: si disegna su 40x40 senza sfumature, poi si ingrandisce di un numero intero
bool mcPix = false, pxDone = false; uint16_t pxLid = RGB565(20, 26, 44);   // pxLid = colore degli occhi chiusi
constexpr int PX = 40; const uint16_t PX_KEY = 0x0821; uint16_t pxBuf[PX * PX]; uint8_t pxTag = 0; bool pxSmall = false;   // pxSmall = faccia piccola, occhi sempre 2x3
#ifdef PXTEST
uint8_t pxMask[PX * PX];
#endif
inline void pxSet(int x, int y, uint16_t c) { if (x >= 0 && y >= 0 && x < PX && y < PX) { mc.buf[y * PX + x] = c;
#ifdef PXTEST
  if (pxTag) pxMask[y * PX + x] = pxTag;
#endif
} }
inline void pxRect(int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) pxSet(x + i, y + j, c); }
inline void pxBlush(int x, int y, uint16_t c) { for (int i = 0; i < 2; i++) if (x + i > 0 && x + i < PX - 1 && y >= 0 && y < PX && mc.buf[y * PX + x + i] != PX_KEY && mc.buf[y * PX + x + i - 1] != PX_KEY && mc.buf[y * PX + x + i + 1] != PX_KEY) pxSet(x + i, y, c); }
inline int pxR(float v) { return (int)floorf(v + 0.5f); }
inline float mcX(float x) { return mc.ox + x * mc.sc; }
inline float mcY(float y) { return mc.oy + y * mc.sc; }

// Volume: la luce viene dall'alto. Il colore di ogni riga dipende dall'altezza nella fascia g0..g1 (griglia).
float mcG0 = 10, mcG1 = 105; bool mcSh = false, mcLock = false; uint8_t mcAl = 255;
uint16_t mcTone(uint16_t c, float v) {            // v -1 = in luce, +1 = in ombra; le tinte calde scuriscono verso l'arancio, le altre verso il blu
  int r = (c >> 11) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31; const bool warm = r > b + 12;
  if (v < 0) { const float k = -v * 0.26f * (r + g + b) / 765.0f; r += (255 - r) * k; g += (255 - g) * k; b += (255 - b) * k * (warm ? 0.6f : 1); }
  else { r *= 1 - v * (warm ? 0.10f : 0.27f); g *= 1 - v * (warm ? 0.24f : 0.21f); b *= 1 - v * (warm ? 0.22f : 0.09f); }
  return RGB565(r, g, b);
}
uint16_t mcC2 = 0;                                 // secondo colore della riga: a scacchiera col primo, toglie le strisce
uint16_t mcShade(uint16_t c, int py) {
  float v = ((py - mc.oy) / mc.sc - mcG0) / (mcG1 - mcG0); v = constrain(v, 0.0f, 1.0f) * 2 - 1;
  if (mcPix) return mcC2 = v < -0.5f ? mcTone(c, -0.8f) : v > 0.9f ? mcTone(c, 0.85f) : v > 0.62f ? mcTone(c, 0.42f) : c;
  v = v * fabsf(v) * 0.5f + v * 0.5f; mcC2 = mcTone(c, constrain(v + 0.11f, -1.0f, 1.0f)); return mcTone(c, constrain(v - 0.11f, -1.0f, 1.0f));
}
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
  if (mcSh) c = mcShade(c, py);
  if (mcAl < 255) s0 = s1 = x1;                    // trasparente: niente tratto pieno
  for (int x = x0; x < x1; x++) {
    if (x == s0) { if (mcSh) { const uint16_t q[2] = {c, mcC2}; for (; x < s1; x++) row[x] = q[(x + py) & 1]; } else for (; x < s1; x++) row[x] = c; if (x >= x1) break; }
    float cov = 0;
    for (int k = 0; k < 4; k++) {
      float l = a[k] > x ? a[k] : x, r = b[k] < x + 1 ? b[k] : x + 1;
      if (r > l) cov += r - l;
    }
    if (mcPix) { if (cov >= 2) row[x] = mcAl == 255 ? c : blend565(c, row[x], mcAl); continue; }
    if (cov > 0.02f) row[x] = blend565(c, row[x], (uint8_t)(cov * 0.25f * mcAl));
  }
}
inline void mcRange(float y0, float y1, int &p0, int &p1) {
  float cl = mcY(mcClipY);
  if (y1 > cl) y1 = cl;
  p0 = y0 < 0 ? 0 : (int)y0; p1 = y1 >= mc.h ? mc.h : (int)ceilf(y1);
}
// Ellisse (coordinate griglia)
inline uint16_t mcShadow() { return darkMode ? RGB565(28, 42, 58) : RGB565(196, 205, 222); }
inline bool mcFlat(uint16_t c) { return c == RGB565(20, 26, 44) || c == RGB565(255, 255, 255) || c == COL_BG || c == RGB565(125, 211, 252); }
void mcE0(float x, float y, float rx, float ry, uint16_t c);
void mcSoft(float x, float y, float rx, float ry, uint16_t c, uint8_t al) { if (mcPix) { if (al < 32) return; al = al < 40 ? 95 : al < 80 ? 80 : al; } const bool o = mcSh; mcSh = false; mcAl = al; mcE0(x, y, rx, ry, c); mcAl = 255; mcSh = o; }
void mcE(float x, float y, float rx, float ry, uint16_t c) {
  if (mcPix && c == mcShadow()) { mcSh = false; mcE0(x, y, rx, ry < 4 ? 4 : ry, c); return; }
  if (mcPix && c == RGB565(249, 168, 192) && rx < 6) { if (rx > 1.5f) pxBlush(pxR(mcX(x) - 1), pxR(mcY(y) - 0.5f), c); return; }
  if (c == mcShadow()) { for (int i = 0; i < 2; i++) mcSoft(x, y, rx * (1.1f - 0.22f * i), ry * (1.2f - 0.35f * i), c, 140); return; }
  if (c == RGB565(249, 168, 192) && rx < 6) { mcSoft(x, y, rx * 1.35f, ry * 1.35f, c, 90); mcSoft(x, y, rx * 0.95f, ry * 0.95f, c, 190); return; }
  const bool flat = mcFlat(c);
  const float g0 = mcG0, g1 = mcG1; const bool big = rx >= 20 && ry >= 17;
  if (!flat && !mcLock && (big || (rx != ry && ry >= 3.5f))) { mcG0 = y - ry; mcG1 = y + ry; }      // i cerchi in fila (code, steli) tengono la fascia del corpo
  mcSh = !flat && rx >= 2 && ry >= 2; mcE0(x, y, rx, ry, c); mcSh = false; if (!big) { mcG0 = g0; mcG1 = g1; }
  if (!flat && rx >= 28 && ry >= 20 && ry < 40) mcSoft(x - rx * 0.36f, y - ry * 0.66f, rx * 0.34f, ry * 0.16f, 0xFFFF, 62);      // riflesso
}
void mcE0(float x, float y, float rx, float ry, uint16_t c) {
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
  mcSh = !mcFlat(c);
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
  mcSh = false;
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
  if (mcPix && w * mc.sc < 1.3f) {                 // tratto sottile: un pixel esatto
    if (w < 1) return;
    const float a = mcX(x0), b = mcY(y0), d = mcX(x1) - a, e = mcY(y1) - b; const int n = (int)ceilf(max(fabsf(d), fabsf(e)));
    for (int i = 0; i <= n; i++) { const float u = n ? i / (float)n : 0; pxSet((int)floorf(a + d * u), (int)floorf(b + e * u), c); }
    return;
  }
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
  float s1 = 0, calm1 = 0, worry1 = 0, talk1 = 0;  // valori intermedi: il cambio parte piano, accelera e si ferma piano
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
  auto ease2 = [&](float &v, float &mid, float want, float tau) { to(mid, want, tau * 0.5f); to(v, mid, tau * 0.5f); };
  to(mp.b, b, 0.08f); to(mp.late, b, 0.30f); ease2(mp.s, mp.s1, s, 0.42f);
  mp.isCalm = s < (mp.isCalm ? 0.38f : 0.35f); mp.isWorry = s > (mp.isWorry ? 0.62f : 0.65f);      // soglie con margine
  ease2(mp.calm, mp.calm1, mp.isCalm, 0.18f); ease2(mp.worry, mp.worry1, mp.isWorry, 0.20f); ease2(mp.talk, mp.talk1, mcTalk, 0.10f);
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
  if (mcPix) { pxTag = 1;                          // occhio a mano: 2x3 o 3x3 con un riflesso; chiuso = archetto
    const int W = rx < 4.35f || pxSmall ? 2 : rx < 6.5f ? 3 : 4, H = W == 4 ? 4 : W + 1; const int X = pxR(mcX(x) - W * 0.5f), Y = pxR(mcY(y) - H * 0.5f);
    if (o > q) {
      const int h = constrain(pxR(H * (o - q) / (1 - q)), 1, H), y0 = Y + (H - h + 1) / 2; pxRect(X, y0, W, h, MC_INK);
      if (h == H) { pxSet(X, Y, MC_WHITE); if (W > 2) pxRect(X + 1, Y + H - 1, W - 2, 1, RGB565(108, 126, 206)); }
    } else { const int A = W < 3 ? X - 1 : X - (W & 1 ? 1 : 0), L = W < 3 ? 4 : W + (W & 1 ? 2 : 0), y0 = Y + H / 2; pxSet(A, y0, pxLid); pxSet(A + L - 1, y0, pxLid); pxRect(A + 1, y0 + 1, L - 2, 1, pxLid); }
    pxTag = 0; return 0;
  }
  if (o > q) {
    const float k = (o - q) / (1 - q);
    mcE(x, y + 1.5f * (1 - k), mcLerp(hw + w * 0.5f, rx, mcEase(k * 2)), mcLerp(w * 0.5f, ry, k), MC_INK);
    return k;
  }
  const float k = 1 - o / q; mcCurve(x, mcLerp(y + 1.5f, y + 0.31f * R, k), hw, 0.69f * R * k, 0, w, MC_INK);
  return 0;
}
void mcGlint(float x, float y, float r, float k) { if (k > 0.25f) mcE(x, y, r * mcEase(k * 1.5f), r * k, MC_WHITE); }
void mcIris(float x, float y, float r, float k) { if (k > 0.3f) { mcSoft(x, y + r * 0.42f * k, r * 0.66f, r * 0.46f * k, RGB565(108, 126, 206), 150); mcSoft(x + r * 0.05f, y + r * 0.62f * k, r * 0.4f, r * 0.24f * k, RGB565(176, 196, 255), 170); } }
void mcEyes(float x, float y, float d, float s, float t, float r0 = 3.0f) {
  const float r = r0 * 1.16f + s * 1.5f;
  for (int i = -1; i <= 1; i += 2) { const float ex = x + i * d, k = mcEye(ex, y, r, r * 1.08f, 4, 2.2f, t); mcIris(ex, y, r, k); mcGlint(ex - r * 0.32f, y - r * 0.38f * k, r * 0.36f, k); mcGlint(ex + r * 0.4f, y + r * 0.1f * k, r * 0.16f, k); }
}
// Bocca: da serena (0) a preoccupata (1); parlando si chiude in un ovale che si apre a sillabe, centrato su yt
void mcMouth(float x, float y0, float hw0, float d0, float d2, float y1, float hw1, float d1, float yt, float w, float t) {
  const float k = mp.worry, e = mp.talk;
  if (mcPix) {                                     // bocca a mano, simmetrica attorno al centro
    const int X = pxR(mcX(x)); pxTag = 2;
    if (e > 0.5f) { const int h = 1 + pxR(1.6f * mcSyl(t)); pxRect(X - 1, pxR(mcY(yt) - 0.5f), 2, h, MC_INK); pxTag = 0; return; }
    const bool w2 = k > 0.5f; const float hw = w2 ? hw1 : hw0, d = w2 ? d1 : d0; const int Y = pxR(mcY(w2 ? y1 : y0) - 0.5f);
    const int n = !w2 && d2 > 0 ? 2 : max(2, pxR(hw * mc.sc)), D = max(1, pxR(fabsf(d) * mc.sc)); int last = 0;
    for (int o = n - 1; o >= 0; o--) {
      const float u = (o + 0.5f) / n; int q = n == 2 ? (o == 0) : pxR(D * (1 - u * u)); if (d < 0) q = -q;
      int a = o == n - 1 ? q : last, b = q; if (a < b) a++; else if (a > b) a--; if (a > b) { const int z = a; a = b; b = z; }
      for (int z = a; z <= b; z++) { pxSet(X + o, Y + z, MC_INK); pxSet(X - 1 - o, Y + z, MC_INK); } last = q;
    }
    pxTag = 0; return;
  }
  if (e < 0.97f) mcCurve(x, mcLerp(mcLerp(y0, y1, k), yt, e), mcLerp(mcLerp(hw0, hw1, k), 2.1f, e), mcLerp(d0, d1, k) * (1 - e), d2 * (1 - k) * (1 - e), w, MC_INK);
  if (e > 0.03f) mcE(x, yt, 3.2f * mcEase(e * 1.5f), e * (1.2f + 2.6f * mcSyl(t)), MC_INK);
}
void mcFace(float x, float y, float d, float s, float t, uint16_t cheek) {
  const float k = mp.worry, c = 1 - k;
  if (mcPix) { if (d < 11) d = 11; y -= 3; pxSmall = true; }       // occhi e bocca non si devono toccare: un quadretto piu' su gli occhi, uno piu' giu' la bocca
  mcEyes(x, y, d, s, t);
  pxSmall = false;
  if (mcPix) {
    if (k > 0.5f) for (int i = -1; i <= 1; i += 2) { const int a = pxR(mcX(x + i * d) - 0.5f), yb = pxR(mcY(y) - 1.5f) - 3, in = i < 0 ? a + 1 : a - 1; pxSet(in, yb, MC_INK); pxSet(a, yb + (i != 0), MC_INK); }
    mcMouth(x, y + 12, 4, 2.5f, 0, y + 15, 3.6f, -2.2f, y + 13, 2.2f, t);
    if (c > 0.5f) for (int i = -1; i <= 1; i += 2) pxBlush(pxR(mcX(x + i * (d + 6)) - 1), pxR(mcY(y + 9) - 0.5f), cheek);
    return;
  }
  if (k > 0.05f) for (int i = -1; i <= 1; i += 2) mcL(x + i * (d + 0.5f + 3.5f * k), y - 7.5f + 1.5f * k, x + i * (d + 0.5f - 3.5f * k), y - 7.5f - 1.5f * k, 2 * k, MC_INK);
  mcMouth(x, y + 7, 4, 2.5f, 0, y + 10.2f, 3.6f, -2.2f, y + 8, 2.2f, t);
  if (c > 0.05f) for (int i = -1; i <= 1; i += 2) { mcSoft(x + i * (d + 6), y + 6, 4.7f * c, 3 * c, cheek, 90); mcSoft(x + i * (d + 6), y + 6, 3.3f * c, 2.1f * c, cheek, 190); }
}
inline uint16_t mcMix(uint16_t a, uint16_t b, float s) { return lerp565(a, b, (uint8_t)(constrain(s, 0.0f, 1.0f) * 255)); }
#define MC_PINK RGB565(249, 168, 192)

// ======================= Personaggi =======================
// ======================= Sagome curve =======================
// Poligono qualsiasi, anche con rientranze. Le righe con un solo tratto (quasi tutte) passano da mcRow, le altre sommano la copertura.
void mcFill(const float *pt, int n, uint16_t c) {
  static float X[140], Y[140], cov[242]; float y0 = 1e6f, y1 = -1e6f;
  if (n > 140) return;
  for (int i = 0; i < n; i++) { X[i] = mcX(pt[2 * i]); Y[i] = mcY(pt[2 * i + 1]); if (Y[i] < y0) y0 = Y[i]; if (Y[i] > y1) y1 = Y[i]; }
  int p0, p1; mcRange(y0, y1, p0, p1); mcSh = !mcFlat(c);
  for (int p = p0; p < p1; p++) {
    float xs[4][12]; int k[4] = {0, 0, 0, 0};
    for (int i = 0, j = n - 1; i < n; j = i++) {
      const float ya = Y[i], yb = Y[j], lo = ya < yb ? ya : yb, hi = ya < yb ? yb : ya;
      if (hi <= p || lo > p + 1 || lo == hi) continue;
      const float m = (X[j] - X[i]) / (yb - ya);
      for (int q = 0; q < 4; q++) {
        const float yy = p + 0.125f + 0.25f * q; if (lo > yy || hi <= yy || k[q] >= 12) continue;
        const float x = X[i] + m * (yy - ya); int z = k[q]++;
        while (z > 0 && xs[q][z - 1] > x) { xs[q][z] = xs[q][z - 1]; z--; }
        xs[q][z] = x;
      }
    }
    if (k[0] <= 2 && k[1] <= 2 && k[2] <= 2 && k[3] <= 2) {
      float a[4], b[4]; for (int q = 0; q < 4; q++) { a[q] = k[q] == 2 ? xs[q][0] : 0; b[q] = k[q] == 2 ? xs[q][1] : 0; }
      mcRow(p, a, b, c); continue;
    }
    float lo = 1e6f, hi = -1e6f;
    for (int q = 0; q < 4; q++) if (k[q]) { if (xs[q][0] < lo) lo = xs[q][0]; if (xs[q][k[q] - 1] > hi) hi = xs[q][k[q] - 1]; }
    if (hi <= 0 || lo >= mc.w || hi <= lo) continue;
    const int a = lo < 0 ? 0 : (int)lo, b = hi >= mc.w ? mc.w : (int)ceilf(hi); for (int x = a; x < b; x++) cov[x] = 0;
    for (int q = 0; q < 4; q++) for (int i = 0; i + 1 < k[q]; i += 2) {
      const float l = xs[q][i] > 0 ? xs[q][i] : 0, r = xs[q][i + 1] < mc.w ? xs[q][i + 1] : mc.w; if (r <= l) continue;
      const int il = (int)l, ir = (int)r < b - 1 ? (int)r : b - 1;
      if (il >= ir) { cov[il] += r - l; continue; }
      cov[il] += il + 1 - l; for (int x = il + 1; x < ir; x++) cov[x] += 1; cov[ir] += r - ir;
    }
    uint16_t cc[2] = {c, c}; if (mcSh) { cc[0] = mcShade(c, p); cc[1] = mcC2; }
    uint16_t *row = mc.buf + p * mc.w;
    for (int x = a; x < b; x++) { const uint16_t f = cc[(x + p) & 1]; if (cov[x] > (mcPix ? 1.99f : 3.98f)) row[x] = f; else if (!mcPix && cov[x] > 0.05f) row[x] = blend565(f, row[x], (uint8_t)(cov[x] * 63.75f)); }
  }
  mcSh = false;
}
// Curva chiusa morbida che passa per i punti (Catmull-Rom). band = la luce segue questa forma
void mcBlob(const float *p, int n, uint16_t c, bool band = false) {
  static float q[280]; int m = 0; const int S = n > 22 ? 4 : 6;
  for (int i = 0; i < n; i++) {
    const float *a = p + 2 * ((i + n - 1) % n), *b = p + 2 * i, *d = p + 2 * ((i + 1) % n), *e = p + 2 * ((i + 2) % n);
    for (int k = 0; k < S; k++) { const float u = k / (float)S, u2 = u * u, u3 = u2 * u; for (int z = 0; z < 2; z++) q[m++] = 0.5f * (2 * b[z] + (d[z] - a[z]) * u + (2 * a[z] - 5 * b[z] + 4 * d[z] - e[z]) * u2 + (3 * b[z] - a[z] - 3 * d[z] + e[z]) * u3); }
  }
  const float g0 = mcG0, g1 = mcG1;
  if (!mcLock) { float lo = 1e6f, hi = -1e6f; for (int i = 1; i < m; i += 2) { lo = min(lo, q[i]); hi = max(hi, q[i]); } mcG0 = lo; mcG1 = hi; }
  mcFill(q, m / 2, c); if (!band) { mcG0 = g0; mcG1 = g1; }
}
// Forma simmetrica: meta' destra dall'alto in basso come (distanza dal centro, y); primo e ultimo punto sull'asse
void mcSym(float cx, const float *h, int n, uint16_t c, bool band = true) {
  float p[80]; int m = 0;
  for (int i = 0; i < n; i++) { p[m++] = cx + h[2 * i]; p[m++] = h[2 * i + 1]; }
  for (int i = n - 2; i > 0; i--) { p[m++] = cx - h[2 * i]; p[m++] = h[2 * i + 1]; }
  mcBlob(p, m / 2, c, band);
}
template <class... A> void BLOB(uint16_t c, A... a) { const float p[] = {(float)a...}; mcBlob(p, sizeof...(a) / 2, c); }
template <class... A> void SYM(float cx, uint16_t c, A... a) { const float p[] = {(float)a...}; mcSym(cx, p, sizeof...(a) / 2, c); }
// Arto che si assottiglia: da (x0,y0) spesso w0 a (x1,y1) spesso w1, piegato di k
void mcLimb(float x0, float y0, float x1, float y1, float w0, float w1, float k, uint16_t c) {
  float dx = x1 - x0, dy = y1 - y0; const float L = sqrtf(dx * dx + dy * dy); dx /= L; dy /= L; const float nx = -dy, ny = dx, mx = (x0 + x1) / 2 + nx * k, my = (y0 + y1) / 2 + ny * k, wm = (w0 + w1) * 0.26f;
  w0 /= 2; w1 /= 2;
  BLOB(c, x0 - dx * w0, y0 - dy * w0, x0 + nx * w0, y0 + ny * w0, mx + nx * wm, my + ny * wm, x1 + nx * w1, y1 + ny * w1, x1 + dx * w1, y1 + dy * w1, x1 - nx * w1, y1 - ny * w1, mx - nx * wm, my - ny * wm, x0 - nx * w0, y0 - ny * w0);
}
// Foglia a punta con nervatura: base, punta, larghezza, curvatura
void mcLeaf(float x0, float y0, float x1, float y1, float w, float k, uint16_t c, uint16_t v) {
  const float dx = x1 - x0, dy = y1 - y0, L = sqrtf(dx * dx + dy * dy), nx = -dy / L, ny = dx / L;
  auto P = [&](float u, float o, float *q) { const float e = k * 4 * u * (1 - u) + o; q[0] = x0 + dx * u + nx * e; q[1] = y0 + dy * u + ny * e; };
  float p[16]; P(0, 0, p); P(0.3f, w, p + 2); P(0.65f, w * 0.85f, p + 4); P(0.97f, 0.6f, p + 6); P(1, 0, p + 8); P(0.65f, -w * 0.85f, p + 10); P(0.3f, -w, p + 12); P(0.03f, -0.5f, p + 14);
  mcBlob(p, 8, c); float a[2], b[2], d[2]; P(0.06f, 0, a); P(0.45f, 0, b); P(0.8f, 0, d); mcL(a[0], a[1], b[0], b[1], 1.3f, v); mcL(b[0], b[1], d[0], d[1], 1.1f, v);
}
#define SH RGB565(34, 24, 84)
inline void mcChin(float x, float y, float rx) { mcSoft(x, y, rx, 5, SH, 34); mcSoft(x, y - 1, rx * 0.8f, 3.5f, SH, 30); }

// Contorno scuro di un pixel, del colore della parte che tocca. Cio' che si disegna dopo (baffi, scintille) resta senza
void mcOutline() {
  if (!mcPix) return;
  static uint16_t o[PX * PX]; const uint16_t sh = mcShadow(); auto bg = [&](uint16_t c) { return c == PX_KEY || c == sh; };
  for (int y = 0; y < PX - 1; y++) for (int x = 2; x < PX - 2; x++) {      // un pixel solo sopra una riga larga e' una sbavatura
    uint16_t *q = mc.buf + y * PX + x; if (bg(*q) || !bg(q[-1]) || !bg(q[1])) continue;
    bool wide = true; for (int i = -2; i <= 2; i++) wide &= !bg(q[PX + i]); if (wide) *q = PX_KEY;
  }
  memcpy(o, mc.buf, sizeof(o));
  for (int y = 0; y < PX; y++) for (int x = 0; x < PX; x++) {
    if (!bg(o[y * PX + x])) continue; uint16_t c = PX_KEY; bool hit = false;
    const int dx[4] = {0, -1, 1, 0}, dy[4] = {1, 0, 0, -1};
    for (int i = 0; i < 4 && !hit; i++) { const int a = x + dx[i], b = y + dy[i]; if (a < 0 || b < 0 || a >= PX || b >= PX) continue; if (!bg(o[b * PX + a])) { c = o[b * PX + a]; hit = true; } }
    if (hit) mc.buf[y * PX + x] = blend565(RGB565(30, 26, 62), c, darkMode ? 150 : 185);
  }
  pxDone = true;
}
void mcRana(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(86, 206, 116), RGB565(116, 168, 114), s), d = mcMix(RGB565(56, 168, 92), RGB565(84, 136, 90), s), l = RGB565(222, 248, 186);
  const float hy = 52 - 1.5f * mp.late, w = 2 * b;
  mcE(60, 107, 40, 4, mcShadow());
  for (int i = -1; i <= 1; i += 2) {                                       // cosce raccolte e piedi con le dita
    BLOB(d, 60 + i * 20, 82, 60 + i * 34, 78, 60 + i * 42, 88, 60 + i * 40, 101, 60 + i * 26, 105, 60 + i * 17, 96);
    for (int k = 0; k < 3; k++) mcC(60 + i * (30 + k * 6.5f), 105 - (k == 2), 3.8f, d);
  }
  SYM(60, c, 0, 64, 18, 68, 24 + w, 84, 23 + w, 99, 12, 106, 0, 107);
  mcE(60, 86 + b, 13 + 8 * b, 12 + 6 * b, l);
  for (int i = -1; i <= 1; i += 2) { mcLimb(60 + i * (21 + w), 79, 60 + i * 17, 102, 9, 7, i * 2.5f, c); for (int k = -1; k <= 1; k++) mcC(60 + i * 17 + k * 4.2f, 105, 2.9f, c); }
  mcChin(60, 74, 17);
  SYM(60, c, 0, hy - 14, 9, hy - 16, 14, hy - 27, 24, hy - 32, 34, hy - 26, 35, hy - 13, 42, hy + 2, 38, hy + 16, 22, hy + 24, 0, hy + 26);
  for (int i = -1; i <= 1; i += 2) { mcC(60 + i * 24, hy - 19, 9, MC_WHITE); mcC(60 + i * 3, hy - 1, 0.9f, d); mcE(60 + i * 32, hy + 7, 4.5f, 2.8f, MC_PINK); }
  mcEyes(60, hy - 18, 23.5f, s, t, 4.2f);
  mcMouth(60, hy + 5, 17, 9.5f, 0, hy + 13, 6, -3, hy + 11, 2.4f, t);
}
void mcGermoglio(float b, float s, float t) {
  const uint16_t pot = RGB565(232, 130, 92), rim = RGB565(248, 160, 116), g = mcMix(RGB565(96, 208, 116), RGB565(164, 172, 94), s), g2 = mcMix(RGB565(52, 160, 84), RGB565(122, 132, 70), s);
  const float H = 26 + 12 * b, tip = 60 - H, x = 60 + s * 10 + sinf(t * 1.1f - 0.5f) * 2.6f, mx = 60 + s * 3 + sinf(t * 1.1f), my = 62 - H * 0.42f, L = 27 + 8 * mp.late, dr = s * 16 - 6 * mp.late;
  mcE(60, 109, 30, 4, mcShadow());
  mcL(60, 68, mx, my, 4.5f, g2); mcL(mx, my, x, tip + 3, 4, g2);
  for (int i = -1; i <= 1; i += 2) { const float w = sinf(t * 1.1f - 0.9f + i * 0.5f) * 2; mcLeaf(mx, my + 1, mx + i * L, my - 9 + dr + w, 8.5f, i * (-7 - 2 * b), g, g2); }
  const float fl = constrain((0.42f - s) / 0.2f, 0.0f, 1.0f);
  if (fl < 1) {
    const uint16_t pk = mcMix(RGB565(252, 150, 195), RGB565(214, 150, 170), s); const float r = 6 + 1.5f * b;
    BLOB(pk, x, tip - 12 - 3 * b, x + r * 0.75f, tip - 5, x + r, tip + 1, x, tip + 6, x - r, tip + 1, x - r * 0.75f, tip - 5);
    for (int i = -1; i <= 1; i += 2) mcLeaf(x, tip + 7, x + i * (r + 1), tip - 2, 2.6f, i * 2, g2, g2);
  }
  if (fl > 0) {
    for (int i = 0; i < 5; i++) { const float a = -1.5708f + i * 1.256637f + sinf(t * 0.5f) * 0.1f, R = (14 + 3 * b) * (0.35f + 0.65f * fl), ca = cosf(a), sa = sinf(a), w = R * 0.46f;
      BLOB(RGB565(254, 168, 206), x + ca * 2, tip + sa * 2, x + ca * R * 0.55f - sa * w, tip + sa * R * 0.55f + ca * w, x + ca * R * 0.95f - sa * w * 0.6f, tip + sa * R * 0.95f + ca * w * 0.6f, x + ca * R * 0.95f + sa * w * 0.6f, tip + sa * R * 0.95f - ca * w * 0.6f, x + ca * R * 0.55f + sa * w, tip + sa * R * 0.55f - ca * w); }
    mcC(x, tip, (4.8f + b) * fl, RGB565(253, 212, 80));
  }
  mcE(60, 107, 23, 3.6f, rim);
  SYM(60, pot, 0, 68, 24, 69, 28, 80, 26, 94, 18, 105, 0, 107);
  mcSoft(60, 76, 25, 3, RGB565(110, 40, 40), 60);
  mcR(30, 63, 60, 11, 5.5f, rim);
  mcFace(60, 86, 11, s, t, RGB565(255, 176, 150));
}
void mcTail(float x0, float y0, float ph, float w, uint16_t c, uint16_t d) {   // coda a S che si arriccia in punta
  for (int i = 0; i <= 22; i++) { const float u = i / 22.0f, x = x0 + 27 * sinf(u * 2.3f) + 5.5f * u * sinf(ph - 1.6f * u) - 3 * u * u, y = y0 - 46 * u * u + 6 * u * u * u; mcC(x, y, w * (1 - 0.18f * u), i > 16 ? d : c); }
}
void mcGattino(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(252, 182, 100), RGB565(208, 160, 116), s), d = mcMix(RGB565(226, 138, 60), RGB565(180, 126, 84), s), w = RGB565(255, 244, 226);
  const float hy = 48 - 2.5f * mp.late, e = 9 * mp.worry, q = 3 * b;
  mcE(60, 107, 34, 4, mcShadow()); mcG0 = 40; mcG1 = 108;
  mcTail(76, 100, t * 1.3f + mp.sp * 5, 4.2f + 2 * mp.worry, c, d);
  SYM(60, c, 0, 62, 14, 66, 21 + q, 80, 29 + q, 96, 23, 106, 0, 107);
  SYM(60, w, 0, 68, 9 + q * 0.6f, 72, 11 + q, 82, 6, 90, 0, 95);
  for (int i = -1; i <= 1; i += 2) {
    mcCurve(60 + i * (20 + q), 92, 6, -5, 0, 1.5f, d);                                    // coscia
    mcLimb(60 + i * 8, 84, 60 + i * 8.5f, 102, 9, 9.5f, 0, c); mcE(60 + i * 9, 104, 7, 4.2f, w); mcL(60 + i * 9 - 2, 104, 60 + i * 9 - 2, 106, 0.9f, d); mcL(60 + i * 9 + 2, 104, 60 + i * 9 + 2, 106, 0.9f, d);
  }
  mcChin(60, 72, 13);
  const float ex = 27 + e * 0.9f, ey = hy - 35 + e * 0.95f;
  SYM(60, c, 0, hy - 20, 11, hy - 21, 17, hy - 27 + e * 0.25f, ex - 2, ey, ex + 2, ey + 1, 32 + e * 0.2f, hy - 15, 36, hy + 4, 30, hy + 17, 16, hy + 23, 0, hy + 24);
  for (int i = -1; i <= 1; i += 2) BLOB(MC_PINK, 60 + i * 18, hy - 20 + e * 0.4f, 60 + i * (ex - 1), ey + 7, 60 + i * 29, hy - 14 + e * 0.3f);
  BLOB(d, 60, hy - 21, 62.2f, hy - 19, 60, hy - 9, 57.8f, hy - 19); for (int i = -1; i <= 1; i += 2) BLOB(d, 60 + i * 8, hy - 21, 60 + i * 10.5f, hy - 19, 60 + i * 7, hy - 12, 60 + i * 6, hy - 19);
  for (int i = -1; i <= 1; i += 2) mcE(60 + i * 6, hy + 13, 7.5f, 6, w);
  mcEyes(60, hy + 2, 16, s, t, 3.8f); BLOB(RGB565(240, 120, 138), 56.8f, hy + 7, 63.2f, hy + 7, 60, hy + 10.5f);
  mcMouth(60, hy + 11.5f, 6.5f, 0, 2.8f, hy + 15, 3, -1.6f, hy + 15, 1.9f, t);
  mcOutline();
  for (int i = -1; i <= 1; i += 2) { mcE(60 + i * 25, hy + 11, 4, 2.5f, MC_PINK); mcL(60 + i * 29, hy + 6, 60 + i * 42, hy + 3, 1.1f, darkMode ? w : d); mcL(60 + i * 29, hy + 10, 60 + i * 42, hy + 11, 1.1f, darkMode ? w : d); }
}
void mcPesce(float b, float s, float t) {
  const float r = 24 + 12 * b, rx = r * 1.08f, sp = 5 + 8 * s, wg = sinf(t * 2.2f + mp.sp * 4) * 3, X = 56;
  const uint16_t c = RGB565(253, 196, 48), d = RGB565(240, 150, 26), w = RGB565(255, 246, 218);
  const float tx = X + rx - 3;                                             // coda a ventaglio
  BLOB(d, tx, 57, tx + 9, 50 + wg * 0.5f, tx + 18, 45 + wg, tx + 20, 51 + wg, tx + 16, 56 + wg, tx + 20, 61 + wg, tx + 20, 69 + wg, tx + 17, 72 + wg, tx + 8, 67 + wg * 0.5f, tx, 64);
  BLOB(d, X - 9, 62 - r, X - 1, 52 - r + 2, X + 9, 50 - r + wg * 0.3f, X + 8, 56 - r, X + 13, 64 - r);          // pinna sul dorso
  for (int i = 0; i < 13; i++) { const float a = i / 13.0f * 6.28318f + 0.5f, ca = cosf(a), sa = sinf(a), n = 3.6f; if (ca > 0.9f || sa < -0.93f) continue;
    BLOB(d, X + ca * rx * 0.94f - sa * n, 60 + sa * r * 0.94f + ca * n, X + ca * (rx + sp) - sa * 0.7f, 60 + sa * (r + sp) + ca * 0.7f, X + ca * (rx + sp) + sa * 0.7f, 60 + sa * (r + sp) - ca * 0.7f, X + ca * rx * 0.94f + sa * n, 60 + sa * r * 0.94f - ca * n); }
  mcE(X, 60, rx, r, c);
  BLOB(w, X - rx * 0.93f, 60 + r * 0.22f, X - rx * 0.45f, 60 + r * 0.3f, X, 60 + r * 0.42f, X + rx * 0.5f, 60 + r * 0.3f, X + rx * 0.9f, 60 + r * 0.25f, X + rx * 0.66f, 60 + r * 0.72f, X, 60 + r * 0.97f, X - rx * 0.66f, 60 + r * 0.72f);
  for (int i = 0; i < 3; i++) mcE(X + rx * (0.25f + i * 0.2f), 60 - r * (0.62f - i * 0.12f), 2.6f - i * 0.4f, 2 - i * 0.3f, d);
  const float f = sinf(t * 2.2f - 0.8f) * 3; BLOB(d, X + rx * 0.5f, 62, X + rx * 0.5f + 9, 58 + f, X + rx * 0.5f + 13, 64 + f, X + rx * 0.5f + 8, 69 + f, X + rx * 0.5f, 68);   // pinna laterale
  mcFace(X - 6, 55, 11, s, t, RGB565(251, 146, 60));
  mcOutline();
  for (int i = 0; i < 3; i++) {
    float u = t * 1.71f / 6.283185f + i / 3.0f; u -= floorf(u);
    const float q = (2.0f + i * 0.8f) * mcEase(u * 5) * mcEase((1 - u) * 5), x = 22 - i * 3 + 1.5f * sinf(u * 9 + i), y = 46 - 35 * u;
    if (mcPix) { if (q > 0.9f) { const int z = q > 2.3f ? 2 : 1; pxRect(pxR(mcX(x)), pxR(mcY(y)), z, z, RGB565(125, 211, 252)); } continue; }
    if (q > 0.5f) { mcC(x, y, q, RGB565(125, 211, 252)); mcC(x, y, q - 1.2f, COL_BG); }
  }
}
void mcFiammella(float b, float s, float t) {
  const float h = 0.86f + 0.24f * b + 0.012f * sinf(t * 4.3f), ph = t * 3 + mp.sp * 12, a = 1.5f + s * 4.5f, B = 101;
  auto f = [&](float lag) { return a * (0.75f * sinf(ph - lag) + 0.25f * sinf(ph * 2 - lag + 1)); };
  mcE(60, 109, 32, 4, mcShadow());
  const uint16_t lg = RGB565(146, 98, 66), l2 = RGB565(222, 178, 130);     // due legnetti incrociati
  mcL(40, 99, 78, 107, 8, lg); mcC(79, 107, 2.6f, l2); mcL(80, 99, 42, 107, 8, mcTone(lg, 0.2f)); mcC(41, 107, 2.6f, l2);
  const uint16_t C[3] = {RGB565(250, 112, 34), RGB565(253, 184, 44), RGB565(255, 238, 176)}; const float K[3] = {1, 0.76f, 0.52f};
  for (int i = 0; i < 3; i++) {
    const float k = K[i], H = 82 * h * k, W = 31 * k, e = f(0.9f - 0.45f * i), l = i < 2 ? 1 : 0;      // fiamma con due lingue laterali
    BLOB(C[i], 61 + e, B - H, 64 + e * 0.7f + W * 0.1f, B - H * 0.84f, 60 + W * 0.52f, B - H * 0.66f, 60 + W * (0.8f + 0.1f * l) + e * 0.5f, B - H * (0.52f + 0.1f * l), 60 + W * 0.98f, B - H * 0.34f, 60 + W * 0.86f, B - H * 0.12f, 60 + W * 0.45f, B,
         60 - W * 0.45f, B, 60 - W * 0.88f, B - H * 0.13f, 60 - W * 0.96f, B - H * 0.3f, 60 - W * (0.82f + 0.1f * l) + e * 0.5f, B - H * (0.44f + 0.08f * l), 60 - W * 0.58f, B - H * 0.5f, 60 - W * 0.3f + e * 0.3f, B - H * 0.72f, 57 + e * 0.8f, B - H * 0.9f);
  }
  mcFace(60, 82, 10, s, t, RGB565(251, 113, 133));
}
void mcFantasmino(float b, float s, float t) {
  const float y = 18 - 14 * b, yl = 18 - 14 * mp.late, x = 60 + sinf(t * 0.8f) * 1.5f + sinf(t * 16) * 1.1f * mp.worry, xl = 60 + sinf(t * 0.8f - 0.7f) * 3.5f;
  const uint16_t c = darkMode ? mcMix(RGB565(243, 246, 255), RGB565(170, 184, 220), s) : mcMix(RGB565(190, 200, 238), RGB565(140, 152, 200), s);
  const float am = (y + yl) / 2 + 3 * sinf(t * 1.6f) - 4 * b;
  mcE(60, 109, 20 - 5 * b, 3, mcShadow());
  float p[80]; int n = 0; auto P = [&](float px, float py) { p[n++] = px; p[n++] = py; };      // lenzuolo unico: testa, manine, orlo a onde
  P(x, 17 + y); P(x + 17, 21 + y); P(x + 26, 35 + y); P(x + 27, 48 + y); P(x + 35, 47 + am); P(x + 40, 51 + am); P(x + 37, 58 + am); P(x + 29, 63 + am);
  for (int i = 0; i < 4; i++) {                                            // quattro lobi tondi
    const float X = xl + 22.5f - i * 15, Y = 84 + yl + 1.8f * sinf(t * 2.4f - i * 1.3f) - (i == 0 || i == 3 ? 2 : 0);
    P(X + 5.8f, Y); P(X, Y + 5); P(X - 5.8f, Y); if (i < 3) P(X - 7.5f, Y - 5);
  }
  P(x - 29, 63 + am); P(x - 37, 58 + am); P(x - 40, 51 + am); P(x - 35, 47 + am); P(x - 27, 48 + y); P(x - 26, 35 + y); P(x - 17, 21 + y);
  mcBlob(p, n / 2, c, true);
  mcSoft(x - 11, 27 + y, 6, 4, 0xFFFF, 90);
  mcFace(x, 45 + y, 11, s, t, MC_PINK);
}
void mcSqualo(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(112, 180, 234), RGB565(138, 160, 184), s), d = mcMix(RGB565(78, 142, 204), RGB565(106, 128, 154), s), w = darkMode ? RGB565(246, 251, 255) : RGB565(218, 232, 248);
  const float ph = t * 1.6f + mp.sp * 5, tl = sinf(ph) * 2.5f, tt = sinf(ph - 0.8f) * 3.2f, q = 4 * b, y = 66 - 4 * b, ey = y - 6 + tl, top = y - 25 - q;
  mcE(56, 109, 32 - 4 * b, 3.5f, mcShadow());
  BLOB(d, 90, ey - 1, 98, ey - 9, 105, ey - 25 + tt, 110, ey - 29 + tt, 111, ey - 20 + tt, 105, ey - 2, 109, ey + 10 + tt, 107, ey + 16 + tt, 102, ey + 13 + tt, 97, ey + 6);          // coda a falce
  BLOB(d, 44, top + 9, 51, top - 5, 62, top - 17, 69, top - 19, 69, top - 12, 67, top - 2, 74, top + 12);                                                        // pinna sul dorso
  BLOB(d, 78, y + 8, 84, y + 9, 91, y + 17 + tl, 86, y + 18 + tl, 79, y + 14);                                                                       // pinnetta dietro
  { const float p[] = {7, y - 1, 11, y - 11, 24, y - 21 - q * 0.6f, 42, top, 62, top + 4, 80, y - 13 + tl * 0.4f, 95, ey - 4, 96, ey + 4, 82, y + 8 + tl * 0.4f, 64, y + 19 + q * 0.6f, 42, y + 24 + q, 22, y + 18 + q * 0.5f, 10, y + 8}; mcBlob(p, 13, c, true); }
  BLOB(w, 9, y + 4, 22, y + 5, 42, y + 8, 62, y + 9, 79, y + 8 + tl * 0.4f, 64, y + 18 + q * 0.6f, 42, y + 23 + q, 22, y + 17 + q * 0.5f, 11, y + 9);      // pancia chiara fino alla coda
  if (mcPix) for (int k = 0; k < 2; k++) pxRect(pxR(mcX(60 + k * 6)), pxR(mcY(y - 7)), 1, 3, d);
  else for (int k = 0; k < 3; k++) mcA(64 + k * 5, y - 4, 6, 0.8f, 1.2f, 1.6f, d);
  const float f = sinf(ph - 1.2f) * 2.5f - 5 * mp.late; BLOB(d, 50, y + 6, 62, y + 6, 70, y + 14 + f * 0.5f, 76, y + 26 + f, 70, y + 26 + f, 60, y + 20 + f * 0.5f, 52, y + 13);
  const float ox = 34, oy = y - 6;
  const float k = mcEye(ox, oy, 5.6f + s, 6.6f + s, 5.5f, 2.6f, t), g = 1 - mp.worry;
  mcIris(ox, oy, 6.2f, k); mcGlint(ox - 1.8f, oy - 2.4f * k, 2.3f, k); mcGlint(ox + 2, oy + 2.4f * k, 1.1f, k);
  if (g < 0.95f) mcL(ox - 0.5f - 4.5f * (1 - g), oy - 11 - (1 - g), ox - 0.5f + 4.5f * (1 - g), oy - 11 + (1 - g), 2 * (1 - g), MC_INK);
  const float m = y + 6, z0 = g * mcLerp(1, 0.25f + 0.9f * mcSyl(t), mp.talk), hx = 0.5f + 0.5f * g, mx = 25;
  if (z0 > 0.06f) {
    const float p[12] = {mx - 8.5f * hx, m, mx + 8.5f * hx, m, mx + 7 * hx, m + 4.5f * z0, mx + 3 * hx, m + 7.6f * z0, mx - 2 * hx, m + 7.6f * z0, mx - 6.5f * hx, m + 4.5f * z0}; mcPoly(p, 6, RGB565(150, 50, 80));
    mcE(mx + 0.5f, m + 6 * z0, 3.6f * hx, 1.6f * z0, RGB565(250, 130, 150));
    const float z = 3.6f * (z0 < 1 ? z0 : 1); mcT(mx - 6.5f * hx, m, mx - 2 * hx, m, mx - 4.3f * hx, m + z, MC_WHITE); mcT(mx + 2 * hx, m, mx + 6.5f * hx, m, mx + 4.2f * hx, m + z, MC_WHITE);
  }
  pxTag = mcPix ? 2 : 0;
  mcCurve(mx, mcLerp(y + 12, m, g), mcLerp(4, 8, g), -2.5f * (1 - g), 0, mcLerp(2.2f, 1.5f, g), MC_INK);
  pxTag = 0;
  if (g > 0.5f && !mcPix) mcL(mx + 8, m, mx + 8 + 2.5f * (2 * g - 1), m - 2.6f * (2 * g - 1), 1.5f, MC_INK);
  if (mp.talk * (1 - g) > 0.03f) mcE(mx, y + 11, 3.4f, mp.talk * (1 - g) * (1.2f + 2.6f * mcSyl(t)), MC_INK);
  if (g > 0.05f) mcE(45, y + 4, 4.4f * g, 2.8f * g, MC_PINK);
}
void mcSole(float x, float y, float r, uint16_t c, uint16_t p) { mcE(x, y, r, r * 0.96f, c); mcE(x, y + r * 0.22f, r * 0.46f, r * 0.38f, p); for (int k = -1; k <= 1; k++) mcC(x + k * r * 0.45f, y - r * (k ? 0.34f : 0.5f), r * 0.17f, p); }   // zampa vista da sotto
void mcPanda(float b, float s, float t) {
  const uint16_t w = mcMix(darkMode ? RGB565(250, 251, 255) : RGB565(224, 230, 243), RGB565(200, 206, 220), s * 0.7f), k = RGB565(64, 68, 90), p = RGB565(214, 170, 184), g = RGB565(112, 200, 110), g2 = RGB565(64, 156, 82);
  const float hy = 46 - 2.5f * mp.late, hx = 60 + sinf(t * 0.9f) * 1.2f, q = 4 * mp.worry, sw = sinf(t * 1.1f - 0.6f) * 3, v = 4 * b;
  mcE(60, 107, 36, 4, mcShadow());
  SYM(60, w, 0, 62, 17, 66, 27 + v, 82, 30 + v, 96, 22, 106, 0, 108);
  SYM(60, k, 0, 64, 17, 66, 25 + v * 0.7f, 76, 15, 81, 0, 82);                                  // fascia scura sulle spalle
  mcL(91, 104, 93 + sw * 0.5f, 74, 4.6f, g); mcL(93 + sw * 0.5f, 74, 95 + sw, 50, 4, g); mcL(90.5f + sw * 0.5f, 77, 95.3f + sw * 0.5f, 77, 1.5f, g2);
  mcLeaf(95 + sw, 52, 108 + sw * 1.6f, 42, 3.4f, 1.5f, g, g2); mcLeaf(95 + sw, 54, 84 + sw * 1.6f, 41, 3.2f, -1.5f, g, g2); mcLeaf(94 + sw * 0.8f, 62, 108 + sw * 1.4f, 60, 3, 1.5f, g, g2);
  mcLimb(39 - v * 0.6f, 74, 47 - v * 0.4f, 91, 13, 11, 3, k); mcLimb(81 + v * 0.6f, 74, 92 + sw * 0.3f, 85, 13, 11, -3, k);
  for (int i = -1; i <= 1; i += 2) mcSole(60 + i * 21, 99, 10, k, p);
  mcChin(60, 69, 14);
  for (int i = -1; i <= 1; i += 2) { const float ex = hx + i * (25 + q * 0.6f), ey = hy - 19 + q + 0.8f * sinf(t * 0.9f - 0.8f) * i; mcC(ex, ey, 10, k); mcC(ex - i * 0.8f, ey + 1.5f, 5, RGB565(104, 100, 126)); }
  SYM(hx, w, 0, hy - 26, 14, hy - 23.5f, 27, hy - 12, 35, hy + 5, 31, hy + 17, 17, hy + 24, 0, hy + 25);
  for (int i = -1; i <= 1; i += 2) { BLOB(mcPix ? RGB565(96, 100, 128) : k, hx + i * 7, hy - 1, hx + i * 12, hy - 8, hx + i * 20, hy - 6, hx + i * 26, hy + 5, hx + i * 24, hy + 13, hx + i * 15, hy + 11); if (!mcPix) mcC(hx + i * 15, hy + 1, 6.6f, MC_WHITE); }
  pxLid = MC_WHITE; mcEyes(hx, hy + 1, mcPix ? 16.5f : 15, s, t, 3.8f); pxLid = MC_INK;
  if (mcPix) pxRect(pxR(mcX(hx)) - 1, pxR(mcY(hy + 8.5f) - 0.5f), 2, 1, MC_INK);      // naso piccolo, staccato dalla bocca
  else BLOB(MC_INK, hx - 4, hy + 9.5f, hx, hy + 8.5f, hx + 4, hy + 9.5f, hx, hy + 13);
  mcMouth(hx, hy + (mcPix ? 15.5f : 14.5f), 5.5f, 0, 2.6f, hy + 18.3f, 3, -1.6f, hy + 18, 1.9f, t);
  for (int i = -1; i <= 1; i += 2) mcE(hx + i * 27, hy + 16, 3.4f, 2.2f, MC_PINK);
}
void mcStella(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(255, 212, 84), RGB565(208, 192, 142), s), d = mcMix(RGB565(242, 170, 52), RGB565(174, 156, 118), s);
  const float cy = 61 - 3 * b + 1.5f * sinf(t * 0.8f), rock = sinf(t * 0.7f) * 0.07f; float p[40], q[40]; int n = 0;
  for (int i = 0; i < 5; i++) {                                            // punte paffute: due punti in cima, uno in gola
    const float wv = sinf(t * 1.3f - i * 1.2f), a = -1.5708f + i * 1.256637f + rock + 0.05f * wv, r = 41 + 7 * b + 1.2f * wv - 3 * mp.worry, g = a + 0.628319f, r2 = 26 + 5 * b;
    const float A[4] = {a - 0.17f, a, a + 0.17f, g}, R[4] = {r * 0.93f, r, r * 0.93f, r2};
    for (int k = 0; k < 4; k++) { p[n++] = 60 + cosf(A[k]) * R[k]; p[n++] = cy + sinf(A[k]) * R[k]; }
  }
  for (int i = 0; i < n; i++) q[i] = p[i] + (i & 1 ? 3.5f : 0);
  mcE(60, 112, 20 - 4 * b, 3, mcShadow());
  mcBlob(q, n / 2, d, true); mcBlob(p, n / 2, c, true);
  mcSoft(53, cy - 20 - 3 * b, 4, 2.6f, 0xFFFF, 150); mcSoft(48.5f, cy - 14 - 2 * b, 1.6f, 1.3f, 0xFFFF, 150);
  mcFace(60, cy + 2, 11.5f, s, t, RGB565(251, 146, 100));
  mcOutline();
  const float px[3] = {13, 107, 104}, py[3] = {28, 22, 98};
  for (int i = 0; i < 3; i++) {
    const float k = 0.5f + 0.5f * sinf(t * (0.9f + 0.2f * i) + i * 2.1f), r = 6 * mcEase(k), e = r * 0.24f; if (r < 0.8f) continue;
    const float z[16] = {px[i], py[i] - r, px[i] + e, py[i] - e, px[i] + r, py[i], px[i] + e, py[i] + e, px[i], py[i] + r, px[i] - e, py[i] + e, px[i] - r, py[i], px[i] - e, py[i] - e}; mcFill(z, 8, c);
  }
}
void mcLuna(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(253, 234, 160), RGB565(192, 194, 208), s), d = mcMix(RGB565(234, 204, 120), RGB565(162, 166, 186), s), cap = mcMix(RGB565(122, 134, 224), RGB565(112, 118, 160), s), w = darkMode ? RGB565(246, 248, 255) : RGB565(204, 212, 240);
  const float k = 1 + 0.15f * b, tl = -0.10f + sinf(t * 0.8f) * 0.05f, cx = 72, cy = 62 - 2 * b + sinf(t * 0.8f - 0.5f), R = 27 * k;
  mcE(60, 111, 24 - 4 * b, 3, mcShadow());
  float p[60], q[60]; int n = 0; const int N = 13;                         // falce paffuta con la punta in basso affilata
  auto A = [&](int i) { return 3.14159f + tl + (i / (float)N - 0.5f) * 4.5f; }; auto W = [&](int i) { const float u = i / (float)N; return (0.8f + 19.5f * powf(sinf(0.02f + u * 3.1f), 0.85f)) * k; };
  const int E = 10;                                                         // la punta in alto sta sotto il berretto
  for (int i = 0; i <= E; i++) { p[n++] = cx + cosf(A(i)) * (R + W(i)); p[n++] = cy + sinf(A(i)) * (R + W(i)); }
  for (int i = E; i >= 0; i--) { p[n++] = cx + cosf(A(i)) * (R - W(i)); p[n++] = cy + sinf(A(i)) * (R - W(i)); }
  for (int i = 0; i < n; i++) q[i] = p[i] + (i & 1 ? 3 : 0);
  mcBlob(q, n / 2, d, true); mcBlob(p, n / 2, c, true);
  mcE(cx + cosf(2.5f) * R, cy + sinf(2.5f) * (R + 8), 3.6f * k, 2.8f * k, d); mcC(cx + cosf(1.95f) * R, cy + sinf(1.95f) * R, 2.6f * k, d); mcC(cx + cosf(2.2f) * (R + 8), cy + sinf(2.2f) * (R + 9), 1.7f * k, d);
  // berretto da notte: la punta ricade e il pompon dondola
  const float a = 4.25f + tl, ro = R + 20 * k, ri = R - 17.5f * k, Ox = cx + cosf(a) * ro, Oy = cy + sinf(a) * ro, Ix = cx + cosf(a + 0.25f) * ri, Iy = cy + sinf(a + 0.25f) * ri, sg = sinf(t * 1.1f - 0.9f) * (4 + 2 * mp.worry), Tx = cx + 32 + sg, Ty = cy - 6 * k;
  BLOB(cap, Ox, Oy, (Ox + cx) / 2 + 6, Oy - 9 * k, cx + 12, cy - 45 * k, cx + 27 + sg * 0.3f, cy - 33 * k, Tx + 3, Ty - 6, Tx, Ty, Tx - 5, Ty - 9, cx + 15 + sg * 0.2f, cy - 24 * k, Ix + 5, Iy - 1);
  mcL(Ox, Oy, Ix, Iy, 8.5f, w); mcC(Tx, Ty + 2, 5.5f, w);
  mcFace(cx - R * 1.0f, cy + 3, 9, s, t, RGB565(250, 170, 140));
}
void mcKoala(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(164, 178, 204), RGB565(144, 150, 166), s), d = mcMix(RGB565(130, 144, 174), RGB565(116, 122, 140), s), w = darkMode ? RGB565(242, 246, 254) : RGB565(222, 230, 243), n = RGB565(66, 70, 92);
  const float hy = 48 - 2.5f * mp.late, hx = 60 + sinf(t * 0.8f) * 1.2f, q = 5 * mp.worry, v = 4 * b;
  mcE(60, 107, 34, 4, mcShadow());
  SYM(60, c, 0, 64, 15, 68, 23 + v, 82, 27 + v, 96, 20, 106, 0, 108);
  SYM(60, w, 0, 70, 11 + v * 0.5f, 74, 15 + v, 87, 10, 99, 0, 102);
  for (int i = -1; i <= 1; i += 2) { mcLimb(60 + i * (21 + v * 0.7f), 76, 60 + i * (11 + v * 0.5f), 90, 11, 9, -i * 3, d); mcSole(60 + i * 19, 100, 9, d, RGB565(232, 186, 200)); }
  mcChin(60, 71, 13);
  for (int i = -1; i <= 1; i += 2) {                                       // orecchie tonde con il pelo che spunta sotto
    const float ex = hx + i * (31 + 0.5f * q) + sinf(t * 0.8f - 0.7f) * 0.8f, ey = hy - 12 + q + 1.2f * sinf(t * 1.6f - 0.5f) + 3 * (mp.late - b);
    BLOB(c, ex - i * 12, ey - 9, ex - i * 2, ey - 16, ex + i * 10, ey - 12, ex + i * 16, ey - 1, ex + i * 17, ey + 8, ex + i * 12, ey + 7, ex + i * 11, ey + 14, ex + i * 6, ey + 11, ex + i * 2, ey + 17, ex - i * 3, ey + 12, ex - i * 12, ey + 10);
    BLOB(RGB565(248, 196, 212), ex - i * 8, ey - 5, ex, ey - 10, ex + i * 8, ey - 6, ex + i * 10, ey + 2, ex + i * 5, ey + 4, ex + i * 2, ey + 9, ex - i * 8, ey + 6);
  }
  SYM(hx, c, 0, hy - 24, 4, hy - 28, 6, hy - 24.5f, 17, hy - 21, 27, hy - 10, 32, hy + 6, 28, hy + 17, 15, hy + 24, 0, hy + 25);
  mcEyes(hx, hy + 1, 17, s, t, 3.8f);
  BLOB(n, hx, hy - 6, hx + 5, hy - 3, hx + 6.5f, hy + 6, hx + 5, hy + 12, hx, hy + 14, hx - 5, hy + 12, hx - 6.5f, hy + 6, hx - 5, hy - 3); mcSoft(hx - 2, hy - 1, 1.7f, 2.6f, 0xFFFF, 110);
  mcMouth(hx, hy + (mcPix ? 18.5f : 16.5f), 4.5f, 2.6f, 0, hy + 20, 3.2f, -1.8f, hy + 18.5f, 2, t);
  for (int i = -1; i <= 1; i += 2) mcE(hx + i * 23, hy + 11, 3.8f, 2.4f, MC_PINK);
}
void mcTartaruga(float b, float s, float t) {
  const uint16_t c = mcMix(RGB565(150, 214, 118), RGB565(156, 180, 130), s), d = mcMix(RGB565(110, 178, 92), RGB565(120, 146, 104), s);
  const uint16_t g = mcMix(RGB565(62, 148, 122), RGB565(94, 128, 118), s), g2 = mcMix(RGB565(112, 196, 156), RGB565(132, 166, 150), s), r = RGB565(246, 220, 158);
  const float H = 42 + 10 * b, hx = 30 - 3 * mp.late + 7 * mp.worry + sinf(t * 0.8f), hy = 54 - 5 * mp.late + 6 * mp.worry, st = sinf(t * 1.1f) * 1.2f, X = 73, B = 92, e = b;
  mcE(64, 109, 42, 4, mcShadow());
  BLOB(d, 100, 88, 108, 91, 117, 98 + sinf(t * 1.4f - 0.6f) * 3, 109, 98, 100, 97);                // codina
  for (int i = 0; i < 2; i++) BLOB(d, 51 + i * 34, 90, 65 + i * 34, 90, 66 + i * 34, 104, 60 + i * 34, 107, 53 + i * 34, 106);
  BLOB(c, 58, 78, 60, 94, 44, 96, 32, 84, hx - 6, hy + 8, hx + 12, hy);                             // collo che esce dal guscio
  BLOB(r, 37 - e, 90, X - 8, 86, 107 + e, 89, 109 + e, 95, 98, 99, X, 100, 48, 99, 37 - e, 96);       // piastrone
  { const float p[] = {36 - e, 92, 38 - e, 78, 47, B - H * 0.78f, X - 7, B - H, X + 9, B - H * 0.98f, 98, B - H * 0.7f, 107 + e, 76, 110 + e, 91, X, 94}; mcBlob(p, 9, g, true); }
  const float u = B - H * 0.55f, hh = H * 0.24f;                                                      // scaglie esagonali
  { const float p[12] = {X - 7, u - hh, X + 7, u - hh, X + 14, u, X + 7, u + hh, X - 7, u + hh, X - 14, u}; mcFill(p, 6, g2); }
  for (int i = -1; i <= 1; i += 2) {
    { const float p[10] = {X + i * 18, u - hh * 0.2f, X + i * 23, u - hh * 0.85f, X + i * 29, u + hh * 0.3f, X + i * 31, u + hh * 1.5f, X + i * 12, u + hh * 1.25f}; mcFill(p, 5, g2); }
  }
  { const float p[8] = {X - 8, u + hh * 1.35f, X + 8, u + hh * 1.35f, X + 11, 90, X - 11, 90}; mcFill(p, 4, g2); }
  for (int i = 0; i < 2; i++) { const float x = 47 + i * 49 + (i ? -st : st); BLOB(c, x - 8, 92, x + 7, 91, x + 9, 103, x + 4, 107, x - 8, 107, x - 11, 102); for (int k = 0; k < 2; k++) mcL(x - 7 + k * 4.5f, 104, x - 7 + k * 4.5f, 106.5f, 1, d); }
  BLOB(c, hx, hy - 20, hx + 13, hy - 16, hx + 20, hy - 2, hx + 16, hy + 12, hx, hy + 18, hx - 16, hy + 13, hx - 21, hy, hx - 14, hy - 15);
  mcSoft(hx - 6, hy - 13, 5, 2.4f, 0xFFFF, 100);
  mcFace(hx - 2, hy, 9, s, t, RGB565(248, 160, 140));
}

uint8_t mascot = 0;                                // posizione 0..MASCOT_N-1 (in NVS e all'app va MASCOT_ID[mascot])

// Disegna la mascotte nel buffer: centro (cx, cy) in pixel, sc = pixel per unita' della griglia
void mascotDraw1(uint16_t *buf, int w, int h, float cx, float cy, float sc, float b, float s, float t) {
  mcG0 = 10; mcG1 = 105; mcSh = mcLock = false; mcAl = 255;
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

// Stile pixel: 10 disegni al secondo (l'effetto e' voluto), poi solo l'ingrandimento
constexpr float PX_EVERY = 0.1f;
void mascotDraw(uint16_t *buf, int w, int h, float cx, float cy, float sc, float b, float s, float t) {
  if (!mcPix) { mascotDraw1(buf, w, h, cx, cy, sc, b, s, t); return; }
  static float at = -1; static uint8_t who = 0xFF; static bool dk = false;
  if (mp.t < 0 || who != mascot || dk != darkMode || t < at || t - at >= PX_EVERY) {
    at = t; who = mascot; dk = darkMode;
    for (int i = 0; i < PX * PX; i++) pxBuf[i] = PX_KEY;
    pxDone = false; mascotDraw1(pxBuf, PX, PX, PX / 2, PX / 2, PX / 120.0f, b, s, t); if (!pxDone) mcOutline();
  }
  const int k = max(1, (int)(sc * 3 + 0.35f));     // pixel dello schermo per ogni quadretto: intero, cosi' sono tutti uguali
  const int x0 = (int)cx - PX * k / 2, y0 = (int)cy - PX * k / 2;
  for (int y = 0; y < PX; y++) for (int x = 0; x < PX; x++) {
    const uint16_t c = pxBuf[y * PX + x]; if (c == PX_KEY) continue;
    const int xa = max(0, x0 + x * k), xb = min(w, x0 + x * k + k), ya = max(0, y0 + y * k), yb = min(h, y0 + y * k + k);
    for (int Y = ya; Y < yb; Y++) for (int X = xa; X < xb; X++) buf[Y * w + X] = c;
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
