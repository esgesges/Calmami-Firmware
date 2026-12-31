#pragma once
// Tipi condivisi. Tutti i tipi usati nelle firme delle funzioni stanno qui, prima di qualsiasi funzione:
// l'IDE Arduino genera automaticamente i prototipi e li inserisce prima della prima funzione del .ino,
// quindi un enum definito dopo causerebbe "has not been declared".
#include <Arduino.h>

enum Al : uint8_t { AL_L, AL_C, AL_R };
enum BtnEvent : uint8_t { BTN_NONE, BTN_SHORT, BTN_LONG };
enum DeviceState : uint8_t { ST_IDLE = 0, ST_SESSION = 1 };
enum Mode : uint8_t { MODE_PANIC = 0, MODE_ANXIETY = 1, MODE_STRESS = 2, MODE_PULSE = 3 };
enum Screen : uint8_t {
  SCR_MAIN, SCR_STRESS, SCR_PULSE, SCR_SETTINGS,
  SCR_BREATH, SCR_PROMPT, SCR_COUNT, SCR_SUMMARY, SCR_UPDATE, SCR_MASCOT, SCR_BLEOTA,
  SCR_WAIT, SCR_HELP, SCR_HISTORY, SCR_REST, SCR_SETUP, SCR_READY, SCR_BRIGHT
};

struct Phase { const char *label; uint16_t ms; float from, to; };       // scala 0..1
struct BreathTech { const char *name; const Phase *ph; uint8_t n; uint8_t cycles; };
struct Step { const char *text; uint8_t sec; const char *brief; };       // sec 0 = attende il tasto; brief = riga "Poi: ..."
struct PromptTech { const char *name; const Step *steps; uint8_t n; };
