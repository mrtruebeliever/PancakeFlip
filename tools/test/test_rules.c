// Plays orders with robots of different skill, and checks the shapes, the unlocks and the syrup.
//   tools/test/run.sh v      also prints the balance per day
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rules.h"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
static double gauss(void) { return (rand() + (double)rand() + rand() + rand() - 2.0 * RAND_MAX) / RAND_MAX * 1.73; }

typedef struct { const char *name; double miss_ms, slow, forget; bool colour_blind; } Bot;
static const Bot BOTS[] = {
  {"expert", 120, .8, 0, false}, {"adult", 400, 1.1, .03, false}, {"child of 6", 900, 1.9, .1, false}, {"child of 4", 1700, 2.8, .3, true},
};
static int32_t play(const Bot *b, const Order *o, int day, Cake *cakes, uint8_t *put) {
  double t = 1200 * b->slow; int speed = day_speed(day), want = b->colour_blind ? TONE_GOLD : o->tone;
  double bake_all = 0;
  for (int i = 0; i < o->cakes; i++) {
    Cake *c = &cakes[i]; cake_new(c, 0, i); double mine = 1800 * b->slow; c->size = 85;
    int flips = b->forget > rand() / (double)RAND_MAX ? 1 : o->flips;
    // one side to the wanted colour, over, the other side, then the extra flips quickly
    for (int k = 0; k <= flips; k++) {
      int ms = k < 2 ? cake_ms_to(c, tone_middle(want), speed) + (int)(gauss() * b->miss_ms) : (int)(350 * b->slow);
      if (k < 2 && day >= 1 && ms < 250) ms = 250;
      for (int q = 0; q < ms; q += 33) cake_bake(c, 33, speed, false);
      mine += ms;
      if (k < flips) { cake_flip(c, 1 + 2 * (rand() % 3), true); mine += 1400; }
    }
    bake_all += mine + 900;
  }
  t += day_pans(day) > 1 && o->cakes > 1 && b->miss_ms < 500 ? bake_all * .7 : bake_all;
  t += 900;
  for (int i = 0; i < N_TOPS; i++) if (o->top[i]) { t += 900 * b->slow; for (int k = 0; k < o->top[i]; k++) { t += 500 * b->slow; if (rand() / (double)RAND_MAX >= b->forget * .4) put[i]++; } }
  return (int32_t)t;
}

int main(int argc, char **argv) {
  bool verbose = argc > 1; (void)argv;
  // 1. baking: every colour can be reached on both sides, with enough time to hit it
  for (int day = 1; day <= 30; day++) for (int tone = TONE_LIGHT; tone <= TONE_BROWN; tone++) {
    Cake c; cake_new(&c, 0, 0); int in = 0, sp = day_speed(day);
    for (int s = 0; s < 2; s++) {
      in = 0;
      for (int t = 0; t < 20000; t += 33) { Cake q = c; cake_bake(&q, 33, sp, false); c = q; if (tone_of(c.done[!c.top]) == tone) in += 33; if (tone_of(c.done[!c.top]) > tone) break; }
      CHECK(in >= 950, "day %d tone %d side %d lasts only %d ms", day, tone, s, in);
      c.done[!c.top] = tone_middle(tone); cake_flip(&c, 1, false);
      if (!s) CHECK(tone_of(c.done[!c.top]) < tone, "the second side starts too dark");
      if (!s) CHECK(c.done[!c.top] < tone_middle(tone), "side %d starts past the middle", 1);
    }
  }
  // 2. just baking never burns
  { Cake c; cake_new(&c, 0, 0); for (int i = 0; i < 100000; i++) cake_bake(&c, 33, 100, true); CHECK(tone_of(c.done[!c.top]) == TONE_GOLD, "gentle baking ends at %d", c.done[!c.top]);
    cake_flip(&c, 1, false); for (int i = 0; i < 100000; i++) cake_bake(&c, 33, 100, true); CHECK(tone_of(c.done[0]) == TONE_GOLD && tone_of(c.done[1]) == TONE_GOLD, "gentle: %d %d", c.done[0], c.done[1]); }
  // 3. orders ask only for what is there, and robots can serve them
  for (int bi = 0; bi < 4; bi++) for (int day = 1; day <= 14; day++) {
    int late = 0, n = 0, st[4] = {0}, perfect = 0; double use = 0, pts = 0;
    for (int run = 0; run < 400; run++) for (int nr = 0; nr < day_guests(day); nr++) {
      Order o; int stars = rand() % 110; srand(run * 131 + nr * 7 + day * 1009 + bi); order_make(&o, day, nr, stars, rand() % N_GUESTS);
      int kinds = 0; for (int t = 0; t < N_TOPS; t++) if (o.top[t]) { kinds++; CHECK(open_top(t, stars), "topping %d is still locked at %d stars", t, stars); }
      CHECK(kinds >= 1 && kinds <= 4, "%d kinds of topping", kinds); CHECK(open_guest(o.guest, stars) && o.guest != G_CHEF, "guest %d", o.guest);
      CHECK(o.cakes >= 1 && o.cakes <= 3 && o.flips >= 1 && o.flips <= 3 && o.tone >= TONE_LIGHT && o.tone <= TONE_BROWN, "order out of range");
      CHECK(o.patience > order_time(&o, day) * 13 / 10, "day %d: too little patience", day);
      Cake cakes[3]; uint8_t put[N_TOPS] = {0}; int32_t t = play(&BOTS[bi], &o, day, cakes, put); n++; use += (double)t / o.patience;
      if (t > o.patience) { late++; continue; }
      Result r = order_judge(&o, cakes, o.cakes, put, o.patience - t, perfect > 4 ? 4 : 0); CHECK(r.stars >= 1 && r.stars <= 3, "stars %d", r.stars);
      st[r.stars]++; perfect += r.perfect; pts += r.points;
      // done exactly as asked gives three stars and a perfect order, however late
      Cake ideal[3]; for (int i = 0; i < o.cakes; i++) { cake_new(&ideal[i], 0, 0); ideal[i].done[0] = ideal[i].done[1] = tone_middle(o.tone); ideal[i].flips = o.flips; }
      Result q = order_judge(&o, ideal, o.cakes, o.top, 0, 0); CHECK(q.perfect && q.stars == 3, "a perfect order gives %d stars", q.stars);
    }
    if (verbose) printf("%-11s day %2d: too late %4.1f%%, uses %3.0f%% of the patience, stars 1/2/3: %2d/%2d/%2d%%, perfect %2d%%, %4.0f points a guest\n", BOTS[bi].name, day, late * 100. / n, use * 100 / n, st[1] * 100 / n, st[2] * 100 / n, st[3] * 100 / n, perfect * 100 / n, pts / n);
    if (bi <= 1) CHECK(late == 0, "%s is late on day %d", BOTS[bi].name, day);
    if (bi == 2 && day <= 8) CHECK(late * 50 <= n, "a child of 6 is late too often on day %d: %d of %d", day, late, n);
    if (bi == 3 && day <= 2) CHECK(late * 50 <= n, "a child of 4 is late too often on day %d: %d of %d", day, late, n);
  }
  // 4. unlocks: in order, and everything opens
  for (int i = 1; i < N_UNLOCKS; i++) CHECK(UNLOCKS[i].stars > UNLOCKS[i - 1].stars, "unlock %d", i);
  for (int i = 0; i < N_TOPS; i++) CHECK(open_top(i, 100), "topping %d never opens", i);
  // 5. shapes: closed, inside the circle's square, the same left and right
  for (int s = 0; s < N_SHAPES; s++) for (int u = -256; u <= 256; u++) {
    int a = shape_top(s, u), b = shape_bottom(s, u);
    CHECK(a >= -260 && b <= 260, "shape %d at %d: %d..%d", s, u, a, b); CHECK(a == shape_top(s, -u) && b == shape_bottom(s, -u), "shape %d is crooked", s);
    if (abs(u) < 236) CHECK(b >= a, "shape %d has a hole at %d", s, u);
  }
  // 6. syrup: runs the way of the tilt, never grows, comes to rest
  for (int s = 0; s < N_SHAPES; s++) for (int dir = 0; dir < 5; dir++) {
    static const int T[5][2] = {{0, 0}, {200, 0}, {-200, 0}, {0, 200}, {0, -200}};
    Syrup y; syrup_clear(&y); for (int i = 0; i < 30; i++) syrup_pour(&y, s, 0, 0, 6, i & 1);
    long before = 0, after = 0, mx = 0, my = 0; for (int j = 0; j < SY; j++) for (int i = 0; i < SX; i++) before += y.m[j][i];
    for (int i = 0; i < 400; i++) syrup_run(&y, s, T[dir][0], T[dir][1]);
    for (int j = 0; j < SY; j++) for (int i = 0; i < SX; i++) { after += y.m[j][i]; mx += y.m[j][i] * (2 * i + 1 - SX); my += y.m[j][i] * (2 * j + 1 - SY); }
    CHECK(after <= before && after > 0, "syrup %ld -> %ld", before, after);
    if (dir == 1) CHECK(mx > 0, "right"); if (dir == 2) CHECK(mx < 0, "left"); if (dir == 3) CHECK(my > 0, "down"); if (dir == 4) CHECK(my < 0, "up");
    for (int i = 0; i < 200; i++) syrup_pour(&y, s, rand() % 700 - 350, rand() % 700 - 350, 200, 0), syrup_run(&y, s, rand() % 600 - 300, rand() % 600 - 300);
  }
  printf(fails ? "rules: %d FAILED\n" : "rules: all fine\n", fails);
  return fails != 0;
}
