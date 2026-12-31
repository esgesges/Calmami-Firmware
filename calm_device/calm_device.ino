/*
  CalmDevice firmware v5.1 (ESP32-S3)  --  "Make it yours"

  Arduino IDE: scheda "ESP32S3 Dev Module", core ESP32 3.x, Serial Monitor 115200.
  Librerie: Adafruit GFX, Adafruit ST7735 and ST7789, Adafruit BusIO, SparkFun MAX3010x.
  Partizioni: uno schema CON slot OTA (non "Huge APP"), Flash Size = quella reale del modulo.

  Tutta la logica sta nei file .h (vedi AGENTS.md per la mappa); questo file contiene solo setup() e loop().
  Perche': l'IDE inserisce automaticamente i prototipi delle funzioni prima della prima funzione del .ino,
  e un tipo definito dopo di essa produce errori tipo "'Al' has not been declared".
*/
#define FW_VERSION "5.1"
#include "ui.h"

uint32_t flushAt = 0;

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\nCalmDevice firmware v" FW_VERSION);

  pinMode(PIN_BTN, INPUT);                       // pull-up esterno sulla scheda
  uiSetup();
  bootAnimation(1500);                           // la mascotte saluta mentre alimentazione e sensori si stabilizzano

  s1.ok = avviaSensore(s1);
  s2.ok = avviaSensore(s2);
  s1.ultimoTentativo = s2.ultimoTentativo = millis();
  Serial.printf("[MAX30105 #1] %s\n", s1.ok ? "OK" : "NON TROVATO (riprovo ogni 3 s)");
  Serial.printf("[MAX30105 #2] %s\n", s2.ok ? "OK" : "NON TROVATO (riprovo ogni 3 s)");

  gaugePresent = aggiornaBatteria();             // una sola sonda: se manca non viene piu' interrogato
  Serial.printf("[BAT] %s\n", gaugePresent ? "MAX17048 trovato" : "MAX17048 non trovato (batteria nascosta)");

  bleStart(FW_VERSION);
  publishConfig();

  if (digitalRead(PIN_BTN) == LOW) enterUpdate();   // pulsante tenuto all'accensione = aggiornamento firmware
  else bootStart();
}

void loop() {
  BtnEvent b = pollButton();

  if (screen != SCR_BLEOTA) {                       // durante l'aggiornamento i sensori restano fermi
    ritentaSensore(s1);  ritentaSensore(s2);
    leggiSensore(s1);    leggiSensore(s2);
    elaboraSensore(s1);  elaboraSensore(s2);
    batteriaTick();
    static uint32_t lastBle = 0;
    if (millis() - lastBle >= 1000) {
      lastBle = millis();
      bleNotifyBpm((uint8_t)combinedBpm(), anyFinger());
      bleNotifyLive((uint8_t)combinedBpm(), (uint8_t)combinedSpo2());
    }
    static uint32_t lastConn = 0;                     // sessioni in coda: inviate 3 s dopo la connessione
    if (bleConnectedAt != lastConn) { lastConn = bleConnectedAt; flushAt = lastConn ? millis() + 3000 : 0; }
    if (flushAt && (int32_t)(millis() - flushAt) >= 0) { flushAt = 0; bleFlushPending(); }
  }

  uiLoop(b);
  delay(1);
}
