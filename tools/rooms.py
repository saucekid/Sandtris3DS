"""Drafts of rooms that could stand behind the tank, drawn as the console would: one painted sheet, two layers that repeat and pass
by as the tank goes down, a few sprites. Usage: rooms.py screenshot.png out_folder"""
import math, os, subprocess, sys
import numpy as np
from PIL import Image
W, H = 120, 216
B4 = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) + .5) / 16
Y, X = np.mgrid[0:H, 0:W]
def ramp(stops, steps=14, h=H):
    a = np.zeros((h, W, 3)); ks = [s[0] for s in stops]
    y, x = np.mgrid[0:h, 0:W]; t = y / (h - 1) * steps; t = (np.floor(t) + (t % 1 > B4[y % 4, x % 4])) / steps
    for k in range(3): a[..., k] = np.interp(np.minimum(t, 1), ks, [s[1][k] for s in stops])
    return a
def layer(h): return np.zeros((h, W, 4))
def box(a, x0, y0, x1, y1, c, al=1):
    h = a.shape[0]
    for y in range(int(y0), int(y1)): a[y % h, max(0, int(x0)):max(0, int(x1))] = tuple(c) + (al,)
def disc(a, cx, cy, r, c, al=1, wrap=True, ry=None):
    h = a.shape[0]; ry = ry or r
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(max(0, int(cx - r) - 1), min(W, int(cx + r) + 2)):
            if ((x + .5 - cx) / r) ** 2 + ((y + .5 - cy) / ry) ** 2 <= 1 and (wrap or 0 <= y < h): a[y % h, x] = tuple(c) + (al,)
def over(p, l, y=0, tint=1.):
    """a layer that goes on for ever, moved up by y"""
    q = np.roll(l, -int(round(y)) % l.shape[0], 0); q = np.tile(q, (H // l.shape[0] + 1, 1, 1))[:H]
    al = q[..., 3:]; p[:] = p * (1 - al) + q[..., :3] * tint * al
def spr(p, rows, x, y, pal):
    for j, r in enumerate(rows):
        for i, ch in enumerate(r):
            if ch in pal and 0 <= y + j < H and 0 <= x + i < W: p[int(y + j), int(x + i)] = pal[ch]
def lit(c, k): return tuple(min(255, v * k) for v in c)

def slide():                                                                    # the big slide winds round the tank
    base = ramp([(0, (62, 84, 92)), (.5, (40, 58, 72)), (1, (18, 28, 44))]); wall = layer(108)
    for x in (18, 56, 94): box(wall, x, 0, x + 2, 108, (26, 40, 54))
    for y in (0, 54): box(wall, 0, y, W, y + 2, (26, 40, 54))
    P = 96; back, front = layer(P), layer(P); C = (150, 118, 140)
    for q in range(P * 6):
        u = q / (P * 6); a = u * 2 * math.pi; x, z = 60 + 42 * math.cos(a), math.sin(a); l = front if z > 0 else back; k = .92 if z > 0 else .5
        joint = q % 36 < 3
        for d in range(-10, 11):
            s = math.sqrt(1 - (d / 10.5) ** 2); sh = .62 + .5 * max(0, -d / 10) * s + (.35 if -6 <= d <= -5 else 0)
            xx, yy = int(x + d * .25 * math.sin(a)), int(u * P + d)
            for i in (0, 1):
                if 0 <= xx + i < W: l[yy % P, xx + i] = lit(C, k * sh * (1.2 if joint else 1)) + ((1 if joint or abs(d) > 8 else .72),)
    def f(t):
        y = t * 9; p = base.copy(); over(p, wall, y * .5); over(p, back, y)
        r = (t * 150 % 620) - 60; a = ((r + y) % P) / P * 2 * math.pi
        def rider():
            x = 60 + 42 * math.cos(a); m = layer(H); disc(m, x, r, 5, (34, 24, 44), .75, False, 3); disc(m, x + 6 * math.sin(a), r - 1, 2.6, (34, 24, 44), .75, False)
            for k in range(7): disc(m, 60 + 42 * math.cos(a - .12 * k - .2), r - k * 2 - 2, 1.6, (226, 232, 236), .5, False)
            over(p, m)
        if math.sin(a) <= 0: rider()
        over(p, front, y)
        if math.sin(a) > 0: rider()
        return p
    return f
def laundry():                                                                  # where the towels go
    base = ramp([(0, (70, 82, 84)), (1, (34, 42, 50))]); P = 58; wall = layer(P)
    for x0 in (4, 62):
        box(wall, x0, 2, x0 + 54, 56, (96, 108, 108)); box(wall, x0, 2, x0 + 54, 4, (132, 144, 140)); box(wall, x0, 54, x0 + 54, 56, (58, 68, 72))
        box(wall, x0 + 5, 7, x0 + 22, 12, (62, 74, 80)); box(wall, x0 + 40, 8, x0 + 43, 11, (52, 60, 66)); box(wall, x0 + 46, 8, x0 + 49, 11, (52, 60, 66))
        disc(wall, x0 + 27, 34, 19, (146, 156, 152)); disc(wall, x0 + 27, 35, 17.5, (78, 88, 92)); disc(wall, x0 + 27, 34, 16, (16, 24, 32)); box(wall, x0 + 44, 31, x0 + 48, 37, (166, 174, 168))
    CLOTH = [(150, 128, 136), (118, 132, 142), (168, 158, 146), (126, 108, 126)]
    def f(t):
        y = t * 9; p = base.copy(); over(p, wall, y)
        for n in range(int(y // P) - 1, int(y // P) + 5):
            for k, x0 in enumerate((4, 62)):
                cy, cx = n * P + 34 - y, x0 + 27; sp = (1.6 + (n * 7 + k * 3) % 5 * .5) * (1 if (n + k) % 2 else -1); m = layer(H)
                for q in range(5):
                    a = t * sp + q * 1.26; r = 8 + 2 * math.sin(q * 2 + n); fall = max(0, math.sin(a)) * 3
                    disc(m, cx + r * math.cos(a), cy + r * math.sin(a) + fall, 5.4, lit(CLOTH[(q + n + k) % 4], .8 + .2 * (q % 2)), 1, False, 4); disc(m, cx + r * math.cos(a) - 1, cy + r * math.sin(a) + fall - 1.5, 2.6, lit(CLOTH[(q + n + k) % 4], 1.12), 1, False, 1.2)
                over(p, m)
                in_ = ((X + .5 - cx) ** 2 + (Y + .5 - cy) ** 2) < 256
                sud = in_ & (Y > cy + 9 + 1.5 * np.sin(X * .5 + t * 5)); p[sud] = p[sud] * .55 + np.array((150, 176, 180)) * .45
                gl = in_ & (np.abs((X - cx) + (Y - cy) * .6 + 8) < 1.6); p[gl] = p[gl] * .7 + 255 * .3
                if 0 <= cy - 25 < H and (t * 2 + n) % 2 < 1.4: p[int(cy) - 25, x0 + 7:x0 + 9 + (int(t) + n) % 5 * 2] = (220, 160, 110)
        return p
    return f
def tower():                                                                    # the diving tower: someone always dares
    base = ramp([(0, (124, 142, 146)), (.6, (74, 96, 108)), (1, (34, 50, 66))]); P = 84; wall = layer(P)
    for y in range(0, P, 21): box(wall, 0, y, W, y + 1, (54, 74, 88), .8)
    for x in (30, 60, 90): box(wall, x, 0, x + 1, P, (54, 74, 88), .8)
    tow = layer(P * 2)
    for k in range(2):
        y = 30 + k * P; l = k == 0; x0, x1 = (0, 46) if l else (74, W); C = (112, 104, 104)
        box(tow, *((0, 0, 9, P * 2) if l else (111, 0, W, P * 2)), (66, 62, 70)); box(tow, *((7, 0, 9, P * 2) if l else (111, 0, 113, P * 2)), (90, 86, 92))
        box(tow, x0, y, x1, y + 8, C); box(tow, x0, y, x1, y + 2, (176, 168, 158)); box(tow, x0, y + 7, x1, y + 9, (60, 56, 64))
        for q in range(3): box(tow, x0 + 10 + q * 10 if l else x1 - 12 - q * 10, y - 15, x0 + 11 + q * 10 if l else x1 - 11 - q * 10, y, (206, 210, 204))
        a, b = (9, 31) if l else (89, 111); box(tow, a, y - 15, b, y - 14, (206, 210, 204)); box(tow, a, y - 8, b, y - 7, (178, 184, 182))
    MAN = ["..oo..", "..oo..", ".oooo.", "oooooo", "o.oo.o", "o.oo.o", "..ss..", ".ssss.", ".o..o.", ".o..o.", ".o..o.", ".oo.oo"]
    DIVE = ["o....o", "o....o", ".o..o.", ".oooo.", "..oo..", "..oo..", "..oo..", "..ss..", "..ss..", "..oo..", "..oo..", "..o...", "..o..."][::-1]
    pal = {'o': (44, 40, 54), 's': (150, 96, 92)}
    def f(t):
        y = t * 9; p = base.copy(); over(p, wall, y * .5); over(p, tow, y)
        for n in range(int(y // P) - 1, int(y // P) + 4):
            yy = 30 + n * P - y - 12; left = n % 2 == 0; go = (t * .55 + n * .37) % 3
            if go < 2.2: spr(p, MAN, (38 if left else 76), yy + (round(abs(math.sin(t * 9))) if go > 1.7 else 0), pal)
            else:
                u = (go - 2.2) * 1.8; spr(p, DIVE, (38 if left else 76) + (14 if left else -14) * min(1, u * 2.5), yy - 8 * math.sin(min(1, u * 3) * math.pi) + 260 * u * u, pal)
        return p
    return f
def rain():                                                                     # the great window, late, in the rain
    base = ramp([(0, (24, 28, 48)), (.6, (36, 40, 62)), (1, (18, 20, 34))]); far = layer(128); r = np.random.default_rng(4)
    for k in range(16):
        c = [(196, 150, 104), (176, 182, 196), (138, 112, 156), (170, 124, 112)][k % 4]; x, y, s = r.uniform(4, 116), r.uniform(0, 128), r.uniform(3, 8)
        m = layer(128); disc(m, x, y, s, c, .30); disc(m, x, y, s - 1.4, c, .52); a = m[..., 3:]; far[:] = np.where(a > 0, np.concatenate([m[..., :3], np.maximum(a, far[..., 3:])], 2), far)
    bar = layer(108)
    for x in (38, 79): box(bar, x, 0, x + 3, 108, (12, 14, 26)); box(bar, x, 0, x + 1, 108, (56, 60, 80))
    box(bar, 0, 0, W, 3, (12, 14, 26)); box(bar, 0, 0, W, 1, (56, 60, 80))
    dr = [(r.uniform(0, W), r.uniform(0, 300), r.uniform(14, 40), r.uniform(0, 9), 1 + (k % 5 == 0)) for k in range(34)]; still = [(int(r.uniform(0, W)), int(r.uniform(0, H))) for _ in range(150)]
    def f(t):
        y = t * 9; p = base.copy(); over(p, far, y * .4)
        s = (t * 34) % 330 - 100; p += np.clip(1 - np.abs(X - s - Y * .25) / 34, 0, 1)[..., None] * np.array((46, 42, 34))
        for x, yy in still: q = int(yy - y) % H; p[q, x] = p[q, x] * .5 + 92; p[(q + 1) % H, x] *= .72
        for x, y0, v, w, s_ in dr:
            yy = (y0 + t * v + 9 * math.sin(t * 1.7 + w) - y * .3) % 300 - 30
            for q in range(26):
                xx, j = int(x + 1.3 * math.sin((yy - q) * .12 + w)) % W, int(yy) - q
                if 0 <= j < H: p[j, xx] = p[j, xx] * (.62 + q * .012) + (210 if q < 2 else 52 - q * 1.6) * (.5 if q < 2 else 1)
                if q < 3 and s_ > 1 and 0 <= j < H and xx + 1 < W: p[j, xx + 1] = p[j, xx + 1] * .7 + 60
        over(p, bar, y); return p
    return f
def paddling():                                                                 # inside a paddling pool: printed vinyl, air in the rings
    P = 60; ring = layer(P); y, x = np.mgrid[0:P, 0:W]; s = np.sin((y + .5) / P * math.pi); C = np.array((150, 122, 140.))
    k = .34 + .56 * s ** .6; k = np.floor(k * 12 + B4[y % 4, x % 4]) / 12; ring[..., :3] = C * k[..., None]; ring[..., 3] = 1
    INK = (70, 74, 116); MAUVE = (206, 176, 168)
    STAR = ["....o....", "...ooo...", "...ooo...", "ooooooooo", ".ooooooo.", "..ooooo..", "..ooooo..", ".ooo.ooo.", ".oo...oo."]
    WHALE = ["...........oo.oo", "...........ooooo", "..oooooo.....oo.", ".oooooooooo.ooo.", "ooeoooooooooooo.", "oooooooooooooo..", ".wwwwwooooooo...", "...wwwwooo......"]
    BOAT = [".....o......", ".....oo.....", ".....ooo....", ".....oooo...", ".....ooooo..", ".....o......", "ooooooooooo.", ".ooooooooo..", "..ooooooo..."]
    def pr(rows, xx, yy, c):
        for j, r in enumerate(rows):
            for i, ch in enumerate(r):
                if ch != '.' and (i + xx) % W >= 0: q = (yy + j) % P; ring[q, (xx + i) % W, :3] = np.array({'o': c, 'e': (200, 204, 200), 'w': lit(c, 1.5)}[ch]) * (.45 + .75 * s[q, 0])
    pr(WHALE, 8, 24, INK); pr(STAR, 40, 15, MAUVE); pr(BOAT, 62, 30, MAUVE); pr(STAR, 92, 36, INK); pr(BOAT, 100, 12, INK)
    for q in range(4): ring[q] = tuple(lit((70, 58, 76), .7 + q * .15)) + (1,)
    for xx in range(0, W, 3): ring[1, xx, :3] = (128, 108, 126)
    def f(t):
        yy = t * 9; p = np.zeros((H, W, 3)); over(p, ring, yy); v = (Y + yy) % P; n = (Y + yy) // P
        for a, b, w in ((.09, .7, 1.1), (.05, -1.1, 1.7)):                       # wrinkles run along the seam and go flat
            wr = np.sin(X * a * 6.3 / 2 + n * 2.1 + t * b) + .5 * np.sin(X * .31 - t * .6 + n); dep = np.where(v < P / 2, v, P - v); on = (np.abs(wr) < .10) & (dep > 3) & (dep < 9 + 5 * np.sin(n + X * .1)); p[on] = p[on] * 1.22 + 4
        g = np.abs(v - 17 - 1.5 * np.sin(X * .07 + t + n)) < 1.5; g &= ((X * .8 + n * 37 + t * 5) % 74) < 40; p[g] = p[g] * .6 + 255 * .34
        c = (np.sin(X * .16 + t * 1.3 + np.sin(Y * .09)) + np.sin(Y * .19 - t + np.sin(X * .11 + t))) > 1.35; p[c] = p[c] * 1.1 + 10
        return p
    return f
def cistern():                                                                  # under the pool: arches, and the light off the water
    base = ramp([(0, (22, 30, 38)), (1, (12, 16, 26))]); P = 108
    def vault(c, wide, cx):
        l = layer(P)
        for y in range(P):
            for x in range(W):
                for m in cx:
                    d = abs(x - m); arch = y < 42 and d < 60 and (d / 60.) ** 2 + ((42 - y) / 40.) ** 2 > 1
                    if d < wide or (12 <= y < 42 and arch and d < 60) or y < 12:
                        n = y // 6; j = y % 6 == 0 or (x + (n % 2) * 6) % 12 == 0; e = .72 + .4 * (1 - min(1, abs(x - m + wide * .5) / wide)) if d < wide else .8
                        l[y, x] = lit(c, e * (.7 if j else 1 + .12 * (math.sin(n * 12.9 + ((x + (n % 2) * 6) // 12) * 78.2) * 43758.5 % 1 - .5))) + (1,)
        return l
    far, near = vault((52, 56, 62), 6, (30, 90)), vault((104, 90, 88), 9, (0, 120))
    def f(t):
        y = t * 9; p = base.copy(); over(p, far, y * .55); over(p, near, y); u = Y + y
        c = np.abs(np.sin(X * .10 + 1.5 * np.sin(u * .05 + t * .8)) + np.sin(u * .13 + 1.2 * np.sin(X * .07 - t * .9))) < .20
        c2 = np.clip(1 - np.abs(np.sin(X * .10 + 1.5 * np.sin(u * .05 + t * .8)) + np.sin(u * .13 + 1.2 * np.sin(X * .07 - t * .9))) / .5, 0, 1); c2 = np.floor(c2 * 3 + B4[Y % 4, X % 4]) / 3 * (p.sum(2) > 150); p += c2[..., None] * np.array((16, 34, 38)); q = int((t * 1.1 % 1) * 260); x = 44 + int(t * 1.1) * 29 % 36
        for k in range(5):
            if 0 <= q - k < H: p[q - k, x] = p[q - k, x] * .4 + (150 - k * 24)
        return p
    return f
ROOMS = [("SLIDE", slide), ("LAUNDRY", laundry), ("TOWER", tower), ("RAIN", rain), ("PADDLING", paddling), ("CISTERN", cistern)]
def main():
    shot = np.array(Image.open(sys.argv[1]).convert('RGB').crop((0, 0, 800, 480)).resize((400, 240), 0)).astype(float)
    x0, y0 = 140, 12; tank = shot[y0:y0 + H, x0:x0 + W]; hue = tank.max(2) - tank.min(2); keep = (hue > 95) | (tank.min(2) > 215)
    teal = (tank[..., 0] < 60) & (tank.max(2) < 190) & (np.abs(tank[..., 1] - tank[..., 2]) < 75); keep &= ~teal; keep[:16] = False; keep[:, :3] &= Y[:, :3] > 120; keep[:, -3:] &= Y[:, -3:] > 120
    yy, xx = np.nonzero(keep[:116] & (tank[:116, :, 0] > 190)); keep[yy.min():yy.max() + 1, xx.min():xx.max() + 1] = True      # the piece is solid
    out = sys.argv[2]; os.makedirs(out, exist_ok=True); fs = [(n, f()) for n, f in ROOMS]; Z = 2; gap = 14; fr = shot[0:240, x0 - 10:x0 + W + 10]
    for k in range(240 if len(sys.argv) < 4 else int(sys.argv[3])):
        t = k / 30; row = []
        for n, f in fs:
            a = np.clip(f(t + 2) * (.86 if n == 'LAUNDRY' else 1), 0, 255); v = 1 - .22 * ((X - 60) / 60.) ** 4; a *= v[..., None]; sh = np.roll(np.roll(keep, 3, 0), 3, 1); a[sh] *= .72
            i = fr.copy(); i[y0:y0 + H, 10:10 + W] = np.where(keep[..., None], tank, a); i[y0:y0 + 6, 10:10 + W] = np.where((shot[y0:y0 + 6, x0:x0 + W].min(2) > 150)[..., None], shot[y0:y0 + 6, x0:x0 + W], i[y0:y0 + 6, 10:10 + W]); row += [i, np.full((240, 7, 3), 14.)]
        Image.fromarray(np.concatenate(row[:-1], 1).astype('u1')).resize(((140 * 6 + 35) * Z, 240 * Z), 0).save(f'{out}/r{k:03d}.png')
main()
