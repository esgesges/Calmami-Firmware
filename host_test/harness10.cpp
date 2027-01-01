// Stile pixel (v5.8): opzione, salvataggio, app vecchie e nuove, occhi e bocca staccati, nessun quadretto fuori dai riquadri
#define PXTEST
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
static void appWrite(std::vector<uint8_t> v) { configChar->setValue(v.data(), v.size()); static ConfigCb cb; static_cast<BLECharacteristicCallbacks &>(cb).onWrite(configChar); run(5); }
int main() {
  int fails = 0; g_millis = 5000; uiSetup(); if (!bleStarted) bleInit(FW_VERSION); bootAutoPending = false; enterMain(); run(50);
  fit("Eccomi a quadretti!", F_SM, 212); fit("Eccomi, tutto curve!", F_SM, 212); fit("Stile", F_SM, 90);
  // --- opzione sul dispositivo
  CHK(!mcPix); enterSettings(); for (int i = 0; i < SE_STYLE; i++) press(); CHK(seSel == SE_STYLE); snap("p0_opzioni");
  hold(); CHK(screen == SCR_MASCOT && mascStyle); run(400); snap("p1_liscio"); { const uint8_t m = mascot; press(); CHK(mcPix && mascot == m); } run(600); snap("p2_pixel");
  CHK(prefs.getBool("pix", false)); hold(); CHK(screen == SCR_SETTINGS && seSel == SE_STYLE && configChar->last.size() == 5 && configChar->last[4] == 1); snap("p3_opzioni");
  mcPix = false; loadSettings(); CHK(mcPix);                                // dopo lo spegnimento resta
  { enterMascot(); const uint8_t m = mascot; press(); CHK(mascot == (m + 1) % MASCOT_N && mcPix); hold(); CHK(seSel == SE_MASC); }
  // --- app: vecchia (3 o 4 byte) non tocca lo stile, nuova (5 byte) si'; valori strani ignorati
  const uint8_t bl = blNearest(), id = MASCOT_ID[3];
  appWrite({bl, 1, 1}); CHK(mcPix); appWrite({bl, 1, 1, id}); CHK(mcPix && mascot == 3 && configChar->last.size() == 5 && configChar->last[4] == 1);
  appWrite({bl, 1, 1, id, 0}); CHK(!mcPix && !prefs.getBool("pix", true) && configChar->last[4] == 0); appWrite({bl, 1, 1, id, 7}); CHK(!mcPix); appWrite({bl, 1, 1, id, 1}); CHK(mcPix);
  enterStyle(); appWrite({bl, 1, 0, id, 0}); CHK(!mcPix && screen == SCR_MASCOT && mascStyle && !darkMode); appWrite({bl, 1, 1, id, 1}); CHK(mcPix && darkMode); enterMain();
  // --- tutte le schermate con i quadretti, scuro e chiaro
  for (int d = 0; d < 2; d++) { setTheme(!d); for (int m = 0; m < MASCOT_N; m++) { setMascot(m); enterMain(); run(150); if (!d) { char n[24]; snprintf(n, 24, "px%d", m); snap(n); } enterMascot(); run(150); begin(1); run(500); endSession(false); run(150); } }
  setTheme(true);
  // --- occhi e bocca: almeno un quadretto libero. Riquadri: niente fuori
  static uint16_t a[300 * 300]; struct { int w, h; float sc, cy; } V[] = {{88, 88, .70f, 44}, {100, 82, .70f, 41}, {110, 106, .86f, 53}, {110, 90, .76f, 45}, {110, 90, .72f, 45}, {100, 96, .78f, 48}, {86, 84, .72f, 42}, {200, 200, 1.32f, 92}};
  const float M[5] = {.1f, .42f, .6f, .95f, .45f}; int close = 0, out = 0;
  for (int m = 0; m < MASCOT_N; m++) for (int k = 0; k < 5; k++) for (int i = 0; i < 200; i++) {
    mascot = m; mcTalk = k == 4; mp = McPose(); memset(pxMask, 0, sizeof pxMask);
    const auto &v = V[i % 8]; const int ox = (300 - v.w) / 2, oy = (300 - v.h) / 2; for (auto &c : a) c = COL_BG;
    mascotDraw(a, 300, 300, ox + v.w * .5f, oy + v.cy, v.sc, (i % 9) / 8.f, M[k], i * 1.337f);
    for (int y = 0; y < 300; y++) for (int x = 0; x < 300; x++) if (a[y * 300 + x] != COL_BG && (x < ox || x >= ox + v.w || y < oy || y >= oy + v.h)) { if (!out++) printf("fuori: %s riquadro %d x %d y %d\n", MASCOT_NAME[m], i % 8, x - ox, y - oy); }
    for (int p = 0; p < PX * PX; p++) if (pxMask[p] == 1) for (int q = 0; q < PX * PX; q++) if (pxMask[q] == 2 && max(abs(p % PX - q % PX), abs(p / PX - q / PX)) < 2) close++;
  }
  CHK(close == 0); CHK(out == 0); CHK(fitErr == 0);
  printf("oob writes: %d, fails: %d\n", g_oob, fails); return fails || g_oob;
}
