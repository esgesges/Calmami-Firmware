#pragma once
#include <Arduino.h>

#if ESP_ARDUINO_VERSION_MAJOR < 3
#error "This firmware needs the ESP32 Arduino core 3.x (ledcAttachChannel API)"
#endif

// ---------------- Pins (verified against the old working test sketch) ----------------
constexpr int PIN_TFT_CS = 10, PIN_TFT_DC = 9, PIN_TFT_RST = 8;
constexpr int PIN_TFT_MOSI = 11, PIN_TFT_SCLK = 12;
constexpr int PIN_BACKLIGHT = 18;                 // -> R16 -> Q1 (active HIGH)

constexpr int S1_SDA = 7,  S1_SCL = 6;            // sensor 1 -> Wire
constexpr int S2_SDA = 15, S2_SCL = 16;           // sensor 2 -> Wire1
constexpr int BAT_SDA = 1, BAT_SCL = 2;           // MAX17048 (Wire is moved here for a few ms)

constexpr int PIN_BTN    = 3;                     // external pull-up, pressed = LOW
constexpr int PIN_BUZZER = 21;                    // passive buzzer, PWM
constexpr int PIN_LED_G1 = 13, PIN_LED_G2 = 14, PIN_LED_B = 17;   // active HIGH

// ---------------- PWM (LEDC) plan ----------------
// On the ESP32-S3 LEDC channels are paired (0-1, 2-3, 4-5, 6-7) and share a timer, so
// paired channels must use the same frequency. The buzzer changes frequency, so it gets
// its own pair.  ch0,1 -> green LEDs, ch2 -> blue LED (1 kHz) | ch4 -> backlight (20 kHz) | ch6 -> buzzer
constexpr uint8_t  CH_G1 = 0, CH_G2 = 1, CH_B = 2, CH_BL = 4, CH_BUZ = 6;
constexpr uint32_t PWM_LED_HZ = 1000;
constexpr uint8_t  PWM_LED_BIT = 8;
constexpr uint32_t PWM_BL_HZ = 20000;             // above the audible range
constexpr uint8_t  PWM_BL_BIT = 10;
constexpr uint32_t PWM_BL_MAX = 1023;
constexpr uint32_t PWM_BL_MIN = 40;               // below ~4% the transistor does not switch cleanly

// ---------------- Backlight ----------------
// level 0..100 = luminosita' scelta. Da 0 a BL_DEEP (schermo a riposo) scende sotto il minimo: la frequenza cala a 5 kHz,
// cosi' l'impulso resta lungo quanto basta al transistor (12/1024 a 5 kHz = 2,3 us; 40/1024 a 20 kHz = 2 us).
constexpr float    BL_DEEP = -10.0f;
constexpr uint32_t PWM_BL_DEEP_HZ = 5000;
constexpr uint32_t PWM_BL_DEEP_MIN = 12;          // circa 1,2%
inline void backlightSetLevel(float level) {
  static bool deep = false;
  if (level < BL_DEEP) level = BL_DEEP;
  if (level > 100.0f) level = 100.0f;
  const bool d = level < 0.0f;
  if (d != deep) { deep = d; ledcWrite(PIN_BACKLIGHT, PWM_BL_MIN); ledcChangeFrequency(PIN_BACKLIGHT, d ? PWM_BL_DEEP_HZ : PWM_BL_HZ, PWM_BL_BIT); }
  const float x = level / (d ? BL_DEEP : 100.0f);
  const uint32_t duty = d ? PWM_BL_MIN - (uint32_t)((PWM_BL_MIN - PWM_BL_DEEP_MIN) * x + 0.5f)
                          : PWM_BL_MIN + (uint32_t)((PWM_BL_MAX - PWM_BL_MIN) * x * x);   // quadratic curve
  ledcWrite(PIN_BACKLIGHT, duty);
}

// ---------------- LEDs ----------------
inline void ledWriteFloat(int pin, float x) {      // x = 0..1, quadratic curve
  if (x < 0.0f) x = 0.0f;
  if (x > 1.0f) x = 1.0f;
  ledcWrite(pin, (uint32_t)(255.0f * x * x + 0.5f));
}
inline void ledBlue(float x)  { ledWriteFloat(PIN_LED_B, x); }
inline void ledGreen(float x) { ledWriteFloat(PIN_LED_G1, x); ledWriteFloat(PIN_LED_G2, x); }
inline void ledsOff() { ledcWrite(PIN_LED_G1, 0); ledcWrite(PIN_LED_G2, 0); ledcWrite(PIN_LED_B, 0); }

// ---------------- Display: luminosita' (%) ----------------
// Sul dispositivo si regola di 1% in 1%. I 5 livelli servono al protocollo BLE (indice 0-4) e alla guida iniziale.
constexpr uint8_t BL_MIN = 5;
constexpr uint8_t BL_LEVELS[] = {15, 30, 50, 75, 100};
constexpr int BL_N = sizeof(BL_LEVELS);

// ---------------- Buzzer ----------------
// Il volume e' il duty del PWM: 0 = spento, poi basso/medio/alto (50% = massimo possibile).
constexpr uint8_t BUZ_DUTY[] = {0, 10, 36, 127};
constexpr int BUZ_N = sizeof(BUZ_DUTY);
uint8_t buzVol = 2;                               // indice in BUZ_DUTY

struct Note { uint16_t freq; uint16_t ms; };      // freq 0 = pausa
constexpr int NOTE_Q = 10;
Note noteQ[NOTE_Q]; uint8_t noteHead = 0, noteCount = 0;
bool noteSoft = false;                            // note "soft": un terzo del volume
unsigned long noteEnd = 0; bool noteActive = false;

inline void buzzerOff() {
  ledcWrite(PIN_BUZZER, 0);
  noteActive = false; noteCount = 0; noteHead = 0;
}
inline void buzzerStartNote(const Note &n) {
  uint8_t duty = BUZ_DUTY[buzVol];
  if (noteSoft) duty = duty / 3 > 0 ? duty / 3 : (duty ? 1 : 0);
  if (n.freq == 0 || duty == 0) ledcWrite(PIN_BUZZER, 0);
  else { ledcChangeFrequency(PIN_BUZZER, n.freq, 8); ledcWrite(PIN_BUZZER, duty); }
  noteEnd = millis() + n.ms; noteActive = true;
}
// Accoda una sequenza (non bloccante). A volume 0 non fa nulla.
inline void buzzerPlay(const Note *seq, uint8_t n, bool soft = false) {
  if (BUZ_DUTY[buzVol] == 0) return;
  if (!noteActive) { noteSoft = soft; noteCount = 0; noteHead = 0; }
  for (uint8_t i = 0; i < n && noteCount < NOTE_Q; i++) {
    noteQ[(noteHead + noteCount) % NOTE_Q] = seq[i]; noteCount++;
  }
}
inline void buzzerTick() {
  const unsigned long now = millis();
  if (noteActive && (long)(now - noteEnd) >= 0) { ledcWrite(PIN_BUZZER, 0); noteActive = false; }
  if (!noteActive && noteCount) {
    Note n = noteQ[noteHead]; noteHead = (noteHead + 1) % NOTE_Q; noteCount--;
    buzzerStartNote(n);
  }
}
// Suoni dell'interfaccia
inline void buzzClick()  { const Note n[] = {{1900, 14}};                         buzzerPlay(n, 1); }
inline void buzzSelect() { const Note n[] = {{1500, 30}, {2300, 50}};             buzzerPlay(n, 2); }
inline void buzzCount()  { const Note n[] = {{1250, 30}};                         buzzerPlay(n, 1); }
inline void buzzPhase()  { const Note n[] = {{2400, 40}};                         buzzerPlay(n, 1, true); }
inline void buzzStart()  { const Note n[] = {{1046, 90}, {0, 20}, {1318, 90}, {0, 20}, {1568, 140}}; buzzerPlay(n, 5); }
inline void buzzEnd()    { const Note n[] = {{1568, 120}, {0, 20}, {1318, 120}, {0, 20}, {1046, 260}}; buzzerPlay(n, 5); }
inline void buzzEmergency() { const Note n[] = {{2600, 140}, {0, 60}, {2600, 140}, {0, 60}, {2600, 140}, {0, 60}, {3200, 300}}; buzzerPlay(n, 7); }
inline void buzzError()  { const Note n[] = {{400, 120}, {0, 40}, {300, 200}};    buzzerPlay(n, 3); }

// ---------------- Init ----------------
inline void pwmInit() {
  ledcAttachChannel(PIN_LED_G1,    PWM_LED_HZ, PWM_LED_BIT, CH_G1);
  ledcAttachChannel(PIN_LED_G2,    PWM_LED_HZ, PWM_LED_BIT, CH_G2);
  ledcAttachChannel(PIN_LED_B,     PWM_LED_HZ, PWM_LED_BIT, CH_B);
  ledcAttachChannel(PIN_BACKLIGHT, PWM_BL_HZ,  PWM_BL_BIT,  CH_BL);
  ledcAttachChannel(PIN_BUZZER,    2000,       8,           CH_BUZ);
  ledsOff();
  ledcWrite(PIN_BACKLIGHT, 0);                     // display stays dark until the first frame is drawn
  ledcWrite(PIN_BUZZER, 0);
}
