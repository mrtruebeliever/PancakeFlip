#!/usr/bin/env python3
"""Launcher icon: 25x25, four greys (0, 85, 170, 255) and transparent, like the system icons.
A pan with a pancake in the air."""
import os
from PIL import Image, ImageDraw
K, D, L, O = (0, 0, 0, 255), (85, 85, 85, 255), (170, 170, 170, 255), (255, 255, 255, 255)
im = Image.new('RGBA', (25, 25), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
# pan: handle to the left, black rim, dark inside
d.line([(1, 22), (7, 19)], fill=K, width=3)
d.ellipse([5, 15, 24, 24], fill=K)
d.ellipse([7, 16, 22, 21], fill=D)
# pancake: a tilted slab with a light top, a grey edge and a pat of butter
for dx, dy, c in ((0, 3, K), (0, 0, None)):
    big = Image.new('L', (200, 200), 0); ImageDraw.Draw(big).ellipse([28, 62, 172, 138], fill=255)
    m = big.rotate(16, resample=Image.BICUBIC).resize((25, 25), Image.LANCZOS)
    for y in range(25):
        for x in range(25):
            if m.getpixel((x, y)) < 128: continue
            yy = y - 6 + dy
            if 0 <= yy < 25:
                edge = any(not (0 <= x + a < 25 and 0 <= y + b < 25) or m.getpixel((x + a, y + b)) < 128 for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                im.putpixel((x, yy), K if edge else (L if c else O))
d.rectangle([11, 5, 13, 6], fill=L)
# whoosh marks
for x, y in ((2, 10), (2, 11), (22, 11), (22, 12)): im.putpixel((x, y), K)
im.save(os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + '/resources/images/menu_icon.png')
