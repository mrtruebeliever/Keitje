// Just enough of the SDK to run synth.c on a computer.
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define TRIG_MAX_ANGLE 0x10000
static inline int32_t sin_lookup(int32_t a) { return lround(sin(a * M_PI / 32768) * 65535); }
typedef enum { SpeakerWaveformSine, SpeakerWaveformSquare, SpeakerWaveformTriangle, SpeakerWaveformSawtooth } SpeakerWaveform;
typedef struct { uint8_t midi_note, waveform; uint16_t duration_ms; uint8_t velocity, reserved; } SpeakerNote;

// Below: only for test_player.c, which has its own clock and speaker.
typedef struct AppTimer AppTimer;
typedef enum { SpeakerStatusIdle, SpeakerStatusPlaying, SpeakerStatusDraining } SpeakerStatus;
typedef enum { SpeakerPcmFormat_16kHz_16bit = 1 } SpeakerPcmFormat;
typedef struct { const uint32_t *durations; uint32_t num_segments; } VibePattern;
AppTimer *app_timer_register(uint32_t ms, void (*cb)(void *), void *ctx);
void app_timer_cancel(AppTimer *t);
uint16_t time_ms(time_t *s, uint16_t *ms);
SpeakerStatus speaker_get_status(void);
bool speaker_stream_open(SpeakerPcmFormat f, uint8_t volume);
uint32_t speaker_stream_write(const void *data, uint32_t bytes);
void speaker_stop(void);
void speaker_set_volume(uint8_t v);
static inline bool quiet_time_is_active(void) { return false; }
static inline bool speaker_is_muted(void) { return false; }
static inline void vibes_enqueue_custom_pattern(VibePattern p) { (void)p; }
