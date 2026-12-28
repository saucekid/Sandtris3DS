"""The HOME Menu's pictures: meta/icon.png (48 x 48) and meta/banner.png (256 x 128). Run after tools/art.py, whose letters it uses."""
import os
import re
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import font  # noqa: E402
OBJ, META = HERE + '/../obj/art/', HERE + '/../meta/'
RED, YELLOW, BLUE, GREEN = (255, 90, 66), (255, 200, 40), (66, 116, 255), (60, 208, 92)
q = np.random.default_rng(5)


def grain(c, n):
    return np.array(c, float) * q.choice((.82, .93, 1, 1, 1.09), n)[:, None]


def heap(im, tops, inks, x0, x1):
    """Strata of sand: tops[k] is the surface of layer k at every column, the first one highest."""
    h = im.shape[0]
    for x in range(x0, x1):
        for k, c in enumerate(inks):
            a, b = int(tops[k][x - x0]), h if k + 1 == len(inks) else int(tops[k + 1][x - x0])
            a = max(a, 0)
            if b > a:
                im[a:b, x, :3], im[a:b, x, 3] = grain(c, b - a), 255


def icon():
    """An S of sand in the tank of the 3D logo (tools/collapse3d.py), its foot running out over the sand below. Two pixels a grain, 21 grains across."""
    n, m = 48, 21
    y, x = np.mgrid[0:n, 0:n]
    im = np.ones((n, n, 3)) * (164, 224, 224)
    im *= q.choice((.95, 1, 1, 1.03), (5, 5))[np.clip((y - 3) // 11, 0, 4), np.clip((x - 3) // 11, 0, 4)][..., None]
    im[((x - 3) % 11 == 0) | ((y - 3) % 11 == 0)] = 224, 246, 244
    im[3:6] *= np.array((.72, .82, .9))[:, None, None]                                          # the rim's shadow
    inks = [np.array(k, float) for k in (RED, YELLOW, BLUE, GREEN)]
    sand = np.full((m, m), -1)
    for k, h in enumerate((5, 4, 4, 3, 3, 3, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3)):
        sand[m - h:, k] = 3 if k < 6 else 2 if k < 13 else 1
    w, strokes, breaks = font.G['S']
    font.G['S'] = (.9, [(strokes[0][0], .5, .25, .5, .25, 90, 305), (strokes[0][0], .5, .75, .5, .25, -90, 125)], breaks)
    s = font.glyph('S', 17, False, .27, 0) > .5
    font.G['S'] = (w, strokes, breaks)
    at = (m - s.shape[1]) // 2 - 1
    sand[1:1 + s.shape[0], at:at + s.shape[1]][s] = 0
    for k in range(13, m):                                                                      # the foot runs out
        sand[13 + int((k - 13) * .72):m - 3 + (k > 17), k] = 0
    full = np.zeros((n, n), bool)
    full[3:45, 3:45] = np.kron(sand >= 0, np.ones((2, 2), bool))
    edge = np.logical_or.reduce([np.roll(full, d, (0, 1)) for d in ((1, 0), (0, 1), (1, 1), (-1, 0), (0, -1), (2, 1), (2, 2))])
    im[edge & ~full] = 18, 44, 84
    for r, k in np.argwhere(sand >= 0):
        c = inks[sand[r, k]] * q.choice((.84, .93, 1, 1, 1.07))
        if r == 0 or sand[r - 1, k] < 0:
            c = c * .5 + 125
        elif r < m - 1 and sand[r + 1, k] < 0:
            c = c * .8
        im[3 + r * 2:5 + r * 2, 3 + k * 2:5 + k * 2] = c
    out = np.hypot(np.maximum(0, abs(x - 23.5) - 16.5), np.maximum(0, abs(y - 23.5) - 16.5))    # the rim, round at its corners
    im[out > 4] = 196, 214, 214
    im[out > 5] = 250, 252, 246
    Image.fromarray(np.clip(im, 0, 255).astype('u1')).save(META + 'icon.png')


def banner():
    w, h = 256, 128
    im = np.zeros((h, w, 4))
    c = np.arange(w)
    cone = lambda mid, top, k: top + np.abs(c - mid) * k
    top = np.minimum.reduce([cone(74, 84, .42), cone(186, 78, .40), cone(128, 98, .3), cone(4, 108, .3), cone(250, 106, .3)])
    a = np.maximum(top + 7, np.minimum(cone(60, 98, .3), cone(200, 96, .3)))
    b = np.maximum(a + 5, 111 + 3 * np.sin(c / 19))
    d = np.maximum(b + 4, 120 + 2 * np.sin(c / 11 + 1))
    heap(im, [top + q.integers(0, 2, w), a, b, d], (YELLOW, BLUE, RED, GREEN), 0, w)
    sheet = Image.open(OBJ + 'letters.png').convert('RGBA')
    kind = np.fromfile(HERE + '/../romfs/letters.map', 'u1').reshape(256, 512)
    s = open(HERE + '/../source/atlas.h').read()
    s = s[s.index('kLetters'):]
    rects = [tuple(map(int, m)) for m in re.findall(r'\{(\d+), (\d+), (\d+), (\d+), \{\{', s)]
    assert len(rects) == 8
    inks = [np.array(k, float) for k in (YELLOW, RED, BLUE, GREEN)]
    pic = np.array(sheet).astype(float)
    for i, (x, y, lw, lh) in enumerate(rects):                                                  # sand in every letter
        yy, xx = np.mgrid[0:lh, 0:lw]
        band = ((yy + 3 * np.sin(xx / 9 + i) + i * 13) // 13).astype(int) % 4
        sand = np.array(inks)[band] * q.choice((.86, 1, 1, 1.08), (lh, lw, 1))
        full = (yy > 16 + 3 * np.sin(xx / 6 + i))[..., None]
        k, part = kind[y:y + lh, x:x + lw], pic[y:y + lh, x:x + lw, :3]
        for v, m in ((1, 1), (2, .72), (3, 1)):
            on = (k == v)[..., None] & full
            part[...] = np.where(on, sand * m * (.6 if v == 3 else 1) + (100 if v == 3 else 0), part)
    pic = Image.fromarray(np.clip(pic, 0, 255).astype('u1'))
    total = sum(r[2] - 7 for r in rects) + 7
    word = Image.new('RGBA', (total, 104))
    at = 0
    for i, (x, y, lw, lh) in enumerate(rects):
        word.alpha_composite(pic.crop((x, y, x + lw, y + lh)), (at, 3 + i % 2 * 5))
        at += lw - 7
    word = word.resize((250, round(104 * 250 / total)), Image.LANCZOS)
    out = Image.fromarray(np.clip(im, 0, 255).astype('u1'))
    out.alpha_composite(word, (3, 6))
    im = np.array(out).astype(float)
    for (x, _, lw, _), col, px in zip(rects, (YELLOW, RED, BLUE, GREEN) * 2, np.linspace(20, 236, 8)):
        for yy in range(6 + word.height - 6, 128):
            at = int(px) + q.integers(0, 2)
            if im[yy, at, 3] == 0 and q.random() < .5:                                            # a thread of grains from each letter
                im[yy, at, :3], im[yy, at, 3] = col, 255
    Image.fromarray(np.clip(im, 0, 255).astype('u1')).save(META + 'banner.png')


if __name__ == '__main__':
    icon()
    banner()
