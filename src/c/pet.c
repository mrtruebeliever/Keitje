#include "pet.h"

Bmp g_hats;

typedef struct { col line, dark, mid, light; } Ramp;

static const Ramp OWN[] = {
  [TY_NONE]  = {RGB(0, 0, 1), RGB(0, 1, 2), RGB(1, 2, 3), RGB(2, 3, 3)},
  [TY_FOOD]  = {RGB(1, 0, 0), RGB(2, 1, 0), RGB(3, 2, 1), RGB(3, 3, 2)},
  [TY_SING]  = {RGB(1, 0, 1), RGB(2, 0, 2), RGB(3, 1, 3), RGB(3, 2, 3)},
  [TY_DANCE] = {RGB(1, 0, 0), RGB(3, 1, 0), RGB(3, 2, 0), RGB(3, 3, 1)},
  [TY_SPORT] = {RGB(0, 1, 0), RGB(0, 2, 0), RGB(1, 3, 1), RGB(2, 3, 2)},
};
static const Ramp FIRE = {RGB(1, 0, 0), RGB(2, 0, 0), RGB(3, 0, 0), RGB(3, 1, 0)};
static const Ramp ICE = {RGB(0, 0, 2), RGB(1, 2, 3), RGB(2, 3, 3), RGB(3, 3, 3)};
static const Ramp BLANK = {RGB(3, 3, 3), RGB(3, 3, 3), RGB(3, 3, 3), RGB(3, 3, 3)};
static const Ramp EGG = {RGB(0, 0, 0), RGB(1, 1, 1), RGB(2, 2, 2), RGB(3, 3, 3)};

static const Ramp *ramp(const Pet *p) {
  switch (p->skin) {
    case SKIN_FIRE: return &FIRE;
    case SKIN_ICE: return &ICE;
    case SKIN_WHITE: return &BLANK;
    default: return &OWN[p->stage == ST_GROWN ? p->type : TY_NONE];
  }
}

// ---------------------------------------------------------------------------
// Movement
// ---------------------------------------------------------------------------
void pet_physics(Pet *p) {
  if (p->lift > 0 || p->vlift > 0) {
    p->vlift -= 14;
    p->lift += p->vlift / 16;
    if (p->lift <= 0) {
      p->vsq = p->vlift / 3;  // land with a squash
      p->lift = 0;
      p->vlift = 0;
    }
  }
  p->vsq += (256 - p->sq) / 6;
  p->vsq = p->vsq * 13 / 16;
  p->sq = clamp(p->sq + p->vsq, 150, 340);
}

void pet_hop(Pet *p, int v) {
  if (p->lift > 0) return;
  p->vlift = v;
  p->vsq = 22;
}

void pet_poke(Pet *p, int amount) { p->vsq -= amount; }

// ---------------------------------------------------------------------------
// Size
// ---------------------------------------------------------------------------
static int base_rx(const Pet *p) {
  static const uint8_t r[] = {28, 34, 39};
  return r[p->stage] + p->fat * 2 + (p->stage == ST_GROWN && p->type == TY_FOOD ? 3 : 0);
}
static int base_ry(const Pet *p) {
  static const uint8_t r[] = {25, 32, 37};
  return r[p->stage] + p->fat;
}
int pet_ry(const Pet *p) { return base_ry(p) * p->sq / 256; }
int pet_rx(const Pet *p) { return base_rx(p) * (512 - p->sq) / 256; }

static int body_y(const Pet *p) { return p->y - p->lift - pet_ry(p) - 3; }

GPoint pet_mouth(const Pet *p) {
  int ry = pet_ry(p);
  return GPoint(p->x + p->lx + p->lean * 3 / 8, body_y(p) + ry * (p->stage == ST_BABY ? 42 : 32) / 100 + p->ly / 2);
}

bool pet_hit(const Pet *p, int x, int y) {
  int rx = pet_rx(p) + 8, ry = pet_ry(p) + 10;
  int dx = x - p->x, dy = y - body_y(p);
  return dx * dx * 64 / (rx * rx) + dy * dy * 64 / (ry * ry) <= 64;
}

// ---------------------------------------------------------------------------
// Body
// ---------------------------------------------------------------------------
// A pebble: an ellipse that is a bit wider below the middle.
static int half_w(int rx, int ry, int y) {
  if (y < -ry || y > ry) return -1;
  int w = isqrt((int32_t)(ry * ry - y * y) * 64) * rx / (ry * 8);
  return w + w * y / (ry * 8);
}

static void span(int c, int hw, int lo, int hi, int y, col color) {
  // the part of [c - hw, c + hw] inside [lo, hi], with a dithered rim
  if (hw < 0) return;
  int a = c - hw, b = c + hw;
  if (a < lo) a = lo;
  if (b > hi) b = hi;
  if (b < a) return;
  hdither(a, b, y, color);
  a = c - hw + 3;
  b = c + hw - 3;
  if (a < lo) a = lo;
  if (b > hi) b = hi;
  hline(a, b, y, color);
}

static void blob(int cx, int cy, int rx, int ry, int lean, const Ramp *r) {
  for (int y = -ry; y <= ry; y++) {
    int x = cx + lean * (ry - y) / (2 * ry);
    int w = half_w(rx, ry, y);
    hline(x - w, x + w, cy + y, r->line);
    int in = half_w(rx - 2, ry - 2, y);
    if (in < 0) continue;
    hline(x - in, x + in, cy + y, r->dark);
    span(x - rx / 9, half_w(rx - 2, ry - 2, y + ry / 9), x - in, x + in, cy + y, r->mid);
    span(x - rx * 3 / 10, half_w(rx / 2, ry * 2 / 5, y + ry * 2 / 5), x - in, x + in, cy + y, r->light);
  }
  ell(cx - rx * 45 / 100 + lean * 3 / 4, cy - ry * 55 / 100, rx / 9 + 1, ry / 12 + 1, WHITE);
}

static void draw_eye(int x, int y, int eye, int big, int side, col line_c) {
  static const char *const HEART[] = {".##.##.", "#######", "#######", ".#####.", "..###..", "...#..."};
  int rx = 4 + big, ry = 6 + big;
  switch (eye) {
    case EYE_BLINK:
      rect(x - rx, y, rx * 2 + 1, 2, line_c);
      break;
    case EYE_SLEEP:
      for (int i = -rx; i <= rx; i++) rect(x + i, y + 3 - i * i * 4 / (rx * rx), 1, 2, line_c);
      break;
    case EYE_HAPPY:
      for (int i = -rx; i <= rx; i++) rect(x + i, y - 3 + i * i * 6 / (rx * rx), 1, 3, line_c);
      break;
    case EYE_SQUEEZE:
      line(x - 4 * side, y - 4, x + 4 * side, y, 2, line_c);
      line(x + 4 * side, y, x - 4 * side, y + 4, 2, line_c);
      break;
    case EYE_HEART:
      bits(HEART, 6, x, y, 2, RGB(3, 0, 0));
      rect(x - 4, y - 3, 2, 2, WHITE);
      break;
    default:
      if (eye == EYE_WIDE) { rx++; ry += 2; }
      ell(x, y, rx, ry, BLACK);
      ell(x - rx / 3, y - ry / 2 + 1, rx / 2, ry / 3, WHITE);
      rect(x + rx / 3, y + ry / 3, 2, 2, WHITE);
      break;
  }
}

static void draw_mouth(int x, int y, int mouth, col line_c) {
  const col in = RGB(1, 0, 0), tongue = RGB(3, 1, 1);
  switch (mouth) {
    case MO_SMILE:
      for (int i = -5; i <= 5; i++) rect(x + i, y + 3 - i * i / 7, 1, 2, line_c);
      break;
    case MO_OPEN:
      ell(x, y + 3, 7, 6, line_c);
      ell(x, y + 3, 5, 4, in);
      ell(x, y + 6, 4, 2, tongue);
      break;
    case MO_BIG:
      ell(x, y + 3, 12, 11, line_c);
      ell(x, y + 3, 10, 9, in);
      ell(x, y + 9, 7, 3, tongue);
      break;
    case MO_O:
      ell(x, y + 2, 4, 5, line_c);
      ell(x, y + 2, 2, 3, in);
      break;
    case MO_FLAT:
      rect(x - 4, y + 2, 9, 2, line_c);
      break;
    case MO_WOBBLE:
      for (int i = -7; i <= 7; i++) rect(x + i, y + 2 + sin_s(i * 9000, 2), 1, 2, line_c);
      break;
    case MO_CHEW:
      ell(x, y + 2, 6, 3, line_c);
      ell(x, y + 2, 3, 1, in);
      break;
    case MO_TONGUE:
      rect(x - 6, y + 1, 13, 2, line_c);
      ell(x + 2, y + 6, 4, 5, line_c);
      ell(x + 2, y + 5, 3, 4, tongue);
      break;
  }
}

static void draw_arm(const Pet *p, int side, int pose, int cx, int cy, int rx, int ry, const Ramp *r) {
  int x = cx + side * rx * 92 / 100, y = cy + ry / 4, ax = 5, ay = 8;
  switch (pose) {
    case ARM_OUT: x += side * 5; y -= 4; ax = 8; ay = 5; break;
    case ARM_UP: x += side * 1; y -= ry * 3 / 4; ay = 9; break;
    case ARM_MOUTH: x = cx + side * rx / 3; y = cy + ry / 2; ax = 7; ay = 5; break;
    default: break;
  }
  ell_o(x, y, ax + 1, ay + 1, r->mid, r->line);
}

static void draw_headgear(const Pet *p, int cx, int cy, int rx, int ry, const Ramp *r) {
  int tx = cx + p->lean, ty = cy - ry;
  if (p->stage != ST_GROWN) {
    if (p->hat) return;
    // a sprout on his head
    int n = p->stage == ST_BABY ? 6 : 9;
    col g = p->skin == SKIN_WHITE ? WHITE : RGB(0, 3, 0), dk = p->skin == SKIN_WHITE ? WHITE : RGB(0, 1, 0);
    int sway = p->lean / 2;
    line(tx, ty + 2, tx + sway, ty - n, 3, dk);
    ell_o(tx + sway - n, ty - n - 2, n, n / 2 + 1, g, dk);
    ell_o(tx + sway + n - 1, ty - n - 4, n, n / 2 + 1, g, dk);
    return;
  }
  for (int s = -1; s <= 1; s += 2) {
    switch (p->type) {
      case TY_SING: {  // bunny ears
        int ex = tx + s * rx * 45 / 100, ey = ty - 8 + (s > 0 ? p->lean / 3 : -p->lean / 3);
        ell_o(ex, ey, 9, 20, r->mid, r->line);
        ell(ex, ey + 1, 3, 12, p->skin == SKIN_WHITE ? WHITE : RGB(3, 2, 2));
        break;
      }
      case TY_DANCE: {  // cat ears
        int ex = tx + s * rx * 55 / 100;
        tri(GPoint(ex - 13, ty + 15), GPoint(ex + 13, ty + 15), GPoint(ex + s * 8, ty - 13), r->line);
        tri(GPoint(ex - 9, ty + 14), GPoint(ex + 9, ty + 14), GPoint(ex + s * 7, ty - 8), r->mid);
        tri(GPoint(ex - 4, ty + 13), GPoint(ex + 6, ty + 13), GPoint(ex + s * 5, ty - 2), r->dark);
        break;
      }
      case TY_FOOD:  // floppy dog ears, drawn over the body in pet_draw
        break;
      default: {  // bear ears
        int ex = tx + s * rx * 62 / 100;
        ell_o(ex, ty + 5, 11, 11, r->mid, r->line);
        ell(ex, ty + 5, 5, 5, r->dark);
        break;
      }
    }
  }
}

void hat_draw(int hat, int x, int y, int scale, col tint) {
  if (hat <= 0 || hat >= HAT_COUNT) return;
  int n = hat - 1;
  spr(&g_hats, n % 4 * 48, n / 4 * 42, 48, 42, x, y, scale, tint);
}

static void draw_headphones(int cx, int cy, int rx, int ry, int lean) {
  const col dk = RGB(0, 1, 0), g = RGB(0, 2, 0), lt = RGB(1, 3, 1);
  for (int32_t a = -0x3C00; a <= 0x3C00; a += 0x140) {
    int x = cx + sin_s(a, rx + 3) + lean * 3 / 4, y = cy - cos_s(a, ry + 4);
    rect(x - 3, y - 3, 6, 6, dk);
  }
  for (int32_t a = -0x3C00; a <= 0x3C00; a += 0x140) {
    int x = cx + sin_s(a, rx + 3) + lean * 3 / 4, y = cy - cos_s(a, ry + 4);
    rect(x - 1, y - 1, 3, 3, g);
  }
  for (int s = -1; s <= 1; s += 2) {
    ell_o(cx + s * (rx + 2) + lean / 2, cy - 1, 9, 14, g, dk);
    ell(cx + s * (rx + 2) + lean / 2 - 2, cy - 6, 2, 4, lt);
  }
}

void pet_draw(const Pet *p) {
  const Ramp *r = ramp(p);
  int rx = pet_rx(p), ry = pet_ry(p), cx = p->x, cy = body_y(p);
  bool white = p->skin == SKIN_WHITE;

  // shadow shrinks as he goes up
  int sw = rx - p->lift / 4;
  for (int y = -4; y <= 4; y++) {
    int w = isqrt((16 - y * y) * 64) * sw / 32;
    hdither(cx - w, cx + w, p->y + y, BLACK);
  }

  draw_headgear(p, cx, cy, rx, ry, r);

  // feet
  for (int s = -1; s <= 1; s += 2) {
    int up = (s < 0 ? p->foot & 1 : p->foot & 2) ? 5 : 0;
    ell_o(cx + s * rx * 45 / 100, p->y - p->lift - 4 - up, rx * 28 / 100 + 2, 7, r->dark, r->line);
  }

  if (p->arm_l != ARM_MOUTH) draw_arm(p, -1, p->arm_l, cx, cy, rx, ry, r);
  if (p->arm_r != ARM_MOUTH) draw_arm(p, 1, p->arm_r, cx, cy, rx, ry, r);

  blob(cx, cy, rx, ry, p->lean, r);

  if (p->stage == ST_GROWN && p->type == TY_SPORT && !white && p->hat != HAT_HEADPHONES) {
    // headband
    for (int y = -ry * 66 / 100; y <= -ry * 46 / 100; y++) {
      int w = half_w(rx, ry, y), x = cx + p->lean * (ry - y) / (2 * ry);
      hline(x - w, x + w, cy + y, RGB(3, 0, 0));
      if (y == -ry * 56 / 100) hline(x - w, x + w, cy + y, WHITE);
    }
  }
  if (p->stage == ST_GROWN && p->type == TY_FOOD) {
    for (int s = -1; s <= 1; s += 2) {
      ell_o(cx + s * rx * 92 / 100 + p->lean * 3 / 4, cy - ry * 35 / 100, 10, 17, r->dark, r->line);
    }
  }

  if (!white) {
    int baby = p->stage == ST_BABY;
    int ex = rx * (baby ? 48 : 44) / 100;
    int ey = cy + ry * (baby ? 8 : -6) / 100 + p->ly;
    int fx = cx + p->lx + p->lean / 2;
    int big = p->stage == ST_GROWN ? 2 : 1;
    // cheeks
    for (int s = -1; s <= 1; s += 2) {
      ell(fx + s * (ex + 6 + big), ey + 11 + big, 5, 3, p->skin == SKIN_OWN && p->type == TY_SING && !baby ? RGB(3, 0, 1) : RGB(3, 1, 2));
    }
    draw_eye(fx - ex, ey, p->eye, big, 1, r->line);
    draw_eye(fx + ex, ey, p->eye, big, -1, r->line);
    if (p->eye == EYE_HALF) {
      for (int s = -1; s <= 1; s += 2) {  // heavy eyelids
        rect(fx + s * ex - 7, ey - 9, 15, 9, r->mid);
        rect(fx + s * ex - 6, ey, 13, 2, r->line);
      }
    }
    GPoint m = pet_mouth(p);
    draw_mouth(m.x, m.y, p->mouth, r->line);
  }

  if (p->arm_l == ARM_MOUTH) draw_arm(p, -1, p->arm_l, cx, cy, rx, ry, r);
  if (p->arm_r == ARM_MOUTH) draw_arm(p, 1, p->arm_r, cx, cy, rx, ry, r);

  if (p->hat && !white) {
    if (p->hat == HAT_HEADPHONES) {
      draw_headphones(cx, cy, rx, ry, p->lean);
    } else {
      int k = 150 + rx * 3;  // 234 for a baby, 270 grown
      int top = cy - ry + 9;
      hat_draw(p->hat, cx + p->lean, top - 21 * k / 256 + (p->hat == 1 ? 8 : 0), k, NONE);
    }
  }
}

void egg_draw(int x, int y, int lean, int cracks) {
  const int rx = 32, ry = 40;
  int cy = y - ry;
  for (int i = -4; i <= 4; i++) {
    int w = isqrt((16 - i * i) * 64) * rx / 32;
    hdither(x - w, x + w, y + i, BLACK);
  }
  blob(x, cy, rx, ry, lean, &EGG);
  static const int8_t SPOT[][3] = {{-14, 12, 5}, {13, -6, 4}, {4, 24, 4}, {-6, -20, 3}, {19, 14, 3}, {-21, -4, 3}};
  for (unsigned i = 0; i < ARRAY_LENGTH(SPOT); i++) {
    int sx = x + SPOT[i][0] + lean * (ry - SPOT[i][1]) / (2 * ry);
    ell(sx, cy + SPOT[i][1], SPOT[i][2], SPOT[i][2] - 1, i & 1 ? RGB(0, 2, 2) : RGB(1, 2, 3));
  }
  static const GPoint CRACK[] = {{-30, -4}, {-19, -10}, {-11, 0}, {-2, -9}, {7, 1}, {15, -8}, {22, -1}, {31, -6}};
  int n = clamp(cracks * 7 / 3, 0, 7);
  for (int i = 0; i < n; i++) {
    line(x + CRACK[i].x + lean / 2, cy + CRACK[i].y, x + CRACK[i + 1].x + lean / 2, cy + CRACK[i + 1].y, 3, BLACK);
  }
}
