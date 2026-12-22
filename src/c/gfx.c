#include "gfx.h"

static GBitmap *s_fb;
uint8_t *g_row[H];
int16_t g_min[H], g_max[H];
int g_wave;
const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

int32_t isqrt(int32_t v) {
  if (v <= 0) return 0;
  int32_t r = 0, bit = 1 << 28;
  while (bit > v) bit >>= 2;
  while (bit) {
    if (v >= r + bit) {
      v -= r + bit;
      r = (r >> 1) + bit;
    } else {
      r >>= 1;
    }
    bit >>= 2;
  }
  return r;
}

int rnd(int n) { return n > 0 ? rand() % n : 0; }
int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
int sin_s(int32_t a, int amp) { return sin_lookup(a & 0xFFFF) * amp / TRIG_MAX_RATIO; }
int cos_s(int32_t a, int amp) { return cos_lookup(a & 0xFFFF) * amp / TRIG_MAX_RATIO; }

// ---------------------------------------------------------------------------
// Bitmaps
// ---------------------------------------------------------------------------
void bmp_load(Bmp *b, uint32_t res) {
  bmp_free(b);
  b->bmp = gbitmap_create_with_resource(res);
  if (!b->bmp) return;
  b->data = gbitmap_get_data(b->bmp);
  b->stride = gbitmap_get_bytes_per_row(b->bmp);
  GRect r = gbitmap_get_bounds(b->bmp);
  b->w = r.size.w;
  b->h = r.size.h;
  switch (gbitmap_get_format(b->bmp)) {
    case GBitmapFormat1BitPalette: b->bpp = 1; break;
    case GBitmapFormat2BitPalette: b->bpp = 2; break;
    case GBitmapFormat4BitPalette: b->bpp = 4; break;
    default: b->bpp = 8; break;
  }
  if (b->bpp < 8) {
    GColor *p = gbitmap_get_palette(b->bmp);
    for (int i = 0; i < 1 << b->bpp; i++) b->pal[i] = p[i].argb;
  }
}

void bmp_free(Bmp *b) {
  if (b->bmp) gbitmap_destroy(b->bmp);
  memset(b, 0, sizeof(*b));
}

static inline col bmp_px(const Bmp *b, int x, int y) {
  const uint8_t *r = b->data + y * b->stride;
  switch (b->bpp) {
    case 4: return b->pal[(r[x >> 1] >> (x & 1 ? 0 : 4)) & 15];
    case 2: return b->pal[(r[x >> 2] >> (6 - 2 * (x & 3))) & 3];
    case 1: return b->pal[(r[x >> 3] >> (7 - (x & 7))) & 1];
    default: return r[x];
  }
}

// ---------------------------------------------------------------------------
// Frame buffer
// ---------------------------------------------------------------------------
bool gfx_begin(GContext *ctx) {
  s_fb = graphics_capture_frame_buffer(ctx);
  if (!s_fb) return false;
  for (int y = 0; y < H; y++) {
    GBitmapDataRowInfo r = gbitmap_get_data_row_info(s_fb, y);
    g_row[y] = r.data;
    g_min[y] = r.min_x;
    g_max[y] = r.max_x;
  }
  return true;
}

void gfx_end(GContext *ctx) {
  graphics_release_frame_buffer(ctx, s_fb);
  s_fb = NULL;
}

void px(int x, int y, col c) {
  if (y >= 0 && y < H && x >= g_min[y] && x <= g_max[y]) g_row[y][x] = c;
}

void hline(int x0, int x1, int y, col c) {
  if (y < 0 || y >= H) return;
  if (x0 < g_min[y]) x0 = g_min[y];
  if (x1 > g_max[y]) x1 = g_max[y];
  if (x1 >= x0) memset(g_row[y] + x0, c, x1 - x0 + 1);
}

void hdither(int x0, int x1, int y, col c) {
  if (y < 0 || y >= H) return;
  if (x0 < g_min[y]) x0 = g_min[y];
  if (x1 > g_max[y]) x1 = g_max[y];
  for (int x = x0 + ((x0 + y) & 1); x <= x1; x += 2) g_row[y][x] = c;
}

void rect(int x, int y, int w, int h, col c) {
  for (int i = 0; i < h; i++) hline(x, x + w - 1, y + i, c);
}

void ell(int cx, int cy, int rx, int ry, col c) {
  if (rx <= 0 || ry <= 0) return;
  for (int y = -ry; y <= ry; y++) {
    int w = isqrt((int32_t)(ry * ry - y * y) * 64) * rx / (ry * 8);
    hline(cx - w, cx + w, cy + y, c);
  }
}

void ell_o(int cx, int cy, int rx, int ry, col c, col outline) {
  ell(cx, cy, rx, ry, outline);
  ell(cx, cy, rx - 2, ry - 2, c);
}

void tri(GPoint a, GPoint b, GPoint c, col color) {
  GPoint t;
  if (b.y < a.y) { t = a; a = b; b = t; }
  if (c.y < a.y) { t = a; a = c; c = t; }
  if (c.y < b.y) { t = b; b = c; c = t; }
  for (int y = a.y; y <= c.y; y++) {
    int xl = c.y == a.y ? a.x : a.x + (c.x - a.x) * (y - a.y) / (c.y - a.y);
    int xr = y < b.y ? a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y)
           : c.y == b.y ? b.x : b.x + (c.x - b.x) * (y - b.y) / (c.y - b.y);
    if (xl > xr) { int s = xl; xl = xr; xr = s; }
    hline(xl, xr, y, color);
  }
}

void line(int x0, int y0, int x1, int y1, int thick, col c) {
  int dx = abs(x1 - x0), dy = abs(y1 - y0), n = dx > dy ? dx : dy;
  for (int i = 0; i <= n; i++) {
    int x = n ? x0 + (x1 - x0) * i / n : x0, y = n ? y0 + (y1 - y0) * i / n : y0;
    rect(x - thick / 2, y - thick / 2, thick, thick, c);
  }
}

void bg(const Bmp *b, int y0, int y1) {
  if (!b->data) {
    for (int y = y0; y < y1; y++) hline(0, W - 1, y, RGB(1, 1, 2));
    return;
  }
  if (y1 > b->h) y1 = b->h;
  for (int y = y0; y < y1; y++) {
    uint8_t *d = g_row[y];
    int x = g_min[y], xe = g_max[y];
    if (b->bpp == 4) {
      const uint8_t *r = b->data + y * b->stride;
      if (x & 1) { d[x] = b->pal[r[x >> 1] & 15]; x++; }
      for (; x < xe; x += 2) {
        uint8_t v = r[x >> 1];
        d[x] = b->pal[v >> 4];
        d[x + 1] = b->pal[v & 15];
      }
      if (x == xe) d[x] = b->pal[r[x >> 1] >> 4];
    } else {
      for (; x <= xe; x++) d[x] = bmp_px(b, x, y);
    }
  }
}

void spr(const Bmp *b, int sx, int sy, int sw, int sh, int cx, int cy, int scale, bool flip, col tint) {
  if (!b->data || scale < 16) return;
  int dw = sw * scale / 256, dh = sh * scale / 256;
  int x0 = cx - dw / 2, y0 = cy - dh / 2;
  for (int j = 0; j < dh; j++) {
    int y = y0 + j;
    if (y < 0 || y >= H) continue;
    int v = sy + j * 256 / scale;
    if (v >= sy + sh) v = sy + sh - 1;
    for (int i = 0; i < dw; i++) {
      int x = x0 + i;
      if (x < g_min[y] || x > g_max[y]) continue;
      int u = sx + i * 256 / scale;
      if (u >= sx + sw) u = sx + sw - 1;
      if (flip) u = 2 * sx + sw - 1 - u;
      col c = bmp_px(b, u, v);
      if (c & 0xC0) g_row[y][x] = tint ? tint : c;
    }
  }
}

void bits(const char *const *rows, int n, int cx, int cy, int scale, col c) {
  int w = strlen(rows[0]);
  int x0 = cx - w * scale / 2, y0 = cy - n * scale / 2;
  for (int j = 0; j < n; j++) {
    for (int i = 0; i < w; i++) {
      if (rows[j][i] == '#') rect(x0 + i * scale, y0 + j * scale, scale, scale, c);
    }
  }
}

// ---------------------------------------------------------------------------
// Full-screen effects
// ---------------------------------------------------------------------------
void fade_white(int level) {
  if (level <= 0) return;
  for (int y = 0; y < H; y++) {
    for (int x = g_min[y]; x <= g_max[y]; x++) {
      if (BAYER[y & 3][x & 3] < level) g_row[y][x] = WHITE;
    }
  }
}

// Rows of a 4-bit picture, its left edge at x0.
void bmp_row(const Bmp *b, int by, int x0, int y) {
  if (y < 0 || y >= H || !b->data || b->bpp != 4) return;
  const uint8_t *r = b->data + by * b->stride;
  uint8_t *d = g_row[y];
  int i = g_min[y] - x0, e = g_max[y] - x0;
  if (i < 0) i = 0;
  if (e > b->w - 1) e = b->w - 1;
  d += x0;
  if (i & 1) { d[i] = b->pal[r[i >> 1] & 15]; i++; }
  for (; i < e; i += 2) {
    uint8_t v = r[i >> 1];
    d[i] = b->pal[v >> 4];
    d[i + 1] = b->pal[v & 15];
  }
  if (i == e) d[i] = b->pal[r[i >> 1] >> 4];
}

void bmp_row_twin(const Bmp *b, int by, int y) {
  bmp_row(b, by, 0, y);
  if (y < 0 || y >= H || !b->data) return;
  uint8_t *d = g_row[y];
  for (int x = W / 2; x <= g_max[y]; x++) d[x] = d[W - 1 - x];
}

void darken(int y0, int y1) {
  for (int y = y0 < 0 ? 0 : y0; y < y1 && y < H; y++) {
    uint8_t *d = g_row[y];
    for (int x = g_min[y]; x <= g_max[y]; x++) d[x] = 0xC0 | ((d[x] >> 1) & 0x15);
  }
}


void iris(int cx, int cy, int r, col c) {
  for (int y = 0; y < H; y++) {
    int dy = y - cy, w = abs(dy) < r ? isqrt(r * r - dy * dy) : -1;
    if (w < 0) { hline(0, W - 1, y, c); continue; }
    hline(0, cx - w - 1, y, c);
    hline(cx + w + 1, W - 1, y, c);
  }
}

void sprz(const Bmp *b, int sx, int sy, int sw, int sh, int cx, int cy, int kx, int ky, int skew, bool flip, col tint) {
  if (!b->data || b->bpp != 4 || kx < 16 || ky < 16) return;
  int dw = sw * kx / 256, dh = sh * ky / 256;
  int x0 = cx - dw / 2, y0 = cy - dh / 2;
  int32_t du = (sw << 16) / dw, dv = (sh << 16) / dh;
  if (flip) du = -du;
  for (int j = 0; j < dh; j++) {
    int y = y0 + j;
    if (y < 0 || y >= H) continue;
    const uint8_t *r = b->data + (sy + (j * dv >> 16)) * b->stride;
    int x = x0 + (dh / 2 - j) * skew / 256;
    int32_t u = flip ? ((sx + sw) << 16) - 1 : sx << 16;
    int i = 0, n = dw;
    if (x < g_min[y]) { i = g_min[y] - x; u += du * i; }
    if (x + n - 1 > g_max[y]) n = g_max[y] - x + 1;
    uint8_t *d = g_row[y] + x;
    for (; i < n; i++, u += du) {
      int q = u >> 16;
      col c = b->pal[(r[q >> 1] >> (q & 1 ? 0 : 4)) & 15];
      if (c & 0xC0) d[i] = tint ? tint : c;
    }
  }
}

// ---------------------------------------------------------------------------
// Round brush
// ---------------------------------------------------------------------------
static void dab(int cx, int cy, int d, col c) {
  static uint8_t half[24], last;
  if (d < 1) return;
  if (d <= 2) { rect(cx - d / 2, cy - d / 2, d, d, c); return; }
  if (d > 47) { ell(cx, cy, d / 2, d / 2, c); return; }
  int r = d / 2;
  if (last != d) {
    last = d;
    for (int i = 0; i <= r; i++) half[i] = isqrt((d * d - 4 * i * i) / 4);
  }
  for (int i = -r; i <= r; i++) hline(cx - half[abs(i)], cx + half[abs(i)], cy + i, c);
}

void thick(int x0, int y0, int x1, int y1, int d, col c) {
  int dx = abs(x1 - x0), dy = abs(y1 - y0), n = dx > dy ? dx : dy, step = d > 7 ? d / 4 : 1;
  n = (n + step - 1) / step;
  for (int i = 0; i <= n; i++) dab(n ? x0 + (x1 - x0) * i / n : x0, n ? y0 + (y1 - y0) * i / n : y0, d, c);
}

void puff(int cx, int cy, int r, int density, col c) {
  for (int y = -r; y <= r; y++) {
    if (cy + y < 0 || cy + y >= H) continue;
    int w = isqrt(r * r - y * y);
    for (int x = -w; x <= w; x++) if (BAYER[(cy + y) & 3][(cx + x) & 3] < density) put(cx + x, cy + y, c);
  }
}

void poly_star(int cx, int cy, int r, int32_t a, col c, col outline) {
  for (int pass = outline ? 0 : 1; pass < 2; pass++) {
    int o = pass ? r : r + 3, in = pass ? r * 45 / 100 : r * 45 / 100 + 3;
    GPoint m = GPoint(cx, cy);
    for (int i = 0; i < 5; i++) {
      int32_t t = a + i * 13107;
      GPoint tip = GPoint(cx + sin_s(t, o), cy - cos_s(t, o));
      GPoint l = GPoint(cx + sin_s(t - 6554, in), cy - cos_s(t - 6554, in)), q = GPoint(cx + sin_s(t + 6554, in), cy - cos_s(t + 6554, in));
      col k = pass ? c : outline;
      tri(tip, l, m, k);
      tri(tip, q, m, k);
    }
  }
}

void heart(int cx, int cy, int r, col c, col outline) {
  for (int pass = outline ? 0 : 1; pass < 2; pass++) {
    int g = pass ? 0 : 2;
    col k = pass ? c : outline;
    int b = r * 56 / 100;
    ell(cx - b + 1, cy - r / 3, b + g, b + g, k);
    ell(cx + b - 1, cy - r / 3, b + g, b + g, k);
    tri(GPoint(cx - r - g, cy), GPoint(cx + r + g, cy), GPoint(cx, cy + r + g + g / 2), k);
  }
  if (r > 5) ell(cx - r / 2, cy - r / 2, r / 6 + 1, r / 6, WHITE);
}

// ---------------------------------------------------------------------------
// Letters: strokes on a grid of 12 high; pairs of hex digits x y, a space
// lifts the pen. The first digit is the width.
// ---------------------------------------------------------------------------
static const char *const GLYPH[] = {
  ['!' - ' '] = "00007 0C0C", ['+' - ' '] = "60666 3339", ['-' - ' '] = "50656", ['.' - ' '] = "00C0C", ['/' - ' '] = "6600C", [':' - ' '] = "00404 0A0A",
  ['0' - ' '] = "8305083895C3C090330", ['1' - ' '] = "302303C", ['2' - ' '] = "8022060828" "40C8C", ['3' - ' '] = "80120608284663666888A6C2C0B",
  ['4' - ' '] = "86C600888", ['5' - ' '] = "8701005558" "78A6C2C0A", ['6' - ' '] = "8703106092C6C8A886616", ['7' - ' '] = "800803C",
  ['8' - ' '] = "846141230507274460" "80A2C6C8A8846", ['9' - ' '] = "886260402206082865C",
  ['?' - ' '] = "8022060828447 4C4C",
  ['A' - ' '] = "80C408C 2868", ['B' - ' '] = "80C0050717456065688" "8A6C0C", ['C' - ' '] = "88260300309" "3C6C8A", ['D' - ' '] = "80040838" "94C0C00",
  ['E' - ' '] = "770000C7C 0666", ['F' - ' '] = "770000C 0666", ['G' - ' '] = "882603003093C6C8A8757", ['H' - ' '] = "8000C 808C 0686", ['I' - ' '] = "0000C",
  ['J' - ' '] = "660694C2C09", ['K' - ' '] = "8000C 8007 358C", ['L' - ' '] = "7000C7C", ['M' - ' '] = "A0C0057A0AC", ['N' - ' '] = "80C008C80",
  ['O' - ' '] = "8305083895C3C090330", ['P' - ' '] = "80C005082855707", ['Q' - ' '] = "8305083895C3C090330 588C", ['R' - ' '] = "80C005082855707 478C",
  ['S' - ' '] = "88260200204266688" "8A6C2C0A", ['T' - ' '] = "80080 404C", ['U' - ' '] = "800093C5C8980", ['V' - ' '] = "8004C80", ['W' - ' '] = "A002C548CA0",
  ['X' - ' '] = "8008C 800C", ['Y' - ' '] = "8004680 464C", ['Z' - ' '] = "800800C8C",
  ['x' - ' '] = "6056B 650B",
};
static int hexv(char c) { return c <= '9' ? c - '0' : c - 'A' + 10; }

#define STROKE(h) ((h) < 9 ? 2 : (h) < 19 ? (h) / 5 : (h) * 30 / 100)
static const char *glyph(char ch) {
  int i = ch - ' ';
  return i > 0 && i < (int)ARRAY_LENGTH(GLYPH) ? GLYPH[i] : NULL;
}
static int advance(char ch, int h) {
  const char *g = glyph(ch);
  int t = STROKE(h);
  return (g ? hexv(g[0]) * (h - t) / 12 + t : (h - t) / 3) + (h < 14 ? 2 : h / 9 + 1);
}
int text_w(const char *s, int h) {
  int w = 0;
  for (; *s; s++) w += advance(*s, h);
  return w;
}

static void strokes(const char *g, int x, int y, int k, int d, col c) {
  int lx = 0, ly = 0;
  bool pen = false;
  for (g++; *g; g++) {
    if (*g == ' ') { pen = false; continue; }
    int nx = x + hexv(g[0]) * k / 12, ny = y + hexv(g[1]) * k / 12;
    if (pen) thick(lx, ly, nx, ny, d, c);
    lx = nx; ly = ny;
    pen = true;
    g++;
  }
}

static void text_at(const char *s, int x, int y, int h, col fill, col outline, int wave) {
  int t = STROKE(h), k = h - t, o = h < 16 ? 2 : h < 30 ? 3 : 4;
  for (int pass = outline ? 0 : 1; pass < 3; pass++) {
    int px_ = x, n = 0;
    if (pass == 2 && h < 20) break;
    for (const char *p = s; *p; p++, n++) {
      const char *g = glyph(*p);
      int dy = wave ? sin_s(g_wave * 1500 + n * 9000, wave) : 0;
      if (g) {
        if (pass == 0) strokes(g, px_ + t / 2, y + t / 2 + dy + (h >= 20 ? 1 : 0), k, t + 2 * o, outline);
        else if (pass == 1) strokes(g, px_ + t / 2, y + t / 2 + dy, k, t, fill);
        else {                                              // a shine at the start of the first stroke
          int x0 = px_ + t / 2 + hexv(g[1]) * k / 12, y0 = y + t / 2 + dy + hexv(g[2]) * k / 12, x1 = px_ + t / 2 + hexv(g[3]) * k / 12, y1 = y + t / 2 + dy + hexv(g[4]) * k / 12;
          int d = t / 5;
          thick(x0 + (x1 - x0) / 8 - d, y0 + (y1 - y0) / 8 - d, x0 + (x1 - x0) * 5 / 8 - d, y0 + (y1 - y0) * 5 / 8 - d, t / 4 + 1, WHITE);
        }
      }
      px_ += advance(*p, h);
    }
  }
}
void text(const char *s, int cx, int y, int h, col fill, col outline, int wave) {
  text_at(s, cx - (text_w(s, h) - (h < 14 ? 2 : h / 9 + 1)) / 2, y, h, fill, outline, wave);
}
void text_l(const char *s, int x, int y, int h, col fill, col outline) { text_at(s, x, y, h, fill, outline, 0); }
