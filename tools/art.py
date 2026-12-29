"""Draws the game's pictures and packs them for the 3DS: backdrops as romfs/*.t3x, everything small in one atlas.

The look comes from the same code as the art preview (preview.py), so the game and the sheet cannot drift apart.
Usage: art.py      (needs tools/capture.cmd's folder build/cap to exist, and devkitPro's tex3ds)
"""
import os
import subprocess
import sys
from multiprocessing import Pool

import numpy as np
from PIL import Image

import font
import preview as v
import props

HERE = os.path.dirname(os.path.abspath(__file__))
OBJ, ROM = HERE + '/../obj/art/', HERE + '/../romfs/'
TEX3DS = next((p for p in ('C:/devkitPro/tools/bin/tex3ds.exe', '/opt/devkitpro/tools/bin/tex3ds') if os.path.exists(p)), 'tex3ds')
EMPTY = dict(live=0, piece=0, px=0, py=0, ghost=0, held=0, n0=0, n1=0, n2=0, score=0, level=0, clearT=0, grains=0, g=np.zeros((v.H, v.W), 'u1'))


def pack(png, out, fmt, *more):
    subprocess.run([TEX3DS, '-f', fmt, *more, '-z', 'auto', '-o', out, png], check=True)


def backdrop(name):
    if name == 'frame':                                      # tank and readouts, cut free so the wall can move behind them
        a = cut(lambda im: v.solo_top(EMPTY, 'day', True, im), 400, 240)
        Image.fromarray((a * 255).astype('u1')).save(OBJ + name + '.png')
        pack(OBJ + name + '.png', ROM + name + '.t3x', 'rgba8888')
        return name
    if name == 'duel':
        a = cut(lambda im: v.duel_top(im, EMPTY), 400, 240)
        Image.fromarray((a * 255).astype('u1')).save(OBJ + name + '.png')
        pack(OBJ + name + '.png', ROM + name + '.t3x', 'rgba8888')
        return name
    im = v.solo_bottom(EMPTY, None, '', 0, True) if name == 'pump' else v.lanes_floor() if name == 'lanes' else v.baked('wall' + name, v.WALLS[name])
    # 5 or 6 bits a channel: noise hides the steps in the soft light
    n = np.random.default_rng(1).uniform(-.5, .5, im.shape) * (8, 4, 8)
    im = np.clip(im + n, 0, 255).astype('u1')
    Image.fromarray(im).save(OBJ + name + '.png')
    pack(OBJ + name + '.png', ROM + name + '.t3x', 'rgb565')
    return name


def ropes(k):
    """The ropes beside the tanks in the colours of rope k: only what differs from the picture they are laid over, a column for each."""
    import kiosk
    out = np.zeros((240, 96, 4))
    draw = (lambda im: v.solo_top(EMPTY, 'day', True, im)), (lambda im: v.duel_top(im, EMPTY))
    for j, d in enumerate(draw):
        im = [cut(d, 400, 240)]
        v.TANKROPE = kiosk.ROPES[k]
        im.append(cut(d, 400, 240))
        v.TANKROPE = None
        on = abs(im[1] - im[0]).max(-1) > .004
        for q, x in enumerate(ROPEX[2 * j:2 * j + 2] if j == 0 else ROPEX[2:]):
            q += 2 * j
            strip = im[1][:, x:x + 14].copy()
            strip[..., 3] = on[:, x:x + 14]
            out[:, 1 + q * 16:15 + q * 16] = strip
            on[:, x:x + 14] = False
        assert not on.any(), 'a rope is wider than its column'
    return out


ROPEX = 127, 259, 37, 169, 217, 349


def rope_sheet(pool):
    a = np.zeros((256, 1024, 4))
    for i, r in enumerate(pool.map(ropes, range(1, 11), 1)):
        a[:240, i * 96:i * 96 + 96] = r
    Image.fromarray((np.clip(a, 0, 1) * 255).astype('u1')).save(OBJ + 'ropes.png')
    pack(OBJ + 'ropes.png', ROM + 'ropes.t3x', 'rgba5551')
    with open(HERE + '/../source/ropes.h', 'w', newline='\n') as f:
        f.write('#pragma once\n// Written by tools/art.py: where the ropes hang, left and right of the single tank and of the two in versus\nconstexpr int kRope[6] = {%s};\n' % ', '.join(map(str, ROPEX)))


class Atlas:
    def __init__(self, size=512):
        self.a, self.x, self.y, self.row, self.names, self.size = np.zeros((size, size, 4)), 1, 1, 0, [], size

    def add(self, name, a):
        h, w = a.shape[:2]
        if self.x + w + 1 > self.size:
            self.x, self.y, self.row = 1, self.y + self.row + 1, 0
        assert self.y + h < self.size, 'atlas full at ' + name
        self.a[self.y:self.y + h, self.x:self.x + w] = a
        self.names.append((name, self.x, self.y, w, h))
        self.x += w + 1
        self.row = max(self.row, h)


def foam(on, colour, side):
    """A shape cut out of a sheet of foam, its thickness seen from below, a pale edge at the upper left and a dark one at the lower right."""
    h, w = on.shape
    a = np.zeros((h + side, w, 4))
    for d in range(side, 0, -1):
        a[d:h + d][on] = np.c_[colour[on] * (.50 if d == side else .60), np.full(on.sum(), 255)]
    p = np.pad(on, 1)
    up, down, left, right = p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]
    face = colour * .97
    face[~right] = colour[~right] * .72
    face[~down] = colour[~down] * .80
    face[~up | ~left] = np.minimum(colour[~up | ~left] * .5 + 134, 255)
    a[:h][on] = np.c_[face[on], np.full(on.sum(), 255)]
    return a


# The pad's upper arm, from the tip to the middle: o its face, a the arrow. The others are the same, turned.
PAD = {'PAD': (), 'SIDES': (1, 3)}                 # the arms that are meant: right and left
ARM = {18: '.ooooo. oooaooo ooaaaoo oaaaaao ooooooo', 13: '.ooo. ooaoo oaaao ooooo'}


def cross(name, n):
    """The control pad: a float cut out as a cross. Light from the upper left, like on the round ones: a pale edge there, a dark one below."""
    ink, rows = np.array((6, 38, 52.)), ARM[n].split()
    arm = np.array([[c != '.' for c in r] for r in rows])
    long, wide = arm.shape
    w = 2 * long + wide
    pad = np.pad(np.array([[c == 'a' for c in r] for r in rows]), ((0, w - long), (long, long)))
    body = np.pad(arm, ((0, w - long), (long, long)))
    on, marks = np.zeros((w, w), bool), [np.rot90(pad, -k) for k in range(4)]
    for k in range(4):
        on |= np.rot90(body, -k)
    on[long:long + wide, long:long + wide] = True
    white, meant = np.array((236, 244, 240.)), np.array(v.SAND[1], float)
    y, x = np.mgrid[0:w, 0:w]
    colour = np.ones((w, w, 3)) * white
    for k in PAD[name]:
        colour[(y < long, x >= w - long, y >= w - long, x < long)[k]] = meant
    a = foam(on, colour, 2 if n == 18 else 1)
    c = (w - 1) / 2                                                  # a dent for the thumb
    r = np.hypot(x - c, y - c)
    dent = r < (2.6 if n == 18 else 1.5)
    a[:w][dent] = (*white * .80, 255)
    a[:w][dent & (x + y > 2 * c + .5)] = (*white * .93, 255)
    for k in range(4):
        a[:w][marks[k]] = (*((250, 253, 248) if k in PAD[name] else ink), 255)
    return a / 255


def shoulder(name, n):
    """L and R: the same foam, cut like the corners of the console: round on the outside, straight on the inside. R is L the other way round."""
    ink, face = (6, 38, 52.), BOLD if n == 18 else FINE
    h, w, big = (12, 21, 8) if n == 18 else (9, 15, 6)
    y, x = np.mgrid[0:h, 0:w] + .5
    on = ~((x < big) & (y < big) & (np.hypot((x - big) * 1.0, y - big) > big)) & ~((x > w - 1) & ((y < 1) | (y > h - 1))) & ~((x < 1) & (y > h - 1))
    on = on if name == 'L' else on[:, ::-1]
    a = foam(on, np.ones((h, w, 3)) * (236, 244, 240.), 2 if n == 18 else 1)
    m = np.array([[c == '#' for c in row] for row in face[name].split()])
    r0, c0 = (h - m.shape[0] + 1) // 2, (w - m.shape[1]) // 2 + (1 if name == 'L' else 0)
    a[r0:r0 + m.shape[0], c0:c0 + m.shape[1]][m] = (*ink, 255)
    return a / 255


def button(name, n):
    """A control as a float off the lane ropes: A B X Y seen end on, ribbed at the rim; L, R and the pad cut from a sheet of the same foam."""
    if name in PAD:
        return cross(name, n)
    if name in 'LR':
        return shoulder(name, n)
    ink, col = np.array((6, 38, 52.)), {'A': v.SAND[1], 'B': v.SAND[2], 'X': v.SAND[3], 'Y': v.SAND[4]}.get(name, (236, 244, 240))
    w = h = n
    a = np.zeros((h, w, 4))
    y, x = np.mgrid[0:h, 0:w] + .5
    dx, dy = x - w / 2, y - h / 2
    c = np.array(col, float)
    tone = lambda k: np.minimum(c * min(k, 1) + 255 * max(0, k - 1), 255)
    r, t = np.hypot(dx, dy), np.arctan2(dy, dx)
    on = r < n / 2 - .7 * (np.cos(t * 9 + .5) < -.35)
    a[on] = (*tone(.72), 255)                                  # rim, face, and the light on them
    a[on & (r > n * .36) & (dx + dy < -n * .22)] = (*tone(1.35), 255)
    a[on & (r > n * .36) & (dx + dy > n * .3)] = (*tone(.5), 255)
    a[r < n * .37] = (*tone(1), 255)
    a[(r < n * .37) & (dy > n * .2)] = (*tone(.86), 255)
    px = {18: 9, 13: 7}[n]
    g = font.glyph(name, px, False, .24 if n == 18 else .22) > .45
    gh, gw = g.shape
    y0, x0 = (h - gh) // 2, (w - gw + 1) // 2
    m = np.zeros((h, w), bool)
    m[y0:y0 + gh, x0:x0 + gw] = g
    pen = (250, 253, 248) if name in 'AX' else ink
    if name in 'AX':
        a[np.roll(m, 1, 0) & ~m] = (*tone(.45), 255)
    a[m] = (*pen, 255)
    return a / 255


# START and SELECT are lettered by hand: at this size the font falls apart.
BOLD = {'S': '.#### ##... ##... .###. ...## ...## ####.', 'T': '###### ..##.. ..##.. ..##.. ..##.. ..##.. ..##..', 'A': '.###. ##.## ##.## ##### ##.## ##.## ##.##',
        'R': '####. ##.## ##.## ####. ##.## ##.## ##.##', 'E': '##### ##... ##... ####. ##... ##... #####', 'L': '##... ##... ##... ##... ##... ##... #####', 'C': '.#### ##... ##... ##... ##... ##... .####'}
FINE = {'S': '### #.. ### ..# ###', 'T': '### .#. .#. .#. .#.', 'A': '### #.# ### #.# #.#', 'R': '##. #.# ##. #.# #.#', 'E': '### #.. ##. #.. ###', 'L': '#.. #.. #.. #.. ###', 'C': '### #.. #.. #.. ###'}


def capsule(word, n):
    """START and SELECT: a long float with round ends, seen from the side like L and R, its name along it."""
    ink, face = (6, 38, 52.), BOLD if n == 18 else FINE
    marks = [np.array([[c == '#' for c in row] for row in face[ch].split()]) for ch in word]
    h, end = (15, 7) if n == 18 else (11, 5)
    w = sum(m.shape[1] + 1 for m in marks) - 1 + 2 * end
    y, x = np.mgrid[0:h, 0:w] + .5
    r = h / 2
    on = np.hypot(np.maximum(abs(x - w / 2) - (w / 2 - r), 0), y - r) < r
    a = np.zeros((h, w, 4))
    for top, k in ((0, 1), (h - 3, .84), (h - 2, .62)):
        a[on & (y > top)] = (236 * k, 244 * k, 240 * k, 255)
    a[on & (y < 1)] = (255, 255, 255, 255)
    at = end
    for m in marks:
        top = (h - 1 - m.shape[0]) // 2
        a[top:top + m.shape[0], at:at + m.shape[1]][m] = (*ink, 255)
        at += m.shape[1] + 1
    return a / 255


def ripple(n=128):
    """Light off moving water: a net of bright lines that repeats in both directions. Two of these drift over each other."""
    r = np.random.default_rng(4)
    pts = r.uniform(0, n, (26, 2))
    y, x = np.mgrid[0:n, 0:n] // 2 * 2 + 1.0
    t = 2 * np.pi / n
    x, y = x + 5 * np.sin(y * t * 2) + 3 * np.sin(y * t * 3 + 1), y + 5 * np.sin(x * t * 2 + 2)
    d = np.sort([np.hypot((x - a + n / 2) % n - n / 2, (y - b + n / 2) % n - n / 2) for a, b in pts], 0)
    k = np.clip(1 - (d[1] - d[0]) / 7, 0, 1)
    k = np.where(k > .66, 1, np.where(k > .3, .45, 0))
    Image.fromarray((np.dstack([np.ones((n, n, 3)), k]) * 255).astype('u1')).save(OBJ + 'ripple.png')
    pack(OBJ + 'ripple.png', ROM + 'ripple.t3x', 'a8')


def hall_maps():
    """The hall in 3D: every tile is one texel of colour, and the joints come from a small repeating tile."""
    q = np.random.default_rng(12)
    out = np.zeros((64, 128, 3))
    teal, navy, chalk = np.array((.47, .91, .85)), np.array((.09, .33, .52)), np.array((.90, .97, .93))

    def patch(x0, y0, w, h, base, wear=.05):
        c = np.ones((h, w, 1)) * base * q.normal(1, wear, (h, w, 1)).clip(.88, 1.1)
        odd = q.random((h, w)) < .035
        c[odd] = c[odd] * (.72, .86, 1.02)                          # replaced once, from a slightly different batch
        out[y0:y0 + h, x0:x0 + w] = c
        return out[y0:y0 + h, x0:x0 + w]
    far = np.linspace(0, 1, 40)[:, None, None]
    floor = patch(0, 0, 24, 40, teal)
    floor *= 1 - .10 * np.exp(-((np.arange(40)[:, None, None] - 38) / 6) ** 2)
    for k in range(6):                                              # sun through the left windows lies across the tiles
        for z in range(40):
            for x in range(24):
                u, w = (x - 4) / 9, (z / 2 - 3 - (2.6 * k + .3) - x * .055) / 1.5
                if 0 <= u < 1 and 0 <= w < 1:
                    floor[z, x] += (np.array((.74, 1.12, 1.0)) - floor[z, x]) * .7
    for y0, k in ((0, .80), (5, .98)):                              # the side with the sun behind it, then the side it falls on
        side = patch(25, y0, 40, 4, teal * k)
        side *= np.array((.80, .90, .97, 1))[:, None, None]
        side[3] = np.where(np.arange(40)[:, None] // 2 % 2 == 0, navy, chalk) * k
    back = patch(25, 10, 24, 4, teal * .86)
    back[3] = np.where(np.arange(24)[:, None] // 2 % 2 == 0, navy, chalk) * .9
    patch(25, 15, 40, 3, chalk * (.93, .97, .96), .03)              # poolside
    patch(25, 19, 40, 3, chalk, .03)
    Image.fromarray((np.clip(out, 0, 1) * 255).astype('u1')).save(OBJ + 'hall.png')
    pack(OBJ + 'hall.png', ROM + 'hall.t3x', 'rgb565')
    # plaster: trowelled on in broad patches, four close tones and a few pits
    n = 64
    y, x = np.mgrid[0:n, 0:n] * 2 * np.pi / n
    f = sum(a * np.sin(x * i + y * j + p) for a, i, j, p in ((1, 1, 2, .3), (.9, 3, -1, 2), (.7, 2, 4, 1), (.6, 5, -3, 4), (.45, 7, 5, 2.5), (.4, -4, 9, .7)))
    tone = np.array((.945, .97, .985, 1))[np.digitize(f + q.normal(0, .35, (n, n)), (-1.3, -.1, 1.1))]
    tone[q.random((n, n)) < .012] = .90
    tone[:3, :3] = 1                                                # what is not plaster samples here
    Image.fromarray((np.dstack([tone * k for k in (.995, 1, 1)]) * 255).astype('u1')[::-1]).save(OBJ + 'plaster.png')
    pack(OBJ + 'plaster.png', ROM + 'plaster.t3x', 'rgb565', '-m', 'box')
    # the dune: strata as the colours came down, a grain to a texel
    n = 64
    y, x = np.mgrid[0:n, 0:n]
    wob = 1.6 * np.sin(x * 2 * np.pi / n * 2 + y * .15) + .9 * np.sin(x * 2 * np.pi / n * 5 + 1)
    edge = np.cumsum([0, 7, 5, 9, 4, 6, 8, 5, 7, 6, 9, 9])
    ink = np.array(((255, 90, 66), (255, 200, 40), (66, 116, 255), (60, 208, 92)))[[1, 0, 3, 2, 1, 3, 0, 2, 1, 0, 3]] / 255
    c = ink[np.clip(np.searchsorted(edge, y + wob + q.normal(0, .5, (n, n)), 'right') - 1, 0, 10)]
    c = c * np.where(q.random((n, n)) < .2, .84, np.where(q.random((n, n)) < .12, 1.12, 1))[..., None]
    Image.fromarray((np.clip(c, 0, 1)[::-1] * 255).astype('u1')).save(OBJ + 'dune.png')
    pack(OBJ + 'dune.png', ROM + 'dune.t3x', 'rgb565')
    j = np.ones((32, 32))
    j[1:3], j[:, 1:3], j[-3:-1], j[:, -3:-1] = 1, 1, .9, .9
    j *= .95
    j[1, 1:-1] = j[1:-1, 1] = 1
    j[0], j[:, 0], j[-1], j[:, -1] = .70, .70, .70, .70
    Image.fromarray((j * 255).astype('u1')).save(OBJ + 'joint.png')
    subprocess.run([TEX3DS, '-f', 'l8', '-m', 'box', '-z', 'auto', '-o', ROM + 'joint.t3x', OBJ + 'joint.png'], check=True)


def letters():
    """The sign's letters one by one; the game hangs them up."""
    PX, PAD = 74, 9
    sheet, rects, x, y0, hollow = np.zeros((256, 512, 4)), [], 1, 1, np.zeros((256, 512), 'u1')

    def grow(a, r):
        o = np.zeros_like(a)
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if dx * dx + dy * dy <= r * r + 1:
                    o = np.maximum(o, np.roll(np.roll(a, dy, 0), dx, 1))
        return o
    for i, ch in enumerate('SANDTRIS'):
        m, solid = (np.pad(font.glyph(ch, PX, s, .245), PAD) for s in (True, False))
        h, w = m.shape
        rim, lip = grow(solid, 6), grow(solid, 2)
        a = np.zeros((h, w, 3)) + np.array((246, 250, 238.)) * np.linspace(1.03, .86, h)[:, None, None]
        edge = np.clip(rim - np.roll(np.roll(rim, 1, 0), 1, 1), 0, 1)[..., None]
        a = a * (1 - edge) + 255 * edge
        low = np.clip(rim - np.roll(np.roll(rim, -2, 0), -1, 1), 0, 1)[..., None]
        a *= 1 - low * .3
        a = a * (1 - lip[..., None]) + np.array((8, 48, 66.)) * lip[..., None]
        on = m > .5
        yy, xx = np.mgrid[0:h, 0:w]
        # hollow: the game fills it with sand of its own, so only the glass is painted here
        a[on] = (16, 84, 104)
        top = on & ~np.roll(np.roll(on, 3, 0), 3, 1)
        a[top] *= .62
        gl = on & np.roll(np.roll(on, 4, 0), 4, 1) & ~np.roll(np.roll(on, 6, 0), 6, 1)
        a[gl] = a[gl] * .5 + 255 * .5
        kind = np.where(gl, 3, np.where(top, 2, np.where(on, 1, 0))).astype('u1')

        def runs(rows):                                        # separate stretches of hollow in these rows: middle of each
            line, got, k = on[rows].any(0), [], 0
            while k < w:
                if line[k]:
                    e = k
                    while e < w and line[e]:
                        e += 1
                    got.append((k + e - 1) // 2)
                    k = e
                k += 1
            return got
        ys = np.nonzero(on.any(1))[0]
        feet, mouths = runs(slice(ys[-1] - 5, ys[-1] + 1))[:2], runs(slice(ys[0], ys[0] + 6))[:2]
        ends = lambda xs, last: [(k, int(np.nonzero(on[:, k])[0][-1 if last else 0])) for k in xs]
        feet, mouths = ends(feet, True), ends(mouths, False)
        for k, y in feet:                                      # a slot through the rim, where the sand gets out
            for yy2 in range(y + 1, h):
                if rim[yy2, k] > .5:
                    a[yy2, k - 1:k + 2] = (8, 48, 66)
        for k, y in mouths:                                    # and one where it gets in
            for yy2 in range(0, y):
                if rim[yy2, k] > .5:
                    a[yy2, k - 2:k + 3] = (8, 48, 66)
        if x + w + 1 > 512:
            x, y0 = 1, y0 + h + 1
        sheet[y0:y0 + h, x:x + w, :3], sheet[y0:y0 + h, x:x + w, 3] = np.clip(a / 255, 0, 1), rim
        hollow[y0:y0 + h, x:x + w] = kind
        # where the two cables hold it: as far apart as the top edge stays near its highest point
        edge_y = np.where((rim > .5).any(0), (rim > .5).argmax(0), 999)
        ok = np.nonzero(edge_y <= edge_y.min() + 5)[0]
        inset = min(7, (ok[-1] - ok[0]) // 4)
        l, r = int(ok[0] + inset), int(ok[-1] - inset)
        two = lambda q: '%d, {{%d, %d}, {%d, %d}}' % ((len(q),) + q[0] + q[-1])
        rects.append('{%d, %d, %d, %d, {{%d, %d}, {%d, %d}}, %s, %s}' % (x, y0, w, h, l, int(edge_y[l]), r, int(edge_y[r]), two(mouths), two(feet)))
        x += w + 1
    clear = sheet[..., 3] == 0
    sheet[clear, :3] = .95
    Image.fromarray((sheet * 255).astype('u1')).save(OBJ + 'letters.png')
    pack(OBJ + 'letters.png', ROM + 'letters.t3x', 'rgba8888')
    hollow.tofile(ROM + 'letters.map')
    return rects


def cut(draw, w, h):
    """Draws the same thing on black and on white to get its transparency back."""
    a, b = v.canvas(w, h, (0, 0, 0)), v.canvas(w, h, (255, 255, 255))
    draw(a), draw(b)
    al = np.clip(1 - (b - a).mean(-1, keepdims=True) / 255, 0, 1)
    return np.concatenate([np.clip(a / 255 / np.maximum(al, .02), 0, 1), al], -1)


# Dive toys: discs of the 97 grains they take up in the sand, one pixel to a grain, in 16 positions as they roll.
# A pixel is material | shade << 2; material 1 the sand's own colour, 2 the same but deep, 3 enamel. The light stays where it is.
HALF = (2, 3, 4, 5, 5, 5, 5, 5, 4, 3, 2)
DEEP, ENAMEL = (.46, .54, .62, .70), ((168, 184, 178), (206, 216, 206), (234, 240, 228), (250, 252, 240))


def plug(u, v, r, a):                                          # a bath plug from above, with its ring and the stub of a chain
    return 3 if 1.1 < r < 2.7 or (abs(u) < .75 and -4.6 < v < -2) else 2 if r > 4.7 or r < 3.1 else 1


def net(u, v, r, a):                                           # a hoop with a mesh in it, and where the handle goes in
    if r > 4.1:
        return 2 if v > 3.2 and abs(u) < 1.6 else 3
    return 2 if min((u + v + 20) % 2.83, (u - v + 20) % 2.83) < .95 else 1


def dye(u, v, r, a):                                           # a round bottle, its dye staying level while it rolls
    x, y = u * np.cos(a) - v * np.sin(a), u * np.sin(a) + v * np.cos(a)
    if r > 4.3:
        return 2 if v < -3.4 and abs(u) < 1.7 else 3           # the stopper
    return 3 if y < -1.2 + .3 * x * np.sin(a) else 1 if y > .1 or r > 3 else 2


def toys(at):
    noise = np.random.default_rng(3).random((11, 11))
    out = []
    for name, f in (('PLUG', plug), ('NET', net), ('DYE', dye)):
        for k in range(16):
            a = k * np.pi / 8
            px = np.zeros((11, 11), int)
            for y in range(11):
                for x in range(11):
                    if abs(x - 5) > HALF[y]:
                        continue
                    vote = [0] * 4
                    for q in range(25):
                        sx, sy = x - 5 + (q % 5 - 2) / 5, y - 5 + (q // 5 - 2) / 5
                        u, w = sx * np.cos(a) + sy * np.sin(a), -sx * np.sin(a) + sy * np.cos(a)
                        vote[f(u, w, np.hypot(sx, sy), a)] += 1
                    lit = 1.6 - (.55 * (x - 5) + .8 * (y - 5)) * .32 + (noise[y, x] - .5) * 1.3
                    px[y, x] = int(np.argmax(vote)) | int(np.clip(round(lit), 0, 3)) << 2
            out.append(px)
            for c in range(1, 5) if k == 0 else ():
                rgba = np.zeros((11, 11, 4))
                for y, x in zip(*np.nonzero(px)):
                    m, sh = px[y, x] & 3, px[y, x] >> 2
                    rgba[y, x, :3] = np.array(ENAMEL[sh]) / 255 if m == 3 else np.clip(np.array(v.SAND[c]) * (v.SHADES if m == 1 else DEEP)[sh] / 255, 0, 1)
                    rgba[y, x, 3] = 1
                at.add('%s_%d' % (name, c), rgba)
    with open(HERE + '/../source/toys.h', 'w', newline='\n') as h:
        h.write('#pragma once\n// Written by tools/art.py: plug, net and dye in 16 positions; material | shade << 2\n#include <cstdint>\n')
        h.write('constexpr float kDeep[4] = {%s};\nconstexpr uint8_t kEnamel[4][3] = {%s};\n' % (', '.join('%sf' % d for d in DEEP), ', '.join('{%d, %d, %d}' % e for e in ENAMEL)))
        h.write('constexpr uint8_t kToys[3][16][121] = {%s};\n' % ', '.join('{%s}' % ', '.join('{%s}' % ','.join(map(str, p.ravel())) for p in out[t * 16:t * 16 + 16]) for t in range(3)))


def main():
    os.makedirs(OBJ, exist_ok=True)
    os.makedirs(v.CAP, exist_ok=True)
    os.makedirs(ROM, exist_ok=True)
    if 'ropes' in sys.argv:                                  # only these
        with Pool(4) as pool:
            return rope_sheet(pool)
    with Pool(4) as pool:
        busy = pool.map_async(backdrop, ['day', 'evening', 'night', 'pump', 'frame', 'duel', 'lanes'], 1)
        at = Atlas()
        for c in range(1, 5):
            at.add('CELL_%d' % c, cut(lambda im: v.piece(im, c << 8 | 0x8000 << 16, 0, 0), 12, 12))
        for c in range(1, 5):                                  # loose sand, for the curtain between scenes
            g = np.random.default_rng(c).choice([.80, .9, 1.0, 1.0, 1.1], (128, 64))[..., None]
            at.add('SAND_%d' % c, np.dstack([np.clip(np.array(v.SAND[c]) / 255 * g, 0, 1), np.ones((128, 64))]))
        for name, col in (('RED', v.ROPE), ('WHITE', v.WHITE)):    # one float of a lane rope
            yy, xx = np.mgrid[0:10, 0:8]
            t = (yy - 4.5) / 5
            k = np.where(t > .45, .62, np.where(t > .05, .84, 1.0)) - .1 * (xx > 5)
            a = np.dstack([np.clip(np.array(col) / 255 * k[..., None], 0, 1), np.ones((10, 8))])
            a[1:3, 2:5, :3] = a[1:3, 2:5, :3] * .5 + .5
            for y in (0, 9):
                a[y, (0, 7), 3] = 0
            at.add('BEAD_' + name, a)
        for n, tag in ((18, 'BIG'), (13, 'SMALL')):
            for name in ('A', 'B', 'X', 'Y', 'L', 'R', 'PAD', 'SIDES'):
                at.add('%s_%s' % (tag, name), button(name, n))
            for name in ('START', 'SELECT'):
                at.add('%s_%s' % (tag, name), capsule(name, n))
        toys(at)
        ripple()
        hall_maps()
        hung = letters()
        fonts = []
        for px, st, w in ((8, False, .17), (14, False, .19), (38, False, .23), (22, True, .2), (40, True, .2), (11, False, .19)):
            first = len(at.names)
            for ch in font.CHARS:
                if px == 38 and not (ch.isdigit() or ch == ' ') or px == 40 and not (ch.isalnum() or ch in " !+-:'"):
                    continue
                g = font.glyph(ch, px, st, w)
                at.add('F%d_%02X' % (px, ord(ch)), np.dstack([np.ones(g.shape + (3,)), g]))
            fonts.append((px, first))
        busy.get()
        rope_sheet(pool)
    Image.fromarray((np.clip(at.a, 0, 1) * 255).astype('u1')).save(OBJ + 'atlas.png')
    pack(OBJ + 'atlas.png', ROM + 'atlas.t3x', 'rgba8888')
    with open(HERE + '/../source/atlas.h', 'w', newline='\n') as f:
        f.write('#pragma once\n// Written by tools/art.py\n#include <cstdint>\nstruct Rect { uint16_t x, y, w, h; };\nenum Sprite {\n')
        for n, *_ in at.names:
            if not n.startswith('F'):
                f.write('    SPR_%s,\n' % n)
        f.write('};\nconstexpr int ATLAS = %d;\nconstexpr Rect kRects[] = {\n' % at.size)
        for n, *r in at.names:
            f.write('    {%d, %d, %d, %d},  // %s\n' % (*r, n.replace('_5C', '_backslash')))
        f.write('};\n// A size of lettering: its height, the gap between letters, and where each character is in kRects (0 if missing).\n')
        f.write('struct Font { uint8_t px, gap; uint16_t at[96]; };\nconstexpr Font kFonts[] = {\n')
        names = {n: i for i, (n, *_) in enumerate(at.names)}
        for px, _ in fonts:
            f.write('    {%d, %d, {%s}},\n' % (px, max(1, round(px * .12)), ', '.join(str(names.get('F%d_%02X' % (px, c), 0)) for c in range(32, 128))))
        f.write('};\nenum { FONT_SMALL, FONT_NUMBER, FONT_DEPTH, FONT_HEAD, FONT_BIG, FONT_TEXT };\n')
    with open(HERE + '/../source/atlas.h', 'a', newline='\n') as f:
        f.write('// The letters of the sign on letters.t3x (512 x 256). hold: where the cables are fixed; in, out: where sand comes and goes.\n')
        f.write('struct Letter { struct At { uint8_t x, y; }; uint16_t x, y, w, h; At hold[2]; uint8_t nin; At in[2]; uint8_t nout; At out[2]; };\nconstexpr Letter kLetters[8] = {%s};\n' % ', '.join(hung))
    masks()
    print('atlas', at.y + at.row, 'of', at.size, 'rows;', ', '.join('%s %dK' % (n, os.path.getsize(ROM + n) // 1024) for n in sorted(os.listdir(ROM))))


def masks():
    """Lettering as single grains, for words that are built out of sand: a bit for each, the lowest on the left."""
    rows, table = [], []
    for px, chars, st, w in ((22, "0123456789+ABCDEFGHIJKLMNOPQRSTUVWXYZ! ", True, .23), (18, 'PROETY', True, .23), (40, 'GO!', True, .22), (66, '123', False, .24)):
        for ch in chars:
            g = font.glyph(ch, px, st, w) > .5
            assert g.shape[1] <= 64
            table.append('{%d, %d, %d, %d, %d}' % (px, ord(ch), g.shape[1], g.shape[0], len(rows)))
            rows += [sum(1 << i for i, on in enumerate(r) if on) for r in g]
    with open(HERE + '/../source/glyphs.h', 'w', newline='\n') as f:
        f.write('#pragma once\n// Written by tools/art.py: letters as grains of sand\n#include <cstdint>\nstruct Mask { uint8_t px, c, w, h; uint16_t at; };\n')
        f.write('constexpr Mask kMasks[] = {%s};\nconstexpr uint64_t kMaskRows[] = {%s};\n' % (', '.join(table), ', '.join('0x%X' % r for r in rows)))


if __name__ == '__main__':
    main()
