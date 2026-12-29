"""The 3D logo on the HOME Menu, meta/banner.cgfx: the name is made of sand. A piece lands on it and all of it
comes down in one heap; then the sand runs backwards and is the name again.

    python tools/collapse3d.py OUT_DIR [every how many frames] [frame,frame,...]
    python tools/collapse3d.py --pycgfx DIR OUT.cgfx        for the HOME Menu; see banner3d.py

The fall is simulated here, grain by grain. The menu can only move rigid parts, and few meshes, so grains that travel together are
gathered into clumps, and each clump carries the mean path of its grains.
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

q = np.random.default_rng(4)
SPOT, Part = B.SPOT, B.Part
G = .41                                         # a grain
TALL, COLUMN, FLOOR, WALL = 6.3, 6.35, -6.45, 15.2
ROWS = (FLOOR + 1.5 * TALL + .72, FLOOR + .5 * TALL + .05)
INK = (('r', 'b', 'g', 'y'), ('g', 'y', 'r', 'b'))
CODE = 'rybg'
CLUMPS, LONG, RATE = 42, 2.7, 120              # clumps; seconds simulated; steps a second
CELL = 6                                        # grains along one block of the piece
AT = (.9, FLOOR + 2 * TALL + .72)               # where the piece lands


def grains():
    """Every grain: place, sand, whether it belongs to the piece, and its place in the grid it was cut from."""
    out = []
    for r in range(2):
        for c in range(4):
            ch = B.WORD[r][c]
            w, strokes, breaks = font.G[ch]
            s = strokes
            if ch == 'S':
                A = strokes[0][0]
                s = [(A, .5, .25, .5, .25, 90, 305), (A, .5, .75, .5, .25, -90, 125)]
            font.G[ch] = (.84 if ch != 'I' else .72, s, breaks)
            n = int(round(TALL / G))
            m = font.glyph(ch, n, False, .25, 0) > .5
            font.G[ch] = (w, strokes, breaks)
            h, wd = m.shape
            for y, x in np.argwhere(m):
                out.append(((c - 1.5) * COLUMN + (x - (wd - 1) / 2) * G, ROWS[r] + (n / 2 - y - .5) * G, CODE.index(INK[r][c]), 0, x, y, r * 4 + c))
    for cx, cy in ((-1, 1), (0, 1), (1, 1), (0, 0)):
        for y in range(CELL):
            for x in range(CELL):
                out.append((AT[0] + (cx * CELL + x - (CELL - 1) / 2) * G, AT[1] + (cy * CELL + y + .5) * G, 1, 1, x, y, 8 + cx + 1 + 3 * (1 - cy)))
    return np.array(out)


def near(p, r):
    """Pairs of points closer than r, found by sorting them into squares of that size."""
    c = np.floor(p / r).astype(int) + 200
    key = c[:, 1] * 1000 + c[:, 0]
    order = np.argsort(key, kind='stable')
    k = key[order]
    out = []
    for step in (0, 1, 999, 1000, 1001):
        lo, hi = np.searchsorted(k, key + step), np.searchsorted(k, key + step, 'right')
        n = hi - lo
        a = np.repeat(np.arange(len(p)), n)
        b = order[np.repeat(lo - np.r_[0, np.cumsum(n)[:-1]], n) + np.arange(n.sum())]
        good = a < b if step == 0 else np.ones(len(a), bool)
        out.append(np.c_[a[good], b[good]])
    e = np.concatenate(out)
    return e[((p[e[:, 0]] - p[e[:, 1]]) ** 2).sum(1) < r * r]


def simulate(g):
    p = g[:, :2].copy()
    n = len(p)
    p += q.uniform(-.012, .012, p.shape)
    v = np.zeros_like(p)
    d = np.hypot(p[:, 0] - AT[0], p[:, 1] - AT[1])
    # it gives way outwards from the blow, in lumps and not in a clean front
    seeds = np.c_[q.uniform(-14, 14, 90), q.uniform(FLOOR, 9, 90)]
    lump = q.uniform(-.10, .16, 90)[((p[:, None] - seeds[None]) ** 2).sum(-1).argmin(1)]
    free = np.where(g[:, 3] > 0, 0, np.maximum(.0, d / 24 + lump * np.clip(d / 4, 0, 1)))
    dir_ = (p - np.array(AT)) / np.maximum(d, .3)[:, None]
    kick = dir_ * (9 * np.exp(-d / 3.2))[:, None] * np.array((1, .5)) + q.normal(0, .5, p.shape)
    kick[g[:, 3] > 0] = np.array((0, -9)) + q.normal(0, .8, (int(g[:, 3].sum()), 2))
    dt, out, was = 1 / RATE, [p.copy()], np.zeros(n, bool)
    for k in range(int(LONG * RATE)):
        t = k * dt
        on = free <= t
        new = on & ~was
        v[new] += kick[new]
        was = on
        v[on, 1] -= 34 * dt
        old = p.copy()
        p[on] += v[on] * dt
        w = on.astype(float)
        for it in range(7):
            if it % 3 == 0:
                around = near(p, G * 1.15)
            pair = around[((p[around[:, 0]] - p[around[:, 1]]) ** 2).sum(1) < (G * .985) ** 2]
            if len(pair):
                a, b = pair.T
                e = p[a] - p[b]
                l = np.hypot(*e.T) + 1e-9
                s = w[a] + w[b]
                push = np.where(s > 0, (G * .985 - l) / np.maximum(s, 1), 0)[:, None] * e / l[:, None]
                # friction: what they slid past each other in this step is taken back in part
                rel = (p[a] - old[a]) - (p[b] - old[b])
                nrm = e / l[:, None]
                slip = rel - (rel * nrm).sum(1)[:, None] * nrm
                hold = np.minimum(1, .26 * (G * .985 - l) / (np.hypot(*slip.T) + 1e-9))[:, None] * slip / np.maximum(s, 1)[:, None]
                cnt = np.maximum(np.bincount(np.r_[a, b], minlength=n), 1)
                acc = np.zeros_like(p)
                np.add.at(acc, a, (push - hold) * w[a][:, None])
                np.add.at(acc, b, (hold - push) * w[b][:, None])
                p += acc / np.maximum(1, cnt * .45)[:, None]
            low = FLOOR + G / 2
            under = p[:, 1] < low
            p[under, 0] -= (p[under, 0] - old[under, 0]) * .5
            p[:, 1] = np.maximum(p[:, 1], low)
            p[:, 0] = np.clip(p[:, 0], -WALL + G / 2, WALL - G / 2)
        p[~on] = old[~on]
        v = (p - old) / dt * .995
        sp = np.hypot(*v.T)
        v *= np.minimum(1, 26 / np.maximum(sp, 1e-6))[:, None]
        v[sp < .35] *= .5
        out.append(p.copy())
    return np.array(out)


def clumps(paths, g):
    """k-means over whole journeys."""
    look = np.r_[0, np.linspace(.08, 1, 11) ** 1.2] * (len(paths) - 1)
    f = np.concatenate([paths[int(k)] * w for k, w in zip(look, [2.6] + [1] * 10 + [1.0])], 1)
    own = np.zeros(len(f), int)
    ids = []
    for piece, many in ((0, CLUMPS - 8), (1, 8)):
        at = np.flatnonzero(g[:, 3] == piece)
        x = f[at]
        c = [x[q.integers(len(x))]]
        for _ in range(many - 1):
            d = np.min([((x - k) ** 2).sum(1) for k in c], 0)
            c.append(x[q.choice(len(x), p=d / d.sum())])
        c = np.array(c)
        for _ in range(60):
            near = ((x[:, None] - c[None]) ** 2).sum(-1).argmin(1)
            c = np.array([x[near == k].mean(0) if (near == k).any() else c[k] for k in range(many)])
        own[at] = near + len(ids)
        ids += list(range(many))
    return own


def baked():
    """Paths are kept beside the build: a change of the numbers above makes them anew."""
    import hashlib
    src = open(__file__, encoding='utf8').read()
    key = hashlib.md5(src[src.index('q = np.random'):src.index('def baked')].encode()).hexdigest()[:10]
    f = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'build', 'collapse-%s.npz' % key)
    if not os.path.exists(f):
        g = grains()
        p = simulate(g)
        np.savez(f, g=g, p=p, own=clumps(p, g))
    z = np.load(f)
    return z['g'], z['p'], z['own']


def picture():
    im = np.array(B.picture(), float)
    for k, c in enumerate((B.RED, B.YELLOW, B.BLUE, B.GREEN)):
        im[0:128, k * 64:k * 64 + 64] = np.array(c, float) * q.choice((.80, .90, 1, 1, 1, 1.07, 1.15), (128, 64, 1))
        tile = np.array(c, float) * q.choice((.88, .95, 1, 1, 1.05), (32, 32, 1))                      # a block of the piece, two texels a grain
        tile[:2], tile[:, :2] = tile[:2] * .55 + 110, tile[:, :2] * .55 + 110
        tile[-2:], tile[:, -2:] = tile[-2:] * .72, tile[:, -2:] * .72
        im[128:160, k * 32:k * 32 + 32] = tile
    y, x = np.mgrid[0:56, 0:256]
    for k, c in enumerate((B.RED, B.YELLOW, B.BLUE, B.GREEN)):                  # the sides of the letters, and their tops
        im[128:160, 128 + k * 16:144 + k * 16] = np.array(c, float) * .62
        im[128:160, 192 + k * 16:208 + k * 16] = np.array(c, float) * .5 + 128
    # the heap as it lies at the end: every spot has the sand that came to rest nearest to it
    g, paths, _ = baked()
    end = paths[-1]
    yy, xx = np.mgrid[0:HIGH, 0:WIDE]
    at = np.c_[-WALL + (xx.ravel() + .5) * 2 * WALL / WIDE, FLOOR + (yy.ravel() + .5) * G / 2]
    near_ = np.concatenate([((k[:, None] - end[None]) ** 2).sum(-1).argmin(1) for k in np.array_split(at, 20)])
    ink = np.array((B.RED, B.YELLOW, B.BLUE, B.GREEN), float)[g[near_, 2].astype(int)].reshape(HIGH, WIDE, 3)
    ink = ink[::-1] * q.choice((.80, .90, 1, 1, 1, 1.07, 1.15), (HIGH, WIDE, 1))
    h = steps(heights()[-1])
    for i in range(WIDE):
        top = HIGH - int(round(h[min(len(h) - 1, i * len(h) // WIDE)] * 2 / G))
        ink[max(0, top):top + 2, i] = ink[max(0, top):top + 2, i] * .5 + 125
        ink[top + 2:top + 3, i] = ink[top + 2:top + 3, i] * .8 + 48
    im[:HIGH, :WIDE] = ink
    for k, c in enumerate(BACK_TILES):           # the tiles behind it all
        a = np.array(c, float) * np.linspace(1.03, .97, 24)[:, None, None] * np.ones((24, 24, 1))
        a[3:5], a[:, 3:4] = a[3:5] * .7 + 74, a[:, 3:4] * .7 + 74
        a[20:22], a[:, 20:22] = a[20:22] * .93, a[:, 20:22] * .93
        a[:3], a[21:], a[:, :3], a[:, 21:] = (GROUT,) * 4
        im[1:25, 150 + k * 24:174 + k * 24] = a
    cells = {(int(e[6]), int(e[4]), int(e[5])) for e in g}
    for _, _, col, piece, gx, gy, letter in g:
        if piece:
            continue
        a, b = int(66 + gy * 2 + (letter // 4) * 24), int(col * 64 + 3 + gx * 2 + (letter % 2) * 20)
        if (int(letter), int(gx), int(gy) - 1) not in cells:
            im[a:a + 2, b:b + 2] = im[a:a + 2, b:b + 2] * .5 + 125
        elif (int(letter), int(gx), int(gy) + 1) not in cells:
            im[a:a + 2, b:b + 2] *= .80
    # the pool's wall: a waterline of small tiles under the ledge, then big ones, each fired a little differently, darker further down
    r = np.random.default_rng(5)
    small, big = y < 9, y - 9
    ink = np.array(((96, 190, 186), (88, 180, 180), (106, 198, 192), (92, 186, 188)), float)[r.choice(4, (5, 16), p=(.5, .2, .2, .1))[np.clip(big, 0, 47) // 12, x // 16]]
    ink *= (1.04 - .16 * np.clip(big, 0, 47) / 47)[..., None]
    u, v = x % 16, big % 12
    ink[(v == 1) | (u == 1)] = ink[(v == 1) | (u == 1)] * .55 + 112               # its edge catches the light, the far edge does not
    ink[(v == 11) | (u == 15)] *= .84
    ink[(v > 2) & (v < 6) & (u == 3)] += 34
    ink[(v == 0) | (u == 0)] = (206, 226, 222)
    low = np.array(((38, 78, 150), (52, 100, 178), (30, 62, 126), (232, 240, 236)), float)[r.choice(4, (2, 64), p=(.4, .3, .22, .08))[np.clip(y, 0, 7) // 4, x // 4]]
    low[(y % 4 == 0) & (x % 4 < 3)] += 26
    low[x % 4 == 3] = low[y % 4 == 3] = (150, 176, 186)
    ink[small] = low[small]
    ink[:3] *= np.array((.42, .6, .8))[:, None, None]                              # the ledge's shadow
    im[160:216] = ink
    # the ledge: four cast stones with specks in them, and two grooves for wet feet
    stone = np.array((236, 232, 216), float) * r.choice((.90, .96, 1, 1, 1, 1.03), (40, 128, 1))
    stone *= np.repeat((1, .965, 1.015, .98), 32)[None, :, None]
    stone[6:8] *= .80
    stone[8:9] += 12
    stone[12:14] *= .80
    stone[14:15] += 12
    stone[22:] *= np.linspace(.97, .66, 18)[:, None, None]                         # its nose turns down, away from the light
    im[216:256, 128:256] = stone
    return Image.fromarray(np.clip(im, 0, 255).astype('u1'))


BACK_TILES, GROUT = ((168, 226, 226), (158, 218, 220), (180, 234, 232), (146, 210, 216)), (222, 244, 242)
WIDE, HIGH, STAGES = 148, 58, 6                    # the heap's picture, two texels a grain; how many steps it grows in


def heights():
    """How high the sand lies in every column, once a stage. Only what has been let go and is quiet counts."""
    g, paths, _ = baked()
    n = int(2 * WALL / G)
    rows = []
    for k in np.linspace(.17, 1, STAGES) * (len(paths) - 1):
        k = int(k)
        now, was = paths[k], paths[max(0, k - 5)]
        calm = (np.hypot(*(now - was).T) < (.16 if k < len(paths) - 2 else 9)) & (np.hypot(*(now - paths[0]).T) > .5)
        col = np.clip(((now[:, 0] + WALL) / G).astype(int), 0, n - 1)
        h = np.zeros(n)
        for c in range(n):
            y = np.sort(now[calm & (abs(col - c) < 2), 1]) - FLOOR
            top = 0.
            for v in y:
                if v - top > G * 1.7:
                    break
                top = max(top, v + G * .5)
            h[c] = top
        h = np.convolve(np.pad(h, 1, 'edge'), (.25, .5, .25), 'valid')
        h = np.maximum(h, rows[-1]) if rows else h
        for _ in range(900):                     # steeper than sand lies: it slides
            d = np.diff(h)
            m = np.sign(d) * np.maximum(0, np.abs(d) - .62 * 2 * WALL / n) * .24
            h[:-1] += m
            h[1:] -= m
        rows.append(np.maximum(h, rows[-1]) if rows else h)
    return np.array(rows)


def whole(name, g, mine, at=(0, 0), solid=False):
    """Some of the grains in one solid part: runs of grains that lie on top of each other share one face."""
    part = Part(name)
    rows, there = {}, {(int(g[i][6]), int(g[i][4]), int(g[i][5])) for i in mine}
    for i in mine:
        x, y, col, piece, gx, gy, letter = g[i]
        rows.setdefault((int(letter), int(gy)), []).append((int(gx), x, y, int(col), piece > 0))
    runs = {}
    for (letter, gy), row in rows.items():
        row.sort()
        a = 0
        for b in range(1, len(row) + 1):
            if b == len(row) or row[b][0] != row[b - 1][0] + 1:
                runs[letter, gy, row[a][0], row[b - 1][0]] = row[a][1:3] + row[a][3:]
                a = b
    h = G / 2

    def quad(pts, n, t):
        p = [part.put((x - at[0], y - at[1], z), n, t[k] if isinstance(t, list) else t) for k, (x, y, z) in enumerate(pts)]
        part.i += [(p[0], p[1], p[2]), (p[0], p[2], p[3])]
    for key in sorted(runs):
        letter, gy, g0, g1 = key
        x, y, col, piece = runs[key]
        x0, x1 = x - h, x + (g1 - g0) * G + h
        up = 1 if piece else -1                  # rows are counted from the foot of the piece, from the top of a letter
        zf, zb, lit = .42 + piece * .1, -.62, ((200 + col * 16) / 256, 144 / 256)
        if solid:
            m0 = None
            for m in range(g0, g1 + 2):
                o = m <= g1 and (letter, m, gy + up) not in there
                if o and m0 is None:
                    m0 = m
                if not o and m0 is not None:
                    a0, a1 = x0 + (m0 - g0) * G, x0 + (m - g0) * G
                    quad(((a0, y + h, zf), (a1, y + h, zf), (a1, y + h, zb), (a0, y + h, zb)), (0, 1, .5), lit)
                    m0 = None
        if (letter, gy - 1, g0, g1) in runs:
            continue
        many = 1
        while (letter, gy + many, g0, g1) in runs:
            many += 1
        far = y + up * (many - 1) * G
        lo, hi = min(y, far) - h, max(y, far) + h
        if piece:
            u0, u1 = (col * 32 + 1 + g0 * 30 / CELL) / 256, (col * 32 + 1 + (g1 + 1) * 30 / CELL) / 256
            v0, v1 = (129 + (CELL - gy) * 30 / CELL) / 256, (129 + (CELL - gy - many) * 30 / CELL) / 256
        else:
            u0, u1 = ((col * 64 + 3 + v * 2 + (letter % 2) * 20) / 256 for v in (g0, g1 + 1))
            v0, v1 = ((66 + v * 2 + (letter // 4) * 24) / 256 for v in (gy + many, gy))
        o = .13
        quad(((x0 - o, lo - o - .05, zb), (x1 + o, lo - o - .05, zb), (x1 + o, hi + o, zb), (x0 - o, hi + o, zb)), (0, .7, .8), SPOT['deep'])
        quad(((x0, lo, zf), (x1, lo, zf), (x1, hi, zf), (x0, hi, zf)), (0, .55, .85), [(u0, v0), (u1, v0), (u1, v1), (u0, v1)])
        if solid:
            side = ((136 + col * 16) / 256, 144 / 256)
            open_ = lambda m: any((letter, m, gy + k) not in there for k in range(many))
            if open_(g0 - 1):
                quad(((x0, lo, zb), (x0, lo, zf), (x0, hi, zf), (x0, hi, zb)), (-1, .3, .2), side)
            if open_(g1 + 1):
                quad(((x1, lo, zf), (x1, lo, zb), (x1, hi, zb), (x1, hi, zf)), (1, .3, .2), side)
    return part


def steps(h):
    """Whole grains, like the letters."""
    return np.round(h / G) * G


def heap(k, h):
    part = Part('heap%02d' % k)
    n = len(h)
    if k >= STAGES - 2:
        t, pts = steps(h), []
        for i in range(n):
            if i in (0, n - 1) or t[i] != t[i - 1]:
                x = -WALL + i * 2 * WALL / n
                if i:
                    pts.append((x, t[i - 1]))
                pts.append((x, t[i]))
        pts.append((WALL, t[-1]))
        pts = np.array(pts)
    else:
        pts = np.c_[-WALL + (np.arange(n) + .5) * 2 * WALL / n, h]
        pts[0, 0], pts[-1, 0] = -WALL, WALL
        keep, todo = {0, n - 1}, [(0, n - 1)]
        while todo:
            a, b = todo.pop()
            if b - a > 1:
                f = np.arange(a + 1, b)
                off = np.abs(pts[a, 1] + (pts[b, 1] - pts[a, 1]) * (f - a) / (b - a) - pts[f, 1])
                if off.max() > .15:
                    m = a + 1 + int(off.argmax())
                    keep.add(m)
                    todo += [(a, m), (m, b)]
        pts = pts[sorted(keep)]
    for back in (1, 0) if k >= STAGES - 2 else (0,):                # the dark edge, once the heap is there to be looked at
        ids = []
        for i, (x, y) in enumerate(pts):
            t = lambda v: ((x + WALL) / (2 * WALL) * (WIDE - 1) / 256, (HIGH - min(HIGH - 1, v * 2 / G)) / 256)
            if back:
                e = min(.15, max(0, y - .3) * .3)
                ids.append([part.put((x, FLOOR + v, -.1), (0, .7, .8), SPOT['deep']) for v in (0, y + e)])
            else:
                ids.append([part.put((x, FLOOR + v, 1.0 - .035 * k + z), (0, .6, .8), t(v)) for v, z in ((0, min(.75, y * .5)), (y, 0))])
        for a, b in zip(ids, ids[1:]):
            part.i += [(a[0], b[0], b[1]), (a[0], b[1], a[1])]
    return part


FLY = ((-5.5, 9.5), (4.5, 11), (-1, 13.5))


def spray(k):
    """Loose grains thrown up where the piece strikes."""
    part = Part('spray%d' % k)
    for _ in range(13):
        a, r = q.uniform(0, 2 * np.pi), q.uniform(.1, 1) ** .6
        x, y, h = round(2.3 * r * math.cos(a) / G) * G, round(1.7 * r * math.sin(a) / G) * G, G / 2 * q.choice((.7, 1))
        ink = q.choice(('y', 'y', 'b', 'g'))
        for z, o, c in ((-.05, .1, 'deep'), (0, 0, ink)):
            p = [part.put((x + u * (h + o), y + v * (h + o), z), (0, .6, .8), SPOT[c]) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            part.i += [(p[0], p[1], p[2]), (p[0], p[2], p[3])]
    return part


def tray():
    """The edge of the pool: eight rounded stones on a tiled wall."""
    part = Part('tray')

    def sheet(rows):
        """Rows of (place, normal, spot on the picture), joined up."""
        ids = [[part.put(*v) for v in row] for row in rows]
        for a, b in zip(ids, ids[1:]):
            for k in range(len(a) - 1):
                part.i += [(a[k], a[k + 1], b[k + 1]), (a[k], b[k + 1], b[k])]
    w, y0, y1 = WALL + .1, LOW + .3, FLOOR - .75
    tile = lambda x, y: ((128 + 7.8 * x) / 256, (161 + 8.2 * (y1 - y)) / 256)
    sheet([[((x, y, 1.95), (0, .7, .8), tile(x, y)) for x in (-w, w)] for y in (y0, y1)])
    for s in (-1, 1):
        rows = [[((s * w, y, z), (s, .2, .35), tile(s * (w - (1.95 - z)), y)) for z in ((1.95, -2.2) if s > 0 else (-2.2, 1.95))] for y in (y0, y1)]
        sheet(rows)
    # the stones, from the back over the nose and under it: height, depth, normal, how far down the picture
    nose = [(0, -2.4, (0, 1, .7), 1), (0, 1.8, (0, 1, .7), 19), (-.07, 2.2, (0, .8, .8), 22), (-.27, 2.45, (0, .5, .9), 26),
            (-.55, 2.47, (0, -.4, .8), 31), (-.80, 2.27, (0, -.8, .6), 36), (-.88, 1.95, (0, -1, .25), 38)]
    many, end = 8, WALL + .1
    for k in range(many):
        a, b = -end + 2 * end * k / many, -end + 2 * end * (k + 1) / many
        u = 128 + 32 * ((k * 3 + 1) % 4)
        rows = []
        for y, z, n, v in nose[::-1]:
            rows.append([((x, FLOOR + y - d, z - d * (z > 0)), (n[0] + sx, n[1], n[2]), ((u + t) / 256, (216 + v) / 256))
                         for x, sx, t, d in ((a + .04, -.5, 1, .07), (a + .16, 0, 2, 0), (b - .16, 0, 30, 0), (b - .04, .5, 31, .07))])
        sheet(rows)
    sheet([[((x, FLOOR + y, z), (0, 1, .4), SPOT['shade']) for x in (-end + .1, end - .1)] for y, z in ((-.5, 2.25), (-.2, 2.15), (-.12, -2.3))])      # the joints
    for s in (-1, 1):                            # its two outer ends
        rows = [[((s * (end - .04), FLOOR + y - .07, z), (s, .2, .3), SPOT['cream']) for z in ((2.35, -2.4) if s > 0 else (-2.4, 2.35))] for y in (-.8, 0)]
        sheet(rows)
    return part


# The HOME Menu shows a banner only inside an oval about as large as the screen (seen on a New 3DS XL, 1.2.5), and whatever theme is on shows
# through where there is nothing. So all of it stands in a tank with a back, like those of the game's menu, small enough for the oval.
LOW, HIGH_, SIDE, ROUND, RIM = FLOOR - 2.2, ROWS[0] + TALL / 2 + 1.5, WALL + 1.15, 2.4, 1.0
FRONT, BEHIND = 2.6, -2.4
SIZE, MIDDLE = .77, .6                           # how much smaller than it was made, and how high its middle is


def outline(inset):
    """Once round the tank, from the middle of the top to the right."""
    r = ROUND - inset
    pts = [(0, HIGH_ - inset), (2.6, HIGH_ - inset)]
    for cx, cy, a0 in ((SIDE - ROUND, HIGH_ - ROUND, 90), (SIDE - ROUND, LOW + ROUND, 0), (ROUND - SIDE, LOW + ROUND, -90), (ROUND - SIDE, HIGH_ - ROUND, -180)):
        pts += [(cx + r * math.cos(math.radians(a0 - k * 15)), cy + r * math.sin(math.radians(a0 - k * 15))) for k in range(7)]
    return pts + [(-2.6, HIGH_ - inset), (0, HIGH_ - inset)]


def basin():
    """The tank: a white rim, sides, and a tiled back. It has no lid: the piece comes in there."""
    part = Part('basin')

    def ring(a, za, b, zb, colour):
        """Between two outlines, a being the outer one or the nearer one."""
        p = [[part.put((*q_, z), (0, .5, .8), SPOT[colour]) for q_ in line] for line, z in ((a, za), (b, zb))]      # neighbours share their corners
        for k in range(len(a) - 1):
            part.i += [(p[0][k], p[1][k + 1], p[0][k + 1]), (p[0][k], p[1][k], p[1][k + 1])]
    n = len(outline(0)) - 1
    ring(outline(-.22), FRONT - .5, outline(.05), FRONT - .5, 'deep')
    ring(outline(0), FRONT - .3, outline(.28), FRONT, 'white')
    ring(outline(.28), FRONT, outline(.72), FRONT, 'white')
    ring(outline(.72), FRONT, outline(RIM), FRONT - .3, 'cream')
    inner = outline(RIM)
    ring(inner[3:n - 2], FRONT - .3, inner[3:n - 2], BEHIND, 'side')      # its sides, seen from within; none at the top
    wide, many = SIDE - RIM + .1, 8             # the back: tiles, each one of four
    size = 2 * wide / many
    r = np.random.default_rng(8)
    y, lid = FLOOR - .4, HIGH_ - RIM + .75       # it ends behind the rim
    while y < lid:
        full = min(1, (lid - y) / size)
        for k in range(many):
            u = 152 + 24 * r.choice(4, p=(.45, .25, .2, .1))
            x = -wide + k * size
            p = [part.put((x + a * size, y + b * size, BEHIND), (0, .5, .8), ((u + a * 20) / 256, (4 + (1 - b) * 20) / 256)) for a, b in ((0, 0), (1, 0), (1, full), (0, full))]
            part.i += [(p[0], p[1], p[2]), (p[0], p[2], p[3])]
        y += size
    # and from behind, for whoever spins it by blowing into the microphone: closed all round, white, with large tiles
    ring(outline(0), BEHIND - .3, outline(0), FRONT - .3, 'cream')
    mid = part.put((0, (HIGH_ + LOW) / 2, BEHIND - .3), (0, .5, -.8), SPOT['white'])
    edge = [part.put((*q_, BEHIND - .3), (0, .5, -.8), SPOT['white']) for q_ in outline(0)[:-1]]
    part.i += [(mid, b, a) for a, b in zip(edge[::-1], edge[-2::-1] + edge[-1:])]
    wide, foot, tall = SIDE - 1.1, LOW + 1.1, HIGH_ - LOW - 2.2
    for j, (top, low) in enumerate(((170, 215.5), (170, 215.5), (163, 215.5))):                         # the pool's wall three times over, the waterline at the top
        p = [part.put((wide * (1 - 2 * a), foot + (j + b) * tall / 3, BEHIND - .45), (0, .5, -.8), ((.5 + a * 255) / 256, (low + (top - low) * b) / 256)) for a, b in ((0, 0), (1, 0), (1, 1), (0, 1))]
        part.i += [(p[0], p[1], p[2]), (p[0], p[2], p[3])]
    return part


GLINTS = [(-11.2, 6.0), (-7.6, -1.4), (-4.6, 5.6), (-1.0, -.9), (2.0, 6.1), (5.0, -.8), (10.4, 5.9), (11.6, -1.2)]


# ---- ten seconds: it stands, it falls, it lies, it runs backwards
T = np.arange(B.FRAMES + 1) / 60
DROP, HIT, REST, BACK, PACE = 2.75, 3.2, 5.55, 7.0, 1.22


def clock():
    """Simulated time at every frame, and how high the piece is above where it lands."""
    s = np.clip((T - HIT) * PACE, 0, LONG)
    u = np.clip((T - REST) / (BACK - REST), 0, 1)
    back = LONG * (1 - (u ** 1.5 * (2.2 - 1.2 * u)))                              # slowly out of the heap, then a rush
    s = np.where(T > REST, np.clip(back, 0, LONG), s)
    fall = np.clip((HIT - T) / (HIT - DROP), 0, 1)
    rise = np.clip((T - BACK) / .5, 0, 1)
    high = np.where(T < HIT, 15 * (1 - (1 - fall) ** 1.7), np.where(T > BACK, 15 * rise ** 1.7, 0))
    return s, high


PARTS = []


def exact(v, cuts, eps):
    """The usual thinning of keys, but right to the point at the given frames: there one part takes another's place."""
    keep, todo = set(cuts), list(zip(cuts, cuts[1:]))
    while todo:
        a, b = todo.pop()
        if b - a > 1:
            f = np.arange(a + 1, b)
            off = np.abs(v[a] + (v[b] - v[a]) * (f - a) / (b - a) - v[f])
            k = a + 1 + int(off.argmax())
            if off.max() > eps:
                keep.add(k)
                todo += [(a, k), (k, b)]
    return [(float(f), float(v[f])) for f in sorted(keep)]


def data(show=True):
    g, paths, own = baked()
    s, high = clock()
    f = s * RATE
    lo = np.clip(np.floor(f).astype(int), 0, len(paths) - 1)
    hi = np.minimum(lo + 1, len(paths) - 1)
    mix = (f - lo)[:, None, None]
    sway = np.radians(8) * np.sin(2 * np.pi * T / 10 * 2 + .5)
    a = 2 * np.pi * np.arange(B.FRAMES + 1) / B.FRAMES + sway
    M, C, tex, PARTS[:] = {}, {}, picture(), []
    o = np.zeros_like(T)
    swap = [int(f_) for k in np.flatnonzero(np.diff((s <= 0).astype(int))) for f_ in (k, k + 1)]

    def add(part, x, y, z, eps, yaw=0, lean=0):
        PARTS.append(part)
        p = part.arrays()
        M[part.name] = tuple(v.astype(float) for v in p[:3]) + (p[3],)
        gone = y <= B.AWAY + 1
        t = {'pos_x': x + o, 'pos_y': y, 'pos_z': z + o, 'rot_x': lean + o, 'rot_y': yaw + o, 'rot_z': o}
        for c in ('pos_x', 'pos_z'):              # out of sight it need not move
            f = np.flatnonzero(~gone)
            t[c] = np.interp(np.arange(len(T)), f, t[c][f])
        cuts = [0] + swap * (part.name[0] == 'c') + [B.FRAMES]
        C[part.name] = {c: list(zip(*exact(v, cuts if c[0] == 'p' else (0, B.FRAMES), (eps if c != 'pos_z' else eps * 1.6) if c[0] == 'p' else .008))) for c, v in t.items()}
    C['turn'] = {'rot_y': list(zip(*exact(a, (0, B.FRAMES), .004)))}
    since = T - HIT
    jolt = np.where(since > 0, -.22 * np.exp(-np.clip(since, 0, 9) * 9) * np.sin(np.clip(since, 0, 9) * 34), 0)
    add(tray(), o, jolt, o, .012)
    add(basin(), o, jolt, o, .012)
    for k, (vx, vy) in enumerate(FLY):           # thrown up by the blow, and gathered in again when it runs back
        y = AT[1] - .4 + vy * s - 17 * s * s
        add(spray(k), AT[0] + vx * s, np.where((s > 0) & (y > FLOOR - 1.5), y, B.AWAY), o - .8, .06)
    for k in (0, 1):                             # it is whole again: light catches it from left to right
        x, y, yaw = o.copy(), o + B.AWAY, o.copy()
        for m, (gx, gy) in enumerate(GLINTS):
            if m % 2 == k:
                u = (T - BACK - .12 - m * .10) / .42
                on = (u >= 0) & (u <= 1)
                x[on], y[on], yaw[on] = gx, gy, (np.pi * .5 * (1 - 2 * u) ** 3)[on]
        add(B.star('star%d' % k), x, y, o + 1.3, .03, yaw)
    h = heights()
    at = np.linspace(.17, 1, STAGES) * LONG
    for k in range(STAGES):                      # each step of the heap stands up behind the one before, from lying on its back
        u = np.clip((s - (at[k - 1] if k else at[0] - .2)) / (at[k] - (at[k - 1] if k else at[0] - .2)), 0, 1)
        part = heap(k, h[k])
        part.p = [(x_, y_ - FLOOR, z_ - 1.8) for x_, y_, z_ in part.p]            # it turns about its foot
        low_ = min(.98, h[k - 1].max() / h[k].max() * .9) if k else .1
        add(part, o, np.where(u <= 0, B.AWAY, FLOOR), o + 1.8, .03, lean=-np.arccos(np.clip(low_ + (1 - low_) * u, 0, 1)))
    cols = -WALL + (np.arange(h.shape[1]) + .5) * 2 * WALL / h.shape[1]
    standing = s <= 0
    down = high < 14.9
    done = np.clip(T - BACK, 0, 9)
    hop = .42 * np.exp(-done * 7) * np.abs(np.sin(done * 15)) * (T > BACK)          # the last grain is in: it hops and settles
    add(whole('word', g, np.flatnonzero(g[:, 3] == 0), solid=True), o, np.where(standing, hop, B.AWAY), o, .012)
    add(whole('piece', g, np.flatnonzero(g[:, 3] > 0), solid=True), o, np.where(standing & down, high, B.AWAY), o, .02)
    err = []
    for k in np.unique(own):
        mine = np.flatnonzero(own == k)
        c = g[mine, :2].mean(0)
        part = whole('c%03d' % k, g, mine, c)
        w = paths[:, mine].mean(1)
        # when it has come to rest it goes under: down until the heap covers it
        for _ in range(3):
            w = np.apply_along_axis(lambda v: np.convolve(np.pad(v, 4, 'edge'), np.ones(9) / 9, 'valid'), 0, w)
        w[0] = c
        going = np.hypot(*(w - w[-1]).T)
        off = np.flatnonzero(going > .55)
        t0 = np.clip(off[-1] if len(off) else 0, len(w) // 2, len(w) - 45)
        local = g[mine, :2] - c
        lid = min(np.interp(w[-1, 0] + x_, cols, h[-1]) + FLOOR - (w[-1, 1] + y_ + G) for x_, y_ in local)
        u = np.clip((np.arange(len(w)) - t0 + 14) / 40, 0, 1)
        w[:, 1] += min(0, lid - .25) * u * u * (3 - 2 * u)
        w = w[lo] + (w[hi] - w[lo]) * mix[:, 0]
        x, y = w[:, 0], w[:, 1]
        x, y = np.where(standing, 0, x), np.where(standing, B.AWAY, y)
        err.append(np.abs(paths[-1, mine] - paths[-1, mine].mean(0) - (g[mine, :2] - c)).mean())
        add(part, x, y, o, .12)
    for part in PARTS:                           # all of it smaller, and up to the middle of what the menu shows
        part.p = [tuple(v * SIZE for v in p) for p in part.p]
        p = part.arrays()
        M[part.name] = tuple(v.astype(float) for v in p[:3]) + (p[3],)
        for c in ('pos_x', 'pos_y', 'pos_z'):
            f, v = C[part.name][c]
            C[part.name][c] = [f, tuple(e * SIZE + (MIDDLE - (LOW + HIGH_) / 2 * SIZE) * (c == 'pos_y') for e in v)]
    points, tris, count = sum(len(m[0]) for m in M.values()), sum(len(m[3]) for m in M.values()), sum(len(v[0]) for c in C.values() for v in c.values())
    if show:
        print('collapse3d: %d grains, %d parts, %d points, %d triangles, %d keys; about %d of %d bytes; in the heap a grain is %.2f off' % (
            len(g), len(M), points, tris, count, points * 32 + tris * 6 + count * 8 + 256 * 256 * 3 + 500 * len(M), B.LIMIT, np.mean(err)))
    return M, C, np.array(tex)


def groups():
    """Seven parts to a mesh: the menu is slow with many meshes. The word has the most corners and stays by itself, which saves their bones."""
    lone, sand = [p for p in PARTS if p.name[0] != 'c' and p.name != 'word'], [p for p in PARTS if p.name[0] == 'c']
    lone.sort(key=lambda p: p.name[:4] not in ('tray', 'basi', 'heap'))
    return [some[k:k + 7] for some in (lone, sand) for k in range(0, len(some), 7)]


if __name__ == '__main__':
    from multiprocessing import Pool
    if sys.argv[1] == '--pycgfx':
        M, C, tex = data()
        B.tracks, B.keys = (lambda name: C[name]), (lambda v, eps: list(zip(*v)))          # the keys are chosen already
        work = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'obj')
        cg, raw, count = B.convert(PARTS, Image.fromarray(tex), os.path.abspath(sys.argv[2]), work, groups())
        with open(sys.argv[3], 'wb') as f:
            f.write(raw)
        print('collapse3d: %d keys, %d of %d bytes' % (count, len(raw), B.LIMIT))
        meshes, curves = B.converted(cg)
        with Pool(8) as pool_:
            for i, im in enumerate(pool_.imap(B.shot, [(meshes, curves, tex, f, 2) for f in (0, 193, 216, 238, 326, 436)])):
                Image.fromarray(im).save(os.path.join(os.path.dirname(sys.argv[3]), 'cgfx-%d.png' % i))
        raise SystemExit
    out, step = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 2
    os.makedirs(out, exist_ok=True)
    M, C, tex = data()
    fr = [int(v) for v in sys.argv[3].split(',')] if len(sys.argv) > 3 else range(0, B.FRAMES, step)
    with Pool(8) as pool_:
        for i, im in enumerate(pool_.imap(B.shot, [(M, C, tex, f, 2) for f in fr])):
            Image.fromarray(im).save('%s/%03d.png' % (out, i))
