#pragma once
#include <pebble.h>

typedef enum {
  S_MENU, S_TICK, S_POUR, S_PLOP, S_SPLAT, S_FLIP1, S_FLIP2, S_FLIP3, S_LAND, S_GOLD, S_READY, S_WRONG, S_BURN, S_SLIDE,
  S_BELL, S_SYRUP, S_SPRINKLE, S_CHOMP, S_YUM, S_FANFARE, S_STAR, S_HELLO, S_SAD, S_UNLOCK, S_TITLE, S_COUNT
} Sfx;

extern uint8_t g_volume;   // 0 off .. 3 loud
extern bool g_vibes;

void sfx(Sfx s);           // a small sound never cuts off a big one
void snd_sizzle(int hot);  // call every frame: 0 silent, 1 baking, 2 ready to flip (it sings)
void snd_stop(void);
void buzz(int ms);
