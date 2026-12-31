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

// v5.2: testi, transizioni, elenchi animati
static std::vector<uint16_t> grab(int y0, int y1) { return std::vector<uint16_t>(g_fb + y0 * 240, g_fb + y1 * 240); }
int main() {
  int fails = 0, wide = 0; g_millis = 5000; uiSetup(); bleStart("5.2"); bleConnected = true; setupDone = true; bootAutoPending = false; fakeSensors(0, 0, 0, false);
  CHK(g_duty[PIN_BACKLIGHT] < 100); bootAnimation(1500); CHK(g_duty[PIN_BACKLIGHT] == 1023);          // si accende piano
  // --- larghezza dei testi
  auto fit = [&](const char *s, const GFXfont *f, int maxW) { char b[96]; strncpy(b, s, 95); b[95] = 0; int n = 0; for (char *p = strtok(b, "\n"); p; p = strtok(nullptr, "\n")) { n++; int w = textW(p, f, 1); if (w > maxW) { printf("LARGA %d>%d: %s\n", w, maxW, p); wide++; } } if (n > 3) { printf("TROPPE RIGHE: %s\n", s); wide++; } };
  for (auto &x : PROMPTS) for (int i = 0; i < x.n; i++) { fit(x.steps[i].text, F_MD, 204); char b[48]; snprintf(b, sizeof b, "Poi: %s, %d s", x.steps[i].brief, x.steps[i].sec); fit(b, F_SM, 236); }
  for (auto s : SU_TEXT) fit(s, F_MD, 204);
  for (auto s : {"Conosciamoci:\nascolto il cuore\na riposo", "Stavolta non ho\nsentito il battito", "Ancora vuoto.\nFacciamo il\nprimo respiro?"}) fit(s, F_MD, 204);
  for (auto s : {"Non trovo i sensori", "Mi sto regolando...", "Sposta un po' il dito", "Tieni fermo il dito", "SpO2: valore indicativo", "Il cuore si e' calmato", "Per ora basta cosi'", "Premi quando espiri", "Cosi' capisco quando\nil cuore si e' calmato", "Siediti con calma. Dura un\nminuto, dito sul sensore"}) fit(s, F_SM, 236);
  fit("Respira come sempre", F_MD, 236); fit("Il tuo battito e'", F_MD, 236); fit("Confermi? Tieni premuto", F_SM, 198); fit("calo medio", F_SM, 100);
  for (auto &p : std::vector<std::pair<const char *, const char *>>{{"Panico all'avvio", "Si'"}, {"Battito a riposo", "100"}, {"Promemoria", "ogni 3 h"}, {"Mascotte", "Pesce palla"}, {"Suoni", "Spento"}, {"Cancella i progressi", ""}, {"Azzera make it yours", ""}})
    if (textW(p.first, F_SM, 1) + textW(p.second, F_SM, 1) + 10 > 194) { printf("LARGA riga: %s\n", p.first); wide++; }
  CHK(wide == 0);
  // --- elenchi: alla fine dell'animazione lo schermo e' identico a un disegno diretto
  { popAt = 0; enterMain(); run(400); snap("x1_menu"); g_button = 0; run(120, 0); run(60, 1); snap("x2_menu_meta"); run(200); CHK(!liOn && mmSel == 1); auto a = grab(28, 229); listDraw(MAIN_LIST, mmSel, 0); CHK(a == grab(28, 229)); snap("x3_menu_fine");
    for (int i = 0; i < 5; i++) { run(40, 0); run(40, 1); } CHK(mmSel == 0); run(300); a = grab(28, 229); listDraw(MAIN_LIST, 0, 0); CHK(a == grab(28, 229)); }
  { enterStress(); run(400); for (int i = 0; i < 5; i++) press(); run(300); run(120, 0); run(70, 1); snap("x4_scorre"); run(300); CHK(stSel == 6 && stTop == 1); auto a = grab(37, 265); drawStress(); CHK(a == grab(37, 265));
    for (int i = 0; i < 5; i++) { run(40, 0); run(35, 1); } CHK(stSel == 0 && stTop == 0); run(300); a = grab(37, 265); drawStress(); CHK(a == grab(37, 265)); }
  { enterSettings(); run(400); for (int i = 0; i < SE_RESET; i++) { run(40, 0); run(40, 1); } CHK(seSel == SE_RESET); hold(); CHK(seConfirm == SE_RESET); run(300); snap("x5_confermi"); auto a = grab(34, 293); drawSettings(); CHK(a == grab(34, 293)); press(); CHK(seConfirm == -1);
    seSelect(SE_VOL); run(120, 0); run(20, 1); hold(); run(10); CHK(screen == SCR_SETTINGS && seSel == SE_THEME); }
  setTheme(true);
  // --- linea della pressione lunga
  enterMain(); run(400); run(500, 0); CHK(holdW > 80 && holdW < 200 && g_fb[10] == COL_ACCENT); snap("x6_tieni"); run(50, 1); CHK(holdW == 0 && g_fb[10] == COL_BG);
  // --- luce: ogni cambio di schermata torna al massimo; nel panico mai al buio
  { bool ok = true; for (auto f : {enterMain, enterStress, enterPulse, enterSettings, enterMascot, enterBright, enterUpdate, enterHistory}) { f(); ok &= g_duty[PIN_BACKLIGHT] < 100; run(260); ok &= g_duty[PIN_BACKLIGHT] == 1023; } CHK(ok); }
  { enterMain(); run(300); startMode(MODE_PANIC); run(400); CHK(screen == SCR_WAIT); int lo = 1023; fakeSensors(130, 96, 0.9f); const uint32_t t0 = g_millis; for (int i = 0; i < 300; i++) { run(1); lo = min(lo, g_duty[PIN_BACKLIGHT]); } CHK(screen == SCR_BREATH && lo == 1023 && g_millis - t0 == 300); snap("x7_panico");
    bleConnected = false; for (int k = 0; k < 4; k++) { press(60); } CHK(screen == SCR_HELP && g_duty[PIN_BACKLIGHT] == 1023); run(2100); press(); CHK(screen == SCR_BREATH && g_duty[PIN_BACKLIGHT] == 1023); run(300); snap("x8_ritorno"); endSession(false); bleConnected = true; }
  // --- preparazione: l'anello si svuota
  startSession(2, false, 0); run(1000); snap("x9_preparati"); run(1000); CHK(screen == SCR_BREATH); run(500); snap("x10_respiro"); run(3800); snap("x11_pausa"); endSession(false);
  // --- riepilogo: numeri che scorrono fino al valore giusto
  startSession(4, false, 0); run(READY_MS); run(100); startBpm = 118; lastBpm = 82; smoothBpm = 82; sessStart = g_millis - 60000; endSession(true); run(700); snap("x12_riepilogo_meta"); CHK(sumAt); run(800); CHK(!sumAt && sumShown == 82); snap("x13_riepilogo");
  adaptive = true; endReason = 2; startBpm = 100; lastBpm = 99; enterSummary(); run(1500); snap("x14_passo"); startBpm = lastBpm = 0; enterSummary(); run(400); snap("x15_senza");
  // --- progressi, guida, passi, luminosita'
  hlog = HistLog(); for (int i = 0; i < 14; i++) hlAdd(hlog, HistRec{4, 1, 120, (uint8_t)(i % 5 == 4 ? 122 : 90 + i), 100}); enterHistory(); run(200); snap("x16_barre_meta"); run(600); CHK(!hiAt); snap("x17_barre");
  enterSetup(SU_MASC); run(400); hold(); CHK(suStep == SU_THEME); { int lo = 1023; for (int i = 0; i < 300; i++) { run(1); lo = min(lo, g_duty[PIN_BACKLIGHT]); } CHK(lo == 1023); } snap("x18_guida"); hold(); hold(); run(50); hold(); run(400); snap("x19_guida_modo"); enterSetup(SU_HELP); run(400); snap("x20_aiuto"); enterSetup(SU_DONE); run(400); snap("x21_pronto");
  begin(7); run(5100); snap("x22_rilascia"); run(2300); snap("x23_rilascia2"); endSession(false);
  begin(8); run(500); snap("x24_scansione"); endSession(false);
  enterMascot(); run(400); press(); run(20); snap("x25_mascotte"); run(400); snap("x26_mascotte"); enterBright(); run(80); snap("x27_lum"); run(500); CHK(luShown == blPct);
  setTheme(false); enterSettings(); run(400); snap("x28_opzioni_chiaro"); fakeSensors(72, 97, 0.9f); begin(6); run(700); snap("x29_trova_chiaro"); endSession(false);
  printf("oob writes: %d, fails: %d\n", g_oob, fails); return fails + g_oob;
}
