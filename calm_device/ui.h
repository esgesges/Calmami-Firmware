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
#include "history.h"

#ifndef FW_VERSION
#define FW_VERSION "5.8"
#endif

// ======================= Configurazione =======================
#define LED_CUES 1                                // LED blu/verdi seguono il respiro
constexpr uint8_t  TFT_ROTATION = 2;              // verticale ruotato di 180 gradi (0 se capovolto)
constexpr bool     TFT_INVERT = false;            // inversione colori del pannello: true se bianco/nero e tinte risultano al negativo
constexpr uint32_t TFT_SPI_HZ   = 40000000;       // se i pixel sono sporchi: 26000000 o 16000000
constexpr uint32_t COUNT_MAX_MS = 300000;         // durata di "Conta i respiri"
constexpr uint32_t AUTO_PANIC_MS = 3000;          // attesa prima dell'avvio automatico (attacco di panico)
constexpr uint32_t READY_MS      = 2000;          // pausa prima di ogni esercizio, tranne l'attacco di panico
constexpr uint32_t PHASE_GAP_MS  = 1000;          // pausa tra una fase e l'altra del respiro (non nel panico)
constexpr uint32_t STEP_GAP_MS   = 2000;          // pausa tra un passo e l'altro degli esercizi guidati (non nel panico)
constexpr uint32_t IDLE_MS       = 30000;         // senza pressioni per questo tempo lo schermo si attenua (non negli esercizi)
constexpr uint32_t WAKE_MS       = 400;           // risveglio dello schermo: la luce sale in questo tempo
constexpr uint32_t FADE_OUT_MS   = 70;            // cambio di schermata: la luce scende (attesa bloccante, tenerla breve)...
constexpr uint32_t FADE_IN_MS    = 220;           // ...e risale mentre la nuova schermata e' gia' disegnata
constexpr uint32_t LIST_MS       = 150;           // spostamento della selezione negli elenchi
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

// Area di disegno fuori schermo che riusa la memoria del canvas (max CV x CV pixel): si disegna, poi si invia tutta insieme,
// senza sfarfallio. Usarla e inviarla subito: ogni altro disegno nel canvas la sovrascrive.
struct SharedCv : public GFXcanvas16 {
  SharedCv(int w, int h) : GFXcanvas16(w, h, false) { buffer = canvas->getBuffer(); }
  void push(int x, int y) { tft.drawRGBBitmap(x, y, buffer, width(), height()); }
};
inline bool shareOk(int w, int h) { return canvas && canvas->getBuffer() && w * h <= CV * CV; }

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
  if (clrW > 0 && shareOk(clrW, clrH)) {           // sostituisce il testo precedente in un colpo solo
    const int left = al == AL_C ? x - clrW / 2 : al == AL_R ? x - clrW : x, top = cy - clrH / 2;
    SharedCv c(clrW, clrH); c.fillScreen(COL_BG);
    txtG(c, s, x - left, cy - top, al, f, sz, fg, 0, 0, COL_BG);
    c.push(left, top); return;
  }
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
int restBpm = 0;                                  // battito a riposo misurato nella configurazione (0 = mai misurato)
uint16_t colorForBpm(int bpm) {
  if (bpm == 0)  return COL_MUTED;
  // chi ha un battito a riposo alto non deve vedersi sempre in arancione
  if (bpm < max(100, restBpm * 5 / 4)) return COL_OK;
  if (bpm < max(120, restBpm * 3 / 2)) return COL_WARN;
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

// ======================= Testo in dissolvenza =======================
// Si ridisegnano le stesse lettere con un colore sempre piu' vicino a quello finale: niente da cancellare, niente sfarfallio.
enum : uint8_t { TF_MAIN, TF_LABEL, TF_FOOT, TF_N };
struct TextFade { char s[96]; int16_t cx, cy; const GFXfont *f; uint16_t a, b; uint32_t t0, dur; bool on; };
TextFade tf[TF_N];
inline float smooth01(float t) { t = constrain(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
void fadeText(uint8_t i, const char *s, int cx, int cy, const GFXfont *f, uint16_t from, uint16_t to, uint32_t dur = 260) {
  TextFade &t = tf[i];
  strncpy(t.s, s, sizeof(t.s) - 1); t.s[sizeof(t.s) - 1] = 0;
  t.cx = cx; t.cy = cy; t.f = f; t.a = from; t.b = to; t.t0 = millis(); t.dur = dur; t.on = true;
}
void fadeTextStop() { for (auto &t : tf) t.on = false; }
void fadeTextTick() {
  static uint32_t last = 0;
  const uint32_t now = millis();
  if (now - last < 25) return;
  last = now;
  for (auto &t : tf) {
    if (!t.on) continue;
    const float k = smooth01((now - t.t0) / (float)t.dur);
    drawLines(t.s, t.cx, t.cy, t.f, lerp565(t.a, t.b, (uint8_t)(k * 255)));
    if (k >= 1.0f) t.on = false;
  }
}

bool canvasOk() { return canvas && canvas->getBuffer(); }
void pushCanvas() { if (canvasOk()) tft.drawRGBBitmap(CV_X, cvY, canvas->getBuffer(), CV, CV); }

// ======================= Mascotte sullo schermo =======================
uint32_t talkUntil = 0;                           // la bocca si muove fino a questo istante
inline float mascotTime() { return (millis() % 628319UL) / 1000.0f; }      // MC_LOOP
constexpr uint32_t MASC_MS = 25, MASC_BIG_MS = 33;                        // un fotogramma: riquadro piccolo, canvas intero
inline float idleBreath() { return 0.5f - 0.5f * cosf(mascotTime() * 1.26f); }      // respiro calmo, 5 s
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
void bubble(int x, int y, int w, int h, const char *s, bool fade = true) {
  if (shareOk(w + 8, h)) {
    SharedCv c(w + 8, h); c.fillScreen(COL_BG);
    c.fillRoundRect(8, 0, w, h, 12, COL_CARD);
    c.fillTriangle(1, h / 2 + 6, 9, h / 2 - 6, 9, h / 2 + 6, COL_CARD);
    c.push(x - 8, y);
  }
  if (fade) fadeText(TF_MAIN, s, x + w / 2, y + h / 2, F_SM, COL_CARD, COL_TEXT);
  else { tf[TF_MAIN].on = false; drawLines(s, x + w / 2, y + h / 2, F_SM, COL_TEXT); }
}
// Fumetto grande con la punta in basso (la mascotte sta sotto); il testo appare dopo
void speech(int y, int h) {
  SharedCv c(240, h + 14);
  if (!shareOk(240, h + 14)) return;
  c.fillScreen(COL_BG);
  c.fillRoundRect(14, 2, 212, h, 16, COL_CARD); c.fillTriangle(110, h + 1, 130, h + 1, 120, h + 12, COL_CARD);
  c.push(0, y - 2);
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
uint32_t btnT0 = 0; bool btnLong = false;          // inizio della pressione; pressione lunga gia' riconosciuta
bool btnHeld = false, btnFirm = false;             // btnFirm: premuto da almeno 30 ms, quindi non un disturbo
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
  btnT0 = t0; btnLong = longSent; btnHeld = down; btnFirm = down && now - t0 >= 30;
  return ev;
}

// ======================= Impostazioni e cronologia =======================
Preferences prefs;
uint8_t blPct = 100;                              // luminosita' in %, BL_MIN..100
AdHistory hist;
AdRng rng(1);
HistLog hlog;
bool    autoPanic = true, setupDone = false;       // avvio automatico all'accensione; configurazione iniziale fatta
uint8_t remIdx = 0;                                // promemoria: 0 spento, poi ore
constexpr uint8_t REM_N = 4;
bool    dimmed = false;                            // schermo attenuato perche' nessuno lo usa
constexpr float DIM_LEVEL = BL_DEEP;               // sotto lo zero: piu' scuro della luminosita' minima (hardware.h)
uint32_t lastUse = 0;                             // ultima pressione o cambio di schermata
// Ogni cambio di luce passa da qui. lightTick() la porta gradualmente al valore richiesto.
float   blNow = 0, blA = 0, blB = 0; uint32_t blT0 = 0, blDur = 0; bool fading = false;
void setLight(float v) { blNow = v; backlightSetLevel(v); }
void fadeLight(float to, uint32_t ms) { blA = blNow; blB = to; blT0 = millis(); blDur = ms; fading = true; }
void lightTick() {
  if (!fading) return;
  const uint32_t el = millis() - blT0;
  if (el >= blDur) { fading = false; setLight(blB); }
  else setLight(blA + (blB - blA) * smooth01(el / (float)blDur));
}
void applyBrightness() { dimmed = fading = false; setLight((float)blPct); }
void saveBrightness() { prefs.putUChar("blp", blPct); }
uint8_t blNearest() {                             // indice 0-4 piu' vicino, per l'app
  uint8_t k = 0;
  for (uint8_t i = 1; i < BL_N; i++) if (abs(BL_LEVELS[i] - blPct) < abs(BL_LEVELS[k] - blPct)) k = i;
  return k;
}
void blNextPreset() {                             // livello successivo (guida iniziale)
  for (uint8_t l : BL_LEVELS) if (l > blPct) { blPct = l; return; }
  blPct = BL_LEVELS[0];
}
void saveLog() { prefs.putBytes("hl", &hlog, sizeof hlog); }
void loadSettings() {
  prefs.begin("calm", false);
  blPct = prefs.getUChar("blp", 0);
  if (blPct < BL_MIN || blPct > 100) {            // fino alla v4.6 si salvava l'indice del livello ("bli")
    const uint8_t i = prefs.getUChar("bli", 4);
    blPct = BL_LEVELS[i < BL_N ? i : BL_N - 1];
  }
  buzVol = prefs.getUChar("vol", 2); if (buzVol >= BUZ_N) buzVol = 2;
  setTheme(prefs.getBool("dark", true));
  mascot = mascotFromId(prefs.getUChar("masc", MASCOT_ID[0])); if (mascot >= MASCOT_N) mascot = 0;   // tolta: la prima
  mcPix = prefs.getBool("pix", false);
  restBpm = prefs.getUChar("rest", 0); if (restBpm < 35 || restBpm > 130) restBpm = 0;
  autoPanic = prefs.getBool("auto", true);
  setupDone = prefs.getBool("setup", false);
  remIdx = prefs.getUChar("rem", 0); if (remIdx >= REM_N) remIdx = 0;
  if (prefs.getBytesLength("hl") == sizeof(HistLog)) {
    uint8_t t[sizeof(HistLog)];
    prefs.getBytes("hl", t, sizeof t);
    if (!hlLoad(hlog, t, sizeof t)) hlog = HistLog();
  }
  size_t len = prefs.getBytesLength("ad");
  if (len == sizeof(AdHistory)) {
    uint8_t tmp[sizeof(AdHistory)];
    prefs.getBytes("ad", tmp, sizeof tmp);
    if (!adLoad(hist, tmp, sizeof tmp)) hist = AdHistory();
  }
  rng = AdRng(esp_random() | 1);
}
void saveHistory() { prefs.putBytes("ad", &hist, sizeof hist); }
void publishConfig() { bleSetConfig(blNearest(), buzVol, darkMode ? 1 : 0, MASCOT_ID[mascot], mcPix); }

// ======================= Stato schermate =======================
Screen screen = SCR_MAIN;
void enterMain(); void enterStress(); void enterPulse(); void enterSettings(); void enterSummary();
void enterUpdate(); void enterMascot(); void enterStyle(); void enterBright(); void startMode(uint8_t m); void startSession(uint8_t id, bool adapt, uint8_t ctx);
void endSession(bool completed);
enum SetupStep : uint8_t { SU_HELLO, SU_PRESS, SU_HOLD, SU_MASC, SU_THEME, SU_BRIGHT, SU_SOUND, SU_MODE0, SU_YOURS = SU_MODE0 + 4, SU_REST, SU_AUTO, SU_HELP, SU_DONE, SU_N };
void enterWait(); void enterHelp(); void enterHistory(); void enterRest(bool fromSetup); void enterSetup(uint8_t step); void enterBreath();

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

// ======================= Cambio di schermata =======================
int holdW = 0; bool liOn = false;
// Pulisce lo schermo. Con fade la luce scende, si disegna al buio e poi risale. Senza fade e' immediato: nel panico e nell'aiuto.
void wipe(bool fade = true) {
  liOn = false; holdW = 0; fadeTextStop();
  if (fade && blNow > 0) {
    const float a = blNow; const uint32_t t0 = millis(); uint32_t el;
    while ((el = millis() - t0) < FADE_OUT_MS) { setLight(a * (1.0f - el / (float)FADE_OUT_MS)); buzzerTick(); delay(4); }
    setLight(0);
  }
  tft.fillScreen(COL_BG); topBarReset();
  if (!dimmed && (fade || !fading)) fadeLight((float)blPct, FADE_IN_MS);
}
// Linea in alto che cresce mentre si tiene premuto: si capisce che la pressione lunga sta arrivando
void holdTick(bool show) {
  int w = 0;
  if (show && btnHeld && !btnLong) {
    const int32_t el = (int32_t)(millis() - btnT0) - 200;
    if (el > 0) w = (int)min(240L, (long)(240L * el / (int32_t)(BTN_LONG_MS - 200)));
  }
  if (w > holdW) tft.fillRect(holdW, 0, w - holdW, 2, COL_ACCENT);
  else if (w < holdW) tft.fillRect(w, 0, holdW - w, 2, COL_BG);
  holdW = w;
}

// ======================= Elenchi =======================
// Righe disegnate fuori schermo. k 0..1 = quanto la riga e' selezionata: cambiando voce il colore passa dall'una all'altra
// e, se serve, l'elenco scorre. Una nuova pressione conclude subito l'animazione in corso.
struct ListUI { int n, vis, y0, step, pad, yEnd; bool bar; void (*row)(Adafruit_GFX &g, int i, int y, float k); };
const ListUI *li = nullptr; int liFrom = 0, liTo = 0, liTopA = 0, liTopB = 0; uint32_t liT0 = 0, liLast = 0;
void listPaint(const ListUI &L, int ya, int yb, float top, int from, int to, float e) {
  if (!shareOk(240, 120)) return;
  yb = min(yb, L.yEnd);
  for (int y = ya; y < yb; y += 120) {
    const int h = min(120, yb - y);
    SharedCv c(240, h); c.fillScreen(COL_BG);
    for (int i = 0; i < L.n; i++) {
      const int ry = L.y0 + (int)lroundf((i - top) * L.step) - y;
      if (ry >= h || ry + L.step <= 0) continue;
      L.row(c, i, ry, i == to ? e : i == from ? 1.0f - e : 0.0f);
    }
    if (L.bar) {
      const int th = L.vis * L.step - 6, thumb = th * L.vis / L.n;
      c.fillRoundRect(233, L.y0 - y, 3, th, 1, COL_TRACK);
      c.fillRoundRect(233, L.y0 - y + (int)((th - thumb) * top / (L.n - L.vis)), 3, thumb, 1, COL_ACCENT);
    }
    c.push(0, y);
  }
}
void listDraw(const ListUI &L, int sel, int top) { liOn = false; listPaint(L, L.y0 - L.pad, L.yEnd, top, sel, sel, 1); }
void listRow(const ListUI &L, int i, int sel, int top) {
  if (i < top || i >= top + L.vis) return;
  const int y = L.y0 - L.pad + (i - top) * L.step;
  listPaint(L, y, y + L.step, top, sel, sel, 1);
}
void listMove(const ListUI &L, int from, int to, int topA, int topB) {
  if (liOn && li == &L) listDraw(L, liTo, liTopB);
  li = &L; liFrom = from; liTo = to; liTopA = topA; liTopB = topB; liT0 = millis(); liLast = 0; liOn = true;
}
void listTick() {
  if (!liOn) return;
  const uint32_t now = millis();
  if (now - liLast < 16) return;
  liLast = now;
  const float e = smooth01((now - liT0) / (float)LIST_MS);
  const ListUI &L = *li;
  if (liTopA != liTopB) listPaint(L, L.y0 - L.pad, L.yEnd, liTopA + (liTopB - liTopA) * e, liFrom, liTo, e);
  else for (int i : {liFrom, liTo}) {
    const int y = L.y0 - L.pad + (i - liTopA) * L.step;
    listPaint(L, y, y + L.step, liTopA, liFrom, liTo, e);
  }
  if (e >= 1.0f) liOn = false;
}
// Piccolo saltello della mascotte quando si preme
uint32_t popAt = 0;
float popScale(float amp) { const float k = (millis() - popAt) / 480.0f; return k < 1.0f ? 1.0f + 1.5f * amp * sinf(k * 6.28318f) * (1 - k) * (1 - k) * 1.3f : 1.0f; }   // su, un po' giu', fermo

// ======================= Menu principale =======================
constexpr int MM_N = 6, MM_Y0 = 30, MM_STEP = 34, MM_H = 31;
constexpr int MB_X = 100, MB_Y = 236, MB_W = 134, MB_H = 56;     // fumetto; la mascotte sta a sinistra
uint32_t mmSayAt = 0; uint8_t mmSayN = 0;
const char *MODE_NAME[5] = {"Attacco di panico", "Attacco d'ansia", "Stress", "Battito", "I tuoi progressi"};
uint32_t remAt = 0;                               // ultimo momento in cui il dispositivo e' stato usato
int mmSel = 0; int mmShownSec = -1; int mmBarW = -1;

void mainRow(Adafruit_GFX &g, int i, int y, float k) {
  const uint8_t a = (uint8_t)(k * 255);
  if (i < MM_N - 1) {
    const uint16_t col = modeColor(i), bg = lerp565(COL_CARD, col, a);
    g.fillRoundRect(10, y, 220, MM_H, 12, bg);
    g.fillCircle(32, y + MM_H / 2, 10, lerp565(col, onColor(col), a));
    g.fillCircle(32, y + MM_H / 2, 4, bg);
    txtG(g, MODE_NAME[i], 54, y + MM_H / 2, AL_L, F_SM, 1, lerp565(COL_TEXT, onColor(col), a), 0, 0, COL_BG);
  } else {
    g.fillRoundRect(10, y, 220, 26, 13, lerp565(COL_CARD, COL_ACCENT, a));
    txtG(g, "Opzioni", 120, y + 13, AL_C, F_SM, 1, lerp565(COL_MUTED, onColor(COL_ACCENT), a), 0, 0, COL_BG);
  }
}
const ListUI MAIN_LIST = {MM_N, MM_N, MM_Y0, MM_STEP, 2, 229, false, mainRow};
void mainSay(const char *s, uint32_t holdMs) { say(MB_X, MB_Y, MB_W, MB_H, s); mmSayAt = millis() + holdMs; }
void drawMainFooter() {
  tft.fillRect(MB_X - 8, 294, 148, 26, COL_BG);
  mmBarW = -1; mmShownSec = -1; mmSayN = 0; lastUse = millis();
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
    bubble(MB_X, MB_Y, MB_W, MB_H, b, false);
  }
  int w = (int)((long)MB_W * left / AUTO_PANIC_MS);
  if (w != mmBarW) {
    tft.fillRoundRect(MB_X, 300, MB_W, 4, 2, COL_TRACK);
    if (w >= 4) tft.fillRoundRect(MB_X, 300, w, 4, 2, COL_ALERT);
    mmBarW = w;
  }
}
// Schermo attenuato -> luminosita' scelta, in modo graduale. Azzera anche l'attesa del sonno.
void wakeScreen() {
  dimmed = false; fadeLight((float)blPct, WAKE_MS);
  lastUse = mmSayAt = millis(); mmSayN = 2;         // la mascotte ricorda i comandi
}
// Mascotte nel menu: respira, parla ogni tanto e si addormenta quando lo schermo si attenua
void mainMascotTick() {
  if (screen != SCR_MAIN) return;
  const uint32_t now = millis();
  if (remIdx && now - remAt > remIdx * 3600000UL) {              // promemoria: la mascotte si sveglia e invita, senza insistere
    remAt = now; if (dimmed) wakeScreen(); lastUse = now; buzzPhase(); mainSay("Un respiro\ninsieme?", 30000);
  }
  const bool sleepy = dimmed;
  if (!bootAutoPending && (int32_t)(now - mmSayAt) >= 0) {
    static bool wasSleepy = false;
    if (sleepy) { if (!wasSleepy) mainSay("Zzz...", 0); mmSayAt = now + 60000; talkUntil = now; }
    else if (batteriaOK && batteriaPercento <= 15 && !inCarica && !alimentatoUSB && mmSayN % 2 == 0) mainSay("Ho bisogno di\nuna ricarica", 9000);
    else if (mmSayN % 3 == 2) mainSay("Premi: avanti\nTieni: OK", 7000);
    else mainSay(MASCOT_SAY[mascot][(now / 1000 + mmSayN) % 3], 9000);
    wasSleepy = sleepy; mmSayN++;
  }
  if (mascotDue(sleepy ? 80 : MASC_MS)) mascotBox(2, 230, 88, 88, 0.70f * popScale(0.07f), idleBreath(), sleepy ? 0.0f : 0.45f);
}
void enterMain() {
  if (themePending) { setTheme(themeWant); themePending = false; }
  if (dimmed) wakeScreen();
  screen = SCR_MAIN; mmSel = 0; remAt = millis();
  ledsOff();
  wipe();
  listDraw(MAIN_LIST, mmSel, 0);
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
    listMove(MAIN_LIST, old, mmSel, 0, 0); popAt = millis();
    mainSay(SAY_MENU[mmSel], 4000); mmSayN = 2;            // poi ricorda i comandi
  } else {
    (void)wasAuto;
    buzzSelect();
    if (mmSel < 4) startMode(mmSel); else if (mmSel == 4) enterHistory(); else enterSettings();
  }
}

// ======================= Stress: scelta esercizio =======================
constexpr int ST_N = 11, ST_VIS = 6, ST_Y0 = 40, ST_STEP = 38;
int stSel = 0, stTop = 0;
void stressRow(Adafruit_GFX &g, int idx, int y, float k) {
  const uint8_t a = (uint8_t)(k * 255);
  const uint16_t tc = idx < 10 ? techColor(idx + 1) : COL_ACCENT, on = onColor(tc);
  g.fillRoundRect(10, y, 212, 32, 10, lerp565(COL_CARD, tc, a));
  g.fillCircle(30, y + 16, 11, lerp565(tc, on, a));
  char num[12];
  if (idx < 10) snprintf(num, sizeof num, "%d", idx + 1); else strcpy(num, "<");
  txtG(g, num, 30, y + 16, AL_C, F_SM, 1, lerp565(on, tc, a), 0, 0, COL_BG);
  txtG(g, idx < 10 ? NAMES[idx] : "Indietro", 50, y + 16, AL_L, F_SM, 1, lerp565(COL_TEXT, on, a), 0, 0, COL_BG);
}
const ListUI STRESS_LIST = {ST_N, ST_VIS, ST_Y0, ST_STEP, 3, ST_Y0 - 3 + ST_VIS * ST_STEP, true, stressRow};
void drawStress() { listDraw(STRESS_LIST, stSel, stTop); }
void enterStress() {
  screen = SCR_STRESS; stSel = 0; stTop = 0;
  wipe();
  txt("Stress", 14, 16, AL_L, F_MDB, 1, COL_VIOLET, 0, 0);
  txt("Premi: avanti  Tieni: OK", 120, 306, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  drawStress();
}
void stressInput(BtnEvent b) {
  if (b == BTN_SHORT) {
    buzzClick();
    const int old = stSel, oldTop = stTop;
    stSel = (stSel + 1) % ST_N;
    if (stSel < stTop) stTop = stSel;
    if (stSel >= stTop + ST_VIS) stTop = stSel - ST_VIS + 1;
    listMove(STRESS_LIST, old, stSel, oldTop, stTop);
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
  if (!s1.ok && !s2.ok) return "Non trovo i sensori";
  if (!anyFinger())     return "Appoggia il dito";
  if (combinedBpm())    return "";
  PPGStato st = PPG_ATTESA;
  if (sensorUsable(s1) && s1.misuraPronta) st = s1.stato;
  else if (sensorUsable(s2) && s2.misuraPronta) st = s2.stato;
  switch (st) {
    case PPG_SATURO:    return "Mi sto regolando...";
    case PPG_DEBOLE:    return "Sposta un po' il dito";
    case PPG_INSTABILE: return "Tieni fermo il dito";
    default:            return "Ti ascolto...";
  }
}
void drawPill(const char *s, uint16_t col) {
  if (!shareOk(240, 28)) return;
  const int w = textW(s, F_SM, 1) + 28;
  SharedCv c(240, 28); c.fillScreen(COL_BG);
  if (s[0]) { c.fillRoundRect(120 - w / 2, 2, w, 24, 12, COL_CARD); txtG(c, s, 120, 14, AL_C, F_SM, 1, col, 0, 0, COL_BG); }
  c.push(0, 290);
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
  wipe();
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
    if (canvasOk() && mascotDue(MASC_BIG_MS)) {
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
      if (restBpm) { snprintf(buf, sizeof buf, "%+d", bpm - restBpm); char r[24]; snprintf(r, sizeof r, "riposo %d (%s)", restBpm, buf); txtG(*canvas, r, 100, 182, AL_C, F_SM, 1, COL_MUTED, 0, 0, COL_BG); }
      pushCanvas();
    }
    shownBpm = bpm; renderedFrac = gaugeFrac; lastHeartR = -1;
  }
  if (bpm) heartFrame(bpm, now);
  updatePulseCards();
  // LED verdi = zona del battito: entrambi accesi se tranquillo, uno se intermedio, spenti se alto o senza misura
  const uint16_t zone = colorForBpm(bpm);
  int leds = !bpm ? 0 : (zone == COL_OK ? 2 : (zone == COL_WARN ? 1 : 0));
  if (leds != shownLeds) {
    ledWriteFloat(PIN_LED_G1, leds >= 1 ? 0.8f : 0); ledWriteFloat(PIN_LED_G2, leds >= 2 ? 0.8f : 0);
    shownLeds = leds;
  }
  if (now - lastStatus >= 250) {
    lastStatus = now;
    const char *st = pulseStatus();
    uint16_t col = COL_MUTED;
    if (now - pulseEnter < 4000) { st = "Tieni premuto: esci"; col = COL_ACCENT; }
    else if (!st[0]) st = "SpO2: valore indicativo";
    if (!shownStatus || strcmp(st, shownStatus) != 0) { startTalk(st); drawPill(st, col); shownStatus = st; }
  }
}

// ======================= Impostazioni =======================
enum SeRow : uint8_t { SE_BL, SE_VOL, SE_THEME, SE_MASC, SE_STYLE, SE_REST, SE_AUTO, SE_REM, SE_UPD, SE_RESET, SE_CLEAR, SE_GUIDE, SE_BACK, SE_N };
constexpr int SE_VIS = 7, SE_Y0 = 36, SE_STEP = 37;
int seSel = 0, seTop = 0, seConfirm = -1;                 // seConfirm = riga che aspetta la seconda pressione lunga
const char *VOL_NAME[BUZ_N] = {"Spento", "Basso", "Medio", "Alto"};
void settingsRow(Adafruit_GFX &g, int i, int y, float k) {
  const uint8_t a = (uint8_t)(k * 255);
  const uint16_t on = onColor(COL_ACCENT), fg = lerp565(COL_TEXT, on, a), fg2 = lerp565(COL_ACCENT, on, a);
  g.fillRoundRect(10, y, 216, 32, 11, lerp565(COL_CARD, COL_ACCENT, a));
  char v[16] = "";
  const char *label = "";
  switch (i) {
    case SE_BL:    label = "Luminosita'"; snprintf(v, sizeof v, "%d%%", blPct); break;
    case SE_VOL:   label = "Suoni"; snprintf(v, sizeof v, "%s", VOL_NAME[buzVol]); break;
    case SE_THEME: label = "Tema"; snprintf(v, sizeof v, "%s", darkMode ? "Scuro" : "Chiaro"); break;
    case SE_MASC:  label = "Mascotte"; snprintf(v, sizeof v, "%s", MASCOT_NAME[mascot]); break;
    case SE_STYLE: label = "Stile mascotte"; strcpy(v, mcPix ? "Pixel" : "Liscio"); break;
    case SE_REST:  label = "Battito a riposo"; if (restBpm) snprintf(v, sizeof v, "%d", restBpm); else strcpy(v, "--"); break;
    case SE_AUTO:  label = "Panico all'avvio"; strcpy(v, autoPanic ? "Si'" : "No"); break;
    case SE_REM:   label = "Promemoria"; if (remIdx) snprintf(v, sizeof v, "ogni %d h", remIdx); else strcpy(v, "No"); break;
    case SE_UPD:   label = "Aggiornamento"; break;
    case SE_RESET: label = "Azzera make it yours"; break;
    case SE_CLEAR: label = "Cancella i progressi"; break;
    case SE_GUIDE: label = "Rifai la guida"; break;
    default:       label = "Indietro"; break;
  }
  if (seConfirm == i) label = "Confermi? Tieni premuto";
  txtG(g, label, 22, y + 16, AL_L, F_SM, 1, fg, 0, 0, COL_BG);
  if (v[0] && seConfirm != i) txtG(g, v, 216, y + 16, AL_R, F_SM, 1, fg2, 0, 0, COL_BG);
}
const ListUI SET_LIST = {SE_N, SE_VIS, SE_Y0, SE_STEP, 2, SE_Y0 - 2 + SE_VIS * SE_STEP, true, settingsRow};
void drawSettings() { listDraw(SET_LIST, seSel, seTop); }
void drawSettingsRow(int i) { if (screen != SCR_SETTINGS) return; if (liOn) drawSettings(); else listRow(SET_LIST, i, seSel, seTop); }
void seSelect(int i) {                             // sposta la selezione e, se serve, l'elenco
  seSel = i; seConfirm = -1;
  if (seSel < seTop) seTop = seSel;
  if (seSel >= seTop + SE_VIS) seTop = seSel - SE_VIS + 1;
  drawSettings();
}
void enterSettings() {
  screen = SCR_SETTINGS; seSel = seTop = 0; seConfirm = -1;
  wipe();
  txt("Opzioni", 14, 16, AL_L, F_MDB, 1, COL_TEXT, 0, 0);
  txt("Premi: avanti  Tieni: OK", 120, 309, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  drawSettings();
}
void settingsInput(BtnEvent b) {
  if (b == BTN_SHORT) {
    buzzClick();
    const int old = seSel, oldTop = seTop;
    seSel = (seSel + 1) % SE_N; seConfirm = -1;
    if (seSel < seTop) seTop = seSel;
    if (seSel >= seTop + SE_VIS) seTop = seSel - SE_VIS + 1;
    listMove(SET_LIST, old, seSel, oldTop, seTop);
  } else if (b == BTN_LONG) {
    switch (seSel) {
      case SE_BL: buzzSelect(); enterBright(); return;
      case SE_VOL: buzVol = (buzVol + 1) % BUZ_N; prefs.putUChar("vol", buzVol); buzzSelect(); publishConfig(); break;
      case SE_THEME: setTheme(!darkMode); prefs.putBool("dark", darkMode); buzzSelect(); publishConfig();
              enterSettings(); seSelect(SE_THEME); return;
      case SE_MASC: buzzSelect(); enterMascot(); return;
      case SE_STYLE: buzzSelect(); enterStyle(); return;
      case SE_REST: buzzSelect(); enterRest(false); return;
      case SE_AUTO: autoPanic = !autoPanic; prefs.putBool("auto", autoPanic); buzzSelect(); break;
      case SE_REM: remIdx = (remIdx + 1) % REM_N; prefs.putUChar("rem", remIdx); buzzSelect(); break;
      case SE_UPD: buzzSelect(); enterUpdate(); return;
      case SE_RESET: case SE_CLEAR:
        if (seConfirm != seSel) { seConfirm = seSel; buzzClick(); break; }
        if (seSel == SE_RESET) { hist = AdHistory(); saveHistory(); } else { hlog = HistLog(); saveLog(); }
        seConfirm = -1; buzzEnd(); break;
      case SE_GUIDE: buzzSelect(); enterSetup(0); return;
      default: buzzSelect(); enterMain(); return;
    }
    drawSettingsRow(seSel);
  }
}

// ======================= Luminosita' =======================
// Premi: +5% (dopo 100 riparte dal minimo). Tieni premuto: sale di continuo, si ferma mezzo secondo ogni 25%,
// al massimo (e al minimo) aspetta un secondo e torna indietro. Qui la pressione lunga regola, quindi si esce da soli.
constexpr uint32_t LU_STEP_MS = 40, LU_STOP_MS = 500, LU_END_MS = 1000;
constexpr uint32_t LU_EXIT_MS = 3000, LU_IDLE_MS = 8000;            // uscita: dopo l'ultima pressione / se non si tocca nulla
int8_t luDir = 1; bool luRamp = false, luTouched = false; uint32_t luNext = 0, luIdle = 0; float luShown = 0;
void enterBright() {
  screen = SCR_BRIGHT; cvY = 34;
  luRamp = luTouched = false; luShown = 0;          // l'indicatore sale da zero al valore attuale
  wipe(); luIdle = millis();
  txt("Luminosita'", 14, 15, AL_L, F_SM, 1, COL_ACCENT, 0, 0);
  txt("Premi: +5%", 120, 252, AL_C, F_SM, 1, COL_TEXT, 0, 0);
  txt("Tieni premuto: regola", 120, 276, AL_C, F_SM, 1, COL_TEXT, 0, 0);
  txt("Lascia: salva e torna", 120, 308, AL_C, F_SM, 1, COL_MUTED, 0, 0);
}
void brightTick(BtnEvent b) {
  const uint32_t now = millis();
  if (b == BTN_SHORT) {
    blPct = blPct >= 100 ? BL_MIN : min(100, blPct + 5);
    applyBrightness(); buzzClick(); saveBrightness(); publishConfig();
    luTouched = true; luIdle = now;
  } else if (b == BTN_LONG) { luRamp = luTouched = true; luDir = 1; luNext = now; }
  if (btnHeld) luIdle = now;
  else if (luRamp) { luRamp = false; saveBrightness(); publishConfig(); }
  while (luRamp && (int32_t)(now - luNext) >= 0) {
    if (blPct >= 100) luDir = -1; else if (blPct <= BL_MIN) luDir = 1;
    blPct += luDir;
    if (blPct == 100 || blPct == BL_MIN) { luNext = now + LU_END_MS; buzzClick(); }
    else if (blPct % 25 == 0)            { luNext = now + LU_STOP_MS; buzzClick(); }
    else luNext += LU_STEP_MS;
    applyBrightness();
  }
  if (now - luIdle >= (luTouched ? LU_EXIT_MS : LU_IDLE_MS)) { enterSettings(); seSelect(SE_BL); return; }
  static uint32_t frame = 0; static int num = -1;
  if ((luShown != blPct || num != blPct) && canvasOk() && now - frame >= 16) {
    frame = now; num = blPct;
    luShown = fabsf(blPct - luShown) < 0.4f ? blPct : luShown + (blPct - luShown) * 0.3f;
    renderGauge(luShown / 100.0f, COL_ACCENT);
    char t[8]; snprintf(t, sizeof t, "%d%%", blPct);
    txtG(*canvas, t, 100, 104, AL_C, F_XL, 1, COL_TEXT, 0, 0, COL_BG);
    pushCanvas();
  }
}

// ======================= Scelta della mascotte e del suo stile =======================
bool mascStyle = false;                            // stessa schermata: false = quale mascotte, true = liscio o pixel
void drawMascotName() {
  txt(mascStyle ? (mcPix ? "Pixel" : "Liscio") : MASCOT_NAME[mascot], 120, 48, AL_C, F_MDB, 1, COL_TEXT, 240, 32);
  tft.fillRect(0, 262, 240, 30, COL_BG);
  tft.fillRoundRect(8, 262, 224, 28, 14, COL_CARD);
  char b[32]; if (mascStyle) strcpy(b, mcPix ? "Eccomi a quadretti!" : "Eccomi, tutto curve!"); else snprintf(b, sizeof b, "Ciao, sono %s!", MASCOT_NAME[mascot]);
  txt(b, 120, 276, AL_C, F_SM, 1, COL_TEXT, 0, 0);
  startTalk(b);
}
void mascotScreen() {
  screen = SCR_MASCOT; cvY = 60;
  wipe();
  txt(mascStyle ? "Stile" : "Mascotte", 14, 15, AL_L, F_SM, 1, COL_ACCENT, 0, 0);
  txt("Premi: cambia  Tieni: OK", 120, 308, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  drawMascotName();
}
void enterMascot() { mascStyle = false; mascotScreen(); }
void enterStyle() { mascStyle = true; mascotScreen(); }
void setStyle(bool pix) { mcPix = pix; prefs.putBool("pix", pix); }
void setMascot(uint8_t m) { mascot = m % MASCOT_N; prefs.putUChar("masc", MASCOT_ID[mascot]); }
void mascotTick(BtnEvent b) {
  if (b == BTN_LONG) { buzzSelect(); publishConfig(); enterSettings(); seSelect(mascStyle ? SE_STYLE : SE_MASC); return; }
  if (b == BTN_SHORT) { buzzClick(); if (mascStyle) setStyle(!mcPix); else setMascot(mascot + 1); drawMascotName(); popAt = millis(); }
  if (canvasOk() && mascotDue(MASC_BIG_MS)) {
    static float ring = 0;
    ring += ((mascStyle ? (mcPix + 1) / 2.0f : (mascot + 1) / (float)MASCOT_N) - ring) * 0.25f;
    renderRing(ring, COL_ACCENT);
    const float u = constrain((millis() - popAt) / 450.0f, 0.0f, 1.0f), k = (1 - u) * (1 - u) * cosf(u * 5);
    mascotOnCanvas(100, 1.35f * (1.0f - 0.25f * k), idleBreath(), 0.45f);        // il nuovo personaggio cresce
    pushCanvas();
  }
}

// ======================= Sessione: respiro con la mascotte =======================
const BreathTech *bt = nullptr;
uint8_t phaseIdx, cycleIdx; uint32_t phaseStart, cycleMs;      // phaseStart nel futuro = pausa prima della fase
bool phaseWait = false;
const Phase *shownPh;

inline uint32_t phMs(int i) { return (uint32_t)(bt->ph[i].ms * paceF + 0.5f); }
inline uint32_t gapMs(uint32_t ms) { return adaptive && adCtx == MODE_PANIC ? 0 : ms; }          // nel panico nessuna attesa
// Battito in primo piano negli esercizi: cuore che pulsa + numero grande (y 28..72).
// Colore neutro anche se alto: un numero rosso agiterebbe chi sta gia' male.
int bsBpm = -2, bsHeart = -1, bsSpo2 = -1; bool bsFinger = false;
void bpmStripReset() { bsBpm = -2; bsHeart = -1; }
void bpmStrip() {
  const int b = combinedBpm(); const bool f = anyFinger();
  const int o = b ? combinedSpo2() : 0;
  if (b != bsBpm || (b && o != bsSpo2) || (!b && f != bsFinger)) {
    if (!b || bsBpm <= 0) { tft.fillRect(0, 28, 240, 44, COL_BG); bsHeart = -1; }
    if (b && shareOk(184, 44)) {
      SharedCv c(184, 44); c.fillScreen(COL_BG);
      char t[8]; snprintf(t, sizeof t, "%d", b);
      const int tw = textW(t, F_XL, 1);
      txtG(c, t, 0, 22, AL_L, F_XL, 1, COL_TEXT, 0, 0, COL_BG);
      txtG(c, "BPM", tw + 8, 30, AL_L, F_SM, 1, COL_MUTED, 0, 0, COL_BG);
      if (o) snprintf(t, sizeof t, "%d%%", o); else strcpy(t, "--");      // ossigenazione a destra: indicativa, quindi in colore neutro
      txtG(c, t, 180, 12, AL_R, F_MDB, 1, o ? COL_TEXT : COL_MUTED, 0, 0, COL_BG);
      txtG(c, "SpO2", 180, 34, AL_R, F_SM, 1, COL_MUTED, 0, 0, COL_BG);
      c.push(56, 28);
    } else txt(f ? "Ascolto il battito..." : "Appoggia il dito", 132, 50, AL_C, F_SM, 1, COL_MUTED, 0, 0);
    bsBpm = b; bsFinger = f; bsSpo2 = o;
  }
  int r = 7;
  if (b) {
    const uint32_t per = 60000UL / b; const float ph = (float)(millis() % per) / per;
    if (ph < 0.18f) r = 7 + (int)(2.4f * sinf(ph / 0.18f * 3.14159f) + 0.5f);
  }
  if (r != bsHeart && heartCv && heartCv->getBuffer()) {
    heartCv->fillScreen(COL_BG);
    drawHeartIcon(*heartCv, HEART_W / 2, 20, r, b ? techColor(tech) : COL_CARD_HI);
    tft.drawRGBBitmap(b ? 0 : 6, 28, heartCv->getBuffer(), HEART_W, HEART_H);
    bsHeart = r;
  }
}
// Riga in basso: istruzione successiva con i suoi secondi
void footLine(const char *t, uint16_t c) {
  if (emergencyActive) return;
  tft.fillRect(0, 298, 240, 22, COL_BG);           // 22: anche le code di p e g
  fadeText(TF_FOOT, t, 120, 309, F_SM, COL_BG, c);
}
void nextLine(const char *s, int sec) {
  char t[48];
  if (!s) strcpy(t, "Poi: fine");
  else if (sec) snprintf(t, sizeof t, "Poi: %s, %d s", s, sec);
  else snprintf(t, sizeof t, "Poi: %s", s);
  footLine(t, COL_MUTED);
}
void nextPhaseLine() {
  const uint8_t k = (phaseIdx + 1) % bt->n;
  const bool last = !k && !adaptive && cycleIdx + 1 >= bt->cycles;
  nextLine(last ? nullptr : bt->ph[k].label, (phMs(k) + 999) / 1000);
}
void stopHint() { txt("Tieni: stop", 12, 15, AL_L, F_SM, 1, COL_MUTED, 0, 0); }
// Agitazione mostrata negli esercizi: mai oltre 0.6, per non mettere davanti a chi sta male una faccia spaventata
inline float sessionMood(float prog) { return 0.6f * (1.0f - constrain(prog * 1.25f, 0.0f, 1.0f)); }

float ringF = 0;                                  // avanzamento mostrato: insegue quello vero senza scatti
void enterBreath() {
  const bool same = screen == SCR_READY || screen == SCR_WAIT;      // stessa disposizione: la mascotte resta dov'e'
  screen = SCR_BREATH; cvY = 72;
  if (same) { fadeTextStop(); tft.fillRect(0, 270, 240, 50, COL_BG); bsHeart = -1; }
  else { wipe(false); bpmStripReset(); }
  ringF = 0;
  bt = &BREATH[tech - 1];
  phaseIdx = 0; cycleIdx = 0; phaseStart = millis(); shownPh = nullptr; phaseWait = false;
  cycleMs = 0;
  for (int i = 0; i < bt->n; i++) cycleMs += phMs(i) + gapMs(PHASE_GAP_MS);
  stopHint();
}

float adaptiveProgress() {              // 0..1: avvicinamento al BPM obiettivo (o al tempo massimo)
  const float el = (millis() - sessStart) / 1000.0f;
  if (startBpm > 0 && smoothBpm > 0) {
    float tg = adTargetBpm((float)startBpm, (float)restBpm);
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
  int32_t el = (int32_t)(now - phaseStart);          // negativo durante la pausa
  if (el >= (int32_t)pms) {
    phaseStart += pms + gapMs(PHASE_GAP_MS);
    if (++phaseIdx >= bt->n) {
      phaseIdx = 0; cycleIdx++;
      if (adaptive) { if (adaptiveShouldEnd()) { endSession(true); return; } }
      else if (cycleIdx >= bt->cycles) { endReason = 0; endSession(true); return; }
    }
    shownPh = nullptr;
    phaseWait = gapMs(PHASE_GAP_MS) > 0;
    if (!phaseWait) buzzPhase();
    return;
  }
  if (phaseWait && el >= 0) { phaseWait = false; buzzPhase(); fadeText(TF_LABEL, p.label, 120, 283, F_MD, COL_MUTED, COL_TEXT, 200); }     // fine pausa: suono e scritta piena
  if (el < 0) el = 0;
  static uint32_t lastFrame = 0;
  if (now - lastFrame < 33) return;
  lastFrame = now;
  float t = (float)el / pms;
  float e = t * t * (3.0f - 2.0f * t);
  float scale = p.from + (p.to - p.from) * e;
  float prog;
  if (adaptive) prog = ringF += (adaptiveProgress() - ringF) * 0.06f;
  else {
    uint32_t before = 0;
    for (int i = 0; i < phaseIdx; i++) before += phMs(i) + gapMs(PHASE_GAP_MS);
    prog = ((float)cycleIdx * cycleMs + before + el) / ((float)bt->cycles * cycleMs - gapMs(PHASE_GAP_MS));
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
  ledGreen(!phaseWait && p.to < p.from ? (1.0f - scale) * 0.8f : 0.0f);            // verdi = espirazione
#endif
  if (&p != shownPh) {
    tft.fillRect(0, 270, 240, 29, COL_BG);        // comprende le code di p e g
    fadeText(TF_LABEL, p.label, 120, 283, F_MD, COL_BG, phaseWait ? COL_MUTED : COL_TEXT);      // spenta = sta per iniziare
    nextPhaseLine();
    shownPh = &p;
  }
}

// ======================= Emergenza =======================
void drawEmergencyBanner() {
  const uint16_t c = emergencySent ? COL_ALERT : COL_WARN;
  tf[TF_FOOT].on = false;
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
  if (emergencySent) drawEmergencyBanner(); else enterHelp();         // senza telefono: messaggio per chi e' vicino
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
  if (!bleSendEvent(p, 1)) return;
  emergencySent = true;
  if (screen == SCR_HELP) txt("App avvisata", 120, 286, AL_C, F_SM, 1, COL_OK, 240, 24); else drawEmergencyBanner();
}
// Scheda da mostrare a chi e' vicino: funziona anche senza app
uint32_t helpAt = 0;
void enterHelp() {
  helpAt = millis();
  screen = SCR_HELP; ledsOff();
  wipe(false);
  tft.fillRoundRect(10, 32, 220, 62, 16, COL_ALERT);
  txt("HO BISOGNO", 120, 51, AL_C, F_MDB, 1, onColor(COL_ALERT), 0, 0);
  txt("DI AIUTO", 120, 77, AL_C, F_MDB, 1, onColor(COL_ALERT), 0, 0);
  drawLines("E' un attacco di panico.\nResta con me,\nparlami piano,\nrespira con me.", 120, 151, F_SM, COL_TEXT);
  drawLines("Dolore al petto o\nsvenimento: chiama il 112", 120, 244, F_SM, COL_WARN);
  txt("Premi: torna al respiro", 120, 309, AL_C, F_SM, 1, COL_MUTED, 0, 0);
}
void helpTick(BtnEvent b) {
  emergencyTick();
  if (b == BTN_LONG) { endSession(false); return; }
  if (b == BTN_SHORT && millis() - helpAt > 2000) { buzzClick(); enterBreath(); drawEmergencyBanner(); }   // chi preme a raffica non deve chiuderla
}

// ======================= Sessione: passi guidati =======================
const PromptTech *pr = nullptr;
uint8_t stepIdx; uint32_t stepStart; int lastW, shownSec; bool stepWait = false;      // stepStart nel futuro = pausa prima del passo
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
void stepSeconds(int sec) {                      // secondi rimasti, a destra della mascotte
  if (sec == shownSec) return;
  char t[8]; snprintf(t, sizeof t, "%d", sec);
  txt(t, 204, 244, AL_C, F_XL, 1, stepWait ? COL_MUTED : COL_TEXT, 66, 40);
  shownSec = sec;
}
void showStep(bool wait) {
  const Step &s = pr->steps[stepIdx];
  drawDots();
  speech(92, 104);                                 // fumetto: il passo lo dice la mascotte
  stepWait = wait; shownSec = -1;
  fadeText(TF_MAIN, s.text, 120, 144, F_MD, COL_CARD, wait ? COL_MUTED : COL_TEXT);        // spenta = sta per iniziare
  startTalk(s.text);
  tft.fillRect(171, 222, 69, 62, COL_BG);
  if (s.sec) { stepSeconds(s.sec); txt("sec", 204, 274, AL_C, F_SM, 1, COL_MUTED, 0, 0); }
  const bool last = stepIdx + 1 >= pr->n;
  nextLine(last ? nullptr : pr->steps[stepIdx + 1].brief, last ? 0 : pr->steps[stepIdx + 1].sec);
  tft.fillRect(30, 292, 180, 6, COL_BG);
  if (s.sec) tft.fillRoundRect(34, 292, 172, 6, 3, COL_TRACK);
  stepStart = millis() + (wait ? STEP_GAP_MS : 0); lastW = 0;
}
void nextStep() {
  if (++stepIdx >= pr->n) { endReason = 0; endSession(true); } else { const bool w = gapMs(STEP_GAP_MS) > 0; if (!w) buzzPhase(); showStep(w); }
}
void enterPrompt() {
  screen = SCR_PROMPT;
  pr = promptFor(tech); stepIdx = 0;
  wipe();
  bpmStripReset();
  stopHint();
  drawLines("Premi:\navanti", 36, 250, F_SM, COL_MUTED);
  showStep(false);
  ledsOff();
}
void tickPrompt() {
  if (mascotDue(MASC_MS)) mascotBox(70, 207, 100, 82, 0.70f, idleBreath(), sessionMood(stepIdx / (float)pr->n + 0.1f));
  const Step &s = pr->steps[stepIdx];
  if (stepWait) {
    if ((int32_t)(millis() - stepStart) < 0) return;
    stepWait = false; shownSec = -1; buzzPhase();
    fadeText(TF_MAIN, s.text, 120, 144, F_MD, COL_MUTED, COL_TEXT, 200);
  }
  if (!s.sec) return;
  uint32_t el = millis() - stepStart;
  if (el >= (uint32_t)s.sec * 1000) { nextStep(); return; }
  stepSeconds((int)((s.sec * 1000UL - el + 999) / 1000));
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
  mascotOnCanvas(90, 1.12f, max(smooth01(k), idleBreath() * 0.5f), sessionMood((millis() - sessStart) / (float)COUNT_MAX_MS));
  char buf[10]; snprintf(buf, sizeof buf, "%d su 10", countVal);
  txtG(*canvas, buf, 100, 180, AL_C, F_MDB, 1, COL_TEXT, 0, 0, COL_BG);
  pushCanvas();
}
void enterCount() {
  screen = SCR_COUNT; countVal = 1; cvY = 72; countAt = millis() - 2000;
  wipe();
  bpmStripReset();
  txt("Premi quando espiri", 120, 285, AL_C, F_SM, 1, COL_TEXT, 0, 0);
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
uint32_t sumAt = 0; int sumShown = 0;
void cardText(const char *s, int x, int y, int w, int h, const GFXfont *f, uint16_t fg) {      // testo che cambia sopra una scheda
  if (!shareOk(w, h)) return;
  SharedCv c(w, h); c.fillScreen(COL_CARD);
  txtG(c, s, w / 2, h / 2, AL_C, f, 1, fg, 0, 0, COL_CARD); c.push(x, y);
}
void summaryTick() {                              // il battito finale parte da quello iniziale e scorre fino al suo valore
  if (!sumAt) return;
  const float e = smooth01((millis() - sumAt - 250.0f) / 900.0f);
  const int v = startBpm + (int)lroundf((lastBpm - startBpm) * e);
  if (v != sumShown || e >= 1.0f) {
    char t[16]; snprintf(t, sizeof t, "%d", v); cardText(t, 129, 176, 96, 40, F_XL, COL_TEXT);
    snprintf(t, sizeof t, "%+d BPM", v - startBpm); cardText(t, 120, 249, 104, 28, F_MDB, lastBpm < startBpm ? COL_OK : COL_WARN);
    sumShown = v;
  }
  if (e >= 1.0f) sumAt = 0;
}
void enterSummary() {
  sumAt = 0;
  screen = SCR_SUMMARY; ledsOff();
  wipe();
  const bool haveBpm = startBpm && lastBpm;
  say(100, 40, 134, 60, haveBpm && restBpm && lastBpm <= restBpm + 8 ? "Quasi come\na riposo!" : haveBpm && lastBpm < startBpm ? "Il battito\ne' sceso!" : (adaptive && endReason == 2 ? "Un passo\nalla volta" : "Fatto!\nOttimo lavoro"));
  char buf[40];
  snprintf(buf, sizeof buf, "%s  %lu:%02lu", NAMES[tech - 1], (unsigned long)(sessDur / 60), (unsigned long)(sessDur % 60));
  txt(buf, 120, 121, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  if (adaptive) {
    if (endReason == 1) txt("Il cuore si e' calmato", 120, 141, AL_C, F_SM, 1, COL_OK, 0, 0);
    else if (startBpm && lastBpm) txt("Per ora basta cosi'", 120, 141, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  }
  if (startBpm && lastBpm) {
    int delta = lastBpm - startBpm;
    statTile(9, 152, 108, 84, "Inizio", startBpm);
    statTile(123, 152, 108, 84, "Fine", startBpm);        // summaryTick() lo porta al valore finale
    tft.fillRoundRect(9, 242, 222, 42, 14, COL_CARD);
    txt("Differenza", 24, 263, AL_L, F_SM, 1, COL_MUTED, 0, 0);
    sumShown = startBpm; sumAt = millis(); (void)delta;
  } else {
    tft.fillRoundRect(9, 156, 222, 110, 14, COL_CARD);
    drawLines("Stavolta non ho\nsentito il battito", 120, 211, F_MD, COL_MUTED);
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
    if (smoothBpm <= adTargetBpm((float)startBpm, (float)restBpm)) { if (!belowSince) belowSince = now; }
    else belowSince = 0;
  }
}

// L'esercizio vero e proprio. Il tempo si conta da qui: la pausa iniziale non entra nella durata.
void beginExercise() {
  buzzStart();
  if (tech <= 5)      enterBreath();
  else if (tech == 9) enterCount();
  else                enterPrompt();
  sessStart = millis();
}
// Pausa per mettersi comodi. Le pressioni brevi si ignorano, quella lunga annulla.
uint32_t readyAt = 0;
void enterReady() {
  screen = SCR_READY; cvY = 72;
  ledsOff(); wipe(); bpmStripReset(); readyAt = millis();
  txt("Preparati...", 120, 283, AL_C, F_MD, 1, COL_TEXT, 0, 0);
  txt(NAMES[tech - 1], 120, 309, AL_C, F_SM, 1, techColor(tech), 0, 0);
}
void readyTick(BtnEvent b) {
  if (b == BTN_LONG) { endSession(false); return; }
  if (millis() - readyAt >= READY_MS) { beginExercise(); return; }
  if (canvasOk() && mascotDue(MASC_BIG_MS)) {
    renderRing(1.0f - (millis() - readyAt) / (float)READY_MS, techColor(tech));      // si svuota: mostra quanto manca
    mascotOnCanvas(92, 1.32f, 0.0f, 0.6f);        // ferma: il respiro da seguire inizia con l'esercizio
    pushCanvas();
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
  if (adapt && ctx == MODE_PANIC) beginExercise(); else enterReady();   // nel panico si parte subito
  bleNotifyStatus();
}
void endSession(bool completed) {
  if (screen == SCR_READY) {                       // annullato prima di iniziare: non e' una sessione, non si registra
    devState = ST_IDLE; activeTechnique = 0;
    bleNotifyStatus(); enterMain(); return;
  }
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
  if (sessDur >= 15) {
    hlAdd(hlog, HistRec{tech, (uint8_t)(adaptive ? adCtx + 1 : 0), (uint8_t)startBpm, (uint8_t)lastBpm, (uint16_t)(sessDur > 65535 ? 65535 : sessDur)});
    saveLog();
  }
  if (completed) { buzzEnd(); enterSummary(); } else enterMain();
}
void startMode(uint8_t m) {
  cancelAutoStart();
  switch (m) {
    case MODE_PANIC: enterWait(); break;
    case MODE_ANXIETY: { int id = adChoose(hist, m, rng); startSession((uint8_t)id, true, m); break; }
    case MODE_STRESS: enterStress(); break;
    default: enterPulse(); break;
  }
}

// ======================= Panico: attesa del primo battito =======================
// L'esercizio parte appena c'e' il primo BPM. Mai bloccarsi: chi sta male potrebbe non riuscire a tenere il dito.
constexpr uint32_t WAIT_NOFINGER_MS = 20000, WAIT_FINGER_MS = 35000;
uint32_t waitAt = 0;
void enterWait() {
  screen = SCR_WAIT; cvY = 72; tech = 4;           // colore neutro finche' non si sceglie la tecnica
  ledsOff(); wipe(); bpmStripReset(); waitAt = millis();
  txt("Respira piano", 120, 283, AL_C, F_MD, 1, COL_TEXT, 0, 0);
  txt("Premi: inizia subito", 120, 309, AL_C, F_SM, 1, COL_MUTED, 0, 0);
}
void beginPanic() { startSession((uint8_t)adChoose(hist, MODE_PANIC, rng), true, MODE_PANIC); }
void waitTick(BtnEvent b) {
  if (b == BTN_LONG) { buzzSelect(); enterMain(); return; }
  if (b == BTN_SHORT) { beginPanic(); emergencyPress(); return; }      // conta gia' come prima delle 4 pressioni di aiuto
  if (combinedBpm() || (!s1.ok && !s2.ok) || millis() - waitAt > (anyFinger() ? WAIT_FINGER_MS : WAIT_NOFINGER_MS)) { beginPanic(); return; }
  if (canvasOk() && mascotDue(MASC_BIG_MS)) {
    renderRing(0, COL_TRACK);
    mascotOnCanvas(92, 1.32f, idleBreath(), 0.45f);
    ledBlue(idleBreath() * 0.6f);
    pushCanvas();
  }
}

// ======================= Progressi =======================
int hiPage = 0;
inline int hiPages() { return 1 + (hlog.n + 5) / 6; }
void miniTile(int x, int y, const char *v, const char *name, uint16_t c) {
  tft.fillRoundRect(x, y, 108, 54, 14, COL_CARD);
  txt(v, x + 54, y + 18, AL_C, F_MDB, 1, c, 0, 0);
  txt(name, x + 54, y + 40, AL_C, F_SM, 1, COL_MUTED, 0, 0);
}
int bestTech() {                                  // la tecnica che ha funzionato meglio, se provata almeno 2 volte
  int best = 0; float sc = 0;
  for (int c = 0; c < AD_CTX; c++) for (int t = 1; t < AD_TECH; t++)
    if (hist.t[c][t].scored >= 2 && hist.t[c][t].score > sc) { sc = hist.t[c][t].score; best = t; }
  return best;
}
int8_t hiH[12]; uint32_t hiAt = 0;                // altezza delle barre (negativa = nessun calo, 0 = vuota); inizio dell'animazione
void historyBars() {                              // le barre crescono: si aggiunge soltanto, niente da cancellare
  static uint32_t last = 0;
  if (!hiAt || hiPage || millis() - last < 25) return;
  last = millis();
  const float e = smooth01((millis() - hiAt) / 500.0f);
  for (int i = 0; i < 12; i++) {
    const int h = (int)lroundf(abs(hiH[i]) * e);
    if (h > 1) tft.fillRoundRect(22 + (11 - i) * 17, 240 - h, 11, h, h > 6 ? 3 : 1, hiH[i] > 0 ? COL_OK : COL_WARN);
  }
  if (e >= 1.0f) hiAt = 0;
}
void drawHistory() {
  hiAt = 0;
  wipe();
  txt("Progressi", 12, 15, AL_L, F_SM, 1, COL_ACCENT, 0, 0);
  txt(hlog.n ? "Premi: avanti  Tieni: esci" : "Premi: torna al menu", 120, 309, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  if (!hlog.n) {
    tft.fillRoundRect(14, 48, 212, 104, 16, COL_CARD); tft.fillTriangle(110, 151, 130, 151, 120, 162, COL_CARD);
    const char *t = "Ancora vuoto.\nFacciamo il\nprimo respiro?";
    drawLines(t, 120, 100, F_MD, COL_TEXT); startTalk(t);
    return;
  }
  char b[32];
  if (hiPage == 0) {
    int drop = 0; const bool hasDrop = hlDrop(hlog, drop);
    snprintf(b, sizeof b, "%u", hlog.total); miniTile(9, 32, b, "sessioni", COL_TEXT);
    snprintf(b, sizeof b, "%lu min", (unsigned long)((hlog.totalSec + 30) / 60)); miniTile(123, 32, b, "di calma", COL_TEXT);
    if (restBpm) snprintf(b, sizeof b, "%d BPM", restBpm); else strcpy(b, "--"); miniTile(9, 92, b, "a riposo", COL_TEXT);
    if (hasDrop) snprintf(b, sizeof b, "%+d BPM", -drop); else strcpy(b, "--"); miniTile(123, 92, b, "calo medio", hasDrop && drop > 0 ? COL_OK : COL_TEXT);
    // calo del battito nelle ultime 12 sessioni, dalla piu' vecchia alla piu' recente
    tft.fillRoundRect(9, 152, 222, 98, 14, COL_CARD);
    txt("Quanto cala il battito", 120, 166, AL_C, F_SM, 1, COL_MUTED, 0, 0);
    int mx = 10, any = 0;
    for (int i = 0; i < hlog.n && i < 12; i++) if (hlog.r[i].start && hlog.r[i].end) { any++; mx = max(mx, hlog.r[i].start - hlog.r[i].end); }
    memset(hiH, 0, sizeof hiH);
    for (int i = 0; i < 12; i++) {
      const int x = 22 + (11 - i) * 17, y0 = 240;
      if (i >= hlog.n || !hlog.r[i].start || !hlog.r[i].end) { tft.fillRoundRect(x, y0 - 3, 11, 3, 1, COL_TRACK); continue; }
      hiH[i] = hlog.r[i].start > hlog.r[i].end ? max(4, (hlog.r[i].start - hlog.r[i].end) * 58 / mx) : -4;
    }
    hiAt = millis();
    if (!any) txt("Tieni il dito sul sensore", 120, 208, AL_C, F_SM, 1, COL_MUTED, 0, 0);
    const int best = bestTech();
    txt(best ? "Ti aiuta di piu':" : "Con altre sessioni capiro'", 120, 264, AL_C, F_SM, 1, COL_MUTED, 0, 0);
    txt(best ? NAMES[best - 1] : "cosa ti aiuta di piu'", 120, 285, AL_C, F_SM, 1, best ? techColor(best) : COL_MUTED, 0, 0);
    return;
  }
  for (int k = 0; k < 6; k++) {
    const int i = (hiPage - 1) * 6 + k;
    if (i >= hlog.n) break;
    const HistRec &r = hlog.r[i];
    const int y = 32 + k * 44;
    tft.fillRoundRect(9, y, 222, 40, 12, COL_CARD);
    tft.fillCircle(25, y + 20, 6, r.ctx == 1 ? COL_ALERT : r.ctx == 2 ? COL_WARN : COL_VIOLET);
    txt(NAMES[r.tech - 1], 40, y + 10, AL_L, F_SM, 1, COL_TEXT, 0, 0);
    snprintf(b, sizeof b, "%u:%02u", r.dur / 60, r.dur % 60); txt(b, 40, y + 30, AL_L, F_SM, 1, COL_MUTED, 0, 0);
    if (r.start && r.end) { snprintf(b, sizeof b, "%d > %d BPM", r.start, r.end); txt(b, 222, y + 30, AL_R, F_SM, 1, r.end < r.start ? COL_OK : COL_MUTED, 0, 0); }
  }
}
void enterHistory() { screen = SCR_HISTORY; hiPage = 0; ledsOff(); drawHistory(); }
void historyTick(BtnEvent b) {
  if (b == BTN_LONG || (b == BTN_SHORT && !hlog.n)) { buzzSelect(); enterMain(); return; }
  if (b == BTN_SHORT) { buzzClick(); hiPage = (hiPage + 1) % hiPages(); drawHistory(); }
  historyBars();
  if (!hlog.n && mascotDue(MASC_MS)) mascotBox(65, 170, 110, 106, 0.86f, idleBreath(), 0.2f);
}

// ======================= Battito a riposo =======================
RestMeter rest; bool restSetup = false; uint8_t restPhase = 0;        // 0 spiegazione, 1 misura, 2 risultato
uint32_t restSec = 0; const char *restLabel = nullptr; int restShown = -1;
void bigBubble(const char *t) {                   // fumetto grande con la mascotte sotto (riquadro mascotBox 65,158)
  speech(34, 108);
  fadeText(TF_MAIN, t, 120, 88, F_MD, COL_CARD, COL_TEXT); startTalk(t);
}
void footer(const char *t) { txt(t, 120, 309, AL_C, F_SM, 1, COL_MUTED, 240, 20); }
void restDraw() {
  wipe();
  txt("A riposo", 12, 15, AL_L, F_SM, 1, COL_ACCENT, 0, 0);
  if (restPhase == 0) {
    bigBubble("Conosciamoci:\nascolto il cuore\na riposo");
    drawLines("Siediti con calma. Dura un\nminuto, dito sul sensore", 120, 272, F_SM, COL_MUTED);
    footer("Premi: inizia  Tieni: salta");
  } else if (restPhase == 1) {
    cvY = 72; bpmStripReset(); restLabel = nullptr; footer("Tieni premuto: salta");
  } else {
    char b[8]; snprintf(b, sizeof b, "%d", rest.value());
    txt("Il tuo battito e'", 120, 60, AL_C, F_MD, 1, COL_TEXT, 0, 0);
    txt(b, 120, 104, AL_C, F_XL, 1, COL_ACCENT, 0, 0);
    txt("BPM", 120, 138, AL_C, F_SM, 1, COL_MUTED, 0, 0);
    drawLines(rest.value() > 100 ? "Un po' alto: se vuoi,\nripeti piu' tardi" : "Cosi' capisco quando\nil cuore si e' calmato", 120, 272, F_SM, COL_MUTED);
    footer("Premi: ripeti  Tieni: salva");
  }
}
void enterRest(bool fromSetup) { screen = SCR_REST; restSetup = fromSetup; restPhase = 0; tech = 4; ledsOff(); restDraw(); }
void restExit() { ledsOff(); if (restSetup) enterSetup(SU_AUTO); else { enterSettings(); seSelect(SE_REST); } }
void restTick(BtnEvent b) {
  if (b == BTN_LONG) {
    buzzSelect();
    if (restPhase == 2) { restBpm = constrain(rest.value(), 35, 130); prefs.putUChar("rest", (uint8_t)restBpm); }
    restExit(); return;
  }
  if (b == BTN_SHORT && restPhase != 1) { buzzClick(); rest = RestMeter(); restSec = millis(); restPhase = 1; restDraw(); return; }
  if (restPhase != 1) { if (mascotDue(MASC_MS)) mascotBox(65, 158, 110, 90, 0.76f, idleBreath(), 0.2f); return; }
  bpmStrip();
  if (millis() - restSec >= 1000) { restSec = millis(); rest.add(combinedBpm()); }       // senza dito il conteggio si ferma, non riparte
  const char *l = combinedBpm() ? "Respira come sempre" : anyFinger() ? "Ti ascolto..." : "Appoggia il dito";
  if (l != restLabel) { restLabel = l; tft.fillRect(0, 270, 240, 29, COL_BG); txt(l, 120, 283, AL_C, F_MD, 1, COL_TEXT, 0, 0); }
  if (rest.done()) { restPhase = 2; buzzEnd(); restDraw(); return; }
  if (canvasOk() && mascotDue(MASC_BIG_MS)) {
    renderRing(rest.n / (float)REST_N, COL_ACCENT);
    mascotOnCanvas(100, 1.35f, 0.5f, 0.2f);         // ferma: qui non deve guidare il respiro
    pushCanvas();
  }
}

// ======================= Configurazione iniziale =======================
// Una pagina per volta. Le prime due insegnano il pulsante facendolo usare. "Dopo" la ripropone alla prossima accensione.
uint8_t suStep = 0;
const char *SU_TEXT[SU_N] = {
  "Ciao!\nIo sono Calmami.\nIniziamo?", "Ho un solo\npulsante.\nPremilo!", "Perfetto!\nOra tienilo\npremuto",
  "Chi ti fa\ncompagnia?", "Meglio scuro\no chiaro?", "Vedi bene\nlo schermo?", "Ti piacciono\ni suoni?",
  "Ascolto il cuore\ne respiriamo\ninsieme", "Rallentiamo\nun po' alla\nvolta", "Scegli tu tra\ndieci esercizi", "Misuro battito\ne ossigeno",
  "Nel panico e\nnell'ansia imparo\ncosa ti calma", "", "Se mi accendi,\navvio l'aiuto\nper il panico?", "Serve aiuto?\nNel panico premi\n4 volte", "Tutto pronto!\nSono qui\nquando vuoi"};
void setupValue() {                               // valore scelto o nome della modalita', sotto la mascotte
  char v[20] = ""; uint16_t c = COL_ACCENT;
  switch (suStep) {
    case SU_MASC:   snprintf(v, sizeof v, "%s", MASCOT_NAME[mascot]); break;
    case SU_THEME:  strcpy(v, darkMode ? "Scuro" : "Chiaro"); break;
    case SU_BRIGHT: snprintf(v, sizeof v, "%d%%", blPct); break;
    case SU_SOUND:  snprintf(v, sizeof v, "%s", VOL_NAME[buzVol]); break;
    case SU_YOURS:  strcpy(v, "Make it yours"); break;
    case SU_AUTO:   strcpy(v, autoPanic ? "Si'" : "No"); break;
    default: if (suStep >= SU_MODE0 && suStep < SU_MODE0 + 4) { snprintf(v, sizeof v, "%s", MODE_NAME[suStep - SU_MODE0]); c = modeColor(suStep - SU_MODE0); }
  }
  if (!shareOk(240, 34)) return;
  const int w = textW(v, F_MDB, 1) + 32;
  SharedCv g(240, 34); g.fillScreen(COL_BG);
  if (v[0]) { g.fillRoundRect(120 - w / 2, 2, w, 30, 15, c); txtG(g, v, 120, 17, AL_C, F_MDB, 1, onColor(c), 0, 0, COL_BG); }
  g.push(0, 260);
}
float suBar = 0;                                  // avanzamento mostrato nella linea sotto il titolo
void setupBar() {
  static uint32_t last = 0;
  const float to = 216.0f * (suStep + 1) / SU_N;
  if (suBar == to || millis() - last < 16) return;
  last = millis();
  suBar = fabsf(to - suBar) < 0.6f ? to : suBar + (to - suBar) * 0.2f;
  const int w = (int)suBar;
  tft.fillRect(12, 28, w, 2, COL_ACCENT); tft.fillRect(12 + w, 28, 216 - w, 2, COL_TRACK);
}
// full = tutta la schermata. Tra una pagina e l'altra si cambiano solo fumetto, valore e comandi: la mascotte non sparisce.
void setupDraw(bool full) {
  if (full) { wipe(); suBar = 0; } else { fadeTextStop(); tft.fillRect(0, 249, 240, 49, COL_BG); popAt = millis(); }
  char p[12]; snprintf(p, sizeof p, "%d di %d", suStep + 1, (int)SU_N);
  txt(p, 12, 14, AL_L, F_SM, 1, COL_MUTED, 100, 22);
  bigBubble(SU_TEXT[suStep]);
  setupValue();
  if (suStep == SU_HELP) drawLines("Avviso l'app o mostro un\nmessaggio a chi e' vicino", 120, 274, F_SM, COL_MUTED);
  const bool choice = (suStep >= SU_MASC && suStep <= SU_SOUND) || suStep == SU_AUTO;
  footer(suStep == SU_HELLO ? "Premi: si'  Tieni: dopo" : suStep == SU_PRESS ? "Premi una volta" : suStep == SU_HOLD ? "Tieni premuto un secondo"
         : choice ? "Premi: cambia  Tieni: OK" : suStep == SU_DONE ? "Premi per finire" : "Premi: avanti");
}
void enterSetup(uint8_t step) {
  bootAutoPending = false;
  if (step == SU_REST) { enterRest(true); return; }
  const bool full = screen != SCR_SETUP;
  screen = SCR_SETUP; suStep = step; ledsOff(); setupDraw(full);
}
void setupNext() {
  if (suStep == SU_DONE) { setupDone = true; prefs.putBool("setup", true); buzzEnd(); enterMain(); }
  else enterSetup(suStep + 1);
}
void setupTick(BtnEvent b) {
  if (b == BTN_NONE) {
    const bool done = suStep == SU_DONE;
    setupBar();
    if (mascotDue(MASC_MS)) mascotBox(65, 158, 110, 90, 0.72f * popScale(0.07f), idleBreath(), done ? 0.1f : 0.45f);
    return;
  }
  const bool s = b == BTN_SHORT;
  switch (suStep) {
    case SU_HELLO: if (s) { buzzClick(); setupNext(); } else { buzzSelect(); enterMain(); } return;
    case SU_PRESS: if (s) { buzzClick(); setupNext(); } return;
    case SU_HOLD:  if (!s) { buzzSelect(); setupNext(); } return;
    case SU_MASC:  if (s) setMascot(mascot + 1); break;
    case SU_THEME: if (s) { setTheme(!darkMode); prefs.putBool("dark", darkMode); } break;
    case SU_BRIGHT: if (s) { blNextPreset(); fadeLight((float)blPct, 250); saveBrightness(); } break;
    case SU_SOUND: if (s) { buzVol = (buzVol + 1) % BUZ_N; prefs.putUChar("vol", buzVol); } break;
    case SU_AUTO:  if (s) { autoPanic = !autoPanic; prefs.putBool("auto", autoPanic); } break;
    default: buzzClick(); setupNext(); return;
  }
  if (!s) { buzzSelect(); setupNext(); return; }
  buzzClick(); publishConfig();
  if (suStep == SU_THEME) setupDraw(true); else { setupValue(); popAt = millis(); }
}
// Prima schermata dopo l'accensione
void bootStart() {
  bootAutoPending = autoPanic && setupDone;
  if (!setupDone) enterSetup(SU_HELLO); else enterMain();
}

// ======================= Istruzioni di aggiornamento =======================
// L'aggiornamento parte dall'app (bleota.h); questa schermata dice solo come fare e intanto accetta la richiesta.
void enterUpdate() {
  cancelAutoStart();
  screen = SCR_UPDATE;
  buzzerOff(); ledsOff(); wipe();
  txt("Aggiornamento", 14, 15, AL_L, F_SM, 1, COL_ACCENT, 0, 0);
  tft.fillRoundRect(14, 48, 212, 104, 16, COL_CARD);
  tft.fillTriangle(110, 151, 130, 151, 120, 162, COL_CARD);
  const char *t = "Apri l'app, poi\nImpostazioni e\nFirmware";
  drawLines(t, 120, 100, F_MD, COL_TEXT); startTalk(t);
  txt("Versione " FW_VERSION, 120, 284, AL_C, F_SM, 1, COL_MUTED, 0, 0);
  txt("Premi per tornare", 120, 308, AL_C, F_SM, 1, COL_MUTED, 0, 0);
}
void updateTick(BtnEvent b) {
  if (b != BTN_NONE) { buzzClick(); enterMain(); return; }
  if (mascotDue(MASC_MS)) mascotBox(65, 166, 110, 106, 0.86f, idleBreath(), 0.45f);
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
  buzzerOff(); ledsOff(); wipe();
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
  if (mascotDue(otaState == OTA_RECV ? 160 : MASC_MS))
    mascotBox(70, 158, 100, 96, 0.78f, idleBreath(), otaState == OTA_DONE ? 0.1f : 0.45f);
  if (boDoneAt && millis() - boDoneAt > 2000) ESP.restart();
}
// Richiesta dell'app: accettata solo fuori dagli esercizi e con batteria sufficiente
void handleOtaRequest() {
  if (!otaReqNew || screen == SCR_BLEOTA) return;
  if (devState == ST_SESSION || screen == SCR_WAIT) { otaRefuse(OE_BUSY); return; }
  if (batteriaOK && batteriaPercento < OTA_MIN_BATT && !inCarica && !alimentatoUSB) { otaRefuse(OE_BATTERY); return; }
  enterBleOta();
}

// ======================= Comandi BLE =======================
void handleCommands() {
  if (pendingCmd < 0) return;
  int16_t c = pendingCmd; uint8_t p = pendingParam;
  pendingCmd = -1;
  if (screen == SCR_BLEOTA || screen == SCR_SETUP || screen == SCR_REST) return;
  cancelAutoStart();
  switch (c) {
    case 0x01: startSession(p, false, 0); break;                          // tecnica p, ritmo standard
    case 0x02: if (devState == ST_SESSION) endSession(false); else if (screen == SCR_WAIT) enterMain(); break;
    case 0x03: if ((p == 1 || p == 2) && devState == ST_IDLE) startMode(p == 1 ? MODE_PANIC : MODE_ANXIETY); break;
    case 0x10: if (screen == SCR_MAIN) enterUpdate(); break;
    case 0x20: hist = AdHistory(); saveHistory(); buzzEnd(); break;       // azzera "make it yours"
  }
}
// Impostazioni scritte dall'app: [luminosita' 0-4, volume 0-3, tema 0/1, codice mascotte MASCOT_ID, stile 0/1 (assenti = invariati)]
void handleConfig() {
  if (!pendingCfg) return;
  uint8_t bl = pendingCfgVal[0], vol = pendingCfgVal[1], dk = pendingCfgVal[2], ms = pendingCfgVal[3], st = pendingCfgVal[4];
  pendingCfg = false;
  if (bl >= BL_N || vol >= BUZ_N || dk > 1) return;
  if (bl != blNearest()) { blPct = BL_LEVELS[bl]; saveBrightness(); }      // stesso livello: resta il valore fine scelto sul dispositivo
  buzVol = vol;
  prefs.putUChar("vol", buzVol); prefs.putBool("dark", dk == 1);
  if (dimmed) wakeScreen(); else fadeLight((float)blPct, 300);
  const uint8_t mi = mascotFromId(ms);
  if (mi < MASCOT_N && mi != mascot) {
    setMascot(mi);
    if (screen == SCR_MAIN && !bootAutoPending) mainSay("Eccomi!", 4000);
    else if (screen == SCR_SETTINGS) drawSettingsRow(SE_MASC);
    else if (screen == SCR_MASCOT) drawMascotName();
  }
  if (st <= 1 && (st == 1) != mcPix) {
    setStyle(st == 1); popAt = millis();
    if (screen == SCR_SETTINGS) drawSettingsRow(SE_STYLE); else if (screen == SCR_MASCOT && mascStyle) drawMascotName();
  }
  if ((dk == 1) != darkMode) {
    if (screen == SCR_MAIN || screen == SCR_SETTINGS || screen == SCR_PULSE || screen == SCR_STRESS || screen == SCR_MASCOT || screen == SCR_BRIGHT || screen == SCR_UPDATE || screen == SCR_HISTORY || screen == SCR_SETUP) {
      setTheme(dk == 1);
      if (screen == SCR_SETTINGS) enterSettings(); else if (screen == SCR_MASCOT) mascotScreen(); else if (screen == SCR_BRIGHT) enterBright(); else if (screen == SCR_UPDATE) enterUpdate(); else if (screen == SCR_HISTORY) enterHistory(); else if (screen == SCR_SETUP) setupDraw(true); else if (screen == SCR_PULSE) enterPulse();
      else if (screen == SCR_STRESS) enterStress(); else enterMain();
    } else { themePending = true; themeWant = (dk == 1); }       // si applica al ritorno al menu
  }
  // Conferma all'app i valori applicati. Una mascotte tolta si conferma com'e': l'app fino alla 1.0 la riscriverebbe all'infinito.
  const bool gone = ms == 0 || ms == 1 || ms == 3;
  bleSetConfig(blNearest(), buzVol, dk, gone ? ms : MASCOT_ID[mascot], mcPix);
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
  fadeLight((float)blPct, 700);                    // si accende piano
}

// Entrata in scena all'accensione: occupa l'attesa che serve comunque ai sensori per stabilizzarsi
void bootAnimation(uint32_t ms) {
  const uint32_t t0 = millis();
  uint32_t el;
  while ((el = millis() - t0) < ms) {
    lightTick();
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

// Schermate in cui, senza pressioni, lo schermo si attenua. Mai durante esercizi, misure, aiuto e aggiornamento.
bool canDim() {
  switch (screen) {
    case SCR_MAIN:  return !bootAutoPending;
    case SCR_PULSE: return !anyFinger();
    case SCR_REST:  return restPhase != 1;
    case SCR_STRESS: case SCR_SETTINGS: case SCR_MASCOT: case SCR_SUMMARY: case SCR_HISTORY: case SCR_UPDATE: case SCR_SETUP: return true;
    default: return false;
  }
}
void uiLoop(BtnEvent b) {
  bpmTick();
  handleCommands();
  handleConfig();
  handleOtaRequest();
  buzzerTick();
  static bool wakePress = false;                  // la pressione che riaccende lo schermo non fa altro, breve o lunga che sia
  static Screen lastScreen = SCR_MAIN;
  const bool pressed = btnFirm || b != BTN_NONE, awake = pressed || screen != lastScreen || !canDim();
  lastScreen = screen;
  if (awake) lastUse = millis();
  if (dimmed && awake) { wakePress = pressed; wakeScreen(); }
  else if (!dimmed && millis() - lastUse >= IDLE_MS) { dimmed = true; fadeLight(min(DIM_LEVEL, (float)blPct), 900); }
  lightTick();
  if (wakePress) { b = BTN_NONE; if (!btnHeld) wakePress = false; }
  switch (screen) {
    case SCR_MAIN:     mainInput(b); break;
    case SCR_STRESS:   stressInput(b); break;
    case SCR_PULSE:    pulseTick(b); break;
    case SCR_SETTINGS: settingsInput(b); break;
    case SCR_BREATH:
      trackBpm();
      if (b == BTN_SHORT && adaptive && adCtx == 0) emergencyPress();
      emergencyTick();
      if (screen != SCR_BREATH) break;             // la quarta pressione puo' aver aperto la scheda di aiuto
      if (b == BTN_LONG) endSession(false); else tickBreath();
      break;
    case SCR_PROMPT:
      trackBpm();
      if (b == BTN_LONG) endSession(false);
      else if (b == BTN_SHORT) { if (!stepWait) { buzzClick(); nextStep(); } }      // nella pausa non si salta
      else tickPrompt();
      break;
    case SCR_COUNT:
      trackBpm();
      if (b == BTN_LONG) endSession(false);
      else if (millis() - sessStart > COUNT_MAX_MS) { endReason = 0; endSession(true); }
      else if (b == BTN_SHORT) { buzzClick(); countVal = countVal % 10 + 1; countAt = millis(); drawCount(); }
      else if (mascotDue(MASC_BIG_MS)) drawCount();
      break;
    case SCR_SUMMARY:
      if (b != BTN_NONE) { buzzClick(); enterMain(); }
      else { summaryTick(); if (mascotDue(MASC_MS)) mascotBox(4, 28, 86, 84, 0.72f, idleBreath(), 0.1f); }
      break;
    case SCR_READY: readyTick(b); if (screen == SCR_READY) bpmStrip(); break;
    case SCR_WAIT: waitTick(b); if (screen == SCR_WAIT) bpmStrip(); break;
    case SCR_HELP: trackBpm(); helpTick(b); break;
    case SCR_HISTORY: historyTick(b); break;
    case SCR_REST: restTick(b); break;
    case SCR_SETUP: setupTick(b); break;
    case SCR_MASCOT: mascotTick(b); break;
    case SCR_BRIGHT: brightTick(b); break;
    case SCR_UPDATE: updateTick(b); break;
    case SCR_BLEOTA: bleOtaTick(b); break;
  }
  listTick(); fadeTextTick(); holdTick(!wakePress);
  if (screen != SCR_BLEOTA) topBarUpdate();
  if (screen == SCR_BREATH || screen == SCR_PROMPT || screen == SCR_COUNT) bpmStrip();
}
