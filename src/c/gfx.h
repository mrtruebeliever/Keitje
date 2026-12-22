#pragma once
#include <pebble.h>

// Everything is drawn straight into the 8-bit frame buffer: backgrounds,
// sprites and Keitje himself. Between gfx_begin() and gfx_end() the GContext
// must not be used; text is drawn after gfx_end().

#define W PBL_DISPLAY_WIDTH
#define H PBL_DISPLAY_HEIGHT
#define CX (W / 2)
#define ROUND PBL_IF_ROUND_ELSE(1, 0)

// A colour is a raw GColor8 byte; each channel is 0..3.
typedef uint8_t col;
#define RGB(r, g, b) ((col)(0xC0 | (r) << 4 | (g) << 2 | (b)))
#define BLACK RGB(0, 0, 0)
#define WHITE RGB(3, 3, 3)
#define NONE 0  // transparent / "no tint"

// A palette bitmap with its own copy of the palette, so scenes can recolour.
typedef struct {
  GBitmap *bmp;
  const uint8_t *data;
  uint16_t stride;
  uint8_t bpp;
  int16_t w, h;
  col pal[16];
} Bmp;

void bmp_load(Bmp *b, uint32_t res);
void bmp_free(Bmp *b);

bool gfx_begin(GContext *ctx);
void gfx_end(GContext *ctx);

void px(int x, int y, col c);
void hline(int x0, int x1, int y, col c);          // both ends included
void hdither(int x0, int x1, int y, col c);        // every other pixel
void rect(int x, int y, int w, int h, col c);
void ell(int cx, int cy, int rx, int ry, col c);
void ell_o(int cx, int cy, int rx, int ry, col c, col outline);  // 2 px outline
void tri(GPoint a, GPoint b, GPoint c, col color);
void line(int x0, int y0, int x1, int y1, int thick, col c);

void bg(const Bmp *b, int y0, int y1);             // full-width background rows
// Cell (sx, sy, sw, sh) centred on (cx, cy), scaled by scale/256. A tint paints
// every solid pixel in that colour.
void spr(const Bmp *b, int sx, int sy, int sw, int sh, int cx, int cy, int scale, col tint);
// 1-bit art: rows of '#' (colour) and '.' (nothing)
void bits(const char *const *rows, int n, int cx, int cy, int scale, col c);

void night(int lamp_x, int lamp_y, int lamp_r);    // moonlight over everything
void fade_white(int level);                        // 0..16, dithered

int32_t isqrt(int32_t v);
int rnd(int n);                                    // 0..n-1
int clamp(int v, int lo, int hi);
int sin_s(int32_t angle, int amp);                 // amp * sin(angle)
int cos_s(int32_t angle, int amp);
