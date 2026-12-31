#pragma once
// "Make it yours": scelta dell'esercizio e del ritmo in base a come il corpo risponde.
// C++ puro (nessuna dipendenza da Arduino): testabile sul PC, vedi tests/test_adaptive.cpp.
//
// Idea: per ogni contesto (0 = attacco di panico, 1 = attacco d'ansia) e per ogni tecnica si tiene
// un punteggio = velocita' di recupero (frazione del BPM iniziale persa al minuto), media mobile
// esponenziale. La scelta e' casuale pesata (softmax): quelle che funzionano meglio escono piu' spesso,
// ma tutte restano possibili (varieta' + continua ad esplorare). Le tecniche mai provate hanno la precedenza.
// Il ritmo dei respiri (pace) di ogni tecnica "respiratoria" si regola a gradini con una ricerca a scalata:
// si prova un passo, se il recupero peggiora si inverte la direzione.
#include <stdint.h>
#include <string.h>
#include <math.h>

constexpr int AD_CTX = 2;               // 0 panico, 1 ansia
constexpr int AD_TECH = 11;             // indici 1..10 (0 inutilizzato)
constexpr uint8_t AD_VERSION = 1;
constexpr int AD_PACE_N = 6;            // fattori 0,8 .. 1,3 (passo 0,1); >1 = respiri piu' lenti
constexpr int AD_PACE_DEFAULT = 2;      // 1,0
constexpr float AD_TEMP = 0.02f;        // temperatura del softmax (in "frazione BPM/minuto")
constexpr float AD_LAST_FACTOR = 0.35f; // peso dell'ultima tecnica usata (evita ripetizioni)
constexpr float AD_FLOOR = 0.05f;       // peso minimo: nessuna tecnica viene mai esclusa
constexpr float AD_EMA = 0.4f;
constexpr float AD_MIN_SESSION_S = 60;  // sotto questa durata la sessione non produce un punteggio

struct AdTech {
  uint8_t uses = 0;
  uint8_t scored = 0;      // quante volte e' stato calcolato un punteggio valido
  uint8_t paceIdx = AD_PACE_DEFAULT;
  int8_t paceDir = 1;
  uint8_t hasLast = 0;
  float score = 0;         // EMA della velocita' di recupero
  float lastRate = 0;      // recupero dell'ultima sessione (per la ricerca a scalata del ritmo)
};

struct AdHistory {
  uint8_t version = AD_VERSION;
  uint8_t lastUsed[AD_CTX] = {0, 0};
  uint16_t sessions = 0;
  AdTech t[AD_CTX][AD_TECH];
};

struct AdRng {
  uint32_t s;
  explicit AdRng(uint32_t seed = 12345) : s(seed ? seed : 1) {}
  uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  float f() { return (next() >> 8) * (1.0f / 16777216.0f); }   // [0,1)
};

inline int adCandidates(int ctx, uint8_t* out) {
  static const uint8_t panic[] = {3, 5, 4};          // sospiro fisiologico, espirazione lunga, risonante
  static const uint8_t anx[]   = {4, 5, 1, 6, 2};    // risonante, espirazione lunga, quadrato, grounding, 4-7-8
  const uint8_t* src = ctx == 0 ? panic : anx;
  const int n = ctx == 0 ? 3 : 5;
  for (int i = 0; i < n; i++) out[i] = src[i];
  return n;
}

inline bool adIsBreathing(int tech) { return tech >= 1 && tech <= 5; }   // il ritmo ha senso solo qui
inline float adPaceFactor(int idx) { return 0.8f + 0.1f * idx; }

inline float adPaceFor(const AdHistory& h, int ctx, int tech) {
  if (!adIsBreathing(tech)) return 1.0f;
  return adPaceFactor(h.t[ctx][tech].paceIdx);
}

// Sceglie la tecnica per il contesto. Restituisce l'id (1..10).
inline int adChoose(const AdHistory& h, int ctx, AdRng& rng) {
  uint8_t c[8]; const int n = adCandidates(ctx, c);
  // 1) mai provate: prima di tutto (a caso tra quelle)
  uint8_t fresh[8]; int nf = 0;
  for (int i = 0; i < n; i++) if (h.t[ctx][c[i]].uses == 0) fresh[nf++] = c[i];
  if (nf) return fresh[(int)(rng.f() * nf) % nf];
  // 2) softmax sui punteggi; senza punteggio valido si usa la media di quelli che ce l'hanno
  float mean = 0; int ns = 0;
  for (int i = 0; i < n; i++) { const AdTech& t = h.t[ctx][c[i]]; if (t.scored) { mean += t.score; ns++; } }
  mean = ns ? mean / ns : 0;
  float sc[8], mx = -1e9f;
  for (int i = 0; i < n; i++) { const AdTech& t = h.t[ctx][c[i]]; sc[i] = t.scored ? t.score : mean; if (sc[i] > mx) mx = sc[i]; }
  float w[8], sum = 0;
  for (int i = 0; i < n; i++) {
    w[i] = expf((sc[i] - mx) / AD_TEMP);
    if (c[i] == h.lastUsed[ctx]) w[i] *= AD_LAST_FACTOR;
    if (w[i] < AD_FLOOR) w[i] = AD_FLOOR;
    sum += w[i];
  }
  float r = rng.f() * sum;
  for (int i = 0; i < n; i++) { if (r < w[i]) return c[i]; r -= w[i]; }
  return c[n - 1];
}

// BPM obiettivo. Con il battito a riposo (rest > 0): recuperare il 70% della distanza dal proprio riposo, mai sotto riposo + 5.
// Senza: 20% sotto quello iniziale, ma tra 60 e 95.
inline float adTargetBpm(float startBpm, float rest = 0) {
  if (rest > 0) {
    float t = rest + 0.3f * (startBpm - rest);
    if (t < rest + 5) t = rest + 5;
    return t > 100 ? 100 : t;
  }
  float t = startBpm * 0.8f;
  if (t < 60) t = 60;
  if (t > 95) t = 95;
  return t;
}
inline int adMaxSeconds(int ctx) { return ctx == 0 ? 480 : 360; }
inline int adFallbackSeconds(int ctx) { return ctx == 0 ? 180 : 240; }   // senza BPM validi

// Registra una sessione conclusa. startBpm/endBpm = 0 se non misurati.
// Restituisce il punteggio (velocita' di recupero) o -9 se la sessione non e' valutabile.
inline float adRecord(AdHistory& h, int ctx, int tech, float startBpm, float endBpm, float durSec) {
  AdTech& t = h.t[ctx][tech];
  if (t.uses < 255) t.uses++;
  h.lastUsed[ctx] = (uint8_t)tech;
  if (h.sessions < 65535) h.sessions++;
  if (durSec < AD_MIN_SESSION_S || startBpm < 30 || endBpm < 30) return -9.0f;
  float rate = (startBpm - endBpm) / startBpm / (durSec / 60.0f);
  if (rate < -0.3f) rate = -0.3f;
  if (rate > 0.5f) rate = 0.5f;
  t.score = t.scored ? (1 - AD_EMA) * t.score + AD_EMA * rate : rate;
  if (t.scored < 255) t.scored++;
  if (adIsBreathing(tech)) {
    if (t.hasLast && rate < t.lastRate - 0.01f) t.paceDir = (int8_t)-t.paceDir;   // peggiorato: torna indietro
    int p = (int)t.paceIdx + t.paceDir;
    if (p < 0 || p >= AD_PACE_N) { t.paceDir = (int8_t)-t.paceDir; p = (int)t.paceIdx + t.paceDir; }
    if (p >= 0 && p < AD_PACE_N) t.paceIdx = (uint8_t)p;
  }
  t.lastRate = rate; t.hasLast = 1;
  return rate;
}

// Serializzazione: blob fisso, scartato se versione o dimensione non coincidono
inline bool adLoad(AdHistory& h, const void* buf, size_t len) {
  if (len != sizeof(AdHistory)) return false;
  AdHistory tmp; memcpy(&tmp, buf, sizeof tmp);
  if (tmp.version != AD_VERSION) return false;
  for (int c = 0; c < AD_CTX; c++) for (int i = 0; i < AD_TECH; i++) {
    if (tmp.t[c][i].paceIdx >= AD_PACE_N) return false;
    if (!(tmp.t[c][i].score > -1 && tmp.t[c][i].score < 1)) return false;   // anche NaN
  }
  h = tmp;
  return true;
}
