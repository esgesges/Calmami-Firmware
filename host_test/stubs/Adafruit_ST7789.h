#pragma once
#include "Adafruit_GFX.h"
#include "SPI.h"
extern uint16_t g_fb[240 * 320];
extern int g_oob;
struct Adafruit_ST7789 : public Adafruit_GFX {
  Adafruit_ST7789(SPIClass*, int, int, int) : Adafruit_GFX(240, 320) {}
  void init(int, int) {}
  void setSPISpeed(uint32_t) {}
  void drawPixel(int16_t x, int16_t y, uint16_t c) override {
    if (x < 0 || y < 0 || x >= 240 || y >= 320) { if (g_oob++ < 6) fprintf(stderr, "OOB (%d,%d) t=%u\n", x, y, g_millis); return; }
    g_fb[y * 240 + x] = c;
  }
};
