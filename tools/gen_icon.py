#!/usr/bin/env python3
"""Generates the launcher icon: Keitje's face with his sprout, 25x25.

The launcher shows icons in four greys, and in Dark Mode as their negative
(black and white swap, the two greys swap). So it is a line drawing: black
lines, open (transparent) areas that take the background, dark grey for tone.
No white highlight: that would become a black spot.
Run from the project root:  python3 tools/gen_icon.py
"""
from PIL import Image

N = 25
im = Image.new("RGBA", (N, N), (0, 0, 0, 0))
p = im.load()
K, D, L, OPEN = (0, 0, 0, 255), (85, 85, 85, 255), (170, 170, 170, 255), (0, 0, 0, 0)


def ell(cx, cy, rx, ry):
    return {(x, y) for y in range(N) for x in range(N) if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1}


def put(cells, c):
    for x, y in cells:
        p[x, y] = c


for x0 in (8.5, 15.5):                                       # the sprout
    put(ell(x0, 3, 4.6, 3.1), K)
    put(ell(x0, 3, 3.3, 1.9), D)
put([(12, y) for y in range(3, 8)], K)
face = ell(12, 15.2, 10.8, 8.1)
put(ell(12, 15.2, 12.3, 9.6), K)
put(face, OPEN)
put(face - ell(10.6, 13.6, 10.9, 8.0), L)                    # a soft shade at the lower right
for x0 in (7, 17):
    put(ell(x0, 14.5, 1.6, 2.6), K)
put([(3, 18), (4, 18), (20, 18), (21, 18)], D)
put([(9, 18), (10, 19), (11, 20), (12, 20), (13, 20), (14, 19), (15, 18)], K)
im.save("resources/images/menu_icon.png")
