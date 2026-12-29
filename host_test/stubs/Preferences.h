#pragma once
#include "Arduino.h"
#include <map>
#include <vector>
struct Preferences {
  std::map<std::string, std::vector<uint8_t>> m;
  bool begin(const char*, bool) { return true; }
  uint8_t getUChar(const char* k, uint8_t d) { return m.count(k) ? m[k][0] : d; }
  void putUChar(const char* k, uint8_t v) { m[k] = {v}; }
  bool getBool(const char* k, bool d) { return m.count(k) ? m[k][0] : d; }
  void putBool(const char* k, bool v) { m[k] = {(uint8_t)v}; }
  size_t getBytesLength(const char* k) { return m.count(k) ? m[k].size() : 0; }
  size_t getBytes(const char* k, void* b, size_t n) { memcpy(b, m[k].data(), n); return n; }
  size_t putBytes(const char* k, const void* b, size_t n) { m[k].assign((const uint8_t*)b, (const uint8_t*)b + n); return n; }
};
