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
  {"Nomina 5 cose\nche puoi VEDERE",0,"5 cose da vedere"},{"Nomina 4 cose\nche puoi\nTOCCARE",0,"4 cose da toccare"},
  {"Nomina 3 cose\nche puoi\nASCOLTARE",0,"3 cose da ascoltare"},{"Nomina 2 cose\nche puoi\nANNUSARE",0,"2 cose da annusare"},
  {"Nomina 1 cosa\nche puoi\nGUSTARE",0,"1 cosa da gustare"}};
const Step S_PMR[] = {
  {"Contrai\npiedi e dita",5,"Contrai i piedi"},{"Rilascia\ne lascia andare",10,"Rilascia"},
  {"Contrai\ni polpacci",5,"Contrai i polpacci"},{"Rilascia\ne lascia andare",10,"Rilascia"},
  {"Contrai\nle cosce",5,"Contrai le cosce"},{"Rilascia\ne lascia andare",10,"Rilascia"},
  {"Stringi i pugni\ne contrai\nle braccia",5,"Stringi i pugni"},{"Rilascia\ne lascia andare",10,"Rilascia"},
  {"Alza le\nspalle",5,"Alza le spalle"},{"Rilascia\ne lascia andare",10,"Rilascia"},
  {"Contrai\nil viso",5,"Contrai il viso"},{"Rilascia\ne lascia andare",10,"Rilascia"}};
const Step S_SCAN[] = {
  {"Mettiti comodo.\nRilassa\nlo sguardo",8,"Rilassa lo sguardo"},{"Senti\ni piedi",15,"Senti i piedi"},{"Senti\nle gambe",15,"Senti le gambe"},
  {"Senti\nla pancia",15,"Senti la pancia"},{"Senti\nil petto",15,"Senti il petto"},{"Senti\nle mani",15,"Senti le mani"},
  {"Senti\nle spalle",15,"Senti le spalle"},{"Senti\nil viso",15,"Senti il viso"},{"Fai un respiro\nprofondo",10,"Respiro profondo"}};
const Step S_SAFE[] = {
  {"Immagina un\nposto dove ti\nsenti al sicuro",20,"Un posto sicuro"},{"Cosa VEDI\nin quel posto?",20,"Cosa vedi"},
  {"Cosa\nASCOLTI?",20,"Cosa ascolti"},{"Cosa senti\nsulla pelle?",20,"Cosa senti"},
  {"Che odore\nsenti?",20,"Che odore senti"},{"Resta qui\nancora un po'",20,"Resta qui"}};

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
