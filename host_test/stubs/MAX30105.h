#pragma once
#include "Wire.h"
struct MAX30105 {
  bool begin(TwoWire&, uint32_t) { return true; }
  void setup(uint8_t, int, int, int, int, int) {}
  void clearFIFO() {}
  void setPulseAmplitudeRed(uint8_t) {} void setPulseAmplitudeIR(uint8_t) {}
  uint16_t check() { return 0; } bool available() { return false; }
  uint32_t getFIFORed() { return 0; } uint32_t getFIFOIR() { return 0; } void nextSample() {}
};
