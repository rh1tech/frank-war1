#!/usr/bin/env python3
"""The logo's letters (src/ui/fonts/logo_shades.h): FRANK in stone and WARCRAFT
in gold, drawn here as polygons after the forms of the game's title and cut
like it: every edge a facet, lit from the top left.

A pixel is 0 clear, 1 the outline, 2..15 the shade from dark to light; two
pixels a byte, the low nibble first. src/ui/warlogo.c colours them.

    python3 tools/mklogo.py [preview.png]        (numpy, scipy, Pillow)

Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
SPDX-License-Identifier: GPL-2.0-or-later
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

SS = 6
# letter: (advance, outline, holes); W and C stand taller, as in the title
L = {
    "W": (112, [(0, 0), (37, 0), (31, 8), (40, 56), (52, 14), (56, 8), (60, 14), (73, 56), (82, 8), (75, 0), (113, 0),
                (104, 9), (84, 94), (69, 94), (56, 50), (43, 94), (28, 94), (9, 9)], []),
    "A": (69, [(10, 24), (41, 24), (48, 32), (65, 84), (73, 92), (46, 92), (50, 85), (46, 74), (25, 74), (22, 85), (27, 92),
               (1, 92), (8, 84), (27, 36), (19, 34)], [[(36, 42), (43, 63), (29, 63)]]),
    "R": (66, [(0, 24), (42, 24), (60, 37), (60, 51), (45, 61), (61, 84), (71, 92), (47, 92), (28, 65), (25, 65), (25, 85),
               (31, 92), (1, 92), (8, 85), (8, 32)], [[(25, 35), (38, 35), (44, 42), (38, 53), (25, 53)]]),
    "C": (66, [(38, 0), (68, 26), (57, 42), (38, 25), (22, 38), (22, 72), (38, 86), (57, 70), (66, 84), (38, 112), (4, 82),
               (4, 30)], []),
    "F": (57, [(0, 24), (58, 24), (54, 43), (46, 35), (25, 35), (25, 53), (38, 53), (45, 47), (45, 70), (38, 63), (25, 63),
               (25, 85), (31, 92), (1, 92), (8, 85), (8, 32)], []),
    "T": (70, [(0, 24), (70, 24), (70, 46), (59, 35), (43, 35), (43, 85), (50, 92), (20, 92), (27, 85), (27, 35), (11, 35),
               (0, 46)], []),
    "N": (70, [(0, 24), (25, 24), (48, 64), (48, 31), (42, 24), (70, 24), (63, 31), (63, 94), (52, 94), (22, 46), (22, 85),
               (28, 92), (0, 92), (7, 85), (7, 31)], []),
    "K": (68, [(0, 24), (30, 24), (24, 31), (24, 52), (41, 31), (36, 24), (66, 24), (41, 56), (60, 84), (70, 92), (45, 92),
               (25, 64), (24, 64), (24, 85), (30, 92), (0, 92), (7, 85), (7, 31)], []),
}


def render(word, scale, out):
    top, bot = (0, 112) if "W" in word else (24, 94)
    w = sum(L[c][0] for c in word) + 6
    W, H = round(w * scale) + 2 * out + 1, round((bot - top) * scale) + 2 * out + 1
    im = Image.new("L", (W * SS, H * SS))
    d = ImageDraw.Draw(im)
    x = 0
    for c in word:
        adv, poly, holes = L[c]
        at = lambda p: ((((x + p[0]) * scale) + out) * SS, (((p[1] - top) * scale) + out) * SS)
        d.polygon([at(p) for p in poly], fill=255)
        for h in holes:
            d.polygon([at(p) for p in h], fill=0)
        x += adv
    m = np.array(im) > 127
    dist = ndimage.distance_transform_edt(m)
    # the facets' slope from the distance to the edge, smoothed a little
    h = ndimage.gaussian_filter(dist, SS * 0.35)
    gy, gx = np.gradient(h)
    n = np.hypot(gx, gy) + 1e-6
    lit = (gx * 0.55 + gy * 0.84) / n * np.minimum(1, n * 1.4)     # +1: faces the light (top left)
    ridge = np.clip(1 - n * 1.2, 0, 1)
    v = 0.50 + 0.40 * lit + 0.18 * ridge
    v += 0.10 * (0.5 - np.linspace(0, 1, m.shape[0]))[:, None]     # a little darker downwards
    box = lambda a: a.reshape(H, SS, W, SS).mean(axis=(1, 3))
    cov = box(m.astype(float))
    val = box(np.where(m, v, 0)) / np.maximum(cov, 1e-6)
    inside = cov >= 0.5
    near = ndimage.distance_transform_edt(~inside) <= out - 0.2
    shade = np.clip(np.round(2 + val * 13), 2, 15).astype(int)
    return np.where(inside, shade, np.where(near, 1, 0))


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = ["/* Made by tools/mklogo.py: 0 clear, 1 outline, 2..15 dark to light; the low nibble first */",
           "/* SPDX-License-Identifier: GPL-2.0-or-later */", "#pragma once", "#include <stdint.h>", ""]
    pics = []
    for name, word, scale, o in (("war_big", "WARCRAFT", 1.02, 3), ("frank_big", "FRANK", 0.62, 2),
                                 ("war_small", "WARCRAFT", 0.31, 1), ("frank_small", "FRANK", 0.33, 1)):
        a = render(word, scale, o)
        h, w = a.shape
        w2 = (w + 1) // 2
        b = np.zeros((h, w2 * 2), int)
        b[:, :w] = a
        data = (b[:, 0::2] | b[:, 1::2] << 4).ravel()
        out += [f"#define {name.upper()}_W {w}", f"#define {name.upper()}_H {h}",
                f"static const uint8_t {name}_shades[{len(data)}] = {{"]
        out += ["    " + ", ".join(str(v) for v in data[i:i + 24]) + "," for i in range(0, len(data), 24)]
        out += ["};", ""]
        pics.append((name, a))
        print(name, w, h, len(data))
    os.makedirs(os.path.join(here, "../src/ui/fonts"), exist_ok=True)
    open(os.path.join(here, "../src/ui/fonts/logo_shades.h"), "w").write("\n".join(out))
    if len(sys.argv) > 1:
        ramp = lambda s: [tuple(int(np.interp(i, range(len(s)), [c >> k & 255 for c in s])) for k in (16, 8, 0))
                          for i in np.linspace(0, len(s) - 1, 14)]
        gold = ramp([0x4A2008, 0x8C4A18, 0xC87820, 0xFFB830, 0xFFD868, 0xFFF4B8])
        stone = ramp([0x2C343C, 0x59646C, 0x8D989A, 0xBDC6BD, 0xE8F0E4])
        im = Image.new("RGB", (620, 360), (14, 30, 52))
        y = 10
        for name, a in pics:
            pal = [(14, 30, 52), (6, 6, 10)] + (gold if "war" in name else stone)
            t = Image.new("RGB", (a.shape[1], a.shape[0]))
            t.putdata([pal[v] for v in a.ravel()])
            im.paste(t, (10, y))
            y += a.shape[0] + 12
        im.resize((1240, 720), 0).save(sys.argv[1])


main()
