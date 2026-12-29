#pragma once
// Due MAX30102 e fuel gauge MAX17048 (con stato di ricarica).
// Logica derivata dallo sketch di test funzionante (identificatori italiani mantenuti).
#include <Arduino.h>
#include <Wire.h>
#include "MAX30105.h"
#include "hardware.h"
#include "ppg.h"

// ---------------- Parameters ----------------
constexpr bool     PPG_DEBUG = false;              // true: una riga Serial per risultato (2 al secondo)
constexpr uint32_t I2C_HZ = 100000;                // conservative: no external pull-ups on the schematic
constexpr uint8_t  AMP_DEFAULT = 60;               // initial LED current (about 12 mA)
constexpr uint8_t  AMP_MIN = 20;
constexpr uint8_t  AMP_MAX = 192;                  // about 38 mA
constexpr float    IR_OBIETTIVO = 140000.0f;       // ideal IR level (full scale 262143)
constexpr unsigned long RITENTA_SENSORE_MS = 3000;
constexpr unsigned long SENSORE_FERMO_MS   = 2000; // no samples for 2 s = sensor lost
// Velocita' di misura (valori scelti con simulazione, vedi README): primo BPM ~4,3 s dopo l'appoggio del dito
constexpr int      COERENZA_K   = 2;               // risultati consecutivi concordi richiesti
constexpr float    TOLLERANZA_COERENZA = 0.15f;    // ...entro il 15%
constexpr int      SALTA_CAMPIONI = 20;            // 0,4 s di assestamento dopo l'appoggio del dito
constexpr int      STEP_PER_SEC = PPG_FS / PPG_PASSO;      // risultati al secondo (2)
constexpr int      FALLIMENTI_DEBOLE = 3 * STEP_PER_SEC;   // 3 s di segnale saturo/debole/instabile
constexpr int      FALLIMENTI_INCOERENTE = 4 * STEP_PER_SEC; // 4 s di risultati incoerenti

struct Sensore {
  const char* nome;
  TwoWire* bus;
  int sda, scl;
  MAX30105 dev;
  PPGAnalizzatore ppg;
  MedianaMobile medBpm, medSpo2;

  bool busAttivo = false;
  bool ok = false;
  unsigned long ultimoTentativo = 0;
  unsigned long ultimoControllo = 0;
  unsigned long ultimoCampione = 0;
  unsigned long ultimaRegolazione = 0;
  uint8_t ampiezza = AMP_DEFAULT;
  float irVeloce = 0;          // fast IR average (about 0.2 s): finger present?
  bool ditoVeloce = false;

  bool misuraPronta = false;
  bool valido = false;
  int fallimenti = 0;
  PPGStato stato = PPG_ATTESA;
  float bpmMostrato = 0, spo2Mostrato = 0;
  float R = 0, perfusione = 0, mediaIR = 0, qualita = 0;
  int saltaCampioni = 0;       // campioni ancora da scartare dopo l'appoggio del dito

  Sensore(const char* n, TwoWire* b, int d, int c) : nome(n), bus(b), sda(d), scl(c) {}
};

Sensore s1("SENSORE 1", &Wire, S1_SDA, S1_SCL);
Sensore s2("SENSORE 2", &Wire1, S2_SDA, S2_SCL);

// ---------------- Battery gauge ----------------
bool  gaugePresent = false;      // set at boot: if the MAX17048 does not answer, it is never polled again
bool  batteriaOK = false;
float batteriaVolt = 0.0f;
float batteriaPercento = 0.0f;
float batteriaRate = 0.0f;       // %/h dal registro CRATE (positivo = in carica)
bool  inCarica = false;          // carica in corso
bool  alimentatoUSB = false;     // batteria piena e ancora su USB
unsigned long ultimoAggBatteria = 0;

bool leggiRegistroBatteria(uint8_t registro, uint16_t &valore) {
  Wire.beginTransmission(0x36);
  Wire.write(registro);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)0x36, (uint8_t)2) != 2) return false;
  uint8_t alto = Wire.read();
  uint8_t basso = Wire.read();
  valore = ((uint16_t)alto << 8) | basso;
  return true;
}

bool aggiornaBatteria() {
  // Wire is shared with sensor 1: move it to pins 1/2 for a few ms, then put it back on 7/6.
  // The sensor keeps its configuration and its FIFO (32 samples = 640 ms) does not overflow,
  // so no re-initialization is needed.
  if (s1.busAttivo) Wire.end();
  Wire.begin(BAT_SDA, BAT_SCL);
  Wire.setClock(I2C_HZ);

  double sommaV = 0;
  int letture = 0;
  uint16_t registroSOC = 0, registroRate = 0;
  bool okSOC = leggiRegistroBatteria(0x04, registroSOC);
  bool okRate = leggiRegistroBatteria(0x16, registroRate);   // CRATE: 0,208 %/h per LSB, con segno
  for (int i = 0; i < 3; i++) {
    uint16_t registroV = 0;
    if (leggiRegistroBatteria(0x02, registroV)) { sommaV += registroV; letture++; }
    delay(3);
  }

  Wire.end();
  Wire.begin(S1_SDA, S1_SCL);
  Wire.setClock(I2C_HZ);
  s1.busAttivo = true;

  if (letture == 0 || !okSOC) { batteriaOK = false; return false; }

  batteriaVolt = (float)(sommaV / letture) * 0.000078125f;   // 78.125 uV per unit
  batteriaPercento = registroSOC / 256.0f;
  if (batteriaPercento > 100.0f) batteriaPercento = 100.0f;
  batteriaOK = true;
  if (okRate) {
    batteriaRate = (float)(int16_t)registroRate * 0.208f;
    // isteresi: si accende sopra +0,6 %/h, si spegne sotto +0,2 %/h
    if (batteriaRate >= 0.6f) inCarica = true;
    else if (batteriaRate < 0.2f) inCarica = false;
    alimentatoUSB = !inCarica && batteriaVolt >= 4.15f && batteriaRate >= -1.0f;
  }
  return true;
}

// Lettura ogni ~5 s (richiede di spostare Wire per pochi ms)
void batteriaTick(bool forza = false) {
  if (!gaugePresent) return;
  if (!forza && millis() - ultimoAggBatteria < 5000) return;
  ultimoAggBatteria = millis();
  aggiornaBatteria();
}

// ---------------- Sensori ----------------
void azzeraMisura(Sensore &s) {
  s.ppg.reset();
  s.medBpm.reset();
  s.medSpo2.reset();
  s.valido = false;
  s.misuraPronta = false;
  s.fallimenti = 0;
  s.stato = PPG_ATTESA;
  s.irVeloce = 0;
  s.ditoVeloce = false;
  s.saltaCampioni = 0;
}

void applicaAmpiezza(Sensore &s, uint8_t valore) {
  s.ampiezza = valore;
  s.dev.setPulseAmplitudeRed(valore);
  s.dev.setPulseAmplitudeIR(valore);
}

bool avviaSensore(Sensore &s) {
  if (s.busAttivo) {
    s.bus->end();
    delay(10);
  }
  s.bus->begin(s.sda, s.scl);
  s.bus->setClock(I2C_HZ);
  s.busAttivo = true;

  if (!s.dev.begin(*s.bus, I2C_HZ)) return false;

  // brightness, average 8, red+IR mode, 400 Hz -> 50 samples/s, pulse 411 us, full scale 4096 nA
  s.ampiezza = AMP_DEFAULT;
  s.dev.setup(s.ampiezza, 8, 2, 400, 411, 4096);
  s.dev.clearFIFO();

  azzeraMisura(s);
  s.ultimoCampione = millis();
  s.ultimoControllo = millis();
  s.ultimaRegolazione = millis();
  return true;
}

// Retry the connection every 3 s (both sensors)
void ritentaSensore(Sensore &s) {
  if (s.ok || millis() - s.ultimoTentativo < RITENTA_SENSORE_MS) return;
  s.ultimoTentativo = millis();
  Serial.printf("[%s] Nuovo tentativo di inizializzazione...\n", s.nome);
  s.ok = avviaSensore(s);
  Serial.printf("[%s] %s\n", s.nome, s.ok ? "Inizializzato correttamente" : "Ancora non rilevato");
}

// Read the FIFO every 25 ms (new sample every 20 ms, FIFO of 32 = 640 ms)
void leggiSensore(Sensore &s) {
  if (!s.ok) return;

  unsigned long ora = millis();
  if (ora - s.ultimoControllo < 25) return;

  bool pausaLunga = (ora - s.ultimoControllo) > 500;
  s.ultimoControllo = ora;

  if (pausaLunga) {
    // Probable FIFO overflow: samples are no longer consecutive
    s.dev.clearFIFO();
    azzeraMisura(s);
    Serial.printf("[%s] Pausa lunga nelle letture: finestra azzerata\n", s.nome);
    return;
  }

  s.dev.check();
  while (s.dev.available()) {
    uint32_t rosso = s.dev.getFIFORed();
    uint32_t ir = s.dev.getFIFOIR();
    s.irVeloce = (s.irVeloce == 0) ? (float)ir : 0.9f * s.irVeloce + 0.1f * (float)ir;
    const bool prima = s.ditoVeloce;
    if (s.irVeloce >= PPG_SOGLIA_DITO) s.ditoVeloce = true;
    else if (s.irVeloce < 0.8f * PPG_SOGLIA_DITO) s.ditoVeloce = false;
    if (!prima && s.ditoVeloce) {
      // Dito appena appoggiato: il gradino dal buio al segnale falserebbe l'analisi per secondi.
      // Si riparte da zero e si scartano i primi campioni (transitorio).
      s.ppg.reset(); s.medBpm.reset(); s.medSpo2.reset();
      s.valido = false; s.fallimenti = 0; s.stato = PPG_ATTESA;
      s.saltaCampioni = SALTA_CAMPIONI;
    } else if (prima && !s.ditoVeloce) {
      // Dito tolto: il valore sparisce subito
      s.ppg.reset(); s.medBpm.reset(); s.medSpo2.reset();
      s.valido = false; s.fallimenti = 0; s.stato = PPG_ATTESA; s.saltaCampioni = 0;
    }
    if (s.saltaCampioni > 0) s.saltaCampioni--;
    else s.ppg.aggiungi(rosso, ir);
    s.dev.nextSample();
    s.ultimoCampione = ora;
  }

  // Sensor unplugged or bus stuck: no samples for 2 s
  if (ora - s.ultimoCampione > SENSORE_FERMO_MS) {
    s.ok = false;
    s.ultimoTentativo = ora;
    azzeraMisura(s);
    Serial.printf("[%s] Nessun dato: sensore perso, riprovo...\n", s.nome);
  }
}

// Keep the IR signal close to IR_OBIETTIVO: neither saturated nor too weak
void regolaLuminosita(Sensore &s) {
  if (s.ppg.campioni() < 50) return;
  if (millis() - s.ultimaRegolazione < 1500) return;

  bool saturo = false;
  float media = s.ppg.mediaUltimiIR(50, saturo);
  float fattore = 1.0f;

  if (saturo || media > 230000.0f) {
    fattore = saturo ? 0.6f : IR_OBIETTIVO / media;
  } else if (media >= PPG_SOGLIA_DITO && media < 90000.0f) {
    fattore = IR_OBIETTIVO / media;
  } else if (media < PPG_SOGLIA_DITO && s.ampiezza != AMP_DEFAULT) {
    fattore = (float)AMP_DEFAULT / s.ampiezza;      // finger removed: back to the initial brightness
  }

  if (fattore < 0.5f) fattore = 0.5f;
  if (fattore > 2.0f) fattore = 2.0f;

  int nuova = (int)lroundf(s.ampiezza * fattore);
  if (nuova < AMP_MIN) nuova = AMP_MIN;
  if (nuova > AMP_MAX) nuova = AMP_MAX;

  if (nuova != s.ampiezza) {
    if (PPG_DEBUG)
      Serial.printf("[%s] Luminosita' LED %u -> %d (IR medio %.0f%s)\n",
                    s.nome, s.ampiezza, nuova, media, saturo ? ", saturo" : "");
    applicaAmpiezza(s, (uint8_t)nuova);
    s.ppg.reset();           // finestra con livelli diversi: non confrontabile
    s.medBpm.reset(); s.medSpo2.reset();
    s.ultimaRegolazione = millis();
  }
}

void elaboraSensore(Sensore &s) {
  if (!s.ok) return;

  regolaLuminosita(s);
  if (!s.ppg.finestraPiena()) return;

  PPGRisultato r = s.ppg.calcola();
  s.stato = r.stato;
  s.R = r.R;
  s.qualita = r.qualita;
  s.perfusione = r.perfusione;
  s.mediaIR = r.mediaIR;
  s.misuraPronta = true;

  if (r.stato == PPG_NO_DITO) {
    s.medBpm.reset();
    s.medSpo2.reset();
    s.valido = false;
    s.fallimenti = 0;
  } else if (r.stato == PPG_OK) {
    s.medBpm.aggiungi(r.bpm);
    s.medSpo2.aggiungi(r.spo2);
    if (s.medBpm.coerente(COERENZA_K, TOLLERANZA_COERENZA)) {
      s.valido = true;
      s.fallimenti = 0;
      s.bpmMostrato = s.medBpm.valore();     // median of the last 5 results
      s.spo2Mostrato = s.medSpo2.valore();
    } else if (++s.fallimenti >= FALLIMENTI_INCOERENTE) {
      s.medBpm.reset(); s.medSpo2.reset(); s.valido = false; s.fallimenti = 0;
    }
  } else if (++s.fallimenti >= FALLIMENTI_DEBOLE) {   // saturo / debole / instabile per 3 s
    s.medBpm.reset(); s.medSpo2.reset(); s.valido = false; s.fallimenti = 0;
  }

  if (PPG_DEBUG) {
    static const char* nomiStato[] = {"attesa", "nessun dito", "saturo", "debole", "instabile", "ok"};
    Serial.printf("[%s] stato=%s bpm=%.1f spo2=%.1f R=%.3f PI=%.2f%% q=%.2f LED=%u -> %s %.0f bpm %.0f%%\n",
                  s.nome, nomiStato[r.stato], r.bpm, r.spo2, r.R, r.perfusione, r.qualita,
                  s.ampiezza, s.valido ? "VALIDO" : "no", s.bpmMostrato, s.spo2Mostrato);
  }
}

// ---------------- Values used by the UI ----------------
bool sensorUsable(const Sensore &s) { return s.ok && s.ditoVeloce; }

// Media dei sensori validi con il dito sopra; 0 = nessuna misura. E' il valore "grezzo": oscilla di qualche BPM.
float rawBpm() {
  int n = 0; float sum = 0;
  if (sensorUsable(s1) && s1.valido) { sum += s1.bpmMostrato; n++; }
  if (sensorUsable(s2) && s2.valido) { sum += s2.bpmMostrato; n++; }
  return n ? sum / n : 0;
}
// BPM mostrato = media degli ultimi 10 s (circa 10-15 battiti). Il primo valore esce subito: la media non ritarda
// il primo BPM. Una lettura lontana dalla media viene ignorata, a meno che non insista per 3 s (6 s se
// e' oltre il 30%: salti cosi' di solito sono movimenti del dito). Allora la media riparte da li'.
constexpr int      BPM_MEDIA_N = 20;               // letture mediate, una ogni 500 ms
constexpr uint32_t BPM_PASSO_MS = 500;
constexpr float    BPM_ANOMALO = 0.12f;            // oltre il 12% dalla media
constexpr int      BPM_ANOMALI = 6, BPM_ANOMALI_MAX = 12;   // 3 s e 6 s
constexpr uint32_t BPM_TIENI_MS = 5000;            // segnale perso con il dito ancora appoggiato: si tiene l'ultimo valore
struct BpmStabile {
  float v[BPM_MEDIA_N], sosp[BPM_ANOMALI_MAX];
  int n = 0, pos = 0, ns = 0; float mostrato = 0;
  void reset() { n = pos = ns = 0; mostrato = 0; }
  float media() const { float a = 0; for (int i = 0; i < n; i++) a += v[i]; return n ? a / n : 0; }
  void metti(float x) { v[pos] = x; pos = (pos + 1) % BPM_MEDIA_N; if (n < BPM_MEDIA_N) n++; }
  void aggiungi(float x) {
    if (x <= 0) { reset(); return; }
    const float m = media();
    if (n >= 3 && fabsf(x - m) > BPM_ANOMALO * m) {
      sosp[ns++] = x;
      if (ns < (fabsf(x - m) > 0.30f * m ? BPM_ANOMALI_MAX : BPM_ANOMALI)) return;
      n = pos = 0;
      for (int i = ns - 3; i < ns; i++) metti(sosp[i]);
      mostrato = media();
    } else metti(x);
    ns = 0;
    const float a = media();
    if (n == 1 || fabsf(a - mostrato) >= 0.8f) mostrato = a;      // evita che l'ultima cifra balli tra due valori
  }
};
BpmStabile bpmStab;
bool anyFinger();
void bpmTick() {                                   // da chiamare a ogni giro di loop
  static uint32_t ultimo = 0;
  const float r = rawBpm();
  if (r <= 0) {
    if (!anyFinger() || millis() - ultimo > BPM_TIENI_MS) bpmStab.reset();
    return;
  }
  if (bpmStab.n && millis() - ultimo < BPM_PASSO_MS) return;
  ultimo = millis();
  bpmStab.aggiungi(r);
}
int combinedBpm() { return (int)(bpmStab.mostrato + 0.5f); }
bool anyFinger() { return sensorUsable(s1) || sensorUsable(s2); }

// SpO2 media dei sensori validi (0 = nessuna misura). Curva NON calibrata: valore indicativo.
int combinedSpo2() {
  int n = 0; float sum = 0;
  if (sensorUsable(s1) && s1.valido && s1.spo2Mostrato > 0) { sum += s1.spo2Mostrato; n++; }
  if (sensorUsable(s2) && s2.valido && s2.spo2Mostrato > 0) { sum += s2.spo2Mostrato; n++; }
  if (!n) return 0;
  int v = (int)(sum / n + 0.5f);
  return v < 70 ? 70 : (v > 100 ? 100 : v);
}

// Qualita' del segnale 0..3 (migliore dei due sensori): 0 nessun dito, 1 in misura, 2 buono, 3 ottimo
int signalBars() {
  int best = 0;
  const Sensore* ss[2] = {&s1, &s2};
  for (int i = 0; i < 2; i++) {
    const Sensore& s = *ss[i];
    if (!s.ok || !s.ditoVeloce) continue;
    int b = 1;
    if (s.valido) b = (s.qualita >= 0.8f) ? 3 : 2;
    if (b > best) best = b;
  }
  return best;
}
