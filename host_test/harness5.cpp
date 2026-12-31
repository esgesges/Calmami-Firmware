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
#define CHK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } else printf("ok: %s\n", #c); } while (0)

int main() {
  int fails = 0; g_millis = 5000; uiSetup(); gaugePresent = batteriaOK = true; batteriaPercento = 60; bleStart("t"); bleConnected = true; bleConnectedAt = 1;
  bootAutoPending = false; setMascot(0); enterMain();
  fakeSensors(0, 0, 0, false); begin(4); run(1500); snap("n1_nodito");
  fakeSensors(0, 0, 0, true); run(300); snap("n2_ascolto");
  fakeSensors(118, 96, 0.9f); run(5000); CHK(combinedBpm() == 118); snap("n3_respiro");
  bleConnected = false; run(13000); snap("n4_frase");
  fakeSensors(88, 96, 0.9f); run(1000); CHK(combinedBpm() == 118); run(3500); CHK(combinedBpm() == 88); endSession(false);
  bleConnected = true; begin(6); run(2000); snap("n5_passi"); endSession(false);
  setMascot(2); begin(7); run(2000); snap("n6_passi3"); endSession(false);
  begin(9); run(500); press(); run(300); snap("n7_conta"); endSession(false);
  startMode(MODE_PANIC); run(50); CHK(screen == SCR_BREATH); bt = &BREATH[2]; run(3000); press(); press(); press(); press(); run(300); CHK(emergencyActive); snap("n8_emergenza"); run(9000); snap("n9_emergenza2"); endSession(false);
  setMascot(0); setTheme(false); bleConnected = false; begin(5); run(3000); snap("na_chiaro"); endSession(false); setTheme(true); bleConnected = true;
  enterSettings(); for (int k = 0; k < SE_UPD; k++) press(); hold(); CHK(screen == SCR_UPDATE); run(500); snap("nb_istruzioni"); press(); CHK(screen == SCR_MAIN);
  pendingCmd = 0x10; run(5); CHK(screen == SCR_UPDATE); { uint8_t p[37] = {1, 0, 0, 0x10}; otaOnCtrl(p, 37); } run(5); CHK(screen == SCR_BLEOTA && otaState == OTA_CONFIRM);
  printf("oob writes: %d, fails: %d\n", g_oob, fails); return fails + g_oob;
}
