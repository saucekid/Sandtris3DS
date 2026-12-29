"""The HOME Menu's 3D logo: meta/banner.cgfx, which plays one move of the game every ten seconds.

SAND stands on TRIS over a heap. Every letter is a tank with its own colour of sand. The columns spin one after another
and come round all yellow, so one colour reaches from wall to wall: it clears, pours down into the heap, and the
columns swing back to their own colours.

    python tools/banner3d.py --pycgfx DIR [--look DIR] [--gif]

DIR is a checkout of github.com/skyfloogle/pycgfx (MIT); its Python needs gltflib, numpy and pillow. --look also draws
the finished model the way the menu frames it, from the converted meshes and tracks. The result is kept in git, so a
normal build needs none of this.

What the HOME Menu asks for, from ports that were tried on a console:
- at most 512 KB, model and animation both called COMMON. One of 505,848 bytes crashed (1.2.6), one of 474,744 did not (1.2.5): stay below that;
- every mesh names its bone, and every name is found through its table's tree. pycgfx leaves the first out, and that alone has crashed
  the menu (ankushKun/3dsDL, daaaaavia/CBC-for-YANBF);
- rigid meshes, each on a bone with tracks for place, turn and size. Nothing shrinks to nearly nothing. Few of them: logos that are known
  to work have up to about 16, while up to 8,500 triangles in one mesh are fine (Ryan3DSMods/Sims3DS). Where more has to move, up to seven
  bones share a mesh and every corner belongs to one of them (pokeplatinum-3ds);
- pictures on a multiple of 128 bytes;
- the menu turns a banner once every 10 s about the vertical through the origin. One bone without a mesh, "turn", goes the other way and
  carries everything else (as in GabeSud0/pokeplatinum-3ds, seen on a New 3DS XL).
- the menu's light dims a lit logo a great deal, so the colours come straight from the picture;
- the menu cuts everything off along an oval that touches the four edges of the screen, and shows the theme wherever the logo has nothing.
checked() refuses a file that breaks one of these.
Only movement and rotation are animated. A part that should be gone waits below the picture.
"""
import argparse
import base64
import io
import json
import math
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import font  # noqa: E402

RED, YELLOW, BLUE, GREEN = (255, 90, 66), (255, 200, 40), (66, 116, 255), (60, 208, 92)
LIMIT, FRAMES, AWAY = 474744, 600, -40.0
PX, TALL = 96, 5.7                      # a letter's height in samples and in the scene
UNIT = TALL / PX
RIM, WIDE, WEIGHT = 7.2, .84, .27      # enamel round the sand (samples), letter width, stroke
HALF, DEEP, BEVEL = .95, .5, .21        # half the thickness, how far the sand sits back, the rounded edge
COLUMN, ROWS = 6.15, (4.75, -1.95)
WORD = ('SAND', 'TRIS')
FLOOR = -6.5                            # where the heap's crest is
q = np.random.default_rng(11)

font.G['I'] = (.6, [('L', .5, 0, .5, 1), ('L', 0, 0, 1, 0), ('L', 0, 1, 1, 1)], [('h', .5)])   # with bars, to fill its column


# ---- outlines
def distance(mask):
    """Signed distance to the edge of a mask, in samples, positive outside."""
    edge = np.zeros_like(mask)
    edge[:, 1:] |= mask[:, 1:] != mask[:, :-1]
    edge[1:] |= mask[1:] != mask[:-1]
    e = np.argwhere(edge).astype('f4') - .5
    yy, xx = np.mgrid[0:mask.shape[0], 0:mask.shape[1]]
    p = np.stack([yy.ravel(), xx.ravel()], 1).astype('f4')
    d = np.concatenate([np.sqrt(((k[:, None] - e[None]) ** 2).sum(-1).min(1)) for k in np.array_split(p, 40)])
    return np.where(mask.ravel(), -d, d).reshape(mask.shape)


def soften(f):
    for _ in range(2):
        f = (np.roll(f, 1, 0) + 2 * f + np.roll(f, -1, 0)) / 4
        f = (np.roll(f, 1, 1) + 2 * f + np.roll(f, -1, 1)) / 4
    return f


def loops(f, level):
    """Closed curves where f crosses level, as (x, y) arrays, y down, with the low side always on the same hand."""
    f = f - level
    step = {}
    lo = f < 0
    h, w = f.shape
    for y, x in np.argwhere((lo[:-1, :-1].astype(int) + lo[1:, :-1] + lo[:-1, 1:] + lo[1:, 1:]) % 4 != 0):
        c = [(y, x), (y, x + 1), (y + 1, x + 1), (y + 1, x)]
        cross = []
        for a, b in zip(c, c[1:] + c[:1]):
            if lo[a] != lo[b]:
                t = f[a] / (f[a] - f[b])
                cross.append((lo[a], (min(a, b), max(a, b)), (a[1] + t * (b[1] - a[1]), a[0] + t * (b[0] - a[0]))))
        for k, (out, key, p) in enumerate(cross):
            if out:                                          # leaves the low side here, comes back at the next crossing
                step[key] = (cross[(k + 1) % len(cross)][1], p)
    found = []
    while step:
        key = next(iter(step))
        run = []
        while key in step:
            key, p = step.pop(key)
            run.append(p)
        if len(run) > 8:
            found.append(thin(np.array(run), .3))
    return found


def thin(p, eps):
    def part(a, b):
        if b - a < 2:
            return []
        s, d = p[a], p[b % len(p)] - p[a]
        n = math.hypot(*d) or 1e-9
        off = np.abs(d[0] * (p[a + 1:b, 1] - s[1]) - d[1] * (p[a + 1:b, 0] - s[0])) / n
        i = int(off.argmax())
        if off[i] <= eps:
            return []
        i += a + 1
        return part(a, i) + [i] + part(i, b)
    far = int(np.hypot(*(p - p[0]).T).argmax())
    return p[[0] + part(0, far) + [far] + part(far, len(p))]


def area(p):
    n = np.roll(p, -1, 0)
    return float((p[:, 0] * n[:, 1] - n[:, 0] * p[:, 1]).sum() / 2)


def within(p, ring):
    a, b = ring, np.roll(ring, -1, 0)
    c = (a[:, 1] > p[1]) != (b[:, 1] > p[1])
    a, b = a[c], b[c]
    return bool((a[:, 0] + (p[1] - a[:, 1]) / (b[:, 1] - a[:, 1]) * (b[:, 0] - a[:, 0]) > p[0]).sum() % 2)


def cross(o, a, b):
    return (a[..., 0] - o[..., 0]) * (b[..., 1] - o[..., 1]) - (a[..., 1] - o[..., 1]) * (b[..., 0] - o[..., 0])


def fill(outer, holes):
    """Triangles of a polygon with holes, by cutting ears. Points come back as outer followed by the holes."""
    if area(outer) < 0:
        raise ValueError('outline the wrong way round')
    pts = np.vstack([outer] + holes)
    ring = list(range(len(outer)))
    at = len(outer)
    todo = []
    for h in holes:
        todo.append([at + k for k in range(len(h))])
        at += len(h)
    edges = [(a, b) for r in [ring] + todo for a, b in zip(r, r[1:] + r[:1])]
    for h in sorted(todo, key=lambda r: -pts[r][:, 0].max()):
        k = max(range(len(h)), key=lambda i: pts[h[i]][0])
        p = pts[h[k]]
        ea, eb = pts[[e[0] for e in edges]], pts[[e[1] for e in edges]]
        for j in np.hypot(*(pts[ring] - p).T).argsort():
            r = pts[ring[j]]
            s1, s2 = cross(p[None], r[None], ea), cross(p[None], r[None], eb)
            s3, s4 = cross(ea, eb, p[None]), cross(ea, eb, r[None])
            if not ((s1 * s2 < -1e-9) & (s3 * s4 < -1e-9)).any():
                break
        ring = ring[:j + 1] + h[k:] + h[:k + 1] + ring[j:]
        edges.append((h[k], ring[j]))
    out, i, idle = [], 0, 0
    while len(ring) > 3:
        n = len(ring)
        a, b, c = ring[i % n], ring[(i + 1) % n], ring[(i + 2) % n]
        good = cross(pts[a], pts[b], pts[c]) > 1e-7
        if good:
            o = pts[[v for v in ring if v not in (a, b, c)]]
            if len(o):
                far = np.abs(o[:, None] - pts[[a, b, c]][None]).max(-1).min(1) > 1e-7
                good = not ((cross(pts[a][None], pts[b][None], o) >= 0) & (cross(pts[b][None], pts[c][None], o) >= 0) &
                            (cross(pts[c][None], pts[a][None], o) >= 0) & far).any()
        if good or idle > n:
            if good:
                out.append((a, b, c))
            ring.pop((i + 1) % n)
            idle = 0
        else:
            i, idle = i + 1, idle + 1
        i %= len(ring)
    return pts, out + [tuple(ring)]


def regions(curves):
    """(outline, holes) pairs, outlines with positive area."""
    curves = [c for c in curves if abs(area(c)) > 6]
    s = np.sign(area(max(curves, key=lambda c: abs(area(c)))))
    curves = [c if s > 0 else c[::-1] for c in curves]
    rings = [(c, []) for c in curves if area(c) > 0]
    for c in curves:
        if area(c) < 0:
            home = [r for r in rings if within(c[0], r[0])]
            min(home, key=lambda r: area(r[0]))[1].append(c)
    return rings


# ---- the picture on the model: sand for eight letters, yellow sand, the heap's layers, plain colours
def grains(h, w):
    return q.choice((.8, .9, 1, 1, 1, 1.07, 1.13), (h, w, 1))


def surface(w, k, high):
    x = np.arange(w)
    return high + 4 * np.sin(x / 11 + k * 1.9) + 2.5 * np.sin(x / 4.7 + k) + np.abs(x - w * (.25 + .5 * (k % 3) / 2)) * .1


PLAIN = {'white': (250, 252, 246), 'cream': (214, 226, 220), 'red': (232, 58, 44), 'dark': (150, 26, 30), 'deep': (18, 44, 84),
         'shade': (34, 84, 128), 'r': RED, 'y': YELLOW, 'b': BLUE, 'g': GREEN, 'pale': (255, 232, 140), 'star': (255, 255, 255),
         'side': (116, 186, 194)}
SPOT = {n: ((8 + 16 * (k % 8)) / 256, (224 + 16 * (k // 8)) / 256) for k, n in enumerate(PLAIN)}
OWN = (RED, BLUE, GREEN, BLUE), (GREEN, RED, BLUE, RED)
NEXT = (BLUE, GREEN, RED, GREEN), (BLUE, GREEN, RED, GREEN)


def picture():
    im = np.zeros((256, 256, 3))
    back = np.array(PLAIN['deep'], float)
    for r in range(2):
        for c in range(4):
            tile = np.ones((80, 64, 1)) * back
            y = np.arange(80)[:, None]
            tile[(y % 16 == 0)[:, 0]] *= 1.35                                         # the tank's tiles, where no sand is
            tile[:, ::16] *= 1.35
            top, low = surface(64, r * 4 + c, 13), surface(64, r * 4 + c + 3, 58)
            sand = np.where((y > low)[..., None], np.array(NEXT[r][c]), np.array(OWN[r][c])) * grains(80, 64)
            sand = np.where((y < top + 2.5)[..., None], sand * .7 + 77, sand)         # lit along its surface
            im[r * 80:r * 80 + 80, c * 64:c * 64 + 64] = np.where((y > top)[..., None], sand, tile)
    im[160:216] = np.array(YELLOW) * grains(56, 256)
    y, x = np.mgrid[0:40, 0:128]
    band = y + 2.2 * np.sin(x / 9) + 1.4 * np.sin(x / 3.7)
    ink = np.select([band < 9, band < 17, band < 24, band < 32], [np.array(k)[:, None, None] for k in ((0,), (1,), (2,), (3,))], 1)[0]
    im[216:, 128:] = np.array((YELLOW, RED, GREEN, BLUE), float)[ink.astype(int)] * grains(40, 128)
    for k, c in enumerate(PLAIN.values()):
        im[216 + 16 * (k // 8):232 + 16 * (k // 8), 16 * (k % 8):16 * (k % 8) + 16] = c
    return Image.fromarray(np.clip(im, 0, 255).astype('u1'))


# ---- parts
class Part:
    def __init__(self, name):
        self.name, self.p, self.n, self.t, self.i = name, [], [], [], []

    def put(self, p, n, t):
        n = np.array(n, float)
        self.p.append(tuple(p)), self.n.append(tuple(n / np.linalg.norm(n))), self.t.append(tuple(t))
        return len(self.p) - 1

    def arrays(self):
        return tuple(np.array(a, 'f4') for a in (self.p, self.n, self.t)) + (np.array(self.i, 'i4').reshape(-1, 3),)


def letter(ch, r, c, body, plate):
    w, strokes, breaks = font.G[ch]
    font.G[ch] = (WIDE if ch != 'I' else .66, strokes, breaks)
    pad = 12
    whole = soften(distance(font.glyph(ch, PX, False, WEIGHT, pad) > .5))
    cut = soften(distance(font.glyph(ch, PX, True, WEIGHT, pad) > .5))
    font.G[ch] = (w, strokes, breaks)
    H, W = whole.shape
    mid = np.array([(W - 1) / 2, pad + PX / 2])
    gy, gx = np.gradient(whole)
    at = lambda s, y=ROWS[r]: ((s[0] - mid[0]) * UNIT, y - (s[1] - mid[1]) * UNIT)
    own = lambda s: ((c * 64 + 2 + 60 * np.clip((s[0] - pad) / (W - 2 * pad), 0, 1)) / 256,
                     (r * 80 + 2 + 76 * np.clip((s[1] - pad) / PX, 0, 1)) / 256)
    gold = lambda s: ((c * 64 + 2 + 60 * np.clip((s[0] - pad) / (W - 2 * pad), 0, 1)) / 256,
                      (162 + 52 * np.clip((s[1] - pad) / PX, 0, 1)) / 256)

    def out(s):
        x, y = int(np.clip(round(s[0]), 0, W - 1)), int(np.clip(round(s[1]), 0, H - 1))
        d = np.array([gx[y, x], -gy[y, x]])
        return d / (np.linalg.norm(d) or 1)

    def face(part, shape, z, n, tex, turn=1):
        pts, tris = fill(*shape)
        ids = [part.put((*at(s), z), n, tex(s)) for s in pts]
        part.i += [tuple(ids[v] for v in (t if turn < 0 else t[::-1])) for t in tris]    # y is down in the samples

    def wall(part, ring, steps):
        """steps: for a point of the ring, its rows of (position, normal, colour), the first towards the viewer."""
        rows = [[part.put(*v) for v in steps(s)] for s in ring]
        for a, b in zip(rows, rows[1:] + rows[:1]):
            for k in range(len(a) - 1):
                part.i += [(a[k], b[k], a[k + 1]), (b[k], b[k + 1], a[k + 1])]

    windows = regions(loops(cut, .4))
    for outer, holes in regions(loops(whole, RIM)):
        inset = lambda ring: np.array([s - np.array([1, -1]) * out(s) * BEVEL / UNIT for s in ring])

        def edge(s):
            d, (x, y) = out(s), at(s)
            lit = 'red' if d[1] > -.3 else 'dark'
            ix, iy = x - d[0] * BEVEL, y - d[1] * BEVEL
            return [((ix, iy, HALF), (d[0] * .7, d[1] * .7, .8), SPOT['red']), ((x, y, HALF - BEVEL), (d[0], d[1], .35), SPOT[lit]),
                    ((x, y, -HALF), (d[0], d[1], 0), SPOT[lit])]
        for ring in [outer] + holes:
            wall(body, ring, edge)
        face(body, (inset(outer), [inset(h) for h in holes] + [w[0][::-1] for w in windows if within(w[0][0], outer)]), HALF, (0, .12, 1),
             lambda s: SPOT['white'])
        face(body, (outer, holes), -HALF, (0, .55, -.8), lambda s: SPOT['red'], -1)          # tilted, or it glares as it comes round
    for outer, holes in windows:
        for ring in [outer] + holes:
            wall(body, ring[::-1], lambda s: [((*at(s), HALF), (-out(s)[0], -out(s)[1], .5), SPOT['cream' if out(s)[1] < 0 else 'shade']),
                                        ((*at(s), HALF - DEEP), (-out(s)[0], -out(s)[1], .5), SPOT['shade' if out(s)[1] < 0 else 'deep'])])
        face(body, (outer, holes), HALF - DEEP, (0, .45, .9), own)
        face(plate, (outer, holes), 0, (0, .4, .9), gold)
    return [np.array(at(s)) for o, _ in windows for s in o]


def grain(part, x, y, z, size, colour):
    ids = [part.put((x + size * a, y + size * b, z + size * c), (a * .8, b * .8, abs(c) + .9), SPOT[colour])
           for a, b, c in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1))]
    r, l, u, d, f = ids
    part.i += [(f, r, u), (f, u, l), (f, l, d), (f, d, r)]                                # its back is never seen


FALLS = ((0, 0, 'r'), (3, 0, 'b'), (0, 1, 'g'), (2, 1, 'b'), (3, 1, 'r'))                  # column, row, sand: letters with a foot in the middle
PITCH = 1.6


def across(c):
    return (c - 1.5) * COLUMN


def falls(name, gold):
    """Grains in one repeat after another, so that sliding by one repeat looks like falling. The ends are inside a letter or the heap."""
    part = Part(name)
    for c, r, ink in FALLS:
        top = ROWS[r] - TALL / 2 + .15
        low = ROWS[1] + TALL / 2 - .1 if r == 0 else FLOOR - .7
        one = [(q.uniform(-.13, .13), k * PITCH / 9 + q.uniform(-.06, .06), q.uniform(-.13, .13), q.uniform(.12, .2)) for k in range(9)]
        n = 0
        while top - n * PITCH > low - PITCH * .2:
            for k, (x, y, z, s) in enumerate(one):
                yy = top - n * PITCH - y
                if yy > low - .3:
                    grain(part, across(c) + x, yy, z, s, ('y' if k % 3 else 'pale') if gold else ink)
            n += 1
    return part


def heap():
    part = Part('heap')
    xs = np.linspace(-14.6, 14.6, 45)
    zs = np.array([2.6, 2.52, 2.25, 1.75, 1.0, 0, -2.6])

    def height(x, z):
        spread = max(0, 1 - (x / 14.7) ** 2) ** .75
        h = spread * (1.75 + .16 * math.sin(x * 1.1) + .1 * math.sin(x * 2.7 + z))
        for c, r, _ in FALLS:
            if r:
                h += .62 * max(0, 1 - math.hypot(x - across(c), z * .8) / 1.9)
        return h * max(0, 1 - (z / 2.6) ** 2) ** .5
    low = FLOOR - 2.0
    ids = []
    for z in zs:
        for x in xs:
            y, e = height(x, z), .12
            n = (-(height(x + e, z) - y) / e, 1.0, -(height(x, z + e) - y) / e + .8)
            ids.append(part.put((x, low + y, z), n, ((130 + 124 * (x + 14.6) / 29.2) / 256, (252 - 34 * min(1, y / 2.4)) / 256)))
    w = len(xs)
    for a in range(len(zs) - 1):
        for b in range(w - 1):
            k = a * w + b
            part.i += [(ids[k], ids[k + 1], ids[k + w]), (ids[k + 1], ids[k + w + 1], ids[k + w])]
    return part


def star(name):
    part = Part(name)
    m = part.put((0, 0, .08), (0, .5, .8), SPOT['star'])
    ring = [part.put((s * math.sin(k * math.pi / 4), s * math.cos(k * math.pi / 4), 0), (0, .5, .8), SPOT['star' if k % 2 else 'pale'])
            for k, s in enumerate((1.25, .24, .85, .24) * 2)]
    part.i += [(m, ring[(k + 1) % 8], ring[k]) for k in range(8)]
    return part


# ---- the ten seconds
T = np.arange(FRAMES + 1) / 60
OFF, BACK, SPIN = 2.0, 6.7, 1.15          # when the first column starts to turn, when it turns back, how long a turn takes
LAG = .24
JOIN = OFF + 3 * LAG + SPIN               # the last column has come round: one colour from wall to wall


def ease(u):
    """0 to 1 with a small wind-up and a swing past the end."""
    u = np.clip(u, 0, 1)
    s = u * u * (3 - 2 * u)
    return s - .05 * np.sin(np.pi * np.clip(u / .3, 0, 1)) + .05 * np.sin(np.pi * np.clip((u - .72) / .28, 0, 1))


def bump(t0, long):
    u = np.clip((T - t0) / long, 0, 1)
    return np.sin(np.pi * u)


def motion(name):
    """x, y, z, turn about x, turn about y at every frame, as seen in the menu."""
    z0 = np.zeros_like(T)
    if name[:-1] in ('column', 'gold'):
        c = int(name[-1])
        turn = ease((T - OFF - c * LAG) / SPIN) - ease((T - BACK - (3 - c) * LAG) / SPIN)
        rock = np.radians(9) * np.sin(2 * np.pi * (T / 5 - c * .09))
        yaw = 2 * np.pi * turn + rock
        y = .10 * np.sin(2 * np.pi * (T / 5 * 2 - c * .16)) + .75 * bump(JOIN + .05 + c * .1, .42)
        tilt = np.radians(3) * np.sin(2 * np.pi * (T / 5 - c * .13 + .2)) - np.radians(7) * bump(JOIN + .02 + c * .1, .5)
        if name[0] == 'c':
            return across(c) + z0, y, z0, tilt, yaw
        mid = SPIN * .5
        on = (T >= OFF + c * LAG + mid) & (T < BACK + (3 - c) * LAG + mid)                # changed while its back is turned
        push = np.where(on, HALF - DEEP + .1, -.3)
        return (across(c) + push * np.sin(yaw) * np.cos(tilt), y - push * np.sin(tilt), push * np.cos(yaw) * np.cos(tilt), tilt, yaw)
    if name in ('falls', 'goldfalls'):
        gold = (T >= JOIN - .1) & (T < BACK + .2)
        speed = 5                                                                           # repeats a second
        y = -PITCH * ((T * speed) % 1)
        return z0, np.where(gold == (name[0] == 'g'), y, AWAY), z0, z0, z0
    if name.startswith('burst'):
        k = int(name[-1])
        t = T - (JOIN + .28 + k * .2)
        y = 1.6 * t - 11 * t * t
        return z0, np.where((t >= 0) & (y > (-13.5 if k == 0 else -7)), y, AWAY), np.where(t > 0, .5 * np.clip(t, 0, 1), 0), z0, z0
    if name.startswith('star'):
        x, y, yaw = z0.copy(), z0 + AWAY, z0.copy()
        k0 = int(name[-1])
        for k, (sx, sy) in enumerate(GLINTS):
            if k % 2 != k0:
                continue
            u = (T - (JOIN - .05 + k * .13)) / .5
            on = (u >= 0) & (u <= 1)
            x[on], y[on], yaw[on] = sx, sy, (np.pi * .5 * (1 - 2 * u) ** 3)[on]
        return x, y, z0 + 1.7, z0, yaw
    return z0, z0, z0, z0, z0


GLINTS = [(across(0) - 1.9, 7.4), (across(0) + 1.8, 1.2), (across(1) + .2, 7.6), (across(2) - 1.9, .9), (across(2) + 1.9, 7.3), (across(3) + 2.0, 1.1),
          (across(3) + 1.6, 7.2)]


def tracks(name):
    """The same for the bones. "turn" carries them all against the menu's own turn."""
    if name == 'turn':
        return {'rot_y': 2 * np.pi * np.arange(FRAMES + 1) / FRAMES}
    x, y, z, tilt, yaw = motion(name)
    return {'pos_x': x, 'pos_y': y, 'pos_z': z, 'rot_x': tilt, 'rot_y': yaw, 'rot_z': np.zeros(FRAMES + 1)}


def keys(v, eps):
    """The fewest frames that give v back within eps on straight lines."""
    keep, todo = {0, FRAMES}, [(0, FRAMES)]
    while todo:
        a, b = todo.pop()
        if b - a < 2:
            continue
        f = np.arange(a + 1, b)
        off = np.abs(v[a] + (v[b] - v[a]) * (f - a) / (b - a) - v[f])
        k = int(off.argmax())
        if off[k] > eps:
            keep.add(a + 1 + k)
            todo += [(a, a + 1 + k), (a + 1 + k, b)]
    return [(float(f), float(v[f])) for f in sorted(keep)]


def build():
    parts, windows = [], []
    for c in range(4):
        body, plate = Part('column%d' % c), Part('gold%d' % c)
        for r in range(2):
            windows += [(across(c) + p[0], p[1]) for p in letter(WORD[r][c], r, c, body, plate)]
        parts += [body, plate]
    parts += [heap(), falls('falls', False), falls('goldfalls', True)]
    spots = np.array(windows)
    for k in range(3):
        part = Part('burst%d' % k)
        own = spots[spots[:, 1] > 1.4] if k == 0 else spots[spots[:, 1] < 1.4]
        for x, y in own[q.choice(len(own), 46, replace=False)]:
            grain(part, x + q.uniform(-.2, .2), y + q.uniform(-.2, .2), HALF + q.uniform(.1, .5), q.uniform(.1, .2), q.choice(['y', 'y', 'pale']))
        parts.append(part)
    return parts + [star('star0'), star('star1')]


# ---- out through pycgfx
def gltf(parts, tex, groups=None):
    """groups: lists of up to seven parts that share a mesh. Without them each part is a mesh."""
    buf, views, accs = bytearray(), [], []

    def acc(a, kind, ctype=5126, target=None):
        while len(buf) % 4:
            buf.append(0)
        views.append({'buffer': 0, 'byteOffset': len(buf), 'byteLength': a.nbytes, **({'target': target} if target else {})})
        buf.extend(a.tobytes())
        accs.append({'bufferView': len(views) - 1, 'componentType': ctype, 'count': len(a), 'type': kind,
                     'min': np.atleast_1d(a.min(0)).tolist(), 'max': np.atleast_1d(a.max(0)).tolist()})
        return len(accs) - 1
    ti = acc(np.array([0, FRAMES / 60], 'f4'), 'SCALAR')
    size = acc(np.ones((2, 3), 'f4'), 'VEC3')
    still, level = acc(np.zeros((2, 3), 'f4'), 'VEC3'), acc(np.array([[0, 0, 0, 1]] * 2, 'f4'), 'VEC4')
    meshes, channels = [], [{'sampler': 1, 'target': {'node': 0, 'path': 'rotation'}}]
    nodes = [{'name': 'turn', 'rotation': [0, .02, 0, .9998], 'children': list(range(1, len(parts) + 1))}]
    skins = []

    def mesh(name, p, n, t, i, more={}):
        assert len(p) < 65536
        meshes.append({'name': name, 'primitives': [{'attributes': {
            'POSITION': acc(p, 'VEC3', target=34962), 'NORMAL': acc(n, 'VEC3', target=34962), 'TEXCOORD_0': acc(t, 'VEC2', target=34962), **more},
            'indices': acc(i.astype('u2').ravel(), 'SCALAR', 5123, 34963), 'material': 0}]})
        return len(meshes) - 1
    for k, part in enumerate(parts):
        # a place that is not zero: pycgfx marks a zero as fixed. The tracks below replace it
        nodes.append({'name': part.name, **({} if groups and any(part in g for g in groups) else {'mesh': mesh(part.name, *part.arrays())}), 'translation': [.01, .01, .01], 'rotation': [0, .02, 0, .9998]})
        channels += [{'sampler': i, 'target': {'node': k + 1, 'path': c}} for i, c in enumerate(('translation', 'rotation', 'scale'))]
    for g, group in enumerate(groups or []):
        assert len(group) <= 7
        a = [part.arrays() for part in group]
        at = np.cumsum([0] + [len(v[0]) for v in a])
        joint = np.zeros((at[-1], 4), 'u1')
        for k in range(len(group)):
            joint[at[k]:at[k + 1], 0] = k
        more = {'JOINTS_0': acc(joint, 'VEC4', 5121), 'WEIGHTS_0': acc(np.tile(np.array([1, 0, 0, 0], 'f4'), (at[-1], 1)), 'VEC4')}
        skins.append({'joints': [1 + parts.index(part) for part in group], 'inverseBindMatrices': acc(np.tile(np.eye(4, dtype='f4').ravel(), (len(group), 1)), 'MAT4')})
        nodes.append({'name': 'group%d' % g, 'skin': g, 'mesh': mesh('group%d' % g, *(np.concatenate([v[c] for v in a]) for c in range(3)),
                      np.concatenate([v[3] + at[k] for k, v in enumerate(a)]), more)})
        nodes[0]['children'].append(len(nodes) - 1)
    png = io.BytesIO()
    tex.save(png, 'PNG')
    data = lambda b: 'data:application/octet-stream;base64,' + base64.b64encode(bytes(b)).decode()
    return {'asset': {'version': '2.0'}, 'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': nodes, 'meshes': meshes, **({'skins': skins} if skins else {}),
            'materials': [{'name': 'tank', 'doubleSided': False, 'pbrMetallicRoughness': {
                'baseColorTexture': {'index': 0}, 'metallicFactor': 0, 'roughnessFactor': .5}}],
            'textures': [{'source': 0}], 'images': [{'name': 'tank', 'uri': data(png.getvalue())}], 'samplers': [], 'accessors': accs,
            'bufferViews': views, 'buffers': [{'byteLength': len(buf), 'uri': data(buf)}],
            'animations': [{'name': 'move', 'samplers': [{'input': ti, 'output': o, 'interpolation': 'LINEAR'} for o in (still, level, size)],
                            'channels': channels}]}


def straight(table):
    """The HOME Menu of a real console freezes on a picture that does not start on a multiple of 128 bytes; pycgfx only sees to 16.
    Found by gReeD034 with eleven banners on a New 3DS XL: github.com/skyfloogle/pycgfx/issues/2"""
    def correct(s):
        return s.encode() + b'\0' if isinstance(s, str) else bytes(s) + b'\0' * (-len(s) % 128)

    def prepare(self, offset):
        self.offset = offset
        self.padding = (120 - offset - self.total) % 128               # what follows has a head of eight bytes
        self.total += self.padding
        return offset + self.total
    table.correct, table.prepare = staticmethod(correct), prepare


def pictures(raw):
    """Where the pictures of a finished file start."""
    at, out = raw.find(b'TXOB'), []
    while at >= 0:
        v = np.frombuffer(raw, '<u4', 19, at - 4)
        if v[0] == 0x20000011:
            out.append(at - 4 + 72 + int(v[18]))
        at = raw.find(b'TXOB', at + 4)
    return out


def lost(table):
    """Names the console would not find: it goes down the table's tree by the bits of the name."""
    nodes, out = table.dict.nodes, []

    def bit(name, k):
        name = name.encode()
        return k // 8 < len(name) and name[k // 8] >> (k & 7) & 1
    ref = lambda k: float('inf') if k == 0 else nodes[k].refbit
    for n in nodes[1:]:
        a, b = 0, nodes[0].left_index
        while ref(a) > ref(b):
            a, b = b, nodes[b].right_index if bit(n.name, nodes[b].refbit) else nodes[b].left_index
        if nodes[b] is not n:
            out.append(n.name)
    return out


def checked(cg, raw):
    """What logos that froze a real HOME Menu had wrong."""
    model, anim = cg.data.models['COMMON'], cg.data.skeletal_animations['COMMON'].member_animations_data
    bones = list(model.skeleton.bones)
    meshes = model.meshes.data.contents
    for table in (cg.data.models, cg.data.textures, cg.data.lookup_tables, cg.data.lights, cg.data.scenes, cg.data.skeletal_animations, model.skeleton.bones,
                  model.materials, model.animation_group_descriptions, anim, *(model.animation_group_descriptions[k].members for k in model.animation_group_descriptions)):
        assert not lost(table), ('not found by name', lost(table))
    assert len({m.name for m in meshes}) == len(meshes) and all(m.mesh_node_name in bones for m in meshes), 'a mesh without its bone'
    for m in meshes:
        s = model.shapes.data.contents[m.shape_index]
        p = s.primitive_sets.data.contents[0]
        uses = p.related_bones.data.contents
        assert bones[uses[0]] == m.mesh_node_name
        streams = s.vertex_attributes.data.contents
        n = {len(v.vertex_stream_data) // (4 if v.format_type == 5126 else 1) // v.components_count for v in streams}
        if len(streams) == 3:
            assert p.skinning_mode == 0 and len(uses) == 1
        else:
            of = np.frombuffer(bytes(streams[3].vertex_stream_data), 'u1').reshape(-1, 4)
            assert p.skinning_mode == 2 and len(uses) <= 8 and of[:, 0].min() == 1 and of[:, 0].max() == len(uses) - 1, (m.name, 'a corner without its bone')
            assert (np.frombuffer(bytes(streams[4].vertex_stream_data), 'f4').reshape(-1, 4) == (1, 0, 0, 0)).all()
        faces = np.frombuffer(bytes(p.primitives.data.contents[0].index_streams.data.contents[0].face_data), 'u2')
        assert len(n) == 1 and faces.max() < min(n) and len(faces) % 3 == 0, (m.name, 'a corner that is not there')
        assert all(np.isfinite(np.frombuffer(bytes(v.vertex_stream_data), 'f4')).all() for v in streams if v.format_type == 5126)
    for name in anim:
        for c in ('pos_x', 'pos_y', 'pos_z', 'rot_x', 'rot_y', 'rot_z', 'scale_x', 'scale_y', 'scale_z'):
            curve = getattr(anim[name], c)
            if name == 'turn' and c[:3] != 'rot':
                continue
            f = [k.frame for k in curve.segments[0].keys]
            assert f[0] == 0 and f[-1] == FRAMES and all(b - a >= 1 for a, b in zip(f, f[1:])), (name, c, f[:3], f[-3:])
            assert c[0] != 's' or min(k.value for k in curve.segments[0].keys) > .3
    where = pictures(raw)
    assert where and not any(w % 128 for w in where), where
    if len(raw) > LIMIT:
        raise SystemExit('banner3d: %d bytes, the HOME Menu takes %d' % (len(raw), LIMIT))
    print('checked: %d bones, %d meshes, every name found' % (len(bones), len(meshes)))


def convert(parts, tex, pycgfx, work, groups=None):
    sys.path.insert(0, pycgfx)
    sys.dont_write_bytecode = True
    import gltflib
    import main as conv
    from cgfx.canm import StepLinear64Key
    from cgfx.shared import ColorFloat, StringTable
    straight(StringTable)
    path = os.path.join(work, 'banner.gltf')
    with open(path, 'w') as f:
        json.dump(gltf(parts, tex, groups), f)
    cg = conv.convert_gltf(gltflib.GLTF.load(path, load_file_resources=True))
    colour = cg.data.models['COMMON'].materials['tank'].material_color
    # Lit by the menu the logo was far too dark on a console (1.2.5), and its light is not ours to set. So it glows by itself: that alone is full
    # light, and the picture comes out as it is. Only numbers: 1.2.6 rewired how the colours are mixed, was bigger as well, and crashed the menu
    colour.emission = colour.ambient = colour.diffuse = ColorFloat(1, 1, 1, 1)
    colour.specular = [ColorFloat(0, 0, 0, 0), ColorFloat(0, 0, 0, 0)]
    model = cg.data.models['COMMON']
    model.skeleton.bones.dict.regenerate()
    bones = list(model.skeleton.bones)
    for m in model.meshes.data.contents:
        shape = model.shapes.data.contents[m.shape_index]
        m.mesh_node_name = bones[shape.primitive_sets.data.contents[0].related_bones.data.contents[0]]
        m.name = shape.name = m.mesh_node_name + '_tank'
    anim = cg.data.skeletal_animations['COMMON']
    count = 0
    for name in anim.member_animations_data:
        bone = anim.member_animations_data[name]
        for channel, v in tracks(name).items():
            k = keys(v, .012 if channel[0] == 'p' else .004)
            curve = getattr(bone, channel)
            curve.start_frame = curve.segments[0].start_frame = 0.0
            curve.end_frame = curve.segments[0].end_frame = float(FRAMES)
            curve.segments[0].keys = [StepLinear64Key(*p) for p in k]
            count += len(k)
    raw = conv.write(cg)
    checked(cg, raw)
    return cg, raw, count


# ---- a look at it: the converted meshes and tracks, turned by the menu, through the menu's camera
def shot(args):
    meshes, curves, tex, frame, scale = args
    W, H = 400 * scale, 240 * scale
    im = np.ones((H, W, 3)) * np.linspace(238, 214, H)[:, None, None]
    depth = np.full((H, W), 1e9)
    a = np.interp(frame, *curves['turn']['rot_y']) - 2 * np.pi * frame / FRAMES
    ry = lambda t: np.array([[math.cos(t), 0, math.sin(t)], [0, 1, 0], [-math.sin(t), 0, math.cos(t)]])
    rx = lambda t: np.array([[1, 0, 0], [0, math.cos(t), -math.sin(t)], [0, math.sin(t), math.cos(t)]])
    f = 1 / math.tan(math.radians(15)) * H / 2
    for name, (p, n, t, tri) in meshes.items():
        v = {c: np.interp(frame, *k) for c, k in curves[name].items()}
        m = ry(a) @ ry(v['rot_y']) @ rx(v['rot_x'])
        p = p @ m.T + ry(a) @ np.array([v['pos_x'], v['pos_y'], v['pos_z']])
        d = 44.786 - p[:, 2]
        sx, sy = W / 2 + p[:, 0] / d * f, H / 2 - (p[:, 1] - 1) / d * f
        for i in tri:
            x, y = sx[i], sy[i]
            det = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0])
            if det >= -1e-9:
                continue                                     # turned away
            x0, x1, y0, y1 = max(0, math.floor(x.min())), min(W, math.ceil(x.max()) + 1), max(0, math.floor(y.min())), min(H, math.ceil(y.max()) + 1)
            if x0 >= x1 or y0 >= y1:
                continue
            yy, xx = np.mgrid[y0:y1, x0:x1] + .5
            b1 = ((xx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (yy - y[0])) / det
            b2 = ((x[1] - x[0]) * (yy - y[0]) - (xx - x[0]) * (y[1] - y[0])) / det
            b = np.stack([1 - b1 - b2, b1, b2], -1)
            z = 1 / (b @ (1 / d[i]))                             # what is linear on the screen is one over the distance
            on = (b >= -1e-6).all(-1) & (z < depth[y0:y1, x0:x1])
            if not on.any():
                continue
            b = b[on] / d[i] * z[on][:, None]
            uv = b @ t[i] * 256
            c = tex[np.clip(uv[:, 1], 0, 255).astype(int), np.clip(uv[:, 0], 0, 255).astype(int)].astype(float)
            depth[y0:y1, x0:x1][on] = z[on]
            im[y0:y1, x0:x1][on] = np.minimum(c, 255)
    # the menu cuts a banner off along an oval that touches the four edges of the screen: measured on a photo of a New 3DS XL
    yy, xx = np.mgrid[0:H, 0:W] + .5
    off = ((xx * 2 / W - 1) ** 2 + (yy * 2 / H - 1) ** 2 > 1) & (depth < 1e9)
    im[off] = im[off] * .25 + np.array((255, 0, 200)) * .75                       # pink: lost on the console
    return np.clip(im, 0, 255).astype('u1')


def converted(cg):
    """Meshes and tracks read back out of what was converted."""
    model = cg.data.models['COMMON']
    bones = list(model.skeleton.bones)
    meshes, curves = {}, {}
    for m in model.meshes.data.contents:
        shape = model.shapes.data.contents[m.shape_index]
        a = [np.frombuffer(bytes(v.vertex_stream_data), 'f4' if v.format_type == 5126 else 'u1').reshape(-1, v.components_count)
             for v in shape.vertex_attributes.data.contents]
        uses = shape.primitive_sets.data.contents[0].related_bones.data.contents
        s = shape.primitive_sets.data.contents[0].primitives.data.contents[0].index_streams.data.contents[0]
        tri = np.frombuffer(bytes(s.face_data), 'u2').reshape(-1, 3)
        if len(a) == 3:
            meshes[m.mesh_node_name] = (a[0], a[1], a[2], tri)
        else:
            for k in range(1, len(uses)):
                meshes[bones[uses[k]]] = (a[0], a[1], a[2], tri[a[3][tri[:, 0], 0] == k])
    anim = cg.data.skeletal_animations['COMMON'].member_animations_data
    for name in anim:
        curves[name] = {c: list(zip(*((k.frame, k.value) for k in getattr(anim[name], c).segments[0].keys)))
                        for c in (('rot_y',) if name == 'turn' else ('pos_x', 'pos_y', 'pos_z', 'rot_x', 'rot_y', 'rot_z'))}
    return meshes, curves


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--pycgfx', required=True)
    ap.add_argument('--look')
    ap.add_argument('--gif', action='store_true')
    a = ap.parse_args()
    tex, parts = picture(), build()
    work = os.path.join(HERE, '..', 'obj')
    os.makedirs(work, exist_ok=True)
    cg, raw, count = convert(parts, tex, os.path.abspath(a.pycgfx), work)
    with open(os.path.join(HERE, '..', 'meta', 'banner.cgfx'), 'wb') as f:
        f.write(raw)
    print('banner3d: %d parts, %d points, %d triangles, %d keys, %d of %d bytes' % (
        len(parts), sum(len(p.p) for p in parts), sum(len(p.i) for p in parts), count, len(raw), LIMIT))
    if a.look:
        from multiprocessing import Pool
        os.makedirs(a.look, exist_ok=True)
        meshes, curves = converted(cg)
        px = np.array(tex)
        with Pool(8) as pool:
            s = pool.map(shot, [(meshes, curves, px, int(t * 60), 2) for t in (0, 2.45, 2.75, 3.3, 3.95, 4.15, 4.5, 4.9, 7.3)])
            sheet = Image.new('RGB', (3 * 804, 3 * 484))
            for k, i in enumerate(s):
                sheet.paste(Image.fromarray(i), (k % 3 * 804, k // 3 * 484))
            sheet.save(os.path.join(a.look, 'banner3d.png'))
            tex.save(os.path.join(a.look, 'banner3d-texture.png'))
            if a.gif:
                s = [Image.fromarray(i).resize((400, 240), Image.LANCZOS)
                     for i in pool.map(shot, [(meshes, curves, px, f, 2) for f in range(0, FRAMES, 4)], chunksize=5)]
                s[0].save(os.path.join(a.look, 'banner3d.gif'), save_all=True, append_images=s[1:], duration=67, loop=0)


if __name__ == '__main__':
    main()
