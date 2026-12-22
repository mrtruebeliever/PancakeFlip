#include "flip.h"

// How it works. Lying still, the accelerometer measures 1000 mg, whichever way
// the watch is held. Throwing a pancake pushes the wrist up: for 60 to 250 ms
// the total is well above that, and then below it when the hand stops. Only the
// length of the vector is used, so it does not matter on which wrist or at what
// angle the watch is worn, and turning the wrist slowly never counts.
//
// ---- the thresholds, to tune on a real wrist --------------------------------
//                                        off   easy  normal  hard
static const int16_t PUSH_FROM[4] =      {9999, 1220, 1300,  1400};    // mg: from here on it is a push
static const int16_t PEAK_MIN[4] =       {9999, 1420, 1550,  1850};    // mg: the top of the push
static const int32_t IMPULSE_MIN[4] =    {0,    17000, 26000, 46000};  // mg x ms above 1000: how much push
static const int32_t IMPULSE_SPAN[4] =   {1,    62000, 80000, 100000}; // that much more is power 100
#define PUSH_MS_MIN 28       // shorter is a tap on the glass
#define PUSH_MS_MAX 420      // longer is no throw (a lift, a swing)
#define GAP_MS 22            // the push may drop below PUSH_FROM for this long
#define PRESS_WAIT_MS 50     // a small push waits this long: maybe a button press follows
#define PRESS_GUARD_MS 170   // after a button or a touch, small pushes do not count
#define PRESS_SURE 60000     // mg x ms: no button press is this strong
#define PRESS_SURE_PEAK 1900
#define REST_MS 650          // after a flip
#define BUZZ_MS 90           // after the watch vibrated
// -----------------------------------------------------------------------------

static struct {
  FlipLevel level;
  int32_t hx, hy;            // how the watch is held, Q4
  bool pushing;
  int push_ms, gap_ms, peak;
  int32_t impulse, side;
  int wait_ms;               // > 0: found, waiting for a possible button press
  Flip found;
  int guard_ms, rest_ms, buzz_ms;
} F = {.level = FLIP_NORMAL};

static int32_t root(int32_t v) {
  int32_t r = 0, bit = 1 << 28;
  while (bit > v) bit >>= 2;
  for (; bit; bit >>= 2) {
    if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1;
  }
  return r;
}
static int lim(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static void down(int *v, int ms) { *v = *v > ms ? *v - ms : 0; }

void flip_level(FlipLevel l) { F.level = l & 3; flip_reset(); }

void flip_reset(void) {
  F.pushing = false;
  F.wait_ms = 0;
  F.rest_ms = 250;
}

void flip_press(void) {
  F.guard_ms = PRESS_GUARD_MS;
  if (F.wait_ms > 0) F.wait_ms = 0;     // that little push was the finger
}

void flip_level_tilt(int *x, int *y) { *x = F.hx / 16; *y = F.hy / 16; }

static Flip judge(void) {
  Flip none = {false, 0, 0};
  F.pushing = false;
  bool sure = F.impulse >= PRESS_SURE && F.peak >= PRESS_SURE_PEAK;
  if (F.push_ms < PUSH_MS_MIN || F.push_ms > PUSH_MS_MAX || F.peak < PEAK_MIN[F.level] || F.impulse < IMPULSE_MIN[F.level]) return none;
  if (F.guard_ms && !sure) return none;
  Flip f = {true, lim((F.impulse - IMPULSE_MIN[F.level]) / (IMPULSE_SPAN[F.level] / 100), 0, 100), lim(F.side / (F.impulse / 100 + 1), -100, 100)};
  if (sure) { F.rest_ms = REST_MS; return f; }
  F.found = f;
  F.wait_ms = PRESS_WAIT_MS;
  return none;
}

Flip flip_sample(int x, int y, int z, bool vibrating, int ms) {
  Flip none = {false, 0, 0};
  ms = lim(ms, 1, 60);
  x = lim(x, -8000, 8000); y = lim(y, -8000, 8000); z = lim(z, -8000, 8000);
  down(&F.guard_ms, ms);
  down(&F.rest_ms, ms);
  if (vibrating) F.buzz_ms = BUZZ_MS; else down(&F.buzz_ms, ms);
  if (F.buzz_ms) { F.pushing = false; return none; }

  int total = root((int32_t)x * x + (int32_t)y * y + (int32_t)z * z);
  // the way it is held follows quickly when still, hardly during a jerk
  int calm = total > 800 && total < 1200 ? 12 : 120;
  F.hx += (x * 16 - F.hx) * ms / (calm * 10);
  F.hy += (y * 16 - F.hy) * ms / (calm * 10);
  if (F.level == FLIP_OFF) return none;

  if (F.wait_ms > 0) {
    F.wait_ms -= ms;
    if (F.wait_ms <= 0) { F.wait_ms = 0; F.rest_ms = REST_MS; return F.found; }
    return none;
  }
  if (F.rest_ms) { F.pushing = false; return none; }

  if (total >= PUSH_FROM[F.level]) {
    if (!F.pushing) { F.pushing = true; F.push_ms = F.gap_ms = F.peak = 0; F.impulse = F.side = 0; }
    F.push_ms += ms;
    F.gap_ms = 0;
    if (total > F.peak) F.peak = total;
    F.impulse += (int32_t)(total - 1000) * ms;
    F.side += (int32_t)(x - F.hx / 16) * ms;
    // a big one does not have to wait for its end: that feels faster
    if (F.impulse >= IMPULSE_MIN[F.level] + IMPULSE_SPAN[F.level]) return judge();
  } else if (F.pushing) {
    F.gap_ms += ms;
    if (F.gap_ms > GAP_MS || total < 800) return judge();
  }
  return none;
}
