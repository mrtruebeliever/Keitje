#!/usr/bin/env python3
"""Generates the launcher icon: Keitje's face with his sprout, 25x25.

The launcher shows icons in four greys, so: black outline, light body, black
eyes. Run from the project root:  python3 tools/gen_icon.py
"""
from PIL import Image

N = 25
im = Image.new("RGBA", (N, N), (0, 0, 0, 0))
p = im.load()


def ell(cx, cy, rx, ry, c):
    for y in range(N):
        for x in range(N):
            if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1:
                p[x, y] = c


K, B, L, G, W = (0, 0, 0, 255), (85, 170, 255, 255), (170, 255, 255, 255), (0, 170, 0, 255), (255, 255, 255, 255)
for x0 in (8.5, 15.5):
    ell(x0, 3, 4.6, 3.1, K)
    ell(x0, 3, 3.3, 1.9, G)
for y in range(3, 8):
    p[12, y] = K
ell(12, 15.2, 12.3, 9.6, K)
ell(12, 15.2, 10.8, 8.1, B)
ell(9.5, 12.2, 6.5, 4.2, L)
for x0 in (7, 17):
    ell(x0, 15, 2.1, 3.1, K)
    p[x0 - 1, 13] = W
    p[x0, 13] = W
for x, y in ((10, 19), (11, 20), (12, 20), (13, 20), (14, 19)):
    p[x, y] = K
im.save("resources/images/menu_icon.png")
