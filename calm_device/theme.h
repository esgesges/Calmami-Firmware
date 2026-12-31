#pragma once
// Temi (scuro = predefinito, chiaro) e colori per modalita' / tecnica. Tutti i colori sono RGB565.
#include "types.h"

#define RGB565(r,g,b) ((((r)&0xF8)<<8)|(((g)&0xFC)<<3)|((b)>>3))

struct Theme {
  uint16_t bg, card, cardHi, track, text, muted, accent, onAccent, ok, warn, alert, violet;
};

const Theme THEME_DARK = {
  RGB565(8, 11, 20),  RGB565(22, 29, 46),  RGB565(38, 49, 74),  RGB565(34, 43, 64),
  RGB565(236, 241, 250), RGB565(130, 142, 166), RGB565(96, 165, 250), RGB565(8, 11, 20),
  RGB565(52, 211, 153), RGB565(251, 191, 36), RGB565(248, 113, 113), RGB565(167, 139, 250)
};
const Theme THEME_LIGHT = {
  RGB565(243, 246, 251), RGB565(226, 232, 243), RGB565(200, 211, 230), RGB565(214, 222, 236),
  RGB565(18, 26, 44), RGB565(92, 105, 128), RGB565(37, 99, 235), RGB565(255, 255, 255),
  RGB565(5, 150, 105), RGB565(217, 119, 6), RGB565(220, 38, 38), RGB565(124, 58, 237)
};

Theme T = THEME_DARK;
bool darkMode = true;
inline void setTheme(bool dark) { darkMode = dark; T = dark ? THEME_DARK : THEME_LIGHT; }

#define COL_BG      (T.bg)
#define COL_CARD    (T.card)
#define COL_CARD_HI (T.cardHi)
#define COL_TRACK   (T.track)
#define COL_TEXT    (T.text)
#define COL_MUTED   (T.muted)
#define COL_ACCENT  (T.accent)
#define COL_ON_ACC  (T.onAccent)
#define COL_OK      (T.ok)
#define COL_WARN    (T.warn)
#define COL_ALERT   (T.alert)
#define COL_VIOLET  (T.violet)

// Colore delle 4 modalita' del menu: panico = rosso, ansia = ambra, stress = viola, battito = verde
inline uint16_t modeColor(uint8_t m) {
  switch (m) { case MODE_PANIC: return T.alert; case MODE_ANXIETY: return T.warn;
               case MODE_STRESS: return T.violet; case MODE_PULSE: return T.ok; default: return T.accent; }
}

// Colore d'accento di ogni tecnica (indice 1..10): anello di avanzamento e puntini
inline uint16_t techColor(uint8_t id) {
  static const uint16_t c[11] = {
    0, RGB565(45,212,191), RGB565(129,140,248), RGB565(56,189,248), RGB565(74,222,128), RGB565(192,132,252),
    RGB565(251,191,36), RGB565(251,113,133), RGB565(251,146,60), RGB565(34,211,238), RGB565(52,211,153)};
  return (id >= 1 && id <= 10) ? c[id] : T.accent;
}
