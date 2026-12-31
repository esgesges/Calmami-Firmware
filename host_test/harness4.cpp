// Harness per compilare ed eseguire il firmware v4 sul PC con librerie finte
#include <stdint.h>
#include <stdio.h>
#include <vector>
#include <string>
uint32_t g_millis = 0; int g_button = 1;
uint16_t g_fb[240 * 320]; int g_oob = 0;
#include "Arduino.h"
SerialClass Serial; EspClass ESP; void EspClass::restart() { printf("[ESP.restart]\n"); }
#include "Wire.h"
#include "SPI.h"
TwoWire Wire, Wire1; SPIClass SPI;
#include "Update.h"
UpdateClass Update;
int g_duty[40]; uint32_t g_freq = 0;
void ledcAttachChannel(int, uint32_t, uint8_t, uint8_t) {}
void ledcWrite(int pin, uint32_t d) { if (pin >= 0 && pin < 40) g_duty[pin] = d; }
void ledcChangeFrequency(int, uint32_t f, uint8_t) { g_freq = f; }
#include "../calm_device/calm_device.ino"

static void dump(const char *name) {
  std::string p = std::string("out/") + name + ".ppm";
  FILE *f = fopen(p.c_str(), "wb"); fprintf(f, "P6\n240 320\n255\n");
  for (int i = 0; i < 240 * 320; i++) { uint16_t c = g_fb[i]; uint8_t r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3; r |= r >> 5; g |= g >> 6; b |= b >> 5; fputc(r, f); fputc(g, f); fputc(b, f); }
  fclose(f);
}
// avanza il tempo di ms, con il pulsante in stato "btn" (0 = premuto)
static void run(int ms, int btn = 1) {
  g_button = btn;
  for (int i = 0; i < ms; i++) { g_millis++; BtnEvent b = pollButton(); uiLoop(b); }
}
static void press(int ms = 120) { run(ms, 0); run(80, 1); }
static void hold() { run(900, 0); run(120, 1); }
static void fakeSensors(int bpm, int spo2, float q, bool finger = true) {
  Sensore *ss[2] = {&s1, &s2};
  for (auto *s : ss) { s->ok = true; s->ditoVeloce = finger; s->valido = finger && bpm; s->bpmMostrato = bpm; s->spo2Mostrato = spo2; s->qualita = q; s->misuraPronta = true; s->stato = finger ? PPG_OK : PPG_ATTESA; }
}
static void snap(const char *n) { dump(n); }
#define CHK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } else printf("ok: %s\n", #c); } while (0)
#include <algorithm>

#include <random>
static std::vector<uint8_t> img;
static void makeImg(size_t n) { std::mt19937 r(7); img.resize(n); for (auto &b : img) b = r(); img[0] = 0xE9; img[12] = 9; img[13] = 0; const uint8_t m[4] = {0x32,0x54,0xCD,0xAB}; memcpy(&img[32], m, 4); }
static void request(int hashBit = 0) {
  uint8_t p[37] = {1}; uint32_t n = img.size(); for (int i = 0; i < 4; i++) p[1 + i] = n >> (8 * i);
  mbedtls_sha256_context c; mbedtls_sha256_init(&c); mbedtls_sha256_starts(&c, 0); mbedtls_sha256_update(&c, img.data(), n); mbedtls_sha256_finish(&c, p + 5);
  p[5] ^= hashBit; otaCtrl->log.clear(); otaOnCtrl(p, 37);
}
static int code() { return otaCtrl->last.size() == 6 ? otaCtrl->last[0] * 100 + otaCtrl->last[1] : -1; }
static bool confirm() { run(1100); hold(); return otaState == OTA_RECV; }
// Invia come l'app: al massimo OTA_WINDOW byte non confermati. stopAt/dropAt in byte (-1 = mai)
static int maxFly = 0;
static void send(size_t pkt, int stopAt = -1, int dropAt = -1) {
  uint32_t sent = 0, acked = 0; bool dropped = false;
  for (int guard = 0; guard < 200000 && otaState == OTA_RECV && sent < img.size(); guard++) {
    for (auto &e : otaCtrl->log) if (e[0] == 3) { uint32_t a = otaU32(&e[2]); if (a > acked) acked = a; }
    otaCtrl->log.clear();
    while (sent < img.size() && sent - acked < OTA_WINDOW) {
      if (stopAt >= 0 && (int)sent >= stopAt) return;
      size_t n = std::min({pkt, img.size() - sent, (size_t)(OTA_WINDOW - (sent - acked))});
      std::vector<uint8_t> d(4 + n); for (int i = 0; i < 4; i++) d[i] = sent >> (8 * i); memcpy(&d[4], &img[sent], n);
      if (dropAt >= 0 && !dropped && (int)sent >= dropAt) dropped = true; else otaOnData(d.data(), d.size());
      sent += n; maxFly = std::max(maxFly, (int)(sent - acked));
    }
    run(1);
  }
  run(20);
}
static void finish() { uint8_t f = 2; otaOnCtrl(&f, 1); run(20); }
static void back() { if (screen == SCR_BLEOTA) press(); }
int main() {
  int fails = 0;
  g_millis = 5000; uiSetup(); gaugePresent = batteriaOK = true; batteriaPercento = 60; alimentatoUSB = inCarica = false;
  bleStart("4.3"); bleConnected = true; bleConnectedAt = 1; fakeSensors(0, 0, 0, false); bootAutoPending = false; enterMain(); run(50);
  makeImg(1263680);
  // riuscito, con dimensioni di pacchetto diverse (MTU grande e piccola)
  for (size_t pkt : {508, 240, 57}) {
    request(); run(5); CHK(screen == SCR_BLEOTA && otaState == OTA_CONFIRM && code() == 100);
    if (pkt == 508) { run(200); snap("o1_conferma"); }
    CHK(confirm() && code() == 200);
    if (pkt == 508) { send(pkt, 600000); run(200); snap("o2_invio"); otaFail(OE_CANCEL); run(300); snap("o3_errore"); back(); CHK(screen == SCR_MAIN); request(); run(5); CHK(confirm()); }
    send(pkt); CHK(otaWritten == img.size() && !Update.committed); finish();
    CHK(otaState == OTA_DONE && code() == 400 && Update.committed && Update.flash == img);
    if (pkt == 508) { run(200); snap("o4_fatto"); }
    otaState = OTA_OFF; boDoneAt = 0; enterMain(); Update.committed = false;
  }
  CHK(maxFly <= (int)OTA_WINDOW);
  // annullato dal pulsante
  request(); run(5); press(); CHK(screen == SCR_MAIN && code() == 500 + OE_REFUSED);
  // tasto gia' premuto quando arriva la richiesta: non e' una conferma
  request(); run(1000, 0); CHK(otaState == OTA_CONFIRM); run(100); if (otaState == OTA_CONFIRM) press(); back();
  // nessuna conferma
  request(); run(31000); CHK(otaState == OTA_ERR && code() == 500 + OE_TIMEOUT); back(); CHK(screen == SCR_MAIN);
  // hash sbagliato: niente attivazione
  request(1); run(5); confirm(); send(508); finish(); CHK(code() == 500 + OE_HASH && !Update.committed); back();
  // pacchetto perso
  request(); run(5); confirm(); send(508, -1, 300000); CHK(code() == 500 + OE_LOST && !Update.committed); back();
  // interruzione a meta': FINE anticipata non attiva, poi scade
  request(); run(5); confirm(); send(508, 500000); finish(); CHK(otaState == OTA_RECV); run(13000); CHK(code() == 500 + OE_TIMEOUT && !Update.committed); back();
  // scollegamento (e ricollegamento immediato) durante l'invio
  request(); run(5); confirm(); send(508, 500000); bleConnectedAt = 77; run(5); CHK(otaState == OTA_ERR && otaErr == OE_LINK && !Update.committed); back();
  // file sbagliati
  img[12] = 0; request(); run(5); confirm(); send(508); CHK(code() == 500 + OE_FILE && !Update.committed); back(); img[12] = 9;      // ESP32 classico
  img[33] ^= 1; request(); run(5); confirm(); send(508); CHK(code() == 500 + OE_FILE); back(); img[33] ^= 1;                         // merged/bootloader
  // flash e spazio
  Update.failAt = 400000; request(); run(5); confirm(); send(508); CHK(code() == 500 + OE_WRITE && !Update.committed); back(); Update.failAt = -1;
  Update.noSpace = true; request(); run(5); run(1100); hold(); CHK(code() == 500 + OE_SPACE); back(); Update.noSpace = false;
  // batteria e sessione in corso
  batteriaPercento = 12; request(); run(5); CHK(screen == SCR_MAIN && code() == 500 + OE_BATTERY);
  inCarica = true; request(); run(5); CHK(screen == SCR_BLEOTA); press(); inCarica = false; batteriaPercento = 60;
  startSession(4, false, 0); request(); run(5); CHK(screen == SCR_READY && code() == 500 + OE_BUSY); endSession(false);
  startSession(4, false, 0); run(READY_MS); request(); run(5); CHK(screen == SCR_BREATH && code() == 500 + OE_BUSY); endSession(false);
  // comandi ignorati durante l'aggiornamento; annullo dall'app
  request(); run(5); confirm(); pendingParam = 3; pendingCmd = 0x01; run(5); CHK(screen == SCR_BLEOTA && otaState == OTA_RECV);
  { uint8_t a = 3; otaOnCtrl(&a, 1); run(5); CHK(code() == 500 + OE_CANCEL); } back();
  setTheme(false); enterMain(); request(); run(300); snap("o5_chiaro"); press();
  printf("oob writes: %d, fails: %d\n", g_oob, fails);
  return fails + g_oob;
}
