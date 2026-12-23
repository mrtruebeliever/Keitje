#include "snd.h"
#include "synth.h"

// Pitches stay at A4 (69) and up: a watch speaker barely moves air below
// about 400 Hz. KEITJE_MUTE=1 pebble build makes a build that never touches
// the speaker, for the emulator, which has none.

uint8_t g_volume = 2;
bool g_vibes = true;

#define N(a) (sizeof(a) / sizeof((a)[0]))
#define SI SpeakerWaveformSine
#define SQ SpeakerWaveformSquare
#define TR SpeakerWaveformTriangle
#define SW SpeakerWaveformSawtooth
#define REST(ms) {0, SI, ms, 0, 0}

static bool enabled(void) {
#ifdef KEITJE_MUTE
  return false;
#else
  return g_volume && !quiet_time_is_active() && !speaker_is_muted();
#endif
}

static uint8_t vol(int base) {
  static const uint8_t V[4] = {0, 35, 70, 100};
  return base * V[g_volume & 3] / 100;
}

static const SpeakerNote BOOP[] = {{76, TR, 40, 90, 0}, {81, TR, 50, 80, 0}};
static const SpeakerNote GIGGLE[] = {{84, TR, 45, 90, 0}, {88, TR, 45, 90, 0}, REST(25), {86, TR, 45, 90, 0},
                                     {91, TR, 45, 90, 0}, REST(25), {88, TR, 45, 80, 0}, {93, TR, 70, 70, 0}};
static const SpeakerNote HEART[] = {{84, SI, 60, 80, 0}, {91, SI, 110, 70, 0}, {91, SI, 80, 30, 0}};
static const SpeakerNote CRUNCH[] = {{74, SW, 18, 90, 0}, {70, SQ, 14, 70, 0}, REST(90), {73, SW, 18, 90, 0},
                                     {69, SQ, 14, 70, 0}, REST(90), {74, SW, 18, 80, 0}, {70, SQ, 14, 60, 0}};
static const SpeakerNote YUM[] = {{76, TR, 90, 90, 0}, {79, TR, 90, 90, 0}, {84, TR, 190, 100, 0}, {84, TR, 90, 40, 0}};
static const SpeakerNote YUCK[] = {{76, SW, 90, 80, 0}, {75, SW, 90, 80, 0}, {74, SW, 90, 80, 0}, {71, SW, 220, 70, 0}};
static const SpeakerNote FULL[] = {{71, SW, 60, 90, 0}, {69, SW, 60, 100, 0}, {70, SW, 60, 100, 0}, {69, SW, 160, 90, 0}};
static const SpeakerNote FIRE[] = {{81, SW, 40, 80, 0}, {84, SW, 40, 90, 0}, {88, SW, 40, 100, 0}, {91, SW, 40, 100, 0},
                                   {95, SW, 60, 100, 0}, {93, SW, 60, 100, 0}, {95, SW, 60, 90, 0}, {93, SW, 200, 70, 0}};
static const SpeakerNote ICED[] = {{100, SI, 40, 70, 0}, REST(20), {96, SI, 40, 70, 0}, REST(20), {101, SI, 40, 70, 0},
                                   REST(20), {97, SI, 40, 60, 0}, REST(20), {103, SI, 160, 50, 0}};
static const SpeakerNote STAR[] = {{83, SQ, 50, 70, 0}, {88, SQ, 110, 70, 0}, {88, SQ, 90, 25, 0}};
static const SpeakerNote FANFARE[] = {{76, SQ, 90, 80, 0}, {76, SQ, 90, 80, 0}, {76, SQ, 90, 80, 0}, {84, SQ, 200, 90, 0},
                                      {79, SQ, 100, 80, 0}, {84, SQ, 320, 90, 0}, {84, SQ, 120, 30, 0}};
static const SpeakerNote CRACK[] = {{74, SQ, 18, 90, 0}, REST(22), {71, SQ, 18, 80, 0}, REST(30), {76, SQ, 14, 70, 0}};
static const SpeakerNote HATCH[] = {{72, TR, 80, 90, 0}, {76, TR, 80, 90, 0}, {79, TR, 80, 90, 0}, {84, TR, 80, 100, 0},
                                    {88, TR, 80, 100, 0}, {91, TR, 80, 100, 0}, {96, TR, 340, 100, 0}, {96, TR, 160, 40, 0}};
static const SpeakerNote WRONG[] = {{74, TR, 110, 80, 0}, {70, TR, 190, 80, 0}};
static const SpeakerNote SPLASH[] = {{88, SI, 25, 60, 0}, {93, SI, 25, 60, 0}, {97, SI, 25, 50, 0}};
static const SpeakerNote SQUEAK[] = {{93, SQ, 40, 80, 0}, {98, SQ, 60, 90, 0}, {95, SQ, 50, 60, 0}, REST(60),
                                     {93, SQ, 40, 80, 0}, {98, SQ, 90, 80, 0}};
static const SpeakerNote HOP[] = {{79, TR, 30, 70, 0}, {84, TR, 30, 70, 0}, {88, TR, 40, 60, 0}};
static const SpeakerNote MISS[] = {{79, TR, 70, 90, 0}, {74, TR, 70, 80, 0}, {69, TR, 160, 70, 0}};
// "Slaap kindje slaap"
static const SpeakerNote LULLABY[] = {{76, SI, 500, 70, 0}, {74, SI, 240, 60, 0}, {74, SI, 240, 60, 0}, {72, SI, 650, 60, 0}, REST(250),
                                      {76, SI, 240, 60, 0}, {76, SI, 240, 60, 0}, {74, SI, 240, 55, 0}, {74, SI, 240, 55, 0},
                                      {72, SI, 800, 45, 0}, {72, SI, 300, 20, 0}};
static const SpeakerNote WAKE[] = {{79, TR, 100, 80, 0}, {76, TR, 100, 80, 0}, {72, TR, 100, 80, 0}, {74, TR, 100, 80, 0},
                                   {76, TR, 100, 80, 0}, {79, TR, 240, 90, 0}};
static const SpeakerNote TICK[] = {{96, SQ, 10, 40, 0}};
static const SpeakerNote GROW[] = {{72, SQ, 70, 70, 0}, {79, SQ, 70, 70, 0}, {74, SQ, 70, 70, 0}, {81, SQ, 70, 75, 0},
                                   {76, SQ, 70, 80, 0}, {83, SQ, 70, 80, 0}, {78, SQ, 70, 85, 0}, {85, SQ, 70, 85, 0},
                                   {80, SQ, 70, 90, 0}, {87, SQ, 70, 90, 0}, {84, SQ, 120, 95, 0}, {88, SQ, 120, 95, 0},
                                   {91, SQ, 120, 95, 0}, {96, SQ, 450, 100, 0}, {96, SQ, 150, 35, 0}};

typedef struct { const SpeakerNote *n; uint8_t c; } Def;
#define D(a) {a, N(a)}
static const Def DEFS[S_COUNT] = {
  [S_BOOP] = D(BOOP), [S_GIGGLE] = D(GIGGLE), [S_HEART] = D(HEART), [S_CRUNCH] = D(CRUNCH), [S_YUM] = D(YUM),
  [S_YUCK] = D(YUCK), [S_FULL] = D(FULL), [S_FIRE] = D(FIRE), [S_ICE] = D(ICED), [S_STAR] = D(STAR),
  [S_FANFARE] = D(FANFARE), [S_CRACK] = D(CRACK), [S_HATCH] = D(HATCH), [S_WRONG] = D(WRONG),
  [S_SPLASH] = D(SPLASH), [S_SQUEAK] = D(SQUEAK), [S_HOP] = D(HOP), [S_MISS] = D(MISS),
  [S_LULLABY] = D(LULLABY), [S_WAKE] = D(WAKE), [S_TICK] = D(TICK), [S_GROW] = D(GROW),
};

// ---------------------------------------------------------------------------
// One stream of samples, made by synth.c. It stays open for a while after a sound,
// because a Time 2 switches its amplifier off with a faint tick each time one ends.
//
// What the firmware does with it, every 32 ms: it takes all there is, up to 128 ms, and
// when it finds nothing it adds 32 ms of silence, even if it still has sound in hand. So
// during a sound at least 65 ms must be waiting; what we make beyond that is
// for slow frames. More of it would only make a tap sound later.
// ---------------------------------------------------------------------------
enum { G_FX, G_SING, G_DANCE };
#define LEAD_MS 120
#define LEAD_DANCE_MS 200       // the tune is known beforehand
#define IDLE_MS (-32)           // after a silence the firmware may have nothing left, and be about to add some
#define REST_MS 1500
#define BLOCK_MS 8
#define BLOCK (SYNTH_RATE * BLOCK_MS / 1000)

static Synth s_synth;
static bool s_open;
static AppTimer *s_pump;
static uint32_t s_t0;           // when the stream began, by the clock
static uint32_t s_made;         // ms made since then
static uint32_t s_heard;        // when there was last something to play
static int s_lead;
static uint8_t s_vol;

static uint32_t now_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (uint32_t)s * 1000 + ms;
}

static void closed(void) {
  if (s_pump) app_timer_cancel(s_pump);
  s_pump = NULL;
  s_open = false;
}

// How many ms of sound are waiting.
static int ahead(void) {
  int32_t a = (int32_t)(s_made - (now_ms() - s_t0));
  if (s_made && (a < IDLE_MS || a > 1000)) {   // silence came in between, or the clock was set
    a = IDLE_MS;
    s_t0 = now_ms() + a - s_made;
  }
  return a;
}

// Makes sound until `lead` ms are waiting, and at least `least` blocks.
static void make(int lead, int least) {
  static int16_t out[BLOCK];
  for (int a = ahead(); synth_busy(&s_synth) && (a < lead || least > 0); a += BLOCK_MS, least--) {
    synth_render(&s_synth, out, BLOCK);
    s_made += BLOCK_MS;
    s_heard = now_ms();
    speaker_stream_write(out, sizeof(out));    // there is room for 256 ms
  }
}

static void pump(void *ctx) {
  s_pump = NULL;
  snd_poll();
}

// Returns false when there must be no sound.
static bool wake_up(void) {
  if (!enabled()) return false;
  if (s_open && speaker_get_status() != SpeakerStatusPlaying) closed();
  if (s_open) {
    if (vol(84) != s_vol) speaker_set_volume(s_vol = vol(84));
    return true;
  }
  if (!speaker_stream_open(SpeakerPcmFormat_16kHz_16bit, s_vol = vol(84))) return false;
  synth_init(&s_synth);
  s_open = true;
  s_t0 = s_heard = now_ms();
  s_made = 0;
  s_lead = LEAD_MS;
  return true;
}

void snd_poll(void) {
  if (!s_open) return;
  if (speaker_get_status() == SpeakerStatusIdle) {   // something more important took the speaker
    closed();
    return;
  }
  make(s_lead, 0);
  if (!synth_busy(&s_synth)) s_lead = LEAD_MS;
  if (!synth_busy(&s_synth) && now_ms() - s_heard > REST_MS) {
    speaker_stop();             // only silence is left
    closed();
    return;
  }
  if (!s_pump) s_pump = app_timer_register(15, pump, NULL);
}

static void play(int group, const SpeakerNote *n, int count, int gain) {
  synth_play(&s_synth, group, n, count, gain);
}

void sfx(Sfx s) {
  if (!wake_up()) return;
  // two at a time is enough: the oldest makes room
  Voice *old = NULL;
  int n = 0;
  for (int i = 0; i < SYNTH_VOICES; i++) {
    Voice *v = &s_synth.v[i];
    if (!v->notes || v->group != G_FX || v->dying) continue;
    if (v->notes == DEFS[s].n) { v->dying = true; continue; }   // the same again: start over
    n++;
    if (!old || v->age < old->age) old = v;
  }
  if (n > 1) old->dying = true;
  play(G_FX, DEFS[s].n, DEFS[s].c, 212);
  snd_poll();
}

void snd_sing(int midi, int ms) {
  if (!wake_up()) return;
  static SpeakerNote note[2][5];  // the previous one may still be fading
  static int turn;
  SpeakerNote *a = note[turn ^= 1], *b = a + 3;
  synth_hush(&s_synth, G_SING);
  a[0] = (SpeakerNote){midi, TR, ms * 6 / 10, 100, 0};
  a[1] = (SpeakerNote){midi, TR, ms * 25 / 100, 60, 0};
  a[2] = (SpeakerNote){midi, TR, ms * 15 / 100, 25, 0};
  b[0] = (SpeakerNote){midi + 12, SI, ms / 2, 45, 0};
  b[1] = (SpeakerNote){midi + 12, SI, ms / 2, 15, 0};
  play(G_SING, a, 3, 236);
  play(G_SING, b, 2, 236);
  snd_poll();
}

// ---------------------------------------------------------------------------
// The disco tune: Am F C G in eighth notes, four bars of theme, repeated with
// a second melody. Three voices: lead, pulsing bass, off-beat hi-hat.
// ---------------------------------------------------------------------------
#define MAX_STEPS 128

int snd_dance(int step_ms, int bars) {
  static const uint8_t LEAD[2][32] = {
    {81, 0, 84, 81, 88, 0, 84, 0, 81, 0, 84, 81, 89, 0, 84, 0, 79, 0, 84, 79, 88, 0, 84, 0, 79, 0, 83, 79, 86, 88, 86, 83},
    {93, 0, 91, 88, 0, 88, 91, 0, 93, 0, 91, 89, 0, 84, 89, 0, 91, 0, 88, 84, 0, 84, 88, 0, 91, 0, 86, 83, 86, 0, 88, 0},
  };
  static const uint8_t BASS[4] = {69, 77, 72, 79};
  static SpeakerNote lead[MAX_STEPS], bass[MAX_STEPS], hat[MAX_STEPS * 2];
  if (!enabled()) return 0;
  // A fresh stream, because then it is known when the first note is heard.
  if (s_open) speaker_stop();
  closed();
  if (!wake_up()) return 0;
  int n = bars * 8;
  if (n > MAX_STEPS) n = MAX_STEPS;
  int h = 0;
  for (int i = 0; i < n; i++) {
    int bar = i / 8;
    uint8_t m = LEAD[bar / 4 % 2][i % 32];
    lead[i] = (SpeakerNote){m, SQ, step_ms, m ? 62 : 0, 0};
    bass[i] = (SpeakerNote){BASS[bar % 4] + (i & 1 ? 12 : 0), TR, step_ms, i & 1 ? 45 : 85, 0};
    hat[h++] = (SpeakerNote){i & 1 ? 108 : 0, SQ, 14, i & 1 ? 40 : 0, 0};
    hat[h++] = (SpeakerNote){0, SQ, step_ms - 14, 0, 0};
  }
  play(G_DANCE, lead, n, 166);
  play(G_DANCE, bass, n, 166);
  play(G_DANCE, hat, h, 166);
  s_lead = LEAD_DANCE_MS;
  snd_poll();
  return 32;                   // the game was tuned to the firmware's own notes, which start this much sooner
}

void snd_stop(void) {
  synth_hush(&s_synth, -1);
  s_lead = LEAD_MS;
  // the end of the fade must be on its way before a new picture is loaded
  if (s_open) make(0, 1);
}

void snd_end(void) {
  if (s_open) speaker_stop();
  closed();
}

void buzz(int ms) {
  if (!g_vibes || quiet_time_is_active()) return;
  static uint32_t seg[1];
  seg[0] = ms;
  vibes_enqueue_custom_pattern((VibePattern){.durations = seg, .num_segments = 1});
}
