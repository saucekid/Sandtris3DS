"""Another 3D logo for the HOME Menu, not in the build: the name stands on a sandcastle. A pail comes down over it, is
patted and twisted, and lifts off a castle in other layers. Twice in ten seconds, so the loop closes.

    python tools/castle3d.py OUT_DIR [every how many frames]

Same rules and same picture as banner3d.py, which this borrows from: rigid parts, moved and turned only.
"""
import math
import os
import sys

import numpy as np
from PIL import Image

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import banner3d as B  # noqa: E402
import font  # noqa: E402

q = np.random.default_rng(5)
LOW, TOP = -7.2, 5.5
SPOT, Part = B.SPOT, B.Part
LAYERS = (('b', 'y', 'r', 'g'), ('y', 'g', 'b', 'r'))
ROWS, COLUMN, SIZE = (2.35, -3.2), 5.15, .83


def wide(y): return 12.5 - 1.7 * (y - LOW) / (TOP - LOW)
def deep(y): return 4.6 - .9 * (y - LOW) / (TOP - LOW)


def ring(k=64):
    """Round the outline of a rounded box: x and z of -1..1, outward normal, how far along from the middle of the front."""
    a = np.linspace(0, 2 * np.pi, k, endpoint=False) + np.pi / k
    s, c = np.sin(a), np.cos(a)
    x, z = np.sign(s) * np.abs(s) ** (2 / 7), np.sign(c) * np.abs(c) ** (2 / 7)
    n = np.stack([np.sign(x) * np.abs(x) ** 6 / 12, np.sign(z) * np.abs(z) ** 6 / 4], 1)
    return x, z, n / np.linalg.norm(n, axis=1)[:, None]


def shell(part, rows, colour, k=64):
    """rows: (y, half width, half depth, normal's y, colour row) from low to high."""
    x, z, n = ring(k)
    ids = [[part.put((x[i] * a, y, z[i] * b), (n[i][0], ny, n[i][1]), colour(x[i], z[i], row)) for i in range(k)] for y, a, b, ny, row in rows]
    for lo, hi in zip(ids, ids[1:]):
        for i in range(k):
            j = (i + 1) % k
            part.i += [(lo[i], lo[j], hi[i]), (lo[j], hi[j], hi[i])]
    return ids


def lid(part, y, a, b, colour, k=64):
    x, z, _ = ring(k)
    m = part.put((0, y, 0), (0, 1, .7), colour(0, 0))
    ids = [part.put((x[i] * a, y, z[i] * b), (0, 1, .7), colour(x[i], z[i])) for i in range(k)]
    part.i += [(m, ids[i], ids[(i + 1) % k]) for i in range(k)]


def block(part, x, y, z, w, h, d, colour, dark):
    e = .16
    for n, a, b, c in (((0, .75, 1), (w, 0, 0), (0, h, 0), (0, 0, d)), ((1, 0, 0), (0, 0, -d), (0, h, 0), (w, 0, 0)),
                       ((-1, 0, 0), (0, 0, d), (0, h, 0), (-w, 0, 0)), ((0, 1, .5), (w, 0, 0), (0, 0, -d), (0, h, 0)), ((0, 0, -1), (-w, 0, 0), (0, h, 0), (0, 0, -d))):
        a, b, c = np.array(a, float), np.array(b, float), np.array(c, float)
        col = colour if n[2] > 0 else dark
        ids = [part.put(np.array((x, y, z)) + c + a * s + b * t, n, col(s, t)) for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        part.i += [(ids[0], ids[1], ids[2]), (ids[0], ids[2], ids[3])]


def picture():
    im = np.array(B.picture(), float)
    for k, order in enumerate(LAYERS):
        y, x = np.mgrid[0:96, 0:256]
        band = y + 3.0 * np.sin(x / 27 + k * 2) + 1.8 * np.sin(x / 9.5 + k) + 1.0 * np.sin(x / 4.1)
        # in steps of two, like sand that lies in grains
        ink = np.digitize(band, (25 + 6 * k, 51 - 4 * k, 74))
        c = np.array([B.PLAIN[o] for o in order], float)[ink] * q.choice((.84, .92, 1, 1, 1, 1.06, 1.12), (96, 256, 1))
        im[k * 96:k * 96 + 96] = c
    im[192:216] = np.array(B.YELLOW) * q.choice((.84, .92, 1, 1, 1, 1.06), (24, 256, 1))
    return Image.fromarray(np.clip(im, 0, 255).astype('u1'))


def castle(k):
    part = Part('castle%d' % k)
    at = lambda x, z, v: ((128 + 122 * x * (1 if z > 0 else .97)) / 256, (k * 96 + 3 + 90 * v) / 256)
    rows = [(LOW - 1.2, wide(LOW), deep(LOW), .72, 1)]
    for v in np.linspace(1, 0, 7):
        y = LOW + (TOP - LOW) * (1 - v)
        rows.append((y, wide(y), deep(y), .72, v))
    rows.append((TOP + .25, wide(TOP) - .3, deep(TOP) - .3, .8, 0))
    shell(part, rows, at)
    lid(part, TOP + .25, wide(TOP) - .3, deep(TOP) - .3, lambda x, z: at(x, z, .02 + .1 * (z + 1) / 2))
    # battlements, two cells wide with a cell between
    for i in range(5):
        x = (i - 2) * 4.45
        block(part, x, TOP + .75, deep(TOP) - 1.15, 1.3, .8, .85, lambda s, t, x=x: at((x + s * 1.3) / wide(TOP), 1, .10 - .04 * t), lambda s, t, x=x: at((x + s * .5) / wide(TOP), 1, .06 + .04 * t))
    return part


def word(name, out, colour='white', edge='deep'):
    """The name, raised from a slope: out(y) is how far forward that is."""
    part = Part(name)
    unit = B.UNIT * SIZE
    for r in range(2):
        for c in range(4):
            ch = B.WORD[r][c]
            w, strokes, breaks = font.G[ch]
            font.G[ch] = (B.WIDE + .02 if ch != 'I' else .66, strokes, breaks)
            pad = 12
            f = [B.soften(B.distance(font.glyph(ch, B.PX, cut, .285, pad) > .5)) for cut in (False, True)]
            font.G[ch] = (w, strokes, breaks)
            H, W = f[0].shape
            cx, cy = (W - 1) / 2, pad + B.PX / 2
            at = lambda s: ((c - 1.5) * COLUMN + (s[0] - cx) * unit, ROWS[r] - (s[1] - cy) * unit)

            def slab(field, level, h0, h1, ink, side):
                gy, gx = np.gradient(field)
                for outer, holes in B.regions(B.loops(field, level)):
                    outer, holes = B.thin(outer, .7), [B.thin(h, .7) for h in holes]
                    pts, tris = B.fill(outer, holes)
                    ids = [part.put((*at(s), out(at(s)[1]) + h1), (0, .5, .9), SPOT[ink]) for s in pts]
                    part.i += [tuple(ids[v] for v in t[::-1]) for t in tris]
                    for g in [outer] + holes:
                        rows = []
                        for s in g:
                            x, y = int(np.clip(round(s[0]), 0, W - 1)), int(np.clip(round(s[1]), 0, H - 1))
                            n = (gx[y, x], -gy[y, x], .4)
                            rows.append([part.put((*at(s), out(at(s)[1]) + h), n, SPOT[side if n[1] < .3 else ink if side == 'cream' else side]) for h in (h1, h0)])
                        for a, b in zip(rows, rows[1:] + rows[:1]):
                            part.i += [(a[0], b[0], a[1]), (b[0], b[1], a[1])]
            slab(f[0], 6.4, -.9, .35, edge, edge)
            slab(f[1], .4, .3, .95, colour, 'cream')
    return part


PAIL = 1.075


def pail():
    part = Part('pail')
    a = lambda y: wide(y) * PAIL
    b = lambda y: deep(y) + 1.35
    top = TOP + 2.1
    red, white = (lambda *_: SPOT['red']), (lambda *_: SPOT['white'])
    lip = [(LOW - .1, a(LOW) + .1, b(LOW) + .1, -.5, 0), (LOW - .1, a(LOW) + .75, b(LOW) + .75, -.3, 0), (LOW + .35, a(LOW) + .95, b(LOW) + .95, .1, 0),
           (LOW + .85, a(LOW) + .75, b(LOW) + .75, .7, 0), (LOW + 1.0, a(LOW + 1), b(LOW + 1), .8, 0)]
    shell(part, lip, white)
    shell(part, [(LOW + (top - LOW) * v, a(LOW + (top - LOW) * v), b(LOW + (top - LOW) * v), ny, 0) for v, ny in ((.07, .85), (.4, .75), (.72, .66), (.84, .30), (.90, .55), (.96, .8))] + [(top - .12, a(top) - .15, b(top) - .15, .6, 0), (top, a(top) - .55, b(top) - .55, 1, 0)], red)
    lid(part, top, a(top) - .55, b(top) - .55, red)
    shell(part, [(top - 1.0, a(top) + .12, b(top) + .12, -.3, 0), (top - .85, a(top) + .2, b(top) + .2, .1, 0), (top - .6, a(top) + .08, b(top) + .08, .6, 0)], white)
    for s in (-1, 1):                                                                       # the ears the handle hangs in
        block(part, s * (a(LOW) + .7), LOW + 1.7, 0, .45, .7, .9, lambda *_: SPOT['white'], lambda *_: SPOT['cream'])
    return part


def handle():
    part = Part('handle')
    R, D, k, m = wide(LOW) * PAIL + 1.0, 9.2, 28, 8
    path = [np.array((R * math.cos(t), -D * math.sin(t) ** .8 if math.sin(t) > 0 else 0, 0)) for t in np.linspace(0, np.pi, k)]
    rows = []
    for i, p in enumerate(path):
        d = path[min(i + 1, k - 1)] - path[max(i - 1, 0)]
        d /= np.linalg.norm(d)
        side = np.cross(d, (0, 0, 1))
        r, ink = (.62, 'red') if abs(i - (k - 1) / 2) < 4.5 else (.26, 'white')              # a grip in the middle
        rows.append([part.put(p + r * (side * math.cos(t) + np.array((0, 0, 1)) * math.sin(t)), side * math.cos(t) + np.array((0, 0, 1)) * math.sin(t), SPOT[ink]) for t in np.linspace(0, 2 * np.pi, m, endpoint=False)])
    for a, b in zip(rows, rows[1:]):
        for i in range(m):
            j = (i + 1) % m
            part.i += [(a[i], b[i], a[j]), (b[i], b[j], a[j])]
    return part


def mound():
    part = Part('mound')
    n, rr = 56, (1, .97, .9, .8, .7, .5)
    sand = lambda x, z: ((128 + 7.6 * x) / 256, (193 + min(22, 66 * (1 - max(abs(x) / 16.4, abs(z) / 8.2)))) / 256)
    ids = []
    for r in rr:
        for i in range(n):
            t = 2 * np.pi * i / n
            x, z = 16.4 * r * math.copysign(abs(math.sin(t)) ** .7, math.sin(t)), 8.2 * r * math.copysign(abs(math.cos(t)) ** .7, math.cos(t))
            y = LOW - 1.3 + 1.75 * max(0, 1 - r ** 6) ** .6 * (1 + .14 * math.sin(t * 5) + .10 * math.sin(t * 11 + 1))
            ids.append(part.put((x, y, z), (math.sin(t) * .3, .62, .9), sand(x, z)))
    for a in range(len(rr) - 1):
        for i in range(n):
            j = (i + 1) % n
            k = a * n
            part.i += [(ids[k + i], ids[k + j], ids[k + n + i]), (ids[k + j], ids[k + n + j], ids[k + n + i])]
    return part


def flag():
    part = Part('flag')
    block(part, 0, 1.5, 0, .13, 1.9, .13, lambda *_: SPOT['white'], lambda *_: SPOT['cream'])
    for s in (1, -1):
        ids = [part.put(p, (0, .7, s), SPOT[c]) for p, c in (((.1, 3.5, .02 * s), 'r'), ((.1, 1.3, .02 * s), 'r'), ((3.7, 2.4, .02 * s), 'r'))]
        part.i += [tuple(ids) if s > 0 else tuple(ids[::-1])]
    return part


def spray(name, n, tall=.45):
    part = Part(name)
    for _ in range(n):
        x = q.uniform(-13.5, 13.5)
        B.grain(part, x, q.uniform(-tall, tall) - .02 * abs(x), q.uniform(-.5, .8), q.uniform(.12, .24), q.choice(['y', 'y', 'pale', 'r', 'b', 'g']))
    return part


def build():
    front = lambda y: deep(y)
    return [mound(), castle(0), castle(1), word('word', front), pail(), word('label', lambda y: deep(y) + 1.35), handle(), flag(), spray('spray0', 44), spray('spray1', 34, 3.2)]


# ---- five seconds, twice
T = np.arange(B.FRAMES + 1) / 60
t5 = T % 5
COME, DOWN, UP, GONE = 2.35, 2.95, 4.0, 4.55
smooth = lambda u: (lambda v: v * v * (3 - 2 * v))(np.clip(u, 0, 1))
ring_ = lambda at, f, k: np.where(t5 > at, np.exp(-(t5 - at) * k) * np.sin((t5 - at) * f), 0)


def lifted():
    """How high the pail is."""
    fall = np.clip((t5 - COME) / (DOWN - COME), 0, 1)
    rise = np.clip((t5 - UP) / (GONE - UP), 0, 1)
    y = 20 * (1 - fall ** 1.7) + 20 * rise ** 2.2
    pat = lambda a: .85 * np.sin(np.pi * np.clip((t5 - a) / .2, 0, 1))
    return np.where(t5 < COME, 20, np.where(t5 > GONE, 20, y + pat(DOWN + .02) * .5 + pat(DOWN + .62)))


def twist():
    return np.radians(3.6) * np.sin(np.pi * 2 * np.clip((t5 - DOWN - .24) / .36, 0, 1)) + np.radians(5) * np.clip((t5 - UP) / .5, 0, 1) * (t5 < GONE)


def motion(name):
    """x, y, z, tilt, yaw"""
    o = np.zeros_like(T)
    away = lambda on, y: np.where(on, y, B.AWAY)
    mid = (DOWN + UP) / 2
    if name.startswith('castle'):
        first = (T < mid) | (T >= 5 + mid)
        return o, away(first == (name[-1] == '0'), 0), o, o, o
    y = lifted()
    if name in ('pail', 'label'):
        return o, np.where(y >= 20, B.AWAY, y), o, o, twist()
    if name == 'handle':
        # down on the sand in front while the pail stands
        # it is longer than the pail is deep, so it slides down the castle's front instead of through it
        lean, rest = np.radians(-54), np.radians(-88)
        swing = np.where(t5 < UP, lean + (rest - lean) * smooth((t5 - DOWN + .12) / .16) + .16 * np.abs(ring_(DOWN + .04, 22, 7)), rest + (lean - rest) * smooth((t5 - UP) / .3))
        h = LOW + 1.7
        return o, np.where(y >= 20, B.AWAY, y + h), o, swing, twist()
    if name == 'flag':
        # plucked out just before the pail comes, dropped back in when it has gone
        out = np.clip((t5 - 2.05) / .4, 0, 1)
        back = np.clip((t5 - 4.62) / .3, 0, 1)
        y = np.where(t5 < 2.05, 0, np.where(t5 < 4.62, 16 * out ** 2 - .6 * np.sin(np.pi * np.clip((t5 - 1.95) / .2, 0, 1)), 16 * (1 - back ** 1.8)))
        flap = .30 * np.sin(2 * np.pi * T * .8) + .12 * np.sin(2 * np.pi * T * 2.2)
        since = np.where(t5 >= 4.92, t5 - 4.92, t5 + .08)
        return o + 6.7, y + TOP + .2, o - .4, .22 * np.exp(-since * 5) * np.sin(since * 26), flap - .15
    if name == 'spray0':                                                                    # pressed out from under the rim
        t = t5 - DOWN
        return o, away((t >= 0) & (t < .5), LOW + .3 + 9 * t - 26 * t * t), 6 + 5 * np.clip(t, 0, .5), o, o
    if name == 'spray1':                                                                    # crumbs that come off the pail
        t = t5 - UP - .12
        return o, away((t >= 0) & (t < .62), -1.0 + 3 * t - 24 * t * t), o + 5.6, o, o
    return o, o, o, o, o


def tracks(name):
    x, y, z, tilt, yaw = motion(name)
    sway = np.radians(9) * np.sin(2 * np.pi * T / 5 + .6)                                   # the whole of it turns a little, to show that it is solid
    a = 2 * np.pi * np.arange(B.FRAMES + 1) / B.FRAMES + sway
    return {'pos_x': x * np.cos(a) + z * np.sin(a), 'pos_y': y, 'pos_z': -x * np.sin(a) + z * np.cos(a), 'rot_x': tilt, 'rot_y': yaw + a, 'rot_z': np.zeros_like(a)}


def data():
    M, C = {}, {}
    tex = picture()
    for p in build():
        a = p.arrays()
        M[p.name] = tuple(v.astype(float) for v in a[:3]) + (a[3],)
        C[p.name] = {c: list(zip(*B.keys(v, .012 if c[0] == 'p' else .004))) for c, v in tracks(p.name).items()}
    points, tris, count = sum(len(m[0]) for m in M.values()), sum(len(m[3]) for m in M.values()), sum(len(k[0]) for c in C.values() for k in c.values())
    print('castle3d: %d parts, %d points, %d triangles, %d keys; about %d of %d bytes with a full-colour picture' % (len(M), points, tris, count, points * 32 + tris * 6 + count * 8 + 256 * 256 * 3 + 9000, B.LIMIT))
    return M, C, np.array(tex)


if __name__ == '__main__':
    from multiprocessing import Pool
    out, step = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 2
    os.makedirs(out, exist_ok=True)
    M, C, tex = data()
    fr = [int(v) for v in sys.argv[3].split(',')] if len(sys.argv) > 3 else range(0, B.FRAMES, step)
    with Pool(8) as pool:
        for i, im in enumerate(pool.imap(B.shot, [(M, C, tex, f, 2) for f in fr])):
            Image.fromarray(im).save('%s/%03d.png' % (out, i))
