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
int main() {
  g_millis = 5000;
  uiSetup();
  gaugePresent = true; batteriaOK = true; batteriaPercento = 76; batteriaVolt = 3.95f; inCarica = true; bleConnected = true;
  fakeSensors(0, 0, 0, false); s1.ok = s2.ok = true;
  bootAutoPending = false;
  // --- Battito
  enterPulse(); run(300); snap("10_pulse_nofinger");
  fakeSensors(0, 0, 0, true); s1.valido = s2.valido = false; run(300); snap("11_pulse_measuring");
  fakeSensors(78, 97, 0.9f); run(1500); snap("12_pulse_calm");
  run(3000); snap("13_pulse_calm_after_hint");
  fakeSensors(112, 94, 0.5f); run(1500); snap("14_pulse_mid");
  fakeSensors(142, 91, 0.9f); run(1800); snap("15_pulse_high");
  // --- Stress list
  enterStress(); stSel = 4; stTop = 0; drawStress(); snap("16_stress_list");
  // --- Sessioni nel tema scuro
  inCarica = false; alimentatoUSB = false; batteriaPercento = 22;
  fakeSensors(118, 96, 0.9f);
  begin(4); run(2500); snap("17_breath_resonant_inhale");
  run(3200); snap("18_breath_resonant_exhale");
  endSession(false);
  begin(3); run(1800); snap("19_breath_sigh");
  endSession(false);
  begin(6); run(300); snap("20_prompt_grounding");
  run(100); press(); snap("21_prompt_step2");
  endSession(false);
  begin(9); run(200); press(); press(); press(); snap("22_count");
  endSession(false);
  begin(7); run(7000); snap("23_prompt_pmr_timer");
  endSession(false);
  // --- Sessione adattiva panico -> riepilogo
  g_millis += 1000; hist = AdHistory();
  startMode(MODE_PANIC); fakeSensors(130, 96, 0.9f); run(50); printf("panic tech=%d adaptive=%d pace=%.1f\n", tech, adaptive, paceF);
  for (int i = 0; i < 100; i++) { fakeSensors(130 - i * 0.6f, 96, 0.9f); run(1000); if (screen == SCR_SUMMARY) break; }
  printf("sessione adattiva finita: durata %lus reason=%d start=%d fine=%d\n", (unsigned long)sessDur, endReason, startBpm, lastBpm);
  snap("24_summary_adaptive");
  printf("storico: uses=%d scored=%d score=%.3f\n", hist.t[0][tech].uses, hist.t[0][tech].scored, hist.t[0][tech].score);
  // riepilogo senza misura
  begin(5); fakeSensors(0, 0, 0, false); run(500); endSession(true); snap("25_summary_nobpm");
  // --- Aggiornamento
  enterMain(); enterUpdate(); run(300); snap("26_update_wait");
  printf("oob writes: %d\n", g_oob);
  return 0;
}
