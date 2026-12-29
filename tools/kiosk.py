"""Draws what the kiosk sells, pixel by pixel, and the lockers it hangs in: romfs/kiosk.t3x and source/kioskart.h.
Usage: kiosk.py [sheet.png]"""
import math, os, subprocess, sys
import numpy as np
from PIL import Image
from props import outline
HERE = os.path.dirname(os.path.abspath(__file__))
R, Y, B, G = (255, 75, 58), (255, 198, 31), (61, 109, 255), (60, 214, 90)
W, INK, NAVY, TEAL, STEEL = (252, 252, 242), (6, 38, 52), (22, 66, 98), (58, 178, 176), (176, 204, 206)
PINK, ORANGE, SKY = (255, 138, 168), (255, 140, 40), (130, 206, 246)
IW, IH = 42, 38
def dark(c, k): return tuple(min(255, int(v * k)) for v in c)
def light(c, k): return tuple(int(v + (255 - v) * k) for v in c)
def new(w=IW - 2, h=IH - 2): return np.zeros((h, w, 4))
def put(a, x, y, c):
    if 0 <= x < a.shape[1] and 0 <= y < a.shape[0]: a[y, x] = tuple(v / 255 for v in c) + (1,)
def blot(a, f):
    """f(x, y) from the middle: a colour or None."""
    h, w = a.shape[:2]
    for y in range(h):
        for x in range(w):
            c = f(x + .5 - w / 2, y + .5 - h / 2)
            if c is not None: put(a, x, y, c)
    return a
def seg(x, y, p, q):
    dx, dy = q[0] - p[0], q[1] - p[1]; k = min(1, max(0, ((x - p[0]) * dx + (y - p[1]) * dy) / max(1e-6, dx * dx + dy * dy)))
    return math.hypot(x - p[0] - k * dx, y - p[1] - k * dy)

# ---- caps
def base_(c, band, x, y): return band if band and abs(x + (y - 6) * .22 - 1) < 3.4 else c
def cap(c, band=None, extra=None):
    def f(x, y):
        if extra and (e := extra(x, y)) is not None: return e
        y -= 3
        low = 7 + 4.5 * (abs(x) / 16) ** 2.2
        if y > low or y < -13: return None
        w = 16.5 * math.sqrt(max(0, 1 - ((9 - min(y, 9)) / 22) ** 2.4))
        if abs(x) >= w: return None
        if y > low - 2.6: return dark(c, .62)
        if y > low - 3.8: return light(base_(c, band, x, y), .22)
        base = c
        if band and abs(x + (y - 6) * .22 - 1) < 3.4: base = band
        if math.hypot(x + 7, y + 4) < 3.2 and x + y < -9: return light(base, .6)
        return dark(base, .8) if x + y * .3 > 8 or y > 4 else base
    return blot(new(), f)
def fin(x, y):
    # leans back over the crown, notched like a real one
    if -17 < y < -4 and -6 + (y + 17) * -.1 < x < 8 and x < -4 + (y + 17) * 1.05 and x > -9 + (y + 17) * .15: return (92, 122, 146) if x < 0 + (y + 17) * .5 else (70, 96, 120)
def petals(x, y):
    for cx, cy, c in ((-9, -1, PINK), (0, -6, Y), (9, -1, SKY), (-4, 5, W), (5, 4, ORANGE), (-12, 7, SKY), (12, 7, PINK)):
        d, a = math.hypot(x - cx, y - cy), math.atan2(y - cy, x - cx)
        if d < 1.4: return (150, 60, 40)
        if d < 3.4 + .9 * math.cos(5 * a): return c
def dots(c, d):
    def f(x, y):
        yy = y - 4
        if -13 < yy < 6 and abs(x) < 16 * math.sqrt(max(0, 1 - ((9 - yy) / 22) ** 2.4)) - .5 and math.hypot((x + 3 * (int(yy + 20) // 7 % 2) + 40) % 8 - 4, (yy + 20) % 7 - 3.5) < 1.9: return d
    return f
def frill(x, y):
    if 10 < y - 3.5 + 1.2 * math.sin(x * 1.3) * 0 < 14 and abs(x) < 18: return (W, (214, 226, 226))[int(x + 40) // 3 % 2]
# ---- eyes
def goggles(lens, frame=(74, 116, 178), wide=False):
    def f(x, y):
        u = abs(x)
        if wide:
            if u < 17 and abs(y) < 10 and u + abs(y) < 23 and not (u < 4 and y > 6):
                if u > 14 or abs(y) > 7 or u + abs(y) > 20 or (u < 6 and y > 3.5): return light(frame, .3) if y < -8 else frame
                if u + abs(y) > 18.4 or abs(y) > 6: return dark(lens, .7)
                return light(lens, .65) if -6 < x + y < -3 or -10 < x + y < -8.5 else lens if y < 2 else dark(lens, .84)
            return None
        d = math.hypot((u - 9) / 1.05, y)
        if d < 6: return light(lens, .75) if -5 < (x - math.copysign(9, x)) + y < -2.6 else light(lens, .5) if -1.6 < (x - math.copysign(9, x)) + y < -.4 else lens if y < 3 else dark(lens, .8)
        if d < 8.4: return light(frame, .25) if y < -5 else frame if y < 4 else dark(frame, .7)
        if u < 3 and abs(y) < 2: return STEEL
        if 14 < u < 20 and abs(y + (u - 14) * .35) < 2: return dark(frame, 1.25) if int(u) != 17 else W
    return blot(new(), f)
def clip():
    def f(x, y):
        d = abs(math.hypot(x, y + 3) - 8)
        if d < 1.7 and y < 4: return STEEL if x < 2 else dark(STEEL, .76)
        if math.hypot((abs(x) - 6) / .8, y - 7) < 5: return PINK if x < 0 else dark(PINK, .85)
    return blot(new(), f)
def disguise(x, y):
    """Nobody will know it is you."""
    HAIR, NOSE, u = (62, 44, 40), (246, 176, 142), abs(x)
    b = y + 11.5 - (u - 9) * .12 + (3.4 - .10 * (u - 8.6) ** 2)
    if 2.6 < u < 15.4 and 0 < b - 0 < 4.2: return light(HAIR, .22) if (u * .8 + y) % 4 < 1 else HAIR      # brows
    n = math.hypot(x / (3.2 + max(0, y + 3) * .30), (y - 1.6) / 6.6)
    if n < 1 or math.hypot((u - 4) / 2.6, (y - 4.8) / 2.5) < 1: return light(NOSE, .55) if math.hypot(x + 1.6, y - 1) < 1.5 else dark(NOSE, .82) if y > 6 or x > 3.6 else NOSE
    m = y - 10.4 - .055 * (u - 5.5) ** 2 + max(0, u - 11) * 1.5
    if u < 16 and abs(m) < 3.7 * math.sqrt(max(0, 1 - ((u - 5.2) / 11) ** 2)): return light(HAIR, .22) if (u - y) % 4 < 1 else HAIR
    d = math.hypot((u - 9) / 1.06, y + 3)
    if d < 7: return INK if d > 5 else W if 0 < x - math.copysign(9, x) - y - 3 < 2 and d < 4.4 else (196, 226, 234)
    if u < 3 and abs(y + 4) < 1.2 or 15 < u < 19 and abs(y + 4.4) < 1.2: return INK
def snake(x, y):
    """What gets a clog out of a pipe: a coiled spring with a corkscrew for a head. This one follows you about."""
    def spring(cx, cy, dx, dy, r):
        """on the cable near this place, which way it runs"""
        across = (x - cx) * -dy + (y - cy) * dx; run = (x - cx) * dx + (y - cy) * dy
        if abs(across) > r: return None
        w = (run + across * .5 + 40) % 3
        return dark(STEEL, .5) if w < 1 else light(STEEL, .7) if across < -r * .2 else STEEL
    # its neck comes up out of the coil
    for k in range(26, -1, -1):
        v = k / 26; cx, cy = 1 + 5.5 * math.sin(v * 3.6), 5 - 15 * v
        nx, ny = 5.5 * 3.6 * math.cos(v * 3.6), -15; l = math.hypot(nx, ny)
        if math.hypot(x - cx, y - cy) < 2.7 and v < .93:
            w = (v * 30) % 3; return dark(STEEL, .5) if w < 1 else light(STEEL, .7) if x < cx else STEEL
    hx, hy = -1.2, -10.5
    u, w = (hx - x) * .94 - (y - hy) * .34, (y - hy) * .94 - (x - hx) * -.34
    if -1 < u < 11 and abs(w) < 4.4 - u * .36: return dark(Y, .5) if (u + w * .7 + 20) % 4 < 1.5 else light(Y, .45) if w < -.4 else Y
    for q, (ry, rx) in enumerate(((6, 12.4), (9.6, 14.6))):
        d = math.hypot(x / rx, (y - ry - 1) / (rx * .36))
        if abs(d - .86) < .20 and (q or y > 5):
            a = math.atan2((y - ry - 1) / .36, x); s = int((a + 7) * rx / 2.6) % 3
            return dark(STEEL, .5) if s == 0 else light(STEEL, .7) if d > .9 and y > ry else STEEL
    if 13 < x < 18.6 and abs(y - 9 + (x - 13) * .5) < 2.2: return light(R, .3) if y < 8 - (x - 13) * .5 else R
# ---- moves: the figures off a pool's rule board
def figure(head, neck, hip, armL, armR, legL, legR, extra=()):
    sx = 3
    def f(x, y):
        if math.hypot(x - head[0], y - head[1]) < 4.3: return W
        pts = [(neck, hip, 3.4)]
        for limb, r in ((armL, 1.9), (armR, 1.9), (legL, 2.2), (legR, 2.2)):
            for p, q in zip(limb, limb[1:]): pts.append((p, q, r))
        if any(seg(x, y, p, q) < r for p, q, r in pts): return W
        for kind, *v in extra:
            if kind == 'arc':
                cx, cy, r, a0, a1 = v; a = math.degrees(math.atan2(y - cy, x - cx)) % 360
                if abs(math.hypot(x - cx, y - cy) - r) < .8 and (a0 <= a <= a1 or a0 <= a + 360 <= a1 or a0 <= a - 360 <= a1): return Y
            elif seg(x, y, v[0], v[1]) < .9: return Y
            
    return blot(new(), f)
def moves():
    H, n, h = (0, -12), (0, -3), (0, 5)
    legs = ([(-1.6, 5), (-3, 11), (-3, 16)], [(1.6, 5), (3, 11), (3, 16)])
    s = lambda *p: [(-3, -4), *p]; r = lambda *p: [(3, -4), *p]
    ray = lambda *v: tuple(('l', a, b) for a, b in v)
    return [
        figure(H, n, h, s((-7, 1), (-7, 6)), r((9, -4), (11, -12)), *legs, (('arc', 11, -12, 6, 290, 375), ('arc', 11, -12, 6, 190, 225))),
        figure(H, n, h, s((-10, 1), (-12, -4)), r((10, 1), (12, -4)), *legs, ray(((-15, -8), (-18, -10)), ((15, -8), (18, -10)), ((-17, -3), (-20, -3)), ((17, -3), (20, -3)))),
        figure(H, n, h, s((-8, 2), (-15, -3)), r((8, 2), (15, -3)), *legs, (('arc', -14, -9, 3, 180, 360), ('arc', 14, -9, 3, 180, 360))),
        figure(H, n, h, s((-12, -4), (-10, -13)), r((12, -4), (10, -13)), *legs, ray(((-15, -10), (-18, -12)), ((15, -10), (18, -12)), ((-16, -4), (-19, -4)), ((16, -4), (19, -4)))),
        figure((-2, -12), (-1, -3), (-3, 5), [(-4, -4), (-11, 0), (-6, 5)], [(2, -4), (9, -9), (14, -16)], [(-4, 5), (-9, 10), (-8, 16)], [(-2, 5), (4, 10), (9, 16)], ray(((10, 0), (14, 0)), ((11, 4), (17, 4)))),
        figure((3, -12), (0, -3), (-2, 5), [(-3, -3), (-9, 1), (-5, 6)], [(3, -3), (8, 1), (3, 4)], [(-3, 6), (-5, 11), (-5, 16)], [(-1, 6), (3, 11), (2, 16)], ray(((10, -15), (13, -17)), ((11, -11), (16, -11)), ((10, -7), (13, -5)))),
        figure((12, -3), (4, -7), (-6, -2), [(3, -5), (4, 2), (9, 6)], [(3, -8), (-4, -13), (-9, -10)], [(-7, -1), (-7, 8), (-7, 16)], [(-5, -1), (-3, 8), (-3, 16)], (('arc', 2, 0, 15, 290, 335),)),
        figure((9, -1), (1, 3), (-9, 5), [(1, 2), (4, -9), (13, -10)], [(1, 3), (3, 6), (4, 7)], [(-9, 5), (-14, 4), (-18, 6)], [(-9, 6), (-13, 7), (-17, 8)], tuple(('arc', x, 14, 3.4, 180, 360) for x in (-14, -7, 0, 7, 14)) + ray(((-16, 0), (-18, -3)), ((-12, -1), (-12, -4)))),
    ]
def moremoves():
    H, n, h = (0, -12), (0, -3), (0, 5)
    legs = ([(-1.6, 5), (-3, 11), (-3, 16)], [(1.6, 5), (3, 11), (3, 16)])
    s = lambda *p: [(-3, -4), *p]; r = lambda *p: [(3, -4), *p]
    ray = lambda *v: tuple(('l', a, b) for a, b in v)
    zig = lambda x, m: tuple(('l', (x + m * (2 if k % 2 else 0), -9 + k * 4), (x + m * (0 if k % 2 else 2), -5 + k * 4)) for k in range(4))
    return [
        figure((0, -11), (0, -2), h, s((-7, 1), (3, 2)), r((7, 1), (-3, -1)), [(-1.6, 5), (-1, 11), (-3, 16)], [(1.6, 5), (1, 11), (3, 16)], zig(-14, 1) + zig(14, -1)),
        figure((-6, -11), (-1, -3), (2, 5), [(-3, -3), (-10, 1), (-14, 4)], [(3, -4), (9, -10), (2, -15)], [(1, 5), (-5, 9), (-2, 14)], [(3, 5), (4, 11), (4, 16)], ray(((-12, -7), (-13, -5)), ((-15, -3), (-16, -1)), ((8, -17), (10, -19)), ((10, -14), (13, -15)))),
        figure(H, n, h, s((-11, -1), (-4, 5)), r((11, -1), (4, 5)), [(-1.6, 5), (-3, 11), (-3, 16)], [(1.6, 5), (6, 10), (9, 14)], ray(((12, 16), (16, 16)), ((13, 12), (16, 10))) + (('arc', -13, -12, 4.4, 0, 360), ('l', (-13, -12), (-13, -15)), ('l', (-13, -12), (-11, -12)))),
        figure((3, -11), (-1, -5), (-5, 2), [(-1, -4), (3, 0), (6, 3)], [(1, -4), (5, -1), (6, 3)], [(-4, 3), (4, -1), (4, 6)], [(-4, 3), (5, 1), (5, 7)], ray(((-10, -8), (-10, -14)), ((-6, -11), (-6, -16))) + (('arc', -9, 18, 6, 200, 300), ('arc', 9, 18, 6, 240, 340), ('l', (0, 11), (0, 15)))),
        figure(H, n, h, s((-10, 1), (-7, -8)), r((10, 1), (7, -8)), *legs, ray(((-10, -16), (-13, -18)), ((10, -16), (13, -18)), ((0, -18), (0, -17)), ((-12, -11), (-16, -11)), ((12, -11), (16, -11)))),
        figure((4, -8), (0, -2), (-2, 5), [(-1, -2), (1, 4), (2, 9)], [(1, -2), (5, 3), (6, 8)], [(-3, 6), (-4, 11), (-4, 16)], [(-1, 6), (1, 11), (3, 16)], (('arc', 13, -5, 2.4, 0, 360), ('arc', 16, -11, 1.6, 0, 360), ('l', (10, 0), (11, -1)))),
        figure((0, -7), (0, 2), (0, 8), [(-3, 1), (-9, -1), (-3, -5)], [(3, 1), (9, -6), (9, -15)], [(-1.6, 8), (-6, 12), (-4, 16)], [(1.6, 8), (6, 12), (4, 16)], tuple(('arc', x, 14, 4, 180, 360) for x in (-15, 15)) + (('l', (13, -17), (15, -19)), ('l', (5, -17), (4, -19)))),
        figure((2, -12), (0, -3), h, s((-8, 1), (-5, 6)), r((7, 0), (-4, -5)), *legs, tuple(('l', p, (p[0] - 1, p[1] + 1)) for p in ((-9, -6), (-12, -4), (-10, -1), (-14, 0), (-12, 4), (-15, 6), (-11, 8)))),
    ]
# ---- towels: the cloth the name hangs on
def cloth(k, x, y, w, h):
    if k == 0: return (R, W)[x // 6 % 2]
    if k == 1: return B if (x // 6 + y // 6) % 2 else light(B, .55)
    if k == 2: return Y if math.hypot(x % 12 - 5.5, (y + 6 * (x // 12 % 2)) % 12 - 5.5) > 3.2 else W
    if k == 3: return [(20, 120, 150), TEAL, SKY, W][int(y + 2.4 * math.sin(x * .42)) // 5 % 4]
    if k == 4: return [R, ORANGE, Y, G, B][min(4, y * 5 // h)]
    if k == 5: return ORANGE if (x + 40 - abs(y - h // 2)) // 6 % 2 else (255, 236, 190)
    if k == 6:                                                            # a lane line down the middle, like the pool's floor
        return NAVY if abs(y - h / 2 + .5) < 3 and 8 < x < w - 8 or abs(y - h / 2 + .5) < 7 and (8 < x < 13 or w - 13 < x < w - 8) else TEAL
    if k == 7: return INK if x // 8 % 2 == y // 8 % 2 else W
    if k == 8:                                                            # what the two taps give, meeting in the middle
        m = x - w / 2 + 3.4 * math.sin(y * .55) + 1.6 * math.sin(y * 1.3 + 1)
        if abs(m) < 1.6: return W
        c, l = (R, ORANGE) if m < 0 else (B, SKY)
        return l if abs(y - h / 2 + .5 + 2.2 * math.sin(m * .16) - 7) < 1.3 or abs(y - h / 2 + .5 + 2.2 * math.sin(m * .16 + 2) + 6) < 1.3 else c
    if k == 9:                                                            # fresh paint, running
        i = x // 7; n = noise(i * 13 + 5, 3); low = h * (.24 + .56 * n); u = abs(x % 7 - 3)
        if y < 5 + (h > 30) * 3 or u < 3 and y < low or u < 3 and (u ** 2 + (y - low) ** 2) < 7.5: return light(R, .55) if u == 2 and x % 7 < 3 and 2 < y < low else R
        return W
    if k == 10:                                                           # flip-flops, every one of them a left one
        i = x // 14; x0, y0 = x - i * 14 - 6.5, (y + i % 2 * 9) % 18 - 8.5; c = (Y, PINK, W, G)[(i + (y + i % 2 * 9) // 18) % 4]
        d = (y0 / 7.6) ** 2 + ((x0 + (y0 < 0) * .8 - y0 * .06) / (3.4 if y0 > 0 else 4.2)) ** 2
        if d > 1: return (28, 92, 128)
        if abs(abs(x0 + .6) - (y0 + 5) * .55) < .9 and -5 < y0 < 1: return INK
        return dark(c, .84) if d > .66 else c
    if k == 11:                                                           # what floats about in every pool
        for i in range(-1, w // 17 + 2):
            for j in range(-1, h // 13 + 2):
                a = noise(i + 40, j + 7) * math.pi; dx, dy = x - i * 17 - (j % 2) * 8 - 5, y - j * 13 - 5; p, q = dx * math.cos(a) + dy * math.sin(a), dy * math.cos(a) - dx * math.sin(a)
                if abs(p) < 7.2 and abs(q) < 2.9 and abs(p) + abs(q) < 9.2:
                    c = (238, 184, 140) if (i + j) % 3 else PINK
                    return light(c, .5) if abs(p) < 2.4 else dark(c, .78) if int(p + 40) % 2 == 0 and int(q + 40) % 2 == 0 and abs(p) > 3 else c
        return (120, 206, 210)
    if k == 12:                                                           # an arm with suckers, from hem to hem
        for o in range(-1, w // 46 + 2):
            m = h / 2 + (h / 2 - 5) * math.sin((x + 8) * .137); d = y - m; t = 5.2
            if abs(d) < t:
                if d > 1.2 and (x % 6 - 2.5) ** 2 + (d - 2.8) ** 2 < 3.4: return (252, 206, 220) if (x % 6 - 2.5) ** 2 + (d - 2.8) ** 2 > .8 else (150, 74, 150)
                return light((178, 92, 190), .3) if d < -3 else (178, 92, 190) if d < 2 else (214, 130, 204)
        return (24, 78, 104) if (x + y) % 9 else (40, 104, 130)
    if k == 13:                                                           # the pool after closing: the moon, and what the water makes of it
        cx, cy = w * .17, h * .30
        d = math.hypot(x - cx, (y - cy))
        if d < 4.6: return (255, 244, 196) if math.hypot(x - cx - 1.6, y - cy + 1) > 1.6 else (232, 214, 160)
        if y < h * .55: return W if noise(x, y) > .985 else (22, 30, 74)
        if abs(x - cx) < 6 - abs((y * 3) % 7 - 3) and y % 3: return (240, 222, 160)
        return (70, 104, 176) if (x + (y // 3 % 2) * 7 + int(3 * math.sin(y))) % 15 < 5 and y % 3 == 0 else (28, 48, 108)
    if k == 14:                                                           # your sand, as it lies
        f = lambda a, b, c: b + a * math.sin(x * c + b)
        c = B if y > h * .80 + f(1.6, 0, .11) else G if y > h * .58 + f(2.4, .4, .085) else R if y > h * .36 + f(2.2, .8, .10) else Y if y > h * .12 + f(1.8, .3, .13) else (250, 240, 214)
        n = noise(x + 9, y + 5)
        return light(c, .28) if n > .86 else dark(c, .86) if n < .13 else c
    if k == 16:                                                           # seven of them, and the seventh is the tall one
        TONE = ((16, 48, 96), (22, 72, 128), (28, 100, 156), (42, 134, 182), (70, 166, 200), (110, 196, 214), (160, 222, 228))
        for q in range(6, -1, -1):                                        # the nearest lies lowest and covers the others
            z = 6 - q; top = h * (.10 + .125 * q) - (h * .05 if z == 6 else 0) + (1.2 + (z == 6) * 1.6) * math.sin(x * (.19 + .012 * q) + q * 1.9)
            if y >= top: return W if y < top + 1.3 + (z == 6) or y < top + 3 and (x + q * 7) % 11 < 3 else TONE[q]
        return (252, 214, 120)
    # a plug on its chain of beads
    m = h * .42 + h * .17 * math.sin(x * .10); i = x % 5 - 2
    if w * .80 < x < w * .80 + 13:
        px_, py_ = x - w * .80 - 6.5, y - h / 2
        if abs(py_) < 8 and abs(px_) < 6.5 - (py_ > 0) * 1.2 and not (abs(px_) > 5 and abs(py_) > 6.4): return light((66, 72, 84), .35) if py_ < -5.6 else INK if -5.6 < py_ < -4.2 else (66, 72, 84) if px_ < 3 else (46, 50, 60)
    if x < w * .80 and i * i + (y - round(m)) ** 2 < 4.4: return W if i < 0 and y < m else (188, 206, 210) if i < 2 else (120, 142, 150)
    if x < w * .80 and abs(y - round(m)) < 1: return (120, 142, 150)
    return (74, 190, 168) if (x // 12 + y // 8) % 2 else (90, 204, 182)
def towelicon(k):
    a = new(34, 30)
    for x in range(34):
        low = 28 + round(math.sin(x * .42) * 1.1)
        for y in range(2, low):
            c = cloth(k, x, y - 2, 34, 26)
            f = 1 + .1 * math.cos(x * .42)
            put(a, x, y, tuple(min(255, int(v * (f if y < low - 2 else .74))) for v in c))
    for x in (5, 27):
        for y in range(6): put(a, x, y, W if y < 4 else STEEL); put(a, x + 1, y, STEEL)
    return a
# ---- ropes
def bead(c):
    a = np.zeros((10, 8, 4))
    for y in range(10):
        for x in range(8):
            if y in (0, 9) and x in (0, 7): continue
            t = (y - 4.5) / 5; k = (.62 if t > .45 else .84 if t > .05 else 1) - .1 * (x > 5)
            put(a, x, y, tuple(int(v * k) for v in c))
    for y in (1, 2):
        for x in (2, 3, 4): a[y, x, :3] = a[y, x, :3] * .5 + .5
    return a
ROPES = [(R, W), (B, Y), (G, W), (PINK, SKY), ((66, 98, 158), ORANGE), ((90, 60, 150), (190, 160, 240)),
         (R, Y, B, G), (Y, (44, 42, 50)), ((236, 78, 92), (238, 250, 214), (48, 146, 84)), ((184, 122, 70), (238, 206, 152)), ((52, 46, 58), (255, 146, 190), (250, 204, 74), (246, 244, 236))]
def ropeicon(k):
    a = new(42, 34)
    for oy, off in ((5, 0), (20, 2)):
        for i in range(-1, 6):
            b = bead(ROPES[k][(i + off + 1) // (3 if len(ROPES[k]) < 3 else 2) % len(ROPES[k])]); y = oy + round(1.3 * math.sin(i * .9 + oy)); x = 1 + i * 8
            for yy in range(10):
                for xx in range(8):
                    if b[yy, xx, 3] and 0 <= x + xx < 42: a[y + yy, x + xx] = b[yy, xx]
    return a
# ---- the locker itself
FW, FH = 58, 70
def locker(open_):
    """Pressed steel, enamelled; the front is a pane of wired glass. Open: the leaf stands out to the left and a lamp is on inside."""
    a = np.zeros((FH, FW, 4)); face = (44, 118, 142)
    for y in range(FH):
        for x in range(FW):
            c = face
            if x == 0 or y == 0: c = light(face, .35)
            if x == FW - 1 or y == FH - 1: c = dark(face, .5)
            if 5 <= x < 53 and 5 <= y < 51:                              # the opening
                c = (20, 62, 86) if not open_ else (120, 196, 196) if y < 47 else (84, 156, 162)
                if open_ and (y < 8 or x > 49): c = (98, 174, 178)
                if open_ and x < 8: c = (78, 148, 156)
                if x in (5, 52) or y in (5, 50): c = dark(face, .42) if (x == 5 or y == 5) else light(face, .3)
            if y in (57, 60, 63) and 8 <= x < 34: c = dark(face, .45)    # vents
            if y in (58, 61, 64) and 8 <= x < 34: c = light(face, .25)
            put(a, x, y, c)
    for y in range(8, 11):
        for x in range(26, 32):
            if open_ and (x - 29) ** 2 + (y - 7) ** 2 < 12: put(a, x, y, W)
    return a
def leaf():
    """The door, swung out: seen nearly from its edge."""
    a = np.zeros((FH - 2, 9, 4)); c = (70, 150, 170)
    for y in range(FH - 2):
        for x in range(9):
            top = (8 - x) // 3
            if y < top or y >= FH - 2 - top: continue
            put(a, x, y, light(c, .4) if x == 0 else (150, 206, 220) if 2 <= x <= 5 and 7 < y < 48 else dark(c, .8) if x > 6 else c)
    return outline(a, INK)[1:-1, 1:-1]
def badge():
    def f(x, y):
        x, y = x * 1.75, y * 1.75; d = math.hypot(x, y)
        if d < 12.4:
            if d > 11: return light(B, .3) if int(math.degrees(math.atan2(y, x)) + 360) // 12 % 2 else dark(B, .8)
            if abs(abs(x) - 3.5) < .9 and abs(y) < 8 or abs(x) < 3.5 and int(y / 1.75 + 40.5) % 3 == 0 and abs(y) < 7: return W
            return B
    return blot(new(15, 15), f)
# ---- hats: things from the pool, on a head
BRASS, ROSE, PURPLE = (220, 166, 74), (255, 154, 196), (255, 92, 154)
def bucket(x, y):
    y += 1
    if abs(math.hypot(x / 17, (y - 8) / 9) - 1) < .085 and y > 9: return STEEL if y < 15 else W
    if 6 <= y < 10 and abs(x) < 17.5: return light(R, .3) if y < 7 else dark(R, .74) if y >= 9 or x > 12 else R
    if -15 < y < 6:
        w = 11 + (y + 15) * .2
        if abs(x) < w:
            c = W if -5 < y < 0 else R
            return light(c, .5) if -w + 2 < x < -w + 4.6 else dark(c, .78) if x > w - 4.5 or y < -13.4 and x > 2 else c
def visor(x, y):
    if y > 1.5 and (x + 3) ** 2 / 270 + (y - 1.5) ** 2 / 105 < 1: return dark(R, .7) if (x + 3) ** 2 / 270 + (y - 1.5) ** 2 / 105 > .78 else light(R, .35) if y < 3.4 else R
    d = (x / 17.5) ** 2 + ((y + 3) / 9) ** 2
    if d < 1 and y > -8 + abs(x) * .1: return None if (x / 13) ** 2 + ((y + 5.5) / 6) ** 2 < 1 else light(W, 1) if x < 6 else (206, 220, 222)
    if d < 1 and d > .72: return (184, 202, 206)
def boat(x, y):
    top = -15 + abs(x) * 1.25
    lines = int(y + 40) % 3 == 0 and int(x * .7 + 40) % 6 != 0
    if y > 3 + (0 if abs(x) < 6 else -(abs(x) - 6) * .75) and y < 13 - abs(x) * .16 and abs(x) < 19.5:
        return (156, 164, 170) if lines and y > 1 else dark(W, .86) if x > 9 else W
    if y > top and y < 6 and abs(x) < 15:
        if y < -5: return (216, 72, 64) if y > -9 and abs(x) < 6 else (236, 236, 226)
        return (170, 176, 182) if lines else (226, 228, 220) if x > 0 else (240, 240, 230)
def parasol(x, y):
    if abs(x) < 1.1 and -2 < y < 15: return STEEL if x < 0 else dark(STEEL, .75)
    if ((x / 14) ** 2 + ((y - 15) / 3.4) ** 2 < 1) and y > 12.6: return W if x < 5 else (206, 220, 222)
    if math.hypot(x, y + 14.5) < 2.2: return R
    d = (x / 19.5) ** 2 + ((y + 1) / 13) ** 2
    if d < 1 and y < -1 + 2.2 * abs(math.sin((x + 19.5) / 39 * 5 * math.pi)) - 1:
        k = x / max(.1, 19.5 * math.sqrt(max(.02, 1 - ((y + 1) / 13) ** 2)))
        c = (R, W, Y, W, B)[min(4, max(0, int((k + 1) * 2.5)))]
        return dark(c, .82) if y > -3.4 else light(c, .4) if d > .8 and x < -3 else c
def cone(x, y):
    a = x * math.cos(.12) + y * math.sin(.12); b = -x * math.sin(.12) + y * math.cos(.12)
    if 9 < b < 14 and abs(a) < 17: return light(ORANGE, .25) if b < 10.4 else dark(ORANGE, .72) if b > 12.4 else dark(ORANGE, .9)
    w = 2.2 + (b + 17) * .37
    if -17 < b <= 9 and abs(a) < w:
        c = W if -9.5 < b < -4.5 or 0 < b < 5 else ORANGE
        return light(c, .5) if -w + 1.4 < a < -w + 3.4 else dark(c, .78) if a > w * .42 else c
def jelly(x, y):
    d = (x / 16) ** 2 + ((y - 1) / 17) ** 2
    edge = 1.5 + 1.6 * math.cos(x * 1.15)
    if d < 1 and y < edge:
        for cx, cy in ((-5, -7), (5, -7), (0, -3.6), (0, -11)):
            if abs(math.hypot(x - cx, y - cy) - 2.8) < 1: return PURPLE
        return light(ROSE, .75) if y > edge - 2.2 or (x + 8) ** 2 + (y + 8) ** 2 < 7 else light(ROSE, .28) if x < 4 else ROSE
    for i, r in enumerate((-13, -8, -2.6, 3, 8.4, 13)):
        if edge - 1 <= y < 12 + i * 3 % 5 and abs(x - r - 1.5 * math.sin(y * .5 + i)) < 1.25: return PURPLE if i % 2 else light(ROSE, .4)
def castle(x, y):
    if abs(x) < .8 and y < -10: return W
    if 0 < x < 8 and -18 < y < -12 and abs(y + 15) < 3 - x * .36: return R
    if y > 5 and abs(x) < 15 + (y - 5) * .35 and y < 15:
        if x ** 2 + ((y - 15) * .8) ** 2 < 14: return dark(NAVY, 1)
        return light(Y, .4) if y < 6.4 else dark(Y, .74) if noise(int(x), int(y)) > .86 or y > 13.4 else dark(Y, .88) if x > 10 else Y
    for cx, w, top, c in ((0, 6.5, -9, B), (-11, 5, -3, R), (11, 5, -1, G)):
        if abs(x - cx) < w and y < 6 and (y > top + 2.5 or y > top and int(x - cx + 40) % 4 < 2):
            if abs(x - cx) < 1.4 and top + 5 < y < top + 9: return NAVY
            return light(c, .4) if x - cx < -w + 2 else dark(c, .78) if x - cx > w - 2.4 or noise(int(x) + 9, int(y)) > .9 else c
def noise(x, y): return (x * 374761393 + y * 668265263 ^ (x * 374761393 + y * 668265263) >> 13) * 1274126177 % 4294967296 / 4294967296
def diver(x, y):
    if abs(y + 16) < 1.5 and abs(x) < 6: return R
    if abs(x) < 2.4 and -15 < y < -12: return dark(BRASS, .6)
    if 13 < y < 17.5 and abs(x) < 15: return light(BRASS, .3) if y < 14.4 else dark(BRASS, .7)
    d = math.hypot(x, y - 1)
    if d < 14.5:
        e = math.hypot(x, y - 2)
        if e < 8.2: return (150, 214, 226) if -9 < x + y - 2 < -5.6 or -4 < x + y - 2 < -2.8 else (28, 76, 100) if y < 6 else (38, 96, 120)
        if e < 11.4: return dark(BRASS, .5) if abs(math.sin(math.atan2(y - 2, x) * 4)) < .2 and e > 9.2 else light(BRASS, .45) if x + y < 0 else BRASS
        return light(BRASS, .25) if x < -8 and y < -2 else dark(BRASS, .72) if x + y > 9 else dark(BRASS, .92)
    if 14 <= abs(x) < 17 and abs(y - 1) < 4: return dark(BRASS, .62)
FOAM = (R, Y, B, G)
def noodles(x, y):
    for k, (a, l, d) in enumerate(((-1.25, 17, 9), (1.25, 17, 9), (-.8, 20, 6), (.8, 20, 6), (-.38, 21, 2.5), (.4, 21, 2.5), (0, 20, 0))):      # the outer ones hang over
        for j in range(15):
            s = j / 14; px = math.sin(a) * l * s * .95 + (1 if a > 0 else -1 if a < 0 else 0) * d * s * s * .35; py = 11 - math.cos(a) * l * s * 1.35 + d * s ** 3 * 1.3
            if math.hypot(x - px, y - py) < 2.5:
                c = FOAM[k * 3 % 4]
                return dark(c, .5) if j == 14 and math.hypot(x - px, y - py) < 1.3 else light(c, .35) if x - px < -.9 else dark(c, .84) if x - px > 1.2 else c
    if (x / 11) ** 2 + ((y - 13) / 3.4) ** 2 < 1: return W if y < 14 else STEEL
def bowl(x, y):
    if 12 < y < 16 and abs(x) < 9.5 + (y - 12) * .5: return light(B, .3) if y < 13.2 else dark(B, .8) if y > 15 else B
    d = math.hypot(x, y + 1)
    if d < 15.5 and y > -12.5:
        if y < -10.8: return light(SKY, .7)
        if d > 14: return light(SKY, .55) if x + y < 0 else dark(SKY, .82)
        if -10 < x < -7.6 and -6 < y < 2: return W
        if y > 8 + .8 * math.sin(x * 1.1): return light(Y, .4) if y < 9.6 else dark(Y, .86) if noise(int(x), int(y)) > .75 else Y
        f, t = ((x - 1) / 5.2) ** 2 + ((y - 1.5) / 3.3) ** 2, x - 5.6
        if f < 1: return INK if math.hypot(x + 2, y - .8) < .9 else light(ORANGE, .4) if y < .2 else ORANGE
        if 0 < t < 4.4 and abs(y - 1.5) < .8 + t * .75: return dark(ORANGE, .86)
        if y > -4.4 + .5 * math.sin(x * .8): return light(SKY, .6) if y < -3.2 + .5 * math.sin(x * .8) else SKY
        return light(SKY, .72)
def sprinkler(x, y):
    if (x / 12) ** 2 + ((y - 13) / 3.6) ** 2 < 1: return light(G, .3) if y < 11.6 else dark(G, .8) if y > 14.4 else G
    if abs(x) < 2.2 and 0 < y < 11: return light(G, .3) if x < -.6 else G
    if math.hypot(x, y + 1) < 3.6: return light(R, .4) if x + y < -2.6 else R
    u = abs(x)
    if 3 < u < 12.5 and abs(y + 1 - (0 if u < 10.5 else (10.5 - u) * 1.1)) < 1.5: return light(BRASS, .4) if y < -1.4 else BRASS
    for k in range(1, 8):
        s = k / 7; px, py = 12.4 + 5.6 * s, -5 - 11 * s + 17 * s * s * .95
        if math.hypot(u - px, y - py) < 1.25 and k % 7 != 3: return light(SKY, .5) if k % 2 else SKY
def board(x, y):
    if math.hypot(x - 10, y + 9) < 6.6:
        a = math.atan2(y + 9.5, x - 9.5); c = (R, W, B, W, Y, W)[int((a + math.pi + .4) / 1.0472) % 6]
        return light(W, .5) if math.hypot(x - 7.4, y + 11.6) < 1.3 else dark(c, .84) if x - 10 + y + 9 > 5 else c
    top = 1.2 + max(0, x + 5) ** 2 * .009
    if -18 < x < 18.5 and 0 <= y - top < 3.2: return dark((236, 210, 150), .72) if y - top > 2 else R if x > 13 else (252, 232, 176)
    for at in (-13, -4):
        if y > top and y < 13 and abs(abs(x - at) - (y - 1) * .24 - .6) < 1.1: return STEEL if x < at else dark(STEEL, .72)
    if (x / 12) ** 2 + ((y - 14) / 3) ** 2 < 1: return light(B, .3) if y < 13 else B
def plug(x, y):
    if y < 3:                                                              # the chain, up to both sides
        for k in range(9):
            s = k / 8; px, py = 13 * math.sin(s * 1.45), 2.2 - 19 * s
            d = math.hypot(abs(x) - px, y - py)
            if d < 1.75: return light(STEEL, .5) if d < .8 else STEEL
    if math.hypot(x, y - 3.4) < 3.2 and math.hypot(x, y - 3.4) > 1.4: return BRASS
    d = (x / 10.5) ** 2 + ((y - 10.4) / 7.4) ** 2
    if d < 1: return (96, 98, 106) if d > .62 and x + (y - 10) < -4 else (50, 52, 60) if d > .55 else light(STEEL, .4) if x + y < 7 and d < .34 else STEEL if d < .34 else (66, 68, 76)
def bubbles(x, y):
    for cx, cy, r in ((-5, 4, 9.6), (9, -5, 6.6), (-9, -12, 4), (11, 10, 4.4), (2, -13.5, 2.4)):
        d = math.hypot(x - cx, y - cy)
        if d < r:
            if math.hypot(x - cx + r * .38, y - cy + r * .40) < r * .22: return W
            if d > r - 1.5: return (240, 206, 240) if x - cx < y - cy else (190, 240, 236)
            return (208, 236, 246) if d < r * .62 else (186, 226, 242)
def balloon(x, y):
    d = (x / 12.5) ** 2 + ((y + 5) / 13.5) ** 2
    if d < 1:
        k = x / max(.1, 12.5 * math.sqrt(max(.02, 1 - ((y + 5) / 13.5) ** 2)))
        c = (B, W, R, W, Y)[min(4, max(0, int((math.asin(max(-1, min(1, k))) / math.pi + .5) * 5)))]
        return W if y < -17 else light(c, .6) if (x + 5) ** 2 + (y + 10) ** 2 < 6 else dark(c, .82) if x > 7.6 else c
    if 8 <= y < 10.4 and abs(x) < 1 + (y - 8) * .7: return R
    if y >= 10 and abs(x - 1.8 * math.sin((y - 10) * .7)) < .8: return W
def cape(x, y):
    u = abs(x); half = 7 + (y + 15) * .33 + .8 * math.sin(y * .5)
    if (x / 3.4) ** 2 + ((y + 13) / 2.8) ** 2 < 1: return light(R, .25) if y < -13.4 else dark(R, .86)
    if -16.5 < y < -10.5 and u < 9 and abs(y + 15.4 - (3.2 - u * .28)) < 2: return R
    if -13.5 < y < 15 + 1.1 * math.cos(x * .8) and u < half:
        if u < 2.4 - (y + 12) * .02 and y < 1: return dark(R, .5)           # open down the front
        f = (x + half) / (2 * half) * 8; c = R if int(f) % 2 == 0 else W
        if 8 < y < 10.6: c = W
        if y >= 10.6: c = R
        return dark(c, .80) if f % 1 > .74 else c
def scarf(x, y):
    """A piece of lane rope, worn like a boa: round the neck, both ends down."""
    P = [(7.6 * math.cos(a), -10 + 3.6 * math.sin(a)) for a in (math.pi * (1 + k / 6) for k in range(7))]
    P = [(-9 - .5 * math.sin(k), 13 - k * 4.4) for k in range(5)] + P + [(9 + .5 * math.sin(k * 2), -5 + k * 4.4) for k in range(4)]
    for k, (cx, cy) in reversed(list(enumerate(P))):
        up = 5 <= k < 11; a, b = (2.5, 3.3) if up else (3.5, 2.5)
        if (abs(x - cx) / a) ** 2.6 + (abs(y - cy) / b) ** 2.6 < 1: c = R if k // 2 % 2 else W; return light(c, .4) if x - cx < -1 and y - cy < 0 else dark(c, .78) if x - cx > 1.4 or y - cy > 1.5 else c
    if any(abs(x - s) < 1 and 12 < y < 17 for s in (-9, 9)): return STEEL
def flagline(x, y):
    """The flags from over the pool, on their line."""
    m = lambda u: -9 + 6 * math.cos(u / 19 * math.pi / 2)
    if abs(y - m(x)) < .9: return W
    k = int((x + 19) // 7.6); cx = -19 + 7.6 * (k + .5); t = (y - m(cx)) / 11.5
    if 0 <= k < 5 and 0 < t < 1 and abs(x - cx - t * (1 if k % 2 else -1)) < 3.4 * (1 - t): c = (R, W, B, Y, G)[k]; return dark(c, .80) if x - cx > 1 - t else light(c, .3) if t < .16 else c
def handful(x, y):
    """Sand of every colour that runs out of somebody's fist."""
    q = lambda v: int((v + 50) // 2); c = (R, Y, B, G)[int(noise(q(x) + 60, q(y)) * 97) % 4]
    if (x / 8.4) ** 2 + ((y + 9.5) / 6) ** 2 < 1 or -9 < y < -3 and abs(x) < 8.4:      # the fist, four fingers and a thumb over them
        if y > -9 and abs((x + 8.4) % 4.2 - 4.2) < .9 and y < -3.6: return (178, 196, 198)
        return light(STEEL, .5) if y > -4.4 else W
    if y < -9 and 6 < x < 11 and y > -14: return W
    if -13 < x < -8 and -12 < y < -5: return (92, 122, 200) if x > -11.6 else (70, 98, 172)      # a cuff
    if y >= -3:
        for k, cx in enumerate((-4, 3)):
            if abs(x - cx - 1.2 * math.sin(y * .35 + k * 2)) < 2.4 and noise(q(x), q(y) + 70) > .06 + max(0, y) * .022: return c
    if y > 13 + abs(x) * .22 + noise(q(x), 99) * 1.5 and abs(x) < 15: return c
def lockerkey(x, y):
    """The key to a locker, on its band."""
    d = math.hypot(x / 12.5, (y + 6) / 7.4)
    if .74 < d < 1: return light(R, .35) if y < -11 else dark(R, .74) if y > -1 and d > .9 else R
    if math.hypot(x - 1, y - 1.6) < 3 and math.hypot(x - 1, y - 1.6) > 1.3: return STEEL
    u, v = x - 5, y - 9
    if abs(u) < 5 and abs(v) < 6 and abs(u) + abs(v) < 9.4:
        SIX = ["###", "#..", "###", "#.#", "###"]; i, j = math.floor(u + 1.5), math.floor(v + 2.5)
        return INK if 0 <= i < 3 and 0 <= j < 5 and SIX[j][i] == '#' else dark(Y, .8) if u > 3.6 or v > 4.6 else light(Y, .45) if v < -4.4 else Y
    u, v = x + 4, y - 4
    if math.hypot(u, v) < 3.2: return light(STEEL, .5) if u + v < -1.5 else STEEL
    if abs(u) < 1.3 and 0 < v < 12.5: return light(STEEL, .5) if u < -.3 else STEEL
    if -3.8 < u < 0 and v < 12.5 and (8 < v or 5 < v < 6.8): return dark(STEEL, .82)
def medal(x, y):
    """For somebody nobody could tip a bucket on: there is one on it, and it is empty."""
    d = math.hypot(x, y - 7)
    if d < 9.4:
        if d > 7.8: return (216, 150, 22) if x + y > 6 else (255, 236, 150)
        if abs(y - 4) < .8 and abs(x) < 4.4 or 4 <= y < 11 and abs(abs(x) - 4.2 + (y - 4) * .22) < .8 or abs(y - 11) < .8 and abs(x) < 3: return (152, 92, 12)
        return light(Y, .4) if x + y < 2 else Y
    if abs(math.hypot(x, y + 3.4) - 2) < .8: return STEEL
    if y < -3:
        s = abs(x) - (-3 - y) * .62
        if abs(s) < 3.2: return W if abs(s) < 1 else dark(B, .82) if x > 0 else B
# ---- suits: as they hang, front out
NIGHT, RUBBER, POOL = (20, 34, 66), (52, 58, 66), (60, 160, 184)
def suit(k):
    arm = (6, 0, 6, 0, 6, 15, 0, 14)[k]; leg = (9, 5, 5, 5, 8, 17, 5, 0)[k]
    def f(x, y):
        u, oy = abs(x), y
        y = y + (17 if k in (5, 7) else 15 if k in (0, 4) else 13)         # 0 at the shoulders
        if k == 6:                                                         # the ring and the armbands are half of it
            d = (x / 17) ** 2 + ((y - 16) / 5.6) ** 2
            if d < 1 and not ((x / 10) ** 2 + ((y - 13.4) / 2.2) ** 2 < 1): return dark(R if int(x + 40) // 6 % 2 else W, .8 if y > 18.5 else 1)
            if 11.4 < u < 17.6 and 3 < y < 10: return light(ORANGE, .5) if y < 4.6 and u < 16 else dark(ORANGE, .8) if y > 8.4 or u > 16.6 else ORANGE
        long_ = k in (5, 7); hip = 17 if k == 5 else 20
        half = 9.2 + .9 * math.cos((y - 4) / 14 * math.pi) - (1.8 * math.exp(-((y - 10) / 4) ** 2) if k == 3 else 0) + (0 if k != 7 else max(0, y - 14) * .16)
        c = None
        if 0 <= y < (hip if k != 7 else 34) and u < half: c = paint(k, x, y, half)
        elif k != 7 and hip <= y < hip + leg and .9 < u < half + .2: c = trouser(k, x, y - hip, leg)
        if arm and c is None:                                               # a sleeve hangs away from the shoulder
            t = ((u - 7.5) * .5 + y * .866); s = (u - 8.2) * .866 - (y - 1) * .5
            if u > 6 and -1 < t < arm + 2 and abs(s - .4) < (3.4 if k != 7 else 3.9): c = sleeve(k, x, t, arm)
        if c is None: return None
        return light(c, .22) if u < half and -half + 1.4 < x < -half + 3 else dark(c, .82) if x > half - 2.6 and u < half else c
    return blot(new(), f)
def neck(x, y, front, wide=5.5): return y < front * math.sqrt(max(0, 1 - (x / wide) ** 2))
def paint(k, x, y, half):
    u = abs(x)
    if k in (1, 3, 6):                                                     # straps
        if y < 6 and (u > 7.2 - y * .1 and y < 5 or neck(x, y, 7, 4.6)): return None
        if k == 6 and (y < 6 and neck(x, y, 8.3, 5.8)): return W
    elif neck(x, y, (4, 0, 4, 0, 4.4, 0, 0, 0)[k]): return None
    if k == 0: return W if u < 1.6 and 4 < y < 11 and int(y) % 3 else NAVY if u < 1.6 and 4 < y < 11 else B if int(y / 2.4) % 2 else W
    if k == 1: return SKY if u < 1.5 or u < 4.6 and (7.5 < y < 9 or 16.5 < y < 18) else R if u > half - 1.6 else NAVY
    if k == 2:
        for cx, cy, r, c in ((-5, 5, 4.2, (250, 98, 44)), (5, 12, 4.6, (250, 98, 44)), (-6, 17, 3.4, (250, 98, 44)), (2, 6, 1.7, (40, 44, 60)), (-2, 13, 1.5, (40, 44, 60))):
            if math.hypot(x - cx, (y - cy) * 1.1) < r + .7 * math.sin(3 * math.atan2(y - cy, x - cx)): return c
        return (222, 226, 226) if (x + (int(y) // 3 % 2) * 2.5 + 40) % 5 < 1 and int(y) % 3 == 0 else W
    if k == 3:
        if y < 6: return NAVY
        h = y + 1.1 * math.sin(x * .6); c = (240, 232, 208) if h < 7.4 else G if h < 10.4 else R if h < 13.6 else Y if h < 17 else B
        return light(c, .3) if noise(int(x) + 30, int(y)) > .85 else dark(c, .84) if noise(int(x), int(y) + 7) > .85 else c
    if k == 4:
        w = abs(y - 9 - 1.4 * math.sin(x * .7)); v = abs(y - 15 - 1.4 * math.sin(x * .7 + 2))
        if w < .8 or v < .8: return (80, 232, 248)
        return (170, 255, 190) if noise(int(x) + 11, int(y) + 3) > .93 else NIGHT
    if k == 5: return STEEL if u < .9 and int(y) % 2 else (120, 128, 134) if u < .9 else Y if u > half - 2.4 or 3 < x < 6 and 5 < y < 7 else (24, 28, 32) if y < 2 else RUBBER
    if k == 6: return W if ((x + 40 + int(y) // 4 % 2 * 2.5) % 5 - 2.5) ** 2 + (y % 4 - 2) ** 2 < 2.4 else POOL
    if k == 7:
        v = max(0, 5.6 - y * .42)
        if u < v: return None
        if y > 32: return PURPLE_
        if 15 < y < 18: return dark(PURPLE_, .84) if 1 < x < 5 else PURPLE_
        if 1.6 < x < 3.2 and 18 <= y < 26 or 4 < x < 5.4 and 18 <= y < 24: return PURPLE_
        if u < v + 2.6 and y < 15 or abs(x + .4) < .8 and y > 17: return PURPLE_
        return (226, 216, 236) if noise(int(x), int(y)) > .8 else (244, 238, 248)
PURPLE_ = (134, 76, 196)
def trouser(k, x, y, leg):
    if k == 0: return W if y > leg - 2 else B
    if k == 4: return (112, 224, 216) if y > leg - 2 else NIGHT
    if k == 5: return Y if abs(x) > 8.2 else dark(RUBBER, .9)
    return (NAVY, NAVY, W, NAVY, NIGHT, RUBBER, POOL)[k]
def sleeve(k, x, t, arm):
    if k == 0: return B if t > arm else W
    if k == 2: return (250, 98, 44)
    if k == 5: return Y if arm - 4 < t < arm - 1 else (24, 28, 32) if t > arm else RUBBER
    if k == 7: return PURPLE_ if t > arm - 2 else (244, 238, 248)
    return NIGHT
ITEMS = [("RED CAP", cap(R)), ("BLUE CAP", cap(B)), ("STRIPE", cap(Y, W)), ("SPOTS", cap(G, None, dots(G, W))), ("RACER", cap((78, 82, 112), ORANGE)), ("SHARK", cap((120, 150, 172), None, fin)), ("FLOWERS", cap(W, None, petals)), ("CHAMPION", cap(Y, R)),
         ("BLUE LENS", goggles(SKY)), ("AMBER LENS", goggles(ORANGE)), ("PINK LENS", goggles(PINK, (120, 40, 80))), ("SMOKE LENS", goggles((60, 72, 88), W)), ("MASK", goggles(SKY, R, True)), ("GOLD LENS", goggles((54, 60, 104), (246, 190, 44))), ("DISGUISE", blot(new(), disguise))]
ITEMS += list(zip(("WAVE", "CLAP", "SHRUG", "FLEX", "DISCO", "LAUGH", "BOW", "SWIM"), moves()))
ITEMS += list(zip(("SHIVER", "WET EAR", "WAITING", "CANNONBALL", "NO WAY", "SIGH", "GO UNDER", "DUST OFF"), moremoves()))
ITEMS += [(n, None) for n in ("NICE!", "OOPS!", "SORRY", "LUCKY", "AGAIN", "HA HA", "SPLOSH")]
ITEMS += [(n, towelicon(k)) for k, n in enumerate(("DECKCHAIR", "CHECKS", "BUBBLES", "WAVES", "SUNSET", "CHEVRON", "LANE", "FINISH LINE", "HOT AND COLD", "FRESH PAINT", "LEFT FEET", "PLASTERS", "TENTACLE", "NIGHT POOL", "LAYERS", "PLUG CHAIN", "SEVEN WAVES"))]
TOWELS = 17
ITEMS += [(n, ropeicon(k)) for k, n in enumerate(("RED ROPE", "BLUE ROPE", "GREEN ROPE", "CANDY ROPE", "DUSK ROPE", "GRAPE ROPE", "SAND ROPE", "WASP ROPE", "MELON ROPE", "CORK ROPE", "LICORICE ROPE"))]
ITEMS += [(n, blot(new(), f)) for n, f in (("BUCKET", bucket), ("VISOR", visor), ("PAPER BOAT", boat), ("PARASOL", parasol), ("CONE", cone), ("JELLYFISH", jelly), ("SANDCASTLE", castle), ("DIVER", diver), ("NOODLES", noodles), ("FISHBOWL", bowl), ("SPRINKLER", sprinkler), ("SPRINGBOARD", board))]
def cup(x, y):                                                              # with what the sea makes of it beside it
    if y < -9 and (seg(x, y, (-3, -8), (-1.4, -14)) < 1.2 or seg(x, y, (-1.4, -14), (5, -17)) < 1.2): return Y
    def one(a, b):
        if -10.5 < b < -7.4 and abs(a) < 9.6: return light(SKY, .6) if b < -9 else dark(W, .86)
        if -7.4 <= b < 15 and abs(a) < 8.6 - (b + 7.4) * .12: c = B if -1 < b < 4 else R if 4 <= b < 6 else W; return dark(c, .82) if a > 4 else c
    c = one(x + 4, y)
    if c: return c
    return one((x - 11) * 2.9, (y - 10) * 2.9)
ITEMS.append(("FOAM CUP", blot(new(), cup)))
def porthole(k):
    """A window in a white frame, with a piece of the real view in it."""
    import views
    a = new(42, 38); s = views.kelp() if k == 1 else None; w, h = 34, 30; o = np.zeros((h, w, 4))
    def lay(sx, sy, y, rows, x=0, ww=w):
        for j in range(rows):
            for i in range(ww):
                if 0 <= y + j < h and 0 <= x + i < w and (p := s[sy + j, (sx + i) % 128])[3]: t = p[3] / 255; o[y + j, x + i, :3] = o[y + j, x + i, :3] * (1 - t) + p[:3] / 255 * t; o[y + j, x + i, 3] = 1
    if not k:
        for y in range(h):
            for x in range(w): c = (34, 108, 124); o[y, x] = tuple(v / 255 * (.7 if x % 9 == 8 or y % 9 == 8 else 1.14 if x % 9 == 0 or y % 9 == 0 else 1) for v in c) + (1,)
    if k == 2:                                                              # a stretch of the tube in front of its tiles
        for y in range(h):
            for x in range(w):
                o[y, x] = tuple(v / 255 * (.72 if x % 12 == 11 or y % 12 == 11 else 1) for v in (48, 66, 80)) + (1,)
                for far, m, c in ((1, 25 - x * .45, (84, 72, 92)), (0, 5 + x * .55, (168, 130, 156))):
                    d = (y - m) / (5.5 if far else 7.5)
                    if abs(d) < 1:
                        q = 1.16 - .5 * (d + 1) / 1.6; j = (x + (3 if far else 9)) % 15 < 2
                        o[y, x, :3] = [min(1, v / 255 * q) for v in ((206, 190, 204) if j and not far else (122, 108, 126) if j else c)]
                    if not far and -.72 < d < -.5: o[y, x, :3] = [v / 255 for v in (232, 220, 230)]
    if k == 3:                                                              # one arch in another, a lamp, light on the water behind
        b = views.bricks()
        for y in range(h):
            for x in range(w):
                c = [v * float(b[y * 2 % 64, x * 2 % 64, 0]) / 255 for v in (38, 116, 128)]; dx = x - 16.5
                for r, spring, ring, wall in ((14, 17, (190, 204, 196), None), (9.5, 16, (132, 164, 162), (28, 88, 102))):
                    inside = abs(dx) < r and (y > spring or dx * dx + (y - spring) ** 2 < r * r)
                    if inside:
                        edge = math.hypot(dx, min(0, y - spring)) > r - 2 if y <= spring else False
                        c = ring if edge else (28, 88, 102) if r > 10 else (74, 156, 156) if (x * 3 + y * 5 + (x * y) // 7) % 11 > 1 else (150, 214, 204)
                if 14 <= x <= 19 and 9 <= y <= 10: c = (200, 72, 62)
                if 15 <= x <= 18 and 11 <= y <= 12: c = (255, 224, 156)
                o[y, x] = tuple(v / 255 for v in c) + (1,)
    if k == 4:                                                              # a machine door, washing going round behind it
        for y in range(h):
            for x in range(w):
                d, g = math.hypot(x - 16.5, y - 16), math.atan2(y - 16, x - 16.5); c = (110, 128, 130) if x % 34 not in (0, 33) and y % 30 else (60, 76, 84)
                if y < 3: c = (134, 150, 148)
                if d < 13.4: c = (196, 206, 200) if x + y < 30 else (138, 152, 150)
                if d < 11: c = (24, 40, 52)
                if d < 9.6: c = [(150, 92, 112), (66, 120, 140), (196, 182, 150), (150, 92, 112), (92, 88, 128)][int((g / math.pi + 1) * 2.49 + d * .06) % 5]; c = c if d > 3.4 + 1.6 * math.sin(g * 3) else (24, 40, 52)
                if d < 9.6 and abs(x - 16.5 + (y - 16) * .7 + 5) < 1.4: c = light(c, .4)
                o[y, x] = tuple(v / 255 for v in c) + (1,)
    if k == 5:                                                              # two rings of a paddling pool with air in them
        STAR = ["...o...", "...o...", "ooooooo", ".ooooo.", "..ooo..", ".oo.oo."]
        for y in range(h):
            for x in range(w):
                v = (y + 4) % 15; q = math.sin((v + .5) / 15 * math.pi); c = [int(z * (.42 + .62 * q ** .7)) for z in ((170, 112, 150) if (y + 4) // 15 % 2 else (92, 116, 170))]
                if v == 4 and x % 23 < 12: c = light(c, .5)
                j, i = v - 5, (x + (y + 4) // 15 * 9) % 17 - 3
                if 0 <= j < 6 and 0 <= i < 7 and STAR[j][i] == 'o': c = light(c, .42)
                o[y, x] = tuple(z / 255 for z in c) + (1,)
    if k == 6:                                                              # pale tiles, a dark way on, still water, sun on the wall
        for y in range(h):
            for x in range(w):
                c = (184, 206, 200) if x < 24 else (120, 164, 168)
                if 7 <= x < 18 and y > 8: c = (58, 104, 116) if x < 10 else (16, 48, 64)
                if x > 22 and 5 < y - (x - 22) * .5 < 15: c = (250, 244, 212)
                if y > 21: c = (52, 168, 172) if not 7 <= x < 18 else (24, 96, 114)
                if y > 21 and (x * 2 + y * 5) % 13 < 2: c = (150, 226, 220)
                if y == 21: c = (236, 242, 236)
                if 24 <= y <= 26 and x % 6 < 5: c = (226, 78, 62) if x // 6 % 2 else (236, 242, 236)
                if (x % 4 == 3 or y % 4 == 3) and y != 21: c = dark(c, .84)
                o[y, x] = tuple(v / 255 for v in c) + (1,)
    if k == 1: lay(0, 20, 0, 30); lay(24, 230, 0, 30); lay(78, 350, 0, 30); lay(30, 474, 12, 5, 6, 9)
    a[4:4 + h, 4:4 + w] = o
    for y in range(38):
        for x in range(42):
            q = min(x, 41 - x, y, 37 - y)
            if q == 0 and min(x, 41 - x) + min(y, 37 - y) < 1: continue
            if q < 3: put(a, x, y, W if y < 35 else STEEL)
            elif q == 3: put(a, x, y, dark(STEEL, .6))
    for x in range(5): put(a, 8 + x, 9 - x if x < 5 else 0, light(tuple(int(v * 255) for v in a[9 - x, 8 + x, :3]), .35))
    return a[1:-1, 1:-1]
def wrapicon():
    """The towel as a Mii wears it: rolled over at the top, one end over the other."""
    a = new(); A = np.zeros((36, 40, 4))
    for y in range(36):
        for x in range(40):
            u, v = x - 19.5, y - 3; half = 11.4 + max(0, v - 8) * .10 + .5 * math.sin(v * .3)
            if not 0 <= v < 29 + (u > 4) * 1.6 or abs(u) > half: continue
            c = W if 21 < v < 23 or 24.4 < v < 26 else R
            f = 1 + .10 * math.cos(u * .9 + v * .05)
            if v < 4: c = light(R, .35) if v < 1.4 else R; f = 1 if v < 3 else .66
            edge = 5 - v * .10
            if v >= 4 and edge - 1.2 < u < edge: f = .7
            if v >= 4 and edge <= u < edge + 1.2: f = 1.18
            if u > half - 2.6: f *= .84
            put(a, x, y, tuple(min(255, int(q * f)) for q in c))
    for y in range(4, 12):                                                 # the corner that is tucked in
        for x in range(22, 29):
            if abs(x - 25) < 3.4 - (y - 4) * .36: put(a, x, y, light(R, .28) if x < 25 else dark(R, .86))
    return a
def foamicon():
    a = new(); P = []
    for i in range(70):
        y = 4 + 28 * noise(i, 3); w = 13.4 - 2.6 * math.sin(max(0, y - 4) / 28 * math.pi) if y > 7 else 12
        P.append((19.5 + (noise(i, 9) * 2 - 1) * w * .84, y, 2.6 + 3 * noise(i, 21)))
    P.sort(key=lambda p: p[2], reverse=True)
    for y in range(36):
        for x in range(40):
            if abs(x - 19.5) < 11 and 6 < y < 31: put(a, x, y, (206, 226, 240))
    for px_, py_, r_ in P:
        for y in range(36):
            for x in range(40):
                d = math.hypot(x - px_, y - py_)
                if d < r_: put(a, x, y, (176, 204, 228) if d > r_ - 1 and x + y > px_ + py_ else W if math.hypot(x - px_ + r_ * .3, y - py_ + r_ * .3) < r_ * .52 else (228, 240, 248) if x + y < px_ + py_ + r_ * .6 else (204, 224, 240))
    return a
ITEMS += [(n, suit(k)) for k, n in enumerate(("BATHER", "LANE SIX", "KOI", "SANDGLASS", "NIGHT SWIM", "FROGMAN", "LESSON ONE", "BATHROBE"))]
def whole(paint_, legs_, extra=None):
    """A suit that covers all of whoever is in it."""
    def f(x, y):
        if extra and (e := extra(x, y)) is not None: return e
        u = abs(x); y += 17; half = 9.2 + .9 * math.cos((y - 4) / 14 * math.pi); c = None
        if 0 <= y < 18 and u < half and not neck(x, y, 2.4): c = paint_(x, y)
        elif 18 <= y < 33 and .9 < u < half + .2: c = legs_(x, y)
        elif u > 6:
            t = (u - 7.5) * .5 + y * .866; s = (u - 8.2) * .866 - (y - 1) * .5
            if -1 < t < 16 and abs(s - .4) < 3.4: c = paint_(x, y)
        if c is None: return None
        return light(c, .22) if -half + 1.4 < x < -half + 3 else dark(c, .82) if x > half - 2.6 else c
    return blot(new(), f)
def sandcloth(x, y):
    c = (240, 205, 140)
    if u_ := next((q for q in (6, 11, 16) if math.hypot(x, y - q) < 1.9), 0): return (232, 120, 124) if u_ != 11 else (255, 232, 216)
    if (y + .7 * math.sin(x * .9)) % 5 < 1: c = dark(c, .8)
    n = noise(int(x + 40), int(y + 9)); return light(c, .4) if n > .87 else dark(c, .8) if n < .14 else c
def lampcloth(x, y):
    for q in range(5):
        for s in (-1, 1):
            d = math.hypot(x - s * (6.4 - q % 2 * .8), y - 3 - q * 3.4)
            if d < 1.1: return (226, 255, 226)
            if d < 1.9: return (70, 206, 214) if q % 2 else (214, 130, 214)
    return (92, 104, 140) if abs(x) < 3.6 and y % 2.4 < 1.5 else (62, 78, 116) if abs(x) < 3.6 else (28, 40, 82) if (int(x) + int(y)) % 4 else (44, 60, 108)
def figure(paint_, legs_):
    """One suit from neck to ankles, light from the upper left. The painter gets how far along the limb, and which part."""
    def f(x, y):
        u = abs(x); y += 17; half = 9.2 + .9 * math.cos((y - 4) / 14 * math.pi); c = None
        if 0 <= y < 18 and u < half and not neck(x, y, 2.4): c = paint_(x, y)
        elif 18 <= y < 33 and .9 < u < half + .2: c = legs_(x, y)
        elif u > 6:
            t = (u - 7.5) * .5 + y * .866; s = (u - 8.2) * .866 - (y - 1) * .5
            if -1 < t < 15 and abs(s - .4) < 3.4: c = dark(paint_(x, y), .9 if x > 0 else 1)
        if c is None: return None
        return light(c, .25) if -half + 1.4 < x < -half + 3 else dark(c, .8) if x > half - 2.6 or .9 < x < 2.4 and y > 19 else c
    return f
def sandsuit():
    """All four sands in wavy layers, as it is worn, running out at the cuffs and lying round its feet."""
    def layer(x, y):
        w = (y + 1.5 * math.sin(x * .42 + y * .1) + .8 * math.sin(x * .95 + 2)) / 4.9
        c = (G, Y, R, B)[int(math.floor(w)) % 4]; n = noise(int(x + 40), int(y + 9))
        if w % 1 < .22: c = light(c, .34)
        return light(c, .22) if n > .86 else dark(c, .84) if n < .15 else c
    fig = figure(layer, layer)
    def f(x, y):
        heap = 16.6 - 4.4 * max(0, 1 - (abs(x) / 15) ** 1.6) + .7 * math.sin(x * 1.3)
        if y > heap and abs(x) < 15.5: c = (Y, R, G, B)[int((y - heap) * .62 + abs(x) * .16) % 4]; return light(c, .3) if y < heap + 1 else dark(c, .88) if noise(int(x + 30), int(y + 50)) < .3 else c
        for px_, py_, c in ((-15.5, 1, R), (-14.5, 4, Y), (-15.5, 7.5, B), (15.5, 2, G), (14.5, 5.5, R), (15.5, 9, Y)):
            if -.1 <= x - px_ < 1.9 and -.1 <= y - py_ < 1.9: return c
        return fig(x, (y + 1.6) * 1.06 - .4)
    return blot(new(), f)
def lanternfish():
    """A deep blue skin with a pale belly and lamps down its sides, and the lantern it is named after, hanging over the shoulder."""
    SKIN, BELLY, GLOW = (44, 70, 134), (120, 146, 196), (112, 244, 236)
    def cloth_(x, y):
        for q in range(4):
            for s in (-1, 1):
                d = math.hypot(x - s * 6.3, y - 4 - q * 4.2)
                if d < 1.25: return W
                if d < 2.3: return GLOW
        if abs(x) < 3.8 and y < 18: return dark(BELLY, .82) if y % 3 < 1 else BELLY
        return light(SKIN, .16) if (int(x + 40) + int(y) * 2) % 5 == 0 else SKIN
    def legs_(x, y):
        d = math.hypot(abs(x) - 5.4, y - 25.5); return W if d < 1.2 else GLOW if d < 2.2 else cloth_(12, y)
    fig = figure(cloth_, legs_); path = [(-3, -9), (-1, -15), (5, -17), (11, -15.4), (14.4, -11)]
    def f(x, y):
        d = math.hypot(x - 14.6, y + 6.6)
        if d < 2.5: return W if x + y < 8.2 else (255, 244, 170)
        if d < 4.4: return Y
        if min(seg(x, y, path[i], path[i + 1]) for i in range(4)) < 1.15 and (y < -10): return light(SKIN, .30) if y < -15 else SKIN
        if d < 5.6 and (int(x + 40) + int(y + 40)) % 2: return light(Y, .1)
        return fig((x + 3.4) * 1.10, (y - 2.0) * 1.10)
    return blot(new(), f)
def comb(x, y):
    """A comb jelly on a slant: see-through, with lights of all four colours down its combs and two fishing lines behind it."""
    c, s = math.cos(.42), math.sin(.42); a, b = (x - 2) * c + (y + 4) * s, (y + 4) * c - (x - 2) * s
    r = 10.4 * math.sqrt(max(0, 1 - (b / 12.4) ** 2)) * (1 + .22 * b / 12.4)
    if abs(b) < 12.4 and abs(a) < r:
        for k in (-.62, 0, .62):
            if abs(a - k * r) < 1.15 and -9.6 < b < 9.4: q = (R, Y, G, B)[min(3, int((b + 9.6) / 4.8))]; return W if (b + 9.6) % 4.8 < 1.2 else q
        if abs(a) > r - 1.1 or abs(b) > 11.4: return (150, 214, 240) if a + b > 0 else (226, 248, 255)
        return (40, 104, 160) if a > r * .3 else (58, 132, 186)
    for e in (-1, 1):
        if 8 < b < 25 and abs(a - e * 4.4 - 1.7 * math.sin(b * .55 + e)) < .85: return (255, 196, 226)
ITEMS += [("JUST A TOWEL", wrapicon()), ("BUBBLE BATH", foamicon())]
ITEMS += [("SAND SUIT", sandsuit()), ("LANTERN FISH", lanternfish())]
ITEMS += [(n, porthole(k)) for k, n in enumerate(("TILES", "KELP", "SLIDE", "CISTERN", "LAUNDRY", "PADDLING POOL", "POOLROOMS"))]
ITEMS += [(n, blot(new(), f)) for n, f in (("BATH PLUG", plug), ("SUDS", bubbles), ("BALLOON", balloon), ("TOWEL CAPE", cape), ("LANE SCARF", scarf), ("FLAG LINE", flagline), ("HANDFUL", handful), ("LOCKER KEY", lockerkey), ("GOLD MEDAL", medal), ("DRAIN SNAKE", snake))]
ITEMS.append(("COMB JELLY", blot(new(), comb)))
def word(s, c):
    """In a balloon cut from enamel, in letters of loose sand."""
    import font
    for px in (16, 14, 12, 11, 10, 9, 8, 7):
        gs = [font.glyph(ch, px, False, .24) > .45 if ch != ' ' else np.zeros((px, 3), bool) for ch in s]
        if sum(g.shape[1] + 1 for g in gs) <= (33 if px > 7 else 37): break
    lines = [gs]
    a = new(40, 36); H = px + 10; y0 = 16 - H // 2
    for y in range(y0, y0 + H):
        for x in range(40):
            if (x in (0, 39)) and (y in (y0, y0 + H - 1)): continue
            put(a, x, y, W if y < y0 + H - 2 else STEEL)
    for i in range(5):
        for x in range(10, 16 - i): put(a, x, y0 + H + i, W)
    rng = np.random.default_rng(4)
    for l, row in enumerate(lines):
        w = sum(g.shape[1] + 1 for g in row) - 1; x = max(1, (40 - w) // 2)
        for g in row:
            for yy, xx in zip(*np.nonzero(g)): put(a, x + xx, y0 + 4 + yy, dark(c, (.9, 1, 1)[rng.integers(3)]))
            x += g.shape[1] + 1
    return outline(a, INK)[1:-1, 1:-1]
WORDC = [B, R, G, (230, 160, 10), B, R, B]
def main():
    sheet, rects, parts, high = np.zeros((512, 512, 4)), {}, [], np.ones(512, int)
    def add(name, a): parts.append((name, a))
    def lay():
        """The tallest first, each where it comes to lie highest up: that leaves the fewest gaps."""
        for name, a in sorted(parts, key=lambda p: -p[1].shape[0]):
            h, w = a.shape[:2]
            y, x = min((int(high[x:x + w + 1].max()), x) for x in range(1, 511 - w))
            assert y + h < 512, name
            sheet[y:y + h, x:x + w] = a; rects[name] = (x, y, w, h); high[x:x + w + 1] = y + h + 1
    k = 0; names = []
    for n, a in ITEMS:
        if a is None: a = word(n, WORDC[k]); k += 1
        else: a = outline(a, INK)
        add('I%d' % len(names), a); names.append(n)
    add('SHUT', locker(False)); add('OPEN', locker(True)); add('LEAF', leaf()); add('BADGE', outline(badge(), INK))
    dyed, beads = {}, []
    for i, p in enumerate(ROPES):
        for j in range(4):
            if (c := p[j % len(p)]) not in dyed: dyed[c] = 'DYE%d' % len(dyed); add(dyed[c], bead(c))
            beads.append(dyed[c])
    for i in range(TOWELS):
        a = np.zeros((26, 100, 4))
        for yy in range(26):
            for xx in range(100): put(a, xx, yy, cloth(i, xx, yy, 100, 26))
        add('CLOTH%d' % i, a)
    lay()
    os.makedirs(HERE + '/../obj/art', exist_ok=True)
    png = HERE + '/../obj/art/kiosk.png'
    Image.fromarray((sheet * 255).astype('u1')).save(png)
    from art import TEX3DS
    subprocess.run([TEX3DS, '-f', 'rgba8888', '-z', 'auto', '-o', HERE + '/../romfs/kiosk.t3x', png], check=True)
    r = lambda n: '{%d, %d, %d, %d}' % rects[n]
    with open(HERE + '/../source/kioskart.h', 'w', newline='\n') as f:
        f.write('#pragma once\n// Written by tools/kiosk.py\n#include "atlas.h"\nnamespace shop {\n')
        f.write('constexpr Rect ITEM[] = {%s};\n' % ', '.join(r('I%d' % i) for i in range(len(names))))
        f.write('constexpr Rect SHUT = %s, OPEN = %s, LEAF = %s, BADGE = %s;\n' % tuple(map(r, ('SHUT', 'OPEN', 'LEAF', 'BADGE'))))
        f.write('constexpr Rect BEAD[] = {%s};\nconstexpr Rect CLOTH[] = {%s};\n' % (', '.join(map(r, beads)), ', '.join(r('CLOTH%d' % i) for i in range(TOWELS))))
        f.write('constexpr int HUES[] = {%s};\n' % ', '.join(str(len(p)) for p in ROPES))
        f.write('constexpr const char* NAME[] = {%s};\n}\n' % ', '.join('"%s"' % n for n in names))
    with open(HERE + '/../source/wraps.h', 'w', newline='\n') as f:      # every towel once more, cut to go round a Mii
        ink = {}; rows = []
        for i in range(TOWELS):
            q = [ink.setdefault(tuple(int(v) for v in cloth(i, int(x * 96 / 64 + {13: 64, 15: 36}.get(i, 0)) % 96, y, 96, 56)), len(ink)) for y in range(56) for x in range(64)]
            rows.append('{%s}' % ','.join(map(str, q)))
        assert len(ink) < 256, len(ink)
        f.write('#pragma once\n// Written by tools/kiosk.py: the towels, 64 round a Mii and 56 from the hem up, top row first\nnamespace shop {\nconstexpr int WRAPW = 64, WRAPH = 56;\n')
        f.write('constexpr unsigned WRAPINK[] = {%s};\n' % ', '.join('0xFF%02X%02X%02X' % (c[2], c[1], c[0]) for c in ink))
        f.write('constexpr unsigned char WRAPS[%d][WRAPW * WRAPH] = {%s};\n}\n' % (TOWELS, ',\n'.join(rows)))
    print(len(names), 'things,', high.max(), 'of 512 rows')
    if len(sys.argv) > 1:
        im = Image.new('RGBA', (512, 512), (30, 84, 110, 255)); im.alpha_composite(Image.open(png)); im.resize((1536, 1536), 0).save(sys.argv[1])
if __name__ == '__main__': main()
