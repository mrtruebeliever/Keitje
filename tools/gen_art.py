#!/usr/bin/env python3
"""Turns the generated art in art/ into Pebble resources.

    python3 tools/gen_art.py            # writes resources/images/*.png
    python3 tools/gen_art.py --preview out.png

Backgrounds are square art: gabbro (260x260) gets the whole picture, emery
(200x228) the middle strip. Every output uses at most 16 of the 64 Pebble
colours, so it loads as a 4-bit palette bitmap.
"""
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, "art")
OUT = os.path.join(ROOT, "resources", "images")
CLEAR = 64  # index of "transparent" next to the 64 colours

PAL64 = np.array([[(i >> 4 & 3) * 85, (i >> 2 & 3) * 85, (i & 3) * 85] for i in range(64)], float)


def oklab(rgb):
    c = np.clip(rgb / 255.0, 0, 1) ** 2.2
    m1 = np.array([[.4122, .5363, .0514], [.2119, .6807, .1074], [.0883, .2817, .6300]])
    m2 = np.array([[.2105, .7936, -.0041], [1.9780, -2.4286, .4506], [.0259, .7828, -.8087]])
    return np.cbrt(c @ m1.T) @ m2.T


LAB64 = oklab(PAL64)


def to64(rgb):
    """Nearest Pebble colour for an (..., 3) array. Colours are made a little
    livelier first, and hue counts for more than lightness: browns stay brown
    instead of turning grey or mauve."""
    grey = rgb.mean(-1, keepdims=True)
    lab = oklab(np.clip(grey + (rgb - grey) * 1.15, 0, 255))
    w = np.array([1.0, 1.7, 1.7])
    flat = (lab * w).reshape(-1, 3)
    pal = LAB64 * w
    out = np.empty(len(flat), int)
    for i in range(0, len(flat), 65536):
        d = ((flat[i:i + 65536, None] - pal[None]) ** 2).sum(-1)
        out[i:i + 65536] = d.argmin(1)
    return out.reshape(rgb.shape[:-1])


def shrink(a, w, h, clear=None):
    """One colour per target pixel: the median of its block (which takes the
    noise out), or transparent when most of the block is."""
    H, W = a.shape[:2]
    rgb = np.zeros((h, w, 3))
    hole = np.zeros((h, w), bool)
    for y in range(h):
        y0, y1 = int(y * H / h), max(int((y + 1) * H / h), int(y * H / h) + 1)
        for x in range(w):
            x0, x1 = int(x * W / w), max(int((x + 1) * W / w), int(x * W / w) + 1)
            px = a[y0:y1, x0:x1].reshape(-1, 3)
            if clear is not None:
                k = clear[y0:y1, x0:x1].ravel()
                if k.mean() > 0.5:
                    hole[y, x] = True
                    continue
                px = px[~k]
            rgb[y, x] = np.median(px, axis=0)
    return np.where(hole, CLEAR, to64(rgb))


def biggest(solid):
    """Keeps the largest connected shape: drops crumbs from a neighbour cell."""
    lab = np.zeros(solid.shape, int)
    best, n = (0, 0), 0
    for y0, x0 in zip(*np.where(solid)):
        if lab[y0, x0]:
            continue
        n += 1
        stack, size = [(y0, x0)], 0
        lab[y0, x0] = n
        while stack:
            y, x = stack.pop()
            size += 1
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    v, u = y + dy, x + dx
                    if 0 <= v < solid.shape[0] and 0 <= u < solid.shape[1] and solid[v, u] and not lab[v, u]:
                        lab[v, u] = n
                        stack.append((v, u))
        best = max(best, (size, n))
    return lab == best[1]


def limit(idx, n):
    """Keep colours that matter most, move the rest to the nearest kept one."""
    cnt = np.bincount(idx.ravel(), minlength=65)
    cnt[CLEAR] = 0
    keep = []
    score = cnt.astype(float)
    while len(keep) < n and score.max() > 0:
        c = int(score.argmax())
        keep.append(c)
        # colours close to one already kept are worth less
        d = np.sqrt(((LAB64 - LAB64[c]) ** 2).sum(1))
        score[:64] *= np.clip(d / 0.22, 0, 1)
    lut = np.arange(65)
    for c in range(64):
        lut[c] = keep[int(((LAB64[keep] - LAB64[c]) ** 2).sum(1).argmin())]
    return lut[idx], keep


def save(idx, name, clear=False):
    idx, keep = limit(idx, 15 if clear else 16)
    im = Image.new("P", (idx.shape[1], idx.shape[0]))
    order = ([CLEAR] if clear else []) + keep
    pos = np.zeros(65, np.uint8)
    pal = []
    for i, c in enumerate(order):
        pos[c] = i
        pal += [0, 0, 0] if c == CLEAR else [int(v) for v in PAL64[c]]
    im.putdata([int(v) for v in pos[idx].ravel()])
    im.putpalette(pal + [0] * (768 - len(pal)))
    kw = {"transparency": 0} if clear else {}
    path = os.path.join(OUT, name + ".png")
    im.save(path, bits=4, optimize=True, **kw)
    return path


def background(name):
    a = np.asarray(Image.open(os.path.join(ART, name + ".png")).convert("RGB"), float)
    save(shrink(a, 260, 260), "bg_%s~gabbro" % name)
    return save(shrink(a, 228, 228)[:, 14:214], "bg_%s~emery" % name)


def cells(name, cols, rows):
    """Cuts a sheet on a magenta background into (pixels, transparent) pairs."""
    a = np.asarray(Image.open(os.path.join(ART, name + ".png")).convert("RGB"), float)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    key = (r > 150) & (b > 150) & (g < 110) & (abs(r - b) < 90)
    H, W = key.shape
    m = 8  # skip the grid lines some sheets came with
    for j in range(rows):
        for i in range(cols):
            sl = (slice(j * H // rows + m, (j + 1) * H // rows - m),
                  slice(i * W // cols + m, (i + 1) * W // cols - m))
            solid = biggest(~key[sl])
            ys, xs = np.where(solid)
            box = (slice(ys.min(), ys.max() + 1), slice(xs.min(), xs.max() + 1))
            # holes inside a shape are magenta too, so the key decides there
            yield a[sl][box], ~solid[box]


def sheet(name, sprites, cols, cw, ch, bottom=False):
    rows = (len(sprites) + cols - 1) // cols
    out = np.full((rows * ch, cols * cw), CLEAR)
    for n, s in enumerate(sprites):
        if isinstance(s, tuple):
            px, hole = s
            k = min(cw / px.shape[1], ch / px.shape[0])
            s = shrink(px, max(1, round(px.shape[1] * k)), max(1, round(px.shape[0] * k)), hole)
        h, w = s.shape
        x = n % cols * cw + (cw - w) // 2
        y = n // cols * ch + (ch - h if bottom else (ch - h) // 2)
        out[y:y + h, x:x + w] = s
    out[out == 0b111101] = 0b111100  # pale yellow reads as cream on the watch: use full yellow
    return save(out, name, clear=True)


def rope_icon():
    """The generated jump rope read as headphones, so this one is drawn here."""
    n = 28
    g = np.full((n, n), CLEAR)
    brown, red, pink = 0b111000, 0b110000, 0b111010

    def dot(x, y, c, r):
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if dx * dx + dy * dy <= r * r + 1 and 0 <= x + dx < n and 0 <= y + dy < n:
                    g[y + dy, x + dx] = c
    pts = [(round(13.5 + 10 * np.cos(t)), round(11 + 13 * np.sin(t))) for t in np.linspace(0, np.pi, 80)]
    for x, y in pts:
        dot(x, y, 0, 2)
    for x, y in pts:
        dot(x, y, brown, 1)
    for x0 in (1, 21):
        g[0:12, x0:x0 + 6] = 0
        g[1:11, x0 + 1:x0 + 5] = red
        g[2:8, x0 + 1] = pink
    return g


def main():
    os.makedirs(OUT, exist_ok=True)
    paths = [background(n) for n in ("room", "kitchen", "stage", "disco", "garden", "bath")]
    paths.append(sheet("foods", list(cells("foods", 4, 3)), 4, 36, 36))
    hats = list(cells("hats", 4, 2))
    paths.append(sheet("hats", hats, 4, 48, 42, bottom=True))
    icons = list(cells("icons", 4, 2))
    icons[3] = rope_icon()
    paths.append(sheet("icons", icons, 4, 28, 28))
    print("total %d bytes" % sum(os.path.getsize(p) for p in paths))
    if "--preview" in sys.argv:
        prev = Image.new("RGB", (1240, 480), (90, 120, 160))
        for i, p in enumerate(paths[:6]):
            prev.paste(Image.open(p).convert("RGB"), (i * 206, 0))
        x = 0
        for p in paths[6:]:
            im = Image.open(p).convert("RGBA")
            im = im.resize((im.width * 2, im.height * 2), 0)
            prev.paste(im, (x, 240), im)
            x += im.width + 10
        prev.save(sys.argv[sys.argv.index("--preview") + 1])


if __name__ == "__main__":
    main()
