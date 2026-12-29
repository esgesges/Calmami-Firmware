#pragma once
// Dati delle 10 tecniche (ID 1-10, gli stessi del comando BLE). Testi in italiano, solo ASCII
// (i font GFX non hanno le lettere accentate: si scrive "puo'", "e'").
#include "types.h"

const Phase P_BOX[]  = {{"Inspira",4000,0,1},{"Trattieni",4000,1,1},{"Espira",4000,1,0},{"Trattieni",4000,0,0}};
const Phase P_478[]  = {{"Inspira",4000,0,1},{"Trattieni",7000,1,1},{"Espira",8000,1,0}};
const Phase P_SIGH[] = {{"Inspira",2000,0,0.8f},{"Inspira ancora",1000,0.8f,1},{"Espira",6000,1,0}};
const Phase P_RES[]  = {{"Inspira",5000,0,1},{"Espira",5000,1,0}};
const Phase P_EXT[]  = {{"Inspira",4000,0,1},{"Espira",7000,1,0}};

const BreathTech BREATH[] = {
  {"Respiro quadrato",    P_BOX,  4, 8},
  {"Respiro 4-7-8",       P_478,  3, 4},
  {"Sospiro fisiologico", P_SIGH, 3, 8},
  {"Respiro risonante",   P_RES,  2, 30},
  {"Espirazione lunga",   P_EXT,  2, 12},
};

const Step S_GROUND[] = {
  {"Nomina 5 cose\nche puoi VEDERE",0},{"Nomina 4 cose\nche puoi\nTOCCARE",0},
  {"Nomina 3 cose\nche puoi\nASCOLTARE",0},{"Nomina 2 cose\nche puoi\nANNUSARE",0},
  {"Nomina 1 cosa\nche puoi\nGUSTARE",0}};
const Step S_PMR[] = {
  {"Contrai\npiedi e dita",5},{"Rilascia\ne lascia andare",10},
  {"Contrai\ni polpacci",5},{"Rilascia\ne lascia andare",10},
  {"Contrai\nle cosce",5},{"Rilascia\ne lascia andare",10},
  {"Stringi i pugni\ne contrai\nle braccia",5},{"Rilascia\ne lascia andare",10},
  {"Alza le\nspalle",5},{"Rilascia\ne lascia andare",10},
  {"Contrai\nil viso",5},{"Rilascia\ne lascia andare",10}};
const Step S_SCAN[] = {
  {"Mettiti comodo.\nRilassa\nlo sguardo",8},{"Senti\ni piedi",15},{"Senti\nle gambe",15},
  {"Senti\nla pancia",15},{"Senti\nil petto",15},{"Senti\nle mani",15},
  {"Senti\nle spalle",15},{"Senti\nil viso",15},{"Fai un respiro\nprofondo",10}};
const Step S_SAFE[] = {
  {"Immagina un\nposto dove ti\nsenti al sicuro",20},{"Cosa VEDI\nin quel posto?",20},
  {"Cosa\nASCOLTI?",20},{"Cosa senti\nsulla pelle?",20},
  {"Che odore\nsenti?",20},{"Resta qui\nancora un po'",20}};

const PromptTech PROMPTS[] = {
  {"Grounding 5-4-3-2-1", S_GROUND, 5},
  {"Relax muscolare",     S_PMR,   12},
  {"Scansione corporea",  S_SCAN,  9},
  {"Luogo sicuro",        S_SAFE,  6},
};

const char *NAMES[10] = {
  "Respiro quadrato", "Respiro 4-7-8", "Sospiro fisiologico", "Respiro risonante",
  "Espirazione lunga", "Grounding 5-4-3-2-1", "Relax muscolare", "Scansione corporea",
  "Conta i respiri", "Luogo sicuro"};

const PromptTech *promptFor(uint8_t id) {
  switch (id) { case 6: return &PROMPTS[0]; case 7: return &PROMPTS[1];
                case 8: return &PROMPTS[2]; case 10: return &PROMPTS[3]; }
  return nullptr;
}

// Tecniche respiratorie (1-5) con la mascotte che respira; 6, 7, 8, 10 = guidate a passi; 9 = conta i respiri.
inline bool isBreath(uint8_t id) { return id >= 1 && id <= 5; }
