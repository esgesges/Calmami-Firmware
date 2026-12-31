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
  {"Trova 5 cose\nda GUARDARE",0,"5 cose da guardare"},{"Trova 4 cose\nda TOCCARE",0,"4 cose da toccare"},
  {"Ascolta\n3 SUONI\nintorno a te",0,"3 suoni"},{"Cerca\n2 ODORI",0,"2 odori"},
  {"Nota\n1 SAPORE\nin bocca",0,"1 sapore"}};
const Step S_PMR[] = {
  {"Contrai i piedi\ne le dita",5,"Contrai i piedi"},{"Rilascia\ne senti\nla differenza",10,"Rilascia"},
  {"Contrai\ni polpacci",5,"Contrai i polpacci"},{"Rilascia\ne senti\nla differenza",10,"Rilascia"},
  {"Contrai\nle cosce",5,"Contrai le cosce"},{"Rilascia\ne senti\nla differenza",10,"Rilascia"},
  {"Stringi i pugni\ne contrai\nle braccia",5,"Stringi i pugni"},{"Rilascia\ne senti\nla differenza",10,"Rilascia"},
  {"Alza le spalle\nverso le orecchie",5,"Alza le spalle"},{"Rilascia\ne senti\nla differenza",10,"Rilascia"},
  {"Strizza gli occhi\ne tutto il viso",5,"Strizza il viso"},{"Rilascia\ne senti\nla differenza",10,"Rilascia"}};
const Step S_SCAN[] = {
  {"Trova una\nposizione comoda.\nRilassa gli occhi",8,"Rilassa gli occhi"},{"Senti\ni piedi",15,"Senti i piedi"},{"Senti\nle gambe",15,"Senti le gambe"},
  {"Senti\nla pancia",15,"Senti la pancia"},{"Senti\nil petto",15,"Senti il petto"},{"Senti\nle mani",15,"Senti le mani"},
  {"Senti\nle spalle",15,"Senti le spalle"},{"Senti\nil viso",15,"Senti il viso"},{"Fai un respiro\nprofondo",10,"Respiro profondo"}};
const Step S_SAFE[] = {
  {"Immagina un\nposto dove ti\nsenti al sicuro",20,"Un posto sicuro"},{"Guardati intorno:\ncosa VEDI?",20,"Cosa vedi"},
  {"Quali SUONI\nci sono?",20,"Quali suoni"},{"Cosa senti\nsulla PELLE?",20,"Cosa senti"},
  {"Che PROFUMO\nc'e'?",20,"Che profumo"},{"Resta qui\nancora un po'",20,"Resta qui"}};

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
