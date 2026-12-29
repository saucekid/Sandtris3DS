"""The menu's rack of tanks, the three glasses of the day, the towel and its 40 badges: romfs/rack.t3x, today.t3x, club.t3x and source/clubart.h.
Usage: club.py [sheet.png]"""
import math, os, subprocess, sys
import numpy as np
from PIL import Image
from kiosk import put, dark, light, seg, R, Y, B, G, W, INK, NAVY, STEEL, PINK, ORANGE, SKY
from props import outline
HERE = os.path.dirname(os.path.abspath(__file__))
# outer rectangles; the glass is 4 in from the sides and the top, 8 from the bottom. Even numbers: a grain is 2 x 2
RACK = [(6, 6, 190, 74), (202, 6, 112, 74), (6, 86, 98, 66), (110, 86, 100, 66), (216, 86, 98, 66), (6, 158, 74, 74), (84, 158, 74, 74), (162, 158, 74, 74), (240, 158, 74, 74)]
DAYS = [(8, 56, 96, 112), (112, 56, 96, 112), (216, 56, 96, 112)]
CREAM, SHADE, EDGE, DARKW = (244, 250, 246), (204, 218, 214), (120, 150, 156), (8, 34, 50)

def vessels(boxes):
    """In front: the pool's wall with a window for every tank. Behind: what is inside them."""
    wall = np.array(Image.open(HERE + '/../obj/art/lanes.png').convert('RGBA').crop((0, 0, 320, 240))).astype(float)
    front = wall.copy(); back = np.zeros((240, 320, 4)); back[..., 3] = 255; back[..., :3] = DARKW
    front[..., :3] *= .80                                                          # the wall stays behind what matters
    for x, y, W_, H_ in boxes:
        w, h, plate = W_, H_, 16 if boxes is RACK and W_ < 80 else 0                 # the small ones have a name plate under the glass
        h -= plate
        for j in range(H_ + 6):                                                     # its shadow on the wall
            for i in range(w + 4):
                yy, xx = y + j, x + i
                if yy < 240 and xx < 320 and i > 2 and j > 3: front[yy, xx, :3] *= .62 if j < H_ + 3 and i < w + 2 else .8
        for j in range(h):
            for i in range(w):
                e = min(i, w - 1 - i, j, h - 1 - j)
                if min(i, w - 1 - i) + min(j, h - 1 - j) < 2: continue
                inside = 4 <= i < w - 4 and 4 <= j < h - 8
                if inside: front[y + j, x + i] = 0
                else:
                    c = CREAM if e else SHADE
                    if j >= h - 2: c = SHADE
                    if i == w - 1: c = SHADE
                    if (i == 3 or i == w - 4) and 3 <= j < h - 7 or j == 3 and 3 <= i < w - 3: c = EDGE
                    if h - 8 <= j < h - 3 and 4 <= i < w - 4:                         # the grate it lets the sand out by: the one of the big tank, small
                        k = (i - 4) % 24; c = (12, 36, 48) if j > h - 6 else (222, 58, 54) if k in (0, 23) else CREAM if j == h - 8 else (170, 186, 182)
                    front[y + j, x + i] = c + (255,)
        for s in (0, 1):                                                           # screws
            for q in (0, 1): front[y + 2 + q * (h - 5), x + 2 + s * (w - 5), :3] = (168, 186, 186)
        hw = min(24, w // 4); mid = x + w // 2
        for i in range(-hw, hw):                                                   # the hatch
            for j in range(4): front[y + j, mid + i] = ((222, 58, 54) if j == 0 else (184, 44, 44) if j < 3 else (12, 30, 40)) + (255,)
        for j in range(plate + 2 if plate else 0):                                # the plate hangs on the frame
            for i in range(w):
                e = min(i, w - 1 - i, plate + 1 - j)
                if min(i, w - 1 - i) + (plate + 1 - j) < 2: continue
                front[y + h - 2 + j, x + i] = (SHADE if e == 0 or j == plate else CREAM if j > 1 else EDGE) + (255,)
        for j in range(h - 12):
            for i in range(w - 8):
                gx, gy = (i + 3) % 14, (j + 5) % 14
                c = np.array((22, 74, 92)) * (.72 if gx == 0 or gy == 0 else 1.12 if gx == 1 or gy == 1 else .96 + .08 * ((i // 14 * 7 + j // 14 * 5) % 3))
                c = c * (1 - .30 * j / h) * (.72 if i < 3 or j < 5 or i > w - 12 else 1)
                back[y + 4 + j, x + 4 + i, :3] = c
        for j in range(h - 14):                                                    # light on the glass
            for i in (5, 6, 9): front[y + 5 + j, x + i] = 0                           # drawn by the game
    return front, back

# ---- badges: 36 x 36, embroidered. The shape says which row it belongs to
FIELD = [(34, 92, 150), (196, 96, 36), (150, 40, 52), (34, 112, 84), (66, 58, 118), (24, 108, 132), (30, 26, 58)]
def shape(k, x, y):
    """How far inside the edge, in pixels; below 0 outside."""
    if k == 0: return 15.5 - math.hypot(x, y)
    if k == 1: return (17.5 - abs(x) - abs(y)) * .78 if max(abs(x), abs(y)) < 15.5 else -1
    if k == 2:
        if y < 0: return min(14.5 - abs(x), y + 15.5)
        return min((14.5 * math.sqrt(max(0, 1 - (y / 17) ** 2)) - abs(x)) * .9, 16 - y) if y < 16 else -1
    if k == 4: return min(15.5 - abs(y), 15.5 - abs(x) * .87 - abs(y) * .5)              # six sides: the back of the towel
    if k == 5: return min(15.2 - abs(x), 15.2 - abs(y), (24 - abs(x) - abs(y)) * .74)      # a tile with its corners knocked off
    if k == 6: a = math.atan2(y, x); return 15.4 + 1.6 * math.cos(a * 12) - math.hypot(x, y)      # a rosette: the hard ones
    return min(15.5 - abs(x), y + 14.5, 14.5 - y - (4.5 - abs(x) * .6 if abs(x) < 7.5 else 0))      # a flag with a notch
def disc(x, y, cx, cy, r): return math.hypot(x - cx, y - cy) < r
def digits(x, y, s, x0, y0, c):
    F = {'5': ("###", "#..", "##.", "..#", "##."), '1': (".#.", "##.", ".#.", ".#.", "###"), '0': (".#.", "#.#", "#.#", "#.#", ".#.")}
    k = int((x - x0) // 2); j = int((y - y0) // 2)
    if 0 <= j < 5 and k >= 0 and k // 4 < len(s) and k % 4 < 3 and F[s[k // 4]][j][k % 4] == '#': return c
def bucket_(x, y, c=R):
    if -6 < y < 7 and abs(x) < 7.4 - (y + 6) * .2: return W if -1 < y < 2 else dark(c, .8) if x > 3 else c
    if abs(math.hypot(x, (y + 6) * 1.3) - 7) < 1 and y < -5: return STEEL
def motif(b, x, y):
    if b == 0:                                                                     # one drop of sand through a grate
        if 5 < y < 7.5 and abs(x) < 10 and abs(x) > 2.6: return W
        if disc(x, y, 0, -1, 4.6) or (y < -1 and y > -11 and abs(x) < (y + 11) * .44): return light(Y, .5) if x < -1 and y < 0 and x + y > -7 else Y
        if disc(x, y, 0, 10, 1.6): return Y
    if b == 1:
        if 0 < y < 8 and abs(x) < 10.5 - max(0, y - 3) * .7: return W if y < 2 or x < 5 else STEEL
        if 7 < y < 10.5 and 4 < abs(x) < 6.4: return STEEL
        if -4 < y < 1 and abs(x) < 8.5 - (1 - y) * 1.2 + math.sin(x) * .5: return Y if y < -1 or x < 2 else dark(Y, .85)
        if 7 < x < 8.6 and -8 < y < 1 or 4.6 < x < 8.6 and -9 < y < -7: return STEEL
    if b == 2:
        if abs(x) < 10 and abs(y) < 8.6:
            if abs(x) > 8.6 or abs(y) > 7.2: return W
            if abs(y - 2.4) < .8 or abs(y + 2.6) < .8: return (R, W)[int(x + 20) // 2 % 2]
            return Y if y > 2.4 else ORANGE if y > -2.6 else (90, 200, 214)
    if b == 3:
        d, a = math.hypot(x, y), math.atan2(y, x)
        if d < 11: return W if (a / (2 * math.pi) * 5 + d * .19) % 5 % 1.67 < .8 and d > 2.6 else (110, 200, 226) if d > 2.6 else INK
    if b == 4: 
        if (c := digits(x, y, '10', -12, -6, W)): return c
        if 4.8 < x < 8.2 and -8 < y < 3 or 3 <= y < 9 and abs(x - 6.5) < (9 - y) * .86: return Y
    if b == 5:
        if disc(x, y, -1, -1, 9) and not disc(x, y, 4, -4, 8): return Y
        if abs(x - 5) + abs(y + 4) < 3 or (abs(x - 5) < .8 or abs(y + 4) < .8) and abs(x - 5) + abs(y + 4) < 4.6: return W
        if disc(x, y, 8, 5, 1.2): return W
    if b == 6:
        d = math.hypot(x, (y - 4) * 1.5)
        if d < 11.5 and abs(d - round(d / 4) * 4) < 1.05 and d > 2 and y > -1: return W if d > 7 else SKY
        if disc(x, y, 0, -4, 2.6) or (-10 < y < -4 and abs(x) < (y + 10) * .42): return Y
    if b == 7:
        d = math.hypot(x - 2, y + 1)
        if y > 5 + math.sin(x * .8) * .8 and abs(x) < 11 - (y - 5): return SKY
        if x < 3 and 5.2 < d < 9.6 and y > -10: return W if d > 8.2 or y < -6 else SKY
        if 0 <= x < 9 and y < 0 and 5.6 < d < 8.6: return W
        if disc(x, y, 7.4, .8, 1.6): return W
    if b == 8:                                                                     # a hand is all there is to see
        if y > 4 + math.sin(x * .9) * 1 and abs(x) < 12 - (y - 4): return SKY if y > 6 else W
        if -3 < y <= 6 and abs(x) < 3.6: return (250, 206, 168)
        for q, t in ((-3, -8), (-1, -10), (1, -9.6), (3, -7.6)):
            if abs(x - q) < .95 and t < y <= -2: return (250, 206, 168)
        if seg(x, y, (3, 1), (6.4, -3)) < 1.2: return (250, 206, 168)
    if b == 9:
        for cx, cy, r in ((-1, 1, 10.5), (7, -7, 4.6)):
            u, v = abs(x - cx), abs(y - cy)
            if math.sqrt(u / r) + math.sqrt(v / r) < 1: return W if u + v > 2.4 or r < 6 else (180, 236, 244)
    if b == 10:                                                                    # HOLD's window, crossed out
        if seg(x, y, (-8, 8), (8, -8)) < 1.6: return R if True else None
        if abs(x) < 9 and abs(y) < 7:
            if abs(x) > 7.4 or abs(y) > 5.4: return W
            if abs(y) < 2.6 and abs(x) < 5.4: return (255, 214, 90) if int(x + 30) // 1 % 4 else dark(Y, .7)
            return (30, 40, 60)
    if b == 11:
        if -2 < y < 8 and abs(x) < 10: return Y if -.6 < y < .8 or abs(x) < 1.6 and y < 3 else dark(R, .8) if y > 5.6 else R
        if abs(x) < 5 and -6.6 < y < -1.6 and (abs(x) > 3.2 or y < -5): return STEEL
    if b == 12:
        for p, q in (((-9, 6), (-6, 9)), ((-6, 9), (0, 8)), ((0, 8), (2, 2)), ((2, 2), (-1, -4)), ((-1, -4), (3, -9))):
            if seg(x, y, p, q) < 2.1: return (60, 70, 84) if int((x * .8 + y) + 40) % 3 == 0 else STEEL
        if seg(x, y, (2, -8), (9, -6)) < 2: return Y
    if b == 13:
        if -9 < y < -2 and abs(x) < 3 + (y + 9) * .9: return W if x < 3 else STEEL
        if -2 <= y < 0 and abs(x) < 9.4: return STEEL
        if 1 < y < 10 and abs(x) < 9 and int(x + 40) % 4 == 0 and (int(y) + int(x + 40) // 4 * 2) % 5 < 3: return SKY
    if b == 14:
        if abs(x + 4) < 5 and abs(y + 3) < 6: return W if x < -1 else STEEL
        if 0 < x < 5 and abs(y + 3) < 2.4: return (60, 70, 84)
        for q in range(3):
            if 5.5 < x < 11 - abs(q - 1) and abs(y + 6.4 - q * 3.4 - math.sin(x * 1.1)) < .8: return Y
        if abs(x + 5) < 2 and 3 <= y < 9: return STEEL
    if b == 15:
        d, a = math.hypot(x - 1, y + 2), math.atan2(y + 2, x - 1)
        r = 7.6 - (a + math.pi) * .62
        if seg(x, y, (-7, 11), (-6.4, -2)) < 2.8: return PINK if x < -5 else dark(PINK, .74)
        if abs(d - r) < 2.7 - (a + math.pi) * .26: return W if int(a * 4 + 40) % 3 == 0 and d < r else PINK if d > r - .6 else dark(PINK, .74)
    if b == 16:
        for k, (cx, cy) in enumerate(((-8, -5), (-4.4, -1), (.4, 1.4), (5.2, -.6), (8.4, -4.6))):
            if abs(x - cx) < 2.5 and abs(y - cy) < 3.6: return ((61, 120, 226), W)[k % 2] if y < cy + 2 else dark(((61, 120, 226), W)[k % 2], .75)
        if abs(math.hypot(x, y - 7) - 3) < 1.2: return PINK
    if b == 17:
        if seg(x, y, (-9, -5), (0, -5)) < 3 or seg(x, y, (2, -3), (2, 9)) < 3 or disc(x, y, 1, -4, 4): return (R if -7 < x < -4.4 or 3 < y < 5.4 else W) if y < -5 or x < 3 else (dark(R, .75) if 3 < y < 5.4 or -7 < x < -4.4 else STEEL)
    if b == 18:                                                                    # an armband
        if abs(x) < 9 and abs(y) < 7.6 - .5 * abs(math.sin(x * .8)):
            if ((x / 3.4) ** 2 + (y / 5) ** 2) < 1 and x > -99: return (150, 74, 20) if abs(x) < 3 else None
            return light(ORANGE, .5) if y < -4.6 else dark(ORANGE, .85) if y > 4 else ORANGE
        if 9 <= x < 11.4 and abs(y + 4) < 1.4: return W
    if b == 19:
        for s in (-1, 1):
            q = math.hypot((x - s * 5) / 1.15, y)
            if q < 3.4: return light(SKY, .6) if (x - s * 5) + y < -1.6 else SKY
            if q < 5: return W
        if abs(x) < 1.6 and abs(y) < 1: return W
        if 10 < abs(x) < 12.4 and abs(y + .6) < 1.6: return R
    if b == 20:
        if -9 < y < 1 and abs(x) < 5.6 - max(0, y + 4) * .5: return light(Y, .55) if -4 < x < -2.4 else Y if x < 3 else dark(Y, .82)
        if abs(math.hypot((abs(x) - 5.6), y + 5) - 3) < .9 and abs(x) > 5: return Y
        if 1 <= y < 5 and abs(x) < 1.4 or 5 <= y < 8 and abs(x) < 5: return Y if y < 5 else W
    if b == 21:                                                                    # the sun, and nothing wet
        d, a = math.hypot(x, y), math.atan2(y, x)
        if d < 5.4: return light(Y, .5) if x + y < -3 else Y
        if 6.8 < d < 10.6 and abs((a / (2 * math.pi) * 8) % 1 - .5) > .27: return ORANGE if d > 9 else Y
    if b == 22:
        if seg(x, y, (-8, -8), (8, 8)) < 1.7 or seg(x, y, (-8, 8), (8, -8)) < 1.7: return R
        return bucket_(x, y, B)
    if b == 23:
        for s, c in ((-1, R), (1, B)):
            if disc(x, y, s * 4.8, -2.4, 3.6): return c if y < -3.4 else (250, 206, 168)
        if y > 1.6 + math.sin(x * .9) * .8 and y < 10 and abs(x) < 11: return W if y < 3.4 + math.sin(x * .9) * .8 or (int(y) == 6 and int(x + 30) % 5 < 3) else SKY
    if b == 24:                                                                    # the secret ones: what they give
        if any(disc(x, y, *p) for p in ((0, -5, 5), (-5.6, -3, 3.6), (5.6, -3, 3.8))) and y < -.4: return W if y < -5 else (188, 200, 212)
        if 1 < y < 10 and abs(x) < 8 and int(x + 40) % 4 == 0 and (int(y) + int(x + 40) // 4 * 3) % 5 < 3: return SKY
    if b == 25:
        d = math.hypot(x + 1.4, y + 1)
        if d < 7: return (252, 226, 184) if int((math.atan2(y + 1, x + 1.4) + math.pi) / 2 / math.pi * 3.4 + d * 1.0) % 3 == 0 else R
        if 4.6 < y < 8 and -11 < x < 9 or 6 < x < 9.4 and -1 < y < 8: return (236, 200, 140)
        if 6 < x < 7.4 and -5 < y <= -1 or 9 < x < 10.4 and -4 < y <= 0: return (236, 200, 140)
    if b == 26:
        if 8 < abs(y) < 10.6 and abs(x) < 8: return R
        if abs(y) <= 8 and abs(x) < 1.2 + abs(y) * .72: return Y if y > 3 or -4 < y < 0 or abs(x) < .8 else (206, 228, 236)
    if b == 27:
        if disc(x, y * 1.15, 0, -4, 4) : return W if x + y > -6 else (214, 226, 226)
        if math.hypot(x, (y - 2) * 1.35) < 9 and y < 6: return (61, 120, 226) if 3 < y < 4.4 else R if 4.4 <= y else (208, 222, 222) if abs(abs(x) * .7 - (3 - y)) < 1 else W
    if b == 28:
        if -9 < y < 3 and abs(x) < 7.6: return STEEL if y < -6.6 or y > 1 else light(Y, .5) if x < -4 else Y
        for q, t in ((-5.4, 6), (-1.8, 10), (1.8, 7), (5.4, 9)):
            if abs(x - q) < 1.5 and 3 <= y < t: return Y
    if b == 29:
        for q, wd, col in ((-7.4, 3.6, Y), (-1, 5.4, (61, 120, 226)), (6.4, 7.4, R)):
            if abs(y - q) < 3 and abs(x) < wd + (y - q) * .28: return W if abs(y - q) < .8 else col
    if b == 30:                                                                    # the roller, and what it leaves behind
        if -9 < x < 7 and -9 < y < -3: return light((61, 120, 226), .4) if y < -7.4 else dark((61, 120, 226), .8) if y > -4.6 else (61, 120, 226)
        if 7 <= x < 10 and abs(y + 6) < .9 or 8.6 < x < 10.2 and -6 < y < 1 or 1 < x < 10.2 and abs(y - 1) < .9: return STEEL
        if abs(x - 1.4) < 1.6 and 1 < y < 11: return Y if y > 4 else STEEL
        if -9 < x < -2 and -2 < y < 6 + 2.4 * math.sin(x * 1.5): return (61, 120, 226)
    if b == 31:                                                                    # the heater, with ice on it
        if abs(x) < 8.6 and -5 < y < 7: 
            if y < -3 or 5 < y: return W if int(x + 30) % 4 else STEEL
            if int(x + 30) % 4 < 3: return W if int(x + 30) % 4 < 2 else STEEL
        for q, t in ((-6, 12), (-2.2, 9.4), (2, 13), (6, 10)):
            if 6 <= y < t and abs(x - q) < (t - y) * .42 + .3: return (150, 226, 246)
        if -8 < y <= -5 and abs(x) < 8 + math.sin(x * 2): return (226, 248, 255)
    if b == 32:                                                                    # both hands off their pin
        d, a = math.hypot(x, y), math.atan2(y, x)
        if d < 1.7: return Y
        if seg(x, y, (0, 0), (-5.6, -5)) < 1.5 or seg(x, y, (0, 0), (7.6, -2.6)) < 1.1: return R if x < 0 else (61, 120, 226)
        if d < 10.2: return dark(W, .82) if d > 9 else INK if d > 7.2 and abs((a / (2 * math.pi) * 12 + .5) % 1 - .5) < .14 else W
    if b == 33:                                                                    # a spanner over a nut
        for s in (0,):
            u, v = (x + y) * .707, (y - x) * .707
            if -6 < v < 8.6 and abs(u) < 1.9: return light(STEEL, .5) if u < -.6 else STEEL
            if math.hypot(u, v + 8) < 4.7 and not (abs(u) < 1.8 and v < -7.4): return light(STEEL, .5) if u < -1.4 else STEEL
            if math.hypot(u, v - 8.6) < 3.6 and math.hypot(u, v - 8.6) > 1.4: return STEEL
        if max(abs(x + 6.4), abs(x + 6.4) * .5 + abs(y + 6) * .87) < 3.9 and math.hypot(x + 6.4, y + 6) > 1.5: return Y
    if b == 34:                                                                    # ten days, every one of them ticked
        if abs(x) < 9.4 and -8 < y < 9:
            if y < -4: return W if abs(abs(x) - 5) < .9 and y < -5 else R
            i, j = int((x + 9.4) // 3.76), int((y + 4) // 6.5)
            u, v = (x + 9.4) % 3.76, (y + 4) % 6.5
            return (52, 160, 88) if .8 < u < 3 and 1.6 < v < 5 else W
    if b == 35:                                                                    # a kitchen timer in the shape of an egg
        r = (x / (7.4 - y * -.10)) ** 2 + ((y - 1) / 9.6) ** 2
        if r < 1:
            if abs(y - 2) < .8: return dark(Y, .6)
            if 2.8 < y < 5.4 and int(x + 40) % 3 == 0: return INK
            return light(Y, .6) if x + y < -5 else Y if x < 4 else dark(Y, .82)
        if abs(x) < 1 and -2 < y - 6 < 0: return R
    if b == 36:                                                                    # what lives at depth 25 carries its own light
        if math.hypot(x - 8, y + 6) < 2.6: return (255, 255, 214) if math.hypot(x - 8, y + 6) < 1.5 else (120, 240, 226)
        if abs(math.hypot(x - 3.6, y + 3.4) - 5.4) < .7 and y < -5: return (120, 140, 190)
        if (x + 1) ** 2 / 64 + (y - 3) ** 2 / 36 < 1:
            if x > 1 and abs(y - 4 - (x - 3) * -.25) < 1.5: return W if int(x + 20) % 2 else (40, 14, 40)
            if math.hypot(x - 1.4, y + .4) < 1.5: return W if x < 1.4 else INK
            return (78, 100, 170) if y < 2 else (54, 70, 132)
        if -13 < x < -8 and abs(y - 3) < (-6.6 - x) * .8: return (78, 100, 170)
    if b == 37:                                                                    # an open hand: nothing in it
        SKIN = (250, 206, 168)
        if abs(x - .4) < 5.2 and -1 < y < 8: return dark(SKIN, .8) if abs(y - 3 - x * .3) < .5 else SKIN
        for q, t in ((-3.6, -7.6), (-1, -9.8), (1.8, -9.2), (4.4, -6.6)):
            if abs(x - q) < 1.15 and t < y <= -.6: return SKIN
        if seg(x, y, (-4.4, 5), (-8.6, .6)) < 1.5: return SKIN
        if abs(x) < 4.6 and 8 <= y < 11: return Y if y < 9.2 else W
    if b == 38:                                                                    # the seventh, over the six before it
        for q in range(3):
            if abs(y - 5 - q * 2.6 - 1.1 * math.sin(x * .9 + q * 2)) < .75 and abs(x) < 10.5 - q * 1.6: return (SKY, (61, 120, 226), SKY)[q]
        d = math.hypot(x - 1.6, y + 1.6)
        if x < 3.4 and 4.4 < d < 10 and y < 4: return W if d > 8.6 or (d > 7 and int(math.atan2(y + 1.6, x - 1.6) * 5 + 40) % 2) else (90, 190, 236)
        if 3.4 <= x < 9.4 and y < -2 and 5 < d < 8.8: return W
        if math.hypot(x - 7, y - 1) < 1.5: return Y
    if b == 39:                                                                    # six thousand of them
        for q, (tx, ty) in enumerate(((-9, -3), (-5, -8), (0, -10), (5, -8), (9, -3))):
            c = (R, Y, (61, 120, 226), (90, 214, 60), ORANGE)[q]
            if math.hypot(x - tx, y - ty) < 1.7: return c
            if seg(x, y, (tx * .62, ty * .56 + 2), (tx * .3, 5)) < 1.7: return c
        if (x / 10) ** 2 + ((y - 7) / 3) ** 2 < 1: return W if y < 6 else SKY
    if b == 40:                                                                    # an umbrella, and it all goes somewhere else
        if y < 0 and math.hypot(x, y * 1.12) < 9.6: 
            if y > -1.6 - 1.4 * abs(math.sin((x + 9.6) / 19.2 * math.pi * 4)) * 0 - 1.2 * (int((x + 9.6) / 4.8 * 2) % 2): pass
            return (Y, W)[int((x + 9.6) / 3.84) % 2] if y < -.2 else None
        if abs(x) < .9 and 0 <= y < 8 or abs(math.hypot(x - 1.8, y - 8) - 1.8) < .8 and y > 8: return STEEL
        for px_, py_ in ((-9, 3), (-7, 7.6), (8.6, 3.4), (6.6, 8.4)):
            if math.hypot(x - px_, y - py_) < 1.2: return R
    if b == 41:                                                                    # a starfish on five million grains
        a, d = math.atan2(y + 2, x), math.hypot(x, y + 2)
        if d < 5.4 + 3.4 * math.cos(5 * (a + math.pi / 2)): return light(ORANGE, .5) if d < 6 and abs(math.sin(5 * (a + math.pi / 2) / 2)) < .22 and int(d * 1.2) % 2 else ORANGE
        w = y - 5 - .9 * math.sin(x * .7)
        if w > 0 and math.hypot(x, y) < 12.4: return Y if w < 2 else R if w < 4 else (61, 120, 226)
    CLEAR, DEEP = (124, 216, 240), (64, 164, 214)
    if b == 42:                                                                    # one of the tanks on the puzzle wall, with its heap
        if 8 <= y < 10 and 4.5 < abs(x) < 8: return R                              # its feet
        if abs(x) < 10.5 and -9.5 < y < 8:
            if abs(x) > 8.6 or y < -7.6 or y > 6.2: return W if y < 6.2 else (196, 208, 206)
            if y > -.5 + abs(x + 3.5) * .95: return light(Y, .5) if y < 1 + abs(x + 3.5) * .95 and x < -3 else Y
            if y > 1 + abs(x - 5) * .8: return R
            if y > 4.4: return (52, 160, 88)
            return SKY if -5.6 < y + x * .9 < -3.4 and y < -2 else (18, 52, 78)     # the glass catches some light
    if b == 43:                                                                    # nothing is left but clear water, and it goes round and down
        d, a = math.hypot(x, y * 1.12), math.atan2(y, x)
        if d < 2.5: return INK
        if d < 11.4:
            q = (a / (2 * math.pi) * 3 + d * .20) % 1
            return W if q < .24 else CLEAR if q < .62 else DEEP
    if b == 44:                                                                    # the ladder is in, the sun is out: come on in
        if y > 3 + .8 * math.sin(x * 1.1) and math.hypot(x, y) < 12:
            if abs(abs(x + 2) - 3.4) < .9 and y < 8: return (150, 200, 220)
            return W if y < 4.4 + .8 * math.sin(x * 1.1) else CLEAR if int(y * .5 + x * .25 + 40) % 3 else DEEP
        for s in (-1, 1):
            if abs(x + 2 - s * 3.4) < .95 and -7 < y < 5: return STEEL if s > 0 else light(STEEL, .5)
            if abs(math.hypot(x + 2 - s * 3.4 - 1.9, y + 7) - 1.9) < .8 and y <= -7: return light(STEEL, .5)
        if abs(x + 2) < 3 and (abs(y + 3.4) < .8 or abs(y - .4) < .8): return STEEL
        if math.hypot(x - 7.4, y + 5) < 2.9: return Y
        for k in range(8):
            u = k * math.pi / 4
            if seg(x, y, (7.4 + 4 * math.cos(u), -5 + 4 * math.sin(u)), (7.4 + 5 * math.cos(u), -5 + 5 * math.sin(u))) < .7 and math.hypot(x, y) < 11.6: return Y
    if b == 45:                                                                    # one cup, three times as deep each time
        for cx, cy, k in ((-5.4, -5.2, 1.0), (3.6, 1.6, 1.75), (9.0, 7.4, 3.0)):
            u, v = (x - cx) * k, (y - cy) * k
            if -6.6 < v < -4.6 and abs(u) < 5.9: return light(SKY, .5)
            if -4.6 <= v < 6.4 and abs(u) < 5.2 - (v + 4.6) * .13: return R if -.6 < v < 2.0 else dark(W, .82) if u > 2.4 else W
            if k == 1 and seg(u, v, (.6, -6), (1.8, -9)) < .8: return Y
    if b == 46:                                                                    # the legs of whoever went in at the other side
        w = y - 5.2 - .7 * math.sin(x * .8) + max(0, 5 - abs(x)) * .35
        if w > 0 and math.hypot(x, y) < 12.6: return light(Y, .45) if w < 1.4 else dark(Y, .8) if (int(x + 40) * 3 + int(y + 40) * 5) % 7 == 0 else Y
        SKIN = (250, 206, 168)
        if abs(x) < 4.4 and 1.6 < y <= 7: return R if y < 4.4 or y > 5.6 else W
        for p, q in (((-2.2, 1.8), (-6.2, -3)), ((-6.2, -3), (-4.4, -8.4)), ((2.2, 1.8), (4.6, -4)), ((4.6, -4), (9, -7))):
            if seg(x, y, p, q) < 1.9: return R if y > -.6 else SKIN
        if seg(x, y, (-4.4, -9), (-7.2, -10)) < 1.4 or seg(x, y, (9.2, -7.4), (9.6, -10)) < 1.4: return SKIN
def badge(b):
    a = np.zeros((36, 36, 4)); k = {42: 5, 43: 6, 44: 6, 45: 6, 46: 4}.get(b, 2 if 30 <= b < 34 else b // 6); f = {43: (18, 52, 92), 44: (150, 40, 52), 45: (10, 30, 74)}.get(b, FIELD[min(k, 6)])                  # whatever is about repairs is a shield, the parts that came later too
    for j in range(36):
        for i in range(36):
            x, y = i - 17.5, j - 17.5; s = shape(k, x, y)
            if s < 0: continue
            if s < 2.6:                                                            # the border is wound thread: it catches the light turn by turn
                t = int((i + j) % 3); c = ((255, 226, 120), Y, dark(Y, .8))[t] if k == 6 else (W, (226, 234, 230), (196, 208, 206))[t]; c = dark(c, .86) if x + y > 14 else c
            elif s < 3.5: c = dark(f, .62)
            else:
                c = motif(b, x, y + (1.5 if k == 2 else 0))
                c = dark(c, .93) if c and (i + j) % 4 == 0 else c or (light(f, .07) if (i - j) % 4 < 2 else f)      # satin stitch
            put(a, i, j, c)
    return a
def threads(k):
    """Where one is still to come: a dashed line in the towel, and the holes of the needle."""
    a = np.zeros((36, 36, 4))
    for j in range(36):
        for i in range(36):
            x, y = i - 17.5, j - 17.5; s = shape(k, x, y)
            if 1 <= s < 2.2 and int((math.atan2(y, x) + 9) * (17 if k and k != 6 else 16) / math.pi / 1.0) % 2 == 0: put(a, i, j, (150, 196, 216))
            elif s >= 2.2: a[j, i] = (.085, .27, .41, 1)
    return a
def towel(w=304, h=343):
    a = np.zeros((h, w, 4)); rng = np.random.default_rng(2)
    for y in range(h):
        for x in range(w):
            c = (28, 84, 124)
            if y in range(5, 8) or y in range(h - 13, h - 10): c = W
            elif y in range(8, 11) or y in range(h - 10, h - 7): c = (214, 70, 62)
            loop = ((x + (y // 2 % 2) * 2) % 4 < 2) * .05 + rng.random() * .06      # loops of the cloth
            c = dark(c, .95 + loop)
            if y >= h - 3 and x % 3 == 2: continue                                  # fringe
            put(a, x, y, c)
    return a
# ---- pictures for the four small tanks, 30 x 28
def icon(k):
    a = np.zeros((28, 30, 4))
    def f(x, y):
        if k == 0:                                                                 # the coach's plan: three lines, each with a box to tick (the game does)
            if abs(x) < 10 and -10 < y < 13:
                for q in (-5, 1, 7):
                    if -8 < x < -2 and q - 3 < y < q + 3: return (120, 150, 170) if x < -7 or x > -3 or y < q - 2 or y > q + 2 else (250, 253, 251)
                    if 0 < x < 8 and q - 1 < y < q + 1: return (120, 150, 170)
                return W if y < 12 else STEEL
            if abs(x) < 5 and -13 < y <= -9: return Y if y < -10 else dark(Y, .75)
        if k == 1:                                                                 # a patch with its wound edge, and the first drop on it
            d = math.hypot(x, y)
            if d < 12.6:
                if d > 10: return W if int((math.atan2(y, x) + 4) * 6.4) % 3 else (196, 208, 206)
                if math.hypot(x, y - 2) < 4.4 or (-7.5 < y < 1 and abs(x) < (y + 7.5) * .5): return light(Y, .5) if x < -1 and x + y < 2 else Y if x < 2.4 else dark(Y, .82)
                return dark((34, 92, 150), .7) if d > 9 else (34, 92, 150)
        if k == 2:                                                                 # the kiosk with its awning, a cap on the counter
            if -12 < y < -3 + (int(x + 30) // 5 % 2 == 0) * 1.6 and abs(x) < 9 + (y + 12) * .5: return dark((R, W)[int(x + 32.5) // 5 % 2], .82 if y > -5 else 1)
            if y < 3.4 and math.hypot(x / 6, (y - 3.4) / 4.6) < 1: return light((61, 120, 226), .4) if x < -1.4 and y < 2 else (61, 120, 226)
            if -3 <= y < 12 and abs(x) < 10.5: return (18, 48, 70) if abs(x) < 8 and y < 3.4 else W if y < 5.4 else (96, 172, 180) if int(x + 30) % 5 else (74, 146, 156)
        if k == 3:                                                                 # three ropes with a float each: slid to where you like them
            for q, at, c in ((-8, 4, Y), (0, -5, (61, 120, 226)), (8, 1, (90, 214, 60))):
                if abs(x - at) < 3.6 and abs(y - q) < 3.6 and abs(x - at) + abs(y - q) < 6: return light(c, .45) if y < q - 1.4 else c if y < q + 1.6 else dark(c, .76)
                if abs(y - q) < 1.1 and abs(x) < 12.4: return W
    for j in range(28):
        for i in range(30):
            c = f(i - 14.5, j - 13.5)
            if c is not None: put(a, i, j, c)
    return outline(np.pad(a, ((1, 1), (1, 1), (0, 0))), INK)[2:-2, 2:-2]

def pack(name, a, fmt):
    from art import TEX3DS
    png = HERE + '/../obj/art/%s.png' % name; Image.fromarray(np.clip(a, 0, 255).astype('u1')).save(png)
    subprocess.run([TEX3DS, '-f', fmt, '-z', 'auto', '-o', HERE + '/../romfs/%s.t3x' % name, png], check=True, stdout=subprocess.DEVNULL)
    return png
def main():
    for name, boxes in (('rack', RACK), ('today', DAYS)):
        a = np.zeros((512, 512, 4)); a[0:240, 0:320], a[256:496, 0:320] = vessels(boxes); pack(name, a, 'rgba5551')
    sheet = np.zeros((512, 512, 4)); rects = {}; at = [1, 1, 0]
    def add(n, a):
        h, w = a.shape[:2]
        if at[0] + w + 1 > 512: at[0], at[1], at[2] = 1, at[1] + at[2] + 1, 0
        sheet[at[1]:at[1] + h, at[0]:at[0] + w] = a; rects[n] = (at[0], at[1], w, h); at[0] += w + 1; at[2] = max(at[2], h)
    for b in range(40): add('B%d' % b, badge(b if b < 24 else b + 6))
    back = [badge(24 + b if b < 6 else 46) for b in range(7)]
    for k in range(6): add('L%d' % k, threads(k if k < 4 else k + 1))
    for k in range(4): add('I%d' % k, icon(k))
    for b in range(7): add('S%d' % b, back[b])
    add('TOWEL', towel())
    png = pack('club', sheet * 255, 'rgba5551')
    r = lambda n: '{%d, %d, %d, %d}' % rects[n]
    with open(HERE + '/../source/clubart.h', 'w', newline='\n') as f:
        f.write('#pragma once\n// Written by tools/club.py\n#include "atlas.h"\nnamespace clubart {\n')
        f.write('constexpr Rect BADGE[40] = {%s}, SECRET[7] = {%s};\nconstexpr Rect THREADS[6] = {%s}, ICON[4] = {%s}, TOWEL = %s;\n' % tuple([', '.join(r('%s%d' % (p, k)) for k in range(n)) for p, n in (('B', 40), ('S', 7), ('L', 6), ('I', 4))] + [r('TOWEL')]))
        for n, boxes in (('RACK', RACK), ('DAYS', DAYS)): f.write('constexpr Rect %s[] = {%s};      // outside; the glass begins 4 in, and ends 8 above the bottom\n' % (n, ', '.join('{%d, %d, %d, %d}' % b for b in boxes)))
        f.write('}\n')
    if len(sys.argv) > 1:
        im = Image.new('RGBA', (512, 512), (28, 84, 124, 255)); im.alpha_composite(Image.open(png).crop((0, 0, 512, 512))); im.crop((0, 0, 512, 120)).resize((1536, 360), 0).save(sys.argv[1])
if __name__ == '__main__': main()
