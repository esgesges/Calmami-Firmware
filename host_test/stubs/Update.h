#pragma once
#include "Arduino.h"
#include <vector>
#define UPDATE_SIZE_UNKNOWN 0xFFFFFFFF
// Registra cio' che verrebbe scritto in flash
struct UpdateClass {
  std::vector<uint8_t> flash; uint32_t want = 0; bool active = false, committed = false, noSpace = false; int failAt = -1;
  bool begin(uint32_t n) { flash.clear(); want = n; committed = false; active = !noSpace; return active; }
  size_t write(uint8_t *p, size_t n) { if (!active || (failAt >= 0 && (int)flash.size() >= failAt)) return 0; flash.insert(flash.end(), p, p + n); return n; }
  bool end(bool evenIfRemaining = false) { bool ok = active && (evenIfRemaining || flash.size() == want); active = false; committed = ok; return ok; }
  void abort() { active = false; }
};
extern UpdateClass Update;
