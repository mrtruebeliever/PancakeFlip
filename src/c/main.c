#include "game.h"
#include "glance.h"
#include "player.h"

// ---------------------------------------------------------------------------
// Pancake Flip - for the Pebble Time 2 (emery) and Pebble Round 2 (gabbro).
// Pour, bake, flip with a real flick of the wrist, decorate, feed a guest.
//
// main.c   clock, input, scenes, title, options, saving, particles, words
// stove.c  pouring, baking, flying        plate.c  guests, toppings, eating
// chef.c   the characters                 cake.c   pancakes and syrup
// flip.c   finds the wrist flick          rules.c  baking, orders, points
//          (these two run on a computer too, see tools/test)
// ---------------------------------------------------------------------------
Save g_save;
Game G;
int g_t;

static Window *s_window;
static Layer *s_layer;
static AppTimer *s_timer;
static int s_idle, s_menu, s_row;
static uint32_t s_last;
static bool s_loaded;                // a scene is loaded

#define PK_SAVE 1
#define SAVE_VER 1

void save_store(void) {
  g_save.volume = g_volume;
  g_save.vibes = g_vibes;
  persist_write_data(PK_SAVE, &g_save, sizeof(g_save));
}
static void save_load(void) {
  if (persist_read_data(PK_SAVE, &g_save, sizeof(g_save)) != (int)sizeof(g_save) || g_save.ver != SAVE_VER)
    g_save = (Save){.ver = SAVE_VER, .volume = 2, .vibes = 1, .wrist = FLIP_NORMAL};
  if (g_save.wrist > FLIP_HARD) g_save.wrist = FLIP_NORMAL;
  if (!open_pan(g_save.pan % N_SHAPES, g_save.stars)) g_save.pan = SH_ROUND;
  g_save.pan %= N_SHAPES;
  g_volume = g_save.volume & 3;
  g_vibes = g_save.vibes;
}

// ---------------------------------------------------------------------------
// Particles
// ---------------------------------------------------------------------------
#define N_PARTS 90
static struct { int x, y; int16_t vx, vy; uint8_t kind, life, full; col c; } s_part[N_PARTS];
static int s_part_at;

void part(PartKind k, int x, int y, int vx, int vy, int life, col c) {
  s_part_at = (s_part_at + 1) % N_PARTS;
  s_part[s_part_at].x = x * 16; s_part[s_part_at].y = y * 16;
  s_part[s_part_at].vx = vx; s_part[s_part_at].vy = vy;
  s_part[s_part_at].kind = k; s_part[s_part_at].c = c;
  s_part[s_part_at].life = s_part[s_part_at].full = life;
}
void parts_clear(void) { memset(s_part, 0, sizeof(s_part)); }
void parts_tick(void) {
  for (int i = 0; i < N_PARTS; i++) {
    if (!s_part[i].life) continue;
    s_part[i].life--;
    s_part[i].x += s_part[i].vx;
    s_part[i].y += s_part[i].vy;
    switch (s_part[i].kind) {
      case P_CRUMB: case P_DROP: s_part[i].vy += 5; break;
      case P_CONFETTI: s_part[i].vy += s_part[i].vy < 24 ? 3 : 0; s_part[i].vx = s_part[i].vx * 15 / 16; break;
      case P_STEAM: case P_SMOKE: s_part[i].vx += sin_s(g_t * 1500 + i * 9000, 2); break;
      case P_SPARK: s_part[i].vy += 2; break;
      default: break;
    }
  }
}
void parts_draw(int cam) {
  for (int i = 0; i < N_PARTS; i++) {
    int l = s_part[i].life, f = s_part[i].full;
    if (!l) continue;
    int x = s_part[i].x / 16, y = s_part[i].y / 16 + cam;
    switch (s_part[i].kind) {
      case P_CRUMB: rect(x - 1, y - 1, 4, 4, INK); rect(x, y, 2, 2, s_part[i].c); break;
      case P_DROP: rect(x, y, 2, 2, s_part[i].c); break;
      case P_STEAM: puff(x, y, U(4) + (f - l) / 4, 1 + l * 7 / f, WHITE); break;
      case P_SMOKE: puff(x, y, U(5) + (f - l) / 3, 2 + l * 11 / f, s_part[i].c); break;
      case P_SPARK: { int r = l > f / 2 ? 4 : 2; rect(x - r, y, 2 * r + 1, 1, s_part[i].c); rect(x, y - r, 1, 2 * r + 1, s_part[i].c); rect(x - 1, y - 1, 3, 3, WHITE); break; }
      case P_HEART: heart(x + sin_s(l * 3000, 4), y, U(l > f - 5 ? 4 : 6), s_part[i].c, INK); break;
      case P_STAR: poly_star(x, y, U(6), l * 1500, s_part[i].c, INK); break;
      case P_CONFETTI: { int w = abs(sin_s(l * 5000 + i * 7000, 4)); rect(x - w / 2, y, w + 1, 4, s_part[i].c); break; }
    }
  }
}

// ---------------------------------------------------------------------------
// Big words
// ---------------------------------------------------------------------------
static const char *s_word;
static int s_word_t;
static col s_word_c;
int32_t speech(const char *s, col c) { s_word = s; s_word_c = c; s_word_t = 0; return 0; }

static void word_draw(void) {
  if (!s_word || s_word_t > 40) return;
  static const uint8_t POP[] = {40, 80, 112, 122, 116, 106, 98, 98, 100};
  int k = s_word_t < 9 ? POP[s_word_t] : 100, h = U(27) * k / 100, room = PBL_IF_ROUND_ELSE(W - 84, W - 14);
  int full = text_w(s_word, U(27));
  if (full > room) h = h * room / full;
  if (text_w(s_word, h) > room) h = h * room / text_w(s_word, h);
  if (s_word_t > 36) h = h * (41 - s_word_t) / 5;
  if (h < 7) return;
  int y = G.scene == SC_STOVE && stove_cam() > 60 ? H / 2 - U(4) : PBL_IF_ROUND_ELSE(42, 26);   // not over the lamp
  text(s_word, CX, y - h / 2 + U(6) - s_word_t / 4, h, s_word_c, INK, 2);
}

// ---------------------------------------------------------------------------
// Scenes
// ---------------------------------------------------------------------------
#define WIPE 9
static int s_wipe;                   // 1..WIPE closing, then opening to 2 * WIPE
static Scene s_next;
static int s_level_x, s_level_y;     // Q4
static bool s_new_level;

bool changing(void) { return s_wipe != 0; }
void go(Scene s) {
  if (s_wipe && s_wipe <= WIPE) return;
  s_next = s;
  s_wipe = 1;
  G.held = false;
}

static void leave(void) {
  if (!s_loaded) return;
  if (G.scene == SC_PLATE || G.scene == SC_COUNTER || G.scene == SC_DAY || G.scene == SC_OVER || G.scene == SC_NEW) plate_leave();
  else stove_leave();
}
static void enter(Scene s) {
  leave();
  snd_stop();
  s_loaded = true;
  G.scene = s;
  G.t = 0;
  s_word = NULL;
  s_new_level = true;
  parts_clear();
  switch (s) {
    case SC_TITLE: case SC_OPTIONS: stove_enter(true); sfx(S_TITLE); break;
    case SC_STOVE: stove_enter(false); break;
    case SC_COUNTER: case SC_PLATE: plate_enter(); break;
    case SC_DAY: case SC_OVER: guest_load(G_CHEF); break;
    case SC_NEW: { int id, k = unlock_kind(&id); if (k == 0) guest_load(id); break; }
  }
#ifdef GAME_TEST
  APP_LOG(APP_LOG_LEVEL_INFO, "scene %d day %d nr %d hearts %d score %d stars %d combo %d last %d%% heap free %d", s, g_save.day, g_save.nr, g_save.hearts, (int)g_save.score, g_save.stars, g_save.combo, G.result.quality, (int)heap_bytes_free());
#endif
}

static int unlock_nr(void) {         // the first thing opened since bank
  for (int i = 0; i < N_UNLOCKS; i++) if (UNLOCKS[i].stars > G.bank && UNLOCKS[i].stars <= g_save.stars) return i;
  if (G.bank < 100 && g_save.stars >= 100) return N_UNLOCKS;   // the golden pan
  return -1;
}
int unlock_kind(int *id) {
  int i = unlock_nr();
  if (i < 0) return -1;
  if (i == N_UNLOCKS) { *id = SH_GOLD; return 2; }
  *id = UNLOCKS[i].id;
  return UNLOCKS[i].kind;
}

static void new_round(void) {
  G.n_cakes = 0;
  memset(G.put, 0, sizeof(G.put));
  G.lost_guest = false;
  int last = G.order.guest;
  if (G.mode == M_FREE) {
    memset(&G.order, 0, sizeof(G.order));
    // the chef tastes the first one himself
    if (g_save.cakes) do G.order.guest = rnd(N_GUESTS); while (G.order.guest == last || !open_guest(G.order.guest, g_save.stars));
    G.order.tone = TONE_GOLD;
    go(SC_STOVE);
  } else {
    order_make(&G.order, g_save.day, g_save.nr, g_save.stars, last);
    G.left = G.order.patience;
    go(SC_COUNTER);
  }
}

static void start(Mode m) {
  G.mode = m;
  g_save.mode = m;
  G.bank = g_save.stars;
  G.day_stars = 0;
  if (m == M_ORDERS && (!g_save.day || !g_save.hearts)) {
    g_save.day = 1; g_save.nr = 0; g_save.hearts = 3; g_save.combo = 0; g_save.score = 0;
  }
  else if (m == M_ORDERS && g_save.nr >= day_guests(g_save.day)) {   // left on the screen between two days
    if (g_save.day < 99) g_save.day++;
    g_save.nr = 0; g_save.hearts = clamp(g_save.hearts + 1, 1, 3);
  }
  new_round();
}

// A round is over (or a scene in between): what comes now?
void next_guest(void) {
  if (changing()) return;
  if (g_save.score > g_save.high) g_save.high = g_save.score;
  if (unlock_nr() >= 0) { save_store(); go(SC_NEW); return; }
  if (G.mode == M_FREE) { save_store(); new_round(); return; }
  G.lost_guest = false;
  g_save.nr++;
  if (!g_save.hearts) { save_store(); go(SC_OVER); return; }
  bool done = g_save.nr >= day_guests(g_save.day);
  save_store();
  if (done) go(SC_DAY); else new_round();
}

void guest_leaves(void) {
  if (changing()) return;
  G.lost_guest = true;
  if (g_save.hearts) g_save.hearts--;
  g_save.combo = 0;
  buzz(200);
  go(SC_COUNTER);
}

static void after_day(void) {
  if (changing()) return;
  if (g_save.day < 99) g_save.day++;
  g_save.nr = 0;
  g_save.hearts = clamp(g_save.hearts + 1, 1, 3);
  G.day_stars = 0;
  save_store();
  new_round();
}
static void after_over(void) {
  if (changing()) return;
  g_save.day = 0;
  save_store();
  go(SC_TITLE);
}
static void after_new(void) {
  if (changing()) return;
  int i = unlock_nr();
  if (i >= 0) G.bank = i == N_UNLOCKS ? 100 : UNLOCKS[i].stars;
  if (unlock_nr() >= 0) { go(SC_NEW); return; }
  next_guest();
}

// ---------------------------------------------------------------------------
// Title, options, in-between screens
// ---------------------------------------------------------------------------
#define N_OPTIONS 4
static void option_text(int row, const char **name, char *val, int n) {
  static const char *const WR[] = {"OFF", "EASY", "NORMAL", "HARD"}, *const PAN[] = {"ROUND", "HEART", "CAT", "GOLD"};
  switch (row) {
    case 0: *name = "SOUND"; if (g_volume) snprintf(val, n, "%d", g_volume); else snprintf(val, n, "OFF"); break;
    case 1: *name = "BUZZ"; snprintf(val, n, "%s", g_vibes ? "ON" : "OFF"); break;
    case 2: *name = "WRIST"; snprintf(val, n, "%s", WR[g_save.wrist & 3]); break;
    default: *name = "PAN"; snprintf(val, n, "%s", PAN[g_save.pan & 3]); break;
  }
}
static void option_change(void) {
  switch (s_row) {
    case 0: g_volume = (g_volume + 1) % 4; if (!g_volume) snd_stop(); break;
    case 1: g_vibes = !g_vibes; buzz(60); break;
    case 2: g_save.wrist = (g_save.wrist + 1) % 4; flip_level(g_save.wrist); break;
    default: do g_save.pan = (g_save.pan + 1) % N_SHAPES; while (!open_pan(g_save.pan, g_save.stars)); break;
  }
  sfx(S_MENU);
  save_store();
}

static void logo(int y) {
  int k = clamp(G.t * 9, 0, 100), over = G.t < 24 ? sin_s(G.t * 5200, 12) * (24 - G.t) / 24 : 0;
  const int big = PBL_IF_ROUND_ELSE(27, 28);
  int h = big * (k + over) / 100;
  if (h < 8) return;
  text("PANCAKE", CX, y + (big - h) / 2, h, ORANGE, INK, 2);
  if (G.t < 10) return;
  int h2 = U(31) * clamp((G.t - 10) * 12, 0, 100) / 100;
  if (h2 >= 8) text("FLIP!", CX, y + U(31) + (U(31) - h2) / 2, h2, RGB(3, 1, 1), INK, 3);
}

static void pill(int cx, int y, int w, int h, col c) {
  for (int p = 0; p < 2; p++) {
    int g = p ? 0 : 3;
    ell(cx - w / 2 + h / 2, y + h / 2, h / 2 + g, h / 2 + g, p ? c : INK);
    ell(cx + w / 2 - h / 2, y + h / 2, h / 2 + g, h / 2 + g, p ? c : INK);
    rect(cx - w / 2 + h / 2, y - g, w - h, h + 2 * g + 1, p ? c : INK);
  }
  rect(cx - w / 2 + h / 2, y + 2, w - h, 2, WHITE);
}

static void arrow(int x, int y, int dir, col c) {
  tri(GPoint(x - 10, y + dir * -5), GPoint(x + 10, y + dir * -5), GPoint(x, y + dir * 9), INK);
  tri(GPoint(x - 6, y + dir * -3), GPoint(x + 6, y + dir * -3), GPoint(x, y + dir * 5), c);
}

static void title_draw(void) {
  static const char *const NAME[] = {"JUST BAKE", "ORDERS", "OPTIONS"};
  static const uint8_t ICON[] = {I_HEART, I_BELL, I_PAN};
  stove_draw();
  logo(PBL_IF_ROUND_ELSE(26, 7));
  int y = PBL_IF_ROUND_ELSE(H - 62, H - 38), h = U(27), w = U(PBL_IF_ROUND_ELSE(140, 164));
  pill(CX, y, w, h, s_menu == 2 ? RGB(2, 3, 3) : GOLDC);
  item(ICON[s_menu], CX - w / 2 + U(17), y + h / 2, 256);
  text(NAME[s_menu], CX + U(11), y + h / 2 - U(7), U(14), WHITE, INK, 0);
  int bx = PBL_IF_ROUND_ELSE(W - 34, W - 13), bob = g_t / 10 & 1;
  arrow(bx, PBL_IF_ROUND_ELSE(76, 78) - bob, -1, WHITE);
  arrow(bx, PBL_IF_ROUND_ELSE(178, 170) + bob, 1, WHITE);
  // three dots: which of the three
  for (int i = 0; i < 3; i++) ell(CX + (i - 1) * U(10), y + h + U(6), 3, 3, i == s_menu ? WHITE : INK);
}

static void options_draw(void) {
  stove_draw();
  darken(0, H);
  int y0 = PBL_IF_ROUND_ELSE(50, 34), rh = U(33);
  text("OPTIONS", CX, PBL_IF_ROUND_ELSE(20, 8), U(16), GOLDC, INK, 0);
  for (int i = 0; i < N_OPTIONS; i++) {
    const char *n;
    char v[10];
    option_text(i, &n, v, sizeof(v));
    int y = y0 + i * rh, w = PBL_IF_ROUND_ELSE(204, 184);
    pill(CX, y, w, U(24), i == s_row ? GOLDC : RGB(1, 2, 2));
    text_l(n, CX - w / 2 + U(13), y + U(6), U(12), WHITE, INK);
    text_l(v, CX + w / 2 - U(9) - text_w(v, U(12)), y + U(6), U(12), i == s_row ? ORANGE : RGB(2, 3, 3), INK);
  }
  // all stars so far, and the best score
  char b[16];
  int y = y0 + 4 * rh + U(10);
  poly_star(CX - U(62), y + U(5), U(9), 0, GOLDC, INK);
  snprintf(b, sizeof(b), "%d", g_save.stars);
  text_l(b, CX - U(48), y, U(12), WHITE, INK);
  snprintf(b, sizeof(b), "TOP %d", (int)g_save.high);
  text_l(b, CX - PBL_IF_ROUND_ELSE(U(16), U(4)), y, U(12), RGB(1, 3, 3), INK);
}

static void rays(int cx, int cy, col a, col b) {
  for (int y = 0; y < H; y++) hline(0, W - 1, y, a);
  for (int i = 0; i < 10; i++) {
    int32_t t = i * 6554 + g_t * 160;
    tri(GPoint(cx, cy), GPoint(cx + sin_s(t, 330), cy - cos_s(t, 330)), GPoint(cx + sin_s(t + 3277, 330), cy - cos_s(t + 3277, 330)), b);
  }
}

static void new_draw(void) {         // something new!
  int id = 0, k = unlock_kind(&id), cy = H / 2 + U(4);
  rays(CX, cy, RGB(1, 2, 3), RGB(2, 3, 3));
  int j = G.t % 20, up = j * (20 - j) * U(14) / 100;
  for (int i = 0; i < U(10); i++) { int w = isqrt(U(10) * U(10) - i * i) * 5; hdither(CX - w, CX + w, cy + U(50) + i / 2, RGB(0, 1, 2)); }
  if (k == 0) {
    Face f;
    face_calm(&f, CX, cy - up);
    f.sq += j < 2 || j > 18 ? -30 : 10;
    f.mouth = M_GRIN;
    f.eyes = E_HAPPY;
    guest_draw(&f, false);
  } else if (k == 1) item(id, CX, cy - up, U(900));
  else {
    Cake c;
    cake_new(&c, id, 3);
    c.done[0] = c.done[1] = 590;
    cake_front(&c, CX, cy - up, U(52), cos_s(0x3000 + sin_s(g_t * 700, 5000), 256) + 90, 220, U(12), 0);
  }
  text("NEW!", CX, PBL_IF_ROUND_ELSE(24, 10), U(30), GOLDC, INK, 3);
  parts_draw(0);
}

static void end_draw(void) {         // the day is done, or the kitchen closes
  bool over = G.scene == SC_OVER;
  int cy = PBL_IF_ROUND_ELSE(140, 122);
  rays(CX, cy, over ? RGB(1, 1, 2) : ORANGE, over ? RGB(1, 1, 3) : GOLDC);
  char b[24];
  snprintf(b, sizeof(b), over ? "CLOSED" : "DAY %d", g_save.day);
  text(b, CX, PBL_IF_ROUND_ELSE(18, 8), U(25), over ? RGB(2, 2, 3) : WHITE, INK, 2);
  Face f;
  int j = G.t % 18;
  face_calm(&f, CX, cy - (over ? 0 : j * (18 - j) * U(9) / 81));
  f.eyes = over ? (G.t < 50 ? E_SAD : E_HAPPY) : E_HAPPY;
  f.mouth = over && G.t < 50 ? M_SAD : M_GRIN;
  f.skew = over ? 0 : sin_s(G.t * 1820, 30);
  guest_draw(&f, false);
  int y = PBL_IF_ROUND_ELSE(192, 176);
  if (!over) {
    int max = day_guests(g_save.day) * 3;
    poly_star(CX - U(34), y + U(7), U(12), G.t * 200, GOLDC, INK);
    snprintf(b, sizeof(b), "%d/%d", G.day_stars > max ? max : G.day_stars, max);
    text_l(b, CX - U(16), y, U(16), WHITE, INK);
  } else {
    snprintf(b, sizeof(b), "DAY %d", g_save.day);
    text(b, CX, y - U(6), U(14), WHITE, INK, 0);
  }
  snprintf(b, sizeof(b), "%d", (int)g_save.score);
  bool best = g_save.score && g_save.score >= g_save.high;
  text(b, CX, y + U(22) - (over ? U(6) : 0), U(17), best && g_t / 6 & 1 ? RGB(3, 1, 2) : RGB(1, 3, 3), INK, best ? 2 : 0);
  if (over && best) text("BEST!", CX, y + U(20) + U(16), U(11), GOLDC, INK, 1);
  parts_draw(0);
}

static void pause_draw(void) {
  darken(0, H);
  text("PAUSE", CX, H / 2 - U(50), U(28), GOLDC, INK, 2);
  int y = H / 2 + U(14);
  // SELECT plays on, BACK goes to the title
  ell(CX + U(34), y, U(21), U(21), INK); ell(CX + U(34), y, U(19), U(19), RGB(0, 3, 0));
  tri(GPoint(CX + U(28), y - U(10)), GPoint(CX + U(28), y + U(10)), GPoint(CX + U(46), y), WHITE);
  ell(CX - U(34), y, U(21), U(21), INK); ell(CX - U(34), y, U(19), U(19), RED);
  tri(GPoint(CX - U(48), y - 1), GPoint(CX - U(20), y - 1), GPoint(CX - U(34), y - U(13)), WHITE);
  rect(CX - U(43), y - 1, U(19), U(11), WHITE); rect(CX - U(36), y + U(3), U(5), U(7), RED);
}

// ---------------------------------------------------------------------------
// The accelerometer: 100 samples a second for the wrist flick, and the tilt
// ---------------------------------------------------------------------------
static void accel_handler(AccelData *d, uint32_t n) {
  static uint64_t last;
  bool wait = G.paused || changing() || G.scene != SC_STOVE;
  for (uint32_t i = 0; i < n; i++) {
    int ms = last && d[i].timestamp > last ? clamp((int)(d[i].timestamp - last), 1, 60) : 10;
    last = d[i].timestamp;
    Flip f = flip_sample(d[i].x, d[i].y, d[i].z, d[i].did_vibrate, ms);
    if (f.hit) {
#ifdef GAME_TEST
      APP_LOG(APP_LOG_LEVEL_INFO, "wrist flip: power %d side %d", f.power, f.side);
#endif
      if (!wait && stove_busy()) s_idle = 0;       // a swinging arm is not a cook
      if (!wait) stove_flip(f.power, f.side, true);
    }
  }
}

#define FULL_TILT 420                // mg from level for a full tilt (25 degrees)
static void read_tilt(void) {
  int x, y;
  flip_level_tilt(&x, &y);
  if (s_new_level || (s_wipe && s_wipe > WIPE)) { s_new_level = false; s_level_x = x * 16; s_level_y = y * 16; }
  // follows slowly, so nobody has to keep still; at the plate slower, so the syrup runs on
  int follow = G.scene == SC_STOVE ? (stove_busy() ? 90 : 0) : 500;
  if (follow) { s_level_x += (x * 16 - s_level_x) / follow; s_level_y += (y * 16 - s_level_y) / follow; }
  G.tx = clamp((x - s_level_x / 16) * 256 / FULL_TILT, -256, 256);
  G.ty = clamp(-(y - s_level_y / 16) * 256 / FULL_TILT, -256, 256);
}

// ---------------------------------------------------------------------------
// The clock
// ---------------------------------------------------------------------------
static uint32_t now_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (uint32_t)s * 1000 + ms;
}

static void scene_tick(void) {
  G.t++;
  parts_tick();
  s_word_t++;
  switch (G.scene) {
    case SC_TITLE: case SC_OPTIONS: stove_tick(); break;
    case SC_STOVE: stove_tick(); break;
    case SC_COUNTER: case SC_PLATE: plate_tick(); break;
    case SC_NEW:
      if (G.t == 4) sfx(S_UNLOCK);
      if (G.t % 5 == 0) part(P_STAR, rnd(W), H + 8, rnd(20) - 10, -50 - rnd(50), 60, rnd(2) ? GOLDC : WHITE);
      if (G.t > SEC(5)) after_new();
      break;
    case SC_DAY:
      if (G.t == 4) sfx(S_FANFARE);
      if (G.t % 4 == 0) { static const col C[4] = {RED, RGB(1, 3, 3), RGB(3, 1, 2), WHITE}; part(P_CONFETTI, rnd(W), -4, rnd(20) - 10, 20, 110, C[rnd(4)]); }
      if (G.t > SEC(7)) after_day();
      break;
    case SC_OVER: if (G.t == 4) sfx(S_SAD); break;
  }
  // the guest is waiting
  if (G.mode == M_ORDERS && (G.scene == SC_STOVE || (G.scene == SC_PLATE && !plate_served())) && !changing()) {
    G.left -= G.ms;
    if (G.left <= 0) { G.left = 0; guest_leaves(); }
  }
}

static void tick(void *ctx) {
  uint32_t now = now_ms();
  G.ms = clamp((int)(now - s_last), 5, 70);
  s_last = now;
  s_idle++;
  if (!G.paused) {
    g_t++;
    g_wave = g_t;
    read_tilt();
#ifdef GAME_TEST
    robot();
    s_idle = 0;
#endif
    if (s_wipe) {
      if (s_wipe == WIPE) { enter(s_next); s_last = now_ms(); }   // loading does not count as time
      if (++s_wipe > 2 * WIPE) s_wipe = 0;
    }
    scene_tick();
  }
  if (g_t % 60 == 0 && !G.paused && s_idle < SEC(60)) light_enable_interaction();
  layer_mark_dirty(s_layer);
  if (s_idle > SEC(180)) { window_stack_pop_all(true); return; }   // nobody there: hand the watch back
  if (s_idle > SEC(70) && G.mode == M_ORDERS && G.scene != SC_TITLE && G.scene != SC_OPTIONS && !G.paused) { G.paused = true; snd_stop(); }
  s_timer = app_timer_register(clamp(TICK_MS - (int)(now_ms() - now), 2, TICK_MS), tick, NULL);
}

static void layer_update(Layer *layer, GContext *ctx) {
#ifdef GAME_PERF
  static int sum, frames, worst;
  uint32_t t0 = now_ms();
#endif
  if (!gfx_begin(ctx)) return;
  if (!s_loaded) for (int y = 0; y < H; y++) hline(0, W - 1, y, RGB(2, 1, 0));
  else switch (G.scene) {
    case SC_TITLE: title_draw(); break;
    case SC_OPTIONS: options_draw(); break;
    case SC_STOVE: stove_draw(); break;
    case SC_COUNTER: case SC_PLATE: plate_draw(); break;
    case SC_NEW: new_draw(); break;
    default: end_draw(); break;
  }
  word_draw();
  if (s_wipe) {
    int k = s_wipe <= WIPE ? WIPE - s_wipe : s_wipe - WIPE, r = k * k * (H * 7 / 10) / (WIPE * WIPE);
    iris(CX, H / 2, r + 5, INK);
    iris(CX, H / 2, r, ORANGE);
  }
  if (G.paused) pause_draw();
  gfx_end(ctx);
#ifdef GAME_PERF
  int took = now_ms() - t0;
  sum += took;
  if (took > worst) worst = took;
  if (++frames == 60) {
    APP_LOG(APP_LOG_LEVEL_INFO, "scene %d: %d ms to draw, worst %d, heap free %d", G.scene, sum / 60, worst, (int)heap_bytes_free());
    sum = frames = worst = 0;
  }
#endif
}

// Drawing takes long: the sound must not run dry meanwhile.
static void layer_paint(Layer *layer, GContext *ctx) {
  player_poll();
  layer_update(layer, ctx);
  player_poll();
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
static void resume(void) { stove_release(); G.paused = false; s_last = now_ms(); s_new_level = true; }

static void press(int b, bool down) {              // 0 up, 1 select, 2 down
  if (G.paused) { if (down && b == 1) resume(); return; }
  if (b == 1) G.held = down;
  if (changing()) { if (!down) G.held = false; return; }
  switch (G.scene) {
    case SC_TITLE:
      if (!down) return;
      if (b == 1) { sfx(S_GOLD); if (s_menu == 2) { G.scene = SC_OPTIONS; s_row = 0; } else start(s_menu); }
      else { s_menu = (s_menu + (b ? 1 : 2)) % 3; sfx(S_TICK); }
      break;
    case SC_OPTIONS:
      if (!down) return;
      if (b == 1) option_change(); else { s_row = (s_row + (b ? 1 : N_OPTIONS - 1)) % N_OPTIONS; sfx(S_TICK); }
      break;
    case SC_STOVE: stove_button(b, down); break;
    case SC_COUNTER: case SC_PLATE: plate_button(b, down); break;
    case SC_NEW: if (down && G.t > 20) after_new(); break;
    case SC_DAY: if (down && G.t > 20) after_day(); break;
    case SC_OVER: if (down && G.t > 30) after_over(); break;
  }
}

static void raw_down(ClickRecognizerRef r, void *ctx) {
  s_idle = 0;
  flip_press();
  press(click_recognizer_get_button_id(r) - BUTTON_ID_UP, true);
}
static void raw_up(ClickRecognizerRef r, void *ctx) {
  flip_press();
  press(click_recognizer_get_button_id(r) - BUTTON_ID_UP, false);
}
static void back_click(ClickRecognizerRef r, void *ctx) {
  s_idle = 0;
  flip_press();
  if (G.scene == SC_TITLE && !changing()) window_stack_pop(true);
  else if (G.scene == SC_OPTIONS) { G.scene = SC_TITLE; sfx(S_MENU); }
  else if (G.scene == SC_OVER) { G.paused = false; s_last = now_ms(); after_over(); }
  else if (G.paused) { G.paused = false; s_last = now_ms(); s_wipe = 0; save_store(); go(SC_TITLE); }
  else { G.paused = true; G.held = false; snd_stop(); }
}
static void click_config(void *ctx) {
  window_raw_click_subscribe(BUTTON_ID_UP, raw_down, raw_up, NULL);
  window_raw_click_subscribe(BUTTON_ID_SELECT, raw_down, raw_up, NULL);
  window_raw_click_subscribe(BUTTON_ID_DOWN, raw_down, raw_up, NULL);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click);
}

// Some Time 2 panels misread the height of touches in the left 46 pixels, so
// those only count where the height does not matter.
static void touch_handler(const TouchEvent *e, void *ctx) {
  s_idle = 0;
  int kind = e->type == TouchEvent_Touchdown ? 0 : e->type == TouchEvent_Liftoff ? 2 : 1, x = e->x, y = e->y;
  if (kind != 1) flip_press();
  if (kind == 0) light_enable_interaction();
  if (G.paused) { if (kind == 0 && x > CX) resume(); return; }
  if (kind != 1) G.held = kind == 0 && x >= 46;
  if (changing()) return;
  switch (G.scene) {
    case SC_TITLE:
      if (kind || x < 46) return;
      if (y > H - U(56)) press(1, true);
      else if (x > W - U(50)) press(y < H / 2 ? 0 : 2, true);
      break;
    case SC_OPTIONS: {
      int y0 = PBL_IF_ROUND_ELSE(50, 34), r = (y - y0) / U(33);
      if (!kind && x >= 46 && y >= y0 && r < N_OPTIONS) { s_row = r; option_change(); }
      break;
    }
    case SC_STOVE: stove_touch(kind, x, y); break;
    case SC_COUNTER: case SC_PLATE: plate_touch(kind, x, y); break;
    default: if (!kind) press(1, true);
  }
}

static void focus_handler(bool in_focus) {
  if (in_focus) return;
  if (G.scene != SC_TITLE && G.scene != SC_OPTIONS) G.paused = true;
  G.held = false;
  snd_stop();
}

#ifdef GAME_TEST
// Plays by itself, with small mistakes, to see every screen and look for leaks.
void robot(void) {
  static int wait, hold;
  if (hold && --hold == 0) press(1, false);
  if (wait-- > 0 || changing()) return;
  wait = 6;
  switch (G.scene) {
    case SC_TITLE: if (G.t > 60) start(GAME_TEST >= 100 ? M_FREE : M_ORDERS); break;
    case SC_STOVE: if (GAME_TEST != 14) stove_robot(&hold); break;   // 14: a lazy cook, to see guests leave
    case SC_PLATE: plate_robot(&hold); break;
    case SC_OVER: if (G.t > 200) after_over(); break;
    default: break;
  }
}
#endif

// ---------------------------------------------------------------------------
// App
// ---------------------------------------------------------------------------
static void init(void) {
  srand(time(NULL));
  save_load();
#ifdef GAME_TEST
  if (GAME_TEST > 1) { g_save.day = GAME_TEST; g_save.nr = 0; g_save.hearts = 3; g_save.stars = GAME_TEST >= 100 ? 0 : GAME_TEST < 5 ? 3 : 90; }
#endif
  flip_level(g_save.wrist);
  s_menu = g_save.mode == M_ORDERS;
  wall_load();
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, click_config);
  Layer *root = window_get_root_layer(s_window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, layer_paint);
  layer_add_child(root, s_layer);
  accel_data_service_subscribe(5, accel_handler);
  accel_service_set_sampling_rate(ACCEL_SAMPLING_100HZ);
  app_focus_service_subscribe(focus_handler);
  touch_service_subscribe(touch_handler, NULL);
  window_stack_push(s_window, true);
  s_last = now_ms();
  s_next = SC_TITLE;
  s_wipe = WIPE;                     // starts with the curtain closed
  s_timer = app_timer_register(TICK_MS, tick, NULL);
}

// The line under the name in the app menu.
static void glance_update(void) {
  char b[40] = "";
  if (g_save.day && g_save.hearts && (g_save.day > 1 || g_save.nr)) snprintf(b, sizeof(b), "Day %d is waiting", g_save.day);
  else if (g_save.high) snprintf(b, sizeof(b), "Best: %ld", (long)g_save.high);
  else if (g_save.stars) snprintf(b, sizeof(b), g_save.stars == 1 ? "%d star" : "%d stars", g_save.stars);
  glance_set(b);
}

static void deinit(void) {
  player_end();
  if (s_timer) app_timer_cancel(s_timer);
  touch_service_unsubscribe();
  app_focus_service_unsubscribe();
  accel_data_service_unsubscribe();
  save_store();
  glance_update();
  leave();
  bmp_free(&g_wall[0]);
  bmp_free(&g_wall[1]);
  bmp_free(&g_items);
  layer_destroy(s_layer);
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
