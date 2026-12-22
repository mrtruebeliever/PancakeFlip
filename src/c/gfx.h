#pragma once
#include <pebble.h>

// Everything is drawn straight into the 8-bit frame buffer: backgrounds,
// sprites, shapes. Between gfx_begin() and gfx_end() the GContext
// must not be used; text is drawn after gfx_end().

#define W PBL_DISPLAY_WIDTH
#define H PBL_DISPLAY_HEIGHT
#define CX (W / 2)
#define ROUND PBL_IF_ROUND_ELSE(1, 0)

// A colour is a raw GColor8 byte; each channel is 0..3.
typedef uint8_t col;
#define RGB(r, g, b) ((col)(0xC0 | (r) << 4 | (g) << 2 | (b)))
#define BLACK RGB(0, 0, 0)
#define WHITE RGB(3, 3, 3)
#define NONE 0  // transparent / "no tint"

// A palette bitmap with its own copy of the palette, so scenes can recolour.
typedef struct {
  GBitmap *bmp;
  const uint8_t *data;
  uint16_t stride;
  uint8_t bpp;
  int16_t w, h;
  col pal[16];
} Bmp;

void bmp_load(Bmp *b, uint32_t res);
void bmp_free(Bmp *b);

bool gfx_begin(GContext *ctx);
void gfx_end(GContext *ctx);

void px(int x, int y, col c);
void hline(int x0, int x1, int y, col c);          // both ends included
void hdither(int x0, int x1, int y, col c);        // every other pixel
void rect(int x, int y, int w, int h, col c);
void ell(int cx, int cy, int rx, int ry, col c);
void ell_o(int cx, int cy, int rx, int ry, col c, col outline);  // 2 px outline
void tri(GPoint a, GPoint b, GPoint c, col color);
void line(int x0, int y0, int x1, int y1, int thick, col c);

void bg(const Bmp *b, int y0, int y1);             // full-width background rows
// Cell (sx, sy, sw, sh) centred on (cx, cy), scaled by scale/256. A tint paints
// every solid pixel in that colour; flip mirrors left-right.
void spr(const Bmp *b, int sx, int sy, int sw, int sh, int cx, int cy, int scale, bool flip, col tint);
// 1-bit art: rows of '#' (colour) and '.' (nothing)
void bits(const char *const *rows, int n, int cx, int cy, int scale, col c);

void fade_white(int level);                        // 0..16, dithered
void darken(int y0, int y1);                       // half as bright
void iris(int cx, int cy, int r, col c);           // everything outside the circle

void bmp_row(const Bmp *b, int by, int x0, int y);  // row by of a 4-bit picture on screen row y (scrolling)
void bmp_row_twin(const Bmp *b, int by, int y);     // the same, and once more mirrored: a symmetrical picture
// Like spr(), with separate width and height (kx, ky / 256) and a lean: the top
// moves skew/256 of the height to the right, the bottom to the left.
void sprz(const Bmp *b, int sx, int sy, int sw, int sh, int cx, int cy, int kx, int ky, int skew, bool flip, col tint);
#define SPR(b, cx, cy, kx, ky, skew) sprz(b, 0, 0, (b)->w, (b)->h, cx, cy, kx, ky, skew, false, NONE)

void thick(int x0, int y0, int x1, int y1, int d, col c);       // a line with round ends
void puff(int cx, int cy, int r, int density, col c);           // dithered disc: steam, density 0..16
void poly_star(int cx, int cy, int r, int32_t angle, col c, col outline);
void heart(int cx, int cy, int r, col c, col outline);

// Round cartoon letters made of thick strokes, any size: capitals, digits, ! ? + - : . / x
// h = height of a capital. wave > 0 lets the letters bob, time comes from g_wave.
extern int g_wave;
int text_w(const char *s, int h);
void text(const char *s, int cx, int y, int h, col fill, col outline, int wave);
void text_l(const char *s, int x, int y, int h, col fill, col outline);

// The frame buffer itself, for pancakes and syrup
extern uint8_t *g_row[H];
extern int16_t g_min[H], g_max[H];
extern const uint8_t BAYER[4][4];                  // 0..15
static inline void put(int x, int y, col c) { if (y >= 0 && y < H && x >= g_min[y] && x <= g_max[y]) g_row[y][x] = c; }

int32_t isqrt(int32_t v);
int rnd(int n);                                    // 0..n-1
int clamp(int v, int lo, int hi);
int sin_s(int32_t angle, int amp);                 // amp * sin(angle)
int cos_s(int32_t angle, int amp);
