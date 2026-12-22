#pragma once
#include "gfx.h"

// Keitje is drawn from shapes instead of sprites, so he can squash, lean,
// look at your finger and change colour in any pose.

typedef enum { ST_BABY, ST_KID, ST_GROWN } Stage;
typedef enum { TY_NONE, TY_FOOD, TY_SING, TY_DANCE, TY_SPORT } PetType;
typedef enum { EYE_OPEN, EYE_BLINK, EYE_HAPPY, EYE_SLEEP, EYE_SQUEEZE, EYE_HEART, EYE_WIDE, EYE_HALF } Eye;
typedef enum { MO_SMILE, MO_OPEN, MO_BIG, MO_O, MO_FLAT, MO_WOBBLE, MO_CHEW, MO_TONGUE } Mouth;
typedef enum { ARM_DOWN, ARM_OUT, ARM_UP, ARM_MOUTH } Arm;
typedef enum { SKIN_OWN, SKIN_FIRE, SKIN_ICE, SKIN_WHITE } Skin;

#define HAT_COUNT 9  // 0 = no hat, 8 = headphones
#define HAT_HEADPHONES 8

typedef struct {
  int16_t x, y;        // where his feet touch the ground
  int16_t lift;        // px above the ground
  int16_t vlift;       // 1/16 px per tick, up is positive
  int16_t sq, vsq;     // body height, 256 = normal; springs back
  int8_t lean;         // px the top is pushed sideways
  int8_t lx, ly;       // where the eyes look
  uint8_t eye, mouth, arm_l, arm_r, skin;
  uint8_t stage, type, hat, fat;
  uint8_t foot;        // 1 = left foot up, 2 = right foot up
} Pet;

extern Bmp g_hats;

void pet_physics(Pet *p);                 // gravity + squash spring
void pet_hop(Pet *p, int v);
void pet_poke(Pet *p, int amount);        // sudden squash
int pet_rx(const Pet *p);
int pet_ry(const Pet *p);
GPoint pet_mouth(const Pet *p);
bool pet_hit(const Pet *p, int x, int y); // is this point on Keitje?
void pet_draw(const Pet *p);
void egg_draw(int x, int y, int lean, int cracks);
void hat_draw(int hat, int x, int y, int scale, col tint);
