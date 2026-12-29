#pragma once
// ===== NUCLEO PPG (battito + SpO2) =====
// Derivato dal vecchio sketch di test. Novita' v4: finestra variabile (prima analisi dopo
// PPG_NMIN campioni, poi la finestra cresce fino a PPG_N e scorre), per avere il primo BPM prima.
// C++ puro: nessuna dipendenza da Arduino (compilabile e testabile su PC).
#include <stdint.h>
#include <math.h>
#include <string.h>

constexpr int   PPG_FS      = 50;    // campioni/s (sensore a 400 sps con media di 8)

#ifndef PPG_TUNE_OVERRIDE            // il simulatore su PC ridefinisce questi quattro valori
constexpr int   PPG_N       = 200;   // finestra massima: 4 s
constexpr int   PPG_NMIN    = 150;   // prima analisi dopo 3 s di segnale
constexpr int   PPG_PASSO   = 25;    // nuova analisi ogni 25 campioni (0,5 s)
constexpr int   PPG_MARGINE = 15;    // campioni scartati a inizio/fine finestra (effetti del filtro)
#endif

constexpr int   PPG_LAG_MIN = 10;    // ricerca del battito: 300 bpm
constexpr int   PPG_LAG_MAX = 75;    //                      40 bpm

constexpr float PPG_SOGLIA_DITO   = 50000.0f;  // media IR minima con il dito appoggiato
constexpr float PPG_SATURAZIONE   = 260000.0f; // fondo scala ADC a 18 bit = 262143
constexpr float PPG_PI_MINIMO     = 0.05f;     // indice di perfusione minimo (%)
constexpr float PPG_PERIODICITA   = 0.50f;     // correlazione minima tra un battito e il successivo
#ifndef PPG_STAZ_MAX
#define PPG_STAZ_MAX 2.0f                       // ampiezza massima/minima tra quarti di finestra (movimento = energia concentrata)
#endif
#ifndef PPG_LAG_FRAC
#define PPG_LAG_FRAC 0.6f                       // il lag piu' corto con picco >= frazione del massimo e' il periodo
#endif

// Curva SpO2 = A*R^2 + B*R + C (stessa curva della tabella Maxim). NON calibrata sul tuo hardware.
constexpr float SPO2_A = -45.060f;
constexpr float SPO2_B =  30.354f;
constexpr float SPO2_C =  94.845f;
// Correzione manuale da regolare confrontando con un pulsossimetro certificato
constexpr float SPO2_OFFSET = 0.0f;

enum PPGStato : uint8_t { PPG_ATTESA, PPG_NO_DITO, PPG_SATURO, PPG_DEBOLE, PPG_INSTABILE, PPG_OK };

struct PPGRisultato {
  PPGStato stato = PPG_ATTESA;
  float bpm = 0;
  float spo2 = 0;
  float R = 0;
  float perfusione = 0;     // AC/DC dell'infrarosso in %
  float qualita = 0;        // 0..1, periodicita' del segnale
  float mediaIR = 0;
};

class PPGAnalizzatore {
 public:
  void reset() { n = 0; prossima = PPG_NMIN; }
  int campioni() const { return n; }
  bool finestraPiena() const { return n >= prossima; }   // vero quando e' ora di una nuova analisi

  void aggiungi(uint32_t rosso, uint32_t infrarosso) {
    if (n < PPG_N) { red[n] = rosso; irb[n] = infrarosso; n++; }
  }

  // Media dell'infrarosso sugli ultimi k campioni (per regolare la luminosita' dei LED)
  float mediaUltimiIR(int k, bool &saturo) const {
    saturo = false;
    if (n < k || k <= 0) return 0;
    double somma = 0;
    for (int i = n - k; i < n; i++) {
      somma += irb[i];
      if (irb[i] >= PPG_SATURAZIONE || red[i] >= PPG_SATURAZIONE) saturo = true;
    }
    return (float)(somma / k);
  }

  // Analizza la finestra corrente. Finche' non e' piena la finestra cresce; poi scorre di PPG_PASSO.
  PPGRisultato calcola() {
    PPGRisultato r;
    if (n < PPG_NMIN) return r;
    analizza(r, n);
    if (n >= PPG_N) {
      memmove(red, red + PPG_PASSO, (PPG_N - PPG_PASSO) * sizeof(uint32_t));
      memmove(irb, irb + PPG_PASSO, (PPG_N - PPG_PASSO) * sizeof(uint32_t));
      n = PPG_N - PPG_PASSO;
      prossima = PPG_N;
    } else {
      prossima = n + PPG_PASSO;
      if (prossima > PPG_N) prossima = PPG_N;
    }
    return r;
  }

 private:
  uint32_t red[PPG_N], irb[PPG_N];
  int n = 0, prossima = PPG_NMIN;
  float yIR[PPG_N], yRed[PPG_N];

  // Passa-alto (media mobile di 1 s sottratta, applicata 2 volte: elimina bene la deriva
  // lenta dovuta a pressione del dito e respiro) + passa-basso (media triangolare su 5 campioni)
  static void filtra(const uint32_t *x, float *y, int nn) {
    static double cum[PPG_N + 1];
    static float hp[PPG_N];
    const int h = 25;
    for (int i = 0; i < nn; i++) hp[i] = (float)x[i];
    for (int passo = 0; passo < 2; passo++) {
      cum[0] = 0;
      for (int i = 0; i < nn; i++) cum[i + 1] = cum[i] + (double)hp[i];
      for (int i = 0; i < nn; i++) {
        int a = i - h; if (a < 0) a = 0;
        int b = i + h + 1; if (b > nn) b = nn;
        float media = (float)((cum[b] - cum[a]) / (b - a));
        hp[i] = hp[i] - media;
      }
    }
    for (int i = 0; i < nn; i++) {
      auto g = [&](int k) { k = k < 0 ? 0 : (k >= nn ? nn - 1 : k); return hp[k]; };
      y[i] = (g(i - 2) + 2 * g(i - 1) + 3 * g(i) + 2 * g(i + 1) + g(i + 2)) / 9.0f;
    }
  }

  // Ampiezza della componente a frequenza 1/periodo (finestra di Hann)
  static float ampiezzaA(const float *y, int i0, int len, float periodo) {
    const float w0 = 2.0f * (float)M_PI / periodo;
    double sc = 0, ss = 0, sw = 0;
    for (int i = 0; i < len; i++) {
      float hann = 0.5f - 0.5f * cosf(2.0f * (float)M_PI * (i + 0.5f) / len);
      float ph = w0 * i;
      sc += hann * y[i0 + i] * cosf(ph);
      ss += hann * y[i0 + i] * sinf(ph);
      sw += hann;
    }
    return (float)(2.0 * sqrt(sc * sc + ss * ss) / sw);
  }

  void analizza(PPGRisultato &r, int nn) {
    // 1) Livelli continui e saturazione
    double sIR = 0, sRed = 0;
    int saturi = 0;
    for (int i = 0; i < nn; i++) {
      sIR += irb[i]; sRed += red[i];
      if (irb[i] >= PPG_SATURAZIONE || red[i] >= PPG_SATURAZIONE) saturi++;
    }
    const float dcIR = (float)(sIR / nn), dcRed = (float)(sRed / nn);
    r.mediaIR = dcIR;

    if (dcIR < PPG_SOGLIA_DITO) { r.stato = PPG_NO_DITO; return; }
    if (saturi >= 3)            { r.stato = PPG_SATURO;  return; }

    // 2) Filtraggio
    filtra(irb, yIR, nn);
    filtra(red, yRed, nn);
    const int i0 = PPG_MARGINE;
    const int len = nn - 2 * PPG_MARGINE;

    // 3) Perfusione: ampiezza picco-picco stimata dal valore efficace
    double e2 = 0;
    for (int i = 0; i < len; i++) e2 += (double)yIR[i0 + i] * yIR[i0 + i];
    const float rms = (float)sqrt(e2 / len);
    r.perfusione = 100.0f * 2.828f * rms / dcIR;
    if (r.perfusione < PPG_PI_MINIMO || rms <= 0) { r.stato = PPG_DEBOLE; return; }

    // 3b) Stazionarieta': il polso ha ampiezza simile in tutta la finestra, un movimento brusco
    //     concentra l'energia in un tratto solo (e produrrebbe un falso periodo ben correlato)
    {
      const int q = len / 4;
      float mn = 1e30f, mx = 0;
      for (int k = 0; k < 4; k++) {
        double sq = 0;
        for (int i = k * q; i < (k + 1) * q; i++) sq += (double)yIR[i0 + i] * yIR[i0 + i];
        const float rq = sqrtf((float)(sq / q));
        if (rq < mn) mn = rq;
        if (rq > mx) mx = rq;
      }
      if (mn <= 0 || mx > PPG_STAZ_MAX * mn) { r.stato = PPG_INSTABILE; return; }
    }

    // 4) Battito: autocorrelazione (media sull'intera finestra, non sul singolo battito)
    static float ac[PPG_LAG_MAX + 2];
    const int lagMax = (len / 2 < PPG_LAG_MAX) ? len / 2 : PPG_LAG_MAX;   // finestra corta: niente battiti sotto i ~50 bpm
    const float r0 = (float)(e2 / len);
    for (int lag = PPG_LAG_MIN - 1; lag <= lagMax + 1; lag++) {
      double s = 0;
      const int m = len - lag;
      for (int i = 0; i < m; i++) s += (double)yIR[i0 + i] * yIR[i0 + i + lag];
      ac[lag] = (float)(s / m) / r0;
    }
    float massimo = 0;
    for (int lag = PPG_LAG_MIN; lag <= lagMax; lag++)
      if (ac[lag] > ac[lag - 1] && ac[lag] >= ac[lag + 1] && ac[lag] > massimo) massimo = ac[lag];
    if (massimo < PPG_PERIODICITA) { r.stato = PPG_INSTABILE; r.qualita = massimo; return; }
    int scelto = -1;   // il lag piu' corto con picco vicino al massimo (evita i multipli del periodo)
    for (int lag = PPG_LAG_MIN; lag <= lagMax; lag++) {
      if (ac[lag] > ac[lag - 1] && ac[lag] >= ac[lag + 1] && ac[lag] >= PPG_LAG_FRAC * massimo) { scelto = lag; break; }
    }
    if (scelto < 0) { r.stato = PPG_INSTABILE; return; }
    // interpolazione parabolica del picco di correlazione
    const float a = ac[scelto - 1], b = ac[scelto], c = ac[scelto + 1];
    const float den = a - 2 * b + c;
    float periodo = (float)scelto;
    if (fabsf(den) > 1e-9f) periodo += 0.5f * (a - c) / den;
    r.qualita = ac[scelto] > 1 ? 1 : ac[scelto];
    r.bpm = 60.0f * PPG_FS / periodo;

    // 5) SpO2: rapporto tra le ampiezze alla frequenza cardiaca (rosso / infrarosso)
    const float aIR = ampiezzaA(yIR, i0, len, periodo);
    const float aRed = ampiezzaA(yRed, i0, len, periodo);
    if (aIR <= 0 || dcRed <= 0) { r.stato = PPG_INSTABILE; return; }
    r.R = (aRed / dcRed) / (aIR / dcIR);
    if (r.R < 0.02f || r.R > 1.84f) { r.stato = PPG_INSTABILE; return; }
    r.spo2 = SPO2_A * r.R * r.R + SPO2_B * r.R + SPO2_C + SPO2_OFFSET;
    r.stato = PPG_OK;
  }
};

// Filtro mediano sugli ultimi 5 risultati: elimina i picchi senza fissare limiti sui valori
class MedianaMobile {
 public:
  void reset() { cnt = 0; pos = 0; }
  void aggiungi(float v) { buf[pos] = v; pos = (pos + 1) % 5; if (cnt < 5) cnt++; }
  int quanti() const { return cnt; }
  // Vero se gli ultimi k valori sono vicini tra loro (differenza massima <= tol * media)
  bool coerente(int k, float tol) const {
    if (cnt < k) return false;
    float mn = 1e30f, mx = -1e30f, somma = 0;
    for (int j = 0; j < k; j++) {
      float v = buf[(pos - 1 - j + 10) % 5];
      if (v < mn) mn = v;
      if (v > mx) mx = v;
      somma += v;
    }
    float media = somma / k;
    return media > 0 && (mx - mn) <= tol * media;
  }
  float valore() const {
    float t[5];
    for (int i = 0; i < cnt; i++) t[i] = buf[i];
    for (int i = 1; i < cnt; i++) {            // ordinamento a inserzione
      float x = t[i]; int j = i;
      while (j > 0 && t[j - 1] > x) { t[j] = t[j - 1]; j--; }
      t[j] = x;
    }
    if (cnt == 0) return 0;
    if (cnt % 2) return t[cnt / 2];
    return 0.5f * (t[cnt / 2 - 1] + t[cnt / 2]);
  }
 private:
  float buf[5];
  int cnt = 0, pos = 0;
};
// ===== FINE NUCLEO PPG =====
