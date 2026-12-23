#include "game.h"

#define FLOOR_Y (H * 79 / 100)
#define PET_MIN (CX - W * 16 / 100)
#define PET_MAX (CX + W * 16 / 100)

// ---------------------------------------------------------------------------
// The egg: a speckled pebble. Tap, rub or shake it until it hatches.
// ---------------------------------------------------------------------------
#define EGG_TAPS 9
static int s_egg_v, s_egg_a, s_hatch, s_rub;

static void egg_enter(void) {
  pet_place(CX, FLOOR_Y);
  s_egg_v = s_egg_a = s_hatch = s_rub = 0;
}

static void egg_tap(void) {
  if (s_hatch) return;
  s_egg_v = rnd(2) ? 34 : -34;
  g_save.cracks++;
  buzz(30);
  sfx(g_save.cracks % 3 ? S_BOOP : S_CRACK);
  for (int i = 0; i < 4; i++) part(P_CRUMB, CX + rnd(40) - 20, FLOOR_Y - 50, rnd(60) - 30, -30 - rnd(30), 14, RGB(2, 2, 2));
  if (g_save.cracks >= EGG_TAPS) {
    s_hatch = 1;
    sfx(S_HATCH);
    buzz(200);
  }
}

static void egg_tick(void) {
  // a wobble on a spring, and now and then a wiggle of its own
  if (!s_hatch && g_t % 90 == 60) s_egg_v += 16;
  s_egg_v -= s_egg_a / 4;
  s_egg_v = s_egg_v * 15 / 16;
  s_egg_a += s_egg_v / 2;
  if (!s_hatch && shaken(2200)) egg_tap();
  if (!s_hatch) return;
  s_hatch++;
  if (s_hatch == 18) {
    g_save.hatched = 1;
    g_save.stage = ST_BABY;
    pet_place(CX, FLOOR_Y);
    pet_hop(&g_pet, 110);
    for (int i = 0; i < 18; i++) {
      part(P_CRUMB, CX + rnd(50) - 25, FLOOR_Y - 20 - rnd(60), rnd(140) - 70, -40 - rnd(60), 30, i & 1 ? RGB(3, 3, 3) : RGB(2, 2, 2));
    }
    burst(P_HEART, CX, FLOOR_Y - 40, 8);
  }
  if (s_hatch == 45) { pet_hop(&g_pet, 90); sfx(S_GIGGLE); }
  if (s_hatch >= 90) go(SC_HOME);
  if (s_hatch > 18) {
    pet_idle();
    g_pet.eye = s_hatch < 40 ? EYE_WIDE : EYE_HAPPY;
    g_pet.mouth = MO_OPEN;
    g_pet.arm_l = g_pet.arm_r = s_hatch < 40 ? ARM_OUT : ARM_UP;
  }
}

static void egg_draw_scene(void) {
  bg(&g_bg, 0, H);
  if (s_hatch >= 18) {
    pet_draw(&g_pet);
  } else {
    int shake = s_hatch ? (s_hatch & 2 ? 4 : -4) : 0;
    egg_draw(CX + shake, FLOOR_Y, s_egg_a / 2, g_save.cracks / 3);
    if (!s_hatch && g_t % 40 < 24 && g_t > 30) {  // "tap here" ripple
      int r = 6 + g_t % 40;
      for (int32_t a = 0; a < 0x10000; a += 0x10000 / 40) {
        rect(CX + sin_s(a, r), FLOOR_Y - 40 + cos_s(a, r), 3, 3, RGB(3, 0, 1));
      }
    }
  }
  if (s_hatch > 8 && s_hatch < 18) fade_white((s_hatch - 8) * 2);
  if (s_hatch >= 18 && s_hatch < 28) fade_white((28 - s_hatch) * 2);
}

static void egg_touch(TouchEventType t, int x, int y) {
  if (t == TouchEvent_Touchdown) { s_rub = 0; egg_tap(); }
  else if (t == TouchEvent_PositionUpdate && ++s_rub % 14 == 0) egg_tap();
}
static void egg_button(ButtonId b) { egg_tap(); }

const Scene SCENE_EGG = {RESOURCE_ID_BG_ROOM, egg_enter, egg_tick, egg_draw_scene, NULL, egg_touch, egg_button};

// ---------------------------------------------------------------------------
// The room
// ---------------------------------------------------------------------------
static const uint8_t HAT_PRICE[HAT_COUNT] = {0, 4, 10, 18, 28, 40, 55, 70, 90};

#define N_BTN 8  // five games along the bottom, then moon, hat and star (how is he?)
static const uint8_t BTN_ICON[N_BTN] = {IC_FOOD, IC_SING, IC_DANCE, IC_JUMP, IC_BATH, IC_MOON, IC_HAT, IC_STAR};
static const uint8_t BTN_SCENE[N_BTN] = {SC_EAT, SC_SING, SC_DANCE, SC_JUMP, SC_BATH, 0, SC_HATS, SC_STATUS};

static GPoint btn_pos(int i) {
#if PBL_ROUND
  static const GPoint P[N_BTN] = {{45, 194}, {84, 225}, {130, 236}, {176, 225}, {215, 194}, {58, 54}, {202, 54}, {130, 27}};
  return P[i];
#else
  if (i < 5) return GPoint(20 + i * 40, H - 21);
  return GPoint(i == 5 ? CX + 40 : i == 6 ? W - 20 : CX, 21);  // top left stays empty: BLIND_X
#endif
}

static int s_cursor, s_mood, s_mood_t, s_target, s_stroke, s_idle_t, s_yawn;
static int s_grow;             // growing-up animation, 0 = off
static uint8_t s_new_stage, s_new_type;
static int s_say;              // which need shows in the thought bubble, -1 = none
static bool s_moved;
enum { M_NONE, M_GIGGLE, M_PET, M_WAVE, M_HUM, M_NO, M_WAKE, M_HUNGRY, M_JACKS };

static void mood(int m, int t) { s_mood = m; s_mood_t = t; }

static void check_steps(void) {
  time_t now = time(NULL);
  uint32_t day = time_start_of_today();
  if (g_save.steps_day != day) { g_save.steps_day = day; g_save.steps_k = 0; }
  if (!(health_service_metric_accessible(HealthMetricStepCount, day, now) & HealthServiceAccessibilityMaskAvailable)) return;
  int k = clamp(health_service_sum_today(HealthMetricStepCount) / 1000, 0, 10);
  if (k > g_save.steps_k) {
    give_stars(k - g_save.steps_k, CAT_SPORT);
    need_add(&g_save.move, 60 * (k - g_save.steps_k));
    g_save.steps_k = k;
    burst(P_STAR, CX, H * 12 / 100, 8);
  }
}

#define KID_STARS 12
#define GROWN_STARS 45
#define GROWN_HOURS 20

static int age_hours(void) { return ((int32_t)time(NULL) - (int32_t)g_save.born) / 3600; }

static void check_growth(void) {
  int age_h = age_hours();
  s_new_stage = g_save.stage;
  if (g_save.stage == ST_BABY && g_save.stars >= KID_STARS) {
    s_new_stage = ST_KID;
    s_new_type = TY_NONE;
  } else if (g_save.stage == ST_KID && g_save.stars >= GROWN_STARS && age_h >= GROWN_HOURS) {
    // he becomes what you did most with him
    s_new_stage = ST_GROWN;
    s_new_type = TY_FOOD;
    for (int c = CAT_FOOD; c < CAT_COUNT; c++) {
      if (g_save.count[c] > g_save.count[s_new_type]) s_new_type = c;
    }
  }
  if (s_new_stage != g_save.stage) {
    s_grow = 1;
    light_enable_interaction();
    sfx(S_GROW);
    buzz(100);
  }
}

static void wake(void) {
  g_save.sleeping = 0;
  mood(M_WAKE, 50);
  pet_hop(&g_pet, 90);
  sfx(S_WAKE);
}

static void home_enter(void) {
  static bool hello;
  pet_place(CX, FLOOR_Y);
  s_target = CX;
  s_idle_t = 60;
  s_grow = s_yawn = 0;
  s_say = -1;
  s_mood = M_NONE;
  if (g_save.sleeping && !is_bedtime() && g_save.energy > 850) wake();
  if (g_save.sleeping) return;
  if (!hello) {
    mood(M_WAVE, 45);
    pet_hop(&g_pet, 80);
    sfx(S_GIGGLE);
    check_steps();
  }
  hello = true;
  check_growth();
}

static void activate(int i) {
  if (s_grow) return;
  if (i == 5) {  // lamp off / on
    if (g_save.sleeping) {
      wake();
    } else {
      g_save.sleeping = 1;
      s_target = g_pet.x;
      sfx(S_LULLABY);
      uint32_t now = time(NULL);
      if ((g_save.energy < 500 || is_bedtime()) && abs((int32_t)(now - g_save.lamp)) > 12 * 3600) {   // one star a night
        g_save.lamp = now;
        give_stars(1, CAT_NONE);
      }
    }
    save_store();
    return;
  }
  if (g_save.sleeping) {  // ssh!
    s_yawn = 30;
    return;
  }
  if (i < 5 && is_bedtime()) {  // too sleepy to play: he shows where the lamp is
    mood(M_NO, 40);
    s_yawn = 60;
    sfx(S_WRONG);
    return;
  }
  sfx(S_BOOP);
  buzz(20);
  go(BTN_SCENE[i]);
}

static int lowest_need(void) {
  if (is_bedtime() || g_save.energy < 300) return 5;
  const int16_t v[] = {g_save.food, g_save.fun, g_save.move, g_save.clean};
  static const uint8_t b[] = {0, 1, 3, 4};
  int best = -1, lo = 450;
  for (int i = 0; i < 4; i++) if (v[i] < lo) { lo = v[i]; best = b[i]; }
  if (best == 3 && g_save.stars & 1) best = 2;  // dancing is moving too
  return best;
}

// How far to the next stage, or to the next hat once he is grown.
static int next_hat(void) {
  for (int h = 1; h < HAT_COUNT; h++) if (g_save.stars < HAT_PRICE[h]) return h;
  return 0;
}
static int goal(void) {
  if (g_save.stage == ST_BABY) return KID_STARS;
  if (g_save.stage == ST_KID) return GROWN_STARS;
  int h = next_hat();
  return h ? HAT_PRICE[h] : 0;
}
static int hours_left(void) {  // enough stars, but he still has to get older
  if (g_save.stage != ST_KID || g_save.stars < GROWN_STARS) return 0;
  return clamp(GROWN_HOURS - age_hours(), 0, GROWN_HOURS);
}

static void growth_ring(int x, int y) {
  int need = goal(), n = need ? clamp(g_save.stars * 40 / need, 0, 40) : 40;
  for (int i = 0; i < n; i++) {
    int32_t a = 0x10000 * i / 40;
    rect(x + sin_s(a, 17) - 1, y - cos_s(a, 17) - 1, 3, 3, RGB(0, 3, 0));
  }
}

static GPoint bubble_pos(void) {
  int side = g_pet.x > CX ? -1 : 1;
  return GPoint(g_pet.x + side * (pet_rx(&g_pet) + 22), g_pet.y - 2 * pet_ry(&g_pet) - 12);
}

static void grow_tick(void) {
  s_grow++;
  g_pet.eye = EYE_WIDE;
  // flickers between old and new, faster and faster
  int period = s_grow < 30 ? 10 : s_grow < 50 ? 6 : 3;
  bool fresh = s_grow > 66 || (s_grow / period & 1);
  g_pet.stage = fresh ? s_new_stage : g_save.stage;
  g_pet.type = fresh ? s_new_type : g_save.type;
  g_pet.skin = s_grow > 10 && s_grow < 70 ? SKIN_WHITE : SKIN_OWN;
  if (s_grow == 70) {
    g_save.stage = s_new_stage;
    g_save.type = s_new_type;
    burst(P_STAR, g_pet.x, g_pet.y - 40, 16);
    burst(P_HEART, g_pet.x, g_pet.y - 40, 8);
    pet_hop(&g_pet, 120);
    buzz(150);
    save_store();
  }
  if (s_grow > 70) {
    g_pet.eye = EYE_HAPPY;
    g_pet.mouth = MO_OPEN;
    g_pet.arm_l = g_pet.arm_r = ARM_UP;
  }
  if (s_grow > 120) s_grow = 0;
}

static void home_tick(void) {
  Pet *p = &g_pet;
  pet_idle();
  if (s_grow) { grow_tick(); return; }
  if (s_yawn) s_yawn--;

  if (g_save.sleeping) {
    p->eye = EYE_SLEEP;
    p->mouth = s_yawn ? MO_FLAT : g_t % 60 < 30 ? MO_O : MO_SMILE;
    p->lx = 0;
    p->ly = 3;
    p->sq = 225 + sin_s(g_t * 1100, 9);
    p->vsq = 0;
    if (g_t % 30 == 0) part(P_ZZZ, p->x + 24, p->y - 2 * pet_ry(p) - 6, 6, -18, 50, RGB(2, 3, 3));
    if (g_t % 700 == 699 && !is_bedtime() && g_save.energy > 950) wake();
    return;
  }

  // walk towards the target with little hops
  if (abs(s_target - p->x) > 2) {
    if (p->lift == 0) pet_hop(p, 48);
    int d = clamp(s_target - p->x, -3, 3);
    p->x += d;
    p->lean = d * 3;
    p->foot = g_t & 4 ? 1 : 2;
  } else if (!g_down && --s_idle_t < 0) {
    s_idle_t = 70 + rnd(110);
    int r = rnd(6);
    if (is_bedtime() || g_save.energy < 300) s_yawn = 28;
    else if (r < 3 && g_save.food < 450) mood(M_HUNGRY, 60);
    else if (r < 4 && g_save.move < 450) mood(M_JACKS, 64);
    else if (r < 2) s_target = PET_MIN + rnd(PET_MAX - PET_MIN);
    else if (r == 2) pet_hop(p, 80);
    else if (r == 3) mood(M_WAVE, 35);
    else mood(M_HUM, 50);
  }

  if (s_mood_t > 0) {
    s_mood_t--;
    switch (s_mood) {
      case M_GIGGLE:
        p->eye = EYE_HAPPY;
        p->mouth = MO_OPEN;
        p->lean = g_t & 2 ? 4 : -4;
        break;
      case M_PET:
        p->eye = EYE_HAPPY;
        break;
      case M_WAKE:
        p->eye = EYE_HAPPY;
        p->mouth = MO_OPEN;
        p->arm_l = p->arm_r = ARM_UP;
        break;
      case M_WAVE:
        p->arm_r = g_t % 8 < 4 ? ARM_UP : ARM_OUT;
        p->mouth = MO_OPEN;
        break;
      case M_HUM:
        p->mouth = g_t % 12 < 6 ? MO_O : MO_SMILE;
        p->lean = sin_s(g_t * 3000, 6);
        if (g_t % 16 == 0) part(P_NOTE, p->x + 26, p->y - 2 * pet_ry(p), 14, -26, 30, RGB(3, 0, 2));
        break;
      case M_HUNGRY:  // a rumbling belly
        p->arm_l = p->arm_r = ARM_MOUTH;
        p->mouth = MO_WOBBLE;
        p->ly = 4;
        p->lean = g_t % 20 < 8 ? (g_t & 2 ? 3 : -3) : 0;
        break;
      case M_JACKS:  // jumping jacks: he wants to move
        p->arm_l = p->arm_r = p->lift > 5 ? ARM_UP : ARM_OUT;
        p->mouth = MO_OPEN;
        if (p->lift == 0 && s_mood_t > 12) pet_hop(p, 70);
        break;
      case M_NO:
        p->eye = EYE_HALF;
        p->mouth = MO_FLAT;
        p->lx = sin_s(g_t * 7000, 7);
        break;
    }
  }
  if (s_yawn) {
    p->eye = EYE_SLEEP;
    p->mouth = s_yawn > 6 ? MO_BIG : MO_O;
    p->arm_r = ARM_MOUTH;
  }
  if (g_t % 25 == 0) s_say = g_t > 60 ? lowest_need() : -1;
}

static void home_draw(void) {
  bg(&g_bg, 0, H);
  pet_draw(&g_pet);
  if (g_save.sleeping) night(0, 0, 0);
  if (s_say >= 0 && !g_save.sleeping && !s_grow) {
    GPoint b = bubble_pos();
    int side = g_pet.x > CX ? -1 : 1, pop = g_t % 25 < 2 ? 1 : 0;
    ell_o(b.x - side * 16, b.y + 21, 4, 4, WHITE, BLACK);
    ell_o(b.x, b.y, 21 + pop, 18 + pop, WHITE, BLACK);
    icon(BTN_ICON[s_say], b.x, b.y, 225, NONE);
  }
  if (s_grow) {
    if (s_grow > 62 && s_grow < 80) fade_white(16 - abs(s_grow - 70) * 2);
    return;
  }
  for (int i = 0; i < N_BTN; i++) {
    if (g_save.sleeping && i != 5) continue;
    if (i == 7 && counter_active()) continue;
    GPoint q = btn_pos(i);
    bool hint = i == 5 && s_yawn && (g_t & 4);
    button_disc(BTN_ICON[i], q.x, q.y, (g_btn_mode && s_cursor == i) || hint);
    if (i == 7) growth_ring(q.x, q.y);
  }
}

static int hit_button(int x, int y) {
  if (x < BLIND_X && (y > H - 45 || y < 45)) return 0;  // apple, or its height got lost
  for (int i = 0; i < N_BTN; i++) {
    GPoint q = btn_pos(i);
    if (abs(x - q.x) <= 21 && abs(y - q.y) <= 23) return i;
  }
  return -1;
}

static void tickle(void) {
  mood(M_GIGGLE, 28);
  pet_poke(&g_pet, 34);
  sfx(S_GIGGLE);
  buzz(25);
}

static void home_touch(TouchEventType t, int x, int y) {
  static int px0, py0, on_btn;
  static bool on_pet;
  if (s_grow) return;
  if (!g_save.sleeping) look_at(x, y);
  switch (t) {
    case TouchEvent_Touchdown:
      px0 = x;
      py0 = y;
      s_stroke = 0;
      s_moved = false;
      on_btn = hit_button(x, y);
      on_pet = on_btn < 0 && pet_hit(&g_pet, x, y);
      break;
    case TouchEvent_PositionUpdate: {
      int d = abs(x - px0) + abs(y - py0);
      if (d > 3 && on_pet && !g_save.sleeping && pet_hit(&g_pet, x, y)) {
        // stroking: he leans into your finger and hearts come out
        s_stroke += d;
        g_pet.lean = clamp((x - g_pet.x) / 4, -8, 8);
        if (s_stroke > 24) { s_moved = true; mood(M_PET, 25); }
        if (s_stroke > 90) {
          s_stroke = 25;
          part(P_HEART, x, y - 14, rnd(20) - 10, -34, 30, RGB(3, 0, 1));
          need_add(&g_save.fun, 15);
          sfx(S_HEART);
          buzz(15);
        }
      }
      px0 = x;
      py0 = y;
      break;
    }
    case TouchEvent_Liftoff:
      if (on_btn >= 0) {
        if (hit_button(x, y) == on_btn) activate(on_btn);
      } else if (on_pet) {
        if (g_save.sleeping) { s_yawn = 25; pet_poke(&g_pet, 10); }
        else if (!s_moved) tickle();
      } else if (!g_save.sleeping) {
        GPoint b = bubble_pos();
        if (s_say >= 0 && abs(x - b.x) < 24 && abs(y - b.y) < 24) activate(s_say);
        else if (y > H / 2) s_target = clamp(x, PET_MIN, PET_MAX);
        else pet_hop(&g_pet, 80);
      }
      break;
  }
}

static void home_button(ButtonId b) {
  if (g_save.sleeping) s_cursor = 5;
  else if (b == BUTTON_ID_UP) s_cursor = (s_cursor + N_BTN - 1) % N_BTN;
  else if (b == BUTTON_ID_DOWN) s_cursor = (s_cursor + 1) % N_BTN;
  if (b == BUTTON_ID_SELECT) activate(s_cursor);
}

const Scene SCENE_HOME = {RESOURCE_ID_BG_ROOM, home_enter, home_tick, home_draw, NULL, home_touch, home_button};

// ---------------------------------------------------------------------------
// Hats, earned with stars. December gives the Santa hat to everyone.
// ---------------------------------------------------------------------------
static int s_hat;

static bool hat_open(int h) {
  time_t t = time(NULL);
  return g_save.stars >= HAT_PRICE[h] || (h == 7 && localtime(&t)->tm_mon == 11);
}

static void hats_enter(void) {
  pet_place(CX, H * 82 / 100);
  s_hat = g_save.hat;
}

static void hats_tick(void) {
  pet_idle();
  if (s_mood_t > 0) { s_mood_t--; g_pet.eye = EYE_HAPPY; g_pet.mouth = MO_OPEN; g_pet.arm_l = g_pet.arm_r = ARM_UP; }
}

static void hats_draw(void) {
  bg(&g_bg, 0, H);
  pet_draw(&g_pet);
  int ax = ROUND ? 24 : 14, y = H * 56 / 100, k = g_t % 20 < 10 ? 2 : 0;
  for (int s = -1; s <= 1; s += 2) {
    int x = CX + s * (CX - ax + k);
    tri(GPoint(x - s * 10, y - 17), GPoint(x - s * 10, y + 17), GPoint(x + s * 10, y), BLACK);
    tri(GPoint(x - s * 7, y - 11), GPoint(x - s * 7, y + 11), GPoint(x + s * 6, y), RGB(3, 3, 0));
  }
  if (!hat_open(s_hat)) {
    int by = ROUND ? 44 : 32;
    for (int i = -24; i <= 24; i++) hline(CX - 62, CX + 62, by + i, abs(i) > 21 ? BLACK : RGB(3, 3, 2));
    hat_draw(s_hat, CX - 32, by, 230, RGB(1, 1, 1));
    icon(IC_STAR, CX + 10, by, 200, NONE);
  }
}

static void hats_text(GContext *ctx) {
  if (!hat_open(s_hat)) number_text(ctx, HAT_PRICE[s_hat], CX + 40, ROUND ? 42 : 30);
}

static void hats_step(int d) {
  s_hat = (s_hat + d + HAT_COUNT) % HAT_COUNT;
  if (hat_open(s_hat)) {
    g_save.hat = g_pet.hat = s_hat;
    s_mood_t = 25;
    pet_hop(&g_pet, 60);
    sfx(S_BOOP);
  } else {
    sfx(S_TICK);
  }
  buzz(15);
}

static void hats_touch(TouchEventType t, int x, int y) {
  look_at(x, y);
  if (t == TouchEvent_Touchdown) hats_step(x < CX ? -1 : 1);
}
static void hats_button(ButtonId b) {
#ifdef KEITJE_TEST
  if (b == BUTTON_ID_SELECT) { g_save.type = g_pet.type = g_save.type % 4 + 1; return; }
#endif
  if (b == BUTTON_ID_SELECT) go(SC_HOME);
  else hats_step(b == BUTTON_ID_UP ? -1 : 1);
}

const Scene SCENE_HATS = {RESOURCE_ID_BG_ROOM, hats_enter, hats_tick, hats_draw, hats_text, hats_touch, hats_button};

// ---------------------------------------------------------------------------
// How is he? One bar per need, and below them how close he is to growing (or
// to the next hat). Tapping a row goes straight to what helps.
// ---------------------------------------------------------------------------
#define ST_ROWS 6
#define ST_X (ROUND ? 46 : 8)
#define ST_Y (ROUND ? 34 : 8)
#define ST_H (ROUND ? 32 : 35)
static const uint8_t ST_ICON[5] = {IC_FOOD, IC_SING, IC_JUMP, IC_BATH, IC_MOON};
static const uint8_t ST_SCENE[5] = {SC_EAT, SC_SING, SC_JUMP, SC_BATH, SC_HOME};
static int s_strow;

static void status_enter(void) {
  pet_place(CX, H * 60 / 100);
  s_strow = 0;
}
static void status_tick(void) {}

static void status_bar(int y, int pct, col c) {
  int x = ST_X + 10, w = W - 2 * ST_X - 50, full = (w - 4) * clamp(pct, 0, 100) / 100;
  rect(x + 1, y - 10, w - 2, 20, BLACK);
  rect(x, y - 9, w, 18, BLACK);
  rect(x + 2, y - 8, w - 4, 16, RGB(1, 1, 1));
  rect(x + 2, y - 8, full, 16, c);
  rect(x + 2, y - 7, full, 3, WHITE);
}

static void status_draw(void) {
  bg(&g_bg, 0, H);
  int w = W - 2 * ST_X, h = ST_ROWS * ST_H + 2;
  rect(ST_X - 2, ST_Y - 2, w + 4, h + 4, BLACK);
  rect(ST_X, ST_Y, w, h, RGB(3, 3, 2));
  const int16_t v[5] = {g_save.food, g_save.fun, g_save.move, g_save.clean, g_save.energy};
  for (int i = 0; i < ST_ROWS; i++) {
    int y = ST_Y + 1 + i * ST_H + ST_H / 2, ix = W - ST_X - 20;
    if (g_btn_mode && i == s_strow) rect(ST_X, y - ST_H / 2, w, ST_H, RGB(3, 3, 0));
    if (i < 5) {
      bool low = v[i] < 450;  // the same line as the thought bubble
      icon(ST_ICON[i], ix + (low ? sin_s(g_t * 6000, 3) : 0), y, 256, NONE);
      status_bar(y, v[i] / 10, low ? RGB(3, 0, 0) : v[i] < 700 ? RGB(3, 2, 0) : RGB(0, 3, 0));
    } else {
      rect(ST_X, y - ST_H / 2, w, 2, BLACK);
      int need = goal();
      if (g_save.stage != ST_GROWN) {  // who will he become?
        ell(ix, y + 1, 14, 13, RGB(0, 0, 1));
        for (int s = -1; s <= 1; s += 2) ell(ix + s * 5, y, 2, 3, WHITE);
      } else if (need) {
        hat_draw(next_hat(), ix, y - 2, 170, RGB(0, 0, 1));
      } else {
        icon(IC_STAR, ix, y, 256, NONE);
      }
      status_bar(y, need ? g_save.stars * 100 / need : 100, RGB(1, 2, 3));
    }
  }
}

static void status_text(GContext *ctx) {
  char b[16];
  int need = goal(), wait = hours_left(), y = ST_Y + 1 + 5 * ST_H + ST_H / 2;
  if (wait) snprintf(b, sizeof(b), "%d h", wait);
  else if (need) snprintf(b, sizeof(b), "%d / %d", g_save.stars, need);
  else snprintf(b, sizeof(b), "%d", g_save.stars);
  graphics_context_set_text_color(ctx, wait || !need || g_save.stars * 2 >= need ? GColorBlack : GColorWhite);
  graphics_draw_text(ctx, b, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(ST_X + 10, y - 13, W - 2 * ST_X - 50, 22), GTextOverflowModeFill, GTextAlignmentCenter, NULL);
}

static void status_go(int i) {
  sfx(S_BOOP);
  go(i < 5 && !is_bedtime() ? ST_SCENE[i] : SC_HOME);
}
static void status_touch(TouchEventType t, int x, int y) {
  if (x < BLIND_X && y < ST_Y) return;  // height unknown: better nothing than the wrong row
  if (t == TouchEvent_Touchdown) status_go(clamp((y - ST_Y) / ST_H, 0, 5));
}
static void status_button(ButtonId b) {
  if (b == BUTTON_ID_SELECT) status_go(s_strow);
  else s_strow = (s_strow + (b == BUTTON_ID_UP ? ST_ROWS - 1 : 1)) % ST_ROWS;
}

const Scene SCENE_STATUS = {RESOURCE_ID_BG_ROOM, status_enter, status_tick, status_draw, status_text, status_touch, status_button};

// ---------------------------------------------------------------------------
// Settings, for the grown-ups: hold SELECT in the room
// ---------------------------------------------------------------------------
enum { T_SOUND, T_VIBES, T_BED, T_NEW, T_OFF, T_ON, T_SOFT, T_NORMAL, T_LOUD, T_SURE, T_COUNT };
static const char *const TR[][T_COUNT] = {
  {"Sound", "Vibration", "Bedtime", "New egg", "off", "on", "soft", "normal", "loud", "sure?"},
  {"Geluid", "Trillen", "Bedtijd", "Nieuw ei", "uit", "aan", "zacht", "normaal", "luid", "zeker?"},
  {"Son", "Vibration", "Dodo", "Nouvel œuf", "non", "oui", "doux", "normal", "fort", "sûr ?"},
  {"Ton", "Vibration", "Schlaf", "Neues Ei", "aus", "an", "leise", "normal", "laut", "sicher?"},
  {"Sonido", "Vibración", "Dormir", "Huevo nuevo", "no", "sí", "suave", "normal", "alto", "¿sí?"},
};
static int s_row;
static bool s_sure;

static const char *tr(int k) {
  const char *l = i18n_get_system_locale();
  int i = !strncmp(l, "nl", 2) ? 1 : !strncmp(l, "fr", 2) ? 2 : !strncmp(l, "de", 2) ? 3 : !strncmp(l, "es", 2) ? 4 : 0;
  return TR[i][k];
}

#define ROW_H 46
#define ROW_Y ((H - 4 * ROW_H) / 2)

static void set_enter(void) {
  pet_place(CX, H * 60 / 100);
  s_row = 0;
  s_sure = false;
}
static void set_tick(void) {}

static void set_draw(void) {
  rect(0, 0, W, H, RGB(0, 0, 1));
  for (int i = 0; i < 4; i++) {
    int m = ROUND ? 34 : 6;
    rect(m, ROW_Y + i * ROW_H + 2, W - 2 * m, ROW_H - 4, i == s_row ? RGB(3, 2, 0) : RGB(0, 1, 2));
  }
}

static void set_text(GContext *ctx) {
  GFont f = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  char bed[8];
  snprintf(bed, sizeof(bed), "%d:00", g_save.bed);
  const char *v[4] = {tr(g_volume == 0 ? T_OFF : T_SOFT + g_volume - 1), tr(g_vibes ? T_ON : T_OFF),
                      g_save.bed ? bed : tr(T_OFF), s_sure ? tr(T_SURE) : ""};
  for (int i = 0; i < 4; i++) {
    int m = ROUND ? 42 : 14, y = ROW_Y + i * ROW_H + 6;
    graphics_context_set_text_color(ctx, i == s_row ? GColorBlack : GColorWhite);
    graphics_draw_text(ctx, tr(i), f, GRect(m, y, W - 2 * m, 30), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    graphics_draw_text(ctx, v[i], f, GRect(m, y, W - 2 * m, 30), GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
  }
}

static void set_change(void) {
  switch (s_row) {
    case 0: g_volume = (g_volume + 1) & 3; break;
    case 1: g_vibes = !g_vibes; buzz(60); break;
    case 2: g_save.bed = !g_save.bed ? 19 : g_save.bed >= 22 ? 0 : g_save.bed + 1; break;
    case 3:
      if (s_sure) {
        save_new_egg();
        go(SC_EGG);
        return;
      }
      s_sure = true;
      return;
  }
  s_sure = false;
  sfx(S_BOOP);
  save_store();
}

static void set_touch(TouchEventType t, int x, int y) {
  if (t != TouchEvent_Touchdown || y < ROW_Y || y >= ROW_Y + 4 * ROW_H) return;
  int r = (y - ROW_Y) / ROW_H;
  if (r != s_row) s_sure = false;
  s_row = r;
  set_change();
}
static void set_button(ButtonId b) {
  if (b == BUTTON_ID_SELECT) { set_change(); return; }
  s_sure = false;
  s_row = (s_row + (b == BUTTON_ID_UP ? 3 : 1)) % 4;
}

const Scene SCENE_SETTINGS = {0, set_enter, set_tick, set_draw, set_text, set_touch, set_button};
