#pragma once
#include "gfx.h"
#include "pet.h"
#include "snd.h"

#define TICK_MS 40

typedef enum { SC_EGG, SC_HOME, SC_EAT, SC_SING, SC_DANCE, SC_JUMP, SC_BATH, SC_HATS, SC_STATUS, SC_SETTINGS, SC_COUNT } SceneId;
typedef enum { CAT_NONE, CAT_FOOD, CAT_SING, CAT_DANCE, CAT_SPORT, CAT_COUNT } Cat;  // same order as PetType

typedef struct {
  uint32_t bg;                          // 0 = no background picture
  void (*enter)(void);
  void (*tick)(void);
  void (*draw)(void);                   // into the frame buffer
  void (*text)(GContext *ctx);          // on top, may be NULL
  void (*touch)(TouchEventType type, int x, int y);
  void (*button)(ButtonId b);
} Scene;
extern const Scene SCENE_EGG, SCENE_HOME, SCENE_EAT, SCENE_SING, SCENE_DANCE, SCENE_JUMP, SCENE_BATH, SCENE_HATS, SCENE_STATUS, SCENE_SETTINGS;

typedef struct {
  uint8_t ver, hatched, cracks, stage, type, hat, volume, vibes, bed, song, level, sleeping;
  uint8_t steps_k, fat;
  uint16_t stars, count[CAT_COUNT], best_jump, best_sing, foods;
  int16_t food, fun, clean, energy;     // 0..1000
  uint32_t seed, born, last, steps_day;
  int16_t move;                         // since 1.0.1; new fields go at the end
  uint32_t lamp;                        // since 1.1.2: when the lamp last gave a star
} Save;
extern Save g_save;
void save_store(void);
void save_new_egg(void);

extern Pet g_pet;
extern Bmp g_bg, g_foods, g_icons;
extern int g_t;                         // ticks since the scene started
extern bool g_down;                     // finger on the screen, at g_tx, g_ty
extern int g_tx, g_ty;
extern bool g_btn_mode;                 // last input was a button: show the cursor

// Some Time 2 touch panels lose the height of a touch near the left edge: every
// touch there reads as the top of the screen (PebbleOS issue 1963). So nothing
// may depend on the height in this strip; see each scene's touch handler.
#define BLIND_X (ROUND ? 0 : 46)

void go(SceneId s);
bool transitioning(void);

// Keitje's face when nothing special happens: blinks and looks around
void pet_idle(void);
void look_at(int x, int y);
void pet_place(int x, int y);

typedef enum { P_HEART, P_NOTE, P_STAR, P_CRUMB, P_BUBBLE, P_ZZZ, P_DROP, P_FLAME } PartType;
void part(PartType t, int x, int y, int vx, int vy, int life, col c);  // v in 1/16 px
void burst(PartType t, int x, int y, int n);                           // colourful ring
void parts_clear(void);

void give_stars(int n, Cat cat);
void need_add(int16_t *need, int v);
bool is_bedtime(void);
void result(int stars, int number);     // end-of-game panel, then home; number < 0 = hide
bool result_active(void);
bool counter_active(void);              // the star counter is on screen

void icon(int n, int x, int y, int scale, col tint);
enum { IC_FOOD, IC_SING, IC_DANCE, IC_JUMP, IC_BATH, IC_MOON, IC_HAT, IC_STAR };
void button_disc(int ic, int x, int y, bool selected);
void number_text(GContext *ctx, int v, int x, int y);  // big number with outline, centred
bool shaken(int threshold_mg);          // the watch got a jolt since the last tick
