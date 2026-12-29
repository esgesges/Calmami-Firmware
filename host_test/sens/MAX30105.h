#pragma once
#include "Wire.h"
#include <random>
// Sensore finto: genera campioni PPG a 50 Hz in base al tempo simulato
extern uint32_t g_millis;
struct SimSrc { double tFinger = 1e9; double hr = 70; double noise = 0.003; std::mt19937 g{1}; double ph = 0; double hrv = 0, resp = 0, scatti = 0; };
extern SimSrc g_src;
struct MAX30105 {
  uint32_t lastT = 0; uint32_t qR[64], qI[64]; int qn = 0, qh = 0;
  bool begin(TwoWire&, uint32_t) { lastT = g_millis; return true; }
  void setup(uint8_t, int, int, int, int, int) {}
  void clearFIFO() { qn = qh = 0; lastT = g_millis; }
  void setPulseAmplitudeRed(uint8_t) {} void setPulseAmplitudeIR(uint8_t) {}
  uint16_t check() {
    std::normal_distribution<double> nd(0, 1);
    while (lastT + 20 <= g_millis) {
      lastT += 20; double t = lastT / 1000.0;
      double ir, red;
      if (t < g_src.tFinger) { ir = 1800 + 100 * nd(g_src.g); red = 1500 + 100 * nd(g_src.g); }
      else {
        double s = t - g_src.tFinger;
        double a = std::min(1.0, s / 0.35); a = a * a * (3 - 2 * a);
        double settle = 1.0 + 0.15 * exp(-s / 0.7), grow = 1.0 - exp(-s / 0.4);
        // battito irregolare come quello vero: respiro (0,2 Hz) + variazione casuale; scatti = movimenti del dito
        g_src.hrv = 0.98 * g_src.hrv + 0.2 * nd(g_src.g) * g_src.resp / 4;
        g_src.ph += 6.283185 * (g_src.hr + g_src.resp * sin(6.283185 * 0.2 * t) + g_src.hrv) / 60.0 * 0.02;
        if (g_src.ph > 6.283185e3) g_src.ph -= 6.283185e3;
        double w = sin(g_src.ph) + 0.35 * sin(2 * g_src.ph + 1.0);
        if (g_src.scatti > 0 && fmod(t, 9.0) < 0.5) w += g_src.scatti * sin(6.283185 * 1.3 * t);
        double irL = 120000 * settle * (1 + 0.008 * grow * w + g_src.noise * nd(g_src.g));
        double rdL = 100000 * settle * (1 + 0.005 * grow * w + g_src.noise * nd(g_src.g));
        ir = 1800 + (irL - 1800) * a; red = 1500 + (rdL - 1500) * a;
      }
      if (qn < 64) { qR[(qh + qn) % 64] = (uint32_t)red; qI[(qh + qn) % 64] = (uint32_t)ir; qn++; }
    }
    return qn;
  }
  bool available() { return qn > 0; }
  uint32_t getFIFORed() { return qR[qh]; } uint32_t getFIFOIR() { return qI[qh]; }
  void nextSample() { qh = (qh + 1) % 64; qn--; }
};
