#pragma once
#include <pebble.h>

typedef enum {
  S_BOOP, S_GIGGLE, S_HEART, S_CRUNCH, S_YUM, S_YUCK, S_FULL, S_FIRE, S_ICE, S_STAR, S_FANFARE,
  S_CRACK, S_HATCH, S_WRONG, S_SPLASH, S_SQUEAK, S_HOP, S_MISS, S_LULLABY, S_WAKE, S_TICK, S_GROW, S_COUNT
} Sfx;

extern uint8_t g_volume;   // 0 off .. 3 loud
extern bool g_vibes;

void sfx(Sfx s);
void snd_sing(int midi, int ms);          // one sung note
int snd_dance(int step_ms, int bars);     // starts the disco tune, in this many ms
void snd_poll(void);                      // once a frame: keeps the sound going
void snd_stop(void);                      // a quick fade
void snd_end(void);                       // the game closes
void buzz(int ms);
