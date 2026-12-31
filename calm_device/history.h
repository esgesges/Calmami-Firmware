#pragma once
// Dati personali salvati sul dispositivo, senza bisogno dell'app: ultime sessioni e battito a riposo.
// C++ puro: nessuna dipendenza dal display. Il dispositivo non ha un orologio, quindi le sessioni sono in ordine ma senza data.
#include <stdint.h>
#include <string.h>

constexpr int HL_MAX = 30;
struct HistRec { uint8_t tech, ctx, start, end; uint16_t dur; };      // ctx: 0 manuale, 1 panico, 2 ansia
struct HistLog {
  uint8_t  version = 1, n = 0;                     // r[0] = la piu' recente
  uint16_t total = 0;
  uint32_t totalSec = 0;
  HistRec  r[HL_MAX] = {};
};
inline void hlAdd(HistLog &h, HistRec x) {
  memmove(&h.r[1], &h.r[0], sizeof(HistRec) * (HL_MAX - 1));
  h.r[0] = x;
  if (h.n < HL_MAX) h.n++;
  if (h.total < 65535) h.total++;
  h.totalSec += x.dur;
}
inline bool hlLoad(HistLog &h, const void *buf, size_t len) {
  HistLog t;
  if (len != sizeof t) return false;
  memcpy(&t, buf, sizeof t);
  if (t.version != 1 || t.n > HL_MAX) return false;
  for (int i = 0; i < t.n; i++) if (t.r[i].tech < 1 || t.r[i].tech > 10 || t.r[i].ctx > 2) return false;
  h = t; return true;
}
// Calo medio del battito (BPM) nelle sessioni misurate. false se non ce ne sono
inline bool hlDrop(const HistLog &h, int &avg) {
  int s = 0, k = 0;
  for (int i = 0; i < h.n; i++) if (h.r[i].start && h.r[i].end) { s += h.r[i].start - h.r[i].end; k++; }
  if (!k) return false;
  avg = (int)(s / (float)k + (s >= 0 ? 0.5f : -0.5f)); return true;
}

// Misura del battito a riposo: un campione al secondo, i primi si scartano (assestamento e curiosita' iniziale)
constexpr int REST_SKIP = 10, REST_N = 60;
struct RestMeter {
  int n = 0; float sum = 0;
  void add(int bpm) { if (bpm <= 0 || n >= REST_N) return; if (n >= REST_SKIP) sum += bpm; n++; }
  bool done() const { return n >= REST_N; }
  int value() const { return done() ? (int)(sum / (REST_N - REST_SKIP) + 0.5f) : 0; }
};
