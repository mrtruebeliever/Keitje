// Plays every sound of the game the old way (as the firmware does) and with synth.c, and
// measures the ticks: no note is below 440 Hz, so whatever is left below 200 Hz is one.
//   python3 tools/test/run.py [folder for .wav files]
#include "synth.h"
#include "sounds.h"                     // made by run.py from src/c/snd.c
#define MAX (SYNTH_RATE * 6)

static int old_way(const SpeakerNote *n, int c, int16_t *out) {
  static const double LOUD[4] = {.8165, .5774, 1, 1};
  int k = 0;
  for (int i = 0; i < c; i++) {
    double inc = 440 * pow(2, (n[i].midi_note - 69) / 12.) / SYNTH_RATE, p = 0;
    for (int j = 0; j < n[i].duration_ms * SYNTH_RATE / 1000; j++, p += inc) {
      double t = p - floor(p), v = n[i].waveform == 0 ? sin(2 * M_PI * t) : n[i].waveform == 1 ? (t < .5 ? 1 : -1) : n[i].waveform == 2 ? (t < .25 ? 4 * t : t < .75 ? 2 - 4 * t : 4 * t - 4) : 2 * t - 1;
      out[k++] = n[i].midi_note ? v * LOUD[n[i].waveform] * n[i].velocity / 127 * 27000 : 0;
    }
  }
  return k;
}
static double low(const int16_t *x, int n) {   // the loudest below 200 Hz; tones are 80 dB down
  enum { T = 1201 };
  static double h[T];
  if (!h[T / 2]) for (int i = 0; i < T; i++) {
    double t = i - T / 2, fc = 200. / SYNTH_RATE;
    h[i] = (t ? sin(2 * M_PI * fc * t) / (M_PI * t) : 2 * fc) * (.42 + .5 * cos(2 * M_PI * t / T) + .08 * cos(4 * M_PI * t / T));
  }
  double worst = 0;
  for (int i = -T; i < n; i += 4) {
    double y = 0;
    for (int k = 0; k < T; k++) if (i + k >= 0 && i + k < n) y += h[k] * x[i + k];
    if (fabs(y) > worst) worst = fabs(y);
  }
  return worst / 32768;
}
static double rms(const int16_t *x, int n) { double e = 0; for (int i = 0; i < n; i++) e += (double)x[i] * x[i]; return sqrt(e / n) / 32768; }
static void wav(const char *dir, const char *name, const char *kind, const int16_t *x, uint32_t n) {
  char p[300]; snprintf(p, sizeof(p), "%s/%s-%s.wav", dir, name, kind);
  FILE *f = fopen(p, "wb"); if (!f) return;
  uint32_t h[11] = {0x46464952, 36 + n * 2, 0x45564157, 0x20746d66, 16, 0x00010001, SYNTH_RATE, SYNTH_RATE * 2, 0x00100002, 0x61746164, n * 2};
  fwrite(h, 4, 11, f); fwrite(x, 2, n, f); fclose(f);
}

int main(int argc, char **argv) {
  static int16_t a[MAX], b[MAX];
  static Synth s;
  int bad = 0;
  printf("%-10s %9s %9s   %s\n", "", "old tick", "new tick", "loudness new/old");
  for (int i = 0; i < N_SOUNDS; i++) {
    int n = old_way(SOUND[i].n, SOUND[i].c, a);
    synth_init(&s);
    synth_play(&s, 0, SOUND[i].n, SOUND[i].c, 211);   // 27000 / 32768
    synth_render(&s, b, n + 200);
    double o = 20 * log10(low(a, n) + 1e-9), w = 20 * log10(low(b, n + 200) + 1e-9), l = rms(b, n) / rms(a, n);
    bool ok = w < -38 && !synth_busy(&s) && b[n + 199] == 0 && l > .65;     // TICK is only 10 ms, half of it fade
    if (!ok) bad++;
    printf("%-10s %6.0f dB %6.0f dB   %.2f%s\n", SOUND[i].name, o, w, l, ok ? "" : "  FAIL");
    if (argc > 1) { wav(argv[1], SOUND[i].name, "old", a, n); wav(argv[1], SOUND[i].name, "new", b, n + 200); }
  }
  // everything at once, cut off at random moments: no jump, nothing left behind
  synth_init(&s);
  srand(3);
  for (int k = 0; k < 4000; k++) {
    if (rand() % 6 == 0) { int i = rand() % N_SOUNDS; synth_play(&s, rand() % 3, SOUND[i].n, SOUND[i].c, 211); }
    if (rand() % 20 == 0) synth_hush(&s, rand() % 4 - 1);
    synth_render(&s, b, 128);
  }
  synth_hush(&s, -1); synth_render(&s, b, 128);
  if (synth_busy(&s) || b[127]) { bad++; printf("hush left something  FAIL\n"); }
  printf(bad ? "%d PROBLEMS\n" : "all sounds fine\n", bad);
  return bad != 0;
}
