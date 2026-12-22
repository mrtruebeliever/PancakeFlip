#pragma once
#include <stdbool.h>
#include <stdint.h>

// The rules of Pancake Flip without anything of the watch in it:
// baking, orders, points, unlocking and the running syrup.
// tools/test/test_rules.c plays thousands of orders with them.

// ---- baking ----------------------------------------------------------------
// Each side goes from 0 (batter) to 1000 (coal).
#define D_LIGHT 250
#define D_GOLD 450
#define D_BROWN 700
#define D_BURNT 900
enum { TONE_RAW, TONE_LIGHT, TONE_GOLD, TONE_BROWN, TONE_BURNT };
enum { SH_ROUND, SH_HEART, SH_CAT, SH_GOLD, N_SHAPES };    // which pan

typedef struct {
  int16_t done[2];
  uint8_t top;        // which side is on top, 0 or 1; the other one is baking
  uint8_t size;       // 25 .. 100
  uint8_t flips;      // times flipped
  uint8_t turns;      // most half turns in one throw
  uint8_t wrist;      // flips with the wrist
  uint8_t silly;      // landed on a head, a cat or a lamp
  uint8_t shape, seed;
} Cake;

int tone_of(int done);
int tone_middle(int tone);                                 // the best doneness for this tone
void cake_new(Cake *c, int shape, int seed);
void cake_bake(Cake *c, int ms, int speed, bool gentle);   // speed 100 = normal; gentle = never past golden
void cake_flip(Cake *c, int half_turns, bool wrist);
int cake_ms_to(const Cake *c, int done, int speed);        // how long until the side below gets there

// ---- toppings --------------------------------------------------------------
enum { T_STRAWBERRY, T_BANANA, T_BLUEBERRY, T_CREAM, T_CHERRY, T_STAR, T_SYRUP, T_CHOCO, T_SPRINKLES, T_FACE, N_TOPS };
enum { G_CHEF, G_BUNNY, G_BEAR, G_FROG, G_PENGUIN, G_ELEPHANT, G_UNICORN, G_DINO, N_GUESTS };

// ---- stars and what they open ----------------------------------------------
typedef struct { uint8_t stars, kind, id; } Unlock;        // kind: 0 guest, 1 topping, 2 pan
#define N_UNLOCKS 11
extern const Unlock UNLOCKS[N_UNLOCKS];
bool open_guest(int g, int stars);
bool open_top(int t, int stars);
bool open_pan(int p, int stars);

// ---- orders ----------------------------------------------------------------
typedef struct {
  uint8_t guest, tone, flips, cakes;
  uint8_t top[N_TOPS];         // how many of each
  int32_t patience;            // ms
} Order;

int day_guests(int day);
int day_speed(int day);        // how hot the stove is, 100 = normal
int day_pans(int day);
void order_make(Order *o, int day, int nr, int stars, int last_guest);
int32_t order_time(const Order *o, int day);   // ms that a calm player needs

typedef struct { uint8_t stars, quality; bool perfect; int points; } Result;
// put[] = toppings on the plate, left = patience left in ms, combo = perfect orders in a row so far
Result order_judge(const Order *o, const Cake *cakes, int n, const uint8_t *put, int32_t left, int combo);

// ---- syrup: little hills of it on a grid over the pancake -------------------
#define SX 32
#define SY 16
typedef struct {
  uint8_t m[SY][SX];           // how much
  uint8_t choco[SY][SX];       // 1 = chocolate
  uint8_t drip[SX], drip_choco[SX];   // over the front edge
  bool any;
} Syrup;
bool in_cake(int shape, int u, int v);         // u, v -256..256
void syrup_clear(Syrup *s);
void syrup_pour(Syrup *s, int shape, int u, int v, int amount, bool choco);
void syrup_run(Syrup *s, int shape, int tx, int ty);   // one step; tilt -256..256, right and down the screen
int shape_top(int shape, int u);               // the outline: v of the far and the near edge at u
int shape_bottom(int shape, int u);
int rrand(int n);
