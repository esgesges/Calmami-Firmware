#pragma once
#include "Arduino.h"
struct BLEUUID { BLEUUID(uint16_t) {} BLEUUID(const char*) {} };
struct BLE2902 {};
#include <vector>
struct BLECharacteristic {
  enum { PROPERTY_NOTIFY = 1, PROPERTY_READ = 2, PROPERTY_WRITE = 4, PROPERTY_WRITE_NR = 8 };
  std::vector<uint8_t> last; std::vector<std::vector<uint8_t>> log; int notifies = 0;
  void setValue(uint8_t* p, size_t n) { last.assign(p, p + n); } void notify() { notifies++; if (log.size() < 5000) log.push_back(last); } void addDescriptor(BLE2902*) {}
  size_t getLength() { return last.size(); } uint8_t* getData() { return last.data(); }
  void setCallbacks(struct BLECharacteristicCallbacks*) {}
};
struct BLECharacteristicCallbacks { virtual void onWrite(BLECharacteristic*) {} virtual ~BLECharacteristicCallbacks() {} };
struct BLEService { BLECharacteristic* createCharacteristic(BLEUUID, int) { return new BLECharacteristic; } BLECharacteristic* createCharacteristic(const char*, int) { return new BLECharacteristic; } void start() {} };
struct BLEServer;
struct BLEServerCallbacks { virtual void onConnect(BLEServer*) {} virtual void onDisconnect(BLEServer*) {} virtual ~BLEServerCallbacks() {} };
struct BLEServer { void setCallbacks(BLEServerCallbacks*) {} BLEService* createService(BLEUUID) { static BLEService s; return &s; } BLEService* createService(const char*) { static BLEService s; return &s; } };
struct BLEAdvertising { void addServiceUUID(const char*) {} void setScanResponse(bool) {} void start() {} };
struct BLEDevice { static void init(const char*) {} static void setMTU(int) {} static BLEServer* createServer() { static BLEServer s; return &s; } static BLEAdvertising* getAdvertising() { static BLEAdvertising a; return &a; } static void startAdvertising() {} static void deinit(bool) {} };
