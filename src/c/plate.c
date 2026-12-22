#include "game.h"

// The table: a guest comes in with a wish, the pancakes land on the plate, get
// their toppings and are eaten.

#define TABLE_Y U(134)
#define PX PBL_IF_ROUND_ELSE(116, 86)
#define PLATE_Y PBL_IF_ROUND_ELSE(204, 186)
#define CAKE_R U(55)
#define CAKE_H U(9)
#define HEAD_Y U(78)
#define MENU_X PBL_IF_ROUND_ELSE(W - 27, W - 20)
#define MENU_Y PBL_IF_ROUND_ELSE(130, 112)

typedef enum { PH_DROP, PH_DECO, PH_EAT, PH_YUM } Phase;
static Phase s_ph;
static int s_t;                      // frames in this phase
static struct { int8_t u, v; uint8_t kind, layer; } s_top[48];
static struct { int8_t u, v; col c; uint8_t layer; } s_speck[110];
static int s_tops, s_specks, s_slot, s_face, s_face_layer;
static Syrup s_syrup;
static uint8_t s_list[N_TOPS + 2];
static int s_list_n, s_pick, s_pick_anim;
static struct { bool on; uint8_t kind; int u, v, t; } s_fall;
static int s_squash, s_pour_ms, s_pour_a;
static bool s_pouring, s_finger;
static int s_fu, s_fv;               // where the finger is, on the pancake
static int s_bites, s_drop_h, s_drop_v, s_shown, s_guest_wait;
static int s_layers;                 // cakes on the plate that have landed

// ---------------------------------------------------------------------------
// The order on a piece of paper, and hearts
// ---------------------------------------------------------------------------
static void small_cake(int x, int y, int rx, int tone, int n) {
  Cake c;
  cake_new(&c, SH_ROUND, 5);
  c.done[0] = c.done[1] = tone_middle(tone);
  for (int i = 0; i < n; i++) cake_front(&c, x, y - i * rx * 3 / 10, rx, 110, 240, rx / 3 + 1, 0);
}
static void number(const char *pre, int n, int x, int y, int h, col c) {
  char b[12];
  snprintf(b, sizeof(b), "%s%d", pre, n);
  text(b, x, y, h, c, INK, 0);
}
static void check(int x, int y, int r) {
  thick(x - r, y, x - r / 3, y + r * 2 / 3, 6, INK); thick(x - r / 3, y + r * 2 / 3, x + r, y - r * 2 / 3, 6, INK);
  thick(x - r, y, x - r / 3, y + r * 2 / 3, 3, RGB(0, 3, 0)); thick(x - r / 3, y + r * 2 / 3, x + r, y - r * 2 / 3, 3, RGB(0, 3, 0));
}

#define TU(v) (v)                 // the ticket is the same size on both watches: there is no room for more
void ticket_draw(bool tops) {
  const Order *o = &G.order;
  int x = PBL_IF_ROUND_ELSE(17, 4), y = PBL_IF_ROUND_ELSE(68, 4), w = TU(48), rows = 2;
  int kinds = 0;
  for (int i = 0; i < N_TOPS; i++) kinds += o->top[i] > 0;
  if (tops) rows = (kinds + 1) / 2 + (kinds == 2 ? 1 : 0);
  if (tops && kinds == 2) rows = 2;
  int rh = TU(23), h = rows * rh + TU(12);
  rect(x + 2, y + 3, w, h, RGB(0, 1, 1));
  rect(x - 1, y - 1, w + 2, h + 2, INK);
  rect(x, y, w, h, WHITE);
  hline(x, x + w - 1, y, RGB(2, 2, 3));
  if (!tops) {
    small_cake(x + (o->cakes > 1 ? TU(14) : w / 2), y + TU(13) + (o->cakes > 1 ? TU(3) : 0), o->cakes > 1 ? TU(11) : TU(16), o->tone, o->cakes);
    char b[8];
    if (o->cakes > 1) { snprintf(b, sizeof(b), "%d/%d", G.n_cakes, o->cakes); text(b, x + TU(36), y + TU(7), TU(10), GOLDC, INK, 0); }
    // flips: one dot for each, filled when done
    item(I_FLIP, x + TU(12), y + rh + TU(11), PBL_IF_ROUND_ELSE(160, 180));
    int done = stove_flips();
    for (int i = 0; i < o->flips; i++) {
      int cx = x + TU(o->flips == 3 ? 24 : 27) + i * TU(9), cy = y + rh + TU(12);
      ell(cx, cy, TU(5), TU(5), INK);
      ell(cx, cy, TU(5) - 2, TU(5) - 2, i < done ? RGB(0, 3, 0) : RGB(2, 2, 2));
    }
  } else {
    int n = 0;
    bool wide = kinds <= 2;
    for (int i = 0; i < N_TOPS; i++) {
      if (!o->top[i]) continue;
      int cx = wide ? x + TU(14) : x + TU(12) + n % 2 * TU(24), cy = y + TU(12) + (wide ? n : n / 2) * rh;
      item(item_of_top(i), cx, cy, PBL_IF_ROUND_ELSE(160, 190));
      int left = o->top[i] - G.put[i];
      int tx = wide ? cx + TU(20) : cx + TU(7), ty = wide ? cy - TU(5) : cy + TU(1);
      if (left <= 0) check(wide ? tx : cx + TU(4), wide ? cy : cy + TU(4), TU(6));
      else if (i <= T_STAR) number("", left, tx, ty, TU(10), GOLDC);
      n++;
    }
  }
  // patience
  int full = w - 6, now = o->patience ? (int)(G.left / 100 * full / (o->patience / 100)) : 0;
  int by = y + h - TU(8), pc = full ? now * 100 / full : 0;
  rect(x + 2, by - 1, w - 4, TU(6) + 2, INK);
  rect(x + 3, by, full, TU(6), RGB(1, 1, 1));
  if (pc > 15 || g_t / 5 & 1) rect(x + 3, by, now, TU(6), pc > 50 ? RGB(0, 3, 0) : pc > 25 ? ORANGE : RED);
}

void hud_draw(void) {
  int x = PBL_IF_ROUND_ELSE(W - 45, W - 12), y = PBL_IF_ROUND_ELSE(50, 12);
  for (int i = 0; i < 3; i++) heart(x - i * 17, y, 7, i < g_save.hearts ? RED : RGB(1, 1, 1), INK);
  if (g_save.combo > 1) number("x", g_save.combo > 5 ? 5 : g_save.combo, PBL_IF_ROUND_ELSE(40, x - 5), y + PBL_IF_ROUND_ELSE(80, 11), 12, RGB(3, 1, 2));
}

// ---------------------------------------------------------------------------
// Table and food
// ---------------------------------------------------------------------------
static void table_draw(int ty) {
  rect(0, ty - 2, W, 3, INK);
  for (int y = ty + 1; y < H; y++) {
    int d = y - ty + U(52);
    int32_t step = 65536 * 4 / d;                          // checks get wider towards us
    bool band = (U(9000) / d) & 4;
    int32_t u = (1 << 26) + step * (g_min[y] - PX);
    for (int x = g_min[y]; x <= g_max[y]; x++, u += step) {
      bool a = u >> 16 & 1;
      g_row[y][x] = a && band ? RGB(3, 0, 0) : a || band ? RGB(3, 2, 2) : WHITE;
    }
  }
  rect(0, ty + 1, W, U(4), RGB(3, 0, 0));
  rect(0, ty + 1 + U(4), W, 1, INK);
}

static void plate_only(int x, int y, int k) {
  int rx = U(74) * k / 100, ry = U(33) * k / 100;
  for (int j = 0; j < 6; j++) hdither(x - rx + 8, x + rx - 4, y + ry + 2 + j, RGB(2, 0, 0));
  ell(x, y + 5, rx + 1, ry + 1, INK);
  ell(x, y + 4, rx - 1, ry - 1, RGB(2, 2, 3));
  ell(x, y, rx + 2, ry + 2, INK);
  ell(x, y, rx, ry, WHITE);
  ell(x, y, rx - 5, ry - 3, RGB(1, 2, 3));
  ell(x, y, rx - 8, ry - 5, WHITE);
  ell(x + 2, y + 2, rx * 72 / 100, ry * 70 / 100, RGB(2, 2, 3));
  ell(x + 1, y, rx * 72 / 100, ry * 70 / 100, WHITE);
}

static int cake_y(int layer) { return PLATE_Y - U(4) - layer * (CAKE_H + 1); }
static int cake_r(int layer) { return CAKE_R * (55 + G.cakes[layer].size * 45 / 100) / 100; }

static void topping(int kind, int x, int y, int sq) {
  ell(x, y + U(1), U(9), U(4), INK);                        // sits in its own shadow
  sprz(&g_items, kind % 8 * (g_items.w / 8), kind / 8 * (g_items.w / 8), g_items.w / 8, g_items.w / 8, x, y - U(8) + (256 - sq) / 24, 512 - sq, sq, 0, false, NONE);
}

static void choc_face(int f, int x, int y, int rx) {
  int ex = rx * 34 / 100, r = U(5);
  for (int s = -1; s <= 1; s += 2) {
    int px_ = x + s * ex, py = y - U(6);
    if (f == 2 && s > 0) thick(px_ - r, py, px_ + r, py, 4, INK);                                   // a wink
    else if (f == 3) { ell(px_, py, U(11), U(6), INK); ell(px_ - 2, py - 2, U(4), 2, RGB(1, 1, 3)); if (s < 0) thick(px_, py - 2, px_ + 2 * ex, py - 2, 4, INK); }
    else if (f == 4) heart(px_, py, U(7), RED, INK);
    else { ell(px_, py, r + 1, r + 1, INK); ell(px_ - 2, py - 2, 2, 1, WHITE); }
  }
  for (int i = -U(13); i <= U(13); i++) rect(x + i, y + U(9) - i * i * U(7) / (U(13) * U(13)), 2, 4, INK);
  if (f == 1 || f == 4) { ell(x, y + U(9), U(7), U(3) + 1, INK); ell(x, y + U(10), U(5), U(2), RED); }
  if (f == 5) { ell(x + U(6), y + U(11), U(5), U(4), INK); ell(x + U(6), y + U(11), U(4), U(3), RGB(3, 1, 2)); }
}

static void food_draw(int bob) {
  // eaten away from the left, with round bite marks
  int16_t keep[H];
  int edge = -1000;
  if (s_bites) {
    edge = PX - U(76) + s_bites * U(152) / 5;
    for (int y = 0; y < H; y++) {
      keep[y] = g_min[y];
      int d = (y + s_bites * 7) % U(20) - U(10), e = edge - U(10) + isqrt(U(10) * U(10) - d * d);
      if (e > g_min[y]) g_min[y] = e;
    }
  }
  int n = s_layers;
  for (int l = 0; l < n; l++) {
    int y = cake_y(l) + bob, r = cake_r(l), sq = l == n - 1 ? 256 + s_squash : 256;
    Cake *c = &G.cakes[l];
    cake_front(c, PX, y, r * (512 - sq) / 256, c->flips & 1 && c->shape == SH_HEART ? COS_PLATE : COS_PLATE, 232, CAKE_H * sq / 256, 0);
    int ry = r * COS_PLATE / 256, yt = y - CAKE_H / 2;
    if (l == n - 1) syrup_draw(&s_syrup, c->shape, PX, yt, r - 1, ry - 1, n * (CAKE_H + 1) + U(3));
    if (s_face && s_face_layer == l) choc_face(s_face, PX, yt, r);
    for (int i = 0; i < s_specks; i++) if (s_speck[i].layer == l) {
      int x = PX + s_speck[i].u * 2 * r / 256, sy = yt + s_speck[i].v * 2 * ry / 256;
      thick(x, sy, x + (i % 3 - 1) * 3, sy + (i % 2) * 2, 3, s_speck[i].c);
    }
    // from the back to the front
    for (int i = 0; i < s_tops; i++) if (s_top[i].layer == l) topping(s_top[i].kind, PX + s_top[i].u * 2 * r / 256, yt + s_top[i].v * 2 * ry / 256, l == n - 1 ? 256 + s_squash : 256);
  }
  if (s_bites) memcpy(g_min, keep, sizeof(keep));
}

// ---------------------------------------------------------------------------
// Toppings
// ---------------------------------------------------------------------------
static void make_list(void) {
  s_list_n = 0;
  for (int i = 0; i < N_TOPS; i++) if (open_top(i, g_save.stars)) s_list[s_list_n++] = i;
  if (G.mode == M_FREE && G.n_cakes < 4) s_list[s_list_n++] = I_PAN;
  s_list[s_list_n++] = I_BELL;
}
static int pick(void) { return s_list[s_pick]; }
static void go_to(int what) { for (int i = 0; i < s_list_n; i++) if (s_list[i] == what) s_pick = i; }

static bool all_there(void) {
  for (int i = 0; i < N_TOPS; i++) if (G.put[i] < G.order.top[i]) return false;
  return true;
}
// after an order's topping is complete, move on to the next one it wants
static void help_on(void) {
  if (G.mode != M_ORDERS) return;
  int k = pick();
  if (k < N_TOPS && G.put[k] < G.order.top[k]) return;
  if (k < N_TOPS && !G.order.top[k]) return;               // something extra: fine
  for (int i = 0; i < N_TOPS; i++) if (G.put[i] < G.order.top[i]) { go_to(i); return; }
  go_to(I_BELL);
}

static void inside(int *u, int *v) {
  int shape = G.cakes[G.n_cakes - 1].shape;
  for (int i = 0; i < 12 && !in_cake(shape, *u * 9 / 8, *v * 9 / 8); i++) { *u = *u * 7 / 8; *v = *v * 7 / 8; }
}
static void slot(int *u, int *v) {
  static const uint8_t R[13] = {120, 150, 150, 165, 50, 180, 110, 185, 40, 185, 120, 170, 80};   // wide first, then the gaps
  int r = R[s_slot % 13];
  int32_t a = s_slot * 25031;
  *u = cos_s(a, r) + G.tx * 130 / 256;
  *v = sin_s(a, r) + G.ty * 130 / 256;
  inside(u, v);
}

static void fall_end(void) {
  if (!s_fall.on) return;
  s_fall.on = false;
  int k = s_fall.kind, r = cake_r(s_layers - 1);
  int x = PX + s_fall.u * r / 256, y = cake_y(s_layers - 1) - CAKE_H / 2 + s_fall.v * r * COS_PLATE / 65536;
  if (k == T_SPRINKLES) {
    static const col C[6] = {RED, RGB(0, 2, 0), RGB(1, 1, 3), RGB(3, 1, 2), WHITE, RGB(1, 3, 3)};
    for (int i = 0; i < 15 && s_specks < (int)ARRAY_LENGTH(s_speck); i++) {
      int u = s_fall.u + rnd(240) - 120, v = s_fall.v + rnd(240) - 120;
      inside(&u, &v);
      s_speck[s_specks].u = u / 2; s_speck[s_specks].v = v / 2;
      s_speck[s_specks].layer = s_layers - 1;
      s_speck[s_specks++].c = C[rnd(6)];
    }
    sfx(S_SPRINKLE);
  } else if (k == T_FACE) {
    s_face = s_face % 5 + 1;
    s_face_layer = s_layers - 1;
    sfx(S_PLOP);
  } else if (s_tops < (int)ARRAY_LENGTH(s_top)) {
    int i = s_tops++;                                       // kept sorted, back to front
    for (; i > 0 && s_top[i - 1].layer == s_layers - 1 && s_top[i - 1].v > s_fall.v / 2; i--) s_top[i] = s_top[i - 1];
    s_top[i].u = s_fall.u / 2; s_top[i].v = s_fall.v / 2; s_top[i].kind = k; s_top[i].layer = s_layers - 1;
    sfx(S_PLOP);
  }
  buzz(18);
  s_squash = -46;
  if (G.put[k] < 200) G.put[k]++;
  for (int i = 0; i < 4; i++) part(P_CRUMB, x + rnd(12) - 6, y, rnd(30) - 15, -12 - rnd(20), 10, k == T_CREAM ? WHITE : CREAM);
  help_on();
}

static void place(int u, int v) {
  int k = pick();
  if (k >= N_TOPS) return;
  fall_end();
  if (pick() != k) return;            // that was the last one the guest wanted
  s_fall.on = true;
  s_fall.kind = k;
  s_fall.u = u; s_fall.v = v;
  s_fall.t = 0;
  s_slot++;
}

static void serve(void) {
  fall_end();
  if (s_ph != PH_DECO) return;
  s_ph = PH_EAT;
  s_t = 0;
  s_pouring = false;
  sfx(S_BELL);
  G.result = G.mode == M_ORDERS ? order_judge(&G.order, G.cakes, G.n_cakes, G.put, G.left, g_save.combo) : (Result){1, 100, false, 0};
}

static void use(bool down) {
  int k = pick();
  if (s_ph != PH_DECO) return;
  if (k == T_SYRUP || k == T_CHOCO) {
    if (down) { s_pouring = true; if (s_pour_ms <= 0) sfx(S_SYRUP); s_pour_ms = 450; }
    else s_pouring = false;
    return;
  }
  if (!down) return;
  if (k == I_BELL) serve();
  else if (k == I_PAN) { fall_end(); sfx(S_MENU); go(SC_STOVE); }
  else { int u, v; slot(&u, &v); place(u, v); }
}

static void move_pick(int d) {
  if (s_ph != PH_DECO || s_pour_ms > 0) return;
  s_pick = (s_pick + d + s_list_n) % s_list_n;
  s_pick_anim = d * U(40);
  sfx(S_TICK);
}

void plate_button(int b, bool down) {
  if (G.scene == SC_COUNTER) { if (down && G.t > 12) s_guest_wait = 0; return; }
  if (b == 1) { s_finger = false; use(down); }
  else if (down) move_pick(b == 0 ? -1 : 1);
}

void plate_touch(int kind, int x, int y) {
  if (G.scene == SC_COUNTER) { if (kind == 0 && G.t > 12 && x >= 46) s_guest_wait = 0; return; }
  if (s_ph != PH_DECO) return;
  if (kind == 2) { s_finger = false; s_pouring = false; return; }
  if (x < 46 && !s_finger) return;
  if (kind == 0 && x > MENU_X - U(24)) {
    if (y < MENU_Y - U(24)) move_pick(-1);
    else if (y > MENU_Y + U(24)) move_pick(1);
    else { use(true); s_pouring = false; }
    return;
  }
  int r = cake_r(s_layers - 1), yt = cake_y(s_layers - 1) - CAKE_H / 2;
  int u = (x - PX) * 256 / r, v = (y - yt) * 65536 / (r * COS_PLATE);
  if (kind == 0 && (abs(u) > 330 || abs(v) > 380)) return;
  inside(&u, &v);
  s_fu = u; s_fv = v;
  if (kind == 0) {
    s_finger = true;
    if (pick() == T_SYRUP || pick() == T_CHOCO) use(true);
    else if (pick() < N_TOPS) place(u, v);
  }
}

// ---------------------------------------------------------------------------
// Scene
// ---------------------------------------------------------------------------
void plate_enter(void) {
  guest_load(G.order.guest);
  s_t = 0;
  s_guest_wait = SEC(6);
  if (G.scene == SC_COUNTER) return;
  s_ph = PH_DROP;
  if (G.n_cakes <= 1 || G.mode == M_ORDERS) {               // a new plate
    s_tops = s_specks = s_slot = s_face = 0;
    memset(G.put, 0, sizeof(G.put));
    s_layers = 0;
  }
  syrup_clear(&s_syrup);
  s_bites = s_pour_ms = s_squash = 0;
  s_pouring = s_finger = s_fall.on = false;
  s_drop_h = U(190);
  s_drop_v = 0;
  s_shown = 0;
  make_list();
  s_pick = 0;
  if (G.mode == M_ORDERS) for (int i = N_TOPS - 1; i >= 0; i--) if (G.order.top[i]) go_to(i);
}
void plate_leave(void) { chef_free(); }

void plate_tick(void) {
  s_t++;
  if (G.scene == SC_COUNTER) {
    if (s_t == 8) sfx(G.lost_guest ? S_SAD : S_HELLO);
    if (s_t > SEC(G.lost_guest ? 3 : 6) || (s_guest_wait == 0 && s_t > 10)) {
      if (changing()) return;
      if (G.lost_guest) next_guest(); else go(SC_STOVE);
    }
    return;
  }
  s_squash -= s_squash / 3;
  s_pick_anim -= s_pick_anim / 3 + (s_pick_anim > 0) - (s_pick_anim < 0);
  switch (s_ph) {
    case PH_DROP:                                           // the pancakes fall onto the plate one by one
      if (s_t < 8) break;
      s_drop_v += U(3);
      s_drop_h -= s_drop_v;
      if (s_drop_h <= 0) {
        s_layers++;
        s_squash = -90;
        sfx(S_LAND);
        buzz(35);
        for (int i = 0; i < 8; i++) part(P_CRUMB, PX + rnd(CAKE_R * 2) - CAKE_R, cake_y(s_layers - 1), rnd(40) - 20, -14 - rnd(20), 14, CREAM);
        s_drop_h = U(190);
        s_drop_v = 0;
        s_t = 3;
        if (s_layers >= G.n_cakes) { s_ph = PH_DECO; s_t = 0; }
      }
      break;
    case PH_DECO: {
      if (s_fall.on && ++s_fall.t > 8) fall_end();
      if (s_pour_ms > 0) {
        s_pour_ms = s_pouring ? 300 : s_pour_ms - G.ms;
        s_pour_a += G.ms * 26;
        int u = sin_s(s_pour_a * 3 / 2, 190) + G.tx * 120 / 256, v = cos_s(s_pour_a, 170) + G.ty * 120 / 256;
        if (s_finger) { u = s_fu; v = s_fv; }
        inside(&u, &v);
        s_fall.u = u; s_fall.v = v;
        int k = pick();
        syrup_pour(&s_syrup, G.cakes[s_layers - 1].shape, u, v, 46, k == T_CHOCO);
        if (g_t % 12 == 0) sfx(S_SYRUP);
        if (s_pour_ms <= 0 && k < N_TOPS) { if (G.put[k] < 200) G.put[k]++; help_on(); }
      }
      // a dead zone, or it would never lie still
      int tx = abs(G.tx) < 26 ? 0 : G.tx, ty = abs(G.ty) < 26 ? 0 : G.ty;
      syrup_run(&s_syrup, G.cakes[s_layers - 1].shape, tx, ty);
      break;
    }
    case PH_EAT: {
      int k = s_t - 14;
      if (k >= 0 && k % 15 == 7 && s_bites < 5) {
        s_bites++;
        sfx(S_CHOMP);
        buzz(22);
        int x = PX - U(76) + s_bites * U(152) / 5 - U(12);
        for (int i = 0; i < 12; i++) part(P_CRUMB, x + rnd(20) - 10, PLATE_Y - U(8) - rnd(U(20)), rnd(60) - 30, -16 - rnd(40), 20, i % 3 ? ORANGE : CREAM);
      }
      if (k >= 15 * 5 + 6) {
        s_ph = PH_YUM;
        s_t = 0;
        speech(G.result.perfect ? "PERFECT!" : G.result.stars > 1 ? "YUMMY!" : "YUM!", GOLDC);
        sfx(G.result.stars > 1 || G.mode == M_FREE ? S_FANFARE : S_YUM);
        g_save.stars = clamp(g_save.stars + G.result.stars, 0, 9999);
        g_save.cakes = clamp(g_save.cakes + G.n_cakes, 0, 60000);
        G.day_stars += G.result.stars;
        if (G.mode == M_ORDERS) {
          g_save.score += G.result.points;
          g_save.combo = G.result.perfect ? clamp(g_save.combo + 1, 0, 99) : 0;
        }
        for (int i = 0; i < 26; i++) {
          static const col C[5] = {RED, GOLDC, RGB(1, 3, 3), RGB(3, 1, 2), RGB(1, 3, 0)};
          part(P_CONFETTI, PX + rnd(U(120)) - U(60), HEAD_Y + U(10), rnd(80) - 40, -30 - rnd(60), 50 + rnd(20), C[rnd(5)]);
        }
      }
      break;
    }
    case PH_YUM:
      if (g_t % 7 == 0) part(P_HEART, PX + rnd(U(90)) - U(45), HEAD_Y - U(10), rnd(12) - 6, -20 - rnd(12), 34, rnd(2) ? RED : RGB(3, 1, 2));
      if (s_shown < G.result.stars && s_t == 14 + s_shown * 11) { s_shown++; sfx(S_STAR); buzz(20); }
      if (s_t > SEC(G.mode == M_FREE ? 2.8 : 3.2) && !changing()) next_guest();
      break;
  }
}

static void counter_draw(void) {                  // a guest comes in and says what it wants
  const Order *o = &G.order;
  int gx = CX - PBL_IF_ROUND_ELSE(0, 14), ty = H - U(34), up = clamp(s_t * 26, 0, 256);
  int spring = s_t < 30 ? sin_s(s_t * 7000, 36) * (30 - s_t) / 30 : 0;
  int gy = ty - U(46) + (256 - up) * U(130) / 256;
  Face f;
  face_calm(&f, gx, gy);
  f.sq += spring;
  f.look_y = -30;
  f.look_x = 10;
  f.mouth = s_t % 12 < 6 && s_t < 40 ? M_O : M_GRIN;
  if (G.lost_guest) { f.eyes = E_SAD; f.mouth = M_SAD; f.skew = sin_s(g_t * 2500, 14); f.x += s_t > SEC(1.6) ? (s_t - SEC(1.6)) * U(5) : 0; }
  guest_body(f.x, gy, ty + (256 - up) * U(130) / 256, U(14), !G.lost_guest && s_t < 60);
  guest_draw(&f, false);
  table_draw(ty);
  hud_draw();
  if (G.lost_guest) {
    heart(gx + U(10), U(46), U(18), RGB(2, 0, 0), INK);
    for (int i = 0; i < 4; i++) thick(gx + U(10) + (i & 1 ? U(5) : -U(4)), U(30) + i * U(9), gx + U(10) + (i & 1 ? -U(4) : U(5)), U(39) + i * U(9), 4, WHITE);
    return;
  }
  if (s_t < 9) return;
  // the bubble
  int kinds = 0;
  for (int i = 0; i < N_TOPS; i++) kinds += o->top[i] > 0;
  int k = clamp((s_t - 8) * 40, 0, 256), bw = U(74) * k / 256, bh = U(37) * k / 256, bx = CX - PBL_IF_ROUND_ELSE(0, 8), by = PBL_IF_ROUND_ELSE(72, 62);
  tri(GPoint(bx + U(4), by + bh - 6), GPoint(bx + U(28), by + bh - 6), GPoint(bx + U(6), by + bh + U(16)), INK);
  for (int p = 0; p < 2; p++) {
    int g = p ? 0 : 3;
    col c = p ? WHITE : INK;
    ell(bx - bw + bh / 2, by, bh / 2 + U(6) + g, bh + g, c);
    ell(bx + bw - bh / 2, by, bh / 2 + U(6) + g, bh + g, c);
    rect(bx - bw + bh / 2, by - bh - g, 2 * bw - bh, 2 * bh + 2 * g + 1, c);
  }
  tri(GPoint(bx + U(8), by + bh - 5), GPoint(bx + U(24), by + bh - 5), GPoint(bx + U(9), by + bh + U(9)), WHITE);
  if (k < 256) return;
  small_cake(bx - U(o->cakes > 1 ? 46 : 32), by - U(16) + (o->cakes - 1) * U(4), U(o->cakes > 1 ? 18 : 22), o->tone, o->cakes);
  if (o->cakes > 1) number("x", o->cakes, bx - U(14), by - U(24), U(15), ORANGE);
  item(I_FLIP, bx + U(o->flips > 1 ? 18 : 32), by - U(17), 270);
  if (o->flips > 1) number("x", o->flips, bx + U(48), by - U(24), U(15), ORANGE);
  int n = 0, step = U(kinds == 4 ? 35 : 42);
  for (int i = 0; i < N_TOPS; i++) if (o->top[i]) {
    int x = bx + (2 * n - kinds + 1) * step / 2;
    n++;
    if (s_t < 14 + n * 5) continue;
    int pop = clamp(s_t - 14 - n * 5, 0, 5);
    item(item_of_top(i), x - (i <= T_STAR ? U(5) : 0), by + U(17), 256 + (5 - pop) * 26);
    if (i <= T_STAR) number("", o->top[i], x + U(14), by + U(15), U(15), ORANGE);
  }
  if (s_t > 40) hint(1, I_PAN, true);
}

static void menu_draw(void) {
  int step = U(42);
  bool order = G.mode == M_ORDERS;
  for (int d = -2; d <= 2; d++) {
    int k = s_list[(s_pick + d + s_list_n * 2) % s_list_n];
    int y = MENU_Y + d * step + s_pick_anim, dist = abs(y - MENU_Y);
    if (dist > step * 5 / 3) continue;
    int x = MENU_X - dist * dist / PBL_IF_ROUND_ELSE(190, 900), r = U(19) - clamp(dist * U(6) / step, 0, U(6));
    bool here = dist < step / 2, wanted = order && k < N_TOPS && G.put[k] < G.order.top[k];
    bool call = k == I_BELL && (order ? all_there() : s_tops + s_specks / 15 + s_syrup.any > 3);
    int p = (here && s_t > 20) || call ? abs(sin_s(g_t * 2600, 3)) : 0;
    ell(x, y, r + 3 + p, r + 3 + p, INK);
    ell(x, y, r + 1 + p, r + 1 + p, here ? GOLDC : wanted || call ? RGB(1, 3, 0) : RGB(2, 3, 3));
    ell(x, y, r - 2, r - 2, WHITE);
    item(k, x, y, here ? 270 + p * 8 : 200);
  }
  tri(GPoint(MENU_X - 6, MENU_Y - step - U(22)), GPoint(MENU_X + 6, MENU_Y - step - U(22)), GPoint(MENU_X, MENU_Y - step - U(29)), PBL_IF_ROUND_ELSE(NONE | 0xC0, INK));
}

void plate_draw(void) {
  wall_draw(0, G.scene == SC_COUNTER ? H - U(34) : TABLE_Y);
  if (G.scene == SC_COUNTER) { counter_draw(); return; }
  Face f;
  face_calm(&f, PX, HEAD_Y);
  f.look_y = 80;
  f.mouth = M_SMILE;
  bool dip = false, up = false;
  if (s_ph == PH_DECO) {
    if (s_fall.on) { f.look_y = clamp(-60 + s_fall.t * 20, -60, 100); f.mouth = M_O; f.eyes = E_WIDE; f.look_x = s_fall.u / 3; }
    else if (s_pour_ms > 0) { f.mouth = M_LICK; f.look_x = s_fall.u / 3; f.eyes = E_WIDE; }
    else if (g_t % 150 > 100) f.mouth = M_LICK;
    f.skew = sin_s(g_t * 700, 10);
    if (G.mode == M_ORDERS && G.left < G.order.patience / 4) { f.eyes = E_HALF; f.mouth = M_FLAT; }
  } else if (s_ph == PH_DROP) {
    f.look_y = -90; f.eyes = E_WIDE; f.mouth = M_O;
  } else if (s_ph == PH_EAT) {
    int k = s_t - 14;
    up = true;
    if (k < 0) { f.mouth = M_BIG; f.eyes = E_WIDE; f.sq += 12; }
    else if (s_bites < 5 || k % 15 < 8) {
      int q = k % 15;                                       // 7 = the bite
      int d = q <= 7 ? q * q * U(52) / 49 : (14 - q) * U(52) / 7;
      dip = q > 2 && q < 13;
      f.y += d;
      f.x += (-U(44) + clamp(s_bites, 0, 4) * U(22)) * d / U(52);
      f.mouth = q <= 7 ? M_BIG : M_CHEW;
      f.eyes = q <= 7 ? E_WIDE : E_HAPPY;
      f.sq += q == 7 || q == 8 ? -40 : q < 7 ? 14 : 0;
      f.skew = sin_s(k * 3000, 14);
    } else { f.mouth = M_CHEW; f.eyes = E_HAPPY; }
  } else {
    int j = s_t % 16;
    up = true;
    f.y -= j * (16 - j) * U(14) / 64;
    f.sq += j < 2 || j > 14 ? -34 : 14;
    f.eyes = G.result.stars == 3 || G.mode == M_FREE ? E_STAR : E_HAPPY;
    f.mouth = M_BIG;
    f.skew = sin_s(s_t * 2050, 30);
  }
  guest_body(PX, HEAD_Y + U(40), TABLE_Y, (f.y - HEAD_Y) / 3 - (dip ? 0 : 0), up);
  if (!dip) guest_draw(&f, true);
  table_draw(TABLE_Y);
  plate_only(PX, PLATE_Y, 100);
  if (s_bites < 5) food_draw(0);
  else for (int i = 0; i < 9; i++) ell(PX + cos_s(i * 9000, U(20 + i * 3)), PLATE_Y + sin_s(i * 9000, U(8 + i)), 1 + i % 2, 1, ORANGE);
  if (s_ph == PH_DROP && s_layers < G.n_cakes && s_t >= 8) {
    Cake *c = &G.cakes[s_layers];
    int sr = U(48) - s_drop_h / 8;
    for (int j = -sr / 3; j <= sr / 3; j++) { int w = isqrt(sr * sr / 9 - j * j) * 3; hdither(PX - w, PX + w, cake_y(s_layers) + j, RGB(2, 2, 3)); }
    cake_front(c, PX, cake_y(s_layers) - s_drop_h, cake_r(s_layers), COS_PLATE + s_drop_h / 3, 232, CAKE_H, clamp(s_drop_h / 2, 0, 60));
  }
  if (dip) guest_draw(&f, true);
  int r = cake_r(s_layers ? s_layers - 1 : 0), yt = cake_y(s_layers ? s_layers - 1 : 0) - CAKE_H / 2;
  if (s_ph == PH_DECO && s_layers) {
    int k = pick(), u, v;
    if (s_pour_ms > 0) {
      int x = PX + s_fall.u * r / 256, y = yt + s_fall.v * r * COS_PLATE / 65536;
      col c = k == T_CHOCO ? INK : ORANGE;
      thick(x, y - U(34), x + sin_s(g_t * 9000, 1), y, U(4), k == T_CHOCO ? BLACK : RGB(2, 1, 0));
      thick(x, y - U(34), x + sin_s(g_t * 9000, 1), y, U(2), c);
      int n = g_items.w / 8;                                  // the bottle upside down
      for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
        int sx = k % 8 * n + i;
        uint8_t q = g_items.data[(k / 8 * n + n - 1 - j) * g_items.stride + sx / 2];
        col p = g_items.pal[sx & 1 ? q & 15 : q >> 4];
        if (p & 0xC0) { put(x - n / 2 + i, y - U(62) + j, p); }
      }
    } else if (s_fall.on) {
      int x = PX + s_fall.u * r / 256, y = yt + s_fall.v * r * COS_PLATE / 65536, h = U(56) * (64 - s_fall.t * s_fall.t) / 64;
      ell(x, y, U(8) - h / 12, U(3), INK);
      item(k, x, y - U(8) - h, 256);
    } else if (k < N_TOPS && s_tops + s_specks < 140) {       // hangs ready above its place
      slot(&u, &v);
      if (k == T_FACE) u = v = 0;
      int x = PX + u * r / 256, y = yt + v * r * COS_PLATE / 65536;
      if (g_t / 8 & 1) { ell(x, y, U(6), U(3), WHITE); ell(x, y, U(6) - 2, U(3) - 2, ORANGE); }
      item(k, x, y - U(44) + sin_s(g_t * 1800, U(3)), 256);
    }
  }
  parts_draw(0);
  if (G.mode == M_ORDERS && (s_ph == PH_DECO || s_ph == PH_DROP)) { ticket_draw(true); hud_draw(); }
  if (s_ph == PH_DECO) menu_draw();
  if (s_ph == PH_YUM) {
    int n = G.mode == M_FREE ? 1 : 3, y = PLATE_Y - U(2);
    for (int i = 0; i < n; i++) {
      int x = PX + (2 * i - n + 1) * U(20), born = s_t - 14 - i * 11, big = clamp(born, 0, 6);
      poly_star(x, y, U(14), 0, RGB(2, 2, 2), INK);
      if (i < s_shown) poly_star(x, y - (big < 6 ? U(6 - big) : 0), U(16) + (6 - big) * 2, (6 - big) * 1500, GOLDC, INK);
    }
    if (G.mode == M_ORDERS && s_t > 30) { char b[12]; snprintf(b, sizeof(b), "+%d", G.result.points); text(b, PX, PLATE_Y + U(17), U(17), WHITE, INK, 1); }
  }
}

bool plate_served(void) { return s_ph == PH_EAT || s_ph == PH_YUM; }

#ifdef GAME_TEST
void plate_robot(int *hold) {
  if (s_ph != PH_DECO || s_fall.on || s_pour_ms > 0) return;
  if (G.mode == M_FREE) {
    if (s_tops + s_specks / 15 > 12 || rnd(14) == 0) go_to(G.n_cakes < 3 && rnd(2) ? I_PAN : I_BELL);
    else if (rnd(3) == 0) { move_pick(1); return; }
  }
  if (pick() == T_SYRUP || pick() == T_CHOCO) { G.held = true; *hold = SEC(1.5); }
  use(true);
}
#endif
