#include "game.h"

// The chef (a red panda) and the guests. Heads are pictures, faces are drawn
// here so they can look at the pancake, chew, laugh and get dizzy.

static Bmp s_head, s_hat, s_body, s_guest;
static int s_who;

typedef struct {
  uint32_t res;
  int8_t ex, ey, rx, ry;          // eyes: from the middle of the picture
  int8_t mx, my;                  // mouth
  uint8_t iris, lid;              // colours
  uint8_t fur, dark, line, bib;   // body
  int8_t top;                     // where a hat or a pancake would sit
} Species;

static const Species SP[N_GUESTS] = {
  [G_CHEF] =     {0, 17, 0, 9, 11, 0, 20, RGB(2, 1, 0), RGB(3, 1, 0), WHITE, RGB(2, 2, 3), INK, RED, -28},
  [G_BUNNY] =    {RESOURCE_ID_GUEST_BUNNY, 17, 9, 9, 12, 0, 29, RGB(1, 1, 3), WHITE, WHITE, RGB(2, 2, 3), INK, RGB(3, 1, 2), -14},
  [G_BEAR] =     {RESOURCE_ID_GUEST_BEAR, 18, 6, 8, 10, 0, 28, RGB(2, 1, 0), RGB(2, 1, 0), RGB(2, 1, 0), INK, BLACK, RGB(0, 2, 0), -20},
  [G_FROG] =     {RESOURCE_ID_GUEST_FROG, 23, -8, 12, 13, 0, 23, RGB(3, 2, 0), RGB(1, 3, 0), RGB(1, 3, 0), RGB(0, 2, 0), RGB(0, 1, 0), RED, -22},
  [G_PENGUIN] =  {RESOURCE_ID_GUEST_PENGUIN, 15, 9, 8, 11, 0, 34, RGB(0, 2, 2), WHITE, RGB(0, 0, 2), RGB(0, 0, 1), BLACK, GOLDC, -30},
  [G_ELEPHANT] = {RESOURCE_ID_GUEST_ELEPHANT, 15, 2, 8, 10, -13, 28, RGB(1, 1, 3), RGB(1, 2, 3), RGB(1, 2, 3), RGB(1, 1, 2), RGB(0, 0, 1), GOLDC, -28},
  [G_UNICORN] =  {RESOURCE_ID_GUEST_UNICORN, 17, 9, 8, 12, 0, 34, RGB(2, 1, 3), WHITE, WHITE, RGB(2, 2, 3), INK, RGB(1, 3, 3), -20},
  [G_DINO] =     {RESOURCE_ID_GUEST_DINO, 18, 4, 9, 11, 0, 28, RGB(0, 3, 0), RGB(2, 1, 3), RGB(2, 1, 3), RGB(1, 0, 2), RGB(0, 0, 1), RGB(0, 3, 1), -26},
};

void chef_load(bool body) {
  if (!s_head.bmp) bmp_load(&s_head, RESOURCE_ID_CHEF_HEAD);
  if (!s_hat.bmp) bmp_load(&s_hat, RESOURCE_ID_CHEF_HAT);
  if (body && !s_body.bmp) bmp_load(&s_body, RESOURCE_ID_CHEF_BODY);
}
void chef_free(void) {
  bmp_free(&s_head);
  bmp_free(&s_hat);
  bmp_free(&s_body);
  bmp_free(&s_guest);
}
void guest_load(int g) {
  s_who = g;
  if (g == G_CHEF) { bmp_free(&s_guest); chef_load(false); return; }
  bmp_free(&s_head);
  bmp_free(&s_hat);
  bmp_free(&s_body);
  bmp_load(&s_guest, SP[g].res);
}

// ---------------------------------------------------------------------------
// Eyes and mouth
// ---------------------------------------------------------------------------
void eye(int x, int y, int rx, int ry, Eyes e, int lx, int ly, col iris, col lid, int side) {
  switch (e) {
    case E_CLOSED:
      for (int i = -rx; i <= rx; i++) rect(x + i, y + ry / 4 - i * i * 4 / (rx * rx) + 2, 1, 3, INK);
      thick(x + side * rx, y + ry / 4, x + side * (rx + 3), y + ry / 4 - 2, 2, INK);
      return;
    case E_HAPPY:
      for (int i = -rx; i <= rx; i++) rect(x + i, y - ry / 3 + i * i * (ry * 2 / 3) / (rx * rx), 1, 4, INK);
      return;
    case E_DIZZY:
      ell(x, y, rx + 1, ry, INK);
      ell(x, y, rx - 1, ry - 2, WHITE);
      for (int i = 0; i < 22; i++) {
        int32_t a = i * 5200 + g_t * 4000 * side;
        rect(x + cos_s(a, i * (rx - 3) / 22), y + sin_s(a, i * (ry - 3) / 22), 2, 2, RGB(1, 1, 3));
      }
      return;
    case E_STAR:
      ell(x, y, rx + 1, ry + 1, INK);
      ell(x, y, rx - 1, ry - 1, WHITE);
      poly_star(x, y + 1, rx - 1 + (g_t / 3 & 1), g_t * 300, ORANGE, NONE);
      poly_star(x, y + 1, rx - 4, g_t * 300, GOLDC, NONE);
      return;
    default: break;
  }
  if (e == E_WIDE) { rx++; ry += 2; }
  ell(x, y, rx + 1, ry + 1, INK);
  ell(x, y + 1, rx - 1, ry - 1, WHITE);
  int r = e == E_WIDE ? rx * 55 / 100 : rx * 74 / 100, r2 = e == E_WIDE ? ry * 50 / 100 : ry * 72 / 100;
  int ix = x + lx * (rx - r) / 100 - side, iy = y + 1 + ly * (ry - r2) / 100;
  ell(ix, iy, r, r2, INK);
  ell(ix, iy + r2 / 3, r - 1, r2 * 2 / 3 - 1, iris);
  ell(ix, iy, r * 55 / 100, r2 * 60 / 100, BLACK);
  ell(ix - r / 3, iy - r2 / 3, r / 3 + 1, r2 / 3, WHITE);
  rect(ix + r / 3, iy + r2 / 3, 2, 2, WHITE);
  if (e == E_HALF || e == E_SAD) {
    for (int j = -ry - 1; j < (e == E_SAD ? 0 : -ry / 6); j++) {
      int w = isqrt((ry + 1) * (ry + 1) - j * j) * (rx + 1) / (ry + 1);
      for (int i = -w; i <= w; i++) {
        int edge = e == E_SAD ? -ry / 2 + i * side * ry / (2 * rx) : -ry / 6 - 3;
        if (j < edge) put(x + i, y + j, lid);
        else if (j < edge + 3) put(x + i, y + j, INK);
      }
    }
  }
}

static void mouth_draw(int x, int y, Mouth m) {
  const col IN = RGB(2, 0, 0), TO = RGB(3, 1, 1);
  switch (m) {
    case M_SMILE:
      for (int i = -U(7); i <= U(7); i++) rect(x + i, y + U(4) - i * i * 4 / (U(7) * U(7)), 1, 2, INK);
      break;
    case M_GRIN:
      for (int j = 0; j < U(11); j++) {
        int w = isqrt(U(11) * U(11) - j * j);
        hline(x - w - 1, x + w + 1, y + j, INK);
        if (j > 1 && j < U(11) - 2) hline(x - w + 2, x + w - 2, y + j, j < U(4) ? WHITE : IN);
      }
      ell(x, y + U(8), U(6), U(2), TO);
      hline(x - U(13), x + U(13), y, INK); hline(x - U(13), x + U(13), y + 1, INK);
      break;
    case M_O: ell(x, y + U(4), U(5), U(6), INK); ell(x, y + U(4), U(3), U(4), IN); break;
    case M_BIG:
      ell(x, y + U(6), U(17), U(15), INK);
      ell(x, y + U(6), U(17) - 2, U(15) - 2, IN);
      ell(x, y + U(14), U(11), U(5), TO);
      rect(x - U(8), y - U(6), U(16), U(4), WHITE);
      break;
    case M_CHEW: {
      int k = g_t / 3 & 1;
      ell(x, y + U(4), U(8) - k * 3, U(3) + k * 2, INK);
      ell(x, y + U(4), U(5) - k * 2, 1 + k, TO);
      break;
    }
    case M_LICK:
      for (int i = -U(8); i <= U(8); i++) rect(x + i, y + U(4) - i * i * 4 / (U(8) * U(8)), 1, 2, INK);
      ell(x + U(5) + sin_s(g_t * 3000, U(3)), y + U(5), U(4) + 1, U(4) + 1, INK);
      ell(x + U(5) + sin_s(g_t * 3000, U(3)), y + U(5), U(3), U(3), TO);
      break;
    case M_SAD:
      for (int i = -U(7); i <= U(7); i++) rect(x + i, y + U(3) + i * i * 4 / (U(7) * U(7)), 1, 2, INK);
      break;
    default: rect(x - U(5), y + U(4), U(10), 2, INK); break;
  }
}

static void face_draw(const Species *s, const Face *f) {
  int kx = 512 - f->sq, ky = f->sq;
#define FX(v, w) (f->x + (v) * kx / 256 - (w) * f->skew / 256)
#define FY(w) (f->y + (w) * ky / 256)
  Eyes e = f->blink && (f->eyes == E_OPEN || f->eyes == E_WIDE) ? E_CLOSED : f->eyes;
  for (int side = -1; side <= 1; side += 2)
    eye(FX(side * U(s->ex), U(s->ey)), FY(U(s->ey)), U(s->rx), U(s->ry) * ky / 256, e, f->look_x, f->look_y, s->iris, s->lid, side);
  mouth_draw(FX(U(s->mx), U(s->my)), FY(U(s->my)), f->mouth);
}

void face_calm(Face *f, int x, int y) {
  static int blink_at;
  *f = (Face){.x = x, .y = y + sin_s(g_t * 1400, 2), .sq = 256 + sin_s(g_t * 1400 + 9000, 5)};
  if (g_t > blink_at + 4 || g_t < blink_at - 400) blink_at = g_t + 40 + rnd(70);
  f->blink = g_t >= blink_at;
}

// ---------------------------------------------------------------------------
// Chef
// ---------------------------------------------------------------------------
void chef_draw(const Face *f, int hat_dy, int hat_sq) {
  SPR(&s_head, f->x, f->y, 512 - f->sq, f->sq, f->skew);
  face_draw(&SP[G_CHEF], f);
  int top = f->y - U(26) * f->sq / 256;
  int hh = s_hat.h * hat_sq / 256;
  SPR(&s_hat, f->x + U(40) * f->skew / 256, top + U(8) - hh / 2 - hat_dy, 384 - hat_sq / 2, hat_sq, f->skew);
}
void chef_body(int x, int y) { SPR(&s_body, x, y, 256, 256, 0); }

// ---------------------------------------------------------------------------
// Guests, sitting at the table
// ---------------------------------------------------------------------------
void guest_draw(const Face *f, bool hat) {
  if (s_who == G_CHEF) { chef_draw(f, 0, 256); return; }
  (void)hat;
  SPR(&s_guest, f->x, f->y, 512 - f->sq, f->sq, f->skew);
  face_draw(&SP[s_who], f);
}

void guest_body(int x, int y, int table_y, int bob, bool arms_up) {
  const Species *s = &SP[s_who];
  int top = table_y - U(24) + bob;
  // shoulders, a napkin with dots
  for (int j = 0; j < table_y - top + 2; j++) {
    int w = isqrt(U(30) * U(30) - (U(30) - j > 0 ? (U(30) - j) * (U(30) - j) : 0)) * U(40) / U(30);
    hline(x - w - 2, x + w + 2, top + j, s->line);
    hline(x - w, x + w, top + j, s->fur);
    hline(x + w - U(6), x + w, top + j, s->dark);
  }
  tri(GPoint(x - U(20), top - U(2)), GPoint(x + U(20), top - U(2)), GPoint(x, table_y + 2), INK);
  tri(GPoint(x - U(16), top), GPoint(x + U(16), top), GPoint(x, table_y - 2), s->bib);
  for (int i = 0; i < 3; i++) ell(x + (i - 1) * U(6), top + U(8) + (i == 1 ? U(6) : 0), 2, 2, WHITE);
  // arms with knife and fork
  for (int side = -1; side <= 1; side += 2) {
    int hx = x + side * U(47), hy = arms_up ? table_y - U(34) + sin_s(g_t * 6000 + side * 9000, 4) : table_y - U(3);
    int sx = x + side * U(33), sy = table_y - U(10);
    int fy = hy - U(9);
    // cutlery behind the hand
    thick(hx, hy, hx + side * 2, fy - U(8), U(4) + 2, INK);
    if (side < 0) for (int k = -1; k <= 1; k++) thick(hx + side * 2 + k * U(4), fy - U(8), hx + side * 2 + k * U(4), fy - U(17), 4, INK);
    else thick(hx + 2, fy - U(6), hx + 3, fy - U(18), U(5) + 3, INK);
    thick(hx, hy, hx + side * 2, fy - U(8), U(3), RGB(2, 2, 3));
    if (side < 0) for (int k = -1; k <= 1; k++) thick(hx + side * 2 + k * U(4), fy - U(8), hx + side * 2 + k * U(4), fy - U(17), 2, WHITE);
    else thick(hx + 2, fy - U(6), hx + 3, fy - U(18), U(5), WHITE);
    thick(sx, sy, hx, hy, U(13) + 4, s->line);
    thick(sx, sy, hx, hy, U(13), s_who == G_CHEF ? WHITE : s->fur);
    col paw = s_who == G_CHEF ? INK : s->fur;
    ell(hx, hy, U(8) + 2, U(8) + 1, s->line);
    ell(hx, hy, U(8), U(8) - 1, paw);
  }
}
