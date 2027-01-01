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

static int fitErr = 0;
static void fit(const char *s, const GFXfont *f, int maxW) {
  char b[96]; strncpy(b, s, 95); b[95] = 0;
  for (char *p = strtok(b, "\n"); p; p = strtok(nullptr, "\n")) { int w = textW(p, f, 1); if (w > maxW) { printf("LARGA %d>%d: %s\n", w, maxW, p); fitErr++; } }
}
int main() {
  int fails = 0;
  g_millis = 5000; uiSetup();
  for (int m = 0; m < MASCOT_N; m++) { char q[40]; snprintf(q, 40, "Ciao, sono %s!", MASCOT_NAME[m]); fit(q, F_SM, 212); for (auto s : MASCOT_SAY[m]) fit(s, F_SM, MB_W - 10); }
  for (auto s : SAY_MENU) fit(s, F_SM, MB_W - 10);
  for (auto s : {"Premi: avanti\nTieni: OK", "Panico tra 3 s\nPremi: annulla", "Ho bisogno di\nuna ricarica", "Il battito\ne' sceso!", "Un passo\nalla volta", "Fatto!\nOttimo lavoro"}) fit(s, F_SM, MB_W - 10);
  CHK(fitErr == 0);
  gaugePresent = true; batteriaOK = true; batteriaPercento = 60; bleStart("test"); bleConnected = true;
  fakeSensors(0, 0, 0, false); s1.ok = s2.ok = true;
  char n[40];
  for (int m = 0; m < MASCOT_N; m++) {
    setMascot(m); setTheme(true);
    g_millis = 5000; uiSetup(); setTheme(true); bootAnimation(1500);
    snprintf(n, 40, "m%d_0boot", m); snap(n);
    bootAutoPending = false; enterMain(); run(1500); snprintf(n, 40, "m%d_1main", m); snap(n);
    for (int ph = 0; ph < 3; ph++) {
      fakeSensors(100, 96, 0.9f); g_millis = 100000; begin(4);
      if (ph == 0) run(600); else if (ph == 1) run(4900);
      else { cycleIdx = 28; run(4900); }
      snprintf(n, 40, "m%d_%dbreath", m, ph + 2); snap(n); endSession(false);
    }
    setTheme(false); bootAutoPending = false; begin(7); run(2000); snprintf(n, 40, "m%d_5light", m); snap(n); endSession(false);
  }
  setTheme(true); setMascot(0);
  // agitazione alta (errore sensore)
  s1.ok = s2.ok = false;
  for (int m = 0; m < MASCOT_N; m++) { setMascot(m); enterPulse(); g_millis = 262100; pulseEnter = 0; run(120); snprintf(n, 40, "s%d", m); snap(n); }
  s1.ok = s2.ok = true;
  // scelta dal menu Opzioni
  setMascot(MASCOT_N - 1); enterSettings(); press(); press(); press(); snap("t_settings"); hold(); CHK(screen == SCR_MASCOT);
  press(); CHK(mascot == 0); press(); CHK(mascot == 1); run(300); snap("t_pick");
  hold(); CHK(screen == SCR_SETTINGS && seSel == 3 && prefs.getUChar("masc", 99) == MASCOT_ID[1]);
  CHK(configChar->last.size() == 5 && configChar->last[3] == MASCOT_ID[1]);
  // le altre voci sono ancora al posto giusto
  for (int k = 0; k < 6; k++) press(); CHK(seSel == SE_RESET); hist.t[0][3].uses = 5; hold(); CHK(seConfirm == SE_RESET && hist.t[0][3].uses == 5); hold(); CHK(hist.t[0][3].uses == 0);
  press(); press(); press(); hold(); CHK(screen == SCR_MAIN);
  // dall'app: 4 byte cambia, assente (0xFF) o fuori intervallo no
  pendingCfgVal[0] = 4; pendingCfgVal[1] = 2; pendingCfgVal[2] = 1; pendingCfgVal[3] = 4; pendingCfg = true; run(5);
  CHK(mascot == 4 && configChar->last[3] == 4 && configChar->last[2] == 1);
  pendingCfgVal[3] = 0xFF; pendingCfg = true; run(5); CHK(mascot == 4);
  pendingCfgVal[3] = 77; pendingCfg = true; run(5); CHK(mascot == 4 && configChar->last[3] == 4);
  // v5.3: codici fissi. Quelli tolti non cambiano nulla ma vengono confermati; in NVS valgono la prima mascotte
  for (int id : {0, 1, 3}) { pendingCfgVal[3] = id; pendingCfg = true; run(5); CHK(mascot == 4 && configChar->last[3] == id); publishConfig(); CHK(configChar->last[3] == 4); }
  for (int i = 0; i < MASCOT_N; i++) { pendingCfgVal[3] = MASCOT_ID[i]; pendingCfg = true; run(5); CHK(mascot == i && configChar->last[3] == MASCOT_ID[i] && prefs.getUChar("masc", 99) == MASCOT_ID[i]); loadSettings(); CHK(mascot == i); }
  for (int id : {0, 1, 3, 77}) { prefs.putUChar("masc", id); loadSettings(); CHK(mascot == 0); }
  prefs.putUChar("masc", 2); loadSettings(); CHK(!strcmp(MASCOT_NAME[mascot], "Pesce palla")); setMascot(4);
  // tema durante una sessione: l'app riceve il valore richiesto
  begin(4); run(100); pendingCfgVal[2] = 0; pendingCfg = true; run(5);
  CHK(darkMode && themePending && configChar->last[2] == 0); endSession(false); CHK(!darkMode); setTheme(true);
  // countdown di accensione, sonno, batteria
  setMascot(0); bootAutoPending = true; enterMain(); run(1200); snap("t_count"); press(); CHK(!bootAutoPending);
  run(70000); snap("t_sleep"); CHK(screen == SCR_MAIN); batteriaPercento = 9; alimentatoUSB = inCarica = false; enterMain(); run(8000); CHK(mmSayN == 1 && !talking() == false); snap("t_batt"); batteriaPercento = 60;
  begin(9); run(500); press(); press(); run(200); snap("t_conta"); endSession(false);
  begin(4); fakeSensors(100, 96, 0.9f); run(16000); fakeSensors(80, 97, 0.9f); run(8000); endSession(true); run(300); snap("t_sum");
  begin(4); run(11000); snap("t_phrase"); endSession(false);
  // stress di tutte le schermate: nessuna scrittura fuori dai limiti
  for (int m = 0; m < MASCOT_N; m++) { setMascot(m); for (int id = 1; id <= 10; id++) { begin(id); run(3000); endSession(true); run(300); } }
  printf("oob writes: %d, fails: %d\n", g_oob, fails);
  return fails + g_oob;
}
