"""A third 3D logo for the HOME Menu, not in the build: inflatable letters stand in a paddling pool full of sand. A piece
drops in, the splash throws them up, they turn over and come down where they were. Twice in ten seconds, with two pieces.

    python tools/cannonball3d.py OUT_DIR [every how many frames] [frame,frame,...]

Same rules as banner3d.py: rigid parts, moved and turned only.
"""
import math
import os
import sys

import numpy as np
from PIL import Image

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import banner3d as B  # noqa: E402
import castle3d as K  # noqa: E402
import font  # noqa: E402

q = np.random.default_rng(8)
SPOT, Part = B.SPOT, B.Part
SIZE, COLUMN = .97, 5.75
ROWS = (5.15, -.55)
INK = (('r', 'b', 'g', 'y'), ('g', 'y', 'r', 'b'))
SAND = -4.2                                      # its surface in the pool


def picture():
    im = np.array(B.picture(), float)
    im[0:96] = np.array(B.YELLOW) * q.choice((.84, .92, 1, 1, 1, 1.06), (96, 256, 1))
    odd = q.random((96, 256)) < .07              # grains of the other sands among it
    im[0:96][odd] = np.array((B.RED, B.BLUE, B.GREEN), float)[q.integers(0, 3, odd.sum())]
    for k, c in enumerate((B.RED, B.YELLOW, B.BLUE, B.GREEN)):                       # vinyl: brighter towards the top
        im[96:160, k * 64:k * 64 + 64] = np.array(c, float) * np.linspace(1.08, .84, 64)[:, None, None]
    y, x = np.mgrid[0:56, 0:256]                                                    # the tiles it stands on
    im[160:216] = np.where(((x % 16 < 1) | (y % 14 < 1))[..., None], (196, 226, 222), (96, 190, 186))
    return Image.fromarray(np.clip(im, 0, 255).astype('u1'))


def balloon(r, c):
    """One letter, blown up: rounded front and back with a seam round the middle."""
    ch, part = B.WORD[r][c], Part('%s%d' % (B.WORD[r][c].lower() + str(r), c))
    unit = B.UNIT * SIZE
    w, strokes, breaks = font.G[ch]
    font.G[ch] = (.86 if ch != 'I' else .70, strokes, breaks)
    if ch == 'S':                                 # blown up, its two openings would close: they are cut wider
        A = strokes[0][0]
        font.G[ch] = (.86, [(A, .5, .25, .5, .25, 90, 292), (A, .5, .75, .5, .25, -90, 112)], breaks)
    pad = 16
    f = B.soften(B.soften(B.distance(font.glyph(ch, B.PX, False, .20 if ch == 'S' else .235, pad) > .5)))
    font.G[ch] = (w, strokes, breaks)
    H, W = f.shape
    gy, gx = np.gradient(f)
    cx, cy = (W - 1) / 2, pad + B.PX / 2
    at = lambda s: ((s[0] - cx) * unit, -(s[1] - cy) * unit)
    vinyl = 'rybg'.index(INK[r][c])
    tex = lambda s: ((vinyl * 64 + 32) / 256, (97 + 62 * np.clip((s[1] - pad) / B.PX, 0, 1)) / 256)

    def out(s):
        x, y = int(np.clip(round(s[0]), 0, W - 1)), int(np.clip(round(s[1]), 0, H - 1))
        d = np.array([gx[y, x], -gy[y, x]])
        return d / (np.linalg.norm(d) or 1)
    # how far in from the outline, how thick there, how much its normal still looks sideways
    steps = ((0, .05, 1), (.13, .50, .90), (.36, .84, .66), (.60, .98, .20))
    for outer, holes in B.regions(B.loops(f, 5.0)):
        outer, holes = B.thin(outer, .6), [B.thin(h, .6) for h in holes]
        for g in [outer] + holes:
            for side in (1, -1):
                rows = []
                for s in g:
                    d, p = out(s), np.array(at(s))
                    seam = [part.put((*(p + d * a), side * z), (d[0] * .4, d[1] * .4 + .5, side * .8), SPOT['white']) for a, z in ((.20, .0), (-.03, .10))]
                    rows.append(seam + [part.put((*(p - d * a), side * z), (d[0] * m, d[1] * m + (1 - m) * .75, side * (1.02 - m)), tex(s)) for a, z, m in steps])
                for a, b in zip(rows, rows[1:] + rows[:1]):
                    for k in range(len(steps) + 1):
                        if k == 1:
                            continue
                        t = [(a[k], a[k + 1], b[k]), (b[k], a[k + 1], b[k + 1])]
                        part.i += t if side > 0 else [v[::-1] for v in t]
        inset = lambda g: np.array([s - np.array([1, -1]) * out(s) * .60 / unit for s in g])
        pts, tris = B.fill(inset(outer), [inset(h) for h in holes])
        for side in (1, -1):
            ids = [part.put((*at(s), side * .98), (0, .52, side * .85), tex(s)) for s in pts]
            part.i += [tuple(ids[v] for v in (t[::-1] if side > 0 else t)) for t in tris]
    return part


def tube(part, y, a, b, r, colour, k=52, m=10):
    """A blown-up ring lying flat."""
    ids = []
    for i in range(k):
        t = 2 * np.pi * i / k
        s, c = math.copysign(abs(math.sin(t)) ** .72, math.sin(t)), math.copysign(abs(math.cos(t)) ** .72, math.cos(t))
        n = np.array((s / a, c / b))
        n /= np.linalg.norm(n)
        ids.append([part.put((s * a + n[0] * r * math.cos(u), y + r * .92 * math.sin(u), c * b + n[1] * r * math.cos(u)),
                             (n[0] * math.cos(u), math.sin(u) + .15, n[1] * math.cos(u)), SPOT[colour]) for u in np.linspace(0, 2 * np.pi, m, endpoint=False)])
    for i in range(k):
        for j in range(m):
            p, v, j2 = ids[i], ids[(i + 1) % k], (j + 1) % m
            part.i += [(p[j], v[j], p[j2]), (v[j], v[j2], p[j2])]


def pool():
    part = Part('pool')
    for y, colour, grow in ((-6.75, 'b', 0), (-5.45, 'white', .12), (-4.15, 'b', .24)):
        tube(part, y, 14.6 + grow, 6.6 + grow, .82, colour)
    return part


def sand():
    part = Part('sand')
    n, rr = 40, (1.0, .82, .6, .35)
    ids = []
    for r in rr:
        for i in range(n):
            t = 2 * np.pi * i / n
            x, z = 14.5 * r * math.copysign(abs(math.sin(t)) ** .72, math.sin(t)), 6.5 * r * math.copysign(abs(math.cos(t)) ** .72, math.cos(t))
            y = SAND + 1.1 * (1 - r * r) + .16 * math.sin(x * 1.3 + z) + .1 * math.sin(x * 2.9)
            ids.append(part.put((x, y, z), (.1 * math.cos(x * 1.3), .7, .8), ((128 + 8 * x) / 256, (48 + 6 * z) / 256)))
    m = part.put((0, SAND + 1.1, 0), (0, .7, .8), (.5, 48 / 256))
    for a in range(len(rr) - 1):
        for i in range(n):
            j, k = (i + 1) % n, a * n
            part.i += [(ids[k + i], ids[k + j], ids[k + n + i]), (ids[k + j], ids[k + n + j], ids[k + n + i])]
    k = (len(rr) - 1) * n
    part.i += [(ids[k + i], ids[k + (i + 1) % n], m) for i in range(n)]
    return part


def deck():
    part = Part('deck')
    plain = lambda *_: (24 / 256, 167 / 256)
    K.block(part, 0, -8.6, 0, 18.5, 1.05, 9.2, plain, plain)
    ids = [part.put((18.5 * u, -8.6 + 1.05 * v, 9.22), (0, .75, 1), ((128 + 120 * u) / 256, (180 - 8 * v) / 256)) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    part.i += [(ids[0], ids[1], ids[2]), (ids[0], ids[2], ids[3])]
    return part


PIECES = {'T': (((-1, 0), (0, 0), (1, 0), (0, -1)), 'r', 'dark'), 'O': (((-.5, .5), (.5, .5), (-.5, -.5), (.5, -.5)), 'g', 'shade')}
CELL = 2.3


def piece(name):
    part = Part('piece' + name)
    cells, ink, dark = PIECES[name]
    for x, y in cells:
        h = CELL / 2
        K.block(part, x * CELL, y * CELL, 0, h - .03, h - .03, h - .03, lambda *_: SPOT[ink], lambda *_: SPOT[dark])
        for w, c, z in ((.80, 'white', .02), (.66, ink, .05)):                       # the light frame each cell has in the game
            for s in (1, -1):
                ids = [part.put((x * CELL + u * h * w, y * CELL + v * h * w, s * (h + z)), (0, .7, s), SPOT[c]) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
                t = [(ids[0], ids[1], ids[2]), (ids[0], ids[2], ids[3])]
                part.i += t if s > 0 else [v[::-1] for v in t]
    return part


SPRAY = ((-10, 17, 3), (-3.6, 25, 5), (3.8, 23, 4), (10.5, 18, 3), (0, 15, 12))      # which way each handful of sand goes


def handful(k):
    part = Part('spray%d' % k)
    for _ in range(28):
        a, r = q.uniform(0, 2 * np.pi), q.uniform(.1, 1) ** .6
        B.grain(part, 2.3 * r * math.cos(a), 2.4 * r * math.sin(a), q.uniform(-.8, .8), q.uniform(.20, .46), q.choice(['y', 'y', 'y', 'pale', 'r', 'b', 'g']))
    return part


def build():
    return [deck(), sand(), pool()] + [balloon(r, c) for r in (1, 0) for c in range(4)] + [piece('T'), piece('O')] + [handful(k) for k in range(len(SPRAY))]


# ---- five seconds, twice
T = np.arange(B.FRAMES + 1) / 60
t5 = T % 5
FIRST = T % 10 < 5
FALL, HIT = 2.15, 2.62
smooth = lambda u: (lambda v: v * v * (3 - 2 * v))(np.clip(u, 0, 1))


def toss(at, high, g):
    """Height and how far through the first flight it is: up, down, and two smaller bounces."""
    y, u, t = np.zeros_like(T), np.zeros_like(T), t5 - at
    start = 0
    for k, h in enumerate((high, high * .13, high * .03)):
        long = 2 * math.sqrt(2 * h / g)
        on = (t >= start) & (t < start + long)
        s = t - start
        y = np.where(on, 4 * h * (s / long) * (1 - s / long), y)
        if k == 0:
            u, land = np.clip(s / long, 0, 1), at + long
        start += long
    return y, u, land


def motion(name):
    """x, y, z, tilt, yaw"""
    o = np.zeros_like(T)
    if name == 'pool' or name == 'sand' or name == 'deck':
        shake = np.where(t5 > HIT, .28 * np.exp(-(t5 - HIT) * 6) * np.sin((t5 - HIT) * 30), 0)
        return o, shake * (name == 'pool'), o, o, o
    if name.startswith('piece'):
        mine = FIRST == (name[-1] == 'T')
        u = (t5 - FALL) / (HIT - FALL)
        y = 14 + (SAND + 2 - 14) * np.clip(u, 0, 9) ** 1.5
        y = np.where(u > 1, SAND + 2 - 26 * (t5 - HIT), y)                            # and on down through the sand
        on = mine & (u > 0) & (y > SAND - 4.4)
        spin = (1 if name[-1] == 'T' else -1) * np.radians(26 - 22 * np.clip(u, 0, 1.2))
        return o + (.6 if name[-1] == 'T' else -.5), np.where(on, y, B.AWAY), o + 3.4, .18 * (1 - np.clip(u, 0, 1)), spin
    if name.startswith('spray'):
        vx, vy, vz = SPRAY[int(name[-1])]
        t = t5 - HIT - .02
        y = SAND + .2 + vy * t - 30 * t * t
        on = (t >= 0) & (y > SAND - 1.6)
        c = np.clip(t, 0, 1.2)
        return .9 * vx / 4 + vx * c, np.where(on, y, B.AWAY), 3.0 + vz * .35 * c, 2.2 * c, 1.4 * c * np.sign(vx)
    r, c = int(name[1]), int(name[2])
    side = c - 1.5
    y, u, land = toss(HIT + .03 + .045 * abs(side), (4.3 if r == 0 else 1.55) - .35 * abs(side) * (r == 0), 42)
    turn = 2 * np.pi * smooth(u)
    idle = np.clip((t5 - land) / 1.2, 0, 1) if True else 0
    calm = np.where(t5 < HIT, 1, idle)
    after = np.where(t5 > land, np.exp(-(t5 - land) * 4.5) * np.sin((t5 - land) * 17), 0)                 # vinyl: it wobbles when it lands
    wave = 2 * np.pi * (T / 2.5 - c * .13)
    nod = calm * .045 * np.sin(wave + r) + .20 * after * (1 if (r + c) % 2 else -1)
    yaw = calm * .10 * np.sin(wave - .8 + r * .7) + .16 * after * np.sign(side)
    if r == 0:
        nod = nod + np.where(FIRST, -turn, 0)                                                              # over backwards the first time
        yaw = yaw + np.where(FIRST, 0, turn * np.sign(side))                                               # round and round the second
    else:
        yaw = yaw + np.where(FIRST, -turn * np.sign(side), 0)
        nod = nod + np.where(FIRST, 0, .5 * np.sin(np.pi * 2 * u))
    drift = side * .22 * np.sin(np.pi * u)
    return side * COLUMN + drift, ROWS[r] + y + calm * .10 * np.sin(wave) * (1 if r else 1), o + (.4 if r == 0 else .6), nod, yaw


def tracks(name):
    x, y, z, tilt, yaw = motion(name)
    a = 2 * np.pi * np.arange(B.FRAMES + 1) / B.FRAMES + np.radians(7) * np.sin(2 * np.pi * T / 5 + .4)
    # a full turn ends where it began: count on from there, or the last key would unwind it
    tilt, yaw = np.unwrap(tilt), np.unwrap(yaw)
    return {'pos_x': x * np.cos(a) + z * np.sin(a), 'pos_y': y, 'pos_z': -x * np.sin(a) + z * np.cos(a), 'rot_x': tilt, 'rot_y': yaw + a, 'rot_z': np.zeros_like(a)}


def data():
    M, C, tex = {}, {}, picture()
    for p in build():
        a = p.arrays()
        M[p.name] = tuple(v.astype(float) for v in a[:3]) + (a[3],)
        C[p.name] = {c: list(zip(*B.keys(v, (.03 if p.name[:5] in ('spray', 'piece') else .015) if c[0] == 'p' else .008))) for c, v in tracks(p.name).items()}
    points, tris, count = sum(len(m[0]) for m in M.values()), sum(len(m[3]) for m in M.values()), sum(len(k[0]) for c in C.values() for k in c.values())
    print('cannonball3d: %d parts, %d points, %d triangles, %d keys; about %d of %d bytes' % (len(M), points, tris, count, points * 32 + tris * 6 + count * 8 + 256 * 256 * 3 + 9000, B.LIMIT))
    return M, C, np.array(tex)


if __name__ == '__main__':
    from multiprocessing import Pool
    out, step = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 2
    os.makedirs(out, exist_ok=True)
    M, C, tex = data()
    fr = [int(v) for v in sys.argv[3].split(',')] if len(sys.argv) > 3 else range(0, B.FRAMES, step)
    with Pool(8) as pool_:
        for i, im in enumerate(pool_.imap(B.shot, [(M, C, tex, f, 2) for f in fr])):
            Image.fromarray(im).save('%s/%03d.png' % (out, i))
