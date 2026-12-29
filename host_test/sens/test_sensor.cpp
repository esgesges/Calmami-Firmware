#include <stdint.h>
#include <stdio.h>
#include <vector>
#include <algorithm>
#include <cmath>
uint32_t g_millis = 0; int g_button = 1;
#include "Arduino.h"
#include "Wire.h"
#include "SPI.h"
#include "MAX30105.h"
SerialClass Serial; EspClass ESP; void EspClass::restart() {}
TwoWire Wire, Wire1; SPIClass SPI;
void ledcAttachChannel(int, uint32_t, uint8_t, uint8_t) {} void ledcWrite(int, uint32_t) {} void ledcChangeFrequency(int, uint32_t, uint8_t) {}
SimSrc g_src;
#include "../../calm_device/sensors.h"
int main() {
  std::vector<double> t1, e1; int fail = 0, big = 0, total = 0;
  double hrs[] = {50, 60, 70, 85, 100, 120, 140};
  for (double hr : hrs) for (int seed = 1; seed <= 30; seed++) {
    g_millis = 1000; g_src = SimSrc(); g_src.hr = hr; g_src.g.seed(seed * 31 + (int)hr); g_src.tFinger = 3.0; g_src.noise = 0.004;
    s1 = Sensore("S1", &Wire, 7, 6); s1.ok = avviaSensore(s1);
    double got = -1, err = 0; bool valid = false;
    for (uint32_t t = 0; t < 14000; t += 25) {
      g_millis += 25;
      leggiSensore(s1); elaboraSensore(s1);
      if (s1.valido && got < 0) { got = g_millis / 1000.0 - g_src.tFinger; err = fabs(s1.bpmMostrato - hr); }
    }
    total++;
    if (got < 0) fail++; else { t1.push_back(got); e1.push_back(err); if (err > 10) big++; }
  }
  std::sort(t1.begin(), t1.end()); std::sort(e1.begin(), e1.end());
  double m = 0; for (double v : t1) m += v; m /= t1.size();
  printf("sensors.h end-to-end (dito appoggiato a t=3 s, rumore 0,4%%): casi %d, senza misura %d\n", total, fail);
  printf("tempo al primo BPM: medio %.2f s, mediana %.2f, p95 %.2f, max %.2f\n", m, t1[t1.size()/2], t1[t1.size()*95/100], t1.back());
  printf("errore al primo BPM: mediano %.2f, p95 %.2f, max %.2f; oltre 10 BPM: %d/%zu\n", e1[e1.size()/2], e1[e1.size()*95/100], e1.back(), big, e1.size());

  // Stabilita': un minuto di battito irregolare; confronto tra valore grezzo e mostrato
  std::vector<double> sdR, sdM, jR, jM, dT; int ritardi = 0;
  for (double hr : hrs) for (int seed = 1; seed <= 8; seed++) {
    g_millis = 1000; g_src = SimSrc(); g_src.hr = hr; g_src.g.seed(seed * 77 + (int)hr); g_src.tFinger = 3; g_src.noise = 0.006; g_src.resp = 4; g_src.scatti = 2;
    s1 = Sensore("S1", &Wire, 7, 6); s1.ok = avviaSensore(s1); bpmStab.reset();
    double a = 0, a2 = 0, b = 0, b2 = 0, mxA = 0, mxB = 0; int n = 0; double pr = 0, pm = 0; bool visto = false;
    for (uint32_t t = 0; t < 70000; t += 25) {
      g_millis += 25; leggiSensore(s1); elaboraSensore(s1); bpmTick();
      double r = rawBpm(), m = combinedBpm();
      if (r > 0 && !visto) { visto = true; if (!(m > 0)) ritardi++; }      // il primo valore esce insieme al grezzo
      if (t % 1000 || !(r > 0) || t < 10000) continue;
      a += r; a2 += r * r; b += m; b2 += m * m; n++;
      if (pr > 0) { mxA = std::max(mxA, fabs(r - pr)); mxB = std::max(mxB, fabs(m - pm)); }
      pr = r; pm = m;
    }
    if (n > 5) { sdR.push_back(sqrt(std::max(0.0, a2 / n - a * a / n / n))); sdM.push_back(sqrt(std::max(0.0, b2 / n - b * b / n / n))); jR.push_back(mxA); jM.push_back(mxB); }
  }
  auto med = [](std::vector<double> v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
  auto p95 = [](std::vector<double> v) { std::sort(v.begin(), v.end()); return v[v.size() * 95 / 100]; };
  printf("battito irregolare, 1 minuto (%zu casi): oscillazione grezza %.1f -> mostrata %.1f BPM; salto massimo in 1 s, mediano %.1f -> %.1f, p95 %.1f -> %.1f\n", sdR.size(), med(sdR), med(sdM), med(jR), med(jM), p95(jR), p95(jM));
  printf("primo valore ritardato dalla media: %d casi\n", ritardi);
  // Reattivita': battito che scende davvero da 120 a 80 in un colpo
  BpmStabile q; for (int i = 0; i < 30; i++) q.aggiungi(120); int k = 0; while (q.mostrato > 82 && k < 100) { q.aggiungi(80); k++; }
  printf("cambio brusco 120 -> 80 seguito in %.1f s\n", k * 0.5);
  BpmStabile d; double lag = 0, h = 110; for (int i = 0; i < 40; i++) d.aggiungi(h); for (int i = 0; i < 120; i++) { h -= 0.25; d.aggiungi(h); lag = std::max(lag, d.mostrato - h); }
  printf("discesa di 30 BPM in 1 minuto: ritardo massimo %.1f BPM\n", lag);
  return ritardi;
}
