// Harness per compilare ed eseguire il firmware v4 sul PC con librerie finte
#include <stdint.h>
#include <stdio.h>
#include <vector>
#include <string>
uint32_t g_millis = 0; int g_button = 1;
uint16_t g_fb[240 * 320]; int g_oob = 0;
#include "Arduino.h"
SerialClass Serial; EspClass ESP; void EspClass::restart() { printf("[ESP.restart]\n"); }
#include "Wire.h"
#include "SPI.h"
TwoWire Wire, Wire1; SPIClass SPI;
#include "Update.h"
UpdateClass Update;
int g_duty[40]; uint32_t g_freq = 0;
void ledcAttachChannel(int, uint32_t, uint8_t, uint8_t) {}
void ledcWrite(int pin, uint32_t d) { if (pin >= 0 && pin < 40) g_duty[pin] = d; }
void ledcChangeFrequency(int, uint32_t f, uint8_t) { g_freq = f; }
#include "../calm_device/calm_device.ino"

static void dump(const char *name) {
  std::string p = std::string("out/") + name + ".ppm";
  FILE *f = fopen(p.c_str(), "wb"); fprintf(f, "P6\n240 320\n255\n");
  for (int i = 0; i < 240 * 320; i++) { uint16_t c = g_fb[i]; uint8_t r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3; r |= r >> 5; g |= g >> 6; b |= b >> 5; fputc(r, f); fputc(g, f); fputc(b, f); }
  fclose(f);
}
// avanza il tempo di ms, con il pulsante in stato "btn" (0 = premuto)
static void run(int ms, int btn = 1) {
  g_button = btn;
  for (int i = 0; i < ms; i++) { g_millis++; BtnEvent b = pollButton(); uiLoop(b); }
}
static void press(int ms = 120) { run(ms, 0); run(80, 1); }
static void hold() { run(900, 0); run(120, 1); }
static void fakeSensors(int bpm, int spo2, float q, bool finger = true) {
  Sensore *ss[2] = {&s1, &s2};
  for (auto *s : ss) { s->ok = true; s->ditoVeloce = finger; s->valido = finger && bpm; s->bpmMostrato = bpm; s->spo2Mostrato = spo2; s->qualita = q; s->misuraPronta = true; s->stato = finger ? PPG_OK : PPG_ATTESA; }
}
static void snap(const char *n) { dump(n); }
// avvia un esercizio e supera la pausa iniziale
static void begin(uint8_t id) { startSession(id, false, 0); run(READY_MS); }

// Fluidita' delle mascotte (v5.5): un fotogramma ogni 25 ms, si misura quanto cambia l'immagine dal precedente.
// Con un argomento salva anche i fotogrammi grezzi (RGB565 120x120) in out/mov_<mascotte>.raw
constexpr int Q = 120;
static uint16_t A[Q * Q], B0[Q * Q];
static int lum(uint16_t c) { return ((c >> 11) * 2 + ((c >> 5) & 63) * 2 + (c & 31)) ; }
// Un gradino per canale (il minimo che lo schermo sa mostrare) non conta: e' una sfumatura di colore, non uno scatto
static bool step1(uint16_t a, uint16_t b) { return abs((a >> 11) - (b >> 11)) <= 1 && abs(((a >> 5) & 63) - ((b >> 5) & 63)) <= 2 && abs((a & 31) - (b & 31)) <= 1; }
static int diff() { long s = 0; for (int i = 0; i < Q * Q; i++) if (!step1(A[i], B0[i])) s += abs(lum(A[i]) - lum(B0[i])); return (int)(s / 100); }
static int worst; static FILE *raw = nullptr; static bool first;
static void frame(float b, float s, float t) {
  for (auto &p : A) p = COL_BG;
  mascotDraw(A, Q, Q, 60, 60, 1, b, s, t);
  if (!first) worst = max(worst, diff());
  first = false; memcpy(B0, A, sizeof A);
  if (raw) fwrite(A, 2, Q * Q, raw);
}
int main(int argc, char **) {
  int fails = 0; initDistLut(); setTheme(true);
  const char *sc[4] = {"umore", "parla", "sessione", "ripartenza"};
  for (mascot = 0; mascot < MASCOT_N; mascot++) {
    if (argc > 1) { char n[40]; snprintf(n, sizeof n, "out/mov_%d.raw", mascot); raw = fopen(n, "wb"); }
    printf("%-13s", MASCOT_NAME[mascot]);
    for (int k = 0; k < 4; k++) {
      worst = 0; first = true; float t = k == 2 ? 300 : k == 3 ? 626 : 20;
      for (int i = 0; i < (k == 2 ? 2400 : 200); i++, t += 0.025f) {
        if (k == 3 && t >= 628.319f) t -= 628.319f;
        const float b = 0.5f - 0.5f * cosf(t * 1.26f);
        mcTalk = k == 1 && i > 40 && i < 130;
        const float s = k == 0 ? (i < 50 ? 0.45f : i < 100 ? 0.9f : i < 150 ? 0.1f : 0.45f) : k == 2 ? 0.6f * (1 - i / 2400.0f) : 0.45f;
        frame(b, s, t);
        if (k == 2 && raw) { fclose(raw); raw = nullptr; }
      }
      const bool bad = worst > 260; fails += bad; printf("  %s %4d%s", sc[k], worst, bad ? " FAIL" : "");
    }
    printf("\n"); if (raw) { fclose(raw); raw = nullptr; }
  }
  printf("fails %d\n", fails); return fails > 0;
}
