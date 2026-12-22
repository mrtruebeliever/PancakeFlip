// Synthetic wrists for the flip detector: run by tools/test/run.sh.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "flip.h"
#define PI 3.14159265
static double gx, gy, gz;            // which way is up, for this wrist
static int hits, last_power, last_side, fails;
static double rnd1(void) { return rand() / (double)RAND_MAX * 2 - 1; }
static void feed(double up, double side, double fwd, int vib, int ms) {   // accelerations in mg on top of gravity
  // the push is along gravity; sideways is along the watch's x axis
  double k = 1000 + up;
  Flip f = flip_sample((int)(gx * k + side + rnd1() * 18), (int)(gy * k + fwd + rnd1() * 18), (int)(gz * k + rnd1() * 18), vib, ms);
  if (f.hit) { hits++; last_power = f.power; last_side = f.side; }
}
static void hold(double x, double y) { gx = x; gy = y; gz = -sqrt(1 - x * x - y * y); }
static void rest(int ms) { for (int t = 0; t < ms; t += 10) feed(0, 0, 0, 0, 10); }
// a throw: small dip, push up, stop
static void throw_(double peak, int push, double side, int step) {
  for (int t = 0; t < 90; t += step) feed(-peak * .22 * sin(PI * t / 90), 0, 0, 0, step);
  for (int t = 0; t < push; t += step) feed(peak * sin(PI * t / push), side * sin(PI * t / push), 0, 0, step);
  int stop = push * 5 / 4; double down = peak * .7 < 950 ? peak * .7 : 950;
  for (int t = 0; t < stop; t += step) feed(-down * sin(PI * t / stop), 0, 0, 0, step);
}
static void expect(const char *what, int lo, int hi) {
  int ok = hits >= lo && hits <= hi; if (!ok) fails++;
  if (!ok || getenv("SHOW")) printf("%s %-46s %d (want %d..%d) power %d side %d\n", ok ? "ok  " : "FAIL", what, hits, lo, hi, last_power, last_side);
  hits = 0; flip_reset(); rest(700);
}
static const double POSE[][2] = {{0, 0}, {.25, .1}, {-.25, .1}, {.1, -.5}, {-.55, .35}, {.6, .3}, {0, .7}};
int main(void) {
  for (int lv = FLIP_EASY; lv <= FLIP_HARD; lv++) for (int seed = 0; seed < 40; seed++) for (int p = 0; p < 7; p++) {
    srand(seed); flip_level(lv); hold(POSE[p][0], POSE[p][1]); rest(1500); hits = 0; char n[80];
#define NAME(s) (snprintf(n, sizeof n, "%s, pose %d, level %d", s, p, lv), n)
    rest(20000); expect(NAME("resting"), 0, 0);
    // walking with the watch in view: 2 steps a second
    for (int t = 0; t < 20000; t += 10) feed(260 * sin(2 * PI * t / 500) + 90 * sin(4 * PI * t / 500), 120 * sin(2 * PI * t / 1000), 0, 0, 10);
    if (lv > FLIP_EASY) expect(NAME("walking"), 0, 0); else expect(NAME("walking"), 0, 0);
    // turning the wrist, slowly and quickly
    for (int k = 0; k < 6; k++) for (int t = 0; t < 600; t += 10) { double a = sin(PI * t / 600) * 1.2; gx = sin(a) * (k & 1 ? 1 : -1); gy = 0; gz = -cos(a); feed(60 * sin(PI * t / 300), 0, 0, 0, 10); }
    hold(POSE[p][0], POSE[p][1]); rest(300); expect(NAME("turning the wrist"), 0, 0);
    // button presses: the click arrives before, during or just after the bump
    for (int k = 0; k < 60; k++) {
      double pk = 200 + rand() % 550; int len = 30 + rand() % 50, when = rand() % 50 - 10;
      for (int t = -30; t < 200; t += 10) { if (t <= when && when < t + 10) flip_press(); double b = t >= 0 && t < len ? sin(PI * t / len) : 0; feed(pk * b * .4, -pk * b, pk * b * .3, 0, 10); }
      flip_press(); rest(100 + rand() % 200);
    }
    expect(NAME("60 button presses"), 0, 0);
    // tapping the glass: hard but very short
    for (int k = 0; k < 40; k++) { feed(700 + rand() % 1500, 0, 0, 0, 10); if (k & 1) feed(300, 0, 0, 0, 10); feed(-300, 0, 0, 0, 10); rest(30); flip_press(); rest(200); }
    expect(NAME("40 taps on the glass"), 0, 0);
    // vibration motor
    for (int t = 0; t < 1500; t += 10) feed(900 * sin(t * 1.9), 900 * cos(t * 2.3), 0, 1, 10);
    rest(50); expect(NAME("vibration"), 0, 0);
    // raising the arm slowly to look at the watch
    for (int t = 0; t < 700; t += 10) feed(180 * sin(2 * PI * t / 700), 0, 0, 0, 10);
    expect(NAME("raising the arm"), 0, 0);
    // throws
    int need[4] = {0, 480, 680, 1000};
    for (int k = 0; k < 10; k++) { throw_(need[lv] + 120 + rand() % 300, 110 + rand() % 90, rnd1() * 150, 10); rest(900); }
    expect(NAME("10 small throws"), 10, 10);
    for (int k = 0; k < 10; k++) { throw_(1500 + rand() % 900, 110 + rand() % 90, rnd1() * 300, 10); rest(900); }
    int big = last_power; expect(NAME("10 big throws"), 10, 10);
    throw_(need[lv] + 130, 120, 0, 10); rest(900); if (last_power >= big) { fails++; printf("FAIL power small %d big %d\n", last_power, big); } hits = 0;
    if (p < 3) {   // held normally: a sideways throw knows its side
      throw_(1300, 130, 900, 10); rest(900); if (last_side < 15) { fails++; printf("FAIL %s right: %d\n", NAME(""), last_side); }
      throw_(1300, 130, -900, 10); rest(900); if (last_side > -15) { fails++; printf("FAIL %s left: %d\n", NAME(""), last_side); } hits = 0; flip_reset(); rest(700);
    }
    for (int k = 0; k < 10; k++) { throw_(1300 + rand() % 500, 140 + rand() % 60, 0, 20); rest(900); }
    expect(NAME("10 throws at 50 Hz"), 10, 10);
    // throwing right after pressing: only a real throw counts, and it does count
    for (int k = 0; k < 5; k++) { flip_press(); rest(60); throw_(1700, 160, 0, 10); rest(900); }
    expect(NAME("5 throws just after a press"), 5, 5);
    // the tilt that is left after a throw is the way the watch is held
    throw_(1800, 150, 0, 10); int tx, ty; flip_level_tilt(&tx, &ty);
    if (abs(tx - (int)(gx * 1000)) > 90 || abs(ty - (int)(gy * 1000)) > 90) { fails++; printf("FAIL tilt %d %d, held %d %d\n", tx, ty, (int)(gx * 1000), (int)(gy * 1000)); }
    hits = 0;
  }
  // off means off
  flip_level(FLIP_OFF); hold(0, 0); rest(500); throw_(2500, 200, 0, 10); rest(500); expect("off", 0, 0);
  printf(fails ? "flip detector: %d FAILED\n" : "flip detector: all fine\n", fails);
  return fails != 0;
}
