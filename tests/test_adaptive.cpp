#include "../calm_device/adaptive.h"
#include <cstdio>
#include <cstdlib>
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
int fails = 0;

// "Utente" simulato: ogni tecnica ha un tasso di recupero base; per i respiratori il ritmo ideale e' l'indice 4.
static float userRate(int tech, int paceIdx, AdRng& r) {
  static const float base[11] = {0, 0.10f, 0.08f, 0.12f, 0.20f, 0.14f, 0.09f, 0, 0, 0, 0};
  float b = base[tech];
  if (tech >= 1 && tech <= 5) b *= 1.0f - 0.08f * abs(paceIdx - 4);
  return b + (r.f() - 0.5f) * 0.03f;
}

int main() {
  // 1) Prima di tutto le tecniche mai provate (panico: 3 candidate => le prime 3 sessioni sono tutte diverse)
  { AdHistory h; AdRng r(1); int seen[11] = {0};
    for (int i = 0; i < 3; i++) { int t = adChoose(h, 0, r); seen[t]++; adRecord(h, 0, t, 120, 100, 120); }
    CHECK(seen[3] == 1 && seen[4] == 1 && seen[5] == 1); }

  // 2) Con una tecnica nettamente migliore: converge a sceglierla spesso, ma le altre restano possibili
  for (int ctx = 0; ctx < 2; ctx++) {
    AdHistory h; AdRng r(42 + ctx); int cnt[11] = {0}; int late[11] = {0};
    for (int s = 0; s < 300; s++) {
      int t = adChoose(h, ctx, r); cnt[t]++; if (s >= 100) late[t]++;
      float start = 120, dur = 180; float rate = userRate(t, h.t[ctx][t].paceIdx, r);
      float end = start - rate * start * dur / 60.0f; if (end < 40) end = 40;
      adRecord(h, ctx, t, start, end, dur);
    }
    printf("ctx %d scelte (dopo 100): ", ctx); for (int i = 1; i <= 10; i++) if (late[i]) printf("t%d=%d ", i, late[i]); printf("\n");
    CHECK(late[4] > 100);                    // il migliore domina (>50% di 200)
    int others = 0; for (int i = 1; i <= 10; i++) if (i != 4 && late[i] > 0) others++;
    CHECK(others >= 1);                      // varieta' mantenuta
    CHECK(h.t[ctx][4].paceIdx >= 3);         // il ritmo e' salito verso l'ottimo (indice 4)
  }

  // 3) Mai due volte di fila la stessa quando c'e' un'alternativa vicina (peso x0,35): ripetizioni ridotte
  { AdHistory h; AdRng r(7); int rep = 0, prev = -1, N = 400;
    for (int s = 0; s < N; s++) { int t = adChoose(h, 1, r); if (t == prev) rep++; prev = t;
      adRecord(h, 1, t, 110, 100, 120); }
    printf("ripetizioni consecutive con tecniche equivalenti: %d/%d\n", rep, N);
    CHECK(rep < N / 5 + 20); }

  // 4) Sessioni non valutabili non producono punteggio
  { AdHistory h; CHECK(adRecord(h, 0, 3, 120, 100, 30) == -9.0f); CHECK(h.t[0][3].scored == 0 && h.t[0][3].uses == 1);
    CHECK(adRecord(h, 0, 3, 0, 0, 200) == -9.0f);
    float v = adRecord(h, 0, 3, 120, 96, 120); CHECK(fabsf(v - 0.10f) < 1e-4f); }

  // 5) Un recupero negativo (BPM salito) viene limitato e abbassa il punteggio
  { AdHistory h; adRecord(h, 0, 5, 100, 150, 120); CHECK(h.t[0][5].score >= -0.3f - 1e-6f && h.t[0][5].score < 0); }

  // 6) Persistenza e blob corrotto
  { AdHistory h; AdRng r(3); for (int i = 0; i < 20; i++) { int t = adChoose(h, 0, r); adRecord(h, 0, t, 120, 105, 150); }
    AdHistory h2; CHECK(adLoad(h2, &h, sizeof h)); CHECK(memcmp(&h, &h2, sizeof h) == 0);
    AdHistory h3; CHECK(!adLoad(h3, &h, sizeof h - 1));
    AdHistory bad = h; bad.version = 99; CHECK(!adLoad(h3, &bad, sizeof bad));
    bad = h; bad.t[0][3].score = NAN; CHECK(!adLoad(h3, &bad, sizeof bad));
    bad = h; bad.t[1][2].paceIdx = 77; CHECK(!adLoad(h3, &bad, sizeof bad)); }

  // 7) Obiettivo e limiti
  CHECK(adTargetBpm(150) == 95.0f && adTargetBpm(100) == 80.0f && adTargetBpm(65) == 60.0f);
  CHECK(adPaceFor(AdHistory(), 0, 6) == 1.0f);

  printf(fails ? "\n%d FALLITI\n" : "\nTutti i test superati\n", fails);
  return fails ? 1 : 0;
}
