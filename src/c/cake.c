#include "game.h"

// Pancakes: drawn column by column from the outline of their shape, so they can
// turn over in the air with a real thickness. And syrup on top of them.

// ---------------------------------------------------------------------------
// Colours: batter, light, golden, brown, coal, dithered into each other
// ---------------------------------------------------------------------------
static const col RAMP[] = {CREAM, RGB(3, 3, 1), RGB(3, 2, 1), ORANGE, RGB(2, 1, 0), RGB(1, 1, 0), INK, BLACK, BLACK};

// 16 steps per colour of the ramp
static int ramp_pos(int done) {
  static const int16_t D[] = {0, 180, 320, 450, 600, 700, 800, 900, 1000}, P[] = {2, 12, 24, 36, 46, 54, 64, 80, 102};
  for (int i = 1; i < 9; i++) if (done <= D[i]) return P[i - 1] + (P[i] - P[i - 1]) * (done - D[i - 1]) / (D[i] - D[i - 1]);
  return 102;
}

static uint8_t s_noise[256];
static void noise_init(void) {
  if (s_noise[0]) return;
  uint32_t r = 12345;
  uint8_t a[256];
  for (int i = 0; i < 256; i++) { r = r * 1103515245 + 12345; a[i] = r >> 16 & 63; }
  // smoothed, so the pancake gets soft spots
  for (int i = 0; i < 256; i++) s_noise[i] = 1 + (a[i] * 2 + a[(i + 1) & 255] + a[(i + 16) & 255] + a[(i + 17) & 255]) / 5;
}

// dry holes and wet bubbles: where, in 1/256 of the radius
static const int8_t HOLE[14][2] = {{-12, -20}, {35, -50}, {-60, 25}, {70, 20}, {10, 45}, {-85, -30}, {-40, -70}, {88, -25}, {-30, 72}, {48, 70}, {5, -88}, {-95, 15}, {30, 8}, {-50, -18}};

void cake_front(const Cake *c, int cx, int cy, int rx, int cosq, int sinq, int thick_, int slope) {
  noise_init();
  if (rx < 3) return;
  int face = cosq >= 0 ? c->top : !c->top;
  int done = c->done[face];
  int up = cosq >= 0 ? sinq : -sinq;              // the visible side points up or down on the screen
  int t = thick_ * up / 256;
  int yv = cy - t / 2, yo = yv + t;               // middle of the visible side, and of the far one
  int ry = rx * cosq / 256;
  int pos = ramp_pos(done), rim = ramp_pos((c->done[0] + c->done[1]) / 3);
  bool gold = c->shape == SH_GOLD;
  // the rim of the cake is paler than its sides
  col side_c = RAMP[clamp(rim / 16, 0, 4)], side_d = RAMP[clamp(rim / 16 + 1, 1, 6)];
  int32_t du = (256 << 8) / rx;
  int last0 = 0, last1 = 0;
  for (int x = -rx - 1; x <= rx + 1; x++) {
    int u = x * du >> 8, sx = cx + x;
    if (sx < 0 || sx >= W) continue;
    int uc = clamp(u, -252, 252);
    int vt = shape_top(c->shape, uc), vb = shape_bottom(c->shape, uc);
    int dy = x * slope / 256;
    int a = vt * ry / 256, b = vb * ry / 256;
    if (a > b) { int s = a; a = b; b = s; }
    int y0 = (yv < yo ? yv : yo) + a + dy, y1 = (yv > yo ? yv : yo) + b + dy;
    if (x < -rx || x > rx) {                      // the outermost columns are only outline
      for (int y = y0; y <= y1; y++) put(sx, y, INK);
      continue;
    }
    if (x == -rx) { last0 = y0; last1 = y1; }
    // outline, thick enough to close steps between columns
    int o0 = y0 - 2, o1 = y1 + 2;
    if (last0 < o0) o0 = last0;
    if (last1 > o1) o1 = last1;
    last0 = y0; last1 = y1;
    for (int y = o0; y <= o1; y++) if (y < y0 || y > y1) put(sx, y, INK);
    // the rim
    int f0 = yv + a + dy, f1 = yv + b + dy;
    for (int y = y0; y <= y1; y++) if (y < f0 || y > f1) put(sx, y, y == y1 || y == y1 - 1 || y == y0 ? side_d : side_c);
    // the visible side
    if (sx < 0 || sx >= W) continue;
    int uu = u * u >> 8;
    int n = f1 - f0 + 1;
    int32_t dv = n > 1 ? ((vb - vt) << 8) / (n - 1) : 0, v8 = (ry >= 0 ? vt : vb) << 8;
    if (ry < 0) dv = -dv;
    int ys = clamp(f0, 0, H), ye = clamp(f1, -1, H - 1);
    v8 += dv * (ys - f0);
    for (int y = ys; y <= ye; y++, v8 += dv) {
      if (sx < g_min[y] || sx > g_max[y]) continue;
      int v = v8 >> 8, q = uu + (v * v >> 8);     // 0 in the middle, 256 at the edge
      int p = pos;
      if (pos > 12) {
        p += (s_noise[((u + 256 + c->seed * 7) >> 5 & 15) | ((v + 256) >> 5 & 15) << 4] - 32) / 5;   // spots
        if (q > 185) p -= (q - 185) * pos / 210;   // pale edge
        else if (q > 120 && q < 170) p += 6;       // darker ring
      }
      g_row[y][sx] = RAMP[clamp((p + BAYER[y & 3][sx & 3]) >> 4, 0, 8)];
    }
  }
  int aw = abs(ry);
  // holes on a side that has been wet for a while; bubbles while it still is
  int other = c->done[!face], holes = done > 160 ? 14 : clamp((other - 90) / 32, 0, 14);
  if (aw > 5) for (int i = 0; i < holes; i++) {
    int hu = HOLE[i][0] * (c->shape == SH_HEART ? 3 : 4) / 2, hv = HOLE[i][1] * (c->shape == SH_HEART ? 3 : 4) / 2;
    if (!in_cake(c->shape, hu, hv)) continue;
    int hx = cx + hu * rx / 256, hy = yv + hv * ry / 256 + (hx - cx) * slope / 256;
    if (done > 160) {
      if (pos < 60) { hline(hx - 1, hx + (i & 1), hy, RAMP[clamp(pos / 16 + 2, 1, 5)]); }
    } else {
      int r = 1 + (rx * (3 + (i * 5 + g_t / 7) % 4) / 60) * aw / (aw + 8);
      if ((i * 13 + g_t / 9) % 7 == 0) continue;    // this one just popped
      ell(hx, hy, r + 2, r + 1, ORANGE);
      ell(hx, hy, r + 1, r, RGB(3, 3, 1));
      put(hx - 1, hy - r / 2, WHITE); put(hx, hy - r / 2, WHITE);
    }
  }
  // wet batter shines, a golden pancake a little
  if (aw > 6 && c->shape != SH_HEART) {
    int sh = done < 110 ? 5 : gold ? 5 : done < 700 ? 2 : 0;
    for (int i = 0; i < sh; i++) {
      int w = rx / 3 - i * 3;
      if (w > 1) for (int x = -w; x < w; x += done < 110 ? 1 : 2) put(cx - rx / 3 + x, yv - ry / 2 + i - 1 + (x * x) / (rx) * (ry > 0 ? 1 : -1), WHITE);
    }
  }
}

void cake_draw(const Cake *c, int cx, int cy, int rx, int cosq, int thick_, int slope, int glow) {
  if (glow) {
    col g = glow > 1 ? WHITE : GOLDC;
    int ry = rx * abs(cosq) / 256;
    ell(cx, cy, rx + 6 + glow, ry + 6 + glow, g);
  }
  cake_front(c, cx, cy, rx, cosq, 242, thick_, slope);
}

// ---------------------------------------------------------------------------
// Syrup: the grid of rules.c, smoothed to a round-edged puddle with a shine.
// depth = how far it can drip down along the stack.
// ---------------------------------------------------------------------------
void syrup_draw(const Syrup *s, int shape, int cx, int cy, int rx, int ry, int depth) {
  if (!s->any || rx < 8 || ry < 4) return;
  const col AM = RGB(2, 1, 0), AL = RGB(3, 1, 0), CH = INK, CL = RGB(2, 1, 0);
  // drips first, they hang under the edge
  for (int i = 0; i < SX; i++) {
    int d = (s->drip[i] * 2 + s->drip[i ? i - 1 : 0] + s->drip[i < SX - 1 ? i + 1 : i]) / 4;
    if (i % 3 == 1) d = s->drip[i] + d / 2;           // fingers, not a curtain
    if (d < 8) continue;
    int u = (i * 2 + 1 - SX) * 256 / SX, x = cx + u * rx / 256, y0 = cy + shape_bottom(shape, u) * ry / 256;
    int len = d * depth / 150, w = rx / SX + 1;
    int floor_ = depth + 3 + (int)isqrt(256 * 256 - u * u) * 3 / 256;
    if (len > floor_) len = floor_;
    col a = s->drip_choco[i] ? CH : AM, l = s->drip_choco[i] ? CL : ORANGE;
    rect(x - w, y0 - 2, w * 2 + 1, len, a);
    ell(x, y0 + len - 1, w + 1, w, a);
    rect(x - w / 2, y0, 1, len * 2 / 3, l);
    if (len == floor_) ell(x, y0 + len, w + 1 + clamp((d - 100) / 12, 0, 9), 2, a);   // a puddle on the plate
  }
  for (int y = -ry; y <= ry; y++) {
    int sy = cy + y;
    if (sy < 0 || sy >= H) continue;
    int gy = (y + ry) * (SY * 64) / (2 * ry + 1) - 32;
    int j = gy < 0 ? 0 : gy >> 6, fy = gy < 0 ? 0 : gy & 63, j2 = j < SY - 1 ? j + 1 : j;
    int v = y * 256 / ry;
    int prev = 0, shine = 0;
    for (int x = -rx; x <= rx; x++) {
      int gx = (x + rx) * (SX * 64) / (2 * rx + 1) - 32;
      int i = gx < 0 ? 0 : gx >> 6, fx = gx < 0 ? 0 : gx & 63, i2 = i < SX - 1 ? i + 1 : i;
      int m = ((s->m[j][i] * (64 - fx) + s->m[j][i2] * fx) * (64 - fy) + (s->m[j2][i] * (64 - fx) + s->m[j2][i2] * fx) * fy) >> 12;
      if (m < 13) { prev = shine = 0; continue; }
      int sx = cx + x;
      if (sx < g_min[sy] || sx > g_max[sy]) continue;
      if (!in_cake(shape, x * 256 / rx, v)) continue;
      bool ch = s->choco[fy < 32 ? j : j2][fx < 32 ? i : i2];
      col c;
      if (m < 19) c = ch ? BLACK : INK;                     // the rim
      else if (prev && m - prev > 5 && shine < 2) { shine++; c = ch ? RGB(3, 2, 1) : WHITE; }           // light catches the slope on the left
      else c = ch ? (m > 70 ? CH : CL) : BAYER[sy & 3][sx & 3] < (62 - m) / 4 ? AL : AM;
      g_row[sy][sx] = c;
      prev = m;
    }
  }
}
