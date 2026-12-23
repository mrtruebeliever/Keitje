#include "synth.h"

#define RAMP 96                 // samples, 6 ms; short notes get half of it

// Hz * 256 of the top octave, MIDI 108..119; the others are halves of it.
static const uint32_t TOP[12] = {1071618, 1135340, 1202851, 1274376, 1350154, 1430439, 1515497, 1605613, 1701088, 1802240, 1909407, 2022946};

static uint32_t inc_of(int midi) {
  if (midi < 24 || midi > 119) return 0;
  uint32_t f = TOP[midi % 12] >> (9 - midi / 12);
  return (uint32_t)(((uint64_t)f << 24) / SYNTH_RATE);
}

void synth_init(Synth *s) {
  memset(s, 0, sizeof(*s));
  for (int i = 0; i <= 256; i++) s->sine[i] = (int16_t)(sin_lookup(i * (TRIG_MAX_ANGLE / 256)) / 2);
}

static void begin_note(Voice *v) {
  static const uint16_t LOUD[4] = {26755, 18918, 32767, 32767};   // the four waves sound equally loud, as in the firmware
  if (v->i >= v->count) { v->notes = NULL; return; }
  const SpeakerNote *n = &v->notes[v->i];
  bool on = n->midi_note && n->velocity;
  v->left = (int32_t)n->duration_ms * SYNTH_RATE / 1000;
  v->amp_to = on ? (int32_t)n->velocity * LOUD[n->waveform & 3] / 127 * v->gain / 256 : 0;
  if (!v->glide) {
    v->inc = on ? inc_of(n->midi_note) : 0;
    v->wave = n->waveform & 3;
    v->phase = v->wave == SpeakerWaveformSawtooth ? 1u << 31 : 0;   // where the wave is at zero
    v->amp = v->amp_to;
    v->ramp = n->duration_ms < 50 ? RAMP / 2 : RAMP;
    v->env = 0;
  }
  // The same tone, but softer: that is one note dying away, not two.
  const SpeakerNote *next = v->i + 1 < v->count ? n + 1 : NULL;
  v->glide = on && next && next->midi_note == n->midi_note && next->waveform == n->waveform && next->velocity && next->velocity * 10 < n->velocity * 7;
}

void synth_play(Synth *s, int group, const SpeakerNote *notes, int count, int gain_q8) {
  Voice *v = NULL;
  for (int i = 0; i < SYNTH_VOICES && !v; i++) if (!s->v[i].notes) v = &s->v[i];
  if (!v) return;
  *v = (Voice){.notes = notes, .count = count, .group = group, .gain = gain_q8, .age = s->started++};
  begin_note(v);
}

void synth_hush(Synth *s, int group) {
  for (int i = 0; i < SYNTH_VOICES; i++) if (group < 0 || s->v[i].group == group) s->v[i].dying = true;
}

bool synth_busy(const Synth *s) {
  for (int i = 0; i < SYNTH_VOICES; i++) if (s->v[i].notes) return true;
  return false;
}

static inline int32_t clamp_q15(int32_t v) { return v > 32767 ? 32767 : v < -32767 ? -32767 : v; }

// Rounds off the jump of a square or sawtooth wave, or it would whistle along (PolyBLEP).
static inline int32_t blep(uint32_t phase, uint32_t inc) {
  uint32_t t = phase >> 16, dt = inc >> 16;
  if (!dt) return 0;
  if (t < dt) { int32_t u = 32767 - (int32_t)((t << 15) / dt); return -(u * u >> 15); }
  if (t + dt > 65535) { int32_t u = 32767 - (int32_t)(((65535 - t) << 15) / dt); return u * u >> 15; }
  return 0;
}

static inline int32_t wave_at(const Synth *s, const Voice *v) {
  uint32_t p = v->phase;
  switch (v->wave) {
    case SpeakerWaveformSine: {
      const int16_t *q = &s->sine[p >> 24];
      return q[0] + (((q[1] - q[0]) * (int32_t)(p >> 16 & 0xFF)) >> 8);
    }
    case SpeakerWaveformSquare:
      return clamp_q15((p >> 31 ? -32767 : 32767) + blep(p, v->inc) - blep(p + (1u << 31), v->inc));
    case SpeakerWaveformTriangle: {
      int32_t t = (int32_t)((p + (1u << 30)) >> 15);   // 0..131071, a quarter turn ahead
      return t < 65536 ? t - 32768 : 98303 - t;
    }
    default:
      return clamp_q15((int32_t)(p >> 16) - 32768 - blep(p, v->inc));
  }
}

void synth_render(Synth *s, int16_t *out, int n) {
  for (int k = 0; k < n; k++) {
    int32_t mix = 0;
    for (int i = 0; i < SYNTH_VOICES; i++) {
      Voice *v = &s->v[i];
      if (!v->notes) continue;
      if (v->left <= 0) { v->i++; begin_note(v); if (!v->notes) continue; }
      v->left--;
      if (v->dying || (v->left < v->ramp && !v->glide)) {
        if (v->env > 0) v->env--;
        if (v->dying && !v->env) { v->notes = NULL; continue; }
      } else if (v->env < v->ramp) v->env++;
      if (!v->inc) continue;
      v->amp += (v->amp_to - v->amp) / 128;
      int32_t e = v->env * 32768 / v->ramp;
      if (v->env < v->ramp) e = (int32_t)(((int64_t)e * e >> 15) * (98304 - 2 * e) >> 15);   // rounded at both ends
      mix += (int32_t)(((int64_t)(wave_at(s, v) * (v->amp >> 1) >> 14) * e) >> 15);
      v->phase += v->inc;
    }
    // Louder than 3/4 is pressed together, so it never breaks up.
    int32_t a = abs(mix);
    if (a > 24576) a = 24576 + (a - 24576) * 8191 / (a - 24576 + 8191);
    out[k] = mix < 0 ? -a : a;
  }
}
