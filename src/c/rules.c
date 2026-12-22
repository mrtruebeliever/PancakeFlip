#include "rules.h"
#include <stdlib.h>
#include <string.h>

static int lim(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
int rrand(int n) { return n > 0 ? rand() % n : 0; }

static int root(int32_t v) {
  int32_t r = 0, bit = 1 << 28;
  if (v <= 0) return 0;
  while (bit > v) bit >>= 2;
  for (; bit; bit >>= 2) {
    if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1;
  }
  return r;
}

// ---------------------------------------------------------------------------
// Baking
// ---------------------------------------------------------------------------
int tone_of(int d) {
  return d < D_LIGHT ? TONE_RAW : d < D_GOLD ? TONE_LIGHT : d < D_BROWN ? TONE_GOLD : d < D_BURNT ? TONE_BROWN : TONE_BURNT;
}
int tone_middle(int t) {
  static const int16_t M[] = {100, 350, 575, 800, 1000};
  return M[lim(t, 0, 4)];
}

void cake_new(Cake *c, int shape, int seed) {
  memset(c, 0, sizeof(*c));
  c->shape = shape;
  c->seed = seed;
  c->size = 25;
}

#define PER_S 105     // doneness per second at speed 100: golden after 4.3 s, for 2.4 s

void cake_bake(Cake *c, int ms, int speed, bool gentle) {
  static int rest;    // keeps the fractions
  int side = !c->top;
  int d = c->done[side], v = PER_S * speed / 100;
  if (c->flips) v = v * 6 / 5;                          // the pan is hot, the second side goes faster
  if (gentle && d > 560) v = d > 640 ? 0 : v * (660 - d) / 100;
  rest += ms * v;
  int add = rest / 1000;
  rest -= add * 1000;
  c->done[side] = lim(d + add, 0, 1000);
  if (c->done[c->top] < 160) c->done[c->top] = lim(c->done[c->top] + (add + 2) / 5, 0, 160);  // warms through
}

int cake_ms_to(const Cake *c, int done, int speed) {
  int v = PER_S * speed / 100;
  if (c->flips) v = v * 6 / 5;
  return done <= c->done[!c->top] ? 0 : (done - c->done[!c->top]) * 1000 / v;
}

void cake_flip(Cake *c, int half_turns, bool wrist) {
  c->top = !c->top;
  if (c->flips < 99) c->flips++;
  if (half_turns > c->turns) c->turns = half_turns;
  if (wrist && c->wrist < 99) c->wrist++;
}

// ---------------------------------------------------------------------------
// Unlocking
// ---------------------------------------------------------------------------
const Unlock UNLOCKS[N_UNLOCKS] = {
  {4, 0, G_FROG}, {8, 1, T_BLUEBERRY}, {12, 2, SH_HEART}, {18, 0, G_PENGUIN}, {24, 1, T_CHOCO}, {30, 2, SH_CAT},
  {38, 0, G_ELEPHANT}, {46, 1, T_CHERRY}, {55, 0, G_UNICORN}, {65, 1, T_STAR}, {80, 0, G_DINO},
};
#define GOLD_PAN_STARS 100

static bool opened(int kind, int id, int stars) {
  for (int i = 0; i < N_UNLOCKS; i++) if (UNLOCKS[i].kind == kind && UNLOCKS[i].id == id) return stars >= UNLOCKS[i].stars;
  return true;
}
bool open_guest(int g, int stars) { return opened(0, g, stars); }
bool open_top(int t, int stars) { return opened(1, t, stars); }
bool open_pan(int p, int stars) { return p == SH_GOLD ? stars >= GOLD_PAN_STARS : opened(2, p, stars); }

// ---------------------------------------------------------------------------
// Orders
// ---------------------------------------------------------------------------
int day_guests(int day) { return day <= 1 ? 3 : day <= 3 ? 4 : 5; }
int day_speed(int day) { return lim(88 + day * 5, 90, 165); }
int day_pans(int day) { return day >= 5 ? 2 : 1; }

int32_t order_time(const Order *o, int day) {
  Cake c;
  cake_new(&c, 0, 0);
  int speed = day_speed(day), want = tone_middle(o->tone);
  int32_t t = 3000 + cake_ms_to(&c, want, speed);
  c.flips = 1;
  t += cake_ms_to(&c, want, speed) + 2200;               // second side, a flip, sliding
  t += (o->flips - 1) * 2200;
  int32_t all = t * o->cakes;
  if (day_pans(day) > 1 && o->cakes > 1) all = all * 3 / 4;
  all += 3000;
  for (int i = 0; i < N_TOPS; i++) if (o->top[i]) all += 1500 + 900 * o->top[i];
  return all;
}

void order_make(Order *o, int day, int nr, int stars, int last_guest) {
  memset(o, 0, sizeof(*o));
  do o->guest = 1 + rrand(N_GUESTS - 1); while (!open_guest(o->guest, stars) || o->guest == last_guest);
  o->tone = TONE_GOLD;
  if (day >= 2 && rrand(5) < 2) o->tone = rrand(2) ? TONE_LIGHT : TONE_BROWN;
  o->flips = 1;
  if (day >= 2 && nr % 2 == 1) o->flips = 2;
  if (day >= 4 && rrand(4) == 0) o->flips = 3;
  o->cakes = 1;
  if (day >= 3 && nr % 3 == 2) o->cakes = 2;
  if (day >= 5 && rrand(2)) o->cakes = 2;
  if (day >= 7 && rrand(4) == 0) o->cakes = 3;
  // the first guest of the first day asks for one kind of topping, later up to four
  int kinds = lim(1 + (day > 1 || nr > 0 ? rrand(2) : 0) + (day >= 3) + (day >= 6 ? rrand(2) : 0), 1, 4);
  for (int tries = 0; kinds && tries < 60; tries++) {
    int t = rrand(N_TOPS);
    if (o->top[t] || !open_top(t, stars)) continue;
    if ((t == T_SYRUP && o->top[T_CHOCO]) || (t == T_CHOCO && o->top[T_SYRUP])) continue;
    bool counted = t <= T_STAR;
    o->top[t] = counted ? 1 + rrand(day >= 4 ? 4 : day >= 2 ? 3 : 2) : 1;
    kinds--;
  }
  // patience: from very generous to tight
  static const uint8_t F[] = {52, 46, 42, 36, 32, 28, 25, 22, 20, 18, 17, 16, 15, 14};   // tenths of order_time
  int f = F[lim(day - 1, 0, 13)];
  if (day > 14) f = lim(14 - (day - 14) / 2, 8, 14);     // from day 26 only very quick cooks survive
  o->patience = order_time(o, day) / 10 * f;
}

Result order_judge(const Order *o, const Cake *cakes, int n, const uint8_t *put, int32_t left, int combo) {
  Result r = {1, 0, false, 0};
  int colour = 0, flips = 0, tops = 0, wanted = 0, tricks = 0;
  bool all_right = n >= o->cakes;
  for (int i = 0; i < n; i++) {
    for (int s = 0; s < 2; s++) {
      int off = abs(tone_of(cakes[i].done[s]) - o->tone);
      colour += off == 0 ? 100 : off == 1 ? 50 : 0;
      if (off) all_right = false;
    }
    flips += cakes[i].flips >= o->flips ? 100 : 40;
    if (cakes[i].flips < o->flips) all_right = false;
    tricks += (cakes[i].turns / 2) * 10 + (cakes[i].wrist ? 10 : 0) + cakes[i].silly * 5;
  }
  if (n) { colour /= n * 2; flips /= n; }
  for (int t = 0; t < N_TOPS; t++) {
    if (!o->top[t]) continue;
    wanted += o->top[t];
    tops += put[t] < o->top[t] ? put[t] : o->top[t];
  }
  int top_part = wanted ? tops * 100 / wanted : 100;
  if (tops < wanted) all_right = false;
  int time_part = o->patience > 0 ? lim((int)(left / (o->patience / 100 + 1)) * 2, 0, 100) : 100;   // full marks with half of it left
  r.quality = lim((colour * 40 + flips * 20 + top_part * 30 + time_part * 10) / 100, 0, 100);
  r.perfect = all_right;
  r.stars = r.quality >= 82 ? 3 : r.quality >= 52 ? 2 : 1;
  r.points = (r.quality * 2 + time_part / 2 + tricks + (o->cakes - 1) * 60 + (o->flips - 1) * 30) * (all_right ? 1 + lim(combo, 0, 4) : 1);
  return r;
}

// ---------------------------------------------------------------------------
// Shapes, in 1/256 of the pancake's radius
// ---------------------------------------------------------------------------
int shape_top(int shape, int u) {
  int a = lim(abs(u), 0, 256);
  if (shape == SH_HEART) {                      // two round bumps
    int d = a - 128, h = root(128 * 128 - (d * 128 / 130) * (d * 128 / 130));
    return a < 128 ? -lim(100 + h, 120, 230) : -(100 + h);
  }
  int c = root(256 * 256 - a * a);
  if (shape == SH_CAT) {                        // two pointed ears on a slightly flat head
    int head = c * 200 / 256;
    int ear = a < 70 ? 0 : a < 180 ? 170 + (a - 70) * 86 / 110 : a < 236 ? 256 - (a - 180) * 3 : 0;
    return -(head > ear ? head : ear);
  }
  return -c;
}
int shape_bottom(int shape, int u) {
  int a = lim(abs(u), 0, 256);
  if (shape == SH_HEART) {                      // a point, and round shoulders
    int d = a - 128, line = 250 - a * a / 200 - a * 26 / 256, arc = a > 128 ? root(128 * 128 - d * d) - 100 : -100;
    return line > arc ? line : arc;
  }
  int c = root(256 * 256 - a * a);
  return shape == SH_CAT ? c * 220 / 256 : c;
}
bool in_cake(int shape, int u, int v) { return u > -256 && u < 256 && v >= shape_top(shape, u) && v <= shape_bottom(shape, u); }

// ---------------------------------------------------------------------------
// Syrup
// ---------------------------------------------------------------------------
#define U_OF(x) (((x) * 2 + 1 - SX) * 256 / SX)
#define V_OF(y) (((y) * 2 + 1 - SY) * 256 / SY)

void syrup_clear(Syrup *s) { memset(s, 0, sizeof(*s)); }

void syrup_pour(Syrup *s, int shape, int u, int v, int amount, bool choco) {
  int x = lim((u + 256) * SX / 512, 0, SX - 1), y = lim((v + 256) * SY / 512, 0, SY - 1);
  s->any = true;
  for (int dy = 0; dy <= 1; dy++) for (int dx = 0; dx <= 1; dx++) {
    int a = x + dx, b = y + dy;
    if (a >= SX || b >= SY || !in_cake(shape, U_OF(a), V_OF(b))) continue;
    s->m[b][a] = lim(s->m[b][a] + amount, 0, 255);
    s->choco[b][a] = choco;
  }
}

#define FILM 34       // this much sticks to the pancake

static void give(Syrup *s, int shape, int x, int y, int amount, bool choco, int from_x) {
  if (amount <= 0) return;
  if (x >= 0 && x < SX && y >= 0 && y < SY && in_cake(shape, U_OF(x), V_OF(y))) {
    s->m[y][x] = lim(s->m[y][x] + amount, 0, 255);
    s->choco[y][x] = choco;
  } else if (y >= SY / 2 || (y >= 0 && y > SY / 3)) {        // over the near edge: it drips
    int c = lim(from_x, 0, SX - 1);
    s->drip[c] = lim(s->drip[c] + (amount + 2) / 3, 0, 255);
    s->drip_choco[c] = choco;
  }
}

void syrup_run(Syrup *s, int shape, int tx, int ty) {
  if (!s->any) return;
  static bool odd;
  odd = !odd;
  for (int j = 0; j < SY; j++) {
    int y = ty >= 0 ? SY - 1 - j : j;                         // from the low side up, so nothing moves twice
    for (int i = 0; i < SX; i++) {
      int x = (tx > 0) ? SX - 1 - i : tx < 0 ? i : odd ? i : SX - 1 - i;
      int m = s->m[y][x];
      if (m <= FILM) continue;
      int free_ = m - FILM;
      bool ch = s->choco[y][x];
      int gx = free_ * abs(tx) / 420, gy = free_ * abs(ty) / 520;
      if (abs(tx) > 50 && !gx && rrand(3) == 0) gx = 1;
      if (abs(ty) > 50 && !gy && rrand(3) == 0) gy = 1;
      if (gx + gy > free_) { gx = free_ / 2; gy = free_ - gx; }
      m -= gx + gy;
      s->m[y][x] = m;
      give(s, shape, x + (tx > 0 ? 1 : -1), y, gx, ch, x);
      give(s, shape, x, y + (ty > 0 ? 1 : -1), gy, ch, x);
      // a high blob spreads by itself
      if (m > FILM + 30) {
        static const int8_t DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
        int k = rrand(4), a = x + DX[k], b = y + DY[k];
        int other = a >= 0 && a < SX && b >= 0 && b < SY && in_cake(shape, U_OF(a), V_OF(b)) ? s->m[b][a] : 0;
        int move = (m - other) / 5;
        if (move > 0) { s->m[y][x] = m - move; give(s, shape, a, b, move, ch, x); }
      }
    }
  }
}
