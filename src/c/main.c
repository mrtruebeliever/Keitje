#include "game.h"

// ---------------------------------------------------------------------------
// Keitje - a little creature that hatches from a pebble, for the Pebble Time 2
// (emery) and Pebble Round 2 (gabbro). Feed him, sing, dance, skip rope, wash
// him, put him to bed. He never dies and never gets angry.
//
// main.c    app frame: input, scenes, particles, stars, saving
// home.c    egg, room, sleeping, growing up, hats, settings
// games.c   eating, singing, dancing, skipping rope, bath
// pet.c     how Keitje looks and moves     gfx.c  frame-buffer drawing
// ---------------------------------------------------------------------------

static const Scene *const SCENES[SC_COUNT] = {
  [SC_EGG] = &SCENE_EGG, [SC_HOME] = &SCENE_HOME, [SC_EAT] = &SCENE_EAT, [SC_SING] = &SCENE_SING,
  [SC_DANCE] = &SCENE_DANCE, [SC_JUMP] = &SCENE_JUMP, [SC_BATH] = &SCENE_BATH, [SC_HATS] = &SCENE_HATS,
  [SC_STATUS] = &SCENE_STATUS, [SC_SETTINGS] = &SCENE_SETTINGS,
};

Save g_save;
Pet g_pet;
Bmp g_bg, g_foods, g_icons;
int g_t, g_tx, g_ty;
bool g_down, g_btn_mode;

static Window *s_window;
static Layer *s_layer;
static AppTimer *s_timer;
static SceneId s_scene, s_next;
static int s_iris;              // < 0 closing, > 0 opening, 0 = none
static uint32_t s_loaded_bg;
static int s_idle;              // ticks without input
static AppTimer *s_hold;        // runs while SELECT is held in the room
static int s_star_show;         // ticks the star counter stays visible

#define IRIS_TICKS 8

// ---------------------------------------------------------------------------
// Saving. Needs go down slowly while the app is closed, but never to zero.
// ---------------------------------------------------------------------------
#define PK_SAVE 1
#define SAVE_VER 1

void save_store(void) {
  g_save.last = time(NULL);
  g_save.volume = g_volume;
  g_save.vibes = g_vibes;
  persist_write_data(PK_SAVE, &g_save, sizeof(g_save));
}

void save_new_egg(void) {
  uint8_t bed = g_save.ver ? g_save.bed : 20;
  memset(&g_save, 0, sizeof(g_save));
  g_save.ver = SAVE_VER;
  g_save.bed = bed;
  g_save.food = 400;  // a newborn is hungry
  g_save.fun = g_save.clean = g_save.energy = g_save.move = 900;
  g_save.seed = rand();
  g_save.born = time(NULL);
}

static void needs_pass(int minutes) {
  bool z = g_save.sleeping;
  int m = clamp(minutes, 0, 60 * 24 * 7);
  #define DOWN(f, rate) g_save.f = clamp(g_save.f - m * (rate) / 2, g_save.f < 150 ? g_save.f : 150, 1000)
  DOWN(food, z ? 1 : 3);
  DOWN(fun, z ? 1 : 3);
  DOWN(move, z ? 1 : 3);
  DOWN(clean, z ? 1 : 2);
  if (z) g_save.energy = clamp(g_save.energy + m * 5, 0, 1000);
  else DOWN(energy, 2);
  if (m > 45) g_save.fat = 0;
}

static void save_load(void) {
  // an older, shorter save is fine: only the fields it lacks get a start value
  g_save.move = 700;
  if (persist_read_data(PK_SAVE, &g_save, sizeof(g_save)) < (int)offsetof(Save, move) || g_save.ver != SAVE_VER) {
    memset(&g_save, 0, sizeof(g_save));
    save_new_egg();
    return;
  }
  g_volume = g_save.volume;
  g_vibes = g_save.vibes;
  needs_pass(((int32_t)time(NULL) - (int32_t)g_save.last) / 60);
#ifdef KEITJE_TEST
  g_save.hatched = 1;
  g_save.stars = 95;
  g_save.song = 4;   // the endless round
  g_save.level = 4;
  g_save.stage = g_save.type ? ST_GROWN : ST_KID;  // the first start shows him growing up
  if (!g_save.type) { g_save.born -= 2 * 86400; g_save.count[CAT_DANCE] = 9; }
#endif
}

void need_add(int16_t *need, int v) { *need = clamp(*need + v, 0, 1000); }

static bool bedtime_at(time_t t) {
  if (!g_save.bed) return false;
  // whoever hatches an egg in the evening can still play with him
  int32_t age = (int32_t)t - (int32_t)g_save.born;
  if (age >= 0 && age < 3 * 3600) return false;
  int h = localtime(&t)->tm_hour;
  return h >= g_save.bed || h < 6;
}
bool is_bedtime(void) { return bedtime_at(time(NULL)); }

// ---------------------------------------------------------------------------
// The line under his name in the app menu. He gets hungry and sleepy while the game is
// closed, so the coming days are worked out when it closes: one slice for each change.
// ---------------------------------------------------------------------------
enum { D_SLEEPS, D_TIRED, D_FOOD, D_PLAY, D_MOVE, D_BATH, D_HAPPY, D_MISS, D_EGG, D_COUNT };
static const char *const DOING[][D_COUNT] = {
  {"Sleeping", "Sleepy", "Hungry", "Wants to play", "Wants to move", "Wants a bath", "Happy", "Misses you", "Ready to hatch"},
  {"Slaapt", "Moe", "Heeft honger", "Wil spelen", "Wil bewegen", "Wil in bad", "Blij", "Mist je", "Wil uitkomen"},
  {"Dort", "Fatigué", "A faim", "Veut jouer", "Veut bouger", "Veut un bain", "Content", "Tu lui manques", "Prêt à éclore"},
  {"Schläft", "Müde", "Hat Hunger", "Will spielen", "Will toben", "Will baden", "Glücklich", "Vermisst dich", "Will schlüpfen"},
  {"Duerme", "Tiene sueño", "Tiene hambre", "Quiere jugar", "Quiere moverse", "Quiere un baño", "Contento", "Te echa de menos", "Va a nacer"},
};

// What you would find if you opened the game at this moment (see lowest_need and home_enter).
static int doing_at(time_t now, int minutes) {
  if (!g_save.hatched) return D_EGG;
  Save keep = g_save;
  needs_pass(minutes);
  bool bed = bedtime_at(now + minutes * 60);
  int what = D_HAPPY, lo = 450;
  if (g_save.sleeping && (bed || g_save.energy <= 850)) what = D_SLEEPS;
  else if (bed || g_save.energy < 300) what = D_TIRED;
  else {
    const int16_t v[] = {g_save.food, g_save.fun, g_save.move, g_save.clean};
    for (int i = 0; i < 4; i++) if (v[i] < lo) { lo = v[i]; what = D_FOOD + i; }
  }
  g_save = keep;
  return what;
}

static void glance_add(AppGlanceReloadSession *session, int what, time_t until) {
  const char *l = i18n_get_system_locale();
  int i = !strncmp(l, "nl", 2) ? 1 : !strncmp(l, "fr", 2) ? 2 : !strncmp(l, "de", 2) ? 3 : !strncmp(l, "es", 2) ? 4 : 0;
  AppGlanceResult r = app_glance_add_slice(session, (AppGlanceSlice){
    .layout = {.icon = APP_GLANCE_SLICE_DEFAULT_ICON, .subtitle_template_string = DOING[i][what]}, .expiration_time = until});
  if (r != APP_GLANCE_RESULT_SUCCESS) APP_LOG(APP_LOG_LEVEL_ERROR, "glance: %d", (int)r);
}
static void glance_cb(AppGlanceReloadSession *session, size_t limit, void *ctx) {
  const int STEP = 15, DAYS = 2;
  time_t now = time(NULL);
  int what = doing_at(now, 0);
  if (what == D_EGG) { if (limit) glance_add(session, what, APP_GLANCE_SLICE_NO_EXPIRATION); return; }
  for (int m = STEP; limit > 1; m += STEP) {     // the last slice is for "Misses you"
    int next = m >= DAYS * 1440 ? D_MISS : doing_at(now, m);
    if (next == what) continue;
    glance_add(session, what, now + m * 60);
    limit--;
    what = next;
    if (what == D_MISS) break;
  }
  if (limit) glance_add(session, D_MISS, APP_GLANCE_SLICE_NO_EXPIRATION);
}

// ---------------------------------------------------------------------------
// Particles
// ---------------------------------------------------------------------------
typedef struct { uint8_t type; col c; int16_t x, y, vx, vy, life; } Part;
#define MAX_PARTS 40
static Part s_parts[MAX_PARTS];

void part(PartType t, int x, int y, int vx, int vy, int life, col c) {
  static int next;
  Part *p = &s_parts[next];
  next = (next + 1) % MAX_PARTS;
  *p = (Part){t, c, x * 16, y * 16, vx, vy, life};
}

void burst(PartType t, int x, int y, int n) {
  static const col C[] = {RGB(3, 3, 0), RGB(3, 0, 2), RGB(0, 3, 3), RGB(1, 3, 0), RGB(3, 2, 0), RGB(3, 3, 3)};
  int32_t a0 = rnd(0x10000);
  for (int i = 0; i < n; i++) {
    int32_t a = a0 + 0x10000 * i / n;
    int v = 30 + rnd(40);
    part(t, x, y, sin_s(a, v), -cos_s(a, v) - 20, 22 + rnd(12), t == P_HEART ? RGB(3, 0, 1) : C[i % 6]);
  }
}

void parts_clear(void) { memset(s_parts, 0, sizeof(s_parts)); }

static void parts_tick(void) {
  for (int i = 0; i < MAX_PARTS; i++) {
    Part *p = &s_parts[i];
    if (!p->life) continue;
    p->life--;
    p->x += p->vx;
    p->y += p->vy;
    switch (p->type) {
      case P_CRUMB: case P_STAR: case P_DROP: p->vy += 5; break;
      case P_BUBBLE: case P_ZZZ: p->vx = sin_s(p->life * 3000 + i * 9000, 12); break;
      case P_FLAME: p->vx = p->vx * 14 / 16; break;
      default: p->vx = p->vx * 14 / 16; if (p->vy < -16) p->vy += 2; break;
    }
  }
}

static void parts_draw(void) {
  static const char *const HEART[] = {".##.##.", "#######", "#######", ".#####.", "..###..", "...#..."};
  static const char *const NOTE[] = {"...##.", "...###", "...#.#", "...#..", ".###..", "####..", ".##..."};
  static const char *const STAR[] = {"...#...", "...#...", "#######", ".#####.", "..###..", ".##.##.", ".#...#."};
  static const char *const ZED[] = {"#####", "...#.", "..#..", ".#...", "#####"};
  for (int i = 0; i < MAX_PARTS; i++) {
    const Part *p = &s_parts[i];
    if (!p->life) continue;
    int x = p->x / 16, y = p->y / 16;
    const char *const *art = NULL;
    int n = 0;
    switch (p->type) {
      case P_HEART: art = HEART; n = 6; break;
      case P_NOTE: art = NOTE; n = 7; break;
      case P_STAR: art = STAR; n = 7; break;
      case P_ZZZ: art = ZED; n = 5; break;
      case P_CRUMB: rect(x - 2, y - 2, 4, 4, p->c); break;
      case P_DROP: rect(x - 1, y - 3, 2, 6, p->c); break;
      case P_BUBBLE: {
        int r = 3 + i % 4;
        ell(x, y, r, r, RGB(1, 2, 3));
        ell(x, y, r - 1, r - 1, RGB(2, 3, 3));
        rect(x - r / 2, y - r / 2, 2, 2, WHITE);
        break;
      }
      case P_FLAME: {
        int r = clamp(p->life / 2, 2, 8);
        ell(x, y, r, r, p->life > 10 ? RGB(3, 3, 0) : p->life > 5 ? RGB(3, 2, 0) : RGB(3, 0, 0));
        break;
      }
    }
    if (art) {
      int s = p->life > 5 ? 2 : 1;
      if (s == 2) {  // dark rim so it reads on any background
        bits(art, n, x + 1, y, s, BLACK);
        bits(art, n, x - 1, y, s, BLACK);
        bits(art, n, x, y + 1, s, BLACK);
        bits(art, n, x, y - 1, s, BLACK);
      }
      bits(art, n, x, y, s, p->c);
    }
  }
}

// ---------------------------------------------------------------------------
// Shared bits of screen
// ---------------------------------------------------------------------------
void icon(int n, int x, int y, int scale, col tint) {
  spr(&g_icons, n % 4 * 28, n / 4 * 28, 28, 28, x, y, scale, tint);
}

void button_disc(int ic, int x, int y, bool selected) {
  int bob = selected ? abs(sin_s(g_t * 2200, 3)) : 0;
  ell(x, y + 2, 18, 18, BLACK);
  ell(x, y - bob, 18, 18, BLACK);
  ell(x, y - bob, 16, 16, selected ? RGB(3, 3, 0) : RGB(3, 3, 2));
  icon(ic, x, y - bob, selected ? 250 : 215, NONE);
}

void number_text(GContext *ctx, int v, int x, int y) {
  char b[8];
  snprintf(b, sizeof(b), "%d", v);
  GFont f = fonts_get_system_font(FONT_KEY_LECO_26_BOLD_NUMBERS_AM_PM);
  static const int8_t D[][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2}, {1, 2}, {0, 0}};
  for (unsigned i = 0; i < ARRAY_LENGTH(D); i++) {
    graphics_context_set_text_color(ctx, i == ARRAY_LENGTH(D) - 1 ? GColorWhite : GColorBlack);
    graphics_draw_text(ctx, b, f, GRect(x - 50 + D[i][0], y - 16 + D[i][1], 100, 32),
                       GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
  }
}

void give_stars(int n, Cat cat) {
  if (n <= 0) return;
  g_save.stars = clamp(g_save.stars + n, 0, 9999);
  if (cat) g_save.count[cat] += n;
  s_star_show = 60;
}

bool counter_active(void) { return s_star_show > 0 && s_scene == SC_HOME; }

bool shaken(int mg) {
  static int last = 1000;
  AccelData a;
  if (accel_service_peek(&a) != 0) return false;
  int m = isqrt((int32_t)a.x * a.x + (int32_t)a.y * a.y + (int32_t)a.z * a.z);
  bool hit = m > mg && last <= mg;
  last = m;
  if (hit && s_scene == SC_JUMP) s_idle = 0;     // really jumping is playing too
  return hit;
}

// The end of a game: stars pop in one by one, then back to the room.
static int s_res_t, s_res_stars, s_res_num;

void result(int stars, int number) {
  if (s_res_t) return;
  s_res_t = 1;
  s_res_stars = clamp(stars, 1, 5);
  s_res_num = number;
}
bool result_active(void) { return s_res_t > 0; }

static void result_tick(void) {
  if (!s_res_t) return;
  s_res_t++;
  if (s_res_t % 8 == 0 && s_res_t / 8 <= s_res_stars) sfx(S_STAR);
  if (s_res_t == 8 * s_res_stars + 12) {
    sfx(S_FANFARE);
    burst(P_STAR, CX, H * 40 / 100, 14);
    buzz(60);
  }
  if (s_res_t > 8 * s_res_stars + 85) go(SC_HOME);
}

static void result_draw(void) {
  int y = H * 40 / 100, h = clamp(s_res_t * 5, 0, 24);
  for (int i = -h; i <= h; i++) hline(0, W, y + i, abs(i) > h - 3 ? RGB(3, 2, 0) : RGB(1, 0, 2));
  for (int i = 0; i < 5; i++) {
    int x = CX + (i - 2) * 34, t = s_res_t - 8 * (i + 1);
    if (h < 24) continue;
    icon(IC_STAR, x, y, 220, RGB(0, 0, 1));
    if (i < s_res_stars && t >= 0) icon(IC_STAR, x, y - (t < 6 ? 6 - t : 0), t < 6 ? 420 - t * 28 : 256, NONE);
  }
}

// ---------------------------------------------------------------------------
// Keitje at rest
// ---------------------------------------------------------------------------
static int s_blink, s_look_x, s_look_y;

void pet_place(int x, int y) {
  g_pet = (Pet){.x = x, .y = y, .sq = 256, .stage = g_save.stage, .type = g_save.type, .hat = g_save.hat, .fat = g_save.fat};
  s_look_x = s_look_y = 0;
  s_blink = 40;
}

void look_at(int x, int y) {
  s_look_x = clamp((x - g_pet.x) / 9, -7, 7);
  s_look_y = clamp((y - (g_pet.y - 35)) / 14, -5, 5);
}

void pet_idle(void) {
  Pet *p = &g_pet;
  if (--s_blink < 0) s_blink = 35 + rnd(70);
  p->eye = s_blink < 3 ? EYE_BLINK : g_save.energy < 300 && !g_down ? EYE_HALF : EYE_OPEN;
  p->mouth = MO_SMILE;
  p->arm_l = p->arm_r = ARM_DOWN;
  p->skin = SKIN_OWN;
  p->foot = 0;
  p->lean = p->lean * 3 / 4;
  if (!g_down && s_blink == 20) { s_look_x = rnd(11) - 5; s_look_y = rnd(5) - 2; }
  p->lx += (s_look_x > p->lx) - (s_look_x < p->lx);
  p->ly += (s_look_y > p->ly) - (s_look_y < p->ly);
}

// ---------------------------------------------------------------------------
// Scenes and frames
// ---------------------------------------------------------------------------
bool transitioning(void) { return s_iris != 0; }

void go(SceneId s) {
  if (s_iris < 0) return;
  s_next = s;
  s_iris = -IRIS_TICKS;
}

static void enter_scene(void) {
  snd_stop();
  parts_clear();
  s_res_t = 0;
  s_scene = s_next;
  g_t = 0;
  uint32_t res = SCENES[s_scene]->bg;
  if (res != s_loaded_bg || !g_bg.data) {
    bmp_free(&g_bg);
    if (res) bmp_load(&g_bg, res);
    s_loaded_bg = res;
  }
  SCENES[s_scene]->enter();
  save_store();
}

static void iris_draw(void) {
  int k = s_iris < 0 ? -s_iris : IRIS_TICKS - s_iris;  // 0 = closed
  int r = k * (H * 3 / 4) / IRIS_TICKS, cx = g_pet.x, cy = g_pet.y - 40;
  for (int y = 0; y < H; y++) {
    int dy = y - cy, w = abs(dy) < r ? isqrt(r * r - dy * dy) : -1;
    if (w < 0) {
      hline(0, W, y, BLACK);
    } else {
      hline(0, cx - w, y, BLACK);
      hline(cx + w, W, y, BLACK);
    }
  }
}

static void tick(void *ctx);

static uint32_t now_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (uint32_t)s * 1000 + ms;
}

// Frames are planned from a fixed clock, so drawing time does not slow the
// games down.
static void plan_frame(int ms) {
  static uint32_t due;
  uint32_t now = now_ms();
  due += ms;
  int wait = (int)(due - now);
  if (wait < 2 || wait > ms) { wait = clamp(wait, 2, ms); due = now + wait; }
  s_timer = app_timer_register(wait, tick, NULL);
}

#ifdef KEITJE_TOUCH
// Diagnosis: shows where the watch says the finger went down (red cross) and
// came up (blue cross), with the numbers, on top of the normal game.
static int16_t s_dbg[4], s_dbg_moves, s_dbg_taps;

static void touch_debug_draw(GContext *ctx) {
  static char b[48];
  if (!s_dbg_taps) return;
  for (int i = 0; i < 2; i++) {
    graphics_context_set_stroke_color(ctx, i ? GColorBlue : GColorRed);
    graphics_context_set_stroke_width(ctx, 3);
    int x = s_dbg[i * 2], y = s_dbg[i * 2 + 1];
    graphics_draw_line(ctx, GPoint(x - 9, y), GPoint(x + 9, y));
    graphics_draw_line(ctx, GPoint(x, y - 9), GPoint(x, y + 9));
  }
  snprintf(b, sizeof(b), "#%d  %d,%d > %d,%d  m%d", s_dbg_taps, s_dbg[0], s_dbg[1], s_dbg[2], s_dbg[3], s_dbg_moves);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, H / 2 - 62, W, 24), 0, GCornerNone);
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, b, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), GRect(0, H / 2 - 62, W, 22),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);
}
#endif

static void layer_update(Layer *layer, GContext *ctx) {
  const Scene *s = SCENES[s_scene];
  snd_poll();
#ifdef KEITJE_PERF
  static uint32_t sum;
  static int frames;
  uint32_t t0 = now_ms();
#endif
  if (!gfx_begin(ctx)) return;
  s->draw();
  if (s_res_t) result_draw();
  parts_draw();
  bool counter = counter_active();
  if (counter) icon(IC_STAR, CX - 24, H * 9 / 100 + 2, 256 + abs(sin_s(g_t * 3000, 30)), NONE);
  if (s_iris) iris_draw();
  gfx_end(ctx);
  snd_poll();
#ifdef KEITJE_PERF
  sum += now_ms() - t0;
  if (++frames == 100) {
    APP_LOG(APP_LOG_LEVEL_INFO, "scene %d: %d ms per frame", s_scene, (int)(sum / 100));
    sum = frames = 0;
  }
#endif
#ifdef KEITJE_TOUCH
  touch_debug_draw(ctx);
#endif
  if (s_iris) return;
  if (s->text) s->text(ctx);
  if (counter) number_text(ctx, g_save.stars, CX + 14, H * 9 / 100);
  if (s_res_t > 20 && s_res_num >= 0) number_text(ctx, s_res_num, CX, H * 40 / 100 - 44);
}

static void tick(void *ctx) {
  s_timer = NULL;
  snd_poll();
  s_idle++;
  static int minute;
  if (++minute >= 60000 / TICK_MS) {
    minute = 0;
    needs_pass(1);
  }
  if (s_iris < 0) {
    if (++s_iris == 0) {
      enter_scene();
      s_iris = IRIS_TICKS;
    }
  } else if (s_iris > 0) {
    s_iris--;
  }
  // singing along means listening without touching: keep the light on
  if (g_t % 50 == 0 && s_scene >= SC_EAT && s_scene <= SC_HATS && s_idle < 30 * 1000 / TICK_MS) light_enable_interaction();
  if (s_star_show) s_star_show--;
  SCENES[s_scene]->tick();
  g_t++;
  pet_physics(&g_pet);
  parts_tick();
  result_tick();
  layer_mark_dirty(s_layer);
  // nobody playing: slow down, then hand the watch back to save the battery
  if (s_idle > 5 * 60 * 1000 / TICK_MS / 2) {
    window_stack_pop_all(true);
    return;
  }
  plan_frame(s_idle > 45 * 1000 / TICK_MS && s_scene == SC_HOME ? 110 : TICK_MS);
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
static bool result_skip(void) {
  if (!s_res_t) return false;
  if (s_res_t > 8 * s_res_stars + 40) go(SC_HOME);  // not by a tap meant for the game
  return true;
}

static void touch_handler(const TouchEvent *e, void *ctx) {
  s_idle = 0;
  g_btn_mode = false;
#ifdef KEITJE_TOUCH
  if (e->type == TouchEvent_PositionUpdate) {
    s_dbg_moves++;
  } else {
    int i = e->type == TouchEvent_Touchdown ? 0 : 2;
    if (!i) { s_dbg_taps++; s_dbg_moves = 0; }
    s_dbg[i] = e->x;
    s_dbg[i + 1] = e->y;
    APP_LOG(APP_LOG_LEVEL_INFO, "touch #%d %s %d,%d moves %d scene %d", s_dbg_taps, i ? "up" : "down", e->x, e->y, s_dbg_moves, s_scene);
  }
#endif
  if (e->type == TouchEvent_Touchdown) {
    light_enable_interaction();
    g_down = true;
  } else if (e->type == TouchEvent_Liftoff) {
    g_down = false;
  }
  g_tx = e->x;
  g_ty = e->y;
  if (s_iris) return;
  if (e->type == TouchEvent_Touchdown && result_skip()) return;
  if (!s_res_t) SCENES[s_scene]->touch(e->type, e->x, e->y);
}

static void press(ButtonId b) {
  if (s_iris || result_skip()) return;
  SCENES[s_scene]->button(b);
}

static void held(void *ctx) {
  s_hold = NULL;
  if (s_scene == SC_HOME && !s_iris) go(SC_SETTINGS);
}

static void raw_down(ClickRecognizerRef r, void *ctx) {
  ButtonId b = click_recognizer_get_button_id(r);
  s_idle = 0;
  g_btn_mode = true;
#ifdef KEITJE_TOUCH
  APP_LOG(APP_LOG_LEVEL_INFO, "button %d scene %d", b, s_scene);
#endif
  // in the room SELECT acts on release, so holding it can open the settings
  if (b == BUTTON_ID_SELECT && s_scene == SC_HOME) s_hold = app_timer_register(600, held, NULL);
  else press(b);
}

static void raw_up(ClickRecognizerRef r, void *ctx) {
  if (click_recognizer_get_button_id(r) != BUTTON_ID_SELECT || !s_hold) return;
  app_timer_cancel(s_hold);
  s_hold = NULL;
  press(BUTTON_ID_SELECT);
}

static void back_click(ClickRecognizerRef r, void *ctx) {
  s_idle = 0;
  if (s_scene == SC_HOME || s_scene == SC_EGG) window_stack_pop(true);
  else go(SC_HOME);
}

static void click_config(void *ctx) {
  window_raw_click_subscribe(BUTTON_ID_UP, raw_down, raw_up, NULL);
  window_raw_click_subscribe(BUTTON_ID_SELECT, raw_down, raw_up, NULL);
  window_raw_click_subscribe(BUTTON_ID_DOWN, raw_down, raw_up, NULL);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click);
}

static void focus_handler(bool in_focus) {
  if (!in_focus) {
    snd_stop();
    if (s_timer) app_timer_cancel(s_timer);
    s_timer = NULL;
    g_down = false;
    if (s_hold) app_timer_cancel(s_hold);
    s_hold = NULL;
    save_store();
  } else {
    // a timed game would be out of step after a notification: start over
    if (s_scene == SC_DANCE && !s_iris && !s_res_t) go(SC_HOME);
    if (!s_timer) s_timer = app_timer_register(TICK_MS, tick, NULL);
  }
}

// ---------------------------------------------------------------------------
// App
// ---------------------------------------------------------------------------
static void init(void) {
  srand(time(NULL));
  save_load();
  bmp_load(&g_icons, RESOURCE_ID_ICONS);
  bmp_load(&g_hats, RESOURCE_ID_HATS);
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, click_config);
  Layer *root = window_get_root_layer(s_window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, layer_update);
  layer_add_child(root, s_layer);
  accel_data_service_subscribe(0, NULL);  // only for accel_service_peek
  app_focus_service_subscribe(focus_handler);
  touch_service_subscribe(touch_handler, NULL);
  window_stack_push(s_window, true);
  s_next = g_save.hatched ? SC_HOME : SC_EGG;
  enter_scene();
  s_iris = IRIS_TICKS;
  s_timer = app_timer_register(TICK_MS, tick, NULL);
}

static void deinit(void) {
  if (s_timer) app_timer_cancel(s_timer);
  snd_end();
  touch_service_unsubscribe();
  app_focus_service_unsubscribe();
  accel_data_service_unsubscribe();
  save_store();
  app_glance_reload(glance_cb, NULL);
  bmp_free(&g_bg);
  bmp_free(&g_foods);
  bmp_free(&g_icons);
  bmp_free(&g_hats);
  layer_destroy(s_layer);
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
