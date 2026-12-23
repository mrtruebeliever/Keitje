// Runs the player in snd.c against a copy of the firmware's buffers (PebbleOS 4.48,
// speaker_service.c), with frames that take a random time, and counts the times that
// silence ends up in the middle of a sound.
#include "../../src/c/snd.c"

static int now, next_bh = 1 << 30, stream, fifo, opens, stops, gaps, periods, lost;
static bool open_;
static int heard_at = -1;       // when something other than silence is handed to the speaker
struct AppTimer { int at; void (*cb)(void *); void *ctx; } T;
AppTimer *app_timer_register(uint32_t ms, void (*cb)(void *), void *ctx) { T = (AppTimer){now + ms, cb, ctx}; return &T; }
void app_timer_cancel(AppTimer *t) { t->cb = NULL; }
uint16_t time_ms(time_t *s, uint16_t *ms) { *s = now / 1000; *ms = now % 1000; return *ms; }
SpeakerStatus speaker_get_status(void) { return open_ ? SpeakerStatusPlaying : SpeakerStatusIdle; }
void speaker_set_volume(uint8_t v) { (void)v; }
void speaker_stop(void) { open_ = false; stops++; next_bh = 1 << 30; }

// Samples are kept only as "sound or not", with the time each was made.
static int16_t q[1 << 24]; static int q_in, q_out;
bool speaker_stream_open(SpeakerPcmFormat f, uint8_t v) {
  (void)f; (void)v;
  if (open_) { lost++; return false; }
  open_ = true; opens++; stream = fifo = 0; q_in = q_out = 0; next_bh = now + 32; return true;
}
static void busy(int ms);
uint32_t speaker_stream_write(const void *d, uint32_t bytes) {
  if (rand() % 3 == 0) busy(1);    // making sound takes time too
  int n = bytes / 2;
  if (n > 4096 - stream) { n = 4096 - stream; lost++; }
  memcpy(q + q_in, d, n * 2); q_in += n; stream += n;
  return n * 2;
}
// Would silence here be heard? Not in a rest, or when the first of the sound is yet to come.
static bool inside(void) {
  for (int i = q_in > 16 ? q_in - 16 : 0; i < q_in; i++) if (abs(q[i]) > 100 && synth_busy(&s_synth)) return true;
  return false;
}
static void bottom_half(void) {
  // the interrupt: one period out of the fifo
  int n = fifo < 512 ? fifo : 512;
  periods++;
  if (heard_at < 0) for (int i = 0; i < n; i++) if (abs(q[q_out + i]) > 300) { heard_at = now + 32 + i / 16; break; }
  if (n < 512 && inside() && periods > 2 && q_out) gaps++;
  q_out += n; fifo -= n;
  // the refill
  for (int c = (2048 - fifo) / 512; c > 0; c--) {
    int m = stream < 512 ? stream : 512;
    if (!m) {
      if (inside() && q_out) gaps++;
      memset(q + q_in, 0, 1024); q_in += 512; fifo += 512;
    } else { stream -= m; fifo += m; }
    if (!stream) break;
  }
  next_bh += 32;
}
// The app is busy for this long; the speaker carries on.
static void busy(int ms) { for (; ms > 0; ms--) { now++; if (open_ && now >= next_bh) bottom_half(); } }
static void frame(int draw) {
  int t0 = now;
  snd_poll(); busy(2); snd_poll(); busy(draw); snd_poll();
  do { busy(1); if (T.cb && now >= T.at) { void (*cb)(void *) = T.cb; T.cb = NULL; cb(T.ctx); } } while (now < t0 + 40);
}
int main(void) {
  int bad = 0;
  srand(5);
  for (int draw = 20; draw <= 60; draw += 10) {
    snd_end(); T.cb = NULL;
    gaps = opens = stops = lost = 0;
    int sum = 0, worst = 0, n = 0, tone = 0;
    for (int k = 0; k < 6000; k++) {
      frame(draw / 2 + rand() % (draw / 2 + 1));
      if (heard_at >= 0 && tone) { int d = heard_at - tone; sum += d; n++; if (d > worst) worst = d; tone = 0; }
      if (rand() % 40 == 0) {
        if (!synth_busy(&s_synth)) { heard_at = -1; tone = now; }   // after silence: how long until it is heard
        sfx(rand() % S_COUNT);
      }
      if (k % 900 == 0) snd_stop();
      if (k % 900 == 1) { snd_dance(200, 4); tone = 0; }
      if (k % 900 == 300) snd_stop();
    }
    bool ok = !lost && (draw > 40 || !gaps);
    printf("frames to %d ms: %d gaps, %d lost, tap heard after %d ms (worst %d), speaker off %d times%s\n", draw, gaps, lost, n ? sum / n : 0, worst, stops, ok ? "" : "  FAIL");
    if (!ok) bad++;
  }
  return bad != 0;
}
