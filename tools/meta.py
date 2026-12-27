"""The HOME Menu's pictures: meta/icon.png (48 x 48) and meta/banner.png (256 x 128). Run after tools/art.py, whose letters it uses."""
import os
import re

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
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


def block(im, x, y, s, c, gone=0.0):
    """One block of a piece, the last share of it already loose."""
    c = np.array(c, float)
    b = np.ones((s, s, 1)) * c
    b[0], b[:, 0] = c * .45 + 140, c * .45 + 140
    b[-1], b[:, -1] = c * .66, c * .66
    m = s // 2 - 1
    b[m:m + 2, 2:s - 2] = c * .35 + 165
    keep = np.arange(s)[:, None] + q.integers(-1, 2, (s, s)) < s * (1 - gone)
    im[y:y + s, x:x + s, :3][keep] = b[keep]
    im[y:y + s, x:x + s, 3][keep] = 255


def loose(im, x0, x1, y0, y1, c, n):
    for x, y in zip(q.integers(x0, x1, n), q.integers(y0, y1, n)):
        im[y, x, :3], im[y, x, 3] = np.array(c) * q.choice((.85, 1, 1.05)), 255


def icon():
    n = 48
    im = np.zeros((n, n, 4))
    y, x = np.mgrid[0:n, 0:n]
    im[..., :3] = np.array((22, 104, 124.)) * (1.12 - .5 * y / n)[..., None]                    # the tank's tiles
    im[(x % 8 == 7) | (y % 8 == 7), :3] *= .84
    im[..., 3] = 255
    c = np.arange(44)
    cone = lambda mid, top, k: top + np.abs(c - mid) * k
    lay = [np.minimum(cone(22, 27, .62), 46), np.minimum(cone(12, 34, .5), cone(33, 35, .5)), 39 + 2 * np.sin(c / 7), np.full(44, 44)]
    heap(im, [np.minimum(lay[0], lay[1] - 2)] + lay[1:], (RED, YELLOW, BLUE, GREEN), 2, 46)      # one colour from wall to wall
    for k in range(3):
        block(im, 9 + k * 10, 5, 10, RED)
    block(im, 19, 15, 10, RED, .45)
    loose(im, 17, 31, 21, 28, RED, 26)
    im[:, :2, :3], im[:, 46:, :3] = (236, 246, 240), (236, 246, 240)                            # the walls it has to join
    im[:, 1, :3], im[:, 46, :3] = (150, 186, 184), (150, 186, 184)
    Image.fromarray(np.clip(im, 0, 255).astype('u1')).convert('RGB').save(META + 'icon.png')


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
