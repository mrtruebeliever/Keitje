#include "game.h"

// ===========================================================================
// Eating. Drag food to his mouth (or UP/DOWN + SELECT to throw). Every
// Keitje has his own favourites and dislikes, and some food does things.
// ===========================================================================
#define N_FOOD 12
#define TABLE_Y (H * 69 / 100)
#define SLOT_Y (H * 81 / 100)
enum { F_LEMON = 8, F_CHILI = 9, F_ICE = 7 };
static const col CRUMB[N_FOOD] = {
  RGB(3, 0, 0), RGB(3, 3, 0), RGB(3, 0, 1), RGB(3, 2, 0), RGB(0, 2, 0), RGB(3, 3, 1),
  RGB(2, 1, 0), RGB(3, 2, 3), RGB(3, 3, 0), RGB(3, 0, 0), RGB(1, 2, 3), RGB(3, 0, 0),
};
enum { R_OK, R_LOVE, R_YUCK, R_FIRE, R_ICE, R_SOUR, R_FULL };
static int8_t e_slot[3];
static int e_held, e_sel, e_fx, e_fy, e_fly, e_chew, e_food, e_react, e_react_t, e_eaten, e_leave;

static int slot_x(int i) { return CX + (i - 1) * 62; }

static int taste(int f) {  // 0..11, a fixed shuffle per Keitje
  return (f * 5 + g_save.seed % 12 + (g_save.seed >> 8) % 2 * (f % 2) * 6) % 12;
}

static void refill(int i) {
  int f;
  do f = rnd(N_FOOD); while (f == e_slot[0] || f == e_slot[1] || f == e_slot[2]);
  e_slot[i] = f;
}

static void eat_enter(void) {
  if (!g_foods.data) bmp_load(&g_foods, RESOURCE_ID_FOODS);
  pet_place(CX, 0);
  g_pet.y = TABLE_Y + 4;  // chin above the table
  e_held = -1;
  e_sel = 1;
  e_fly = e_chew = e_react_t = e_eaten = e_leave = 0;
  e_slot[0] = e_slot[1] = e_slot[2] = -1;
  for (int i = 0; i < 3; i++) refill(i);
}

static void bite(int slot) {
  e_food = e_slot[slot];
  e_slot[slot] = -1;
  e_held = -1;
  e_chew = 1;
  sfx(S_CRUNCH);
  buzz(25);
}

static void swallow(void) {
  int t = taste(e_food);
  e_react = e_food == F_CHILI ? R_FIRE : e_food == F_LEMON ? R_SOUR : e_food == F_ICE ? R_ICE
          : t < 3 ? R_LOVE : t > 9 ? R_YUCK : R_OK;
  e_react_t = e_react == R_OK ? 26 : 48;
  bool fresh = !(g_save.foods & 1 << e_food);  // first taste: an extra star
  g_save.foods |= 1 << e_food;
  // new tastes earn stars, but do not count for what he grows into: every
  // Keitje tastes everything once
  if (e_react != R_YUCK) give_stars((e_react == R_LOVE ? 1 : 0) + (e_eaten == 2 ? 1 : 0), CAT_FOOD);
  if (fresh) give_stars(1, CAT_NONE);
  if (fresh || e_react == R_LOVE) burst(P_STAR, CX, H * 25 / 100, 6);
  need_add(&g_save.food, 130);
  e_eaten++;
  if (g_save.food >= 1000 && g_save.fat < 5) g_save.fat++;
  g_pet.fat = g_save.fat;
  switch (e_react) {
    case R_LOVE: sfx(S_YUM); burst(P_HEART, CX, g_pet.y - 50, 7); pet_hop(&g_pet, 70); break;
    case R_YUCK: sfx(S_YUCK); break;
    case R_FIRE: sfx(S_FIRE); buzz(250); break;
    case R_ICE: sfx(S_ICE); break;
    case R_SOUR: sfx(S_YUCK); pet_poke(&g_pet, 40); break;
    default: sfx(S_YUM); break;
  }
  for (int i = 0; i < 3; i++) if (e_slot[i] < 0) refill(i);
}

static void eat_tick(void) {
  Pet *p = &g_pet;
  pet_idle();
  GPoint m = pet_mouth(p);
  if (e_leave) {  // full: rub the belly, wave, done
    p->eye = EYE_HAPPY;
    p->arm_l = ARM_MOUTH;
    p->lean = sin_s(g_t * 2500, 5);
    if (++e_leave > 70) go(SC_HOME);
    return;
  }
  if (e_fly) {  // thrown with the button
    int k = ++e_fly, n = 14;
    e_fx = slot_x(e_sel) + (m.x - slot_x(e_sel)) * k / n;
    e_fy = SLOT_Y + (m.y - SLOT_Y) * k / n - sin_s(0x8000 * k / n, 40);
    look_at(e_fx, e_fy);
    p->mouth = MO_BIG;
    if (k >= n) { e_fly = 0; bite(e_sel); }
  } else if (e_held >= 0) {
    int d = abs(e_fx - m.x) + abs(e_fy - m.y);
    look_at(e_fx, e_fy);
    p->mouth = d < 85 ? MO_BIG : MO_OPEN;
    if (e_slot[e_held] >= 0 && taste(e_slot[e_held]) > 9 && d < 85 && g_save.foods & 1 << e_slot[e_held]) {
      p->mouth = MO_WOBBLE;  // he remembers what he does not like
      p->lean = e_fx < p->x ? 8 : -8;
    }
    if (d < 26) bite(e_held);
  }
  if (e_chew) {
    e_chew++;
    p->eye = EYE_HAPPY;
    p->mouth = e_chew % 6 < 3 ? MO_CHEW : MO_FLAT;
    if (e_chew % 6 == 0) {
      pet_poke(p, 12);
      for (int i = 0; i < 3; i++) part(P_CRUMB, m.x + rnd(16) - 8, m.y, rnd(50) - 25, -20 - rnd(20), 16, CRUMB[e_food]);
    }
    if (e_chew > 24) { e_chew = 0; swallow(); }
  }
  if (e_react_t) {
    e_react_t--;
    int t = e_react_t;
    switch (e_react) {
      case R_LOVE: p->eye = EYE_HEART; p->mouth = MO_OPEN; p->arm_l = p->arm_r = ARM_UP; break;
      case R_YUCK: p->eye = EYE_SQUEEZE; p->mouth = MO_TONGUE; p->lean = t & 4 ? 5 : -5; break;
      case R_SOUR: p->eye = EYE_SQUEEZE; p->mouth = MO_WOBBLE; p->lean = t & 2 ? 3 : -3; p->sq = 200; break;
      case R_ICE: p->skin = SKIN_ICE; p->eye = EYE_WIDE; p->mouth = MO_WOBBLE; p->lean = t & 1 ? 2 : -2;
        if (t % 6 == 0) part(P_CRUMB, p->x + rnd(70) - 35, p->y - 70, 0, 0, 20, WHITE);
        break;
      case R_FIRE:
        p->skin = SKIN_FIRE;
        p->eye = EYE_WIDE;
        p->mouth = MO_BIG;
        if (t > 8) for (int i = 0; i < 2; i++) part(P_FLAME, m.x, m.y + 2, rnd(150) - 75, 10 + rnd(30), 14 + rnd(6), 0);
        break;
      default: p->eye = EYE_HAPPY; p->mouth = MO_TONGUE; break;
    }
    if (!t && g_save.fat >= 5) { sfx(S_FULL); buzz(80); e_leave = 1; }
  }
}

static void eat_draw(void) {
  bg(&g_bg, 0, H);
  pet_draw(&g_pet);
  bg(&g_bg, TABLE_Y, H);  // the table stands in front of him
  for (int i = 0; i < 3; i++) {
    int f = e_slot[i];
    if (f < 0) continue;
    int x = slot_x(i), y = SLOT_Y;
    bool sel = g_btn_mode && i == e_sel;
    if (i == e_held || (e_fly && i == e_sel)) { x = e_fx; y = e_fy; }
    else ell(x, y + 14, 20, 7, sel ? RGB(3, 3, 0) : RGB(3, 3, 3));
    spr(&g_foods, f % 4 * 36, f / 4 * 36, 36, 36, x, y - (sel ? abs(sin_s(g_t * 2200, 4)) : 0), i == e_held ? 300 : 256, NONE);
  }
}

static void eat_touch(TouchEventType t, int x, int y) {
  if (e_chew || e_fly || e_leave) { e_held = -1; return; }
  if (t == TouchEvent_Touchdown) {
    e_held = -1;
    if (y > SLOT_Y - 30 || x < BLIND_X) e_held = clamp((x - (CX - 93)) / 62, 0, 2);
    else if (pet_hit(&g_pet, x, y)) { sfx(S_GIGGLE); pet_poke(&g_pet, 30); }
  }
  // the food floats above the finger, so you can see it
  e_fx = x;
  e_fy = x < BLIND_X && y < H / 3 ? SLOT_Y - 22 : y - 22;
  if (t == TouchEvent_Liftoff && e_held >= 0) {
    GPoint m = pet_mouth(&g_pet);
    if (abs(e_fx - m.x) + abs(e_fy - m.y) < 50) bite(e_held);
    e_held = -1;
  }
}

static void eat_button(ButtonId b) {
  if (b == BUTTON_ID_SELECT) {
    if (!e_chew && !e_fly && !e_leave && !e_react_t) { e_fly = 1; sfx(S_HOP); }
  } else if (!e_fly) {
    e_sel = (e_sel + (b == BUTTON_ID_UP ? 2 : 1)) % 3;
    sfx(S_TICK);
  }
}

const Scene SCENE_EAT = {RESOURCE_ID_BG_KITCHEN, eat_enter, eat_tick, eat_draw, NULL, eat_touch, eat_button};

// ===========================================================================
// Singing. Keitje sings a bit of a song on four coloured stones, you sing it
// back. After the songs comes the endless round: one more note every time.
// ===========================================================================
// '0'-'3' = do re mi sol, 'a'-'d' the same but long, '|' ends a phrase
static const char *const SONGS[] = {
  "22c|22c|2301c",                       // Jingle Bells
  "21a|21a|0000|1111|21a",               // Hot Cross Buns
  "0001|cb|0211a",                       // Au clair de la lune
  "2101|22c|11b|23d|2101|2222|1121a",    // Mary had a little lamb
};
#define N_SONGS 4
#define MAX_SEQ 60
static const uint8_t PITCH[4] = {72, 74, 76, 79};
static const col PAD_C[4] = {RGB(3, 0, 1), RGB(3, 2, 0), RGB(0, 2, 0), RGB(0, 1, 3)};
static const col PAD_L[4] = {RGB(3, 2, 2), RGB(3, 3, 1), RGB(1, 3, 1), RGB(1, 3, 3)};
enum { G_READY, G_DEMO, G_ECHO, G_GOOD, G_BAD, G_FINALE };
static uint8_t g_seq[MAX_SEQ];           // pad, +4 = long
static int g_from, g_to, g_i, g_wait, g_state, g_lit, g_lit_t, g_cur, g_errors, g_hearts, g_len;

static bool endless(void) { return g_save.song >= N_SONGS; }

static void phrase(void) {  // finds the end of the phrase that starts at g_from
  if (endless()) {
    g_from = 0;
    if (g_len < MAX_SEQ) g_seq[g_len++] = rnd(4);
    g_to = g_len;
    return;
  }
  int n = 0;
  g_to = 0;
  for (const char *c = SONGS[g_save.song]; ; c++) {
    if (*c == '|' || !*c) {
      if (n > g_from && !g_to) g_to = n;
      if (!*c) break;
      continue;
    }
    g_seq[n++] = *c >= 'a' ? *c - 'a' + 4 : *c - '0';
  }
  g_len = n;
}

static void sing_state(int s, int wait) { g_state = s; g_wait = wait; g_i = g_from; }

static void sing_enter(void) {
  pet_place(CX, H * 74 / 100);
  g_from = g_len = g_errors = 0;
  g_lit = -1;
  g_cur = 0;
  g_hearts = 3;
  if (endless()) { g_seq[0] = rnd(4); g_seq[1] = rnd(4); g_len = 2; }
  phrase();
  sing_state(G_READY, 18);
}

static void light_pad(int pad, int ticks) {
  g_lit = pad;
  g_lit_t = ticks;
  snd_sing(PITCH[pad], ticks * TICK_MS);
  part(P_NOTE, g_pet.x + (pad - 1) * 14, g_pet.y - 2 * pet_ry(&g_pet) - 4, (pad * 2 - 3) * 14, -34, 32, PAD_C[pad]);
}

static GPoint pad_pos(int i) {
#if PBL_ROUND
  return GPoint(CX - 72 + i * 48, i == 0 || i == 3 ? 212 : 228);
#else
  return GPoint(CX - 73 + i * 49, H - 24);
#endif
}

static void sing_tick(void) {
  Pet *p = &g_pet;
  pet_idle();
  if (g_lit_t && --g_lit_t < 3) g_lit = -1;
  if (g_lit >= 0) {
    p->mouth = g_lit > 1 ? MO_BIG : MO_OPEN;
    p->eye = EYE_HAPPY;
    p->lean = (g_lit * 2 - 3) * 3;
    p->arm_l = g_lit < 2 ? ARM_UP : ARM_OUT;
    p->arm_r = g_lit < 2 ? ARM_OUT : ARM_UP;
  }
  if (g_wait) { g_wait--; }
  int speed = endless() ? clamp(11 - g_len / 3, 6, 11) : 10;
  switch (g_state) {
    case G_READY:
      if (!g_wait) sing_state(G_DEMO, 0);
      break;
    case G_DEMO:
    case G_FINALE:
      if (g_wait) break;
      if (g_i < g_to) {
        int v = g_seq[g_i++], d = v > 3 ? speed * 17 / 10 : speed;
        light_pad(v & 3, d);
        pet_poke(p, -14);
        g_wait = d + 1;
        if (g_state == G_FINALE && g_i % 3 == 0) burst(P_STAR, rnd(W), H / 4, 4);
      } else if (g_state == G_DEMO) {
        sing_state(G_ECHO, 0);
      } else {
        int s = clamp(5 - g_errors / 2, 2, 5);
        g_save.song++;
        need_add(&g_save.fun, 250);
        give_stars(s, CAT_SING);
        result(s, -1);
        sing_state(G_READY, 9999);
      }
      break;
    case G_ECHO:
      p->arm_r = g_lit < 0 && g_t % 30 < 12 ? ARM_MOUTH : p->arm_r;  // hand to his ear
      break;
    case G_GOOD:
      p->eye = EYE_HAPPY;
      p->mouth = MO_OPEN;
      if (g_wait) break;
      if (endless()) {
        phrase();
        sing_state(G_DEMO, 0);
      } else if (g_to >= g_len) {
        g_from = 0;
        sing_state(G_FINALE, 6);
      } else {
        g_from = g_to;
        phrase();
        sing_state(G_DEMO, 0);
      }
      break;
    case G_BAD:
      p->eye = EYE_HAPPY;
      p->lean = g_t & 2 ? 4 : -4;  // he just finds it funny
      if (g_wait) break;
      if (endless() && g_hearts <= 0) {
        int n = g_len - 1, s = clamp(n / 2, 1, 5);
        if (n > g_save.best_sing) { g_save.best_sing = n; s = clamp(s + 1, 1, 5); }
        need_add(&g_save.fun, 250);
        give_stars(s, CAT_SING);
        g_save.song = 0;  // round again from the first song next time
        result(s, n);
        sing_state(G_READY, 9999);
      } else {
        sing_state(G_DEMO, 4);
      }
      break;
  }
}

static void sing_pad(int i) {
  if (g_state != G_ECHO || g_wait) return;
  g_cur = i;
  buzz(15);
  if ((g_seq[g_i] & 3) == i) {
    light_pad(i, g_seq[g_i] > 3 ? 14 : 9);
    if (++g_i >= g_to) {
      pet_hop(&g_pet, 70);
      burst(P_STAR, g_pet.x, g_pet.y - 80, 6);
      sing_state(G_GOOD, 26);
    }
  } else {
    light_pad(i, 8);
    g_errors++;
    if (endless()) g_hearts--;
    sing_state(G_BAD, 30);
    pet_poke(&g_pet, 30);
  }
}

static void sing_draw(void) {
  bg(&g_bg, 0, H);
  pet_draw(&g_pet);
  for (int i = 0; i < 4; i++) {
    GPoint q = pad_pos(i);
    bool lit = g_lit == i;
    int d = lit ? 3 : 0;
    if (g_btn_mode && g_cur == i && g_state == G_ECHO) ell(q.x, q.y, 25, 22, WHITE);
    ell(q.x, q.y + 3, 22, 18, BLACK);
    ell(q.x, q.y - d, 22, 18, BLACK);
    ell(q.x, q.y - d, 20, 16, lit ? WHITE : PAD_C[i]);
    ell(q.x - 1, q.y - 2 - d, 17, 13, lit ? PAD_L[i] : PAD_C[i]);
    ell(q.x - 8, q.y - 8 - d, 5, 3, lit ? WHITE : PAD_L[i]);
  }
  if (endless()) {
    static const char *const HEART[] = {".##.##.", "#######", "#######", ".#####.", "..###..", "...#..."};
    for (int i = 0; i < 3; i++) bits(HEART, 6, CX - 22 + i * 22, ROUND ? 24 : 14, 2, i < g_hearts ? RGB(3, 0, 1) : RGB(0, 0, 0));
  }
  if (g_state == G_ECHO && g_lit < 0 && !g_btn_mode) {  // your turn: the stones wave
    GPoint q = pad_pos(g_t / 6 % 4);
    ell(q.x - 8, q.y - 8, 6, 4, WHITE);
  }
}

static void sing_touch(TouchEventType t, int x, int y) {
  if (t != TouchEvent_Touchdown) return;
  if (pet_hit(&g_pet, x, y)) { look_at(x, y); return; }  // everywhere else only the width counts
  int best = 0;
  for (int i = 1; i < 4; i++) if (abs(x - pad_pos(i).x) < abs(x - pad_pos(best).x)) best = i;
  sing_pad(best);
}
static void sing_button(ButtonId b) {
  if (b == BUTTON_ID_SELECT) sing_pad(g_cur);
  else g_cur = (g_cur + (b == BUTTON_ID_UP ? 3 : 1)) % 4;
}

const Scene SCENE_SING = {RESOURCE_ID_BG_STAGE, sing_enter, sing_tick, sing_draw, NULL, sing_touch, sing_button};

// ===========================================================================
// Dancing. Notes fall to the music; tap left or right (or UP/DOWN, or shake
// your arm) when they reach the ring. The level follows how well it goes:
// slow and forgiving for a four-year-old, busy for a grown-up.
// ===========================================================================
typedef struct { uint8_t step_ms_5, bars, window_10; bool any_side; } Level;
static const Level LEVELS[] = {  // eighth note in 5 ms, bars, hit window in 10 ms
  {62, 6, 34, true}, {56, 8, 26, true}, {50, 12, 21, false}, {45, 16, 17, false}, {40, 16, 14, false},
};
#define N_LEVELS 5
#define MAX_BEATS 72
#define LANE_X (ROUND ? 56 : 28)
#define HIT_Y (H * 78 / 100)
typedef struct { uint8_t step, side, done; } Beat;  // done: 1 = hit, 2 = missed
static Beat d_beat[MAX_BEATS];
static int d_n, d_hits, d_combo, d_pose, d_pose_t, d_flash[2], d_flash_c[2], d_jolt;
static bool d_playing;
static time_t d_t0;
static uint16_t d_t0ms;
static int d_level;

static int dance_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return clamp((int)(s - d_t0) * 1000 + ms - d_t0ms, 0, 1 << 30);   // the tune starts a little later
}
static int beat_ms(const Beat *b) { return b->step * LEVELS[d_level].step_ms_5 * 5; }

static void dance_enter(void) {
  pet_place(CX, H * 84 / 100);
  d_level = clamp(g_save.level, 0, N_LEVELS - 1);
  d_n = d_hits = d_combo = d_pose = d_pose_t = d_jolt = 0;
  d_flash[0] = d_flash[1] = 0;
  d_playing = false;
  int steps = LEVELS[d_level].bars * 8 - 4;
  for (int s = 8; s < steps && d_n < MAX_BEATS;) {
    d_beat[d_n] = (Beat){s, d_level < 2 ? d_n & 1 : rnd(2), 0};
    d_n++;
    int r = rnd(10);
    s += d_level == 0 ? 4 : d_level == 1 ? (r < 3 ? 2 : 4) : d_level == 2 ? (r < 2 ? 4 : 2)
       : d_level == 3 ? (r < 4 && s % 2 == 0 ? 1 : 2) : (r < 6 ? 1 : 2);
  }
}

static void dance_hit(int side) {  // side -1 = either
  if (!d_playing || result_active()) return;
  int now = dance_ms(), best = -1, off = LEVELS[d_level].window_10 * 10;
  for (int i = 0; i < d_n; i++) {
    if (d_beat[i].done) continue;
    int d = abs(beat_ms(&d_beat[i]) - now);
    if (d < off && (side < 0 || LEVELS[d_level].any_side || d_beat[i].side == side)) { off = d; best = i; }
  }
  if (best < 0) {
    if (side >= 0) { d_flash[side] = 5; d_flash_c[side] = RGB(1, 1, 1); if (d_level > 1) d_combo = 0; }
    return;
  }
  Beat *b = &d_beat[best];
  b->done = 1;
  d_hits++;
  d_combo++;
  d_flash[b->side] = 9;
  d_flash_c[b->side] = off < 70 ? RGB(3, 3, 0) : RGB(1, 3, 1);
  int x = b->side ? W - LANE_X : LANE_X;
  burst(off < 70 ? P_STAR : P_NOTE, x, HIT_Y, off < 70 ? 6 : 3);
  d_pose = (d_pose + 1 + rnd(4)) % 6;
  d_pose_t = 14;
  pet_hop(&g_pet, 56);
  buzz(12);
}

static void dance_tick(void) {
  Pet *p = &g_pet;
  const Level *l = &LEVELS[d_level];
  pet_idle();
  if (!d_playing) {
    if (g_t < 8) return;
    time_ms(&d_t0, &d_t0ms);
    d_t0ms += snd_dance(l->step_ms_5 * 5, l->bars);
    d_playing = true;
  }
  int now = dance_ms(), step = l->step_ms_5 * 5;
  for (int i = 0; i < 2; i++) if (d_flash[i]) d_flash[i]--;
  // a tap on the glass also jolts the watch, so touches mute the shake sensor
  if (g_down) d_jolt = 8;
  if (d_jolt) { d_jolt--; shaken(1900); }
  else if (shaken(1900)) { dance_hit(-1); d_jolt = 5; }

  for (int i = 0; i < d_n; i++) {
    if (!d_beat[i].done && now > beat_ms(&d_beat[i]) + l->window_10 * 10) { d_beat[i].done = 2; d_combo = 0; }
  }
  // bobs on the beat, strikes a pose on every hit
  int phase = now % (step * 2) * 256 / (step * 2);
  p->sq = p->lift ? p->sq : 256 + sin_s(phase * 256, 16);
  p->lean = now / (step * 2) % 2 ? 5 : -5;
  if (d_pose_t) {
    static const uint8_t L[] = {ARM_UP, ARM_OUT, ARM_UP, ARM_DOWN, ARM_OUT, ARM_UP};
    static const uint8_t R[] = {ARM_OUT, ARM_UP, ARM_UP, ARM_UP, ARM_DOWN, ARM_DOWN};
    static const int8_t N[] = {-10, 10, 0, 12, -12, 8};
    d_pose_t--;
    p->arm_l = L[d_pose];
    p->arm_r = R[d_pose];
    p->lean = N[d_pose];
    p->foot = d_pose & 1 ? 1 : 2;
    p->eye = EYE_HAPPY;
    p->mouth = MO_OPEN;
  }
  if (!result_active() && now > l->bars * 8 * step + 300) {
    int pct = d_hits * 100 / (d_n ? d_n : 1), s = pct >= 90 ? 5 : pct >= 75 ? 4 : pct >= 50 ? 3 : pct >= 25 ? 2 : 1;
    if (pct >= 80 && g_save.level < N_LEVELS - 1) g_save.level++;
    if (pct < 40 && g_save.level > 0) g_save.level--;
    need_add(&g_save.fun, 250);
    need_add(&g_save.move, 400);
    need_add(&g_save.energy, -60);
    g_save.fat = g_save.fat > 2 ? g_save.fat - 2 : 0;
    give_stars(s, CAT_DANCE);
    result(s, -1);
  }
}

static void dance_draw(void) {
  // the dance floor swaps its colours on every beat
  int now = d_playing ? dance_ms() : 0, step = LEVELS[d_level].step_ms_5 * 5;
  static col base[16];
  if (g_t <= 1) memcpy(base, g_bg.pal, 16);
  static const col CYCLE[3] = {RGB(3, 0, 3), RGB(0, 3, 3), RGB(0, 1, 3)};
  col floor_pal[16], wall_pal[16];
  memcpy(wall_pal, g_t <= 1 ? g_bg.pal : base, 16);
  memcpy(floor_pal, wall_pal, 16);
  int shift = now / (step * 2) % 3;
  for (int i = 0; i < 16; i++) {
    for (int k = 0; k < 3; k++) if (wall_pal[i] == CYCLE[k]) floor_pal[i] = CYCLE[(k + shift) % 3];
  }
  int split = H * 63 / 100;
  memcpy(g_bg.pal, wall_pal, 16);
  bg(&g_bg, 0, split);
  memcpy(g_bg.pal, floor_pal, 16);
  bg(&g_bg, split, H);
  memcpy(g_bg.pal, wall_pal, 16);
  pet_draw(&g_pet);

  for (int s = 0; s < 2; s++) {
    int x = s ? W - LANE_X : LANE_X, r = 17 + d_flash[s] / 2;
    ell(x, HIT_Y, r, r, BLACK);
    ell(x, HIT_Y, r - 2, r - 2, d_flash[s] ? (col)d_flash_c[s] : WHITE);
    ell(x, HIT_Y, r - 5, r - 5, RGB(0, 0, 1));
  }
  if (!d_playing) return;
  int lead = step * 7, top = ROUND ? H * 22 / 100 : 0;
  for (int i = 0; i < d_n; i++) {
    const Beat *b = &d_beat[i];
    int dt = beat_ms(b) - now;
    if (b->done == 1 || dt > lead || dt < -250) continue;
    int x = b->side ? W - LANE_X : LANE_X, y = HIT_Y - (HIT_Y - top) * dt / lead;
    col c = b->done ? RGB(1, 1, 1) : b->side ? RGB(0, 3, 3) : RGB(3, 0, 2);
    ell(x, y, 13, 13, BLACK);
    ell(x, y, 11, 11, c);
    ell(x - 4, y - 5, 3, 2, WHITE);
  }
}

static void dance_text(GContext *ctx) {
  if (d_combo > 2 && !result_active()) number_text(ctx, d_combo, CX, H * 14 / 100);
}

static void dance_touch(TouchEventType t, int x, int y) {
  if (t == TouchEvent_Touchdown) dance_hit(x < CX ? 0 : 1);
}
static void dance_button(ButtonId b) { dance_hit(b == BUTTON_ID_UP ? 0 : b == BUTTON_ID_DOWN ? 1 : -1); }

const Scene SCENE_DANCE = {RESOURCE_ID_BG_DISCO, dance_enter, dance_tick, dance_draw, dance_text, dance_touch, dance_button};

// ===========================================================================
// Skipping rope. Tap, press or really jump yourself. Three tangles and out.
// ===========================================================================
static int32_t j_phase;
static int j_count, j_misses, j_stop, j_period, j_tangle;

static void jump_enter(void) {
  pet_place(CX, H * 84 / 100);
  j_phase = 0;
  j_count = j_misses = j_tangle = 0;
  j_stop = 30;
  j_period = 52;
}

static void jump_now(void) {
  if (j_tangle || result_active() || g_pet.lift > 0) return;
  pet_hop(&g_pet, 100);
}

static void jump_tick(void) {
  Pet *p = &g_pet;
  pet_idle();
  p->arm_l = p->arm_r = ARM_OUT;
  if (shaken(2000) && !g_down) jump_now();
  if (p->lift) { p->mouth = MO_OPEN; p->eye = EYE_HAPPY; }
  if (j_tangle) {
    p->eye = EYE_SQUEEZE;
    p->mouth = MO_WOBBLE;
    p->lean = g_t & 2 ? 4 : -4;
    if (--j_tangle == 0) {
      if (j_misses >= 3) {
        int s = clamp(1 + j_count / 8, 1, 5);
        if (j_count > g_save.best_jump) { g_save.best_jump = j_count; s = clamp(s + 1, 1, 5); }
        need_add(&g_save.fun, 150);
        need_add(&g_save.move, 600);
        need_add(&g_save.energy, -80);
        g_save.fat = 0;
        g_pet.fat = 0;
        give_stars(s, CAT_SPORT);
        result(s, j_count);
      } else {
        j_phase = 0;
        j_stop = 20;
        j_period = clamp(j_period + 8, 18, 52);
      }
    }
    return;
  }
  if (j_misses >= 3) return;
  if (j_stop) { j_stop--; return; }
  int32_t before = j_phase;
  j_phase += 0x10000 / j_period;
  if (before < 0x8000 && j_phase >= 0x8000) {  // the rope passes under his feet
    if (p->lift > 3) {
      j_count++;
      if (j_count % 10 == 0) { burst(P_STAR, p->x, p->y - 80, 10); sfx(S_STAR); }
      else sfx(S_HOP);
      buzz(10);
      if (j_count % 3) j_period = clamp(j_period - 1, 18, 52);
    } else {
      j_misses++;
      j_tangle = 32;
      sfx(S_MISS);
      buzz(120);
    }
  }
  j_phase &= 0xFFFF;
}

static void rope(void) {
  const Pet *p = &g_pet;
  int ry = pet_ry(p), rx = pet_rx(p) + 14, hy = p->y - p->lift - ry + 2;
  int down = p->y + 5 - hy, up = ry + 38;
  int c = cos_s(j_phase, 256);  // +256 = overhead, -256 = under his feet
  int reach = c > 0 ? -up * c / 256 : -down * c / 256;
  if (j_tangle) reach = down + (g_t & 2);
  for (int pass = 0; pass < 2; pass++) {
    for (int32_t a = 0; a <= 0x8000; a += 0x100) {
      int x = p->x + cos_s(a, rx), y = hy + sin_s(a, reach);
      if (!pass) rect(x - 2, y - 2, 5, 5, RGB(1, 0, 0));
      else rect(x - 1, y - 1, 3, 3, RGB(3, 2, 0));
    }
  }
}

static void jump_draw(void) {
  bg(&g_bg, 0, H);
  bool front = j_tangle || j_phase < 0x8000;  // coming down in front, going up behind
  if (!front) rope();
  pet_draw(&g_pet);
  if (front) rope();
  int hx = pet_rx(&g_pet) + 14, hy = g_pet.y - g_pet.lift - pet_ry(&g_pet) + 2;
  for (int s = -1; s <= 1; s += 2) {
    rect(g_pet.x + s * hx - 4, hy - 7, 8, 14, BLACK);
    rect(g_pet.x + s * hx - 2, hy - 5, 4, 10, RGB(3, 0, 0));
  }
  static const char *const HEART[] = {".##.##.", "#######", "#######", ".#####.", "..###..", "...#..."};
  for (int i = 0; i < 3; i++) {
    int x = ROUND ? CX - 22 + i * 22 : W - 58 + i * 20, y = ROUND ? 22 : 14;
    bits(HEART, 6, x, y + 1, 2, BLACK);
    bits(HEART, 6, x, y, 2, i < 3 - j_misses ? RGB(3, 0, 1) : RGB(1, 1, 1));
  }
}

static void jump_text(GContext *ctx) {
  if (!result_active() && j_count) number_text(ctx, j_count, ROUND ? CX : 26, ROUND ? 46 : 16);
}

static void jump_touch(TouchEventType t, int x, int y) { if (t == TouchEvent_Touchdown) jump_now(); }
static void jump_button(ButtonId b) { jump_now(); }

const Scene SCENE_JUMP = {RESOURCE_ID_BG_GARDEN, jump_enter, jump_tick, jump_draw, jump_text, jump_touch, jump_button};

// ===========================================================================
// Bath. Rub the mud off, then the shower rinses the foam away.
// ===========================================================================
#define MAX_MUD 10
#define MAX_FOAM 26
typedef struct { int8_t x, y; uint8_t r; int8_t dirt; } Mud;  // x, y in % of his size
static Mud b_mud[MAX_MUD];
static struct { int8_t x, y; uint8_t r; } b_foam[MAX_FOAM];
static int b_n, b_foam_n, b_foam_at, b_shower, b_duck;

#define DUCK_X (ROUND ? 70 : 26)

static GPoint on_body(int px_, int py_) {
  int ry = pet_ry(&g_pet);
  return GPoint(g_pet.x + pet_rx(&g_pet) * px_ / 100, g_pet.y - g_pet.lift - 3 - ry + ry * py_ / 100);
}

static void bath_enter(void) {
  static const int8_t AT[MAX_MUD][2] = {{-55, -30}, {50, -45}, {0, -70}, {-60, 35}, {60, 25}, {-20, 65}, {30, 68}, {5, -20}, {-30, 5}, {75, -8}};
  pet_place(CX, H * 84 / 100);
  b_n = clamp(4 + (1000 - g_save.clean) / 110, 4, MAX_MUD);
  for (int i = 0; i < b_n; i++) b_mud[i] = (Mud){AT[i][0], AT[i][1], 7 + rnd(4), 12};
  b_foam_n = b_foam_at = b_shower = b_duck = 0;
}

static void scrub(int x, int y, int power) {
  if (b_shower) return;
  int rx = pet_rx(&g_pet), ry = pet_ry(&g_pet), cy = g_pet.y - 3 - ry;
  b_foam[b_foam_at].x = clamp((x - g_pet.x) * 100 / rx + rnd(24) - 12, -90, 90);
  b_foam[b_foam_at].y = clamp((y - cy) * 100 / ry + rnd(24) - 12, -90, 90);
  b_foam[b_foam_at].r = 5 + rnd(5);
  b_foam_at = (b_foam_at + 1) % MAX_FOAM;
  if (b_foam_n < MAX_FOAM) b_foam_n++;
  if (rnd(3) == 0) part(P_BUBBLE, x, y - 6, 0, -18 - rnd(14), 40, 0);
  bool left = false;
  for (int i = 0; i < b_n; i++) {
    Mud *m = &b_mud[i];
    if (m->dirt <= 0) continue;
    GPoint q = on_body(m->x, m->y);
    if (abs(q.x - x) + abs(q.y - y) < 26) {
      m->dirt -= power;
      if (m->dirt <= 0) { sfx(S_SPLASH); buzz(20); }
    }
    if (m->dirt > 0) left = true;
  }
  if (!left) { b_shower = 1; sfx(S_YUM); }
}

static void bath_tick(void) {
  Pet *p = &g_pet;
  pet_idle();
  if (b_duck) b_duck--;
  if (g_down && !b_shower && pet_hit(p, g_tx, g_ty)) {
    p->eye = EYE_HAPPY;
    p->mouth = MO_OPEN;
    p->lean = clamp((g_tx - p->x) / 5, -7, 7);
  }
  if (!b_shower || result_active()) {
    if (result_active()) { p->eye = EYE_HAPPY; p->mouth = MO_OPEN; p->arm_l = p->arm_r = ARM_UP; }
    return;
  }
  b_shower++;
  p->eye = EYE_SQUEEZE;
  p->arm_l = p->arm_r = ARM_UP;
  if (b_shower % 12 == 0) sfx(S_SPLASH);
  if (b_shower % 3 == 0 && b_foam_n) b_foam_n--;
  for (int i = 0; i < 2; i++) part(P_DROP, CX + rnd(60) - 30, p->y - 2 * pet_ry(p), rnd(80) - 40, -20, 12, RGB(2, 3, 3));
  if (b_shower > 85) {
    int s = clamp(b_n / 3, 1, 3);
    g_save.clean = 1000;
    need_add(&g_save.fun, 80);
    give_stars(s, CAT_NONE);
    burst(P_STAR, p->x, p->y - 50, 12);
    pet_hop(p, 100);
    result(s, -1);
  }
}

static void bath_draw(void) {
  bg(&g_bg, 0, H);
  pet_draw(&g_pet);
  for (int i = 0; i < b_n; i++) {
    const Mud *m = &b_mud[i];
    if (m->dirt <= 0) continue;
    GPoint q = on_body(m->x, m->y);
    int r = m->r * (6 + m->dirt) / 18;
    ell(q.x, q.y, r + 1, r, RGB(1, 0, 0));
    ell(q.x - 1, q.y - 1, r - 1, r - 2, RGB(2, 1, 0));
  }
  for (int i = 0; i < b_foam_n; i++) {
    GPoint q = on_body(b_foam[i].x, b_foam[i].y);
    int r = b_foam[i].r;
    ell(q.x, q.y, r, r, RGB(1, 2, 3));
    ell(q.x - 1, q.y - 1, r - 1, r - 1, WHITE);
  }
  if (b_shower && !result_active()) {
    for (int i = 0; i < 16; i++) {
      int x = CX - 34 + i * 9 / 2, y = H * 16 / 100 + (g_t * 17 + i * 53) % (H * 62 / 100);
      rect(x, y, 2, 12, i & 1 ? WHITE : RGB(0, 2, 3));
    }
  }
  // the rubber duck
  icon(IC_BATH, DUCK_X, H * 88 / 100 - abs(sin_s(g_t * 900, 3)) - (b_duck > 4 ? 6 : 0), 330 - (b_duck > 8 ? 70 : 0), NONE);
}

static void bath_touch(TouchEventType t, int x, int y) {
  static int lx, ly;
  look_at(x, y);
  if (t == TouchEvent_Touchdown) {
    if (abs(x - (DUCK_X)) < 26 && (abs(y - H * 88 / 100) < 26 || x < BLIND_X)) { b_duck = 12; sfx(S_SQUEAK); buzz(20); }
    lx = x;
    ly = y;
  } else if (t == TouchEvent_PositionUpdate && abs(x - lx) + abs(y - ly) > 5) {
    if (pet_hit(&g_pet, x, y)) scrub(x, y, 2);
    lx = x;
    ly = y;
  }
}

static void bath_button(ButtonId b) {
  if (b != BUTTON_ID_SELECT) { b_duck = 12; sfx(S_SQUEAK); return; }
  for (int i = 0; i < b_n; i++) {
    if (b_mud[i].dirt > 0) {
      GPoint q = on_body(b_mud[i].x, b_mud[i].y);
      for (int k = 0; k < 3; k++) scrub(q.x, q.y, 2);
      pet_poke(&g_pet, 12);
      return;
    }
  }
}

const Scene SCENE_BATH = {RESOURCE_ID_BG_BATH, bath_enter, bath_tick, bath_draw, NULL, bath_touch, bath_button};
