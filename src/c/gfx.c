#include "gfx.h"

static GBitmap *s_fb;
static uint8_t *s_row[H];
static int16_t s_min[H], s_max[H];

int32_t isqrt(int32_t v) {
  if (v <= 0) return 0;
  int32_t r = 0, bit = 1 << 28;
  while (bit > v) bit >>= 2;
  while (bit) {
    if (v >= r + bit) {
      v -= r + bit;
      r = (r >> 1) + bit;
    } else {
      r >>= 1;
    }
    bit >>= 2;
  }
  return r;
}

int rnd(int n) { return n > 0 ? rand() % n : 0; }
int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
int sin_s(int32_t a, int amp) { return sin_lookup(a & 0xFFFF) * amp / TRIG_MAX_RATIO; }
int cos_s(int32_t a, int amp) { return cos_lookup(a & 0xFFFF) * amp / TRIG_MAX_RATIO; }

// ---------------------------------------------------------------------------
// Bitmaps
// ---------------------------------------------------------------------------
void bmp_load(Bmp *b, uint32_t res) {
  bmp_free(b);
  b->bmp = gbitmap_create_with_resource(res);
  if (!b->bmp) return;
  b->data = gbitmap_get_data(b->bmp);
  b->stride = gbitmap_get_bytes_per_row(b->bmp);
  GRect r = gbitmap_get_bounds(b->bmp);
  b->w = r.size.w;
  b->h = r.size.h;
  switch (gbitmap_get_format(b->bmp)) {
    case GBitmapFormat1BitPalette: b->bpp = 1; break;
    case GBitmapFormat2BitPalette: b->bpp = 2; break;
    case GBitmapFormat4BitPalette: b->bpp = 4; break;
    default: b->bpp = 8; break;
  }
  if (b->bpp < 8) {
    GColor *p = gbitmap_get_palette(b->bmp);
    for (int i = 0; i < 1 << b->bpp; i++) b->pal[i] = p[i].argb;
  }
}

void bmp_free(Bmp *b) {
  if (b->bmp) gbitmap_destroy(b->bmp);
  memset(b, 0, sizeof(*b));
}

static inline col bmp_px(const Bmp *b, int x, int y) {
  const uint8_t *r = b->data + y * b->stride;
  switch (b->bpp) {
    case 4: return b->pal[(r[x >> 1] >> (x & 1 ? 0 : 4)) & 15];
    case 2: return b->pal[(r[x >> 2] >> (6 - 2 * (x & 3))) & 3];
    case 1: return b->pal[(r[x >> 3] >> (7 - (x & 7))) & 1];
    default: return r[x];
  }
}

// ---------------------------------------------------------------------------
// Frame buffer
// ---------------------------------------------------------------------------
bool gfx_begin(GContext *ctx) {
  s_fb = graphics_capture_frame_buffer(ctx);
  if (!s_fb) return false;
  for (int y = 0; y < H; y++) {
    GBitmapDataRowInfo r = gbitmap_get_data_row_info(s_fb, y);
    s_row[y] = r.data;
    s_min[y] = r.min_x;
    s_max[y] = r.max_x;
  }
  return true;
}

void gfx_end(GContext *ctx) {
  graphics_release_frame_buffer(ctx, s_fb);
  s_fb = NULL;
}

void px(int x, int y, col c) {
  if (y >= 0 && y < H && x >= s_min[y] && x <= s_max[y]) s_row[y][x] = c;
}

void hline(int x0, int x1, int y, col c) {
  if (y < 0 || y >= H) return;
  if (x0 < s_min[y]) x0 = s_min[y];
  if (x1 > s_max[y]) x1 = s_max[y];
  if (x1 >= x0) memset(s_row[y] + x0, c, x1 - x0 + 1);
}

void hdither(int x0, int x1, int y, col c) {
  if (y < 0 || y >= H) return;
  if (x0 < s_min[y]) x0 = s_min[y];
  if (x1 > s_max[y]) x1 = s_max[y];
  for (int x = x0 + ((x0 + y) & 1); x <= x1; x += 2) s_row[y][x] = c;
}

void rect(int x, int y, int w, int h, col c) {
  for (int i = 0; i < h; i++) hline(x, x + w - 1, y + i, c);
}

void ell(int cx, int cy, int rx, int ry, col c) {
  if (rx <= 0 || ry <= 0) return;
  for (int y = -ry; y <= ry; y++) {
    int w = isqrt((int32_t)(ry * ry - y * y) * 64) * rx / (ry * 8);
    hline(cx - w, cx + w, cy + y, c);
  }
}

void ell_o(int cx, int cy, int rx, int ry, col c, col outline) {
  ell(cx, cy, rx, ry, outline);
  ell(cx, cy, rx - 2, ry - 2, c);
}

void tri(GPoint a, GPoint b, GPoint c, col color) {
  GPoint t;
  if (b.y < a.y) { t = a; a = b; b = t; }
  if (c.y < a.y) { t = a; a = c; c = t; }
  if (c.y < b.y) { t = b; b = c; c = t; }
  for (int y = a.y; y <= c.y; y++) {
    int xl = c.y == a.y ? a.x : a.x + (c.x - a.x) * (y - a.y) / (c.y - a.y);
    int xr = y < b.y ? a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y)
           : c.y == b.y ? b.x : b.x + (c.x - b.x) * (y - b.y) / (c.y - b.y);
    if (xl > xr) { int s = xl; xl = xr; xr = s; }
    hline(xl, xr, y, color);
  }
}

void line(int x0, int y0, int x1, int y1, int thick, col c) {
  int dx = abs(x1 - x0), dy = abs(y1 - y0), n = dx > dy ? dx : dy;
  for (int i = 0; i <= n; i++) {
    int x = n ? x0 + (x1 - x0) * i / n : x0, y = n ? y0 + (y1 - y0) * i / n : y0;
    rect(x - thick / 2, y - thick / 2, thick, thick, c);
  }
}

void bg(const Bmp *b, int y0, int y1) {
  if (!b->data) {
    for (int y = y0; y < y1; y++) hline(0, W - 1, y, RGB(1, 1, 2));
    return;
  }
  if (y1 > b->h) y1 = b->h;
  for (int y = y0; y < y1; y++) {
    uint8_t *d = s_row[y];
    int x = s_min[y], xe = s_max[y];
    if (b->bpp == 4) {
      const uint8_t *r = b->data + y * b->stride;
      if (x & 1) { d[x] = b->pal[r[x >> 1] & 15]; x++; }
      for (; x < xe; x += 2) {
        uint8_t v = r[x >> 1];
        d[x] = b->pal[v >> 4];
        d[x + 1] = b->pal[v & 15];
      }
      if (x == xe) d[x] = b->pal[r[x >> 1] >> 4];
    } else {
      for (; x <= xe; x++) d[x] = bmp_px(b, x, y);
    }
  }
}

void spr(const Bmp *b, int sx, int sy, int sw, int sh, int cx, int cy, int scale, col tint) {
  if (!b->data || scale < 16) return;
  int dw = sw * scale / 256, dh = sh * scale / 256;
  int x0 = cx - dw / 2, y0 = cy - dh / 2;
  for (int j = 0; j < dh; j++) {
    int y = y0 + j;
    if (y < 0 || y >= H) continue;
    int v = sy + j * 256 / scale;
    if (v >= sy + sh) v = sy + sh - 1;
    for (int i = 0; i < dw; i++) {
      int x = x0 + i;
      if (x < s_min[y] || x > s_max[y]) continue;
      int u = sx + i * 256 / scale;
      if (u >= sx + sw) u = sx + sw - 1;
      col c = bmp_px(b, u, v);
      if (c & 0xC0) s_row[y][x] = tint ? tint : c;
    }
  }
}

void bits(const char *const *rows, int n, int cx, int cy, int scale, col c) {
  int w = strlen(rows[0]);
  int x0 = cx - w * scale / 2, y0 = cy - n * scale / 2;
  for (int j = 0; j < n; j++) {
    for (int i = 0; i < w; i++) {
      if (rows[j][i] == '#') rect(x0 + i * scale, y0 + j * scale, scale, scale, c);
    }
  }
}

// ---------------------------------------------------------------------------
// Full-screen effects
// ---------------------------------------------------------------------------
void night(int lx, int ly, int lr) {
  col lut[64];
  for (int i = 0; i < 64; i++) {
    int r = i >> 4 & 3, g = i >> 2 & 3, b = i & 3;
    int l = r + g + b;  // 0..9
    lut[i] = l >= 8 ? RGB(1, 1, 3) : l >= 6 ? RGB(1, 1, 2) : l >= 3 ? RGB(0, 0, 2)
           : l >= 1 ? RGB(0, 0, 1) : BLACK;
  }
  for (int y = 0; y < H; y++) {
    // inside the lamp circle the colours stay
    int dy = y - ly, half = lr > 0 && abs(dy) < lr ? isqrt(lr * lr - dy * dy) : -1;
    uint8_t *d = s_row[y];
    for (int x = s_min[y]; x <= s_max[y]; x++) {
      if (half >= 0 && x >= lx - half && x <= lx + half) continue;
      d[x] = lut[d[x] & 63];
    }
  }
}

void fade_white(int level) {
  static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  if (level <= 0) return;
  for (int y = 0; y < H; y++) {
    for (int x = s_min[y]; x <= s_max[y]; x++) {
      if (bayer[y & 3][x & 3] < level) s_row[y][x] = WHITE;
    }
  }
}
