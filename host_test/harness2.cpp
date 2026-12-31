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
  int fails = 0;
  g_millis = 5000; uiSetup();
  gaugePresent = true; batteriaOK = true; batteriaPercento = 60; bleConnected = false;
  fakeSensors(0, 0, 0, false); s1.ok = s2.ok = true;
  // 1) avvio automatico dopo 3 s
  bootAutoPending = true; enterMain();
  run(2800); CHK(screen == SCR_MAIN);
  run(400);  CHK(screen == SCR_WAIT && devState == ST_IDLE);
  fakeSensors(120, 96, 0.9f); run(100); CHK(adaptive && adCtx == 0 && devState == ST_SESSION); fakeSensors(0, 0, 0, false);
  // 2) tornando al menu non riparte da solo
  endSession(false); run(5000); CHK(screen == SCR_MAIN && devState == ST_IDLE);
  // 3) una pressione annulla il countdown
  bootAutoPending = true; enterMain(); run(1000); press(); run(4000); CHK(screen == SCR_MAIN && !bootAutoPending);
  // 4) BLE 0x03 ansia
  pendingParam = 2; pendingCmd = 0x03; run(5); CHK(adaptive && adCtx == 1 && devState == ST_SESSION);
  uint8_t t = tech; CHK(t == 4 || t == 5 || t == 1 || t == 6 || t == 2);
  pendingCmd = 0x02; run(5); CHK(devState == ST_IDLE);
  // 5) BLE 0x01 non adattivo
  pendingParam = 3; pendingCmd = 0x01; run(5); CHK(!adaptive && tech == 3 && paceF == 1.0f);
  endSession(false);
  // 6) hold sul menu -> modalita'
  enterMain(); bootAutoPending = false; press(); press(); press(); hold(); CHK(screen == SCR_PULSE);
  hold(); CHK(screen == SCR_MAIN);
  // 7) stress: scegli esercizio 2 (Respiro 4-7-8)
  mmSel = 2; hold(); CHK(screen == SCR_STRESS);
  press(); hold(); CHK(screen == SCR_READY && tech == 2 && !adaptive); run(READY_MS); CHK(screen == SCR_BREATH);
  hold(); CHK(screen == SCR_MAIN);
  // 8) una sessione adattiva senza BPM termina a tempo fisso (panico 180 s) e viene registrata senza punteggio
  fakeSensors(0, 0, 0, false); hist = AdHistory(); startMode(MODE_PANIC); run(20100); CHK(devState == ST_SESSION);
  uint8_t tp = tech; uint32_t t0 = g_millis; while (screen != SCR_SUMMARY && g_millis - t0 < 600000) run(1000);
  printf("senza BPM: durata %lus, reason=%d tech=%d\n", (unsigned long)sessDur, endReason, tp);
  CHK(screen == SCR_SUMMARY && sessDur >= 180 && sessDur < 260 && hist.t[0][tp].uses == 1 && hist.t[0][tp].scored == 0);
  // 8b) emergenza: 4 pressioni in modalita' panico
  bleStart("test"); bleConnected = true; bleConnectedAt = g_millis | 1;
  fakeSensors(130, 95, 0.9f); hist = AdHistory(); startMode(MODE_PANIC); run(500);
  CHK(!emergencyActive);
  press(60); run(300); press(60); run(300); press(60); CHK(!emergencyActive);
  eventChar->notifies = 0; press(60);
  CHK(emergencyActive && emergencySent && eventChar->last.size() == 1 && eventChar->last[0] == 0x02);
  snap("40_emergency_banner");
  // fine sessione: pacchetto con flag emergenza
  run(20000); eventChar->last.clear(); endSession(false);
  CHK(eventChar->last.size() == 11 && eventChar->last[0] == 0x01 && eventChar->last[1] == tech && eventChar->last[2] == 1 && (eventChar->last[3] & 0x80));
  printf("pacchetto: dur=%d start=%d end=%d spo2=%d\n", eventChar->last[4] | (eventChar->last[5] << 8), eventChar->last[6], eventChar->last[7], eventChar->last[8]);
  CHK(eventChar->last[8] == 95 && eventChar->last[6] == 130);
  // 4 pressioni troppo lente (>4 s tra una e l'altra) non attivano
  fakeSensors(120, 95, 0.9f); startMode(MODE_PANIC); run(300);
  for (int k = 0; k < 4; k++) { press(60); run(4500); }
  CHK(!emergencyActive); endSession(false);
  // niente emergenza fuori dal panico
  startMode(MODE_ANXIETY); run(READY_MS + 300); CHK(screen != SCR_READY); for (int k = 0; k < 6; k++) { press(60); run(200); }
  CHK(!emergencyActive); endSession(false);
  // telefono scollegato: sessione in coda e poi inviata alla riconnessione; emergenza ritentata
  bleConnected = false; bleConnectedAt = 0; pendN = 0;
  startMode(MODE_PANIC); run(300); for (int k = 0; k < 4; k++) { press(60); run(200); }
  CHK(emergencyActive && !emergencySent);
  bleConnected = true; bleConnectedAt = g_millis | 1; eventChar->last.clear(); run(1200);
  CHK(emergencySent && eventChar->last.size() >= 1);
  bleConnected = false; run(20000); endSession(false); CHK(pendN == 1);
  bleConnected = true; eventChar->last.clear(); bleFlushPending();
  CHK(pendN == 0 && eventChar->last.size() == 11 && (eventChar->last[9] | (eventChar->last[10] << 8)) == 0);
  // impostazioni dall'app
  enterMain(); pendingCfgVal[0] = 1; pendingCfgVal[1] = 3; pendingCfgVal[2] = 0; pendingCfg = true; run(5);
  CHK(blPct == 30 && buzVol == 3 && !darkMode);
  pendingCfgVal[0] = 9; pendingCfg = true; run(5); CHK(blPct == 30);
  pendingCfgVal[0] = 4; pendingCfgVal[1] = 2; pendingCfgVal[2] = 1; pendingCfg = true; run(5); CHK(blPct == 100 && buzVol == 2 && darkMode);
  // reset da app
  hist.t[0][3].uses = 5; pendingParam = 0; pendingCmd = 0x20; run(5); CHK(hist.t[0][3].uses == 0);
  // 9) schermate tema chiaro
  setTheme(false);
  enterMain(); bootAutoPending = false; drawMainFooter(); snap("30_light_main");
  fakeSensors(96, 98, 0.9f); enterPulse(); run(5000); snap("31_light_pulse");
  begin(2); run(3000); snap("32_light_breath478"); endSession(false);
  begin(8); run(500); snap("33_light_scan"); endSession(false);
  begin(1); fakeSensors(118, 96, 0.9f); run(4500); snap("34_light_box");
  endSession(false);
  startMode(MODE_ANXIETY); run(READY_MS + 200); smoothBpm = 98; lastBpm = 98; startBpm = 118; endReason = 2; sessStart = g_millis - 123000; endSession(true); snap("35_light_summary");
  setTheme(true);
  printf("oob writes: %d, fails: %d\n", g_oob, fails);
  return fails;
}
