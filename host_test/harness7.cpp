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

// v5.0: istruzione successiva, pause tra le istruzioni, schermata luminosita'
int main() {
  int fails = 0; g_millis = 5000; prefs.begin("calm", false); prefs.putUChar("bli", 1); uiSetup(); CHK(blPct == 30);          // valore salvato dalla v4.6
  bleStart("5.0"); bleConnected = true; bootAutoPending = false; setupDone = true; fakeSensors(0, 0, 0, false);
  // --- righe "Poi: ..." entro lo schermo
  int wide = 0;
  auto fit = [&](const char *s, int sec) { char b[48]; if (sec) snprintf(b, sizeof b, "Poi: %s, %d s", s, sec); else snprintf(b, sizeof b, "Poi: %s", s); int w = textW(b, F_SM, 1); if (w > 236) { printf("LARGA %d: %s\n", w, b); wide++; } };
  for (auto &x : BREATH) for (int i = 0; i < x.n; i++) fit(x.ph[i].label, 11);
  for (auto &x : PROMPTS) for (int i = 0; i < x.n; i++) fit(x.steps[i].brief, x.steps[i].sec);
  CHK(wide == 0);
  // --- respiro 4-7-8: pausa di 1 s tra le fasi
  begin(2); CHK(screen == SCR_BREATH && phaseIdx == 0 && !phaseWait); run(500); snap("v1_inspira");
  run(3600); CHK(phaseIdx == 1 && phaseWait); snap("v2_pausa"); run(1000); CHK(!phaseWait && phaseIdx == 1); snap("v3_trattieni");
  run(6800); CHK(phaseIdx == 1); run(200); CHK(phaseIdx == 2 && phaseWait);
  uint32_t t0 = sessStart; while (screen == SCR_BREATH && g_millis - t0 < 200000) run(10);
  { const uint32_t d = g_millis - t0; printf("durata 4-7-8: %u ms\n", d); CHK(screen == SCR_SUMMARY && d >= 87000 && d < 87200); }  // 4 x 19 s + 11 pause
  // --- panico: nessuna pausa; ansia: si'
  hist = AdHistory(); startMode(MODE_PANIC); press(60); CHK(screen == SCR_BREATH);
  { bool w = false; for (int i = 0; i < 3000; i++) { run(10); w |= phaseWait; } CHK(!w && cycleIdx >= 2); } endSession(false);
  startSession(4, true, MODE_ANXIETY); run(READY_MS); { bool w = false; for (int i = 0; i < 800; i++) { run(10); w |= phaseWait; } CHK(w); } endSession(false);
  // --- passi guidati: pausa di 2 s, pressioni ignorate nella pausa
  begin(7); run(100); CHK(!stepWait); snap("v4_passo"); run(5000); CHK(stepIdx == 1 && stepWait); snap("v5_passo_pausa");
  press(); CHK(stepIdx == 1); run(1900); CHK(!stepWait && stepIdx == 1); run(1000); CHK(shownSec == 9); snap("v6_passo2"); press(); CHK(stepIdx == 2 && stepWait); endSession(false);
  begin(6); run(200); snap("v7_grounding"); press(); CHK(stepIdx == 1 && stepWait); run(2100); press(); CHK(stepIdx == 2); endSession(false);
  begin(8); for (int i = 0; i < 8; i++) { press(); run(2000); } CHK(stepIdx == 8); snap("v8_ultimo"); { bool clean = true; for (int x = 0; x < 240; x++) clean &= g_fb[319 * 240 + x] == COL_BG && g_fb[318 * 240 + x] == COL_BG; CHK(clean); } endSession(false);
  // --- luminosita'
  enterSettings(); hold(); CHK(screen == SCR_BRIGHT && blPct == 30); run(100); snap("v9_lum");
  press(); CHK(blPct == 35 && prefs.getUChar("blp", 0) == 35); press(); CHK(blPct == 40);
  run(820, 0); CHK(blPct >= 40 && blPct <= 42);
  while (blPct < 50) run(1, 0);
  run(480, 0); CHK(blPct == 50); snap("v10_lum50"); run(40, 0); CHK(blPct >= 51);
  while (blPct < 75) run(1, 0); run(480, 0); CHK(blPct == 75);
  while (blPct < 100) run(1, 0); { int full = g_duty[PIN_BACKLIGHT]; CHK(full == 1023); }
  run(980, 0); CHK(blPct == 100); run(60, 0); CHK(blPct < 100); run(500, 0); CHK(blPct < 95 && blPct > 80); { int d = g_duty[PIN_BACKLIGHT]; CHK(d < 1023); }
  run(100, 1); { int v = blPct; CHK(prefs.getUChar("blp", 0) == v); run(2700); CHK(screen == SCR_BRIGHT && blPct == v); run(400); CHK(screen == SCR_SETTINGS && seSel == SE_BL && blPct == v); }
  snap("v11_opzioni");
  // giu' fino al minimo e di nuovo su
  hold(); blPct = 100; press(); CHK(blPct == BL_MIN); blPct = 100; run(820, 0); while (blPct > BL_MIN) run(1, 0); run(980, 0); CHK(blPct == BL_MIN); run(100, 0); CHK(blPct > BL_MIN); run(3300, 1); CHK(screen == SCR_SETTINGS);
  // senza toccare nulla esce dopo 8 s; il tasto tenuto dal menu non cambia il valore
  { int v = blPct; run(3000, 0); CHK(screen == SCR_BRIGHT && blPct == v); run(7900); CHK(screen == SCR_BRIGHT); run(200); CHK(screen == SCR_SETTINGS && blPct == v); }
  // app: stesso livello = resta il valore fine, livello diverso = si applica
  blPct = 37; CHK(blNearest() == 1); pendingCfgVal[1] = buzVol; pendingCfgVal[2] = darkMode; pendingCfgVal[3] = 0xFF;
  pendingCfgVal[0] = 1; pendingCfg = true; run(5); CHK(blPct == 37 && configChar->last[0] == 1);
  pendingCfgVal[0] = 3; pendingCfg = true; run(5); CHK(blPct == 75 && configChar->last[0] == 3);
  enterBright(); pendingCfgVal[2] = !darkMode; pendingCfg = true; run(50); CHK(screen == SCR_BRIGHT); snap("v12_lum_chiaro");
  begin(1); run(4500); snap("v13_box_chiaro"); endSession(false); begin(10); run(20500); snap("v14_luogo_chiaro"); endSession(false);
  // --- risveglio: la prima pressione riaccende soltanto, luce graduale
  setTheme(true); blPct = 80; applyBrightness(); fakeSensors(0, 0, 0, false); enterMain(); run(400); const int full = g_duty[PIN_BACKLIGHT];
  run(61000); CHK(dimmed); const int low = g_duty[PIN_BACKLIGHT]; CHK(low < full && low == (int)PWM_BL_DEEP_MIN && g_freq == PWM_BL_DEEP_HZ);
  { int prev = low, jump = 0; bool up = true; g_button = 0; for (int i = 0; i < 450; i++) { run(1, i < 120 ? 0 : 1); int d = g_duty[PIN_BACKLIGHT]; up &= d >= prev; jump = max(jump, d - prev); prev = d; if (i == 200) CHK(d > low && d < full); }
    printf("luce %d -> %d, salto massimo %d\n", low, prev, jump); CHK(up && prev == full && jump < 20 && mmSel == 0 && screen == SCR_MAIN); }
  run(5000); CHK(!dimmed); press(); CHK(mmSel == 1);                                       // la seconda pressione vale
  run(61000); CHK(dimmed); hold(); CHK(!dimmed && screen == SCR_MAIN && mmSel == 1); run(300); hold(); CHK(screen != SCR_MAIN); endSession(false);
  enterMain(); run(61000); CHK(dimmed); pendingParam = 4; pendingCmd = 0x01; run(5); CHK(!dimmed && screen == SCR_READY && g_duty[PIN_BACKLIGHT] < full); run(400); CHK(g_duty[PIN_BACKLIGHT] == full); endSession(false);
  remIdx = 1; run(61000); CHK(dimmed); g_millis += 3600000; run(3); CHK(!dimmed && g_duty[PIN_BACKLIGHT] < full); run(450); CHK(g_duty[PIN_BACKLIGHT] == full); remIdx = 0;
  // --- v5.1: attenuazione in tutte le schermate ferme, mai negli esercizi
  auto dims = [&]() { run(29000); if (dimmed) return -1; run(1200); return (int)dimmed; };
  enterMain(); CHK(dims() == 1); { run(2, 0); run(50); CHK(dimmed); }                      // un disturbo di 2 ms non riaccende
  enterSettings(); run(5); CHK(!dimmed); CHK(dims() == 1); press(); CHK(!dimmed && screen == SCR_SETTINGS && seSel == 0); press(); CHK(seSel == 1);
  enterSettings(); hold(); CHK(screen == SCR_BRIGHT); press(); run(3300); CHK(screen == SCR_SETTINGS); CHK(dims() == 1);
  enterStress(); CHK(dims() == 1); hold(); CHK(screen == SCR_STRESS && !dimmed);
  enterHistory(); CHK(dims() == 1); enterMascot(); CHK(dims() == 1); enterUpdate(); CHK(dims() == 1); press(); CHK(screen == SCR_UPDATE); enterSetup(SU_THEME); CHK(dims() == 1);
  enterPulse(); CHK(dims() == 1); fakeSensors(80, 97, 0.9f); run(5); CHK(!dimmed); run(40000); CHK(!dimmed);
  for (int id : {4, 6, 9}) { begin(id); bool d = false; for (int i = 0; i < 700; i++) { run(100); d |= dimmed; } CHK(!d && devState == ST_SESSION); endSession(true); if (id == 4) { CHK(screen == SCR_SUMMARY); CHK(dims() == 1); press(); CHK(screen == SCR_SUMMARY); press(); CHK(screen == SCR_MAIN); } }
  // --- v5.1: SpO2 a destra del battito, senza sovrapposizioni
  fakeSensors(188, 100, 0.9f); begin(4); run(12000); CHK(bsBpm == 188 && bsSpo2 == 100); snap("w1_spo2_max");
  fakeSensors(72, 97, 0.9f); run(12000); CHK(bsBpm == 72 && bsSpo2 == 97); snap("w2_spo2"); fakeSensors(72, 0, 0.9f); run(500); CHK(bsSpo2 == 0); snap("w3_spo2_manca");
  fakeSensors(0, 0, 0, false); run(500); snap("w4_nodito"); endSession(false);
  setTheme(false); fakeSensors(104, 96, 0.9f); begin(7); run(1000); snap("w5_passi_chiaro"); endSession(false);
  printf("oob writes: %d, fails: %d\n", g_oob, fails); return fails + g_oob;
}
