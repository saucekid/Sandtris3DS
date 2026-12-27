"""The art direction preview: both screens at the 3DS's real size, from captured boards and our own Mii parts.

Usage: preview.py outdir      (run tools/capture.cmd and tools/parts.py first)
Writes art-direction.png (everything on one sheet), screen-*.png and drain.mp4. Still a mockup: the game draws its own.
"""
import math
import os
import subprocess
import sys

import functools
import hashlib
from multiprocessing import Pool

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import font
import props
import miiview
from room import Room, cloud

HERE = os.path.dirname(os.path.abspath(__file__))
CAP = HERE + '/../build/cap/'
W, H, RIM, CELL = 120, 264, 48, 12
SAND = {1: (255, 75, 58), 2: (255, 198, 31), 3: (61, 109, 255), 4: (60, 214, 90)}
SHADES = (.84, .94, 1.0, 1.1)
INK, WHITE, ROPE, SOFT = (6, 38, 52), (250, 252, 240), (226, 48, 44), (188, 236, 228)
rng = np.random.default_rng(7)


def canvas(w, h, c=(0, 0, 0)):
    return np.zeros((h, w, 3)) + np.array(c, float)


def paste(im, a, x, y, k=1.0):
    """a: RGBA 0..1"""
    x, y = int(round(x)), int(round(y))
    x0, y0, x1, y1 = max(0, x), max(0, y), min(im.shape[1], x + a.shape[1]), min(im.shape[0], y + a.shape[0])
    if x0 >= x1 or y0 >= y1:
        return
    s = a[y0 - y:y1 - y, x0 - x:x1 - x]
    al = s[..., 3:] * k
    im[y0:y1, x0:x1] = im[y0:y1, x0:x1] * (1 - al) + s[..., :3] * 255 * al


def shapes(im, draw, ss=4):
    """draw(d, s) paints with PIL at s times the size; the result is laid over im."""
    h, w = im.shape[:2]
    l = Image.new('RGBA', (w * ss, h * ss), (0, 0, 0, 0))
    draw(ImageDraw.Draw(l), ss)
    a = np.asarray(l, float) / 255
    a = a.reshape(h, ss, w, ss, 4)
    al = a[..., 3:].mean((1, 3))
    paste(im, np.concatenate([(a[..., :3] * a[..., 3:]).mean((1, 3)) / np.maximum(al, 1e-6), al], -1), 0, 0)


def wobble(t, seed, amount=1.0, worn=-.4):
    """Makes lettering look brushed on through a stencil, years ago: edges drift, a fleck or two is missing."""
    h, w = t.shape
    t = np.pad(t, 3)
    y, x = np.mgrid[0:h + 6, 0:w + 6].astype(float)
    dx = amount * (cloud(y / 11, x / 23, seed) * 1.5)
    dy = amount * (cloud(x / 15, y / 19, seed + 1) * 1.7)
    X, Y = np.clip(x + dx, 0, w + 4.99), np.clip(y + dy, 0, h + 4.99)
    i, j = X.astype(int), Y.astype(int)
    f, g = X - i, Y - j
    o = (t[j, i] * (1 - f) + t[j, i + 1] * f) * (1 - g) + (t[j + 1, i] * (1 - f) + t[j + 1, i + 1] * f) * g
    flake = cloud(x / 5, y / 5, seed + 2) + .55 * cloud(x / 1.7, y / 1.7, seed + 3)
    return o * (1 - np.clip((flake - (.86 - .36 * worn)) * 6, 0, .85))[...]


def say(im, s, x, y, px, c=WHITE, stencil=None, anchor=0.0, shadow=None, weight=None, track=.12, hand=None):
    stencil = px >= 18 if stencil is None else stencil
    t = font.text(s, px, stencil, weight or (.2 if stencil else .17), track)
    x = x - t.shape[1] * anchor
    if hand is not None:
        t = wobble(t, hand, max(.6, px / 34))
        x, y = x - 3, y - 3
    if shadow:
        paste(im, np.dstack([np.zeros(t.shape + (3,)) + np.array(shadow) / 255, t]), x, y + max(1, px // 14))
    paste(im, np.dstack([np.zeros(t.shape + (3,)) + np.array(c) / 255, t]), x, y)
    return t.shape[1]


def baked(name, make):
    """Rooms take seconds to trace, so they are kept until room.py or their description changes."""
    key = hashlib.md5((open(HERE + '/room.py').read() + name + repr(make.__code__.co_code) + repr(make.__code__.co_consts)).encode()).hexdigest()[:12]
    path = CAP + 'bg-' + key + '.npy'
    if not os.path.exists(path):
        np.save(path[:-4] + '.%d.npy' % os.getpid(), make().astype('f4'))
        os.replace(path[:-4] + '.%d.npy' % os.getpid(), path)
    return np.load(path).astype(float)


def blur(a, r):
    return np.asarray(Image.fromarray((np.clip(a, 0, 1) * 255).astype('u1')).filter(ImageFilter.GaussianBlur(r)), float) / 255


def shadow(im, mask, dx, dy, r, k=.5):
    """What a mask (the size of im, 0..1) throws on whatever is behind it."""
    m = np.zeros_like(mask)
    h, w = m.shape
    m[max(0, dy):, max(0, dx):] = mask[:h - max(0, dy), :w - max(0, dx)]
    im *= 1 - blur(m, r)[..., None] * k * np.array((1, .92, .84))


def box(im, x, y, w, h):
    m = np.zeros(im.shape[:2])
    m[max(0, int(y)):int(y + h), max(0, int(x)):int(x + w)] = 1
    return m


NOWIN = (90, 91, 1)
TANKROPE = None                                              # two colours for the ropes beside a tank, when they are not the red ones


def rope(im, x0, y0, x1, y1, r=4, step=9, phase=0, drop=(4, 5), quiet=False):
    """A lane rope: ribbed floats on a cable, red and white in threes, round in the light."""
    L = math.hypot(x1 - x0, y1 - y0)
    n = int(L / step)
    flat = abs(x1 - x0) > abs(y1 - y0)
    m = np.zeros(im.shape[:2])
    lay = np.zeros(im.shape[:2] + (4,))
    yy, xx = np.mgrid[0:im.shape[0], 0:im.shape[1]] + .5
    along = (xx - x0) if flat else (yy - y0)
    side = (yy - y0) if flat else (xx - x0)
    rr = np.random.default_rng(int(abs(x0 * 7 + y0 * 13)) + 5)
    sag = 1.6 * np.sin(np.clip(along / L, 0, 1) * math.pi * 2 + y0) if not quiet else 0
    side = side - sag
    q = along / step
    i, fr = np.floor(q), q - np.floor(q)
    inside = (q >= 0) & (q < n)
    ii = np.clip(i.astype(int), 0, n - 1)
    lost = (rr.random(n) < .02)[ii]                          # floats have come off, slid along, gone yellow
    fr = fr + (rr.uniform(-.09, .09, n))[ii]
    side = side + (rr.uniform(-.7, .7, n))[ii]
    old = (rr.random(n) ** 3)[ii]
    a = np.abs(fr - .5) * step
    round_ = np.where(a > step * .3, r * (1 - ((a - step * .3) / (step * .2)) ** 2 * .45), r)
    on = inside & ~lost & (a < step * .45) & (abs(side) < round_)
    c = np.where((((i + phase) // 3) % 2 == 1)[..., None], np.array(ROPE), np.array(WHITE)) / 255
    c = c * (1 - .12 * old[..., None] * np.array((.3, .55, 1.5)))
    if quiet:                                                # round the tank they step back: the sand comes first
        c = np.where((((i + phase) // 3) % 4 == 1)[..., None], (.60, .20, .22), (.50, .68, .70))
        if TANKROPE:
            c = np.where(((i // 3) % 2 == 1)[..., None], np.array(TANKROPE[0]), np.array(TANKROPE[1])) / 255 * .80
    t = side / r
    light = np.where(t > .5, .62, np.where(t > .05, .84, 1.0)) - .1 * (fr > .72)      # three tones, like everything else here
    spec = (abs(t + .42) < .2) & (abs(fr - .42) < .2)
    lay[..., :3] = np.clip(c * light[..., None] + spec[..., None] * (.22 if quiet else .5), 0, 1)
    lay[..., 3] = on
    cable = inside & (abs(side) < .8) & ~on
    lay[cable] = (.1, .18, .22, 1)
    shadow(im, lay[..., 3], drop[0], drop[1], 2.2, .5)
    paste(im, lay, 0, 0)


# --- sand -------------------------------------------------------------------------------------------------------------

def grains(cells, form=1.0, air=True):
    """cells (h, w) of grain bytes -> RGBA. The heap is lit as a body: bright where it faces the lamp, darker as it gets deep."""
    c = cells & 7
    wet = cells >> 5 & 3
    on = c > 0
    out = np.zeros(cells.shape + (4,))
    for k, rgb in SAND.items():
        out[c == k] = (*np.array(rgb) / 255, 1)
    out[..., :3] *= np.array(SHADES)[cells >> 3 & 3][..., None]
    if form:
        k = np.ones(cells.shape)
        for r, gain in ((2.2, 2.2), (9, 4.2)):
            pad = np.pad(on.astype(float), ((0, 24), (24, 24)), 'edge')
            g = blur(pad, r)
            gy, gx = np.gradient(g)
            l = (gx * .62 + gy * .78)[:-24, 24:-24]
            k += form * np.clip(l * gain, -.24, .26)
        deep = np.zeros(cells.shape)
        run = np.zeros(cells.shape[1])
        for y in range(cells.shape[0]):
            run = np.where(on[y], run + 1, 0)
            deep[y] = run
        k -= form * .24 * (1 - np.exp(-deep / 70))
        warm = np.clip(k - 1, 0, 1)[..., None] * np.array((1.0, .9, .6))
        out[..., :3] = out[..., :3] * np.minimum(k, 1.0)[..., None] ** np.array((.9, 1.0, .8)) + warm * .9
    if air:
        top = np.vstack([np.ones((1, cells.shape[1]), bool), c[:-1] == 0]) & on
        out[top, :3] = out[top, :3] * .7 + np.array((.32, .31, .26))
    soak = (wet > 0) & on
    k = wet[soak][:, None] / 3
    out[soak, :3] *= 1 - .34 * k
    y, x = np.mgrid[0:cells.shape[0], 0:cells.shape[1]]
    left = np.hstack([np.ones((cells.shape[0], 1), bool), c[:, :-1] == 0]) & soak
    out[left, :3] = out[left, :3] * .5 + .45
    gl = soak & (wet >= 2) & ((x * 7 + y * 13 + (x * y) % 5) % 37 == 0)
    out[gl, :3] = out[gl, :3] * .25 + .75                       # water shining between the grains
    return np.clip(out, 0, 1)


def fill(mask, bands, seed=1):
    """Grain bytes for a mask, in wavy layers of colour. bands: colours from the bottom up."""
    r = np.random.default_rng(seed)
    h, w = mask.shape
    y, x = np.mgrid[0:h, 0:w]
    ys = np.where(mask.any(1))[0]
    t = (ys.max() - y) / max(1, ys.max() - ys.min() + 1)
    t = t + .05 * np.sin(x / 17 + seed) + .035 * np.sin(x / 7.3 + seed * 2) + r.normal(0, .008, mask.shape)
    k = np.clip((t * len(bands)).astype(int), 0, len(bands) - 1)
    return np.where(mask, np.array(bands)[k] | r.integers(0, 4, mask.shape) << 3, 0).astype('u1')


def mark(d, s, x, y, c):
    m = (255, 255, 255, 215)
    if c == 1:
        d.rounded_rectangle(((x + 3) * s, (y + 5) * s, (x + 9) * s, (y + 7) * s), s, fill=m)
    elif c == 2:
        d.ellipse(((x + 2.8) * s, (y + 2.8) * s, (x + 9.2) * s, (y + 9.2) * s), outline=m, width=int(1.5 * s))
    elif c == 3:
        d.line(((x + 3.6) * s, (y + 3.6) * s, (x + 8.4) * s, (y + 8.4) * s), fill=m, width=int(1.7 * s))
        d.line(((x + 8.4) * s, (y + 3.6) * s, (x + 3.6) * s, (y + 8.4) * s), fill=m, width=int(1.7 * s))
    elif c == 4:
        d.ellipse(((x + 4) * s, (y + 4) * s, (x + 8) * s, (y + 8) * s), fill=m)


def piece(im, p, x, y, clip=None, ghost=False, small=1.0):
    color, bits = p >> 8 & 255, p >> 16 & 0xffff
    if not color:
        return
    at = [(r, c) for r in range(4) for c in range(4) if bits >> (15 - r * 4 - c) & 1]
    if small != 1.0:                                         # in the hold and next places: centred on x, y
        cx, cy = (min(c for _, c in at) + max(c for _, c in at) + 1) / 2, (min(r for r, _ in at) + max(r for r, _ in at) + 1) / 2
        tmp = np.zeros((60, 60, 4))
        t3 = canvas(60, 60, (0, 0, 0))
        piece(t3, p, 30 - cx * 12, 30 - cy * 12)
        for r, c in at:
            tmp[int(30 + (r - cy) * 12):int(42 + (r - cy) * 12), int(30 + (c - cx) * 12):int(42 + (c - cx) * 12), 3] = 1
        tmp[..., :3] = t3 / 255
        k = int(60 * small)
        a = np.asarray(Image.fromarray((tmp * 255).astype('u1')).resize((k, k), Image.LANCZOS), float) / 255
        paste(im, a, x - k / 2, y - k / 2)
        return
    if ghost:
        def g(d, s):
            g0 = tuple(int(v * .55 + 255 * .45) for v in SAND[color])
            for r, c in at:
                X, Y = x + c * 12, y + r * 12
                d.rectangle((X * s, Y * s, (X + 12) * s, (Y + 12) * s), fill=SAND[color] + (46,))
                for dr, dc, seg in ((-1, 0, (0, 0, 12, 0)), (1, 0, (0, 11, 12, 11)), (0, -1, (0, 0, 0, 12)), (0, 1, (11, 0, 11, 12))):
                    if (r + dr, c + dc) not in at:
                        d.rectangle(((X + seg[0]) * s, (Y + seg[1]) * s, (X + max(seg[2], seg[0] + 1)) * s, (Y + max(seg[3], seg[1] + 1)) * s), fill=g0 + (255,))
        shapes(im, g)
        return
    r0 = np.random.default_rng(color)
    for r, c in at:                                          # packed sand, pressed in a mould
        b = np.zeros((12, 12)) + (color | 2 << 3)
        b = (b.astype(int) & ~24) | r0.integers(1, 3, (12, 12)) << 3
        b[0], b[:, 0] = color | 3 << 3, color | 3 << 3
        b[-1], b[:, -1] = color, color
        a = grains(b.astype('u1'))
        a[..., :3] = np.array(SAND[color]) / 255 * np.array(SHADES)[b >> 3 & 3][..., None]
        a[:2, :, :3] = a[:2, :, :3] * .72 + .28
        a[:, 0, :3] = a[:, 0, :3] * .8 + .2
        a[-2:, :, :3] *= .74
        a[:, -1, :3] *= .8
        yy = y + r * 12
        if clip and yy < clip:
            a[:max(0, int(clip - yy)), :, 3] = 0
        paste(im, np.clip(a, 0, 1), x + c * 12, yy)
    shapes(im, lambda d, s: [mark(d, s, x + c * 12, y + r * 12, color) for r, c in at if not clip or y + r * 12 >= clip])


def load(name):
    raw = open(CAP + name, 'rb').read()
    at, out = 0, []
    keys = 'live piece px py ghost held n0 n1 n2 score level clears chain clearT clearColor gone npours pc px2 amount wait grains _a _b'.split()
    while at < len(raw):
        f = dict(zip(keys, np.frombuffer(raw, '<i4', 24, at).tolist()))
        at += 96
        f['g'] = np.frombuffer(raw, 'u1', W * H, at).reshape(H, W)
        at += W * H
        f['went'] = np.frombuffer(raw, '<u2', f['gone'], at)
        at += f['gone'] * 2
        out.append(f)
    return out


def well():
    """Inside of the tank: a tiled shaft that runs back into the wall."""
    r = Room(-1.5, 1.5, 5.4, 1.5, 'night', .3, 5, NOWIN, ((0, 5.9, .3, .01),), floor=(.10, .42, .50), wall=(.13, .50, .58), gloss=.5, ao=.6, wear=.12)
    r.hour = dict(r.hour, amb=(.56, .66, .74), lamp=.5)
    return r.render(W, 216, (0, 2.7, -6), 240, cx=60, cy=108)


HOUR = lambda level: 'day' if level < 4 else 'evening' if level < 8 else 'night'
TINT = {'day': (1.0, 1.0, 1.0), 'evening': (1.0, .93, .84), 'night': (.86, .94, 1.0)}


def tank(im, f, x, y, hour='day', rng_=None):
    shadow(im, box(im, x - 9, y - 4, W + 18, 222), 7, 9, 7, .55)
    im[max(0, y - 4):y + 218, x - 3:x + W + 3] = np.array((196, 216, 214.)) * TINT[hour]      # steel lip
    im[max(0, y - 4):y + 218, x + W + 1:x + W + 3] *= .62
    im[max(0, y - 4):y - 2, x - 3:x + W + 3] = 250
    back = baked('well', well)
    g = f['g'][RIM:]
    m = np.zeros((216, W))
    m[(g & 7) > 0] = 1
    if f['live']:
        for r in range(4):
            for c in range(4):
                if f['piece'] >> (31 - r * 4 - c) & 1:
                    yy = f['py'] - RIM + r * 12
                    m[max(0, yy):max(0, yy + 12), f['px'] + c * 12:f['px'] + c * 12 + 12] = 1
    shadow(back, m, 6, 7, 4, .6)
    back *= np.clip(np.arange(216) / 14 + .45, 0, 1)[:, None, None]           # the lip's own shadow
    im[y:y + 216, x:x + W] = back
    flash = (g & 128) > 0
    a = grains(g & 127, .8)
    if f['clearT'] and flash.any():                          # the light runs along the bridge from the left wall
        col = np.arange(W)[None, :]
        front = f['clearT'] / 12 * (W + 30)
        lit = flash & (col < front)
        k = np.clip(1 - (front - col) / 150, .35, 1) * np.ones((216, 1))
        a[lit, :3] = a[lit, :3] * (1 - k[lit][:, None]) + k[lit][:, None]
    if f['live']:
        piece(im, f['piece'], x + f['px'], y + f['ghost'] - RIM, ghost=True)
    paste(im, a, x, y)
    if f['live']:
        piece(im, f['piece'], x + f['px'], y + f['py'] - RIM, clip=y)
    yy, xx = np.mgrid[0:216, 0:W]                            # the glass: a window's reflection, cut by its frame
    s = xx + yy * .5
    im[y:y + 216, x:x + W][((s > 22) & (s < 40) | (s > 43) & (s < 47)) & (yy < 120)] += 15
    im[y:y + 216, x:x + 1] += 40
    rope(im, x - 6, y - 7, x - 6, y + 218, 4.5, 9, quiet=True)
    rope(im, x + W + 6, y - 7, x + W + 6, y + 218, 4.5, 9, quiet=True)


def grate(im, x, y, w):
    yy, xx = np.mgrid[0:12, 0:w]
    a = np.zeros((12, w, 3)) + (9, 26, 34)
    bar = (xx - 2) % 6 >= 3
    a[bar] = (176, 200, 202)
    a[(xx - 2) % 6 == 3] = (236, 246, 244)
    a[(xx - 2) % 6 == 5] = (104, 134, 142)
    a[:2] = (240, 248, 244)
    a[2] = (120, 150, 156)
    h = min(12, im.shape[0] - y)
    im[y:y + h, x:x + w] = a[:h]


NAVY = (8, 46, 74)


def enamel(im, x, y, w, h, band=None):
    """A white enamelled plate on the wall, like the boards in the hall; band: a strip of colour along its top."""
    shadow(im, box(im, x, y, w, h), 2, 3, 2, .5)
    a = np.zeros((h, w, 3)) + (232, 243, 238)
    a[-2:] = (170, 192, 190)
    a[:, -1] = (196, 214, 210)
    a[0] = 252
    if band:
        a[1:12, 1:-1] = band
        a[12, 1:-1] = np.array(band) * .7
    for px in (2, w - 4):
        for py in ((h - 6,) if band else (2, h - 6)):
            a[py:py + 2, px:px + 2] = (120, 146, 150)
            a[py, px] = (214, 228, 228)
    for cx in (0, w - 1):
        a[[0, -1], cx] = im[[y, y + h - 1], x + cx]
    im[y:y + h, x:x + w] = a


def niche(im, x, y, w, h, label, shelf=0):
    """An opening in the tiles: thick walls, dark at the back, a tag over it. shelf: what is above it is lit."""
    yy, xx = np.mgrid[0:h, 0:w]
    a = np.array((14, 74, 92.)) * (.50 + .4 * yy / h)[..., None]
    a[(yy % 12 == 6) | (xx % 12 == 0)] *= .86
    if shelf:
        up = yy < shelf
        a[up] = (a * (1.55 - .5 * abs(xx - w / 2) / (w / 2) + .25 * yy / shelf)[..., None])[up]
    a[:4] = np.array((6, 34, 44.)) + np.arange(4)[:, None, None] * 5          # the upper wall is in its own shade
    a[:, :3] = (9, 48, 60)
    a[-4:] = (112, 178, 174)                                                 # the sill catches the light
    a[-4] = (150, 208, 200)
    a[:, -3:] = (58, 124, 126)
    if shelf:
        a[shelf:shelf + 3, 3:-3] = (150, 208, 200)
        a[shelf + 2, 3:-3] = (44, 104, 110)
        a[shelf + 3:shelf + 6, 3:-3] *= .6
    im[y - 1:y + h + 1, x - 1:x + w + 1] = (30, 92, 98)
    im[y:y + h, x:x + w] = a
    t = font.text(label, 8, False, .17, .12)
    tw = t.shape[1] + 10
    tx = int(x + w / 2 - tw / 2)
    enamel_tag(im, tx, y - 8, tw)
    say(im, label, x + w / 2, y - 6, 8, NAVY, False, .5)


def enamel_tag(im, x, y, w):
    shadow(im, box(im, x, y, w, 12), 1, 2, 1, .45)
    im[y:y + 12, x:x + w] = (236, 246, 241)
    im[y + 10:y + 12, x:x + w] = (168, 192, 190)


def wall_day():
    return _wall('day')


def wall_evening():
    return _wall('evening')


def wall_night():
    return _wall('night')


def _wall(hour):
    r = Room(-5.2, 5.2, 6.4, 6, hour, .5, 4, (2.2, 5.2, 2.0), [(x, .95, 6, .22) for x in (-4.4, 4.4)], wall=(.32, .70, .70))
    return r.render(400, 240, (0, 3.1, -1.5), 300, cy=122)


WALLS = {'day': wall_day, 'evening': wall_evening, 'night': wall_night}


def number(n):
    return f'{n:,}'


def solo_top(f, hour=None, bare=False, wall=None):
    hour = hour or HOUR(f['level'])
    im = baked('wall' + hour, WALLS[hour]) if wall is None else wall
    if not bare:
        flags(im, sway=f['score'])
    niche(im, 50, 30, 72, 42, 'HOLD')
    piece(im, f['held'], 86, 50, small=.76)
    niche(im, 278, 30, 72, 114, 'NEXT', 40)
    for i, k in enumerate(('n0', 'n1', 'n2')):
        piece(im, f[k], 314, 50 + i * 37, small=.78 if i == 0 else .58)
    enamel(im, 48, 84, 76, 42)
    say(im, 'SCORE', 54, 89, 8, (74, 112, 128), False)
    enamel(im, 48, 134, 76, 42, (30, 96, 150))
    if not bare:
        say(im, number(f['score']), 118, 105, 14, NAVY, False, 1, weight=.19)
    if not bare:
        say(im, 'DEPTH', 86, 136, 8, WHITE, False, .5)
        say(im, '%d' % f['level'], 86, 150, 22, NAVY, True, .5)
    enamel(im, 276, 154, 76, 36)
    say(im, 'DRAINED', 282, 159, 8, (74, 112, 128), False)
    if not bare:
        say(im, number(f['grains']), 346, 171, 14, NAVY, False, 1, weight=.19)
    ledge(im, 60, 69, 24, 2, 3, 4)
    ledge(im, 284, 141, 15, 4, 6, 3)
    tank(im, f, 140, 12, hour)
    grate(im, 135, 228, 130)
    return im


def pump_room():
    r = Room(-3.7, 3.7, 5.6, 6, 'night', .5, 2, NOWIN, ((-3.0, 3.9, 6, .01), (3.1, 3.9, 6, .01)), floor=(.24, .58, .62), wall=(.24, .60, .64), gloss=.7, ao=.45, wear=.3)
    r.hour = dict(r.hour, amb=(.80, .88, .92), lamp=.2)
    return r.render(320, 240, (0, 2.9, -1.7), 320, cy=100)


def drop(im, a, x, y, dx=5, dy=5, k=.28):
    """A prop and its hard shadow."""
    sh = np.zeros_like(a)
    sh[..., :3], sh[..., 3] = np.array((4, 40, 56)) / 255, a[..., 3]
    paste(im, sh, x + dx, y + dy, k)
    paste(im, a, x, y)


def pipe(im, x, r, y1=222, collars=(38, 126)):
    drop(im, props.pipe(r, y1, collars), x - r - 4, 0)


def ledge(im, x, y, w, c, seed=1, h=4):
    """A little sand that settled on something."""
    g = np.random.default_rng(seed)
    cells = np.zeros((h + 2, w), 'u1')
    for i in range(w):
        k = h * (1 - (abs(i - w * .45) / (w * .5)) ** 1.5) * g.uniform(.75, 1.1)
        if k > .5:
            cells[max(0, h + 2 - int(round(k))):, i] = c | g.integers(0, 4) << 3
    paste(im, grains(cells, .3), x, y - h - 2)


def pump_back(w=320, h=240, bare=False):
    im = baked('pump', pump_room)
    if not bare:
        pipe(im, 27, 9)
        pipe(im, 51, 5, 222, (50,))
        ledge(im, 16, 38, 22, 2, 1)
        drop(im, props.wheel(0), 40, 92, 3, 3)
    yy, xx = np.mgrid[0:h, 0:w]                              # daylight falling through the grate
    t = np.clip(yy / 205, 0, 1)
    half = 62 + 22 * t
    k = np.clip((half - abs(xx - 160)) / (4 + 26 * t), 0, 1) * (1 - .62 * t) * (yy < 214)
    k = np.round(k * 4) / 4
    im += k[..., None] * np.array((26, 28, 20))
    e = ((xx - 160) / 118) ** 2 + ((yy - 210) / 17) ** 2
    im += np.clip(1 - e, 0, 1)[..., None] ** .7 * np.array((18, 19, 12))
    grate(im, 95, -4 + 4, 130)
    return np.clip(im, 0, 255)


def block(im, x, y, n, w=58, h=46):
    """A starting block with its number, standing on the floor."""
    shirt = [v * 255 for v in miiview.SHIRT[miiview.CAST['you']['shirt']]]
    drop(im, props.block(w, h, None if n else shirt), x - w // 2 - 1, y - 8, 4, 0, .25)
    if n:
        say(im, n, x - 3, y + 14, 25, INK, True, .5)


class Heap:
    """The sand that has come down: columns that topple, and grains still in the air."""
    def __init__(self, floor=226, seed=3, start=()):
        self.g = np.zeros((240, 320), 'u1')
        self.h = np.zeros(320, int) + floor
        self.p = np.zeros((0, 5))
        self.r = np.random.default_rng(seed)
        for color, x, spread, n in start:
            for v in self.r.normal(x, spread, n):
                self.land(int(np.clip(v, 1, 318)), color)

    def land(self, x, c):
        for _ in range(60):
            o = [q for q in (x - 1, x + 1) if 0 < q < 319 and self.h[q] - self.h[x] > 1]
            if not o:
                break
            x = o[self.r.integers(len(o))]
        if self.h[x] > 40:
            self.h[x] -= 1
            self.g[self.h[x], x] = c | self.r.integers(0, 4) << 3

    def step(self):
        p = self.p
        p[:, 3] += .22
        p[:, :2] += p[:, 2:4]
        ix = np.clip(p[:, 0], 1, 318).astype(int)
        hit = p[:, 1] >= self.h[ix] - 1
        for x, c in zip(ix[hit], p[hit, 4]):
            self.land(x, int(c))
        self.p = p[~hit]

    def draw(self, im):
        show = np.where(((self.g > 0).sum(0) > 2)[None], self.g, 0)
        m = (show > 0).astype(float)
        shadow(im, m, 9, 5, 5, .5)
        paste(im, grains(show, 1.25), 0, 0)
        dots(im, self.p)


def dots(im, p):
    h, w = im.shape[:2]
    for k in range(2):                                        # each falls as a short streak
        x, y = p[:, 0].astype(int), (p[:, 1] - k * np.sign(p[:, 3])).astype(int)
        on = (x >= 0) & (x < w) & (y >= 0) & (y < h)
        c = np.array([SAND[int(v)] for v in p[on, 4]]).reshape(-1, 3)
        im[y[on], x[on]] = c * (1.08 if k == 0 else .85)


P = miiview.Parts(HERE + '/../romfs/parts.dat')
_mii = {}


def mii(who, pose, size):
    if (who, pose, size) not in _mii:
        m = miiview.CAST[who]
        if pose == 'cheer':
            m = {**m, 'mouth': 3, 'eye': 61 if who == 'you' else m['eye']}
        if pose == 'brace':
            m = {**m, 'mouth': 14}
        _mii[who, pose, size] = miiview.draw(P, m, pose, size)
    return _mii[who, pose, size]


def stand(im, who, pose, x, y, size, flip=False, ground=None):
    a = mii(who, pose, size)
    if flip:
        a = a[:, ::-1]
    X, Y = int(x - a.shape[1] / 2), int(y - size * .985)
    m = np.zeros(im.shape[:2])
    t = np.dstack([np.ones(a.shape[:2] + (3,)), a[..., 3]])
    tmp = np.zeros(im.shape)
    paste(tmp, t, X, Y)
    shadow(im, tmp[..., 0] / 255, 10, 5, 5, .4)
    if ground:
        yy, xx = np.mgrid[0:im.shape[0], 0:im.shape[1]]
        im *= 1 - np.clip(1.2 - (((xx - x - 4) / (size * .2)) ** 2 + ((yy - ground) / 5) ** 2), 0, 1)[..., None] * .5
    paste(im, a, X, Y)


def gauge(im, x, y, part, needle=True):
    drop(im, props.clock(), x - 27, y - 27)
    if needle:
        t = math.radians(360 * part - 90)
        yy, xx = np.mgrid[0:im.shape[0], 0:im.shape[1]]
        a, o = (xx - x) * math.cos(t) + (yy - y) * math.sin(t), abs((yy - y) * math.cos(t) - (xx - x) * math.sin(t))
        im[(a > -5) & (a < 18) & (o < 1.4) | (np.hypot(xx - x, yy - y) < 3.4)] = INK


def solo_bottom(f, heap, pose, dy=0, bare=False):
    im = pump_back(bare=bare)
    if not bare:
        gauge(im, 274, 50, f['grains'] % 3600 / 3600)
        ledge(im, 262, 23, 24, 4, 5, 3)
    if not bare:
        say(im, 'NEXT DEPTH', 274, 84, 8, WHITE, False, .5, shadow=INK)
        block(im, 72, 168, '')
    if not bare:
        stand(im, 'you', pose, 72, 167 - dy, 112)
        heap.draw(im)
    return im


# --- the screens -------------------------------------------------------------------------------------------------------

def hall():
    r = Room(-6, 6, 6, 17, 'day', .5, 1, (3.5, 5.5, 2.6), [(x, 1.5, 17, .26) for x in (-4, 0, 4)] + [(6, 1.5, z, .28) for z in (5, 9, 13)], water=2.6, lanes=((-4, .16), (0, .16), (4, .16)), floor=(.44, .86, .80), wall=(.46, .88, .83), gloss=1.2)
    r.hour = dict(r.hour, amb=tuple(v * 1.15 for v in r.hour['amb']), sun=(.34, .30, .2))
    return r.render(400, 240, (0, 2.5, 0), 250, cy=128)


def rope3d(im, x, y=.5, z0=2.2, z1=16.8, step=.42):
    """A lane rope running away from us, far floats first."""
    n = int((z1 - z0) / step)
    d_ = []
    for i in reversed(range(n)):
        z = z0 + i * step
        k = 250 / z
        d_.append((200 + x * k, 128 - (y - 2.5) * k, 128 + 2.5 * k, .13 * k, i))

    def sh(dr, s):
        for X, Y, G, r, i in d_:
            dr.ellipse(((X + r * 2 - r * 1.3) * s, (G - r * .35) * s, (X + r * 2 + r * 1.3) * s, (G + r * .35) * s), fill=(4, 40, 52, 110))

    def fl(dr, s):
        for X, Y, G, r, i in d_:
            c = ROPE if i // 3 % 2 else WHITE
            for o, k in ((0, .58), (.28, .82), (.5, 1.0)):
                q = r * (1 - o * .55)
                dr.ellipse(((X - q - o * r * .3) * s, (Y - q - o * r * .35) * s, (X + q - o * r * .3) * s, (Y + q - o * r * .35) * s), fill=tuple(int(v * k) for v in c) + (255,))
    shapes(im, sh)
    shapes(im, fl)


def title():
    top = baked('hall', hall)
    for x in (-2, 2, -4.9, 4.9):
        rope3d(top, x)
    flags(top, 0, 2, size=1.5)
    # each letter was hung by hand, and one cable has let go
    ox, oy, H_ = 0, 0, 240
    tilt = [-3, 2.5, -1.5, 3.5, -13, 2, 5, -4]
    lift = [2, -4, 3, -2, 7, 0, 5, -3]
    gl_s = [font.glyph(c, 88, True, .245) for c in 'SANDTRIS']
    gl_p = [font.glyph(c, 88, False, .245) for c in 'SANDTRIS']
    gap = 11
    k = 356 / (sum(g.shape[1] for g in gl_s) + gap * 7)
    masks, plains, hooks = [], [], []
    X = 22.0
    for i, (a_, b_) in enumerate(zip(gl_s, gl_p)):
        w_ = a_.shape[1] * k
        cx_, cy_ = X + w_ / 2, 88 + lift[i]
        both = []
        for t in (a_, b_):
            L_ = Image.new('L', (1600, 960))
            g_ = Image.fromarray((t * 255).astype('u1')).resize((int(w_ * 4), int(88 * k * 4)), Image.LANCZOS)
            L_.paste(g_, (int(cx_ * 4 - g_.width / 2), int(cy_ * 4 - g_.height / 2)))
            both.append(np.asarray(L_.rotate(tilt[i], Image.BICUBIC, center=(cx_ * 4, (cy_ - 40) * 4)).resize((400, 240), Image.BOX), float) / 255)
        masks.append(both[0]); plains.append(both[1])
        hooks.append((cx_, w_, tilt[i]))
        X += w_ + gap * k
    word, solid = np.max(masks, 0), np.max(plains, 0)

    def grow(a, r):
        out = np.zeros_like(a)
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if dx * dx + dy * dy <= r * r + 1:
                    out = np.maximum(out, np.roll(np.roll(a, dy, 0), dx, 1))
        return out
    rim, lip = grow(solid, 5), grow(solid, 2)
    # it hangs from the roof on cables
    def cables(d, s_):
        for i, (cx_, w_, t) in enumerate(hooks):
            for side in ((-1, 1) if w_ > 24 else (0,)):
                x_ = cx_ + side * min(w_ * .3, 13)
                col = np.where(solid[:, int(np.clip(x_, 0, 399))] > .5)[0]
                y_ = (col[0] if len(col) else 50) - 2
                if i == 4 and side == 1:                       # this one
                    pts = [(x_ + 3 + 5 * math.sin(q / 5) * q / 30, q) for q in range(0, 31, 2)]
                    for o, c in ((1, (8, 40, 52, 160)), (0, (226, 240, 236, 255))):
                        d.line([((a + o) * s_, b * s_) for a, b in pts], fill=c, width=int(1.1 * s_))
                    continue
                for o, c in ((1.1, (8, 40, 52, 170)), (0, (226, 240, 236, 255))):
                    d.line(((x_ + side * 2 + o) * s_, 0, (x_ + o) * s_, y_ * s_), fill=c, width=int(1.1 * s_))
    shapes(top, cables)
    shadow(top, rim, 12, 20, 9, .5)
    for i in range(11, 0, -1):                                 # thickness, seen from below left
        r = np.roll(np.roll(rim, i, 0), i // 3, 1)[..., None]
        c = np.array((10, 58, 78.)) * (1.5 - i * .075)
        top[:] = top * (1 - r) + c * r
    yy = np.linspace(1.04, .84, 240)[:, None]
    top[:] = top * (1 - rim[..., None]) + (np.array((246, 250, 238.)) * yy)[:, None].reshape(240, 1, 3) * rim[..., None]
    edge = np.clip(rim - np.roll(np.roll(rim, 1, 0), 1, 1), 0, 1)[..., None]
    top[:] = top * (1 - edge) + 255 * edge
    low = np.clip(rim - np.roll(np.roll(rim, -2, 0), -1, 1), 0, 1)[..., None]
    top[:] = top * (1 - low * .38)
    top[:] = top * (1 - lip[..., None]) + np.array((8, 48, 66.)) * lip[..., None]
    chips = cloud(*np.mgrid[0:240, 0:400] / 6.0, 31)           # the sign has been outside
    bare = (rim > .5) & (lip < .5) & (chips > .8)
    top[bare] = np.array((132, 120, 98.)) * (1 + .3 * chips[bare][:, None])
    g = np.zeros((240, 400), 'u1')
    orders = ([3, 4, 2, 1], [1, 2, 4, 3], [4, 3, 1, 2], [2, 1, 3, 4])
    m = word > .5
    leaks = []
    for i, mk in enumerate(masks):
        mm = mk > .5
        ys, xs = np.where(mm)
        level = [.13, .34, .04, .22, .30, .5, .1, .18][i % 8]
        y, x = np.mgrid[0:240, 0:400]                          # sand finds its own level, whatever the letter does
        surf = ys.min() + (ys.max() - ys.min()) * level + 2.5 * np.sin(x / 9 + i) + (x - xs.mean()) * [.1, -.2, .12, .05, -.32, .2, 0, -.15][i]
        g |= fill(mm & (y > surf), orders[i % 4], i + 2)
        low_ = ys > ys.max() - 3
        leaks.append((xs[low_].mean(), ys.max() + 4))
    sub = top
    sub[m] = (16, 84, 104)
    a = grains(g, .7)
    near = blur(1 - m.astype(float), 3)                        # the sand curves away behind the rim
    a[..., :3] *= (1 - .55 * np.clip(near - .12, 0, 1))[..., None]
    paste(top, a, 0, 0)
    in_ = m & ~np.roll(np.roll(m, 3, 0), 3, 1)                  # the rim's shadow inside, then the glass catching the window
    sub[in_] *= .6
    gl = m & np.roll(np.roll(m, 4, 0), 4, 1) & ~np.roll(np.roll(m, 6, 0), 6, 1)
    sub[gl] = sub[gl] * .45 + 255 * .55
    heap = Heap(206, 5, [(3, 150, 60, 3900), (4, 196, 40, 2600), (2, 120, 34, 1900), (1, 170, 26, 1700)])
    drops = []
    for i, (gx, gy) in enumerate(leaks):                       # it runs out at the lowest corner, some more than others
        for _ in range([200, 420, 60, 150, 900, 40, 380, 120][i]):
            y = rng.uniform(gy, 262)
            wide = .8 + (y - gy) / (60 if i == 4 else 120)
            drops.append((gx + rng.normal(0, wide), y, 0, 3, orders[i % 4][0]))
            y2 = rng.uniform(0, 205)
            q = gx - 40 + rng.normal(0, (3.4 if i == 4 else 2.2) + y2 / 90)
            if 4 < q < 316 and y2 < heap.h[int(q)]:
                heap.p = np.vstack([heap.p, [q, y2, 0, 4, orders[i % 4][0]]])
    dots(top, np.array(drops))
    bot = pump_back()
    heap.draw(bot)
    stand(bot, 'you', 'look', 268, 204, 128, ground=203)
    m = np.zeros((240, 320))
    m[212:] = 1
    shadow(bot, m, 0, -4, 4, .5)
    bot[212:] = np.array((8, 48, 66.))
    top_ = (213 + .9 * np.sin(np.arange(320) / 31)).astype(int)
    for x in range(320):
        bot[top_[x]:top_[x] + 2, x] = WHITE
    say(bot, 'PRESS A TO JUMP IN', 160, 221, 12, WHITE, False, .5)
    return top, bot


def lanes_floor():
    r = Room(-6, 6, 6, 6, 'day', .5, 8, (.5, 4.6, 2.4), wall=(.46, .90, .84), gloss=.7, ao=.25, wear=.03)
    r.hour = dict(r.hour, amb=tuple(v * 1.12 for v in r.hour['amb']), sun=(.9, .78, .5), to=(.80, -.40, .42))
    return r.render(320, 240, (0, 3, -1.5), 300, cy=120)


def deck():
    r = Room(-7, 7, 6.5, 13, 'day', .5, 3, (3.2, 5.6, 2.6), [(7, 1.3, z, .28) for z in (6, 10)], water=2.4, lanes=((-1.5, .16), (4.4, .16)), floor=(.44, .86, .80), wall=(.30, .70, .72), gloss=1.2)
    r.hour = dict(r.hour, amb=tuple(v * 1.05 for v in r.hour['amb']), sun=(.34, .30, .2))
    return r.render(400, 240, (0, 2.6, 0), 240, cx=170, cy=118)


def menu():
    names = ['ENDLESS', 'THREE MINUTES', 'VERSUS', 'HOW TO PLAY', 'OPTIONS']
    pick = 2
    bot = baked('lanes', lanes_floor)
    ys = [0, 40, 80, 152, 196, 240]
    for i, name in enumerate(names):
        y0, y1 = ys[i], ys[i + 1]
        mid = (y0 + y1) // 2
        if i == pick:
            y, x = np.mgrid[0:y1 - y0, 0:320]
            r = np.random.default_rng(3)
            edge = 252 + (y / (y1 - y0)) ** 1.6 * 44 + 3 * np.sin(y / 3.1)
            m = (x < edge) | (r.random(x.shape) < np.clip(.42 - (x - edge) / 26, 0, .42) * (x > edge) * (x < 316))
            full = np.zeros((240, 320))
            full[y0:y1] = x < edge
            shadow(bot, full, 8, 5, 4, .5)
            dune = np.sin(x / 11 + np.sin(y / 8) * 1.7) + .5 * np.sin(x / 23 - y / 6)
            sl = np.gradient(dune, axis=1) * .62 + np.gradient(dune, axis=0) * .5
            a = np.zeros(x.shape + (4,))
            a[..., :3] = np.array(SAND[1]) / 255 * np.array(SHADES)[r.integers(0, 4, m.shape)][..., None]
            k = 1 + np.clip(sl * 1.5, -.22, .2) - .2 * np.clip(1 - (edge - x) / 26, 0, 1)
            a[..., :3] = a[..., :3] * np.minimum(k, 1)[..., None] + np.clip(k - 1, 0, 1)[..., None] * np.array((1, .9, .6))
            a[..., 3] = m
            paste(bot, np.clip(a, 0, 1), 0, y0)
            say(bot, name, 18, mid - 18, 36, WHITE, True, shadow=(130, 18, 16), hand=4)
        else:
            for a, b, c, d in ((mid - 2, mid + 2, 232, 300), (mid - 9, mid + 9, 297, 301)):
                bot[a:b, c:d] = bot[a:b, c:d] * (.12, .36, .44)
            say(bot, name, 18 + (i * 7) % 5, mid - 8, 17, INK, False, weight=.21, hand=i + 20)
    for y in ys[1:-1]:
        rope(bot, -4, y, 324, y, 5, 9, drop=(3, 6))
    top = baked('deck', deck)
    k = np.clip(1.0 - np.mgrid[0:240, 0:400][1] / 270, 0, .5)[..., None]
    top[:] = top * (1 - k) + np.array((6, 44, 60.)) * k
    say(top, 'VERSUS', 20, 26, 42, WHITE, True, shadow=INK, hand=9)
    say(top, 'TIP A BUCKET OF WET SAND', 22, 84, 11, WHITE, False, shadow=INK)
    say(top, 'INTO SOMEBODY ELSE\'S TANK.', 22, 99, 11, WHITE, False, shadow=INK)
    for i, n in enumerate(('AGAINST THE COMPUTER', 'WITH A 3DS NEARBY', 'ONLINE')):
        top[130 + i * 17:136 + i * 17, 22:28] = SAND[(1, 2, 4)[i]]
        say(top, n, 34, 128 + i * 17, 10, SOFT, False, shadow=INK)
    say(top, '12 WON, 9 LOST', 22, 206, 13, WHITE, False, shadow=INK)
    for who, pose, x, n in (('you', 'point', 274, '1'), ('rival', 'smug', 354, '2')):
        block(top, x, 182, n, 64, 50)
        stand(top, who, pose, x, 181, 132)
    return top, bot


def bucket(im, x, y, color, tilt=0):
    a = props.bucket(SAND[color], not tilt)
    a = props.turn(a, tilt) if tilt else a
    drop(im, a, x - a.shape[1] // 2, y - a.shape[0] // 2 + 2)


def flags(im, y=1, sway=0.0, x0=0, x1=400, size=1.0):
    """Backstroke flags: swimmers count strokes from here to the wall."""
    n = round((x1 - x0) / (13 * size))
    for i in range(n):
        u = (i + .5) / n
        x, top = x0 + u * (x1 - x0), y + 4 * size * math.sin(u * math.pi * 2 % math.pi)
        c, lean = np.array((SAND[1], WHITE, SAND[3], SAND[2], WHITE, SAND[4])[i % 6], float), math.sin(sway + i * .7) * 2 * size
        for j in range(int(9 * size)):
            half = 4.5 * size * (1 - j / (9 * size))
            a, b = int(round(x - half + lean * j / (9 * size))), int(round(x + half + lean * j / (9 * size)))
            im[int(top) + j, max(0, a):max(0, b)] = c * (.86 if i % 2 else 1)
        im[int(top), max(0, int(x - 7 * size)):int(x + 7 * size)] = (238, 246, 240)


def duel_top(im, f):
    """Both tanks and their readouts, empty."""
    for x, side in ((50, 0), (230, 1)):
        tank(im, f, x, 20, 'evening')
        hx = 21 if side == 0 else 379
        niche(im, hx - 17, 36, 34, 30, 'HOLD')
        niche(im, hx - 17, 86, 34, 80, 'NEXT', 28)
    return im


def versus():
    mine, theirs = load('solo.bin')[20], load('versus.bin')[0]
    top = baked('wallevening', WALLS['evening'])
    for f, x, side in ((mine, 50, 0), (theirs, 230, 1)):
        tank(top, f, x, 20, 'evening')
        hx = 21 if side == 0 else 379
        plate(top, hx - 16, 36, 32, 30, 'HOLD')
        piece(top, f['held'], hx, 51, small=.5)
        plate(top, hx - 16, 86, 32, 78, 'NEXT')
        for i, k in enumerate(('n0', 'n1', 'n2')):
            piece(top, f[k], hx, 100 + i * 25, small=.48)
    say(top, 'YOU', 110, 3, 10, WHITE, False, .5, shadow=INK)
    say(top, 'RIVAL', 258, 3, 10, WHITE, False, .5, shadow=INK)
    bucket(top, 200, 72, 1)
    say(top, 'READY', 200, 92, 8, SOFT, False, .5, shadow=INK)
    say(top, '2-1', 200, 122, 19, WHITE, True, .5, shadow=INK)
    say(top, 'WON', 200, 146, 8, SOFT, False, .5, shadow=INK)
    top[0:16, 314] = (226, 240, 236)
    bucket(top, 314, 29, 1)
    bot = pump_back()
    heap = Heap(236, 9, [(1, 128, 26, 1700), (4, 118, 40, 1600), (3, 214, 40, 1700), (2, 206, 20, 900)])
    for _ in range(900):
        y = rng.uniform(4, 225)
        x = 122 + rng.normal(0, 4 + y / 34)
        if y < heap.h[int(x)]:
            heap.p = np.vstack([heap.p, [x, y, 0, 3, 1]])
    for who, pose, x, n, fl in (('you', 'cheer', 64, '1', False), ('rival', 'brace', 262, '2', True)):
        block(bot, x, 172, n)
        stand(bot, who, pose, x, 171, 118, fl)
    heap.draw(bot)
    arc = [(176 + t * 82, 74 - 84 * t + 72 * t * t + rng.normal(0, 2.8), 0, 2, 1) for t in rng.random(700)]
    dots(bot, np.array(arc))
    bucket(bot, 160, 92, 1, -34)
    return top, bot


def play(frames, count=None, start=0, every=1):
    """Runs the captured frames and lets what is cleared fall from one screen to the other."""
    heap = Heap(226, 3, [(3, 160, 46, 2600), (4, 190, 30, 1300), (1, 140, 26, 900)])
    air = np.zeros((0, 5))
    since = 0
    GAP = 34                                                  # the hinge between the screens, in pixels
    for i, f in enumerate(frames):
        for c in f['went']:
            y, x = divmod(int(c), W)
            if y >= RIM and rng.random() < .8:
                air = np.vstack([air, [140 + x, 12 + y - RIM, rng.normal(0, .35), rng.uniform(.4, 2), f['clearColor']]])
        air[:, 3] += .22
        air[:, :2] += air[:, 2:4]
        air[:, 0] = np.clip(air[:, 0], 141, 258)
        out = air[:, 1] > 240 + GAP
        if out.any():
            q = air[out].copy()
            q[:, 0] -= 40
            q[:, 1] = rng.uniform(4, 12, len(q))
            q[:, 0] = np.clip((q[:, 0] - 95) // 6 * 6 + 97 + rng.uniform(0, 3, len(q)), 97, 222)
            q[:, 2] = rng.normal(0, .5, len(q)) + (160 - q[:, 0]) * .006
            q[:, 3] = rng.gamma(2.2, .75, len(q))
            heap.p = np.vstack([heap.p, q])
        air = air[~out]
        heap.step()
        since = since + 1 if (f['clearT'] or len(heap.p)) else 0
        yield i, f, air, heap, since


def solo(at):
    for i, f, air, heap, since in play(load('solo.bin')):
        if i == at:
            top = solo_top(f)
            dots(top, air)
            return top, solo_bottom(f, heap, 'cheer', 6)


# --- the sheet ----------------------------------------------------------------------------------------------------------

def up(a, k):
    return np.clip(a, 0, 255).repeat(k, 0).repeat(k, 1)


def pair(top, bot, k=2):
    im = canvas(400, 496, (10, 14, 17))
    im[:240] = top
    im[256:496, 40:360] = bot
    return up(im, k)


def swatch(cells, p=None):
    t = baked('well', well)[90:136, 30:76] * 1.0
    m = (cells > 0).astype(float)
    shadow(t, m, 5, 5, 3, .5)
    paste(t, grains(cells), 0, 0)
    if p:
        piece(t, p, 17, 3)
    return up(t, 4)


def sheet(shots, hours):
    WW, HH = 1780, 3420
    im = canvas(WW, HH, (7, 42, 56))
    im *= np.linspace(1.35, .75, HH)[:, None, None]
    lay = lambda a, x, y: im.__setitem__((slice(y, y + a.shape[0]), slice(x, x + a.shape[1])), a)

    def note(lines, x, y, px=22, c=WHITE, gap=34):
        for i, l in enumerate(lines):
            say(im, l, x, y + i * gap, px, c, False, weight=.18)
    say(im, 'SANDTRIS', 60, 60, 120, WHITE, True, weight=.22, hand=6)
    note(['SOMEBODY EMPTIED THE LOCAL POOL AND FILLED THE DEEP END WITH COLOURED SAND.',
          'YOU PLAY UP IN THE TANK. YOUR MII IS DOWN IN THE PUMP ROOM, UNDER THE DRAIN.'], 64, 214, 24, SOFT, 38)
    pos = [(60, 330), (920, 330), (60, 1412), (920, 1412)]
    names = ['A CABLE SNAPPED. THE T HAS BEEN LEAKING ALL WEEK.', 'PICK A LANE AND IT FILLS WITH SAND.',
             'A BIG RED CLEAR ON ITS WAY DOWN.', 'YOUR RIVAL GETS A LUMP OF WET SAND.']
    for (x, y), n, a in zip(pos, names, shots):
        a = pair(*a)
        im[y - 4:y + a.shape[0] + 4, x - 4:x + 804] = (2, 16, 24)
        lay(a, x, y)
        note([n], x, y + a.shape[0] + 18)
    y = 2500
    note(['IT GETS LATER THE DEEPER YOU GO: DEPTH 1, DEPTH 5, DEPTH 9.'], 60, y)
    for i, h in enumerate(hours):
        lay(up(h[:, 40:284], 2), 60 + i * 586, y + 40)
    y = 3070
    for i, (c, n) in enumerate(((1, 'TOMATO'), (2, 'SUN'), (3, 'COBALT'), (4, 'LIME'))):
        yy, xx = np.mgrid[0:46, 0:46]
        lay(swatch(fill(yy > 18 + abs(xx - 23) * .55, [c], i), c << 8 | 0x8000 << 16), 60 + i * 200, y)
        note([n], 60 + i * 200, y + 196, 18)
    for i, w in enumerate((3, 2, 1, 0)):
        yy, xx = np.mgrid[0:46, 0:46]
        m = (abs(xx - 23) < [7, 8, 10, 0][i]) & (yy > 6 + i * 3) if w else yy > 22 + abs(xx - 23) * .62
        lay(swatch(np.where(m, fill(m, [1], i) | w << 5, 0).astype('u1')), 920 + i * 200, y)
        note([['SOAKING', 'DAMP', 'NEARLY DRY', 'DRY'][i]], 920 + i * 200, y + 196, 18)
    note(['THESE ARE MOCKUPS, NOT THE GAME RUNNING. THE COMPUTER PLAYED THE BOARDS FOR REAL.',
          'THE MIIS ARE STAND-INS. ON A 3DS THEY SHOULD BE YOURS.'], 60, y + 260, 18, SOFT, 30)
    return im


def job(name):
    global rng
    rng = np.random.default_rng(7)
    if name in WALLS:
        f = dict(load('solo.bin')[{'day': 10, 'evening': 60, 'night': 150}[name]], level={'day': 1, 'evening': 5, 'night': 9}[name])
        return solo_top(f, name)
    return {'title': title, 'menu': menu, 'play': lambda: solo(112), 'versus': versus}[name]()


def bake(k):
    baked(*{'well': ('well', well), 'pump': ('pump', pump_room), 'hall': ('hall', hall), 'lanes': ('lanes', lanes_floor), 'deck': ('deck', deck)}.get(k) or ('wall' + k, WALLS[k]))


def frame(a):
    i, f, air, g, h, p, since = a
    heap = Heap()
    heap.g, heap.h, heap.p = g, h, p
    top = solo_top(f, 'evening')
    dots(top, air)
    pose = 'stand' if not since else 'look' if since < 26 else 'cheer'
    im = canvas(400, 514, (10, 14, 17))
    im[0:240] = top
    im[274:514, 40:360] = solo_bottom(f, heap, pose, abs(math.sin((since - 26) / 7)) * 10 if pose == 'cheer' else 0)
    return up(im, 2).astype('u1').tobytes()


if __name__ == '__main__':
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    save = lambda a, n: Image.fromarray(np.clip(a, 0, 255).astype('u1')).save(f'{out}/{n}.png', optimize=True)
    with Pool(6) as pool:
        pool.map(bake, ['well', 'pump', 'hall', 'lanes', 'deck', 'day', 'evening', 'night'], 1)      # each once, before anyone needs it
        names = ['title', 'menu', 'play', 'versus', 'day', 'evening', 'night']
        r = dict(zip(names, pool.map(job, names, 1)))
        for n in names[:4]:
            save(pair(*r[n]), 'screen-' + n)
        save(sheet([r[n] for n in names[:4]], [r[n] for n in names[4:]]), 'art-direction')
        if 'film' in sys.argv:
            todo = [(i, f, air.copy(), h.g.copy(), h.h.copy(), h.p.copy(), s) for i, f, air, h, s in play(load('solo.bin')) if i % 2 == 0]
            p = subprocess.Popen(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '800x1028', '-r', '30', '-i', '-', '-c:v', 'libx264',
                                  '-pix_fmt', 'yuv420p', '-crf', '15', out + '/drain.mp4'], stdin=subprocess.PIPE)
            for b in pool.imap(frame, todo, 4):
                p.stdin.write(b)
            p.stdin.close()
            p.wait()
