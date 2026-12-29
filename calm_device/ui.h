#pragma once
// Interfaccia, sessioni, impostazioni e logica "make it yours". Display 240x320 verticale (ST7789).
#include <Arduino.h>
#include <SPI.h>
#include <Preferences.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>

#include "types.h"
#include "theme.h"
#include "hardware.h"
#include "sensors.h"
#include "techniques.h"
#include "adaptive.h"
#include "ble.h"
#include "bleota.h"
#include "mascot.h"

#ifndef FW_VERSION
#define FW_VERSION "4.4"
#endif

// ======================= Configurazione =======================
#define LED_CUES 1                                // LED blu/verdi seguono il respiro
constexpr uint8_t  TFT_ROTATION = 2;              // verticale ruotato di 180 gradi (0 se capovolto)
constexpr bool     TFT_INVERT = false;            // inversione colori del pannello: true se bianco/nero e tinte risultano al negativo
constexpr uint32_t TFT_SPI_HZ   = 40000000;       // se i pixel sono sporchi: 26000000 o 16000000
constexpr uint32_t COUNT_MAX_MS = 300000;         // durata di "Conta i respiri"
constexpr uint32_t AUTO_PANIC_MS = 3000;          // attesa prima dell'avvio automatico (attacco di panico)
constexpr uint32_t BTN_LONG_MS   = 800;

// ======================= Display e testo =======================
Adafruit_ST7789 tft(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);

constexpr int CV = 200;                           // canvas quadrato per anello e mascotte
constexpr int CV_X = 20;
int cvY = 52;                                     // posizione verticale del canvas (dipende dalla schermata)
GFXcanvas16 *canvas = nullptr;                    // 80 KB, rendering senza sfarfallio
constexpr int HEART_W = 56, HEART_H = 44, HEART_X = 92;
GFXcanvas16 *heartCv = nullptr;

const GFXfont *F_SM  = &FreeSans9pt7b;
const GFXfont *F_MD  = &FreeSans12pt7b;
const GFXfont *F_MDB = &FreeSansBold12pt7b;
const GFXfont *F_XL  = &FreeSansBold24pt7b;

// Testo centrato in verticale su cy. x = bordo sinistro, centro o destro secondo "al".
// Se clrW > 0 si pulisce prima un rettangolo clrW x clrH con clrCol.
void txtG(Adafruit_GFX &g, const char *s, int x, int cy, Al al, const GFXfont *f, uint8_t sz,
          uint16_t fg, int clrW, int clrH, uint16_t clrCol) {
  g.setFont(f); g.setTextSize(sz); g.setTextWrap(false);
  int16_t x1, y1; uint16_t w, h;
  g.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  int left = (al == AL_C) ? x - (int)w / 2 : (al == AL_R ? x - (int)w : x);
  if (clrW > 0) {
    int cl = (al == AL_C) ? x - clrW / 2 : (al == AL_R ? x - clrW : x);
    g.fillRect(cl, cy - clrH / 2, clrW, clrH, clrCol);
  }
  int base = f ? cy + (int)(f->yAdvance * sz * 0.30f) : cy - 4 * sz;
  g.setTextColor(fg);
  g.setCursor(left - x1, base);
  g.print(s);
}
void txt(const char *s, int x, int cy, Al al, const GFXfont *f, uint8_t sz, uint16_t fg, int clrW, int clrH) {
  txtG(tft, s, x, cy, al, f, sz, fg, clrW, clrH, COL_BG);
}
int textW(const char *s, const GFXfont *f, uint8_t sz) {
  tft.setFont(f); tft.setTextSize(sz);
  int16_t x1, y1; uint16_t w, h;
  tft.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  return (int)w;
}
void drawLines(const char *text, int cx, int cy, const GFXfont *f, uint16_t fg) {
  char buf[96]; strncpy(buf, text, sizeof(buf) - 1); buf[sizeof(buf) - 1] = 0;
  char *ln[6]; int n = 0;
  for (char *p = strtok(buf, "\n"); p && n < 6; p = strtok(nullptr, "\n")) ln[n++] = p;
  int lh = (f ? f->yAdvance : 8) + 4;
  for (int i = 0; i < n; i++)
    txt(ln[i], cx, cy + (int)((i - (n - 1) / 2.0f) * lh), AL_C, f, 1, fg, 0, 0);
}

// ======================= Colori =======================
uint16_t blend565(uint16_t fg, uint16_t bg, uint8_t alpha) {      // alpha 0..255 = peso di fg
  uint16_t fgR = ((fg >> 10) & 0x3E) + 1, fgG = ((fg >> 4) & 0x7E) + 1, fgB = ((fg << 1) & 0x3E) + 1;
  uint16_t bgR = ((bg >> 10) & 0x3E) + 1, bgG = ((bg >> 4) & 0x7E) + 1, bgB = ((bg << 1) & 0x3E) + 1;
  uint16_t r = ((fgR * alpha) + (bgR * (255 - alpha))) >> 9;
  uint16_t g = ((fgG * alpha) + (bgG * (255 - alpha))) >> 9;
  uint16_t b = ((fgB * alpha) + (bgB * (255 - alpha))) >> 9;
  return (r << 11) | (g << 5) | b;
}
uint16_t lerp565(uint16_t a, uint16_t b, uint8_t t) {
  int ar = (a >> 11) & 0x1F, ag = (a >> 5) & 0x3F, ab = a & 0x1F;
  int br = (b >> 11) & 0x1F, bg = (b >> 5) & 0x3F, bb = b & 0x1F;
  int r = ar + ((br - ar) * t) / 255, g = ag + ((bg - ag) * t) / 255, bl = ab + ((bb - ab) * t) / 255;
  return (r << 11) | (g << 5) | bl;
}
// Testo leggibile sopra un colore pieno: scuro o bianco secondo la luminanza
uint16_t onColor(uint16_t c) {
  int r = ((c >> 11) & 0x1F) * 255 / 31, g = ((c >> 5) & 0x3F) * 255 / 63, b = (c & 0x1F) * 255 / 31;
  return (r * 299 + g * 587 + b * 114) / 1000 > 140 ? RGB565(12, 16, 28) : RGB565(255, 255, 255);
}
uint16_t colorForBpm(int bpm) {
  if (bpm == 0)  return COL_MUTED;
  if (bpm < 100) return COL_OK;
  if (bpm < 120) return COL_WARN;
  return COL_ALERT;
}

// ======================= Look-up table per i renderer per-pixel =======================
uint16_t distLut[101][101];                       // distanza (1/16 px) dal centro del canvas

void initDistLut() {
  for (int iy = 1; iy <= 100; iy++)
    for (int ix = 1; ix <= 100; ix++) {
      float dx = ix - 0.5f, dy = iy - 0.5f;
      distLut[iy][ix] = (uint16_t)(sqrtf(dx * dx + dy * dy) * 16.0f + 0.5f);
    }
}
// Sfondo + anello di avanzamento sottile (antialias). Al centro si disegna poi la mascotte.
void renderRing(float prog, uint16_t ringCol) {
  uint16_t *buf = canvas ? canvas->getBuffer() : nullptr;
  if (!buf) return;
  const int RI = 1464, RO = 1528;                 // anello: 91,5 .. 95,5 px
  for (int y = 0; y < CV; y++) {
    const int iy = y >= 100 ? y - 99 : 100 - y;
    const uint16_t *row = distLut[iy];
    uint16_t *out = buf + y * CV;
    for (int x = 0; x < CV; x++) {
      const int d = row[x >= 100 ? x - 99 : 100 - x];
      if (d < RI - 8 || d > RO + 8) { out[x] = COL_BG; continue; }
      int e = d - RI, e2 = RO - d;
      if (e2 < e) e = e2;
      int cov = constrain(e + 8, 0, 16);
      float frac = atan2f(x - 99.5f, 99.5f - y) * 0.15915494f;
      if (frac < 0) frac += 1.0f;
      out[x] = blend565(frac <= prog ? ringCol : COL_TRACK, COL_BG, (uint8_t)((cov * 255) >> 4));
    }
  }
}

// Anello a 270 gradi (aperto in basso). frac 0..1 = parte piena.
void renderGauge(float frac, uint16_t col) {
  uint16_t *buf = canvas ? canvas->getBuffer() : nullptr;
  if (!buf) return;
  const int GI = 83 * 16, GO = 94 * 16;
  const float span = 270.0f, fillDeg = span * frac;
  for (int y = 0; y < CV; y++) {
    const int iy = y >= 100 ? y - 99 : 100 - y;
    const uint16_t *row = distLut[iy];
    uint16_t *out = buf + y * CV;
    for (int x = 0; x < CV; x++) {
      const int ix = x >= 100 ? x - 99 : 100 - x;
      const int d = row[ix];
      if (d < GI - 8 || d > GO + 8) { out[x] = COL_BG; continue; }
      int e = d - GI, e2 = GO - d;
      if (e2 < e) e = e2;
      int cov = e + 8;
      if (cov < 0) cov = 0;
      if (cov > 16) cov = 16;
      float deg = atan2f(x - 99.5f, 99.5f - y) * 57.29578f;
      if (deg < 0) deg += 360.0f;
      float pos = deg - 225.0f;
      if (pos < 0) pos += 360.0f;
      if (pos > span) { out[x] = COL_BG; continue; }
      out[x] = blend565(pos <= fillDeg ? col : COL_TRACK, COL_BG, (uint8_t)((cov * 255) >> 4));
    }
  }
  const float rm = 88.5f;
  auto cap = [&](float deg, uint16_t c) {
    float a = deg * 0.0174533f;
    canvas->fillCircle((int)lroundf(99.5f + rm * sinf(a)), (int)lroundf(99.5f - rm * cosf(a)), 5, c);
  };
  cap(225.0f, frac > 0 ? col : COL_TRACK);
  cap(135.0f, COL_TRACK);
  if (frac > 0) cap(225.0f + fillDeg, col);
}

bool canvasOk() { return canvas && canvas->getBuffer(); }
void pushCanvas() { if (canvasOk()) tft.drawRGBBitmap(CV_X, cvY, canvas->getBuffer(), CV, CV); }

// ======================= Mascotte sullo schermo =======================
uint32_t talkUntil = 0;                           // la bocca si muove fino a questo istante
inline float mascotTime() { return (millis() % 600000UL) / 1000.0f; }
inline float idleBreath() { return 0.5f - 0.5f * cosf(mascotTime() * 1.2566f); }      // respiro calmo, 5 s
void startTalk(const char *s) { talkUntil = millis() + 400 + 35 * strlen(s); }
bool talking() { return (int32_t)(talkUntil - millis()) > 0; }
// Mascotte al centro del canvas grande (dopo renderRing/renderGauge). grow 0..1 = entrata in scena
void mascotOnCanvas(float cy, float sc, float b, float mood) {
  if (!canvasOk()) return;
  mcTalk = talking();
  mascotDraw(canvas->getBuffer(), CV, CV, 100, cy, sc, b, mood, mascotTime());
}
// Mascotte piccola in un riquadro w x h: riusa la memoria del canvas, senza buffer in piu'
void mascotBox(int x, int y, int w, int h, float sc, float b, float mood) {
  if (!canvasOk()) return;
  uint16_t *buf = canvas->getBuffer();
  const uint16_t bg = COL_BG;
  for (int i = 0; i < w * h; i++) buf[i] = bg;
  mcTalk = talking();
  mascotDraw(buf, w, h, w * 0.5f, h * 0.5f, sc, b, mood, mascotTime());
  tft.drawRGBBitmap(x, y, buf, w, h);
}
bool mascotDue(uint32_t every) {                  // limita i fotogrammi delle animazioni di contorno
  static uint32_t last = 0;
  if (millis() - last < every) return false;
  last = millis(); return true;
}
// Fumetto con la punta a sinistra (la mascotte sta a sinistra)
void bubble(int x, int y, int w, int h, const char *s) {
  tft.fillRect(x - 8, y, w + 8, h, COL_BG);
  tft.fillRoundRect(x, y, w, h, 12, COL_CARD);
  tft.fillTriangle(x - 7, y + h / 2 + 6, x + 1, y + h / 2 - 6, x + 1, y + h / 2 + 6, COL_CARD);
  char buf[64]; strncpy(buf, s, sizeof(buf) - 1); buf[sizeof(buf) - 1] = 0;
  char *l2 = strchr(buf, '\n'); if (l2) *l2++ = 0;
  txt(buf, x + w / 2, y + h / 2 - (l2 ? 11 : 0), AL_C, F_SM, 1, COL_TEXT, 0, 0);
  if (l2) txt(l2, x + w / 2, y + h / 2 + 11, AL_C, F_SM, 1, COL_TEXT, 0, 0);
}
void say(int x, int y, int w, int h, const char *s) { bubble(x, y, w, h, s); startTalk(s); }

// ======================= Icone =======================
void drawHeartIcon(Adafruit_GFX &g, int cx, int cy, int r, uint16_t color) {
  g.fillCircle(cx - r, cy - r / 2, r, color);
  g.fillCircle(cx + r, cy - r / 2, r, color);
  g.fillTriangle(cx - 2 * r, cy - r / 4, cx + 2 * r, cy - r / 4, cx, cy + 2 * r, color);
}
void drawBolt(int x, int y, uint16_t c) {         // fulmine 8x13
  tft.fillTriangle(x + 6, y, x, y + 7, x + 4, y + 7, c);
  tft.fillTriangle(x + 4, y + 6, x + 8, y + 6, x + 2, y + 13, c);
}
void drawBattery(int x, int y, int pct, bool charging) {
  uint16_t c = charging ? COL_ACCENT : (pct <= 15 ? COL_ALERT : (pct <= 30 ? COL_WARN : COL_OK));
  tft.drawRoundRect(x, y, 24, 12, 3, COL_MUTED);
  tft.fillRect(x + 24, y + 3, 2, 6, COL_MUTED);
  tft.fillRect(x + 2, y + 2, 20, 8, COL_BG);
  int w = (20 * pct) / 100;
  if (w > 0) tft.fillRect(x + 2, y + 2, w, 8, c);
}

// ======================= Barra superiore =======================
// ..........  [fulmine] [%] [batteria] [Bluetooth]
int tbBat = -2; int8_t tbBle = -1, tbChg = -1;
void topBarReset() { tbBat = -2; tbBle = -1; tbChg = -1; }
// Simbolo Bluetooth, sbarrato se l'app non e' collegata
void drawBleIcon(int x, int y, bool on) {
  if (!canvasOk()) return;
  constexpr int W = 24, H = 26;
  uint16_t *buf = canvas->getBuffer();
  const uint16_t bg = COL_BG, c = on ? COL_ACCENT : COL_MUTED;
  for (int i = 0; i < W * H; i++) buf[i] = bg;
  mc = {buf, W, H, 1.0f, 0, 0}; mcClipY = 1e6f;
  const float cx = 12, t = 5, b = 21, w = 1.8f;
  mcL(cx, t, cx, b, w, c);
  mcL(cx, t, cx + 4.5f, t + 4, w, c); mcL(cx + 4.5f, t + 4, cx - 4.5f, b - 4, w, c);
  mcL(cx, b, cx + 4.5f, b - 4, w, c); mcL(cx + 4.5f, b - 4, cx - 4.5f, t + 4, w, c);
  if (!on) { mcL(4, 21, 20, 5, 5.0f, bg); mcL(4, 21, 20, 5, w, c); }
  tft.drawRGBBitmap(x, y, buf, W, H);
}
void topBarUpdate() {
  const int w = tft.width();
  const bool chg = inCarica || alimentatoUSB;
  int bat = batteriaOK ? (int)(batteriaPercento + 0.5f) : -1;
  if (bat != tbBat || (int8_t)chg != tbChg) {
    tft.fillRect(122, 2, 90, 26, COL_BG);
    if (bat >= 0) {
      char buf[12]; snprintf(buf, sizeof buf, "%d%%", bat);
      drawBattery(w - 52, 8, bat, inCarica);
      int tw = textW(buf, F_SM, 1);
      txt(buf, w - 58, 14, AL_R, F_SM, 1, COL_MUTED, 0, 0);
      if (chg) drawBolt(w - 58 - tw - 14, 7, inCarica ? COL_ACCENT : COL_MUTED);
    }
    tbBat = bat; tbChg = chg;
  }
  int8_t ble = bleConnected ? 1 : 0;
  if (ble != tbBle) {
    drawBleIcon(w - 25, 1, ble);
    tbBle = ble;
  }
}

// ======================= Pulsante =======================
bool btnHeld = false;
BtnEvent pollButton() {
  static bool down = false, longSent = false;
  static uint32_t t0 = 0, tRel = 0;
  bool pressed = digitalRead(PIN_BTN) == LOW;
  uint32_t now = millis();
  BtnEvent ev = BTN_NONE;
  if (pressed && !down) {
    if (now - tRel >= 30) { down = true; longSent = false; t0 = now; }
  } else if (pressed && down) {
    if (!longSent && now - t0 >= BTN_LONG_MS) { longSent = true; ev = BTN_LONG; }
  } else if (!pressed && down) {
    down = false; tRel = now;
    if (!longSent && now - t0 >= 30) ev = BTN_SHORT;
  }
  btnHeld = down;
  return ev;
}

// ======================= Impostazioni e cronologia =======================
Preferences prefs;
uint8_t blIdx = 4;                                // indice in BL_LEVELS
AdHistory hist;
AdRng rng(1);
void applyBrightness() { backlightSetLevel((float)BL_LEVELS[blIdx]); }
void loadSettings() {
  prefs.begin("calm", false);
  blIdx = prefs.getUChar("bli", 4); if (blIdx >= BL_N) blIdx = BL_N - 1;
  buzVol = prefs.getUChar("vol", 2); if (buzVol >= BUZ_N) buzVol = 2;
  setTheme(prefs.getBool("dark", true));
  mascot = prefs.getUChar("masc", 0); if (mascot >= MASCOT_N) mascot = 0;
  size_t len = prefs.getBytesLength("ad");
  if (len == sizeof(AdHistory)) {
    uint8_t tmp[sizeof(AdHistory)];
    prefs.getBytes("ad", tmp, sizeof tmp);
    if (!adLoad(hist, tmp, sizeof tmp)) hist = AdHistory();
  }
  rng = AdRng(esp_random() | 1);
}
void saveHistory() { prefs.putBytes("ad", &hist, sizeof hist); }
void publishConfig() { bleSetConfig(blIdx, buzVol, darkMode ? 1 : 0, mascot); }

// ======================= Stato schermate =======================
Screen screen = SCR_MAIN;
void enterMain(); void enterStress(); void enterPulse(); void enterSettings(); void enterSummary();
void enterUpdate(); void enterMascot(); void startMode(uint8_t m); void startSession(uint8_t id, bool adapt, uint8_t ctx);
void endSession(bool completed);

uint8_t  tech = 0;
uint32_t sessStart = 0, sessDur = 0;
int      startBpm = 0, lastBpm = 0;
bool     adaptive = false; uint8_t adCtx = 0; float paceF = 1.0f;
float    smoothBpm = 0; uint32_t startT0 = 0, belowSince = 0; float startAcc = 0; int startN = 0;
uint8_t  endReason = 0;                           // 0 passi finiti, 1 obiettivo raggiunto, 2 tempo massimo, 3 fermata
bool     bootAutoPending = true;                  // avvio automatico "panico": una sola volta per accensione
uint32_t autoStartAt = 0;
// Emergenza: 4 pressioni ravvicinate durante l'esercizio "attacco di panico" avvisano il telefono
constexpr uint8_t  EMG_PRESSES = 4;
constexpr uint32_t EMG_WINDOW_MS = 4000;          // massimo intervallo tra due pressioni consecutive
uint8_t  emgCount = 0; uint32_t emgLast = 0;
bool     emergencyActive = false, emergencySent = false; uint32_t emgRetryAt = 0;
float    spo2Acc = 0; int spo2N = 0;               // SpO2 media della sessione
bool     themePending = false, themeWant = true;   // tema chiesto dall'app durante una sessione

// ======================= Menu principale =======================
constexpr int MM_N = 5, MM_Y0 = 32, MM_STEP = 40, MM_H = 36;
constexpr int MB_X = 100, MB_Y = 236, MB_W = 134, MB_H = 56;     // fumetto; la mascotte sta a sinistra
uint32_t mmSayAt = 0, mmIdleAt = 0; uint8_t mmSayN = 0;
const char *MODE_NAME[4] = {"Attacco di panico", "Attacco d'ansia", "Stress", "Battito"};
int mmSel = 0; int mmShownSec = -1; int mmBarW = -1;

void drawMainRow(int i) {
  const bool sel = (i == mmSel);
  if (i < 4) {
    const int y = MM_Y0 + i * MM_STEP;
    tft.fillRect(0, y - 2, 240, MM_STEP, COL_BG);
    const uint16_t mc = modeColor(i);
    const uint16_t bg = sel ? mc : COL_CARD, fg = sel ? onColor(mc) : COL_TEXT;
    tft.fillRoundRect(10, y, 220, MM_H, 12, bg);
    tft.fillCircle(32, y + MM_H / 2, 10, sel ? onColor(mc) : mc);
    tft.fillCircle(32, y + MM_H / 2, 4, sel ? mc : COL_CARD);
    txt(MODE_NAME[i], 54, y + MM_H / 2, AL_L, F_SM, 1, fg, 0, 0);
  } else {
    const int y = MM_Y0 + 4 * MM_STEP;
    tft.fillRect(0, y - 2, 240, 30, COL_BG);
    tft.fillRoundRect(10, y, 220, 26, 13, sel ? COL_ACCENT : COL_CARD);
    txt("Impostazioni", 120, y + 13, AL_C, F_SM, 1, sel ? onColor(COL_ACCENT) : COL_MUTED, 0, 0);
  }
}
void mainSay(const char *s, uint32_t holdMs) { say(MB_X, MB_Y, MB_W, MB_H, s); mmSayAt = millis() + holdMs; }
void drawMainFooter() {
  tft.fillRect(MB_X - 8, 294, 148, 26, COL_BG);
  mmBarW = -1; mmShownSec = -1; mmSayN = 0; mmIdleAt = millis();
  if (!bootAutoPending) mainSay("Premi: avanti\nTieni: OK", 7000);
}
void mainCountdownTick() {
  if (!bootAutoPending || screen != SCR_MAIN) return;
  long left = (int32_t)(autoStartAt - millis());
  if (left <= 0) { bootAutoPending = false; startMode(MODE_PANIC); return; }
  int sec = (int)((left + 999) / 1000);
  if (sec != mmShownSec) {
    if (mmShownSec != -1) buzzCount();
    mmShownSec = sec;
    char b[40]; snprintf(b, sizeof b, "Panico tra %d s\nPremi: annulla", sec);
    bubble(MB_X, MB_Y, MB_W, MB_H, b);
  }
  int w = (int)((long)MB_W * left / AUTO_PANIC_MS);
  if (w != mmBarW) {
    tft.fillRoundRect(MB_X, 300, MB_W, 4, 2, COL_TRACK);
    if (w >= 4) tft.fillRoundRect(MB_X, 300, w, 4, 2, COL_ALERT);
    mmBarW = w;
  }
}
// Mascotte nel menu: respira, parla ogni tanto e dopo un minuto senza tasti si addormenta
void mainMascotTick() {
  if (screen != SCR_MAIN) return;
  const uint32_t now = millis();
  const bool sleepy = !bootAutoPending && now - mmIdleAt > 60000;
  if (!bootAutoPending && (int32_t)(now - mmSayAt) >= 0) {
    static bool wasSleepy = false;
    if (sleepy) { if (!wasSleepy) mainSay("Zzz...", 0); mmSayAt = now + 60000; talkUntil = now; }
    else if (batteriaOK && batteriaPercento <= 15 && !inCarica && !alimentatoUSB && mmSayN % 2 == 0) mainSay("Ho bisogno di\nuna ricarica", 9000);
    else if (mmSayN % 3 == 2) mainSay("Premi: avanti\nTieni: OK", 7000);
    else mainSay(MASCOT_SAY[mascot][(now / 1000 + mmSayN) % 3], 9000);
    wasSleepy = sleepy; mmSayN++;
  }
  if (mascotDue(60)) mascotBox(2, 230, 88, 88, 0.74f, idleBreath(), sleepy ? 0.0f : 0.45f);
}
void enterMain() {
  if (themePending) { setTheme(themeWant); themePending = false; }
  screen = SCR_MAIN; mmSel = 0;
  ledsOff();
  tft.fillScreen(COL_BG); topBarReset();
  for (int i = 0; i < MM_N; i++) drawMainRow(i);
  drawMainFooter();
  if (bootAutoPending) autoStartAt = millis() + AUTO_PANIC_MS;
}
void cancelAutoStart() {
  if (!bootAutoPending) return;
  bootAutoPending = false;
  if (screen == SCR_MAIN) drawMainFooter();
}
void mainInput(BtnEvent b) {
  if (b == BTN_NONE) { mainCountdownTick(); mainMascotTick(); return; }
  const bool wasAuto = bootAutoPending;
  cancelAutoStart();
  if (b == BTN_SHORT) {
    buzzClick();
    int old = mmSel; mmSel = (mmSel + 1) % MM_N;
    drawMainRow(old); drawMainRow(mmSel);
    mmIdleAt = millis(); mainSay(SAY_MENU[mmSel], 4000); mmSayN = 2;            // poi ricorda i comandi
  } else {
    (void)wasAuto;
    buzzSelect();
    if (mmSel < 4) startMode(mmSel); else enterSettings();
  }
}

// ======================= Stress: scelta esercizio =======================
constexpr int ST_N = 11, ST_VIS = 6, ST_Y0 = 40, ST_STEP = 38;
int stSel = 0, stTop = 0;
void drawStressRow(int r) {
  int idx = stTop + r, y = ST_Y0 + r * ST_STEP;
  tft.fillRect(0, y - 3, 230, ST_STEP, COL_BG);
  if (idx >= ST_N) return;
  bool sel = (idx == stSel);
  uint16_t tc = idx < 10 ? techColor(idx + 1) : COL_ACCENT;
  tft.fillRoundRect(10, y, 212, 32, 10, sel ? tc : COL_CARD);
  tft.fillCircle(30, y + 16, 11, sel ? onColor(tc) : tc);
  char num[12];
  if (idx < 10) snprintf(num, sizeof num, "%d", idx + 1); else strcpy(num, "<");
  txt(num, 30, y + 16, AL_C, F_SM, 1, sel ? tc : onColor(tc), 0, 0);
  txt(idx < 10 ? NAMES[idx] : "Indietro", 50, y + 16, AL_L, F_SM, 1, sel ? onColor(tc) : COL_TEXT, 0, 0);
}
void drawStressScroll() {
  const int ty = ST_Y0, th = ST_VIS * ST_STEP - 6;
  tft.fillRect(230, ty - 3, 10, th + 6, COL_BG);
  tft.fillRoundRect(233, ty, 3, th, 1, COL_TRACK);
  int thumb = th * ST_VIS / ST_N;
  int off = (th - thumb) * stTop / (ST_N - ST_VIS);
  tft.fillRoundRect(233, ty + off, 3, thumb, 1, COL_ACCENT);
}
void drawStress() { for (int r = 0; r < ST_VIS; r++) drawStressRow(r); drawStressScroll(); }
void enterStress() {
  screen = SCR_STRESS; stSel = 0; stTop = 0;
  tft.fillScreen(COL_BG); topBarReset();
  txt("Stress", 14, 16, AL_L, F_MDB, 1, COL_VIOLET, 0, 0);
  txt("Premi: avanti  Tieni: OK", 120, 306, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  drawStress();
}
void stressInput(BtnEvent b) {
  if (b == BTN_SHORT) {
    buzzClick();
    stSel = (stSel + 1) % ST_N;
    if (stSel < stTop) stTop = stSel;
    if (stSel >= stTop + ST_VIS) stTop = stSel - ST_VIS + 1;
    drawStress();
  } else if (b == BTN_LONG) {
    buzzSelect();
    if (stSel == ST_N - 1) enterMain(); else startSession(stSel + 1, false, 0);
  }
}

// ======================= Battito: misura live =======================
int   shownBpm = -1, shownSpo2 = -2, shownBars = -1;
float gaugeFrac = 0, renderedFrac = -1;
int   lastHeartR = -1; uint16_t lastHeartC = 0;
const char *shownStatus = nullptr; uint32_t pulseEnter = 0; int shownLeds = -1;

const char *pulseStatus() {
  if (!s1.ok && !s2.ok) return "Errore sensore";
  if (!anyFinger())     return "Appoggia il dito";
  if (combinedBpm())    return "";
  PPGStato st = PPG_ATTESA;
  if (sensorUsable(s1) && s1.misuraPronta) st = s1.stato;
  else if (sensorUsable(s2) && s2.misuraPronta) st = s2.stato;
  switch (st) {
    case PPG_SATURO:    return "Segnale saturo";
    case PPG_DEBOLE:    return "Segnale debole";
    case PPG_INSTABILE: return "Stai fermo...";
    default:            return "Ti ascolto...";
  }
}
void drawPill(const char *s, uint16_t col) {
  tft.fillRect(0, 290, 240, 28, COL_BG);
  if (!s[0]) return;
  int w = textW(s, F_SM, 1) + 28;
  tft.fillRoundRect(120 - w / 2, 292, w, 24, 12, COL_CARD);
  txt(s, 120, 304, AL_C, F_SM, 1, col, 0, 0);
}
void drawPulseCards() {
  const int y = 238, h = 48;
  tft.fillRoundRect(9, y, 108, h, 14, COL_CARD);
  tft.fillRoundRect(123, y, 108, h, 14, COL_CARD);
  txt("SpO2", 63, y + 12, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  txt("Segnale", 177, y + 12, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  shownSpo2 = -2; shownBars = -1;
}
void updatePulseCards() {
  const int y = 238;
  int sp = combinedSpo2();
  if (sp != shownSpo2) {
    char b[8]; if (sp) snprintf(b, sizeof b, "%d%%", sp); else strcpy(b, "--");
    uint16_t c = !sp ? COL_MUTED : (sp >= 95 ? COL_OK : (sp >= 90 ? COL_WARN : COL_ALERT));
    txtG(tft, b, 63, y + 33, AL_C, F_MDB, 1, c, 96, 22, COL_CARD);
    shownSpo2 = sp;
  }
  int bars = signalBars();
  if (bars != shownBars) {
    tft.fillRect(147, y + 24, 60, 20, COL_CARD);
    for (int i = 0; i < 3; i++) {
      int bh = 6 + i * 5, bx = 153 + i * 17;
      uint16_t c = (i < bars) ? (bars == 1 ? COL_WARN : COL_OK) : COL_TRACK;
      tft.fillRoundRect(bx, y + 42 - bh, 12, bh, 3, c);
    }
    shownBars = bars;
  }
}
void enterPulse() {
  screen = SCR_PULSE; cvY = 34; pulseEnter = millis();
  ledsOff();
  tft.fillScreen(COL_BG); topBarReset();
  txt("Battito", 14, 15, AL_L, F_SM, 1, COL_OK, 0, 0);
  drawPulseCards();
  shownBpm = -1; renderedFrac = -1.0f; gaugeFrac = 0; shownStatus = nullptr; lastHeartR = -1; shownLeds = -1;
}
void heartFrame(int bpm, uint32_t now) {
  static uint32_t lastH = 0;
  if (now - lastH < 40) return;
  lastH = now;
  float s = 1.0f;
  if (bpm) {
    float period = 60000.0f / bpm;
    float ph = (float)(now % (uint32_t)period) / period;
    float k = 0;
    if (ph < 0.14f) k = sinf(ph / 0.14f * 3.14159f);
    else if (ph > 0.24f && ph < 0.36f) k = 0.45f * sinf((ph - 0.24f) / 0.12f * 3.14159f);
    s = 1.0f + 0.20f * k;
  }
  int r = (int)(7.0f * s + 0.5f);
  uint16_t c = colorForBpm(bpm);
  if (r == lastHeartR && c == lastHeartC) return;
  lastHeartR = r; lastHeartC = c;
  if (!heartCv || !heartCv->getBuffer()) return;
  heartCv->fillScreen(COL_BG);
  drawHeartIcon(*heartCv, HEART_W / 2, 18, r, c);
  tft.drawRGBBitmap(HEART_X, cvY + 38, heartCv->getBuffer(), HEART_W, HEART_H);
}
void pulseTick(BtnEvent b) {
  if (b == BTN_LONG) { buzzSelect(); enterMain(); return; }
  static uint32_t last = 0, lastStatus = 0;
  uint32_t now = millis();
  if (now - last < 33) return;
  last = now;
  int bpm = combinedBpm();
  float target = bpm ? constrain((bpm - 40) / 140.0f, 0.0f, 1.0f) : 0.0f;
  if (fabsf(target - gaugeFrac) > 0.004f) gaugeFrac += (target - gaugeFrac) * 0.25f; else gaugeFrac = target;
  if (!bpm) {                                      // attesa della misura: la mascotte tiene compagnia
    if (canvasOk() && mascotDue(50)) {
      renderGauge(0, COL_TRACK);
      const bool err = !s1.ok && !s2.ok;
      mascotOnCanvas(98, 1.12f, idleBreath(), err ? 0.8f : 0.45f);
      pushCanvas();
    }
    shownBpm = -1; gaugeFrac = 0;
  } else if (bpm != shownBpm || fabsf(gaugeFrac - renderedFrac) > 0.0005f) {
    uint16_t c = colorForBpm(bpm);
    if (canvasOk()) {
      renderGauge(gaugeFrac, c);
      char buf[8];
      if (bpm) snprintf(buf, sizeof buf, "%d", bpm); else strcpy(buf, "--");
      txtG(*canvas, buf, 100, 106, AL_C, F_XL, 1, bpm ? COL_TEXT : COL_MUTED, 0, 0, COL_BG);
      txtG(*canvas, "BPM", 100, 142, AL_C, F_SM, 1, COL_MUTED, 0, 0, COL_BG);
      pushCanvas();
    }
    shownBpm = bpm; renderedFrac = gaugeFrac; lastHeartR = -1;
  }
  if (bpm) heartFrame(bpm, now);
  updatePulseCards();
  // LED verdi = zona: meno di 100 BPM entrambi accesi, 100-119 uno solo, oltre o senza misura spenti
  int leds = !bpm ? 0 : (bpm < 100 ? 2 : (bpm < 120 ? 1 : 0));
  if (leds != shownLeds) {
    ledWriteFloat(PIN_LED_G1, leds >= 1 ? 0.8f : 0); ledWriteFloat(PIN_LED_G2, leds >= 2 ? 0.8f : 0);
    shownLeds = leds;
  }
  if (now - lastStatus >= 250) {
    lastStatus = now;
    const char *st = pulseStatus();
    uint16_t col = COL_MUTED;
    if (now - pulseEnter < 4000) { st = "Tieni premuto: esci"; col = COL_ACCENT; }
    else if (!st[0]) st = "SpO2 indicativa";
    if (!shownStatus || strcmp(st, shownStatus) != 0) { startTalk(st); drawPill(st, col); shownStatus = st; }
  }
}

// ======================= Impostazioni =======================
constexpr int SE_N = 7, SE_Y0 = 36, SE_STEP = 37;
int seSel = 0; bool seConfirmReset = false;
const char *VOL_NAME[BUZ_N] = {"Spento", "Basso", "Medio", "Alto"};
void drawSettingsRow(int i) {
  const int y = SE_Y0 + i * SE_STEP;
  tft.fillRect(0, y - 2, 240, SE_STEP, COL_BG);
  const bool sel = (i == seSel);
  tft.fillRoundRect(10, y, 220, 32, 11, sel ? COL_ACCENT : COL_CARD);
  const uint16_t fg = sel ? onColor(COL_ACCENT) : COL_TEXT, fg2 = sel ? onColor(COL_ACCENT) : COL_ACCENT;
  char v[16] = "";
  const char *label = "";
  switch (i) {
    case 0: label = "Luminosita'"; snprintf(v, sizeof v, "%d%%", BL_LEVELS[blIdx]); break;
    case 1: label = "Volume buzzer"; snprintf(v, sizeof v, "%s", VOL_NAME[buzVol]); break;
    case 2: label = "Tema"; snprintf(v, sizeof v, "%s", darkMode ? "Scuro" : "Chiaro"); break;
    case 3: label = "Mascotte"; snprintf(v, sizeof v, "%s", MASCOT_NAME[mascot]); break;
    case 4: label = "Aggiorna firmware"; break;
    case 5: label = seConfirmReset ? "Confermi? Tieni" : "Azzera make it yours"; break;
    default: label = "Indietro"; break;
  }
  txt(label, 24, y + 16, AL_L, F_SM, 1, fg, 0, 0);
  if (v[0]) txt(v, 216, y + 16, AL_R, F_SM, 1, fg2, 0, 0);
}
void drawSettings() { for (int i = 0; i < SE_N; i++) drawSettingsRow(i); }
void enterSettings() {
  screen = SCR_SETTINGS; seSel = 0; seConfirmReset = false;
  tft.fillScreen(COL_BG); topBarReset();
  txt("Opzioni", 14, 16, AL_L, F_MDB, 1, COL_TEXT, 0, 0);
  txt("Premi: avanti  Tieni: OK", 120, 308, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  drawSettings();
}
void settingsInput(BtnEvent b) {
  if (b == BTN_SHORT) {
    buzzClick();
    int old = seSel; seSel = (seSel + 1) % SE_N;
    if (old == 5 && seConfirmReset) seConfirmReset = false;
    drawSettingsRow(old); drawSettingsRow(seSel);
  } else if (b == BTN_LONG) {
    switch (seSel) {
      case 0: blIdx = (blIdx + 1) % BL_N; applyBrightness(); prefs.putUChar("bli", blIdx); buzzSelect(); publishConfig(); break;
      case 1: buzVol = (buzVol + 1) % BUZ_N; prefs.putUChar("vol", buzVol); buzzSelect(); publishConfig(); break;
      case 2: setTheme(!darkMode); prefs.putBool("dark", darkMode); buzzSelect(); publishConfig();
              enterSettings(); seSel = 2; drawSettings(); return;
      case 3: buzzSelect(); enterMascot(); return;
      case 4: buzzSelect(); enterUpdate(); return;
      case 5:
        if (!seConfirmReset) { seConfirmReset = true; buzzClick(); }
        else { hist = AdHistory(); saveHistory(); seConfirmReset = false; buzzEnd(); }
        break;
      default: buzzSelect(); enterMain(); return;
    }
    drawSettingsRow(seSel);
  }
}

// ======================= Scelta della mascotte =======================
void drawMascotName() {
  txt(MASCOT_NAME[mascot], 120, 48, AL_C, F_MDB, 1, COL_TEXT, 240, 24);
  tft.fillRect(0, 262, 240, 30, COL_BG);
  tft.fillRoundRect(8, 262, 224, 28, 14, COL_CARD);
  char b[32]; snprintf(b, sizeof b, "Ciao, sono %s!", MASCOT_NAME[mascot]);
  txt(b, 120, 276, AL_C, F_SM, 1, COL_TEXT, 0, 0);
  startTalk(b);
}
void enterMascot() {
  screen = SCR_MASCOT; cvY = 60;
  tft.fillScreen(COL_BG); topBarReset();
  txt("Mascotte", 14, 15, AL_L, F_SM, 1, COL_ACCENT, 0, 0);
  txt("Premi: cambia  Tieni: OK", 120, 308, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  drawMascotName();
}
void setMascot(uint8_t m) { mascot = m % MASCOT_N; prefs.putUChar("masc", mascot); }
void mascotTick(BtnEvent b) {
  if (b == BTN_LONG) { buzzSelect(); publishConfig(); enterSettings(); seSel = 3; drawSettings(); return; }
  if (b == BTN_SHORT) { buzzClick(); setMascot(mascot + 1); drawMascotName(); }
  if (canvasOk() && mascotDue(40)) {
    renderRing((mascot + 1) / (float)MASCOT_N, COL_ACCENT);
    mascotOnCanvas(100, 1.35f, idleBreath(), 0.45f);
    pushCanvas();
  }
}

// ======================= Sessione: respiro con la mascotte =======================
const BreathTech *bt = nullptr;
uint8_t phaseIdx, cycleIdx; uint32_t phaseStart, cycleMs;
const Phase *shownPh;

inline uint32_t phMs(int i) { return (uint32_t)(bt->ph[i].ms * paceF + 0.5f); }
// Battito in primo piano negli esercizi: cuore che pulsa + numero grande (y 28..72).
// Colore neutro anche se alto: un numero rosso agiterebbe chi sta gia' male.
int bsBpm = -2, bsHeart = -1; bool bsFinger = false;
void bpmStripReset() { bsBpm = -2; bsHeart = -1; }
void bpmStrip() {
  const int b = combinedBpm(); const bool f = anyFinger();
  if (b != bsBpm || (!b && f != bsFinger)) {
    if (!b || bsBpm <= 0) { tft.fillRect(0, 28, 240, 44, COL_BG); bsHeart = -1; }
    if (b) {
      char t[8]; snprintf(t, sizeof t, "%d", b);
      const int tw = textW(t, F_XL, 1);
      tft.fillRect(84, 28, 156, 44, COL_BG);
      txt(t, 88, 50, AL_L, F_XL, 1, COL_TEXT, 0, 0);
      txt("BPM", 88 + tw + 10, 58, AL_L, F_SM, 1, COL_MUTED, 0, 0);
    } else txt(f ? "Ascolto il battito..." : "Appoggia il dito", 132, 50, AL_C, F_SM, 1, COL_MUTED, 0, 0);
    bsBpm = b; bsFinger = f;
  }
  int r = 7;
  if (b) {
    const uint32_t per = 60000UL / b; const float ph = (float)(millis() % per) / per;
    if (ph < 0.18f) r = 7 + (int)(2.4f * sinf(ph / 0.18f * 3.14159f) + 0.5f);
  }
  if (r != bsHeart && heartCv && heartCv->getBuffer()) {
    heartCv->fillScreen(COL_BG);
    drawHeartIcon(*heartCv, HEART_W / 2, 20, r, b ? techColor(tech) : COL_CARD_HI);
    tft.drawRGBBitmap(b ? 28 : 6, 28, heartCv->getBuffer(), HEART_W, HEART_H);
    bsHeart = r;
  }
}
// Riga in basso: si alternano comando, nome della tecnica e frasi della mascotte
uint32_t brSayAt = 0; uint8_t brSayN = 0;
void footLine(const char *t, uint16_t c) { if (!emergencyActive) txt(t, 120, 309, AL_C, F_SM, 1, c, 240, 18); }
// Agitazione mostrata negli esercizi: mai oltre 0.6, per non mettere davanti a chi sta male una faccia spaventata
inline float sessionMood(float prog) { return 0.6f * (1.0f - constrain(prog * 1.25f, 0.0f, 1.0f)); }

void enterBreath() {
  screen = SCR_BREATH; cvY = 72;
  bt = &BREATH[tech - 1];
  phaseIdx = 0; cycleIdx = 0; phaseStart = millis(); shownPh = nullptr;
  cycleMs = 0;
  for (int i = 0; i < bt->n; i++) cycleMs += phMs(i);
  tft.fillScreen(COL_BG); topBarReset();
  bpmStripReset(); brSayAt = millis() + 6000; brSayN = 0;
  footLine("Tieni premuto per fermare", COL_MUTED);
}

float adaptiveProgress() {              // 0..1: avvicinamento al BPM obiettivo (o al tempo massimo)
  const float el = (millis() - sessStart) / 1000.0f;
  if (startBpm > 0 && smoothBpm > 0) {
    float tg = adTargetBpm((float)startBpm);
    if (startBpm <= tg + 1) return 1.0f;
    return constrain(((float)startBpm - smoothBpm) / ((float)startBpm - tg), 0.0f, 1.0f);
  }
  return constrain(el / adFallbackSeconds(adCtx), 0.0f, 1.0f);
}
// Fine sessione adattiva (controllato a fine ciclo): obiettivo raggiunto e mantenuto 20 s, oppure tempo massimo
bool adaptiveShouldEnd() {
  const float el = (millis() - sessStart) / 1000.0f;
  if (el >= adMaxSeconds(adCtx)) { endReason = 2; return true; }
  if (startBpm <= 0) { if (el >= adFallbackSeconds(adCtx)) { endReason = 2; return true; } return false; }
  if (el >= 90 && belowSince && millis() - belowSince >= 20000) { endReason = 1; return true; }
  return false;
}

void tickBreath() {
  uint32_t now = millis();
  const Phase &p = bt->ph[phaseIdx];
  const uint32_t pms = phMs(phaseIdx);
  uint32_t el = now - phaseStart;
  if (el >= pms) {
    phaseStart += pms;
    if (++phaseIdx >= bt->n) {
      phaseIdx = 0; cycleIdx++;
      if (millis() >= brSayAt) {                     // parla solo tra un ciclo e l'altro
        brSayAt = millis() + 9000;
        const uint8_t k = brSayN++;
        if (k == 0)          footLine(bt->name, techColor(tech));
        else if (k % 3 == 0) footLine("Tieni premuto per fermare", COL_MUTED);
        else                 footLine(SAY_BREATH[(k + tech) % SAY_BREATH_N], COL_TEXT);
      }
      if (adaptive) { if (adaptiveShouldEnd()) { endSession(true); return; } }
      else if (cycleIdx >= bt->cycles) { endReason = 0; endSession(true); return; }
    }
    buzzPhase();
    return;
  }
  static uint32_t lastFrame = 0;
  if (now - lastFrame < 33) return;
  lastFrame = now;
  float t = (float)el / pms;
  float e = t * t * (3.0f - 2.0f * t);
  float scale = p.from + (p.to - p.from) * e;
  float prog;
  if (adaptive) prog = adaptiveProgress();
  else {
    uint32_t before = 0;
    for (int i = 0; i < phaseIdx; i++) before += phMs(i);
    prog = ((float)cycleIdx * cycleMs + before + el) / ((float)bt->cycles * cycleMs);
  }
  if (canvasOk()) {
    renderRing(prog, techColor(tech));
    mcTalk = false;
    mascotDraw(canvas->getBuffer(), CV, CV, 100, 92, 1.32f, scale, sessionMood(prog), mascotTime());
    int sec = (pms - el + 999) / 1000;
    char buf[12]; snprintf(buf, sizeof buf, "%d", sec);
    txtG(*canvas, buf, 100, 177, AL_C, F_MDB, 1, COL_TEXT, 0, 0, COL_BG);
    pushCanvas();
  }
#if LED_CUES
  ledBlue(scale);                                                    // blu = respiro che sale
  ledGreen(p.to < p.from ? (1.0f - scale) * 0.8f : 0.0f);            // verdi = espirazione
#endif
  if (&p != shownPh) {
    tft.fillRect(0, 270, 240, 29, COL_BG);        // comprende le code di p e g
    txt(p.label, 120, 283, AL_C, F_MD, 1, COL_TEXT, 0, 0);
    shownPh = &p;
  }
}

// ======================= Emergenza =======================
void drawEmergencyBanner() {
  const uint16_t c = emergencySent ? COL_ALERT : COL_WARN;
  tft.fillRect(0, 299, 240, 21, COL_BG);
  tft.fillRoundRect(14, 299, 212, 20, 10, c);
  txt(emergencySent ? "EMERGENZA inviata" : "Telefono scollegato!", 120, 309, AL_C, F_SM, 1, onColor(c), 0, 0);
}
void triggerEmergency() {
  emergencyActive = true;
  const uint8_t p[1] = {0x02};
  emergencySent = bleSendEvent(p, 1);
  emgRetryAt = millis() + 1000;
  buzzEmergency();
  drawEmergencyBanner();
}
// 4 pressioni a meno di 4 s l'una dall'altra, solo nell'esercizio "attacco di panico"
void emergencyPress() {
  const uint32_t now = millis();
  if (emgCount && now - emgLast > EMG_WINDOW_MS) emgCount = 0;
  emgLast = now; emgCount++;
  if (emgCount >= EMG_PRESSES && !emergencyActive) triggerEmergency();
}
void emergencyTick() {                               // se il telefono non c'era, riprova ogni secondo
  if (!emergencyActive || emergencySent || (int32_t)(millis() - emgRetryAt) < 0) return;
  emgRetryAt = millis() + 1000;
  const uint8_t p[1] = {0x02};
  if (bleSendEvent(p, 1)) { emergencySent = true; drawEmergencyBanner(); }
}

// ======================= Sessione: passi guidati =======================
const PromptTech *pr = nullptr;
uint8_t stepIdx; uint32_t stepStart; int lastW;
void drawDots() {
  int n = pr->n, gap = n > 9 ? 13 : 16;
  int x0 = 120 - (n - 1) * gap / 2;
  const uint16_t ac = techColor(tech);
  tft.fillRect(0, 73, 240, 16, COL_BG);
  for (int i = 0; i < n; i++) {
    int x = x0 + i * gap;
    if (i < stepIdx)       tft.fillCircle(x, 81, 3, ac);
    else if (i == stepIdx) tft.fillCircle(x, 81, 5, COL_TEXT);
    else                   tft.fillCircle(x, 81, 3, COL_TRACK);
  }
}
void showStep() {
  const Step &s = pr->steps[stepIdx];
  drawDots();
  tft.fillRect(0, 90, 240, 116, COL_BG);           // fumetto: il passo lo dice la mascotte
  tft.fillRoundRect(14, 92, 212, 104, 16, COL_CARD);
  tft.fillTriangle(110, 195, 130, 195, 120, 206, COL_CARD);
  drawLines(s.text, 120, 144, F_MD, COL_TEXT);
  startTalk(s.text);
  tft.fillRect(30, 292, 180, 6, COL_BG);
  if (s.sec) tft.fillRoundRect(34, 292, 172, 6, 3, COL_TRACK);
  stepStart = millis(); lastW = 0;
}
void nextStep() {
  if (++stepIdx >= pr->n) { endReason = 0; endSession(true); } else { buzzPhase(); showStep(); }
}
void enterPrompt() {
  screen = SCR_PROMPT;
  pr = promptFor(tech); stepIdx = 0;
  tft.fillScreen(COL_BG); topBarReset();
  bpmStripReset();
  txt("Premi: avanti  Tieni: stop", 120, 309, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  showStep();
  ledsOff();
}
void tickPrompt() {
  if (mascotDue(60)) mascotBox(70, 207, 100, 82, 0.70f, idleBreath(), sessionMood(stepIdx / (float)pr->n + 0.1f));
  const Step &s = pr->steps[stepIdx];
  if (!s.sec) return;
  uint32_t el = millis() - stepStart;
  if (el >= (uint32_t)s.sec * 1000) { nextStep(); return; }
  int w = (int)(172UL * el / ((uint32_t)s.sec * 1000));
  if (w > lastW) {
    const uint16_t ac = techColor(tech);
    if (w >= 6) tft.fillRoundRect(34, 292, w, 6, 3, ac);
    else        tft.fillRect(34, 292, w, 6, ac);
    lastW = w;
  }
}

// ======================= Sessione: conta i respiri =======================
int countVal = 1; uint32_t countAt = 0;
void drawCount() {
  if (!canvasOk()) return;
  renderGauge(countVal / 10.0f, techColor(tech));
  // a ogni pressione la mascotte si gonfia e poi si sgonfia
  const float k = constrain(1.0f - (millis() - countAt) / 1800.0f, 0.0f, 1.0f);
  mascotOnCanvas(90, 1.12f, k > 0 ? k : idleBreath() * 0.5f, sessionMood((millis() - sessStart) / (float)COUNT_MAX_MS));
  char buf[10]; snprintf(buf, sizeof buf, "%d su 10", countVal);
  txtG(*canvas, buf, 100, 180, AL_C, F_MDB, 1, COL_TEXT, 0, 0, COL_BG);
  pushCanvas();
}
void enterCount() {
  screen = SCR_COUNT; countVal = 1; cvY = 72; countAt = millis() - 2000;
  tft.fillScreen(COL_BG); topBarReset();
  bpmStripReset();
  txt("Premi a ogni espiro", 120, 285, AL_C, F_SM, 1, COL_TEXT, 0, 0);
  txt("Tieni premuto per fermare", 120, 309, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  drawCount();
  ledsOff();
}

// ======================= Riepilogo =======================
void statTile(int x, int y, int w, int h, const char *label, int value) {
  tft.fillRoundRect(x, y, w, h, 14, COL_CARD);
  txt(label, x + w / 2, y + 14, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  char buf[8]; snprintf(buf, sizeof buf, "%d", value);
  txt(buf, x + w / 2, y + 44, AL_C, F_XL, 1, COL_TEXT, 0, 0);
  txt("BPM", x + w / 2, y + 72, AL_C, F_SM, 1, COL_MUTED, 0, 0);
}
void enterSummary() {
  screen = SCR_SUMMARY; topBarReset();
  ledsOff();
  tft.fillScreen(COL_BG);
  const bool haveBpm = startBpm && lastBpm;
  say(100, 40, 134, 60, haveBpm && lastBpm < startBpm ? "Il battito\ne' sceso!" : (adaptive && endReason == 2 ? "Va bene cosi'.\nCi hai provato" : "Fatto!\nOttimo lavoro"));
  char buf[40];
  snprintf(buf, sizeof buf, "%s  %lu:%02lu", NAMES[tech - 1], (unsigned long)(sessDur / 60), (unsigned long)(sessDur % 60));
  txt(buf, 120, 121, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  if (adaptive) {
    if (endReason == 1) txt("Obiettivo raggiunto", 120, 141, AL_C, F_SM, 1, COL_OK, 0, 0);
    else if (startBpm && lastBpm) txt("Tempo massimo raggiunto", 120, 141, AL_C, F_SM, 1, COL_WARN, 0, 0);
  }
  if (startBpm && lastBpm) {
    int delta = lastBpm - startBpm;
    statTile(9, 152, 108, 84, "Inizio", startBpm);
    statTile(123, 152, 108, 84, "Fine", lastBpm);
    tft.fillRoundRect(9, 242, 222, 42, 14, COL_CARD);
    txt("Variazione", 24, 263, AL_L, F_SM, 1, COL_MUTED, 0, 0);
    snprintf(buf, sizeof buf, "%+d BPM", delta);
    txt(buf, 216, 263, AL_R, F_MDB, 1, delta < 0 ? COL_OK : COL_WARN, 0, 0);
  } else {
    tft.fillRoundRect(9, 156, 222, 110, 14, COL_CARD);
    drawLines("Nessuna misura\ndel battito", 120, 211, F_MD, COL_MUTED);
  }
  txt("Premi per continuare", 120, 306, AL_C, F_SM, 1, COL_MUTED, 0, 0);
}

// ======================= Controllo sessioni =======================
void trackBpm() {                                  // 1 volta al secondo
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 1000) return;
  last = now;
  int b = combinedBpm();
  if (!b) return;
  lastBpm = b;
  { int sp = combinedSpo2(); if (sp) { spo2Acc += sp; spo2N++; } }
  smoothBpm = smoothBpm > 0 ? 0.8f * smoothBpm + 0.2f * b : (float)b;
  if (!startT0) startT0 = now;
  if (now - startT0 < 15000) { startAcc += b; startN++; startBpm = (int)(startAcc / startN + 0.5f); }
  if (startBpm > 0) {
    if (smoothBpm <= adTargetBpm((float)startBpm)) { if (!belowSince) belowSince = now; }
    else belowSince = 0;
  }
}

void startSession(uint8_t id, bool adapt, uint8_t ctx) {
  if (id < 1 || id > 10 || screen == SCR_BLEOTA) return;
  cancelAutoStart();
  tech = id; adaptive = adapt; adCtx = ctx;
  paceF = adapt ? adPaceFor(hist, ctx, id) : 1.0f;
  sessStart = millis(); startBpm = lastBpm = 0; smoothBpm = 0; startT0 = 0; belowSince = 0; startAcc = 0; startN = 0;
  endReason = 3; spo2Acc = 0; spo2N = 0;
  emgCount = 0; emergencyActive = false; emergencySent = false;
  devState = ST_SESSION; activeTechnique = id;
  buzzStart();
  if (id <= 5)      enterBreath();
  else if (id == 9) enterCount();
  else              enterPrompt();
  bleNotifyStatus();
}
void endSession(bool completed) {
  sessDur = (millis() - sessStart) / 1000;
  if (!completed) endReason = 3;
  devState = ST_IDLE; activeTechnique = 0;
  ledsOff();
  if (lastBpm && smoothBpm > 0) lastBpm = (int)(smoothBpm + 0.5f);
  if (adaptive) { adRecord(hist, adCtx, tech, (float)startBpm, (float)lastBpm, (float)sessDur); saveHistory(); }
  bleNotifyStatus();
  if (sessDur >= 15 || emergencyActive) {                    // riepilogo per l'app (in coda se non e' collegata)
    uint8_t p[11] = {0x01, tech, (uint8_t)(adaptive ? adCtx + 1 : 0),
                     (uint8_t)((endReason & 0x7F) | (emergencyActive ? 0x80 : 0)),
                     (uint8_t)(sessDur & 0xFF), (uint8_t)((sessDur > 65535 ? 65535 : sessDur) >> 8),
                     (uint8_t)startBpm, (uint8_t)lastBpm, (uint8_t)(spo2N ? (int)(spo2Acc / spo2N + 0.5f) : 0), 0, 0};
    if (!bleSendEvent(p, 11)) bleQueueSession(p);
  }
  emergencyActive = false;
  if (completed) { buzzEnd(); enterSummary(); } else enterMain();
}
void startMode(uint8_t m) {
  cancelAutoStart();
  switch (m) {
    case MODE_PANIC:
    case MODE_ANXIETY: { int id = adChoose(hist, m, rng); startSession((uint8_t)id, true, m); break; }
    case MODE_STRESS: enterStress(); break;
    default: enterPulse(); break;
  }
}

// ======================= Istruzioni di aggiornamento =======================
// L'aggiornamento parte dall'app (bleota.h); questa schermata dice solo come fare e intanto accetta la richiesta.
void enterUpdate() {
  cancelAutoStart();
  screen = SCR_UPDATE;
  buzzerOff(); ledsOff(); topBarReset();
  tft.fillScreen(COL_BG);
  txt("Firmware", 14, 15, AL_L, F_SM, 1, COL_ACCENT, 0, 0);
  tft.fillRoundRect(14, 48, 212, 104, 16, COL_CARD);
  tft.fillTriangle(110, 151, 130, 151, 120, 162, COL_CARD);
  const char *t = "Apri l'app, poi\nImpostazioni e\nFirmware";
  drawLines(t, 120, 100, F_MD, COL_TEXT); startTalk(t);
  txt("Versione " FW_VERSION, 120, 284, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  txt("Premi per tornare", 120, 308, AL_C, F_SM, 1, COL_MUTED, 0, 0);
}
void updateTick(BtnEvent b) {
  if (b != BTN_NONE) { buzzClick(); enterMain(); return; }
  if (mascotDue(60)) mascotBox(65, 166, 110, 106, 0.86f, idleBreath(), 0.45f);
}

// ======================= Aggiornamento via BLE (dall'app) =======================
constexpr int OTA_MIN_BATT = 20;                   // %: sotto, solo se sta caricando
uint8_t boShown = 255; int boPct = -1; uint32_t boDoneAt = 0;
void drawBleOta() {                                // ridisegna quando cambia lo stato
  const uint8_t st = otaState;
  boShown = st; boPct = -1;
  tft.fillRect(0, 48, 240, 272, COL_BG);
  tft.fillRoundRect(14, 52, 212, 92, 16, COL_CARD);
  tft.fillTriangle(110, 143, 130, 143, 120, 155, COL_CARD);
  const char *s = "";
  switch (st) {
    case OTA_CONFIRM:
      s = "L'app vuole\naggiornarmi";
      txt("Tieni premuto: aggiorna", 120, 282, AL_C, F_SM, 1, COL_TEXT, 0, 0);
      txt("Premi: annulla", 120, 306, AL_C, F_SM, 1, COL_MUTED, 0, 0);
      break;
    case OTA_RECV:
      s = "Imparo cose\nnuove...";
      tft.fillRoundRect(30, 284, 180, 8, 4, COL_TRACK);
      txt("Non spegnere!", 120, 306, AL_C, F_SM, 1, COL_WARN, 0, 0);
      break;
    case OTA_DONE:
      s = "Fatto!\nMi riavvio...";
      break;
    default:
      s = "Non ha\nfunzionato";
      drawLines(OTA_ERR_TXT[otaErr], 120, 276, F_SM, COL_ALERT);
      txt("Premi per continuare", 120, 308, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  }
  drawLines(s, 120, 98, F_MD, COL_TEXT);
  startTalk(s);
}
void enterBleOta() {
  cancelAutoStart();
  screen = SCR_BLEOTA; boDoneAt = 0;
  buzzerOff(); ledsOff(); topBarReset();
  tft.fillScreen(COL_BG);
  txt("Aggiornamento", 120, 26, AL_C, F_MDB, 1, COL_TEXT, 0, 0);
  otaAsk();
  drawBleOta(); buzzSelect();
}
void bleOtaTick(BtnEvent b) {
  if (otaState == OTA_CONFIRM) {
    // la pressione deve essere iniziata dopo la richiesta: un tasto gia' premuto non vale come conferma
    if (b == BTN_LONG && millis() - otaAskedAt > 1000) { buzzSelect(); otaAccept(); }
    else if (b == BTN_SHORT) { otaFail(OE_REFUSED); enterMain(); return; }
  } else if (otaState == OTA_ERR && b != BTN_NONE) { otaState = OTA_OFF; buzzClick(); enterMain(); return; }
  otaTick();
  if (otaState != boShown) {
    drawBleOta();
    if (otaState == OTA_ERR) buzzError(); else if (otaState == OTA_DONE) { buzzEnd(); boDoneAt = millis(); }
  }
  if (otaState == OTA_RECV) {
    const int pct = (int)((uint64_t)otaWritten * 100 / otaSize);
    if (pct != boPct) {
      boPct = pct;
      char t[8]; snprintf(t, sizeof t, "%d%%", pct);
      txt(t, 120, 268, AL_C, F_SM, 1, COL_TEXT, 60, 18);
      const int w = pct * 180 / 100;
      if (w >= 8) tft.fillRoundRect(30, 284, w, 8, 4, COL_ACCENT);
    }
  }
  // poche immagini al secondo durante il trasferimento: il tempo serve alla flash
  if (mascotDue(otaState == OTA_RECV ? 160 : 60))
    mascotBox(70, 158, 100, 96, 0.78f, idleBreath(), otaState == OTA_DONE ? 0.1f : 0.45f);
  if (boDoneAt && millis() - boDoneAt > 2000) ESP.restart();
}
// Richiesta dell'app: accettata solo fuori dagli esercizi e con batteria sufficiente
void handleOtaRequest() {
  if (!otaReqNew || screen == SCR_BLEOTA) return;
  if (devState == ST_SESSION) { otaRefuse(OE_BUSY); return; }
  if (batteriaOK && batteriaPercento < OTA_MIN_BATT && !inCarica && !alimentatoUSB) { otaRefuse(OE_BATTERY); return; }
  enterBleOta();
}

// ======================= Comandi BLE =======================
void handleCommands() {
  if (pendingCmd < 0) return;
  int16_t c = pendingCmd; uint8_t p = pendingParam;
  pendingCmd = -1;
  if (screen == SCR_BLEOTA) return;
  cancelAutoStart();
  switch (c) {
    case 0x01: startSession(p, false, 0); break;                          // tecnica p, ritmo standard
    case 0x02: if (devState == ST_SESSION) endSession(false); break;
    case 0x03: if ((p == 1 || p == 2) && devState == ST_IDLE) startMode(p == 1 ? MODE_PANIC : MODE_ANXIETY); break;
    case 0x10: if (screen == SCR_MAIN) enterUpdate(); break;
    case 0x20: hist = AdHistory(); saveHistory(); buzzEnd(); break;       // azzera "make it yours"
  }
}
// Impostazioni scritte dall'app: [luminosita' 0-4, volume 0-3, tema 0/1, mascotte 0-5 (assente = invariata)]
void handleConfig() {
  if (!pendingCfg) return;
  uint8_t bl = pendingCfgVal[0], vol = pendingCfgVal[1], dk = pendingCfgVal[2], ms = pendingCfgVal[3];
  pendingCfg = false;
  if (bl >= BL_N || vol >= BUZ_N || dk > 1) return;
  blIdx = bl; buzVol = vol;
  prefs.putUChar("bli", blIdx); prefs.putUChar("vol", buzVol); prefs.putBool("dark", dk == 1);
  applyBrightness();
  if (ms < MASCOT_N && ms != mascot) {
    setMascot(ms);
    if (screen == SCR_MAIN && !bootAutoPending) mainSay("Eccomi!", 4000);
    else if (screen == SCR_SETTINGS) drawSettingsRow(3);
    else if (screen == SCR_MASCOT) drawMascotName();
  }
  if ((dk == 1) != darkMode) {
    if (screen == SCR_MAIN || screen == SCR_SETTINGS || screen == SCR_PULSE || screen == SCR_STRESS || screen == SCR_MASCOT || screen == SCR_UPDATE) {
      setTheme(dk == 1);
      if (screen == SCR_SETTINGS) enterSettings(); else if (screen == SCR_MASCOT) enterMascot(); else if (screen == SCR_UPDATE) enterUpdate(); else if (screen == SCR_PULSE) enterPulse();
      else if (screen == SCR_STRESS) enterStress(); else enterMain();
    } else { themePending = true; themeWant = (dk == 1); }       // si applica al ritorno al menu
  }
  bleSetConfig(blIdx, buzVol, dk, mascot);         // conferma all'app i valori applicati
  buzzClick();
}

// ======================= Avvio e ciclo =======================
void uiSetup() {
  loadSettings();
  pwmInit();
  SPI.begin(PIN_TFT_SCLK, -1, PIN_TFT_MOSI, PIN_TFT_CS);
  tft.init(240, 320);
  tft.setSPISpeed(TFT_SPI_HZ);
  tft.setRotation(TFT_ROTATION);
  tft.invertDisplay(TFT_INVERT);                  // la libreria attiva INVON in init(): questo pannello non lo vuole
  tft.fillScreen(COL_BG);

  canvas  = new GFXcanvas16(CV, CV);              // allocato prima del BLE
  heartCv = new GFXcanvas16(HEART_W, HEART_H);
  if (!canvasOk() || !heartCv || !heartCv->getBuffer()) Serial.println("Canvas allocation failed");
  initDistLut();
 

  cvY = 40;
  char hi[32]; snprintf(hi, sizeof hi, "Sono %s", MASCOT_NAME[mascot]);
  txt("Ciao!", 120, 248, AL_C, F_MDB, 1, COL_TEXT, 0, 0);
  txt(hi, 120, 274, AL_C, F_SM, 1, COL_TEXT, 0, 0);
  txt("CalmDevice", 120, 306, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  startTalk(hi);
  applyBrightness();
}

// Entrata in scena all'accensione: occupa l'attesa che serve comunque ai sensori per stabilizzarsi
void bootAnimation(uint32_t ms) {
  const uint32_t t0 = millis();
  uint32_t el;
  while ((el = millis() - t0) < ms) {
    float k = constrain(el / 600.0f, 0.0f, 1.0f);
    k = 1.0f - (1.0f - k) * (1.0f - k) * (1.0f - 1.6f * k);          // cresce, supera di poco e si assesta
    if (canvasOk()) {
      canvas->fillScreen(COL_BG);
      mascotOnCanvas(100, 0.3f + 1.15f * k, 0.5f, 0.45f);
      pushCanvas();
    }
    delay(15);
  }
}

void uiLoop(BtnEvent b) {
  bpmTick();
  handleCommands();
  handleConfig();
  handleOtaRequest();
  buzzerTick();
  if (b != BTN_NONE && b != BTN_LONG) { /* il suono e' gestito dalle singole schermate */ }
  switch (screen) {
    case SCR_MAIN:     mainInput(b); break;
    case SCR_STRESS:   stressInput(b); break;
    case SCR_PULSE:    pulseTick(b); break;
    case SCR_SETTINGS: settingsInput(b); break;
    case SCR_BREATH:
      trackBpm();
      if (b == BTN_SHORT && adaptive && adCtx == 0) emergencyPress();
      emergencyTick();
      if (b == BTN_LONG) endSession(false); else tickBreath();
      break;
    case SCR_PROMPT:
      trackBpm();
      if (b == BTN_LONG) endSession(false);
      else if (b == BTN_SHORT) { buzzClick(); nextStep(); }
      else tickPrompt();
      break;
    case SCR_COUNT:
      trackBpm();
      if (b == BTN_LONG) endSession(false);
      else if (millis() - sessStart > COUNT_MAX_MS) { endReason = 0; endSession(true); }
      else if (b == BTN_SHORT) { buzzClick(); countVal = countVal % 10 + 1; countAt = millis(); drawCount(); }
      else if (mascotDue(50)) drawCount();
      break;
    case SCR_SUMMARY:
      if (b != BTN_NONE) { buzzClick(); enterMain(); }
      else if (mascotDue(60)) mascotBox(4, 28, 86, 84, 0.72f, idleBreath(), 0.1f);
      break;
    case SCR_MASCOT: mascotTick(b); break;
    case SCR_UPDATE: updateTick(b); break;
    case SCR_BLEOTA: bleOtaTick(b); break;
  }
  if (screen != SCR_BLEOTA) topBarUpdate();
  if (screen == SCR_BREATH || screen == SCR_PROMPT || screen == SCR_COUNT) bpmStrip();
}
