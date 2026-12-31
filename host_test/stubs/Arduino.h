#pragma once
// Stub per compilare il firmware sul PC (non e' il vero core ESP32)
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#include <string>
#include <algorithm>
#define ESP_ARDUINO_VERSION_MAJOR 3
class __FlashStringHelper;
#define radians(d) ((d)*0.017453292519943295)
#define PROGMEM
#define PSTR(x) x
#define pgm_read_byte(a) (*(const uint8_t*)(a))
#define pgm_read_word(a) (*(const uint16_t*)(a))
#define pgm_read_dword(a) (*(const uint32_t*)(a))
#define pgm_read_pointer(a) (*(void* const*)(a))
#define F(x) x
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define constrain(a,lo,hi) ((a)<(lo)?(lo):((a)>(hi)?(hi):(a)))
typedef uint8_t byte;
extern uint32_t g_millis;
inline uint32_t millis() { return g_millis; }
inline void delay(uint32_t ms) { g_millis += ms; }
inline void pinMode(int, int) {}
extern int g_button;
inline int digitalRead(int) { return g_button; }
void ledcAttachChannel(int, uint32_t, uint8_t, uint8_t);
void ledcWrite(int, uint32_t);
void ledcChangeFrequency(int, uint32_t, uint8_t);
inline uint32_t esp_random() { return 0x1234567u; }
class String : public std::string {
 public:
  String() {} String(const char* s) : std::string(s) {} String(const std::string& s) : std::string(s) {}
  long toInt() const { return atol(c_str()); }
  const char* c_str() const { return std::string::c_str(); }
  void replace(const char* a, const char* b) { size_t p = find(a); while (p != npos) { std::string::replace(p, strlen(a), b); p = find(a, p + strlen(b)); } }
};
inline const char* FPSTR(const char* s) { return s; }
class Print {
 public:
  virtual ~Print() {}
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t* b, size_t n) { size_t k = 0; while (n--) k += write(*b++); return k; }
  size_t write(const char* s) { return write((const uint8_t*)s, strlen(s)); }
  size_t print(const char* s) { return write(s); }
  size_t print(const __FlashStringHelper* s) { return write((const char*)s); }
  size_t print(char c) { return write((uint8_t)c); }
  size_t print(const String& s) { return write(s.c_str()); }
  size_t print(int v, int base = 10) { char b[24]; snprintf(b, sizeof b, "%d", v); return write(b); }
  size_t print(unsigned v, int base = 10) { char b[24]; snprintf(b, sizeof b, "%u", v); return write(b); }
  size_t print(long v, int base = 10) { char b[24]; snprintf(b, sizeof b, "%ld", v); return write(b); }
  size_t print(double v, int d = 2) { char b[32]; snprintf(b, sizeof b, "%.*f", d, v); return write(b); }
  size_t println() { return write("\n"); }
  size_t println(const char* s) { print(s); return println(); }
  size_t println(const String& s) { print(s); return println(); }
  size_t println(int v) { print(v); return println(); }
  size_t printf(const char* f, ...) { char b[256]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return write(b); }
};
struct SerialClass : Print { size_t write(uint8_t c) override { return 0; } void begin(int) {} } ;
extern SerialClass Serial;
struct EspClass { void restart(); };
extern EspClass ESP;
#ifndef _swap_int16_t
#define _swap_int16_t(a, b) { int16_t t = a; a = b; b = t; }
#endif
#include <algorithm>
using std::min; using std::max;   // come nel core ESP32 3.x
