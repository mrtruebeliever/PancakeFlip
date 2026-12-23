#pragma once
#include "flip.h"
#include "gfx.h"
#include "rules.h"
#include "snd.h"

// Sizes are for the Time 2; the Round 2 is 1.2 times as big.
#define U(v) ((v) * PBL_IF_ROUND_ELSE(6, 5) / 5)
#define TICK_MS 33
#define SEC(s) ((int)((s) * 1000 / TICK_MS))

#define INK RGB(1, 0, 0)          // rims
#define GOLDC RGB(3, 3, 0)
#define ORANGE RGB(3, 2, 0)
#define RED RGB(3, 0, 0)
#define CREAM RGB(3, 3, 2)

typedef enum { SC_TITLE, SC_OPTIONS, SC_STOVE, SC_COUNTER, SC_PLATE, SC_DAY, SC_OVER, SC_NEW } Scene;
typedef enum { M_FREE, M_ORDERS } Mode;

typedef struct {
  uint8_t ver, volume, vibes, wrist, pan, mode, flips_seen, pad;
  uint16_t stars, cakes;          // all stars ever, all pancakes ever
  int32_t high, score;
  uint8_t day, nr, hearts, combo; // the running game of orders; day 0 = none
} Save;
extern Save g_save;

typedef struct {
  Scene scene;
  Mode mode;
  int t;                          // frames in this scene
  int ms;                         // real time of this frame
  bool paused;
  int tx, ty;                     // tilt against how the watch was held: -256..256, right and down the screen
  bool held;                      // SELECT or a finger is down
  int bank;                       // stars when the round started, to find unlocks
  Order order;
  int32_t left;                   // patience left, ms
  Cake cakes[4];                  // done, on the plate
  uint8_t n_cakes;
  uint8_t put[N_TOPS];
  Result result;
  int day_stars;
  bool lost_guest;
} Game;
extern Game G;
extern int g_t;

// main.c
void go(Scene s);                 // closes the round curtain, then changes
bool changing(void);
void save_store(void);
void next_guest(void);
void guest_leaves(void);          // out of patience
int unlock_kind(int *id);         // what the last round opened: 0 guest, 1 topping, 2 pan, -1 nothing
int32_t speech(const char *s, col c);  // a big word that pops up and floats away

// particles, over everything
typedef enum { P_CRUMB, P_STEAM, P_SMOKE, P_SPARK, P_HEART, P_CONFETTI, P_DROP, P_STAR } PartKind;
void part(PartKind k, int x, int y, int vx, int vy, int life, col c);   // speeds in 1/16 px a frame
void parts_tick(void);
void parts_draw(int cam);
void parts_clear(void);

// ---- cake.c ----------------------------------------------------------------
// A pancake seen at an angle. cosq = 256 * cos of the angle between the eye and the
// side on top (85 = lying in the pan, negative = we look at its underside).
#define COS_PAN 86
#define COS_PLATE 118
void cake_draw(const Cake *c, int cx, int cy, int rx, int cosq, int thick, int slope, int glow);
void cake_front(const Cake *c, int cx, int cy, int rx, int cosq, int sinq, int thick, int slope);
void syrup_draw(const Syrup *s, int shape, int cx, int cy, int rx, int ry, int depth);

// ---- chef.c ----------------------------------------------------------------
typedef enum { E_OPEN, E_HAPPY, E_WIDE, E_CLOSED, E_STAR, E_DIZZY, E_SAD, E_HALF } Eyes;
typedef enum { M_SMILE, M_GRIN, M_O, M_BIG, M_FLAT, M_CHEW, M_LICK, M_SAD } Mouth;
typedef struct {
  int x, y;                       // middle of the head
  int sq;                         // height / 256, the width does the opposite
  int skew;
  int look_x, look_y;             // -100 .. 100
  Eyes eyes;
  Mouth mouth;
  bool blink;
} Face;
void chef_load(bool body);
void chef_free(void);
void chef_draw(const Face *f, int hat_dy, int hat_sq);
void chef_body(int x, int y);
void guest_load(int g);           // G_CHEF is the chef himself
void guest_draw(const Face *f, bool hat);
void guest_body(int x, int y, int table_y, int bob, bool arms_up);
void face_calm(Face *f, int x, int y);     // breathing, blinking
void eye(int x, int y, int rx, int ry, Eyes e, int lx, int ly, col iris, col lid, int side);

// ---- stove.c, plate.c ------------------------------------------------------
extern Bmp g_wall[2], g_items;
void wall_load(void);
void wall_draw(int cam, int y1);
void item(int cell, int cx, int cy, int k);
enum { I_SHAKER = 8, I_FACE, I_BELL, I_PAN, I_LADLE, I_FLIP, I_PLATE, I_HEART };
int item_of_top(int top);
void hint(int which, int cell, bool strong);   // 0 up, 1 select, 2 down: a sign next to the button
void ticket_draw(bool tops);
void hud_draw(void);

void stove_enter(bool demo);
void stove_leave(void);
void stove_tick(void);
void stove_draw(void);
void stove_button(int b, bool down);           // 0 up, 1 select, 2 down
void stove_touch(int kind, int x, int y);      // 0 down, 1 move, 2 up
void stove_flip(int power, int side, bool wrist);
int stove_flips(void);                         // how often the pancake in the chosen pan was flipped
int stove_cam(void);                           // how far the camera is up
void stove_release(void);                      // UP counts as let go, without a flip
bool stove_busy(void);                         // a flip now would do something

void plate_enter(void);
void plate_leave(void);
void plate_tick(void);
void plate_draw(void);
void plate_button(int b, bool down);
void plate_touch(int kind, int x, int y);

bool plate_served(void);

#ifdef GAME_TEST
void robot(void);
void stove_robot(int *hold);
void plate_robot(int *hold);
#endif
