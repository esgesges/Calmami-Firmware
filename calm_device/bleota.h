#pragma once
// Aggiornamento firmware via BLE (dall'app). E' l'unico modo senza cavo: prima di toccare questo file, provarlo bene.
//
// Servizio separato OTA_SVC_UUID (quello principale ha quasi finito i 15 handle che la libreria riserva):
//   CTRL (write + notify)  app -> dispositivo:  01 <dim u32 LE> <SHA-256 32 byte>  richiesta
//                                               02  fine invio     03  annulla
//                          dispositivo -> app:  [stato, codice, byte scritti u32 LE]
//                             stato 1 = conferma con il pulsante   2 = pronto, invia   3 = byte scritti finora
//                                   4 = riuscito, si riavvia       5 = errore (codice = OtaErr)
//   DATA (write senza risposta)  <posizione u32 LE> <byte...>
//   VER  (read)                  versione del firmware, testo
// L'app non deve avere piu' di OTA_WINDOW byte inviati e non ancora confermati (stato 3).
//
// Le callback BLE girano in un altro task: qui copiano soltanto. Flash, display e notifiche si toccano solo da loop().
// Il BLE non ha associazione: per questo serve SEMPRE la conferma fisica sul dispositivo. Non toglierla.
#include <atomic>
#include <Update.h>
#include "mbedtls/sha256.h"
#include "ble.h"

#define OTA_SVC_UUID  "7a1c0010-5b2e-4f6a-9c3d-2e8f1a4b6c01"
#define OTA_CTRL_UUID "7a1c0011-5b2e-4f6a-9c3d-2e8f1a4b6c01"
#define OTA_DATA_UUID "7a1c0012-5b2e-4f6a-9c3d-2e8f1a4b6c01"
#define OTA_VER_UUID  "7a1c0013-5b2e-4f6a-9c3d-2e8f1a4b6c01"

constexpr uint32_t OTA_WINDOW = 8192, OTA_RING = 16384, OTA_ACK = 2048;   // RING deve essere una potenza di 2 e > WINDOW
constexpr uint32_t OTA_CONFIRM_MS = 30000, OTA_IDLE_MS = 12000;
constexpr uint32_t OTA_MIN_SIZE = 100000;

enum OtaState : uint8_t { OTA_OFF, OTA_CONFIRM, OTA_RECV, OTA_DONE, OTA_ERR };
enum OtaErr : uint8_t {
  OE_NONE, OE_BUSY, OE_BATTERY, OE_REFUSED, OE_FILE, OE_SPACE, OE_WRITE, OE_HASH, OE_LOST, OE_TIMEOUT, OE_LINK, OE_CANCEL
};
const char *OTA_ERR_TXT[] = {
  "", "dispositivo occupato", "batteria troppo\nscarica", "annullato", "file non valido", "spazio insufficiente",
  "scrittura fallita", "file danneggiato", "dati persi", "tempo scaduto", "collegamento perso", "annullato dall'app"};

BLECharacteristic *otaCtrl = nullptr;
std::atomic<uint8_t> otaState{OTA_OFF};
OtaErr   otaErr = OE_NONE;
uint32_t otaSize = 0, otaWritten = 0;

// ---- scritti dal task BLE ----
uint8_t otaReq[36];                                // dimensione + hash richiesti
std::atomic<bool> otaReqNew{false}, otaFinish{false}, otaAbort{false}, otaLostPkt{false};
uint8_t *otaRing = nullptr;                        // allocato alla prima conferma e mai liberato: la callback puo' star copiando
std::atomic<uint32_t> otaHead{0}, otaTail{0};      // posizioni assolute nel file: ricevuti / scritti

uint8_t  otaHash[32];
uint32_t otaAcked = 0, otaLastData = 0, otaAskedAt = 0, otaLinkId = 0;
mbedtls_sha256_context otaSha;

inline uint32_t otaU32(const uint8_t *p) { return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

void otaOnCtrl(const uint8_t *d, size_t n) {
  if (n < 1) return;
  if (d[0] == 0x01 && n == 37) { if (!otaReqNew) { memcpy(otaReq, d + 1, 36); otaReqNew = true; } }
  else if (d[0] == 0x02) otaFinish = true;
  else if (d[0] == 0x03) otaAbort = true;
}
void otaOnData(const uint8_t *d, size_t n) {
  if (n <= 4 || otaState != OTA_RECV || !otaRing) return;
  const uint32_t head = otaHead, len = n - 4;
  if (otaU32(d) != head || head + len - otaTail > OTA_RING) { otaLostPkt = true; return; }
  for (uint32_t i = 0; i < len; i++) otaRing[(head + i) & (OTA_RING - 1)] = d[4 + i];
  otaHead = head + len;
}
class OtaCtrlCb : public BLECharacteristicCallbacks { void onWrite(BLECharacteristic *c) override { otaOnCtrl(c->getData(), c->getLength()); } };
class OtaDataCb : public BLECharacteristicCallbacks { void onWrite(BLECharacteristic *c) override { otaOnData(c->getData(), c->getLength()); } };

void otaAddService(BLEServer *server, const char *fw) {
  BLEService *svc = server->createService(OTA_SVC_UUID);
  otaCtrl = svc->createCharacteristic(OTA_CTRL_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_NOTIFY);
  otaCtrl->addDescriptor(new BLE2902());
  otaCtrl->setCallbacks(new OtaCtrlCb());
  svc->createCharacteristic(OTA_DATA_UUID, BLECharacteristic::PROPERTY_WRITE_NR)->setCallbacks(new OtaDataCb());
  svc->createCharacteristic(OTA_VER_UUID, BLECharacteristic::PROPERTY_READ)->setValue((uint8_t *)fw, strlen(fw));
  svc->start();
}

// ---- da qui in poi: solo da loop() ----
void otaNotify(uint8_t st, uint8_t code, uint32_t n) {
  if (!otaCtrl || !bleConnected) return;
  uint8_t p[6] = {st, code, (uint8_t)n, (uint8_t)(n >> 8), (uint8_t)(n >> 16), (uint8_t)(n >> 24)};
  otaCtrl->setValue(p, 6);
  otaCtrl->notify();
}
void otaFail(OtaErr e) {
  if (otaState == OTA_RECV) { Update.abort(); mbedtls_sha256_free(&otaSha); }
  otaState = OTA_ERR; otaErr = e;
  otaNotify(5, e, otaWritten);
}
// Richiesta ricevuta mentre il dispositivo non puo' accettarla: risponde senza cambiare schermata
void otaRefuse(OtaErr e) { otaReqNew = false; otaNotify(5, e, 0); }
void otaAsk() {
  otaSize = otaU32(otaReq); memcpy(otaHash, otaReq + 4, 32);
  otaReqNew = false; otaFinish = otaAbort = otaLostPkt = false;
  otaWritten = 0; otaErr = OE_NONE; otaAskedAt = millis(); otaLinkId = bleConnectedAt;
  otaState = OTA_CONFIRM;
  if (otaSize < OTA_MIN_SIZE) { otaFail(OE_FILE); return; }
  otaNotify(1, 0, 0);
}
void otaAccept() {
  if (otaState != OTA_CONFIRM) return;
  if (!otaRing) otaRing = (uint8_t *)malloc(OTA_RING);
  if (!otaRing || !Update.begin(otaSize)) { otaFail(OE_SPACE); return; }
  mbedtls_sha256_init(&otaSha); mbedtls_sha256_starts(&otaSha, 0);
  otaHead = 0; otaTail = 0; otaAcked = 0; otaLastData = millis();
  otaState = OTA_RECV;
  otaNotify(2, 0, 0);
}
// Prima di scrivere: immagine applicazione (0xE9 + descrittore a offset 32) per ESP32-S3 (chip id 9 a offset 12).
// Il file "merged" e il bootloader non hanno il descrittore: scriverli bloccherebbe il dispositivo.
bool otaHeaderOk() {
  static const uint8_t MAGIC[4] = {0x32, 0x54, 0xCD, 0xAB};
  return otaRing[0] == 0xE9 && otaRing[12] == 9 && otaRing[13] == 0 && memcmp(otaRing + 32, MAGIC, 4) == 0;
}
void otaTick() {
  const uint8_t st = otaState;
  if (st != OTA_CONFIRM && st != OTA_RECV) return;
  if (!bleConnected || bleConnectedAt != otaLinkId) { otaFail(OE_LINK); return; }
  if (otaAbort) { otaFail(OE_CANCEL); return; }
  if (st == OTA_CONFIRM) { if (millis() - otaAskedAt > OTA_CONFIRM_MS) otaFail(OE_TIMEOUT); return; }
  if (otaLostPkt) { otaFail(OE_LOST); return; }

  const uint32_t head = otaHead;
  if (head > otaSize) { otaFail(OE_FILE); return; }
  uint32_t tail = otaTail, n = head - tail;
  if (n && (tail || n >= 36)) {
    if (tail == 0 && !otaHeaderOk()) { otaFail(OE_FILE); return; }
    const uint32_t pos = tail & (OTA_RING - 1);
    if (n > OTA_RING - pos) n = OTA_RING - pos;
    if (n > 4096) n = 4096;
    if (Update.write(otaRing + pos, n) != n) { otaFail(OE_WRITE); return; }
    mbedtls_sha256_update(&otaSha, otaRing + pos, n);
    tail += n; otaTail = tail; otaWritten = tail; otaLastData = millis();
    if (tail - otaAcked >= OTA_ACK || tail == otaSize) { otaAcked = tail; otaNotify(3, 0, tail); }
    return;
  }
  if (otaFinish && otaWritten == otaSize) {
    uint8_t h[32];
    mbedtls_sha256_finish(&otaSha, h);
    if (memcmp(h, otaHash, 32) != 0) { otaFail(OE_HASH); return; }
    if (!Update.end()) { otaFail(OE_WRITE); return; }          // attiva la nuova partizione solo qui
    mbedtls_sha256_free(&otaSha);
    otaState = OTA_DONE; otaNotify(4, 0, otaSize);
    return;
  }
  if (millis() - otaLastData > OTA_IDLE_MS) otaFail(OE_TIMEOUT);
}
