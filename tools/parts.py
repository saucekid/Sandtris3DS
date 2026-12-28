"""Our own Mii-style head parts, in the layout of the console's CFL_Res.dat, for when the console's cannot be read.

Everything here is drawn from formulas. A real 3DS uses its own parts (source/mii.cpp); this file keeps the same code
path working in emulators and tests. Every number gets the nearest of a few kinds: a bob for a bob, lashes for lashes.
Layout: docs/research.md. Usage: parts.py out.dat
"""
import math
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

COUNTS = [4, 264, 12, 264, 1, 264, 12, 18, 18, 132, 62, 24, 3, 12, 12, 9, 2, 37, 6, 18]
CY, R, TALL = 34.3, 28.0, 1.225         # middle of the head, its half width, how much taller it is; the origin is under the chin


def mesh(pos, nrm, uv, idx, head=b'', rects=False):
    pos, nrm, uv = np.asarray(pos, float), np.asarray(nrm, float), np.asarray(uv, float)
    assert len(pos) <= 256, len(pos)
    out = head + struct.pack('<4H', len(pos), len(pos), len(pos), 1)
    for p, n, t in zip(pos, nrm, uv):
        out += struct.pack('<8h', *[int(round(v * 256)) for v in (*p, *n)], int(round(t[0] * 8192)), int(round((1 - t[1]) * 8192)))      # v = 1 is a picture's top row
    out += struct.pack('<2H', 4, len(idx)) + bytes(idx)
    if rects:
        out += b'\xf0\xf0' * (len(idx) // 3)
    return out + b'\0' * (-len(out) % 4)


def surface(f, us, vs):
    """A grid of f(u, v), with normals from its slopes; triangles face outwards (counterclockwise)."""
    pos, nrm, uv, idx = [], [], [], []
    e = 1e-3
    for v in vs:
        for u in us:
            p = np.array(f(u, v))
            a = np.array(f(u + e, v)) - np.array(f(u - e, v))
            b = np.array(f(u, v + e)) - np.array(f(u, v - e))
            n = np.cross(b, a)
            l = np.linalg.norm(n)
            pos.append(p)
            nrm.append(n / l if l > 1e-9 else np.array([0, np.sign(p[1] - CY), 0]))
            uv.append((u, v))
    w = len(us)
    for j in range(len(vs) - 1):
        for i in range(w - 1):
            a, b, c, d = j * w + i, j * w + i + 1, (j + 1) * w + i, (j + 1) * w + i + 1
            idx += [a, c, b, b, c, d]
    return np.array(pos), np.array(nrm), np.array(uv), idx


# How wide, how tall, how much narrower at the chin; the first is the usual egg. Sizes measured on a console's heads, the shapes are ours.
FACES = [(0.97, 1, 0.18), (0.96, 1, 0.05), (0.96, 1.04, 0.18), (0.93, 0.99, -0.3), (0.95, 1, -0.03), (0.91, 1, -0.23), (0.96, 1.03, 0.06),
         (0.94, 1.02, -0.09), (0.98, 1.02, 0.26), (0.93, 0.92, -0.16), (0.98, 1, 0.22), (0.93, 1.05, 0.02)]


def head_at(face, lon, lat, grow=0.0):
    """lon 0 is the front, lat 90 the top (degrees)."""
    wide, tall, taper = face
    a, b = math.radians(lon), math.radians(lat)
    y = math.sin(b)
    k = 1 - taper * max(0.0, .25 - y)                 # an egg: widest above the eyes
    q = 2.1                                           # a little squarer than a ball
    ring = (1 - abs(y) ** q) ** (1 / q) if abs(y) < 1 else 0
    r = R + grow
    deep = .93 if math.cos(a) > 0 else 1.14           # it reaches further back than forward
    return (r * wide * ring * math.sin(a) * k, CY + (R * TALL + grow) * tall * y, r * deep * ring * math.cos(a) * (.4 + .6 * k))


def face_mesh(face):
    f = lambda u, v: head_at(face, (u - .5) * 360, 90 - v * 180)
    p, n, t, i = surface(f, np.linspace(0, 1, 17), np.linspace(.002, .998, 14))
    t[:, 0] = np.clip((t[:, 0] - .5) * 2 + .5, 0, 1)
    chin = head_at(face, 0, -50)
    anchors = struct.pack('<9f', 0, 0, 0, 0, CY - 9.5, head_at(face, 0, -14)[2] - .5, 0, chin[1], chin[2])
    return mesh(p, n, t, i, anchors)


def mask_mesh(face):
    # The sheet the features are drawn on goes far round the head: 32 units are 105 degrees. Measured on pictures of the standard Mii.
    f = lambda u, v: head_at(face, (u - .5) * 210, max(-88, min(88, (.5 - v) * 193 - 5.8)), .35)
    p, n, t, i = surface(f, np.linspace(0, 1, 17), np.linspace(.06, .92, 15))
    return mesh(p, n, t, i, rects=True)


def hair_at(lon, lat, grow, flare=0.0):
    """Over the head down to the ears; from there it hangs straight down."""
    base, low = (1, 1, 0), -10
    if lat >= low:
        return head_at(base, lon, lat, grow)
    x, y, z = head_at(base, lon, low, grow)
    d = low - lat
    k = 1 + flare * d / 60
    return x * k, y - d * .62, z * k


def cap(line, puff=3.6, flare=0.0, wave=0.0, spike=0.0):
    """Hair as a shell over the head from the crown down to a line of (longitude, latitude) points, front in the middle."""
    lons, lats = zip(*line)
    turn = {round(a, 3): k for k, a in enumerate(lons)}

    def f(u, v):
        lon = (u - .5) * 360
        end = float(np.interp(lon, lons, lats))
        lat = 90 - v * (90 - end)
        g = puff * (1 - .35 * v ** 3)
        if v > .985:
            g = .3 if end > -12 else puff * .45
        odd = turn.get(round(lon, 3), 0) % 2
        g += spike * odd * abs(math.sin(min(1, v * 1.25) * math.pi)) ** .7
        g += wave * math.sin(v * 21 + odd * math.pi) * v
        return hair_at(lon, lat, g, flare)
    return surface(f, [a / 360 + .5 for a in lons], [.002, .16, .34, .52, .7, .86, .97, 1])


def ball(c, r, squash=(1, 1, 1), n=9, m=6):
    f = lambda u, v: (c[0] + r * squash[0] * math.sin(math.pi * v) * math.sin(2 * math.pi * u), c[1] + r * squash[1] * math.cos(math.pi * v),
                      c[2] + r * squash[2] * math.sin(math.pi * v) * math.cos(2 * math.pi * u))
    return surface(f, np.linspace(0, 1, n), np.linspace(.001, .999, m))


def join(*parts):
    P, N, T, I = [], [], [], []
    for p, n, t, i in parts:
        k = len(P)
        P += list(p); N += list(n); T += list(t); I += [x + k for x in i]
    return P, N, T, I


# Fringes: (longitude, latitude) of the hairline over the face, + to the right as you look at it.
FRONT = {
    'flat': [(-58, 7), (-46, 12), (-30, 14), (-15, 15), (0, 15), (15, 15), (30, 14), (46, 12), (58, 7)],
    'middle': [(-58, 2), (-46, 11), (-30, 22), (-15, 34), (0, 45), (15, 34), (30, 22), (46, 11), (58, 2)],
    'side': [(-58, 0), (-46, 5), (-30, 13), (-14, 24), (2, 36), (14, 44), (27, 34), (43, 17), (58, 2)],
    'high': [(-58, 16), (-46, 32), (-30, 38), (-15, 40), (0, 39), (15, 40), (30, 38), (46, 32), (58, 16)],
    # cut into points, the same on no two teeth
    'teeth': [(-60, 12), (-51, 27), (-42, 11), (-33, 25), (-25, 14), (-17, 31), (-8, 11), (1, 9), (9, 30), (18, 14), (27, 24), (36, 11), (43, 26), (52, 13), (60, 8)],
}
# How far down it goes: beside the face, behind the ears, at the back.
LENGTH = {'crop': (4, -6, -24), 'short': (-14, -18, -36), 'nape': (-26, -38, -52), 'bob': (-46, -50, -54), 'long': (-74, -80, -84), 'bald': (-14, -16, -34)}


def hair(front, length, puff=3.6, flare=0.0, wave=0.0, spike=0.0):
    a, b, c = LENGTH[length]
    side = [(68, a), (84, a), (106, b), (140, c), (180, c)]
    return cap([(-x, y) for x, y in side[::-1]] + FRONT[front] + side, puff, flare, wave, spike)


def lock(s, top, low, r, bow=0.0, full=.5, n=7, m=6):
    """A tail or a bunch on side s: from its tie at `top` to its tip at `low`, r wide where it is fullest, bowed outwards."""
    top, low = np.array(top, float), np.array(low, float)
    e = math.log(.5) / math.log(full)                   # moves the widest place along it

    def f(u, v):
        c = top + (low - top) * v
        w = r * max(.02, math.sin(math.pi * min(1, max(0, v)) ** e)) ** .7 + .35 * r * max(0, .25 - v)
        a = 2 * math.pi * u
        return s * (c[0] + bow * math.sin(math.pi * v) + w * math.sin(a) * s), c[1], c[2] + w * .85 * math.cos(a)
    return surface(f, np.linspace(0, 1, n), np.linspace(0, 1, m))


def two(top, low, r, bow=0.0, full=.5, n=7, m=6):
    return [lock(s, top, low, r, bow, full, n, m) for s in (-1, 1)]


def bald():
    # a ring of hair round the back, from ear to ear
    f = lambda u, v: hair_at(68 + u * 224, 22 * abs(math.sin(u * math.pi)) ** .4 - v * (36 + 18 * math.sin(u * math.pi)), 3 * abs(math.sin(math.pi * min(1, v + .12))) ** .5)
    return surface(f, np.linspace(0, 1, 15), np.linspace(0, 1, 7))


TOP = CY + R * TALL
EXTRA = {
    'bunches': lambda: two((R - 5, CY + 27, -4), (R + 9, CY + 5, -4), 10.5, 3),
    'tails': lambda: two((R - 1, CY + 12, -5), (R + 5, CY - 36, -3), 8.5, 5, .38, 7, 5),
    'thin tails': lambda: two((R - 1, CY + 12, -5), (R + 5, CY - 36, -3), 8.5, 5, .38, 5, 5),      # for a fringe that has used up the points
    'braids': lambda: two((R - 1, CY - 3, 0), (R - 3, CY - 47, 4), 6, 1.5, .45),
    'flips': lambda: two((R - 5, CY - 4, -4), (R + 8, CY - 25, 1), 8, 1, .6),
    'tail': lambda: [lock(1, (R - 1, CY + 10, -9), (R + 5, CY - 38, -5), 9, 6, .38, 9, 7)],
}
# hair number: fringe, length, then puff, flare, wave, spike and what is tied up. The numbers are the console's.
STYLES = {}
for style, numbers in {
    ('side', 'bob', 4, .25): (0, 116, 123), ('side', 'short'): (1, 48, 51, 55, 62, 70, 103, 109, 66), ('middle', 'short', 4.4): (2, 9, 44, 52), ('middle', 'bob', 4.5, .3): (3, 53, 50),
    ('flat', 'long', 4): (4, 20, 24, 100), ('side', 'nape', 4.2): (5, 69, 81, 84, 87, 98, 99, 102), ('high', 'long', 4): (6, 10, 82, 80), ('middle', 'long', 4.5, .1, 1.6): (7, 15, 29),
    ('middle', 'nape', 4, .1, 0, 1.5): (8, 22, 131), ('teeth', 'nape', 3.8): (11, 13, 25, 32, 37, 60, 94), ('side', 'bob', 4.4): (12, 16, 74, 77, 106), ('side', 'long', 4): (14, 85, 93, 95, 105, 128),
    ('middle', 'nape', 4): (17, 108), ('high', 'crop', 2.4): (18, 23, 36, 45, 88, 97, 89, 67), ('middle', 'short', 4, 0, 0, 0, 'flips'): (19,), ('flat', 'bob', 4.2): (21, 72, 124, 118, 35),
    ('flat', 'short'): (26, 91, 92, 113, 119, 122), ('middle', 'long', 4.2): (27, 42, 117, 130), ('middle', 'short', 3.6, 0, 0, 0, 'braids'): (28,), ('high', 'short', 4, 0, 0, 7): (31, 38, 43, 49),
    ('teeth', 'short'): (33, 40, 47, 56, 115), ('high', 'short', 3.2): (39, 59, 68, 86), ('flat', 'short', 3.6, 0, 0, 0, 'bunches'): (46, 79), ('high', 'short', 3, 0, 0, 0, 'bunches'): (114,),
    ('flat', 'short', 13): (54,), ('middle', 'bob', 4, .15): (58,), ('flat', 'nape', 3.6, 0, 0, 0, 'tail'): (61,), ('teeth', 'nape', 4, .3, 0, 3): (63, 64, 121, 120, 90), ('side', 'long', 4, .1, 1.6): (71, 96, 101),
    ('teeth', 'nape', 5, .3, 0, 6): (73, 75, 107, 125), ('high', 'short', 6, 0, 1.2, 3): (76, 83, 127), ('middle', 'short', 3.6, 0, 0, 0, 'tails'): (78,), ('teeth', 'short', 3.6, 0, 0, 0, 'thin tails'): (126,),
    ('flat', 'short', 3.6, 0, 0, 0, 'flips'): (104,), ('teeth', 'long', 4): (110,), ('flat', 'short', 3.6, 0, 0, 0, 'braids'): (111, 112), ('flat', 'long', 4.6, .15): (129,),
    'bald': (41, 65), 'hat': (34, 57), None: (30,)}.items():
    for number in numbers:
        STYLES[number] = style


def hair_for(i):
    return STYLES[i % 132]


def hair_mesh(style):
    if style == 'bald':
        return bald()
    if style == 'hat':
        return hair('high', 'short', 2)
    extra = EXTRA[style[6]]() if len(style) > 6 else []
    return join(hair(*style[:6]), *extra)


def hat():
    line = [(a, 33 - 25 * (abs(a) / 180) ** .7) for a in range(-180, 181, 20)]
    return cap(line, 6)


def beard(kind):
    """A shell over the jaw; its middle is the beard's anchor, low on the front of the chin."""
    face, top, reach = FACES[0], (-47, -46, -45)[kind], (34, 78, 88)[kind]
    _, y0, z0 = head_at(face, 0, -50)

    def f(u, v):
        lon = (u - .5) * 2 * reach
        up = top + (4, 40, 58)[kind] * min(1, abs(lon) / reach) ** 1.7          # below the mouth, and up the cheeks beside it
        lat = up - v * (up + 80)
        g = (1.2, 2.6, 3.4)[kind] * math.sin(min(1, .12 + v) * math.pi) ** .5 * (1 - (abs(lon) / reach) ** 6) + .2
        x, y, z = head_at(face, lon, lat, g)
        return x, y - y0 - (v ** 2 * (0, 4, 7)[kind] * max(0, 1 - abs(lon) / reach)), z - z0
    return surface(f, np.linspace(0, 1, 13), np.linspace(0, 1, 8))


def quad(w, h, z):
    return mesh([(-w, h, z), (w, h, z), (-w, -h, z), (w, -h, z)], [(0, 0, 1)] * 4, [(0, 0), (1, 0), (0, 1), (1, 1)], [0, 2, 1, 1, 2, 3])


# --- textures: red, green and blue pick the part's three colours, as the console's do ---

def tex(w, h, paint, flat=False, ss=8):
    """flat: only a shape, four bits of alpha a pixel. The game gives it its one colour."""
    im = Image.new('RGBA', (w * ss, h * ss), (0, 0, 0, 0))
    paint(ImageDraw.Draw(im), w * ss, h * ss)
    a = np.asarray(im, float) / 255
    a = a.reshape(h, ss, w, ss, 4)
    al = a[..., 3:].mean((1, 3))
    rgb = (a[..., :3] * a[..., 3:]).mean((1, 3)) / np.maximum(al, 1e-6)
    p = (np.concatenate([rgb, al], 2) * 15 + .5).astype(int)
    data = bytearray(w * h // 2 if flat else w * h * 2)
    for y in range(h):
        for x in range(w):
            m = 0
            for b in range(3):
                m |= (x >> b & 1) << (2 * b) | (y >> b & 1) << (2 * b + 1)
            k = ((y // 8) * (w // 8) + x // 8) * 64 + m
            r, g, b, al_ = p[y, x]
            if flat:
                data[k >> 1] |= int(al_) << (k & 1) * 4
                continue
            struct.pack_into('<H', data, k * 2, r << 12 | g << 8 | b << 4 | al_)
    return struct.pack('<2H4B', w, h, 1, 2 if flat else 10, 0, 0) + bytes(data)


RED, GREEN, BLUE, BLACK = (255, 0, 0, 255), (0, 255, 0, 255), (0, 0, 255, 255), (0, 0, 0, 255)


def el(d, w, h, cx, cy, rx, ry, c):
    d.ellipse(((cx - rx) * w, (cy - ry) * h, (cx + rx) * w, (cy + ry) * h), fill=c)


def arc(d, w, h, cx, cy, rx, ry, a, b, t, c):
    d.arc(((cx - rx) * w, (cy - ry) * h, (cx + rx) * w, (cy + ry) * h), a, b, fill=c, width=int(t * h))
    for q in (a, b):
        x, y = cx + (rx - t * h / w / 2) * math.cos(math.radians(q)), cy + (ry - t / 2) * math.sin(math.radians(q))
        el(d, w, h, x, y, t * h / w / 2, t / 2, c)


# An eye's outer corner is on the right as it is drawn here, a brow's outer end too; mirrored() turns them the console's way.
def mirrored(b):
    """A finished picture with left and right changed over."""
    w, h, _, fmt = struct.unpack_from('<2H2B', b)
    n = 1 if fmt == 2 else 4                                        # half bytes to a pixel
    q = np.frombuffer(b, 'u1', offset=8)
    q = np.stack([q & 15, q >> 4], 1).reshape(-1, n)
    y, x = np.mgrid[0:h, 0:w]
    at = lambda x: ((y // 8) * (w // 8) + x // 8) * 64 + sum((x >> k & 1) << 2 * k | (y >> k & 1) << 2 * k + 1 for k in range(3))
    out = np.zeros_like(q)
    out[at(x)] = q[at(w - 1 - x)]
    out = out.reshape(-1, 2)
    return b[:8] + (out[:, 0] | out[:, 1] << 4).astype('u1').tobytes()


def eye(kind):
    def p(d, w, h):
        if kind == 0:      # tall dot with a glint
            el(d, w, h, .5, .5, .25, .43, RED); el(d, w, h, .5, .54, .17, .31, BLUE); el(d, w, h, .5, .56, .1, .19, RED); el(d, w, h, .42, .36, .07, .1, GREEN)
        elif kind == 1:    # round, open
            el(d, w, h, .5, .5, .42, .42, RED); el(d, w, h, .5, .53, .36, .36, GREEN); el(d, w, h, .52, .54, .22, .29, BLUE); el(d, w, h, .52, .55, .12, .17, RED); el(d, w, h, .46, .42, .06, .08, GREEN)
        elif kind == 2:    # lidded
            el(d, w, h, .5, .56, .42, .34, RED); el(d, w, h, .5, .6, .36, .28, GREEN); el(d, w, h, .5, .58, .2, .27, BLUE); el(d, w, h, .5, .6, .11, .16, RED)
            d.rectangle((0, 0, w, h * .4), fill=(0, 0, 0, 0)); d.rounded_rectangle((w * .06, h * .33, w * .96, h * .47), h * .07, fill=RED)
        elif kind == 3:    # lashes
            el(d, w, h, .46, .54, .4, .38, RED); el(d, w, h, .46, .58, .34, .33, GREEN); el(d, w, h, .48, .57, .22, .31, BLUE); el(d, w, h, .48, .6, .12, .19, RED); el(d, w, h, .4, .44, .06, .08, GREEN)
            d.line((w * .78, h * .36, w * .97, h * .2), fill=RED, width=int(h * .08)); d.line((w * .82, h * .48, w * .99, h * .4), fill=RED, width=int(h * .07))
        elif kind == 4:    # smiling
            arc(d, w, h, .5, .72, .4, .4, 200, 340, .13, RED)
        elif kind == 5:    # shut, downwards
            arc(d, w, h, .5, .34, .4, .34, 20, 160, .12, RED)
        elif kind == 6:    # a small dot
            el(d, w, h, .5, .52, .17, .22, RED); el(d, w, h, .45, .46, .05, .06, GREEN)
        elif kind == 8:    # the standard one: a big dark eye under a lid
            el(d, w, h, .5, .54, .22, .22, BLUE); el(d, w, h, .5, .54, .12, .12, RED)
            arc(d, w, h, .5, .6, .47, .45, 205, 335, .1, RED)
        elif kind == 7:    # narrow
            el(d, w, h, .5, .54, .44, .2, RED); el(d, w, h, .5, .56, .37, .14, GREEN); el(d, w, h, .5, .55, .16, .15, RED)
        elif kind == 9:    # under a straight, slanting lid
            el(d, w, h, .46, .62, .18, .24, BLUE); el(d, w, h, .46, .62, .1, .13, RED); d.line((w * .08, h * .44, w * .94, h * .24), fill=RED, width=int(h * .1))
        elif kind == 10:   # a dark almond
            el(d, w, h, .5, .54, .3, .2, RED)
        elif kind == 11:   # squeezed shut
            d.line((w * .84, h * .24, w * .2, h * .52, w * .84, h * .8), fill=RED, width=int(h * .1))
        elif kind == 12:   # a line
            d.line((w * .1, h * .54, w * .9, h * .5), fill=RED, width=int(h * .1))
    return p


def mouth(kind):
    def p(d, w, h):
        if kind == 0:
            arc(d, w, h, .5, .3, .4, .42, 25, 155, .11, BLACK)
        elif kind == 1:    # open smile
            d.pieslice((w * .1, h * -.35, w * .9, h * .9), 0, 180, fill=BLACK); el(d, w, h, .5, .78, .2, .14, RED); d.rounded_rectangle((w * .2, h * .27, w * .8, h * .4), h * .05, fill=BLUE)
        elif kind == 2:    # flat
            d.rounded_rectangle((w * .16, h * .45, w * .84, h * .56), h * .05, fill=BLACK)
        elif kind == 3:    # lips
            el(d, w, h, .36, .43, .2, .15, RED); el(d, w, h, .64, .43, .2, .15, RED); el(d, w, h, .5, .58, .3, .18, RED); d.rounded_rectangle((w * .14, h * .47, w * .86, h * .54), h * .03, fill=BLACK)
        elif kind == 4:    # grin
            d.rounded_rectangle((w * .1, h * .3, w * .9, h * .72), h * .2, fill=BLACK); d.rounded_rectangle((w * .16, h * .37, w * .84, h * .65), h * .13, fill=BLUE); d.line((w * .16, h * .51, w * .84, h * .51), fill=BLACK, width=int(h * .03))
        elif kind == 5:    # unhappy
            arc(d, w, h, .5, .82, .38, .4, 210, 330, .11, BLACK)
        elif kind == 6:    # surprised
            el(d, w, h, .5, .5, .19, .34, GREEN); el(d, w, h, .5, .62, .12, .17, RED)
        elif kind == 8:    # a short straight line
            d.rounded_rectangle((w * .2, h * .44, w * .8, h * .56), h * .03, fill=BLACK)
        elif kind == 7:    # crooked
            arc(d, w, h, .42, .22, .44, .46, 20, 120, .11, BLACK)
        elif kind == 9:    # wavering
            for k in range(41):
                el(d, w, h, .12 + .019 * k, .5 + .07 * math.sin(k / 40 * 5 * math.pi), .05, .05, BLACK)
        elif kind == 10:   # wide open
            el(d, w, h, .5, .5, .36, .3, BLACK); el(d, w, h, .5, .62, .22, .13, RED)
    return p


def brow(kind):
    def p(d, w, h):
        if kind == 6:                                  # straight, low by the nose, thinner on the outside
            d.polygon([(w * .03, h * .5), (w * .1, h * .8), (w * .97, h * .3), (w * .9, h * .16)], fill=RED)
            return
        if kind == 7:                                  # a thin stroke
            d.line((w * .06, h * .66, w * .94, h * .3), fill=RED, width=int(h * .1))
            return
        if kind == 8:                                  # hanging
            arc(d, w, h, .5, .3, .36, .4, 30, 150, .13, RED)
            return
        t = [.2, .3, .13, .24, .18, .34][kind]
        if kind in (0, 1, 2):
            arc(d, w, h, .5, .82, .56, .56, 222, 318, t * .8, RED)            # over the eye, never down beside it
        elif kind == 3:
            d.rounded_rectangle((w * .06, h * (.5 - t / 2), w * .94, h * (.5 + t / 2)), h * t / 2, fill=RED)
        else:
            d.polygon([(w * .04, h * .62), (w * .2, h * .3), (w * .96, h * .42), (w * .3, h * (.45 + t))], fill=RED)
    return p


def glasses(kind):
    def p(d, w, h):
        if not kind:
            return
        t = int(h * .055)
        for s in (0, 1):
            x0, x1 = (.05, .44) if s == 0 else (.56, .95)
            box = (x0 * w, h * (.36 if kind == 2 else .28), x1 * w, h * (.64 if kind == 2 else .72))
            fill = (90, 90, 90, 215) if kind >= 6 else (255, 255, 255, 46)
            if kind in (3, 4, 8):
                d.ellipse((box[0], h * (.31 if kind == 4 else .24), box[2], h * (.69 if kind == 4 else .76)), fill=fill, outline=(255, 255, 255, 255), width=t)
            else:
                d.rounded_rectangle(box, h * (.08 if kind in (1, 2, 7) else .2), fill=fill, outline=(255, 255, 255, 255), width=t)
        d.line((w * .43, h * .44, w * .57, h * .44), fill=(255, 255, 255, 255), width=t)
    return p


def mustache(kind):
    def p(d, w, h):
        # half of it, from under the nose (the left edge) out to its tip; the mouth is in the middle of the picture
        long, thick, tip = [(.42, .07, .47), (.50, .10, .46), (.44, .035, .43), (.62, .06, .33), (.56, .12, .54)][kind - 1]
        n = 16
        mid = [(long * i / n, .41 + (tip - .41) * (i / n) ** 2) for i in range(n + 1)]
        wide = [thick / 2 * (.62 + .38 * math.sin(math.pi * min(1, i / n * 1.4))) * (1 - (i / n) ** 4) for i in range(n + 1)]
        d.polygon([(w * x, h * (y - a)) for (x, y), a in zip(mid, wide)] + [(w * x, h * (y + a)) for (x, y), a in reversed(list(zip(mid, wide)))], fill=RED)
    return p


def blush(d, w, h):
    for x in (.24, .76):
        el(d, w, h, x, .58, .09, .045, (255, 110, 100, 120))


def stubble(kind):
    def p(d, w, h):
        el(d, w, h, .5, .80, .15 - .04 * kind, .12, (255, 0, 0, 120))
        el(d, w, h, .5, .70, .055, .028, (0, 0, 0, 0))
    return p


def lines(d, w, h):
    for s in (-1, 1):
        d.arc((w * (.5 + s * .16) - w * .07, h * .52, w * (.5 + s * .16) + w * .07, h * .66), 0 if s > 0 else 90, 90 if s > 0 else 180, fill=(255, 255, 255, 110), width=int(h * .012))


def bridge(d, w, h):                                   # the line down one side of a nose and round its tip
    d.line([(w * x, h * y) for x, y in ((.54, .3), (.45, .5), (.41, .68), (.46, .78), (.6, .79))], fill=RED, width=int(h * .065), joint='curve')


def tip(d, w, h):
    arc(d, w, h, .5, .56, .24, .22, 15, 165, .055, RED)


def dots(d, w, h):
    for x in (.42, .58):
        el(d, w, h, x, .66, .04, .05, RED)


# Which of the kinds above stands in for each number.
# Which of these stands for which number on a console: compared with the real ones, so that a face means the same with either.
EYE = [3, 6, 8, 1, 8, 9, 7, 1, 1, 8, 3, 8, 8, 10, 12, 7, 9, 2, 6, 1, 8, 12, 7, 12, 3, 8, 12, 7, 3, 3, 7, 7, 8, 1, 10, 3, 7, 2, 2, 7, 3, 9, 3, 2, 2, 3, 3, 11, 2, 7, 7, 2, 7, 7, 3, 7, 1, 8, 3, 3, 4, 1]
BROW = [2, 1, 3, 2, 4, 5, 6, 0, 0, 3, 7, 1, 6, 8, 6, 0, 2, 1, 3, 3, 3, 6, 0, None]
MOUTH = [3, 3, 6, 2, 3, 3, 6, 3, 9, 0, 5, 3, 9, 3, 1, 7, 2, 4, 5, 0, 8, 0, 1, 8, 3, 0, 6, 3, 2, 1, 5, 8, 6, 0, 4, 9, 10]


def section(items):
    """items: bytes, None (absent) or an int (the same as that earlier item)."""
    table, data = [], b''
    for it in items:
        if isinstance(it, int):
            table.append(len(data) | (it + 1) << 22)
        else:
            table.append(len(data))
            data += it or b''
    table.append(len(data))
    most = max([len(i) for i in items if isinstance(i, bytes)] or [0])
    return struct.pack('<2H', len(items), min(most, 65535)) + struct.pack('<%dI' % len(table), *table) + data


def shared(n, pick, make):
    first, out = {}, []
    for i in range(n):
        k = pick(i)
        if k is None:
            out.append(None)
        elif k in first:
            out.append(first[k])
        else:
            first[k] = i
            out.append(make(k))
    return out


def main():
    hats = struct.pack('<18f', *[0, 0, 0, 0, CY + R, 0] * 3)
    none = [None]
    s = [[None] + [mesh(*beard(k)) for k in range(3)], shared(264, lambda i: 0 if hair_for(i) == 'hat' else None, lambda k: mesh(*hat()))]
    s.append([face_mesh(f) for f in FACES])
    s.append(none * COUNTS[3])
    s.append([quad(31, 25, 2.5)])
    s.append(shared(264, hair_for, lambda k: mesh(*hair_mesh(k), hats)))
    s.append([mask_mesh(f) for f in FACES])
    s.append([quad(9, 9, 7.4), quad(9, 9, 3.4)] + [0] * 16)
    noses = [((0, -2, 1.2), 4.6, (1, .8, .9)), ((0, -1, 1.2), 5.6, (.75, 1.15, .9)), ((0, -2.5, .8), 3.8, (1.4, .8, .8)), ((0, -2, .3), 3.2, (1, 1, 1)), ((.6, -2.4, -.4), 2.9, (.9, .9, .9))]
    s.append(shared(18, lambda i: {1: 4, 0: 3, 2: 3, 13: 4, 6: 1, 8: 1, 12: 1, 17: 1, 5: 2, 7: 2, 16: 2}.get(i, 0), lambda k: mesh(*ball(*noses[k], 10, 7))))
    s.append(none * COUNTS[9])
    s.append(shared(62, lambda i: EYE[i], lambda k: mirrored(tex(32, 32, eye(k)))))
    s.append(shared(24, lambda i: BROW[i], lambda k: mirrored(tex(32, 32, brow(k), True))))
    s.append([None] + [tex(32, 64, stubble(k), True) for k in range(2)])
    s.append([None if i == 0 else tex(32, 64, lines, True) if i == 1 else 1 for i in range(12)])
    s.append([None if i == 0 else tex(32, 64, blush) if i == 1 else 1 for i in range(12)])
    s.append([tex(64, 64, glasses(i)) for i in range(9)])
    s.append([None, tex(8, 8, lambda d, w, h: el(d, w, h, .5, .5, .46, .46, RED), True)])
    s.append(shared(37, lambda i: MOUTH[i], lambda k: tex(32, 32, mouth(k))))
    s.append([None] + [mirrored(tex(32, 32, mustache(i), True)) for i in range(1, 6)])
    s.append(shared(18, lambda i: {0: 2, 2: 2, 1: 1, 6: 1, 9: 1, 12: 1, 13: 1}.get(i, 0), lambda k: tex(32, 32, [tip, bridge, dots][k], True)))
    head, body, at = b'', b'', 4 + 80
    for items, n in zip(s, COUNTS):
        assert len(items) == n
        b = section(items)
        head += struct.pack('<I', at + len(body))
        body += b + b'\0' * (-len(b) % 4)
    out = struct.pack('<2H', 20, 0x509) + head + body
    open(sys.argv[1], 'wb').write(out)
    print('parts:', len(out), 'bytes')


if __name__ == '__main__':
    main()
