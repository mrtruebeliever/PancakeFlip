#include "game.h"

// The stove: pour, bake, flip, catch, slide onto the plate.
// The world is a bit higher than the screen: when a pancake flies high the
// camera goes up with it, past the shelves, to the lamp.

#define STOVE_H PBL_IF_ROUND_ELSE(92, 74)
#define COUNTER (H - STOVE_H)
#define PAN_Y (COUNTER + U(24))
#define CHEF_X CX
#define CHEF_Y (COUNTER - U(60))
#define CAM_MAX 120
#define LAMP_X (CX + U(46))
#define LAMP_Y (-U(44))
#define CAT_X (W - U(33))
#define CAT_Y (COUNTER - U(10))

// ---- feel of the flip ------------------------------------------------------
#define FLY_LOW U(78)            // height of the smallest flip
#define FLY_MORE U(158)          // extra for the hardest
#define FLY_MS 820               // time in the air, smallest
#define FLY_MS_MORE 800
#define SLOW_MO 165              // of 256: how much slower at the top
#define CATCH U(32)              // the pan catches this far beside its middle
// ----------------------------------------------------------------------------

typedef enum { PN_EMPTY, PN_POUR, PN_BAKE, PN_FLY, PN_STUCK, PN_HOP, PN_SLIDE } PanState;
typedef enum { ON_HEAD, ON_CAT, ON_LAMP } Place;
typedef struct {
  PanState st;
  Cake cake;
  int x, rx;                     // where it stands
  int off;                       // moved to catch
  int t;                         // ms in this state
  int prog;                      // flight, 0 .. 65536
  int high, half, land, power;
  bool wrist, dinged;
  Place place;
  int fx, fh, angle;             // the flying pancake: x, height above the pan, turned
  int sq, vsq;                   // squash of the pancake after landing, 256 = none
  int dip, vdip;                 // the pan goes down and springs back
} Pan;

static Pan s_pan[2];
static int s_n, s_sel;
static int s_cam;                 // Q4
static bool s_demo;
static int s_charge;              // UP held, ms; 0 = no
static Bmp s_stove, s_cat, s_lamp;
static int s_swing, s_vswing, s_hat, s_vhat, s_cat_awake, s_shake, s_wow_t;
static int s_touch_y;
static bool s_touching;

Bmp g_wall[2], g_items;

// ---------------------------------------------------------------------------
// Pictures that several scenes use
// ---------------------------------------------------------------------------
void wall_load(void) {
  bmp_load(&g_wall[0], RESOURCE_ID_WALL_TOP);
  bmp_load(&g_wall[1], RESOURCE_ID_WALL_BOTTOM);
  bmp_load(&g_items, RESOURCE_ID_ITEMS);
}

// The wall moves a little slower than the stove in front of it.
static int wall_up(int cam) { return cam * (2 * g_wall[0].h - COUNTER) / CAM_MAX; }
void wall_draw(int cam, int y1) {
  int hh = g_wall[0].h, first = 2 * hh - COUNTER - wall_up(cam);
  if (y1 > COUNTER + cam) first = 2 * hh - y1;             // a scene that shows more of the wall
  for (int y = 0; y < y1 && y < H; y++) {
    int r = clamp(first + y, 0, 2 * hh - 1);
    if (g_wall[0].data && g_wall[1].data) bmp_row(&g_wall[r / hh], r % hh, 0, y);
    else hline(0, W - 1, y, RGB(0, 2, 2));
  }
}
int item_of_top(int t) { return t; }        // the first ten cells are the toppings, in the same order
void item(int cell, int cx, int cy, int k) {
  int n = g_items.w / 8;
  sprz(&g_items, cell % 8 * n, cell / 8 * n, n, n, cx, cy, k, k, 0, false, NONE);
}

// A sign beside a button on the right.
void hint(int b, int cell, bool strong) {
  static const int16_t Y[3] = {PBL_IF_ROUND_ELSE(76, 52), PBL_IF_ROUND_ELSE(130, 112), PBL_IF_ROUND_ELSE(184, 172)};
  int x = PBL_IF_ROUND_ELSE(b == 1 ? W - 23 : W - 36, W - 19), y = Y[b], r = U(16);
  int p = strong ? abs(sin_s(g_t * 3600, 4)) : 0;
  ell(x - p, y, r + 3 + p / 2, r + 3 + p / 2, INK);
  ell(x - p, y, r + 1 + p / 2, r + 1 + p / 2, strong ? GOLDC : RGB(2, 3, 3));
  ell(x - p, y, r - 1, r - 1, WHITE);
  item(cell, x - p, y, 230 + p * 6);
}

// ---------------------------------------------------------------------------
// Life of the pans
// ---------------------------------------------------------------------------
static Pan *sel(void) { return &s_pan[s_sel]; }
static int cake_rx(const Pan *p) { return p->rx * 74 / 100 * (40 + p->cake.size * 60 / 100) / 100; }

static void set(Pan *p, PanState st) { p->st = st; p->t = 0; }

static int want_cakes(void) { return G.mode == M_ORDERS ? G.order.cakes : G.n_cakes + 1; }
static int started(void) {
  int n = G.n_cakes;
  for (int i = 0; i < s_n; i++) if (s_pan[i].st != PN_EMPTY) n++;
  return n;
}
static int want_tone(void) { return G.mode == M_ORDERS && !s_demo ? G.order.tone : TONE_GOLD; }
static int speed(void) { return G.mode == M_ORDERS ? day_speed((g_save.day)) : 92; }
static int below(const Pan *p) { return p->cake.done[!p->cake.top]; }
static bool side_ready(const Pan *p) { return tone_of(below(p)) == want_tone(); }
static bool may_slide(const Pan *p) { return p->st == PN_BAKE && p->cake.flips && below(p) >= 200; }

void stove_enter(bool demo) {
  if (!s_stove.bmp) bmp_load(&s_stove, RESOURCE_ID_STOVE);
  chef_load(true);
  bmp_load(&s_lamp, RESOURCE_ID_LAMP);
  s_demo = demo;
  s_n = !demo && G.mode == M_ORDERS && day_pans((g_save.day)) > 1 && G.order.cakes > 1 ? 2 : 1;
  if (s_n == 1) bmp_load(&s_cat, RESOURCE_ID_CAT);
  s_sel = 0;
  s_cam = s_charge = s_wow_t = 0;
  s_touching = false;
  memset(s_pan, 0, sizeof(s_pan));
  for (int i = 0; i < s_n; i++) {
    s_pan[i].x = s_n == 1 ? CX : CX + (i ? U(49) : -U(49));
    s_pan[i].rx = s_n == 1 ? U(64) : U(44);
    s_pan[i].sq = 256;
  }
  if (demo) {
    Pan *p = &s_pan[0];
    cake_new(&p->cake, g_save.pan, 3);
    p->cake.size = 92;
    p->cake.done[0] = p->cake.done[1] = 590;
    set(p, PN_BAKE);
  }
  flip_reset();
}

void stove_leave(void) {
  bmp_free(&s_stove);
  bmp_free(&s_cat);
  bmp_free(&s_lamp);
  chef_free();
}

int stove_flips(void) { return sel()->st == PN_EMPTY ? 0 : sel()->cake.flips; }

int stove_cam(void) { return s_cam / 16; }
void stove_release(void) { s_charge = 0; }
bool stove_busy(void) {
  for (int i = 0; i < s_n; i++) if (s_pan[i].st == PN_BAKE) return true;
  return false;
}

static void launch(Pan *p, int power, int side, bool wrist) {
  p->power = clamp(power, 0, 100);
  p->high = FLY_LOW + p->power * FLY_MORE / 100;
  p->half = p->power < 34 ? 1 : p->power < 74 ? 3 : 5;
  int wild = wrist && G.mode == M_ORDERS ? clamp((g_save.day) * 3, 0, 26) : 0;
  p->land = wrist && s_n == 1 ? clamp(side * U(46) / 100 + rnd(2 * wild + 1) - wild, -U(60), U(60)) : 0;
  p->wrist = wrist;
  p->prog = 0;
  p->vdip = -60;
  set(p, PN_FLY);
  s_charge = 0;
  sfx(p->half == 1 ? S_FLIP1 : p->half == 3 ? S_FLIP2 : S_FLIP3);
  int y = PAN_Y - 6;
  for (int i = 0; i < 7; i++) part(P_DROP, p->x + rnd(p->rx) - p->rx / 2, y, rnd(40) - 20, -30 - rnd(40), 14, GOLDC);
  if (g_save.flips_seen < 250 && !s_demo) g_save.flips_seen++;
}

void stove_flip(int power, int side, bool wrist) {
  Pan *p = sel();
  if (p->st != PN_BAKE && s_n > 1 && s_pan[!s_sel].st == PN_BAKE) p = &s_pan[!s_sel];
  if (p->st != PN_BAKE) return;
  launch(p, power, side, wrist);
}

static void landed(Pan *p) {
  p->sq = 256;
  p->vsq = -34 - p->power / 5;
  p->vdip = 46 + p->power / 2;
  set(p, PN_BAKE);
  p->dinged = false;
  sfx(S_LAND);
  buzz(35 + p->power / 3);
  for (int i = 0; i < 10; i++) {
    int s = i & 1 ? 1 : -1;
    part(P_DROP, p->x + p->off + s * cake_rx(p), PAN_Y - 2, s * (10 + rnd(36)), -18 - rnd(30), 12, i % 3 ? GOLDC : WHITE);
  }
  if (s_demo) return;
  Cake *c = &p->cake;
  bool good = tone_of(c->done[c->top]) == want_tone();   // the side that has just come up
  s_vhat = 40 + p->power;
  s_wow_t = SEC(1.3);
  if (good && c->flips <= 2) {
    speech(want_tone() == TONE_GOLD ? "GOLDEN!" : "PERFECT!", GOLDC);
    sfx(S_GOLD);
    for (int i = 0; i < 9; i++) part(P_SPARK, p->x + rnd(p->rx * 2) - p->rx, PAN_Y - 10, rnd(30) - 15, -20 - rnd(40), 22, GOLDC);
  } else if (p->half == 5) speech("WOW!", RGB(3, 1, 2));
  else if (p->half == 3) speech("SUPER!", RGB(1, 3, 3));
  else speech("NICE!", WHITE);
}

static void stuck(Pan *p, Place where) {
  p->place = where;
  p->cake.silly++;
  set(p, PN_STUCK);
  sfx(S_SPLAT);
  buzz(60);
  if (where == ON_LAMP) s_vswing = 900;
  if (where == ON_CAT) s_cat_awake = SEC(4);
  if (where == ON_HEAD) s_vhat = -90;
  if (!s_demo) speech(where == ON_CAT ? "MEOW!" : where == ON_HEAD ? "HAHA!" : "OOPS!", ORANGE);
}

static void place_xy(Place w, int cam, int *x, int *y) {    // on the screen
  if (w == ON_LAMP) { *x = LAMP_X + sin_s(s_swing, U(70)); *y = LAMP_Y + wall_up(cam) - U(9); }
  else if (w == ON_HEAD) { *x = CHEF_X; *y = CHEF_Y - U(42) + cam; }
  else { *x = CAT_X - U(8); *y = CAT_Y - U(13) + cam; }
}

static void puffs(Pan *p) {
  int d = below(p), y = PAN_Y - 8;
  if (d >= D_BURNT) { if (g_t % 3 == 0) part(P_SMOKE, p->x + rnd(p->rx) - p->rx / 2, y, rnd(9) - 4, -14 - rnd(8), 40, g_t % 2 ? RGB(1, 1, 1) : BLACK); }
  else if (d >= D_BROWN + 90 && want_tone() < TONE_BROWN) { if (g_t % 6 == 0) part(P_SMOKE, p->x + rnd(p->rx) - p->rx / 2, y, rnd(9) - 4, -12 - rnd(6), 30, RGB(2, 2, 2)); }
  else if (g_t % 11 == 0) part(P_STEAM, p->x + rnd(p->rx) - p->rx / 2, y, rnd(7) - 3, -9 - rnd(6), 34, WHITE);
  if (d < D_BURNT && g_t % 4 == 0) {      // spitting butter round the edge
    int32_t a = rnd(65536);
    part(P_DROP, p->x + cos_s(a, cake_rx(p) + 4), PAN_Y + sin_s(a, cake_rx(p) / 3 + 1), rnd(14) - 7, -12 - rnd(16), 7, GOLDC);
  }
}

static void pan_tick(Pan *p, int i) {
  p->t += G.ms;
  // springs
  p->vsq += (256 - p->sq) / 5;
  p->vsq = p->vsq * 13 / 16;
  p->sq = clamp(p->sq + p->vsq, 140, 340);
  p->vdip += -p->dip / 5;
  p->vdip = p->vdip * 12 / 16;
  p->dip = clamp(p->dip + p->vdip / 4, -60, 60);
  switch (p->st) {
    case PN_EMPTY: break;
    case PN_POUR: {
      p->cake.size = clamp(25 + p->t * 75 / 2300, 25, 100);
      if (p->cake.size >= 100 || !G.held) {
        set(p, PN_BAKE);
        p->vsq = 14;
        sfx(S_PLOP);
      }
      break;
    }
    case PN_BAKE:
      if (s_demo) {
        if (p->t > 1500) launch(p, 10 + rnd(50), 0, false);
        if (g_t % 9 == 0) part(P_STEAM, p->x + rnd(p->rx) - p->rx / 2, PAN_Y - 8, rnd(7) - 3, -9 - rnd(6), 34, WHITE);
        break;
      }
      cake_bake(&p->cake, G.ms, speed(), G.mode == M_FREE);
      puffs(p);
      if (side_ready(p) && !p->dinged) {
        p->dinged = true;
        sfx(S_READY);
        buzz(25);
        for (int k = 0; k < 6; k++) part(P_SPARK, p->x + rnd(p->rx * 2) - p->rx, PAN_Y - 6, rnd(20) - 10, -20 - rnd(20), 18, GOLDC);
      }
      if (p->cake.flips == 0 && G.mode == M_ORDERS && below(p) >= 960 && p->t % 2000 < G.ms) sfx(S_BURN);
      break;
    case PN_FLY: {
      int ms = FLY_MS + p->power * FLY_MS_MORE / 100;
      int d = abs(p->prog - 32768) >> 7, rate = 256;        // d: 0 at the top .. 256
      if (d < 96 && p->power > 20) rate -= SLOW_MO * (96 * 96 - d * d) / (96 * 96);
      p->prog += G.ms * 65536 / ms * rate / 256;
      if (p->prog > 65536) p->prog = 65536;
      int s = p->prog >> 8;                                  // 0..256
      p->fh = p->high * 4 * (s * (256 - s) / 256) / 256;
      p->angle = p->half * (p->prog / 2);
      p->fx = p->x + p->land * s / 256;
      // the pan goes after it
      int tilt = p->wrist ? G.tx * U(46) / 256 : G.tx * U(16) / 256;
      int help = G.mode == M_FREE || !p->wrist ? 256 : clamp(256 - (g_save.day) * 14, 90, 256);
      int to = p->land * help / 256 + tilt;
      if (G.mode == M_FREE || !p->wrist || s_demo) to = clamp(to, p->land - U(18), p->land + U(18));
      if (s_n > 1) to = clamp(to, -U(8), U(8));
      p->off += (clamp(to, -U(62), U(62)) - p->off) / 4;
      if (p->power > 82 && s_n == 1 && !s_demo && p->prog >= 34000 && p->prog - G.ms * 65536 / ms < 34000 && rnd(4) == 0) { stuck(p, ON_LAMP); break; }
      if (p->prog >= 65536) {
        bool hit = abs(p->land - p->off) <= CATCH || s_n > 1;
        cake_flip(&p->cake, p->half, p->wrist);
        if (hit) landed(p); else stuck(p, p->land - p->off < 0 ? ON_HEAD : ON_CAT);
      }
      break;
    }
    case PN_STUCK:
      if (p->t > 1500) {
        if (p->place == ON_LAMP) cake_flip(&p->cake, p->half, p->wrist);
        int x, y;
        place_xy(p->place, s_cam / 16, &x, &y);
        p->fx = x;
        p->high = PAN_Y + s_cam / 16 - y;                     // from here down to the pan
        set(p, PN_HOP);
        sfx(S_FLIP1);
        if (p->place == ON_HEAD) s_vhat = 120;
      }
      break;
    case PN_HOP:
      p->off -= p->off / 4;
      if (p->t >= 520) { p->power = 30; landed(p); }
      break;
    case PN_SLIDE:
      if (p->t >= 620) {
        if (G.n_cakes < 4) G.cakes[G.n_cakes++] = p->cake;
        set(p, PN_EMPTY);
        if (G.mode == M_FREE || G.n_cakes >= want_cakes()) go(SC_PLATE);
        else if (s_n > 1 && s_pan[!i].st != PN_EMPTY) s_sel = !i;
      }
      break;
  }
  if (p->st == PN_BAKE || p->st == PN_EMPTY || p->st == PN_POUR) p->off -= p->off / 5;
}

void stove_tick(void) {
  bool bake = false, ready = false;
  for (int i = 0; i < s_n; i++) {
    pan_tick(&s_pan[i], i);
    if (s_pan[i].st == PN_BAKE) { bake = true; ready |= side_ready(&s_pan[i]); }
  }
  if (s_charge) {
    s_charge += G.ms;
    if (sel()->st != PN_BAKE) s_charge = 0;
    else {
      sel()->dip = clamp(s_charge / 40, 0, 20);
      if (s_charge > 950) stove_flip(100, 0, false);
    }
  }
  if (!s_demo) snd_sizzle(bake ? ready ? 2 : 1 : 0);
  // the lamp swings, the hat bounces
  s_vswing -= s_swing / 24;
  s_vswing = s_vswing * 63 / 64;
  s_swing += s_vswing;
  s_vhat += -s_hat / 4;
  s_vhat = s_vhat * 13 / 16;
  s_hat = clamp(s_hat + s_vhat / 4, -60, 90);
  if (s_cat_awake) s_cat_awake--;
  if (s_shake) s_shake--;
  if (s_wow_t) s_wow_t--;
  // camera
  int to = 0;
  for (int i = 0; i < s_n; i++) {
    Pan *p = &s_pan[i];
    if (p->st == PN_FLY) to = clamp(p->fh - (PAN_Y - U(60)), to, CAM_MAX);
    if (p->st == PN_STUCK && p->place == ON_LAMP) to = CAM_MAX;
  }
  if (s_demo) to = clamp(to, 0, 40);
  s_cam += (to * 16 - s_cam) / 4;
  if (s_n == 1 && s_pan[0].st == PN_FLY && s_pan[0].fh > U(110)) s_cat_awake = SEC(2);
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
static void pour(void) {
  Pan *p = sel();
  if (started() >= want_cakes()) return;
  cake_new(&p->cake, g_save.pan, rnd(200));
  p->dinged = false;
  p->sq = 256;
  p->off = 0;
  set(p, PN_POUR);
  sfx(S_POUR);
}
static void slide(Pan *p) {
  if (!may_slide(p)) {
    s_shake = 14;
    sfx(S_WRONG);
    return;
  }
  set(p, PN_SLIDE);
  sfx(S_SLIDE);
}
static void next_pan_kind(void) {
  int k = g_save.pan;
  do k = (k + 1) % N_SHAPES; while (!open_pan(k, g_save.stars));
  if (k == g_save.pan) return;
  g_save.pan = k;
  sfx(S_MENU);
}

void stove_button(int b, bool down) {
  Pan *p = sel();
  if (s_demo) return;
  if (b == 1) {
    if (!down) return;
    if (p->st == PN_EMPTY) pour();
    else if (p->st == PN_BAKE) slide(p);
  } else if (b == 0) {
    if (down) { if (p->st == PN_BAKE && !s_charge) s_charge = 1; }
    else if (s_charge) { int pw = s_charge < 160 ? 24 : clamp(24 + (s_charge - 160) / 9, 24, 100); stove_flip(pw, 0, false); }
  } else if (down) {
    if (s_n > 1) { s_sel = !s_sel; s_charge = 0; sfx(S_MENU); }
    else if (p->st == PN_EMPTY) next_pan_kind();
  }
}

// Touch: hold to pour, swipe up to flip, tap the plate sign to slide.
void stove_touch(int kind, int x, int y) {
  if (s_demo) return;
  Pan *p = sel();
  if (kind == 0) {
    s_touch_y = y;
    s_touching = x >= 46;
    if (s_n > 1 && x >= 46 && y > COUNTER - U(20)) {
      int i = x >= CX;
      if (i != s_sel) { s_sel = i; sfx(S_MENU); }
      p = sel();
    }
    if (x >= W - U(46) && abs(y - PBL_IF_ROUND_ELSE(130, 112)) < U(24) && may_slide(p)) { slide(p); s_touching = false; return; }
    if (p->st == PN_EMPTY && x >= 46) pour();
  } else if (s_touching && s_touch_y - y > U(34) && p->st == PN_BAKE) {   // on the way, or a fast swipe that has just ended
    int more = s_touch_y - y;
    s_touching = false;
    stove_flip(clamp(more - U(10), 24, 100), 0, false);
  } else if (kind == 2) {
    s_touching = false;
  }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------
static void pan_colors(col *side, col *rim, col *grip) {
  static const col C[N_SHAPES][3] = {{RGB(1, 1, 1), RGB(2, 2, 2), RED}, {RGB(2, 0, 1), RGB(3, 1, 2), WHITE}, {RGB(0, 0, 2), RGB(1, 2, 3), GOLDC}, {RGB(2, 1, 0), GOLDC, WHITE}};
  *side = C[g_save.pan][0]; *rim = C[g_save.pan][1]; *grip = C[g_save.pan][2];
}

static void flames(const Pan *p, int y) {
  for (int i = -4; i <= 4; i++) {
    int x = p->x + i * p->rx * 21 / 100, h = U(7) + (i * 7 + g_t * 3) % 5 - abs(i) / 2, by = y + p->rx / 3 + U(9) - i * i * p->rx / 300;
    tri(GPoint(x - U(5), by), GPoint(x + U(5), by), GPoint(x + sin_s(g_t * 5000 + i * 11000, 2), by - h - U(6)), RGB(1, 1, 3));
    tri(GPoint(x - U(3), by), GPoint(x + U(3), by), GPoint(x, by - h), RGB(1, 3, 3));
  }
}

static void pan_draw(const Pan *p, int cam, bool chosen) {
  col side, rim, grip;
  pan_colors(&side, &rim, &grip);
  int x = p->x + p->off, y = PAN_Y + cam + p->dip / 4, rx = p->rx, ry = rx * COS_PAN / 256 + 2, deep = U(7);
  if (s_shake && chosen) x += sin_s(s_shake * 16000, 3);
  int dir = p->x > CX ? 1 : -1;
  // shadow, flames
  for (int j = 0; j < 5; j++) hdither(p->x - rx + 4, p->x + rx - 4, PAN_Y + cam + ry + deep + 3 + j, RGB(2, 1, 0));
  flames(p, PAN_Y + cam);
  // handle
  thick(x + dir * (rx - 4), y + 2, x + dir * (rx + U(24)), y + U(7), U(9) + 3, INK);
  thick(x + dir * (rx - 4), y + 2, x + dir * (rx + U(8)), y + U(4), U(6), rim);
  thick(x + dir * (rx + U(8)), y + U(4), x + dir * (rx + U(24)), y + U(7), U(9), grip);
  // bowl
  ell(x, y + deep, rx + 2, ry + 2, INK);
  ell(x, y + deep, rx, ry, side);
  rect(x - rx - 2, y, 2, deep, INK); rect(x + rx + 1, y, 2, deep, INK);
  rect(x - rx, y, rx * 2 + 1, deep, side);
  ell(x, y, rx + 2, ry + 2, INK);
  ell(x, y, rx, ry, rim);
  if (chosen && s_n > 1) ell(x, y, rx, ry, GOLDC);
  ell(x, y + 1, rx - 3, ry - 2, INK);
  ell(x, y + 2, rx - 5, ry - 4, side == RGB(1, 1, 1) ? BLACK : RGB(1, 0, 0));
  // shine on the iron
  for (int i = 0; i < 3; i++) hdither(x - rx * 6 / 10, x - rx * 2 / 10, y - ry / 2 + i, RGB(1, 1, 1));
}

static void meter(const Pan *p, int cam) {      // on the front of the stove: how far the side below is
  int w = s_n == 1 ? PBL_IF_ROUND_ELSE(108, 116) : PBL_IF_ROUND_ELSE(56, 72);
  int x0 = (p->x == CX ? CX : CX + (p->x < CX ? -1 : 1) * PBL_IF_ROUND_ELSE(33, 46)) - w / 2, y = COUNTER + PBL_IF_ROUND_ELSE(71, 62) + cam, h = U(9);
  rect(x0 - 3, y - 3, w + 6, h + 6, INK);
  rect(x0 - 2, y - 2, w + 4, h + 4, WHITE);
  static const col C[5] = {CREAM, RGB(3, 3, 1), ORANGE, RGB(2, 1, 0), BLACK};
  static const int16_t D[6] = {0, D_LIGHT, D_GOLD, D_BROWN, D_BURNT, 1000};
  int tone = want_tone();
  for (int i = 0; i < 5; i++) {
    int a = x0 + D[i] * w / 1000, b = x0 + D[i + 1] * w / 1000;
    rect(a, y, b - a, h, C[i]);
    if (i) rect(a, y, 1, h, INK);
  }
  int m = x0 + (D[tone] + D[tone + 1]) / 2 * w / 1000;
  bool in = p->st == PN_BAKE && side_ready(p);
  poly_star(m, y + h / 2, U(6) + (in ? abs(sin_s(g_t * 5000, 3)) : 0), 0, in ? WHITE : GOLDC, INK);
  if (p->st == PN_BAKE) {
    int x = x0 + below(p) * w / 1000;
    tri(GPoint(x - U(7), y - U(8)), GPoint(x + U(7), y - U(8)), GPoint(x, y + U(4)), INK);
    tri(GPoint(x - U(4), y - U(7)), GPoint(x + U(4), y - U(7)), GPoint(x, y), RED);
  }
}

static void arm(int x0, int y0, int x1, int y1) {
  thick(x0, y0, x1, y1, U(14) + 4, INK);
  thick(x0, y0, x1, y1, U(14), WHITE);
  ell(x1, y1, U(9) + 1, U(8) + 1, BLACK);
  ell(x1, y1, U(9) - 1, U(8) - 1, INK);
  ell(x1 - U(2), y1 - U(3), U(3), U(2), RGB(2, 1, 0));
}

static void wrist_hint(int x, int y) {           // a watch on a wrist that jerks up
  int k = g_t % 34, up = k < 8 ? -k / 2 : k < 13 ? -4 + (k - 8) * 6 : k < 26 ? 26 - (k - 13) * 2 : 0;
  ell(x, y, U(27) + 3, U(27) + 3, INK);
  ell(x, y, U(27), U(27), WHITE);
  y -= U(up) * 2 / 5 - U(4);
  thick(x - U(16), y + U(4), x + U(16), y - U(3), U(12) + 4, INK);
  thick(x - U(16), y + U(4), x + U(16), y - U(3), U(12), RGB(3, 2, 1));
  rect(x - U(9), y - U(11), U(19), U(24), INK);
  rect(x - U(7), y - U(9), U(15), U(20), RGB(1, 1, 3));
  rect(x - U(6), y - U(6), U(13), U(14), BLACK);
  ell(x, y + 1, U(5), U(3), ORANGE);
  if (k >= 8 && k < 24) for (int i = -1; i <= 1; i++) thick(x + i * U(9), y + U(16), x + i * U(9), y + U(20), 3, RED);
}

static void cake_in_pan(const Pan *p, int cam) {
  if (p->st == PN_EMPTY) {      // a lump of butter slides about
    int bx = p->x + p->off + G.tx * p->rx / 2 / 256 + sin_s(g_t * 500, 4), by = PAN_Y + cam + G.ty * p->rx / 6 / 256;
    ell(bx, by + 2, U(15), U(5), RGB(2, 1, 0)); ell(bx, by + 2, U(13), U(4), ORANGE);
    for (int i = 0; i < 5; i++) if ((g_t / 5 + i) % 3) ell(bx + sin_s(i * 13107, U(13)), by + 2 + cos_s(i * 13107, U(4)), 2, 1, CREAM);
    rect(bx - U(6), by - U(5), U(12), U(7), INK); rect(bx - U(5), by - U(4), U(10), U(5), GOLDC); rect(bx - U(5), by - U(4), U(10), 2, CREAM);
    return;
  }
  if (p->st != PN_POUR && p->st != PN_BAKE) return;
  int rx = cake_rx(p) * (512 - p->sq) / 256, x = p->x + p->off, y = PAN_Y + cam + p->dip / 4;
  if (s_shake && p == sel()) x += sin_s(s_shake * 16000, 3);
  int glow = 0;
  if (p->st == PN_BAKE && !s_demo && side_ready(p)) glow = 1 + (g_t / 5 & 1);
  int done = (p->cake.done[0] + p->cake.done[1]) / 2, th = U(2) + U(6) * clamp(done, 0, 400) / 400;
  if (s_charge && p == sel()) y += sin_s(g_t * 14000, 1);
  // foam of butter
  if (!glow && p->st == PN_BAKE) for (int i = 0; i < 12; i++) if ((i + g_t / 4) % 3) ell(x + cos_s(i * 5461, rx + 4), y + sin_s(i * 5461, rx / 3 + 3), 2, 1, CREAM);
  cake_draw(&p->cake, x, y - th / 2 + (256 - p->sq) / 40, rx, COS_PAN * p->sq / 256, th * p->sq / 256, 0, glow);
}

static void cake_in_air(const Pan *p, int cam) {
  int rx = cake_rx(p), px_ = p->x + p->off, py = PAN_Y + cam;
  if (p->st == PN_FLY) {
    // shadow in the pan
    int sr = rx * (300 - clamp(p->fh * 200 / U(236), 0, 200)) / 300;
    for (int j = -sr / 3; j <= sr / 3; j++) { int w = isqrt(sr * sr / 9 - j * j) * 3; hdither(p->fx - w, p->fx + w, py + j, RGB(2, 1, 1)); }
    int32_t a = 0x3208 + p->angle;                  // 70 degrees: as it lay in the pan
    int c = cos_s(a, 256), s = sin_s(a, 256);
    int near = 256 + p->fh * 50 / U(236);           // a bit closer to us at the top
    int slope = sin_s(p->prog, clamp(p->power, 20, 70)) * (p->land < 0 ? -1 : 1);
    // whoosh lines
    int v = 128 - (p->prog >> 8);
    if (abs(v) > 50) for (int i = -1; i <= 1; i++) thick(p->fx + i * rx * 3 / 5, PAN_Y + cam - p->fh + (v > 0 ? U(24) : -U(24)), p->fx + i * rx * 3 / 5, PAN_Y + cam - p->fh + (v > 0 ? U(24) + v / 5 : -U(24) + v / 5), 3, WHITE);
    cake_front(&p->cake, p->fx, PAN_Y + cam - p->fh - U(4), rx * near / 256, c, s, U(8), slope);
  } else if (p->st == PN_STUCK) {
    int x, y;
    place_xy(p->place, cam, &x, &y);
    int wob = sin_s(p->t * 200, 30 * clamp(1500 - p->t, 0, 1500) / 1500);
    int r = p->place == ON_CAT ? rx * 3 / 4 : rx * 9 / 10;
    cake_front(&p->cake, x, y + (p->place == ON_HEAD ? -s_hat / 6 : 0), r, 90 + wob / 3, 240, U(8), wob);
  } else if (p->st == PN_HOP) {
    int s = clamp(p->t * 256 / 520, 0, 256);
    int x = p->fx + (px_ - p->fx) * s / 256, y = py - p->high * (256 - s) / 256 - U(60) * (s * (256 - s) / 64) / 256;
    cake_front(&p->cake, x, y, rx, COS_PAN + sin_s(s * 256, 60), 240, U(8), sin_s(s * 256, 60));
  } else if (p->st == PN_SLIDE) {
    int s = clamp(p->t * 256 / 620, 0, 256), dir = p->x < CX && s_n > 1 ? -1 : 1;
    int x = px_ + dir * (W - CX + rx) * s / 256, y = py - U(110) * (s * (256 - s) / 64) / 256;
    cake_front(&p->cake, x, y, rx, COS_PAN + sin_s(s * 200, 90), 240, U(8), -dir * sin_s(s * 200, 70));
  }
}

static void chef_scene(int cam) {
  Face f;
  Pan *p = sel();
  face_calm(&f, CHEF_X, CHEF_Y + cam);
  f.look_y = 90;
  f.look_x = clamp((p->x - CX) * 2, -80, 80);
  f.mouth = M_SMILE;
  bool on_head = false;
  for (int i = 0; i < s_n; i++) if (s_pan[i].st == PN_STUCK && s_pan[i].place == ON_HEAD) on_head = true;
  Pan *fly = NULL;
  for (int i = 0; i < s_n; i++) if (s_pan[i].st == PN_FLY || s_pan[i].st == PN_STUCK || s_pan[i].st == PN_HOP) fly = &s_pan[i];
  if (on_head) {
    f.eyes = E_DIZZY;
    f.mouth = M_O;
    f.skew = sin_s(g_t * 5000, 26);
  } else if (fly) {
    f.eyes = E_WIDE;
    f.mouth = fly->st == PN_STUCK ? M_GRIN : fly->power > 60 ? M_BIG : M_O;
    f.look_y = fly->st == PN_FLY ? clamp(100 - fly->fh * 2, -100, 100) : -100;
    f.look_x = fly->st == PN_STUCK ? (fly->place == ON_CAT ? 100 : 50) : clamp((fly->fx - CX) * 2, -100, 100);
    f.sq += 10;
    if (fly->st == PN_FLY) f.skew = clamp(fly->land / 2, -26, 26);
  } else if (s_shake) {
    f.skew = sin_s(s_shake * 14000, 34);
    f.eyes = E_CLOSED;
    f.mouth = M_FLAT;
  } else if (s_wow_t) {
    f.eyes = E_HAPPY;
    f.mouth = M_GRIN;
    f.y -= abs(sin_s(g_t * 4200, U(5)));
  } else if (p->st == PN_BAKE && below(p) > D_BROWN + 60 && want_tone() < TONE_BROWN) {
    f.eyes = E_WIDE;
    f.mouth = M_O;
    f.skew = sin_s(g_t * 9000, 14);
  } else if (p->st == PN_BAKE && side_ready(p) && !s_demo) {
    f.eyes = E_WIDE;
    f.mouth = M_GRIN;
    f.y -= abs(sin_s(g_t * 5200, U(4)));
  } else if (p->st == PN_POUR) {
    f.mouth = M_LICK;
  } else if (s_charge) {
    f.y += U(clamp(s_charge / 90, 0, 9));
    f.sq -= clamp(s_charge / 24, 0, 36);
    f.eyes = E_CLOSED;
    f.mouth = M_FLAT;
  } else if (g_t % 260 > 215) {
    f.look_y = -10;                                  // a look at the player
    f.mouth = M_GRIN;
  }
  chef_body(CHEF_X, COUNTER - U(24) + cam);
  chef_draw(&f, on_head ? 0 : s_hat / 6, on_head ? 170 : 256 + s_hat / 2);
}

static void lamp_draw(int cam) {
  int ly = LAMP_Y + wall_up(cam);
  if (ly < -U(30)) return;
  int x = LAMP_X + sin_s(s_swing, U(70));
  thick(LAMP_X, -4, x, ly - U(18), 3, INK);
  SPR(&s_lamp, x, ly, 256, 256, s_swing / 80);
}

void stove_draw(void) {
  int cam = s_cam / 16 + (s_demo ? PBL_IF_ROUND_ELSE(24, 30) : 0);
  int cy = COUNTER + cam;
  wall_draw(cam, cy);
  lamp_draw(cam);
  if (s_n == 1 && s_cat.data) {
    int w = s_cat.w / 2;
    sprz(&s_cat, s_cat_awake ? w : 0, 0, w, s_cat.h, CAT_X, CAT_Y + cam, 256, 256 + sin_s(g_t * 900, 7), 0, false, NONE);
  }
  chef_scene(cam);
  for (int y = cy; y < H; y++) bmp_row_twin(&s_stove, y - cy, y);
  for (int i = 0; i < s_n; i++) { pan_draw(&s_pan[i], cam, i == s_sel); cake_in_pan(&s_pan[i], cam); }
  if (!s_demo) for (int i = 0; i < s_n; i++) meter(&s_pan[i], cam);
  // arms: one on each handle, or the other with the ladle
  Pan *a = &s_pan[0], *b = &s_pan[s_n - 1];
  arm(CHEF_X - U(33), COUNTER - U(14) + cam, a->x + a->off - a->rx - U(15), PAN_Y + cam + U(4) + a->dip / 4);
  Pan *pp = NULL;
  for (int i = 0; i < s_n; i++) if (s_pan[i].st == PN_POUR) pp = &s_pan[i];
  if (pp) {
    int lx = pp->x + U(4), ly = PAN_Y - U(52) + cam + sin_s(g_t * 2500, 2);
    int ty = PAN_Y + cam;
    thick(lx - U(3), ly + U(12), lx - U(3) + sin_s(g_t * 7000, 1), ty, U(6), INK);
    thick(lx - U(3), ly + U(12), lx - U(3) + sin_s(g_t * 7000, 1), ty, U(6) - 3, CREAM);
    ell(lx - U(3), ty, U(9) + (g_t & 2), U(3), WHITE);
    item(I_LADLE, lx, ly, 380);
    if (s_n == 1) arm(CHEF_X + U(33), COUNTER - U(14) + cam, lx + U(17), ly - U(16));
    // the size everybody likes
    int full = pp->rx * 74 / 100 * 91 / 100;
    for (int i = 0; i < 24; i += 2) ell(pp->x + cos_s(i * 2731, full + 3), ty + sin_s(i * 2731, full / 3 + 2), 1, 1, pp->cake.size >= 78 ? GOLDC : WHITE);
  } else if (s_n > 1) arm(CHEF_X + U(33), COUNTER - U(14) + cam, b->x + b->off + b->rx + U(15), PAN_Y + cam + U(4) + b->dip / 4);
  parts_draw(cam);
  for (int i = 0; i < s_n; i++) cake_in_air(&s_pan[i], cam);
  if (s_demo) return;

  Pan *p = sel();
  if (G.mode == M_ORDERS) { ticket_draw(false); hud_draw(); }
  if (s_charge > 160) {     // how hard
    int n = clamp((s_charge - 160) * 5 / 760 + 1, 1, 5);
    for (int i = 0; i < n; i++) poly_star(CX - U(34) + i * U(17), U(14), U(7), 0, i < 3 ? GOLDC : ORANGE, INK);
  }
  if (cam > 6 || changing()) return;
  if (p->st == PN_EMPTY && started() < want_cakes()) {
    hint(1, I_LADLE, true);
    if (s_n == 1 && open_pan(SH_HEART, g_save.stars)) hint(2, I_PAN, false);
  }
  if (p->st == PN_BAKE) {
    bool ready = side_ready(p) || (p->cake.flips && p->cake.flips < G.order.flips && G.mode == M_ORDERS && below(p) > 200);
    bool enough = p->cake.flips >= (G.mode == M_ORDERS ? G.order.flips : 1);
    if (ready && !enough) {
      hint(0, I_FLIP, true);
      if (g_save.wrist != FLIP_OFF && (g_save.flips_seen < 12 || p->t > 9000)) wrist_hint(PBL_IF_ROUND_ELSE(38, 31), COUNTER - U(62));
    } else hint(0, I_FLIP, false);
    if (may_slide(p)) hint(1, I_PLATE, enough && side_ready(p));
  }
  if (s_n > 1) {                                   // the other pan needs a hand
    const Pan *q = &s_pan[!s_sel];
    if ((q->st == PN_BAKE && side_ready(q)) || (q->st == PN_EMPTY && p->st != PN_EMPTY && started() < want_cakes())) hint(2, I_PAN, true);
  }
}

#ifdef GAME_TEST
void stove_robot(int *hold) {
  static int k;
  k++;
  if (s_n > 1 && s_pan[!s_sel].st == PN_BAKE && side_ready(&s_pan[!s_sel]) && !(sel()->st == PN_BAKE && side_ready(sel()))) { stove_button(2, true); return; }
  if (s_n > 1 && sel()->st == PN_BAKE && !side_ready(sel()) && s_pan[!s_sel].st == PN_EMPTY && started() < want_cakes()) { stove_button(2, true); return; }
  Pan *p = sel();
  if (p->st == PN_EMPTY && started() < want_cakes()) { G.held = true; stove_button(1, true); *hold = SEC(1.8); }
  else if (p->st == PN_BAKE) {
    int want = G.mode == M_ORDERS ? G.order.flips : 1 + k % 2;
    if (p->cake.flips < 1 ? side_ready(p) : p->cake.flips < want ? below(p) > 200 : false) stove_flip(rnd(101), rnd(200) - 100, true);
    else if (p->cake.flips >= want && side_ready(p)) stove_button(1, true);
  }
}
#endif
