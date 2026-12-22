#pragma once
#include <stdbool.h>
#include <stdint.h>

// The wrist flip: a pan movement, found in the accelerometer samples.
// No Pebble code in here, so tools/test/test_flip.c can test it on a computer.

typedef enum { FLIP_OFF, FLIP_EASY, FLIP_NORMAL, FLIP_HARD } FlipLevel;

typedef struct {
  bool hit;
  int power;   // 0 (just enough) .. 100 (hard)
  int side;    // -100 (thrown to the left) .. 100 (to the right)
} Flip;

void flip_reset(void);
void flip_level(FlipLevel l);
void flip_press(void);                                          // a button or the glass was touched or let go
Flip flip_sample(int x, int y, int z, bool vibrating, int ms);  // one sample in mg, ms since the one before
void flip_level_tilt(int *x, int *y);                           // how the watch is held, smoothed (mg)
