#pragma once
// BLE: servizio Heart Rate standard (0x180D) + servizio CalmDevice (stato e comandi).
// Comandi (scrittura su COMMAND_UUID):  0x01 <id>   avvia la tecnica id (1-10)
//                                       0x02        ferma la sessione
//                                       0x03 <m>    avvia la modalita' adattiva: 1 = panico, 2 = ansia
//                                       0x10        mostra le istruzioni di aggiornamento (solo dal menu principale)
//                                       0x20        azzera la cronologia "make it yours"
// Stato (notify su STATUS_UUID): [stato 0/1, tecnica 0-10]
// Eventi (notify su EVENT_UUID), primo byte = tipo:
//   0x01 fine sessione : [01, tecnica, ctx(0 manuale/1 panico/2 ansia), motivo|0x80 se emergenza,
//                         durata s (u16 LE), bpm iniziale, bpm finale, spo2 media, eta' s (u16 LE, 0 = appena finita)]
//   0x02 emergenza     : [02]   (4 pressioni in modalita' panico)
//   0x04 misura live   : [04, bpm, spo2]   (1 al secondo; 0 = nessuna misura)
// Impostazioni (read/write/notify su CONFIG_UUID): [luminosita' idx 0-4, volume idx 0-3, tema 0 chiaro/1 scuro, codice mascotte (MASCOT_ID in mascot.h), stile 0 liscio/1 pixel (v5.8)]
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include "types.h"

#define SVC_UUID     "7a1c0001-5b2e-4f6a-9c3d-2e8f1a4b6c01"
#define STATUS_UUID  "7a1c0002-5b2e-4f6a-9c3d-2e8f1a4b6c01"
#define COMMAND_UUID "7a1c0003-5b2e-4f6a-9c3d-2e8f1a4b6c01"
#define EVENT_UUID   "7a1c0004-5b2e-4f6a-9c3d-2e8f1a4b6c01"
#define CONFIG_UUID  "7a1c0005-5b2e-4f6a-9c3d-2e8f1a4b6c01"

BLECharacteristic *hrChar, *statusChar, *eventChar, *configChar;
volatile bool    bleConnected = false;
volatile int16_t pendingCmd   = -1;
volatile uint8_t pendingParam = 0;
volatile bool    pendingCfg = false;               // la app ha scritto le impostazioni
volatile uint8_t pendingCfgVal[5] = {0, 0, 0, 0xFF, 0xFF};
volatile uint32_t bleConnectedAt = 0;              // millis() dell'ultima connessione (0 = scollegato)

bool bleStarted = false;
DeviceState devState = ST_IDLE;
uint8_t     activeTechnique = 0;

class ServerCb : public BLEServerCallbacks {
  void onConnect(BLEServer *)    override { bleConnected = true; bleConnectedAt = millis() | 1; }
  void onDisconnect(BLEServer *) override { bleConnected = false; bleConnectedAt = 0; BLEDevice::startAdvertising(); }
};
class ConfigCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    if (c->getLength() >= 3) {
      const uint8_t *d = c->getData();
      for (int i = 0; i < 3; i++) pendingCfgVal[i] = d[i];
      pendingCfgVal[3] = c->getLength() >= 4 ? d[3] : 0xFF;       // app senza mascotte: resta quella attuale
      pendingCfgVal[4] = c->getLength() >= 5 ? d[4] : 0xFF;       // app senza stile: idem
      pendingCfg = true;
    }
  }
};
class CommandCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    if (c->getLength() >= 1) {
      const uint8_t *d = c->getData();
      pendingParam = (c->getLength() >= 2) ? d[1] : 0;
      pendingCmd   = d[0];
    }
  }
};

void bleNotifyStatus() {
  if (!bleStarted) return;
  uint8_t pkt[2] = { (uint8_t)devState, activeTechnique };
  statusChar->setValue(pkt, 2);
  if (bleConnected) statusChar->notify();
}
void bleNotifyBpm(uint8_t bpm, bool contact) {
  if (!bleConnected) return;
  // Heart Rate Measurement flags: bit0 = 0 (8-bit BPM), bits1-2 = sensor contact
  // (0b11 = contact detected, 0b10 = supported but not detected). BPM 0 = no valid reading.
  uint8_t pkt[2] = { (uint8_t)(contact ? 0x06 : 0x04), bpm };
  hrChar->setValue(pkt, 2);
  hrChar->notify();
}
// ---- Eventi e impostazioni ----
// Ritorna true se il pacchetto e' stato inviato (app collegata).
bool bleSendEvent(const uint8_t *pkt, size_t n) {
  if (!bleStarted || !bleConnected || !eventChar) return false;
  eventChar->setValue((uint8_t *)pkt, n);
  eventChar->notify();
  return true;
}
void bleNotifyLive(uint8_t bpm, uint8_t spo2) {
  const uint8_t p[3] = {0x04, bpm, spo2};
  bleSendEvent(p, 3);
}
void bleSetConfig(uint8_t bl, uint8_t vol, uint8_t dark, uint8_t masc, uint8_t style) {
  if (!bleStarted || !configChar) return;
  uint8_t v[5] = {bl, vol, dark, masc, style};
  configChar->setValue(v, 5);
  if (bleConnected) configChar->notify();
}

// Sessioni concluse senza app collegata: restano in RAM (max 8, si perdono allo spegnimento)
// e vengono inviate alla riconnessione, con l'eta' in secondi per ricostruire l'orario.
struct PendingRec { uint8_t pkt[11]; uint32_t endMs; };
PendingRec pendRec[8]; uint8_t pendN = 0;
void bleQueueSession(const uint8_t *pkt11) {            // pkt11: i primi 9 byte + 2 di eta' (da riempire)
  if (pendN == 8) { memmove(&pendRec[0], &pendRec[1], sizeof(PendingRec) * 7); pendN = 7; }
  memcpy(pendRec[pendN].pkt, pkt11, 11); pendRec[pendN].endMs = millis(); pendN++;
}
void bleFlushPending() {                                // chiamare dopo qualche secondo dalla connessione
  while (pendN && bleConnected) {
    uint8_t p[11]; memcpy(p, pendRec[0].pkt, 11);
    uint32_t age = (millis() - pendRec[0].endMs) / 1000; if (age > 65535) age = 65535;
    p[9] = age & 0xFF; p[10] = age >> 8;
    if (!bleSendEvent(p, 11)) return;
    memmove(&pendRec[0], &pendRec[1], sizeof(PendingRec) * (pendN - 1)); pendN--;
    delay(40);                                          // lascia respirare lo stack BLE
  }
}
void otaAddService(BLEServer *server, const char *fw);     // in bleota.h
void bleInit(const char *fw) {
  BLEDevice::init("CalmDevice");
  BLEDevice::setMTU(517);                          // pacchetti grandi: servono all'aggiornamento via BLE
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new ServerCb());

  BLEService *hrSvc = server->createService(BLEUUID((uint16_t)0x180D));
  hrChar = hrSvc->createCharacteristic(BLEUUID((uint16_t)0x2A37), BLECharacteristic::PROPERTY_NOTIFY);
  hrChar->addDescriptor(new BLE2902());
  hrSvc->start();

  BLEService *svc = server->createService(SVC_UUID);
  statusChar = svc->createCharacteristic(STATUS_UUID,
      BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  statusChar->addDescriptor(new BLE2902());
  BLECharacteristic *cmd = svc->createCharacteristic(COMMAND_UUID, BLECharacteristic::PROPERTY_WRITE);
  cmd->setCallbacks(new CommandCb());
  eventChar = svc->createCharacteristic(EVENT_UUID, BLECharacteristic::PROPERTY_NOTIFY);
  eventChar->addDescriptor(new BLE2902());
  configChar = svc->createCharacteristic(CONFIG_UUID,
      BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_NOTIFY);
  configChar->addDescriptor(new BLE2902());
  configChar->setCallbacks(new ConfigCb());
  { uint8_t z[4] = {4, 2, 1, 0}; configChar->setValue(z, 4); }
  svc->start();
  otaAddService(server, fw);

  BLEAdvertising *adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(SVC_UUID);
  adv->setScanResponse(true);
  adv->start();
  bleStarted = true;
  bleNotifyStatus();
}

void bleStart(const char *fw) { if (!bleStarted) bleInit(fw); }
