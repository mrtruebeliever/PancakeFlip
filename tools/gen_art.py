#!/usr/bin/env python3
"""All pictures of Pancake Flip, drawn in code:  python3 tools/gen_art.py [preview folder]
Everything is designed in 'units' around the middle of a picture; the Time 2 uses 1 pixel per unit,
the Round 2 1.2, so both get crisp pixels. Cartoon style: dark rim, flat colour, one shadow, one light."""
import os, sys, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from art import Canvas

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = ROOT + '/resources/images/'
PREVIEW = sys.argv[1] if len(sys.argv) > 1 else None
PLAT = {'emery': (200, 228, 1.0), 'gabbro': (260, 260, 1.2)}

K = (1, 0, 0)          # the rim of everything: very dark brown
INK = (0, 0, 0)
WHITE = (3, 3, 3)


def shift(m, dx, dy):
    r = np.zeros_like(m)
    h, w = m.shape
    r[max(dy, 0):h + min(dy, 0), max(dx, 0):w + min(dx, 0)] = m[max(-dy, 0):h - max(dy, 0), max(-dx, 0):w - max(dx, 0)]
    return r


def grow(m, n):
    for i in range(n):
        g = m | shift(m, 1, 0) | shift(m, -1, 0) | shift(m, 0, 1) | shift(m, 0, -1)
        if i % 2: g |= shift(m, 1, 1) | shift(m, -1, 1) | shift(m, 1, -1) | shift(m, -1, -1)
        m = g
    return m


class Art(Canvas):
    """A canvas in units with (0, 0) in the middle (or anywhere: ox, oy in pixels)."""
    def __init__(s, w, h, k, ox=None, oy=None, clear=True):
        super().__init__(w, h, clear)
        s.k = k
        s.X = (s.X + .5 - (w / 2 if ox is None else ox)) / k
        s.Y = (s.Y + .5 - (h / 2 if oy is None else oy)) / k
    def cel(s, m, base, dark=None, light=None, line=K, w=2, sd=(3, 3), hd=(3, 3), within=None):
        """A shape with a rim, a shadow on the lower right and a light on the upper left."""
        if within is not None: m = m & within
        if line is not None: s.put(grow(m, w) & ~m if within is None else grow(m, w) & ~m & within, line)
        s.put(m, base)
        if dark is not None: s.put(m & ~shift(m, -sd[0], -sd[1]), dark)
        if light is not None:
            inner = m & ~grow(~m, 1)
            s.put(inner & ~shift(inner, hd[0], hd[1]), light)
    def tilt(s, cx, cy, rx, ry, deg):
        a = math.radians(deg); x, y = s.X - cx, s.Y - cy
        u, v = x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)
        return np.hypot(u / rx, v / ry) <= 1
    def tube(s, pts, w):
        m = np.zeros_like(s.a)
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]): m |= s.dist(x0, y0, x1, y1) <= w / 2
        return m
    def both(s, f):   # the same shape left and right
        return f(1) | f(-1)


def save(name, plat, c, keep=()):
    c.save(OUT + f'{name}~{plat}.png', keep)
    if PREVIEW: c.preview(f'{PREVIEW}/{name}_{plat}.png', 3)


# ---------------------------------------------------------------------------------------------------
# The kitchen wall: x = 0 in the middle, y = 0 at the counter, up is negative.
# ---------------------------------------------------------------------------------------------------
TEAL0, TEAL1, TEAL2, TEAL3, TEAL4 = (0, 1, 1), (0, 2, 2), (1, 2, 2), (1, 3, 3), (2, 3, 3)
WOOD0, WOOD1, WOOD2 = (2, 1, 0), (3, 2, 1), (3, 2, 0)
CREAM = (3, 3, 2)


def kitchen(plat):
    W, H, k = PLAT[plat]
    h = 256 if plat == 'emery' else 252
    c = Art(W, h, k, W / 2, h, clear=False)
    top = -h / k; X, Y = c.X, c.Y
    half = W / 2 / k
    # tiles, lighter where the lamp shines
    glow = np.clip(1.25 - np.hypot(X / 105, (Y + 95) / 105), 0, 1)
    c.shade(glow * .9, TEAL1, TEAL2, TEAL3, TEAL4)
    tw, th = 22, 16
    row = np.floor(Y / th).astype(int)
    fx = (X + (row & 1) * tw / 2) % tw; fy = Y % th
    e = 1 / k
    c.put((fx < e) | (fy < e), TEAL1)
    c.put(((fx < e) | (fy < e)) & (glow < .35), TEAL0)
    shine = ((fx >= e) & (fx < 2 * e) & (fy < th - 3)) | ((fy >= e) & (fy < 2 * e) & (fx < tw - 4))
    c.put(shine & (glow > .3), TEAL4)
    # upper wall: warm cream plaster above a wooden rail
    rail = -172
    c.shade(np.clip((Y - top) / (rail - top) * 1.0, 0, 1), WOOD1, CREAM, mask=Y < rail)
    stripe = (np.floor((X + 200) / 9).astype(int) & 1 == 0) & (Y < rail)
    c.mix(stripe, .5, WOOD1)
    c.rect(-200, rail - 2, 400, 9, K); c.rect(-200, rail, 400, 5, WOOD0); c.rect(-200, rail, 400, 2, WOOD1)
    # ceiling beam with copper pans
    c.rect(-200, top, 400, 15, WOOD0); c.rect(-200, top, 400, 4, WOOD1); c.rect(-200, top + 13, 400, 2, K)
    for i in range(-9, 10): c.rect(i * 23 + 4, top + 7, 11, 1.2, K)
    for x, r in ((-74, 14), (-42, 10), (62, 12)):
        y = top + 15; c.line(x, y, x, y + 12, 3, K)
        m = c.in_disc(x, y + 12 + r, r); c.cel(m, (3, 1, 0), WOOD0, (3, 2, 1))
        c.disc(x - r * .1, y + 12 + r, r * .55, WOOD0); c.disc(x, y + 12.7 + r, r * .45, (3, 1, 0))
    # flags on a string
    for i in range(-6, 6):
        x0, x1 = i * 20, i * 20 + 20
        sag = lambda x: top + 58 + 9 * (1 - ((x % 60) / 30 - 1) ** 2)
        c.line(x0, sag(x0), x1, sag(x1), 1.6, K)
        col = [(3, 0, 0), (3, 3, 0), WHITE, TEAL1][i % 4]
        xm = (x0 + x1) / 2
        c.cel(c.in_poly([(x0 + 3, sag(x0 + 3)), (x1 - 3, sag(x1 - 3)), (xm, sag(xm) + 15)]), col, w=1)
    # ---- window on the left, evening outside
    wx, wy, ww, wh = -67, -107, 27, 37
    if plat == 'gabbro': wx = -72
    arch = lambda g: (c.in_disc(wx, wy - wh * .35, ww + g) & (Y < wy - wh * .35)) | c.in_rect(wx - ww - g, wy - wh * .35, 2 * (ww + g), wh * 1.35 + g)
    c.put(arch(7), K); c.put(arch(5), WOOD0); c.put(arch(5) & ~shift(arch(5), 1, 1), WOOD1); c.put(arch(1.5), K)
    a = arch(0)
    c.shade((Y - (wy - 45)) / 74, (1, 1, 3), (3, 1, 2), (3, 2, 1), (3, 3, 2), mask=a)
    c.put(a & c.in_disc(wx + 9, wy + 6, 8), (3, 3, 0)); c.put(a & c.in_disc(wx + 9, wy + 6, 5), CREAM)
    c.put(a & c.in_disc(wx - 16, wy + 38, 27, 21), (0, 2, 0)); c.put(a & c.in_disc(wx + 20, wy + 44, 24, 21), TEAL1)
    c.put(a & c.in_disc(wx + 18, wy + 47, 24, 20), (0, 2, 0))
    for sx, sy in ((-15, -32), (3, -38), (14, -27), (-6, -22)): c.rect(wx + sx, wy + sy, 1.5, 1.5, WHITE)
    for px_, py_ in ((-14, 14), (-8, 17)): c.poly([(wx + px_ - 5, wy + py_ + 6), (wx + px_ + 5, wy + py_ + 6), (wx + px_, wy + py_ - 8)], TEAL0)
    c.rect(wx - 1.5, wy - 50, 3, 90, WOOD0); c.rect(wx - ww, wy - 13, ww * 2, 3, WOOD0)
    # curtains
    for s_ in (-1, 1):
        m = c.in_poly([(wx + s_ * 34, wy - 46), (wx + s_ * 8, wy - 48), (wx + s_ * 18, wy - 24), (wx + s_ * 28, wy - 2), (wx + s_ * 34, wy - 2)])
        c.cel(m, (3, 0, 0), None, None); c.put(m & (((X + Y) // 5).astype(int) % 2 == 0) & (((X - Y) // 5).astype(int) % 2 == 0), WHITE)
    c.rect(wx - 38, wy - 53, 76, 5, K); c.rect(wx - 37, wy - 52, 74, 3, WOOD1)
    c.rect(wx - 37, wy + 37, 74, 7, K); c.rect(wx - 36, wy + 38, 72, 4, WOOD1); c.rect(wx - 36, wy + 40.5, 72, 2, WOOD0)
    # plant on the sill
    c.cel(c.in_poly([(wx - 27, wy + 25), (wx - 13, wy + 25), (wx - 15, wy + 37), (wx - 25, wy + 37)]), (3, 1, 0), WOOD0, w=1)
    for dx, dy, r in ((-27, 18, 5), (-13, 19, 5), (-20, 13, 6), (-20, 20, 5)): c.cel(c.in_disc(wx + dx, wy + dy, r), (0, 2, 0), None, (1, 3, 0), w=1, hd=(2, 2))
    # ---- shelves on the right
    sx0, sx1 = 34, 110
    for y in (-122, -84):
        c.rect(sx0 - 1, y - 1, sx1 - sx0, 8, K); c.rect(sx0, y, sx1 - sx0, 5, WOOD0); c.rect(sx0, y, sx1 - sx0, 2, WOOD1)
        c.put(c.in_rect(sx0, y + 7, sx1 - sx0, 3) & (c.B < .5), TEAL0)
        c.cel(c.in_poly([(sx0 + 8, y + 6), (sx0 + 13, y + 6), (sx0 + 13, y + 13)]), WOOD0, w=1)
    def jar(x, y, w, h, body, lid):
        c.cel(c.in_rect(x, y - h, w, h), body, None, WHITE, w=1, hd=(2, 0)); c.cel(c.in_rect(x - 1, y - h - 4, w + 2, 4), lid, w=1)
    jar(42, -123, 13, 16, (3, 1, 0), (3, 3, 0)); jar(60, -123, 11, 20, (3, 1, 2), WHITE); jar(76, -123, 14, 13, (1, 3, 0), (3, 0, 0))
    jar(40, -85, 14, 14, WHITE, (3, 0, 0)); c.rect(43, -95, 8, 4, (3, 0, 0))
    # a blue teapot, stacked bowls
    m = c.in_disc(70, -95, 11, 9); c.cel(c.tube([(80, -96), (87, -101)], 5), (1, 1, 3), w=1); c.cel(m, (1, 1, 3), None, TEAL4, w=1); c.cel(c.in_disc(70, -105, 3), (3, 3, 0), w=1)
    # utensils under the lower shelf
    for x, kind in ((49, 0), (62, 1), (75, 2)):
        c.line(x, -76, x, -56, 2.6, K)
        if kind == 0: c.cel(c.in_disc(x, -51, 6, 7), (3, 1, 0), WOOD0, (3, 2, 1), w=1)
        elif kind == 1:
            for q in (6, 3.4): m = c.in_disc(x, -50, q, 9); c.put(m & ~c.in_disc(x, -50, q - 1.4, 7.6), WHITE)
            c.rect(x - .7, -58, 1.5, 16, WHITE)
        else: c.cel(c.in_rect(x - 5, -60, 10, 15), (3, 0, 0), w=1); c.rect(x - 2.5, -57, 1.5, 9, K); c.rect(x + 1, -57, 1.5, 9, K)
    # high up: a shelf for the lamp side
    y = rail - 6
    c.rect(38, y - 1, 90, 8, K); c.rect(39, y, 90, 5, WOOD0); c.rect(39, y, 90, 2, WOOD1)
    half_h = h // 2
    for i, name in enumerate(('wall_top', 'wall_bottom')):
        part = Canvas(W, half_h); part.im[:] = c.im[i * half_h:(i + 1) * half_h]
        part.save(OUT + f'{name}~{plat}.png', (K, WHITE, (3, 0, 0), (3, 3, 0), (3, 1, 2), (0, 2, 0), (1, 1, 3)))
    if PREVIEW: c.preview(f'{PREVIEW}/wall_{plat}.png', 2)


# ---------------------------------------------------------------------------------------------------
# The stove: y = 0 at the counter's back edge, going down.
# ---------------------------------------------------------------------------------------------------
def stove(plat):
    W, H, k = PLAT[plat]
    h = 74 if plat == 'emery' else 92
    c = Art(W, h, k, W / 2, 0, clear=False); X, Y = c.X, c.Y
    # wooden worktop
    c.shade(Y / 46, WOOD0, WOOD1, WOOD2)
    for i in range(-8, 9): c.line(i * 21, 0, i * 27, 46, 1, WOOD0)
    c.rect(-200, 0, 400, 1.6, K)
    # enamel top of the stove
    m = c.in_poly([(-80, 2), (80, 2), (91, 45), (-91, 45)])
    c.cel(m, CREAM, None, None); c.put(m & (Y < 6), WHITE); c.mix(m & (Y > 34), .5, WOOD1); c.put(m & (np.abs(X) < 71) & (Y > 5) & (Y < 6.5), WOOD1)
    # front: red enamel, a chrome strip, knobs in the corners
    c.rect(-200, 45, 400, 60, K); c.shade((Y - 46) / 30, (3, 0, 0), (3, 0, 0), (2, 0, 0), mask=(Y >= 47)); c.rect(-200, 47, 400, 1.6, (3, 1, 1))
    for x in (-84, 84):
        c.cel(c.in_disc(x, 60, 8), WHITE, (2, 2, 2), None); c.rect(x - 1.2, 54, 2.6, 8, K) if x < 0 else None
    # left and right are the same: only the left half is kept, to save memory
    l = Canvas(W // 2, h); l.im[:] = c.im[:, :W // 2]; save('stove', plat, l)


# ---------------------------------------------------------------------------------------------------
# Characters. The eyes and mouths are drawn by the watch, so they can look around and talk.
# ---------------------------------------------------------------------------------------------------
def head_canvas(plat, w=116, h=112):
    k = PLAT[plat][2]
    return Art(int(w * k) // 2 * 2, int(h * k) // 2 * 2, k)


def blush(c, x, y, col=(3, 1, 1), r=6):
    c.put(c.both(lambda s: c.in_disc(s * x, y, r, r * .62)), col)


def chef(plat):
    c = head_canvas(plat, 104, 78)
    R, D, L = (3, 1, 0), (2, 0, 0), (3, 2, 0)
    for s in (1, -1):
        c.cel(c.tilt(s * 35, -20, 14, 16, s * 30), R, D, L)
        c.cel(c.tilt(s * 35, -18, 8, 11, s * 30), WHITE, None, None, line=None)
        c.put(c.tilt(s * 35, -14, 5, 7, s * 30), (1, 0, 0))
    head = c.in_disc(0, 4, 43, 31) | c.both(lambda s: c.in_disc(s * 25, 13, 21, 19))
    c.cel(head, R, D, L, sd=(3, 4))
    inner = head & ~grow(~head, 1)
    # white cheeks with a red tear mark, white brows, white muzzle
    cheeks = c.both(lambda s: c.tilt(s * 32, 14, 13, 14, s * -25)) & inner
    c.put(cheeks, WHITE); c.put(cheeks & ~shift(cheeks, -3, -3), CREAM)
    c.put(c.both(lambda s: c.tilt(s * 19, 13, 5, 13, s * -24)) & inner, D)
    c.put(c.both(lambda s: c.tilt(s * 17, -17, 8, 5, s * 14)), WHITE)
    m = c.in_disc(0, 19, 17, 13) & inner; c.put(m, WHITE); c.put(m & ~shift(m, -2, -3), CREAM)
    c.put(c.tube([(0, -26), (0, -6)], 5), L)
    c.cel(c.in_disc(0, 11, 5.5, 3.8), INK, w=0); c.disc(-1.5, 9.8, 1.6, WHITE, 1)
    blush(c, 34, 18, (3, 1, 1), 5)
    save('chef_head', plat, c, (WHITE,))
    # the hat: a big soft toque
    c = head_canvas(plat, 78, 58); S = (2, 2, 3)
    puff = c.in_disc(-20, -7, 16) | c.in_disc(20, -7, 16) | c.in_disc(0, -13, 19, 14) | c.in_rect(-22, -6, 44, 18)
    c.cel(puff, WHITE, S, None, sd=(4, 4))
    for x0, y0, x1, y1 in ((-9, 0, -11, 11), (3, -2, 2, 11), (14, 1, 13, 11)): c.line(x0, y0, x1, y1, 1.8, S)
    band = c.in_poly([(-25, 11), (25, 11), (26, 25), (-26, 25)]) | c.in_disc(0, 25, 26, 3)
    c.cel(band, WHITE, S, None); c.put(band & (c.Y > 19) & (c.Y < 23), (3, 0, 0))
    m = c.in_disc(-3, 15, 3.2) | c.in_disc(3, 15, 3.2) | c.in_poly([(-6, 16), (6, 16), (0, 22)]); c.put(m, (3, 0, 0))
    save('chef_hat', plat, c)
    # white jacket and red scarf
    c = head_canvas(plat, 96, 58)
    m = (c.in_disc(0, 8, 36, 34) | c.in_rect(-36, 8, 72, 30)) & (c.Y > -20)
    c.cel(m, WHITE, S, None, sd=(5, 2)); c.line(6, -12, 9, 30, 1.6, S)
    for y in (2, 13, 24): c.disc(-6, y, 2.6, (3, 3, 0)); c.disc(17, y, 2.6, (3, 3, 0))
    sc = c.in_disc(0, -17, 25, 8); c.cel(sc, (3, 0, 0), (2, 0, 0), (3, 1, 1))
    c.cel(c.in_poly([(-4, -12), (-16, 4), (-5, 6)]), (3, 0, 0), (2, 0, 0), w=1); c.cel(c.in_poly([(0, -12), (3, 8), (13, 1)]), (3, 0, 0), (2, 0, 0), w=1)
    c.cel(c.in_disc(-1, -11, 5), (3, 0, 0), None, (3, 1, 1), w=1)
    save('chef_body', plat, c)


def guests(plat):
    # bunny: one ear up, one ear folded
    c = head_canvas(plat); B, S = WHITE, (2, 2, 3)
    c.cel(c.tilt(-17, -31, 10, 23, -8), B, S); c.put(c.tilt(-17, -29, 5, 17, -8), (3, 1, 2))
    c.cel(c.tilt(17, -26, 10, 20, 14), B, S); c.put(c.tilt(17, -25, 5, 14, 14), (3, 1, 2))
    c.cel(c.tilt(30, -34, 14, 9, 28), B, S)
    head = c.in_disc(0, 17, 41, 32) | c.both(lambda s: c.in_disc(s * 22, 25, 21, 20)); c.cel(head, B, S, None, sd=(4, 4))
    blush(c, 30, 29, (3, 2, 2), 8); c.cel(c.in_disc(0, 21, 4.5, 3.2), (3, 1, 2), w=1)
    for s in (1, -1): c.line(s * 36, 20, s * 48, 17, 1.4, K); c.line(s * 36, 25, s * 48, 26, 1.4, K)
    save('guest_bunny', plat, c)
    # bear
    c = head_canvas(plat); B, D, L = (2, 1, 0), (1, 0, 0), (3, 2, 1)
    for s in (1, -1): c.cel(c.in_disc(s * 31, -19, 15), B, D, L, line=INK); c.disc(s * 31, -17, 8, L)
    head = c.in_disc(0, 14, 44, 35); c.cel(head, B, D, L, line=INK, sd=(4, 4))
    m = c.in_disc(0, 28, 21, 15); c.put(m, CREAM); c.put(m & ~shift(m, -3, -3), L); c.disc(0, 19, 7, INK, 4.6); c.disc(-2, 17.5, 2, WHITE, 1.2)
    blush(c, 32, 25, (3, 1, 1), 6)
    save('guest_bear', plat, c)
    # frog: eyes on top
    c = head_canvas(plat); B, D, L = (1, 3, 0), (0, 2, 0), (3, 3, 1); LN = (0, 1, 0)
    m = c.in_disc(0, 20, 49, 30) | c.both(lambda s: c.in_disc(s * 23, -7, 18)); c.cel(m, B, D, L, line=LN, sd=(4, 4))
    m2 = c.in_disc(0, 36, 36, 17) & m & ~grow(~m, 2); c.put(m2, L)
    blush(c, 37, 19, (3, 1, 1), 7); c.rect(-5, 10, 2, 2, LN); c.rect(4, 10, 2, 2, LN)
    for x, y, r in ((-4, -4, 3), (6, 0, 2.2), (-42, 10, 2.5)): c.disc(x, y, r, D)
    save('guest_frog', plat, c)
    # penguin with a yellow bobble hat
    c = head_canvas(plat); B, D, L = (0, 0, 2), (0, 0, 1), (1, 1, 3)
    head = c.in_disc(0, 14, 41, 37); c.cel(head, B, D, L, line=INK, sd=(4, 4))
    f = c.in_disc(-16, 12, 18, 19) | c.in_disc(16, 12, 18, 19) | c.in_disc(0, 29, 28, 17); c.put(f & head, WHITE); c.put(f & head & ~shift(f, -3, -3), (2, 2, 3))
    blush(c, 28, 27, (3, 1, 2), 6)
    c.cel(c.in_disc(0, 21, 10, 6) | c.in_poly([(-6, 21), (6, 21), (0, 31)]), (3, 2, 0), (3, 1, 0), None, w=1)
    hat = c.in_disc(0, -12, 34, 22) & (c.Y < -10); c.cel(hat, (3, 3, 0), (3, 2, 0), None); c.put(hat & (((c.X + 60) // 8).astype(int) % 2 == 0), (3, 2, 0))
    c.cel((np.abs(c.X) < 36) & (c.Y > -13) & (c.Y < -5), WHITE, (2, 2, 3), None); c.cel(c.in_disc(0, -38, 9), WHITE, (2, 2, 3))
    save('guest_penguin', plat, c)
    # elephant: big ears, a curly trunk
    c = head_canvas(plat); B, D, L = (1, 2, 3), (1, 1, 2), (2, 3, 3); LN = (0, 0, 1)
    for s in (1, -1): c.cel(c.tilt(s * 38, 6, 18, 27, s * -8), B, D, L, line=LN); c.put(c.tilt(s * 38, 8, 11, 19, s * -8), (3, 2, 2))
    c.cel(c.in_disc(0, 6, 33, 34), B, D, L, line=LN, sd=(4, 4))
    blush(c, 23, 22, (3, 1, 2), 5)
    tr = c.tube([(0, 17), (0, 27), (3, 35), (10, 40), (18, 39), (22, 32)], 15); c.cel(tr, B, D, L, line=LN); c.put(c.in_disc(22, 30, 5, 4), (3, 2, 2))
    for y in (20, 26): c.rect(-4, y, 9, 1.6, D)
    for s in (-1, 0, 1): c.line(s * 4, -28, s * 9, -40, 2.4, LN)
    save('guest_elephant', plat, c)
    # unicorn
    c = head_canvas(plat); P, V, T = (3, 1, 2), (2, 1, 3), (1, 3, 3)
    for x, y, r, col in ((33, -12, 14, P), (40, 7, 14, V), (38, 27, 13, T), (-34, -10, 12, V), (-39, 8, 11, P)): c.cel(c.in_disc(x, y, r), col, None, WHITE, hd=(2, 2))
    for s in (1, -1): c.cel(c.in_poly([(s * 12, -14), (s * 34, -12), (s * 29, -36)]), WHITE, None, None); c.poly([(s * 18, -16), (s * 29, -14), (s * 27, -28)], P)
    hn = c.in_poly([(-7, -20), (7, -20), (0, -53)]); c.cel(hn, (3, 3, 0), (3, 2, 0), None); c.put(hn & (((c.Y + c.X * .5 + 90) // 5).astype(int) % 2 == 0), (3, 2, 0))
    c.cel(c.in_disc(0, 15, 36, 34), WHITE, (2, 2, 3), None, sd=(4, 4))
    c.put(c.in_disc(0, 34, 22, 13), (3, 2, 2)); c.rect(-7, 28, 2.4, 2.4, P); c.rect(5, 28, 2.4, 2.4, P)
    for x, y, r, col in ((-14, -18, 11, T), (3, -20, 12, P), (17, -15, 9, V)): c.cel(c.in_disc(x, y, r, r * .8), col, None, WHITE, hd=(2, 2))
    blush(c, 28, 24, P, 5)
    save('guest_unicorn', plat, c)
    # little dragon-dino
    c = head_canvas(plat); B, D, L = (2, 1, 3), (1, 0, 2), (3, 2, 3); LN = (0, 0, 1)
    for x, y, a in ((-30, -20, -36), (-16, -30, -18), (0, -34, 0), (16, -30, 18), (30, -20, 36)):
        r = math.radians(a); ux, uy = math.sin(r), -math.cos(r); c.cel(c.in_poly([(x - uy * 9, y + ux * 9), (x + uy * 9, y - ux * 9), (x + ux * 19, y + uy * 19)]), (3, 3, 0), (3, 2, 0), None, line=LN)
    c.cel(c.in_disc(0, 6, 38, 32) | c.in_disc(0, 27, 34, 21), B, D, L, line=LN, sd=(4, 4))
    c.put(c.in_disc(0, 31, 26, 13), L); c.rect(-9, 20, 3, 3, LN); c.rect(7, 20, 3, 3, LN)
    blush(c, 31, 20, (3, 1, 2), 5)
    for x, y, r in ((-20, -14, 3), (-12, -19, 2), (22, -13, 2.6)): c.disc(x, y, r, D)
    save('guest_dino', plat, c)


def cat(plat):
    """The kitchen cat: asleep, awake."""
    k = PLAT[plat][2]; w, h = int(64 * k) // 2 * 2, int(46 * k) // 2 * 2
    sheet = Canvas(w * 2, h, clear=True)
    B, D, L = (1, 1, 1), (0, 0, 0), (2, 2, 2)
    for f in (0, 1):
        c = Art(w, h, k)
        c.cel(c.tube([(16, 14), (27, 11), (27, 0)], 7), B, None, L, line=INK)
        c.cel(c.in_disc(5, 10, 24, 12) & (c.Y < 19), B, None, L, line=INK)
        hy = 6 if f == 0 else 0
        for s in (1, -1): c.cel(c.in_poly([(-10 + s * 5, hy - 5), (-10 + s * 15, hy - 5), (-10 + s * 14, hy - 18)]), B, None, None, line=INK); c.poly([(-10 + s * 8, hy - 6), (-10 + s * 13, hy - 6), (-10 + s * 12, hy - 13)], (3, 1, 2))
        c.cel(c.in_disc(-10, hy, 16, 12.5), B, None, L, line=INK)
        c.put(c.in_disc(-10, hy + 6, 8, 5), WHITE); c.disc(-10, hy + 3, 2, (3, 1, 2), 1.4)
        if f == 0:
            for s in (1, -1): c.line(-10 + s * 4, hy - 1, -10 + s * 7, hy + 1, 1.6, WHITE); c.line(-10 + s * 7, hy + 1, -10 + s * 10, hy - 1, 1.6, WHITE)
        else:
            for s in (1, -1): c.disc(-10 + s * 7, hy - 2, 4.6, (3, 3, 0), 5); c.disc(-10 + s * 7, hy - 2, 2, INK, 3.6); c.rect(-10 + s * 7 - 2, hy - 5, 2, 2, WHITE)
        c.cel(c.in_disc(-18, 18, 5, 3), WHITE, w=1, line=INK); c.cel(c.in_disc(-5, 18, 5, 3), WHITE, w=1, line=INK)
        sheet.paste(c, f * w, 0)
    save('cat', plat, sheet)


def lamp(plat):
    k = PLAT[plat][2]; c = Art(int(76 * k) // 2 * 2, int(46 * k) // 2 * 2, k)
    c.cel(c.in_disc(0, 12, 9), (3, 3, 0), None, WHITE)
    m = c.in_disc(0, 13, 34, 28) & (c.Y < 13); c.cel(m, (3, 0, 0), (2, 0, 0), (3, 1, 1), sd=(4, 2)); c.cel((np.abs(c.X) < 35) & (c.Y > 9) & (c.Y < 13), (3, 3, 0), (3, 2, 0), w=1)
    c.cel(c.in_rect(-5, -21, 10, 7), (3, 3, 0), (3, 2, 0), w=1)
    save('lamp', plat, c)


# ---------------------------------------------------------------------------------------------------
# Toppings and signs, one sheet of 8 x 2 squares
# ---------------------------------------------------------------------------------------------------
def items(plat):
    k = PLAT[plat][2]; n = int(30 * k) // 2 * 2
    R, DR, PK, LP, Y, CR, O, BR, BL, NV, G, LG, GR = (3, 0, 0), (2, 0, 0), (3, 1, 2), (3, 2, 2), (3, 3, 0), CREAM, (3, 2, 0), (2, 1, 0), (1, 1, 3), (0, 0, 2), (0, 2, 0), (1, 3, 0), (2, 2, 2)
    def strawberry(c):
        c.cel(c.in_poly([(-10, -3), (10, -3), (4, 9), (0, 12), (-4, 9)]) | c.in_disc(-5, -3, 6) | c.in_disc(5, -3, 6), R, DR, PK)
        for x, y in ((-5, -1), (1, -2), (6, 0), (-2, 4), (3, 5), (0, 9)): c.rect(x, y, 1.6, 2, Y)
        for a in (-60, -25, 15, 55): r = math.radians(a); c.cel(c.dist(0, -8, 8 * math.sin(r), -8 - 3.6 * math.cos(r)) < 1.8, G, None, None, line=None)
        c.disc(0, -8, 4, LG, 2)
    def banana(c):
        c.cel(c.in_disc(0, 2, 11, 9), O, None, None); c.disc(0, 0, 11, Y, 8.4); c.disc(0, 0, 9, CR, 6.6)
        for a in range(5): c.disc(3.6 * math.cos(a * 1.257), 2.4 * math.sin(a * 1.257), 1.1, BR, .9)
    def blueberry(c):
        for x, y in ((-5, 3), (6, 2), (0, -5)): c.cel(c.in_disc(x, y, 6), BL, NV, WHITE, hd=(1, 1), line=NV, w=1); c.disc(x + .6, y - .6, 2, NV)
    def cream(c):
        for y, r in ((6, 12), (0, 9), (-6, 6)): c.cel(c.in_disc(0, y, r, r * .58), WHITE, GR, None, sd=(1, 2))
        c.cel(c.in_poly([(-4, -8), (4, -8), (3, -14)]), WHITE, None, None, line=None); c.disc(-4, 4, 2.5, WHITE, 1)
    def cherry(c):
        c.line(1, -2, 5, -12, 2, G); c.cel(c.tilt(9, -11, 5, 2.6, 20), LG, G, w=1); c.cel(c.in_disc(0, 4, 8.6), R, DR, PK); c.disc(-3, 1, 2, WHITE)
    def star(c):
        p = [((12 if i % 2 == 0 else 5.6) * math.sin(i * math.pi / 5), -(12 if i % 2 == 0 else 5.6) * math.cos(i * math.pi / 5) + 1) for i in range(10)]
        c.cel(c.in_poly(p), Y, O, WHITE, hd=(1, 1)); c.disc(-3, 1, 1.1, K, 1.7); c.disc(3, 1, 1.1, K, 1.7)
    def bottle(c, body, dark, cap):
        c.cel(c.in_rect(-3, -13, 6, 5), cap, w=1); c.cel(c.in_disc(0, 3, 9, 10) | c.in_rect(-4, -8, 8, 6), body, dark, CR); c.cel(c.in_rect(-7, 1, 14, 7), WHITE, None, None, w=1)
    def syrup(c): bottle(c, O, BR, R); c.disc(0, 4.5, 3.4, Y, 2)
    def choco(c): bottle(c, BR, K, WHITE); m = c.in_disc(-1.6, 3.6, 2) | c.in_disc(1.6, 3.6, 2) | c.in_poly([(-3.6, 4), (3.6, 4), (0, 8)]); c.put(m, R)
    def shaker(c):
        m = c.in_poly([(-7, -4), (7, -4), (9, 12), (-9, 12)]); c.cel(m, WHITE, GR, None); c.cel(c.in_disc(0, -5, 8, 6) & (c.Y < -3), PK, None, LP)
        for x, y, q in ((-4, 1, R), (2, 0, BL), (5, 4, Y), (-5, 7, LG), (0, 6, PK), (4, 9, O), (-1, 3, O)): c.rect(x, y, 2.6, 2.6, q)
    def face(c):
        c.cel(c.in_disc(0, 0, 13, 12), O, BR, Y); c.disc(-4.5, -3, 2, K, 3); c.disc(4.5, -3, 2, K, 3); c.disc(-5, -4.4, .9, WHITE); c.disc(4, -4.4, .9, WHITE)
        m = c.in_disc(0, 2, 6, 6) & (c.Y > 3); c.put(m, K); c.put(c.in_disc(0, 7.5, 3, 1.6) & m, R)
    def bell(c):
        m = c.in_disc(0, 4, 11, 13) & (c.Y < 4); c.cel(m, Y, O, WHITE); c.cel(c.in_rect(-13, 5, 26, 5), R, DR, None); c.cel(c.in_disc(0, -10.5, 3), O, w=1)
    def pan(c):
        c.cel(c.tube([(-7, 6), (-13, 11)], 4), R, None, None, w=1); c.cel(c.in_disc(2, 0, 11.5, 9), GR, None, WHITE); c.disc(2, 0, 9, K, 6.6); c.disc(2, 0, 7, O, 4.6); c.disc(1, -1, 4, Y, 2)
    def ladle(c):
        c.cel(c.tube([(3, 0), (11, -12)], 4), GR, None, None, w=1); c.cel(c.in_disc(-3, 3, 10, 8) & (c.Y > 0), GR, None, WHITE); c.cel(c.in_disc(-3, 1, 9.4, 3), CR, w=1); c.cel(c.in_disc(-3, 13, 2, 2.4), CR, w=1)
    def flip(c):
        ring = c.in_disc(0, 1, 11, 11) & ~c.in_disc(0, 1, 6, 6) & ~((c.Y > 0) & (c.X > -20) & (np.abs(c.X) < 20)); ar = c.in_poly([(3, 0), (15, 0), (9, 8)])
        c.cel(ring | ar | c.in_rect(-11, 0, 5, 3), WHITE, None, None); m = c.in_disc(-3, 9.5, 9, 4.2); c.cel(m, O, BR, Y)
    def plate(c):
        c.cel(c.in_disc(0, 6, 14, 6), WHITE, GR, None); 
        for y in (4, 0, -4): c.cel(c.in_disc(0, y, 9.5, 4), O, BR, None, w=1)
        c.disc(0, -4.6, 7, Y, 2.2); c.rect(-2, -8, 4, 3, CR)
    def heart(c):
        c.cel(c.in_disc(-5, -3, 6.4) | c.in_disc(5, -3, 6.4) | c.in_poly([(-11, 0), (11, 0), (0, 12)]), R, DR, PK, sd=(2, 2)); c.disc(-6, -5, 2, WHITE)
    draw = [strawberry, banana, blueberry, cream, cherry, star, syrup, choco, shaker, face, bell, pan, ladle, flip, plate, heart]
    sheet = Canvas(n * 8, n * 2, clear=True)
    for i, f in enumerate(draw):
        c = Art(n, n, k * .97); f(c); sheet.paste(c, i % 8 * n, i // 8 * n)
    save('items', plat, sheet, (WHITE, K, R, Y, O))


os.makedirs(OUT, exist_ok=True)
for p in PLAT:
    for f in (kitchen, stove, chef, guests, cat, lamp, items): f(p)
