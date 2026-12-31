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

static std::string nm(const char *a, int i) { return std::string(a) + (i < 10 ? "0" : "") + std::to_string(i); }
int main() {
  int fails = 0; g_millis = 5000; uiSetup(); gaugePresent = batteriaOK = true; batteriaPercento = 60; bleConnected = false;
  fakeSensors(0, 0, 0, false); bleStart("4.5");
  // --- misura a riposo e obiettivo (logica pura)
  { RestMeter m; for (int i = 0; i < 10; i++) m.add(120); for (int i = 0; i < 5; i++) m.add(0); CHK(m.n == 10); for (int i = 0; i < 50; i++) m.add(i % 2 ? 70 : 72); CHK(m.done() && m.value() == 71); }
  CHK(adTargetBpm(140, 70) == 91.0f && adTargetBpm(75, 70) == 75.0f && adTargetBpm(180, 90) == 100.0f && adTargetBpm(150) == 95.0f);
  // --- prima accensione: configurazione, non il panico
  CHK(!setupDone); bootStart(); run(5000); CHK(screen == SCR_SETUP && suStep == 0 && !bootAutoPending); snap("s00");
  hold(); CHK(screen == SCR_MAIN && !setupDone); run(6000); CHK(screen == SCR_MAIN);          // "dopo"
  bootStart(); run(200); pendingParam = 1; pendingCmd = 0x03; run(5); CHK(screen == SCR_SETUP);
  press(); CHK(suStep == SU_PRESS); run(100); snap("s01"); hold(); CHK(suStep == SU_PRESS);
  press(); CHK(suStep == SU_HOLD); run(100); snap("s02"); press(); CHK(suStep == SU_HOLD); hold(); CHK(suStep == SU_MASC);
  press(); CHK(mascot == 1 || mascot == 0); run(100); snap("s03"); hold();
  CHK(suStep == SU_THEME); { bool d = darkMode; run(100); snap("s04"); press(); CHK(darkMode != d); press(); CHK(darkMode == d); } hold();
  CHK(suStep == SU_BRIGHT); { int b = blPct; press(); CHK(blPct != b); } run(100); snap("s05"); hold();
  CHK(suStep == SU_SOUND); run(100); snap("s06"); hold();
  for (int i = 0; i < 4; i++) { CHK(suStep == SU_MODE0 + i); run(100); snap(nm("s", 7 + i).c_str()); press(); }
  CHK(suStep == SU_YOURS); run(100); snap("s10b"); press();
  CHK(screen == SCR_REST && restPhase == 0); run(100); snap("s11"); press(); run(500); snap("s11b"); CHK(restPhase == 1);
  fakeSensors(0, 0, 0, true); run(1000); fakeSensors(74, 97, 0.9f); run(30000); snap("s11c");
  { int n0 = rest.n; fakeSensors(0, 0, 0, false); run(8000); int n1 = rest.n; run(5000); CHK(rest.n == n1 && n1 >= n0); }
  fakeSensors(74, 97, 0.9f); run(45000); CHK(restPhase == 2 && rest.value() == 74); run(100); snap("s11d"); hold();
  CHK(restBpm == 74 && prefs.getUChar("rest", 0) == 74 && screen == SCR_SETUP && suStep == SU_AUTO); run(100); snap("s12"); hold();
  CHK(suStep == SU_HELP); run(100); snap("s13"); press(); CHK(suStep == SU_DONE); run(100); snap("s14"); press();
  CHK(screen == SCR_MAIN && setupDone && prefs.getBool("setup", false)); run(300); snap("w0_menu");
  // --- panico: aspetta il primo battito
  fakeSensors(0, 0, 0, false); bootStart(); run(3200); CHK(screen == SCR_WAIT && devState == ST_IDLE); run(300); snap("w1_attesa");
  fakeSensors(0, 0, 0, true); run(3000); CHK(screen == SCR_WAIT); snap("w2_ascolto");
  fakeSensors(130, 96, 0.9f); run(60); CHK(screen == SCR_BREATH && adaptive && adCtx == 0); run(1500); CHK(startBpm == 130); snap("w3_parte"); endSession(false);
  fakeSensors(0, 0, 0, false); startMode(MODE_PANIC); run(19000); CHK(screen == SCR_WAIT); run(1500); CHK(screen == SCR_BREATH); endSession(false);
  startMode(MODE_PANIC); run(100); fakeSensors(0, 0, 0, true); run(33000); CHK(screen == SCR_WAIT); run(3000); CHK(screen == SCR_BREATH); endSession(false); fakeSensors(0, 0, 0, false);
  startMode(MODE_PANIC); run(100); hold(); CHK(screen == SCR_MAIN);
  startMode(MODE_PANIC); run(100); pendingCmd = 0x02; run(5); CHK(screen == SCR_MAIN);
  s1.ok = s2.ok = false; startMode(MODE_PANIC); run(5); CHK(screen == SCR_BREATH); endSession(false); s1.ok = s2.ok = true;
  // --- aiuto senza telefono: 4 pressioni gia' durante l'attesa
  hlog = HistLog(); startMode(MODE_PANIC); run(100); press(60); CHK(screen == SCR_BREATH && emgCount == 1); press(60); press(60); press(60);
  CHK(screen == SCR_HELP && emergencyActive && !emergencySent); press(60); press(60); CHK(screen == SCR_HELP); run(300); snap("h1_aiuto");
  bleConnected = true; bleConnectedAt = 1; run(1200); CHK(emergencySent); snap("h2_avvisata"); bleConnected = false;
  run(2000); press(); CHK(screen == SCR_BREATH && emergencyActive && devState == ST_SESSION); run(400); snap("h3_ritorno"); hold(); CHK(screen == SCR_MAIN);
  // --- pausa iniziale: tutti gli esercizi tranne il panico
  for (int id = 1; id <= 10; id++) {
    startSession(id, false, 0); CHK(screen == SCR_READY && devState == ST_SESSION); run(READY_MS - 10); CHK(screen == SCR_READY);
    if (id == 1) snap("g1_preparati");
    run(20); CHK(screen == (id <= 5 ? SCR_BREATH : id == 9 ? SCR_COUNT : SCR_PROMPT) && millis() - sessStart < 50); endSession(false);
  }
  startMode(MODE_ANXIETY); CHK(screen == SCR_READY && adaptive && adCtx == 1); run(READY_MS + 10); CHK(screen != SCR_READY && devState == ST_SESSION); endSession(false);
  startMode(MODE_PANIC); press(60); CHK(screen == SCR_BREATH && adCtx == 0); endSession(false);
  { hist = AdHistory(); int t = hlog.total; startMode(MODE_ANXIETY); run(200); press(); CHK(screen == SCR_READY && stepIdx < 5); hold(); CHK(screen == SCR_MAIN && devState == ST_IDLE && hist.sessions == 0 && hlog.total == t); }
  startMode(MODE_ANXIETY); run(200); pendingCmd = 0x02; run(5); CHK(screen == SCR_MAIN && devState == ST_IDLE);
  { bool d = darkMode; startSession(4, false, 0); run(100); pendingCfgVal[0] = blNearest(); pendingCfgVal[1] = buzVol; pendingCfgVal[2] = !d; pendingCfgVal[3] = 0xFF; pendingCfg = true; run(5); CHK(screen == SCR_READY && themePending); hold(); CHK(screen == SCR_MAIN && darkMode != d); setTheme(d); prefs.putBool("dark", d); }
  for (int i = 0; i < SU_N; i++) { char x[96]; strncpy(x, SU_TEXT[i], 95); x[95] = 0; for (char *p = strtok(x, "\n"); p; p = strtok(nullptr, "\n")) CHK(textW(p, F_MD, 1) <= 200); }
  // --- progressi
  hlog = HistLog(); hist = AdHistory(); mmSel = 3; run(10); press(); CHK(mmSel == 4); hold(); CHK(screen == SCR_HISTORY); run(200); snap("p0_vuoto"); press(); CHK(screen == SCR_MAIN);
  for (int i = 0; i < 40; i++) hlAdd(hlog, HistRec{(uint8_t)(1 + i % 10), (uint8_t)(i % 3), (uint8_t)(i % 7 == 3 ? 0 : 110 + i % 20), (uint8_t)(i % 7 == 3 ? 0 : 92 + i % 13), (uint16_t)(90 + i * 7)});
  CHK(hlog.n == 30 && hlog.total == 40 && hiPages() == 6); adRecord(hist, 0, 4, 120, 85, 200); adRecord(hist, 0, 4, 120, 85, 200); saveLog();
  { HistLog k; uint8_t b[sizeof(HistLog)]; prefs.getBytes("hl", b, sizeof b); CHK(hlLoad(k, b, sizeof b) && k.total == 40 && k.r[0].tech == 10); b[0] = 7; CHK(!hlLoad(k, b, sizeof b)); }
  enterHistory(); run(100); snap("p1"); press(); snap("p2"); for (int i = 0; i < 5; i++) press(); CHK(hiPage == 0); hold(); CHK(screen == SCR_MAIN);
  { int t = hlog.total; fakeSensors(100, 96, 0.9f); begin(4); run(5000); endSession(false); CHK(hlog.total == t); begin(4); run(20000); endSession(false); CHK(hlog.total == t + 1 && hlog.r[0].start == 100); }
  // --- opzioni
  enterSettings(); snap("o1"); for (int i = 0; i < SE_AUTO; i++) press(); hold(); CHK(!autoPanic && !prefs.getBool("auto", true)); press(); hold(); CHK(remIdx == 1); press(); snap("o2"); press(); press(); CHK(seSel == SE_CLEAR);
  hold(); CHK(hlog.n && seConfirm == SE_CLEAR); snap("o3"); hold(); CHK(!hlog.n); press(); press(); CHK(seSel == SE_BACK); press(); CHK(seSel == 0 && seTop == 0); snap("o4"); for (int i = 0; i < SE_BACK; i++) press(); hold(); CHK(screen == SCR_MAIN);
  bootStart(); CHK(!bootAutoPending); run(5000); CHK(screen == SCR_MAIN);                   // avvio automatico spento
  // --- attenuazione e promemoria
  int full = g_duty[PIN_BACKLIGHT]; run(61000); CHK(dimmed && g_duty[PIN_BACKLIGHT] < full); press(); run(400); CHK(!dimmed && g_duty[PIN_BACKLIGHT] == full && mmSel == 0);
  run(65000); CHK(dimmed); g_millis += 3600000; run(50); CHK(!dimmed); run(300); snap("r1_promemoria"); run(65000); CHK(dimmed);
  // --- zone relative al riposo
  restBpm = 90; CHK(colorForBpm(110) == COL_OK && colorForBpm(130) == COL_WARN && colorForBpm(140) == COL_ALERT); restBpm = 0; CHK(colorForBpm(110) == COL_WARN); restBpm = 74;
  fakeSensors(88, 97, 0.9f); enterPulse(); run(6000); snap("b1_battito");
  // --- tutte le pagine con tutte le mascotte, tema chiaro
  setTheme(false); for (int m = 0; m < MASCOT_N; m++) { setMascot(m); for (int i = 0; i < SU_N; i++) { enterSetup(i); run(300); if (m == 2 && i == SU_HELP) snap("l1"); } enterWait(); run(300); enterHistory(); run(200); enterMain(); run(200); }
  enterHelp(); snap("l2"); for (int i = 0; i < 12; i++) hlAdd(hlog, HistRec{3, 1, 120, 90, 100}); enterHistory(); snap("l3");
  printf("oob writes: %d, fails: %d\n", g_oob, fails); return fails + g_oob;
}
