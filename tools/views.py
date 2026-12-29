"""What the rooms behind the tank are painted with: the kelp forest (a sheet of 128 x 512 pixels, its layers one under another), the
slide's tower and the cistern. Writes romfs/kelp, tower, bricks and ripples .t3x. Usage: views.py [folder for pictures]"""
import math, os, subprocess, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
W, H = 128, 512
B4 = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) + .5) / 16
def sheet():
    a = np.zeros((H, W, 4), 'u1'); a[508:, 124:] = 255; return a
def ramp(a, y0, h, stops, steps=9):
    """Colours that run into each other: so many steps that none of them shows as a band. stops: (0..1, colour)"""
    ks = [s[0] for s in stops]
    for y in range(h):
        for x in range(W):
            t = y / (h - 1) * steps; t = (math.floor(t) + (t % 1 > B4[y % 4, x % 4] * .5 + .25)) / steps
            a[y0 + y, x, :3] = [np.interp(min(t, 1), ks, [s[1][k] for s in stops]) for k in range(3)]; a[y0 + y, x, 3] = 255
def dot(a, x, y, c, al=255):
    if 0 <= y < H: a[int(y), int(x) % W] = tuple(c) + (al,)
def wave(seed, n, amp, low=1):
    """A line that ends where it began."""
    r = np.random.default_rng(seed); x = np.arange(W) / W * 2 * math.pi; y = np.zeros(W)
    for k in range(low, low + n): y += r.uniform(-1, 1) / (k - low + 1) ** .8 * np.sin(k * x + r.uniform(0, 7))
    return y / max(1e-6, np.abs(y).max()) * amp
def noise(x, y, s=0): v = math.sin(x * 127.1 + y * 311.7 + s * 74.7) * 43758.5453; return v - math.floor(v)
def mul(c, k): return tuple(int(min(255, v * k)) for v in c)
def mix(a, b, t): return tuple(int(p + (q - p) * t) for p, q in zip(a, b))
def glyph(a, x, y, rows, pal):
    for j, r in enumerate(rows):
        for i, ch in enumerate(r):
            if ch in pal: dot(a, x + i, y + j, pal[ch])

FISH = ["..ooo...o", ".oooooo.o", "oeoooooo.", ".oooooo.o", "..ooo...o"]
def shoal(a, y, cols):
    for k, c in enumerate(cols): glyph(a, 2 + k * 14, y, FISH, {'o': c, 'e': mul(c, 1.5)})

def kelp():
    a = sheet()
    ramp(a, 0, 216, [(0, (58, 124, 112)), (.4, (32, 88, 88)), (1, (10, 40, 52))], 40)
    def forest(y0, stems, dk, lt, leaf, gap):
        for s, x0 in enumerate(stems):
            for y in range(128):                                                          # it goes on above and below itself
                m = 2.4 * math.sin(y / 128 * 2 * math.pi + s * 1.7)
                for q in range(2): dot(a, x0 + m + q, y0 + y, dk if q else lt)
            for k in range(128 // gap):
                side = 1 if (k + s) % 2 else -1; yy = k * gap + s * 5 % gap
                for i in range(leaf):                                                     # long blades that hang from the stem
                    x = x0 + 2.4 * math.sin(yy / 128 * 2 * math.pi + s * 1.7) + side * (1 + i); y = yy - 4 + i * .35 + i * i * .05; th = leaf * .42 * math.sin(math.pi * min(1, (i + 1.5) / (leaf + 1)) ** .8) + 1
                    for q in range(int(th)): dot(a, x, y0 + (int(y) + q) % 128, lt if q == int(th) // 2 or q == 0 else dk)
                for q in range(9):
                    if (q % 3 - 1) or q // 3 - 1 or 1: dot(a, x0 + side + 2.4 * math.sin(yy / 128 * 2 * math.pi + s * 1.7) + q % 3 * side, y0 + (yy - 3 + q // 3) % 128, lt)
    forest(216, (6, 34, 58, 88, 112), (24, 78, 74), (34, 94, 82), 10, 16)
    forest(344, (14, 92), (12, 52, 54), (22, 74, 62), 17, 16)
    shoal(a, 474, [(150, 176, 150), (104, 150, 132), (186, 142, 104), (66, 112, 108)])
    a[508:, 124:] = 255
    return a

def bricks():
    """Glazed brick, 64 x 64, for the cistern. It is only light and dark: its colour comes with the wall."""
    a = np.zeros((64, 64, 4), 'u1'); a[..., 3] = 255
    for y in range(64):
        for x in range(64):
            r = y // 8; q = (x + (r % 2) * 8) % 64; n = noise(q // 16, r, 3); j = y % 8 == 7 or q % 16 == 15; v = .80 + .16 * n
            if y % 8 == 0 or q % 16 == 0: v += .09
            if y % 8 == 6 or q % 16 == 14: v -= .10
            if n > .82: v -= .16
            a[y, x, :3] = [int(255 * min(1, v * k)) for k in ((.62, .66, .70) if j else (1, 1, 1))]
    return a
def ripples():
    """Light that comes off moving water, 64 x 64. Only its lines are there; the rest is a hole."""
    a = np.zeros((64, 64, 4), 'u1'); a[..., :3] = 255; r = np.random.default_rng(11); p = [(r.uniform(0, 64), r.uniform(0, 64)) for _ in range(13)]
    for y in range(64):
        for x in range(64):
            d = sorted(math.hypot(min(abs(x - u), 64 - abs(x - u)), min(abs(y - v), 64 - abs(y - v))) for u, v in p)
            if d[1] - d[0] < 1.5 + .8 * noise(x // 5, y // 5, 2): a[y, x, 3] = 255
    return a
def hall():
    """The wall of the slide's tower, 128 x 128: large dark tiles. Only light and dark: the colour comes with the wall."""
    a = np.zeros((128, 128, 4), 'u1'); a[..., 3] = 255
    for y in range(128):
        for x in range(128):
            v = .84 + .13 * noise(x // 32, y // 32, 5) + .05 * (noise(x // 2, y // 2, 9) > .8)
            if x % 32 == 0 or y % 32 == 0: v += .10
            if x % 32 >= 30 or y % 32 >= 30: v = .60
            a[y, x, :3] = int(255 * min(1, v))
    return a

def laundry():
    """128 x 128: two washing machines, 60 x 66 each, with holes where their doors are glass; the back of a drum, washing, suds."""
    a = np.zeros((128, 128, 4), 'u1'); a[126:, 126:] = 255; r = np.random.default_rng(5)
    def px(x, y, c):
        if 0 <= x < 128 and 0 <= y < 128: a[int(y), int(x)] = tuple(int(min(255, max(0, v))) for v in c) + (255,)
    def box(x0, y0, x1, y1, c):
        for y in range(y0, y1):
            for x in range(x0, x1): px(x, y, c)
    for m, X in enumerate((0, 64)):
        BODY = ((126, 142, 144), (134, 136, 128))[m]
        for y in range(66):
            for x in range(60):
                k = 1 - .10 * y / 66 + (.02 if noise(x // 7, y // 5, m) > .7 else 0)
                if x == 0 or y == 0: k = 1.22
                if x >= 58: k = .60
                if y >= 62: k = .42 if y > 62 else .7
                if y == 14: k = .74
                if y == 15: k = 1.12
                d = math.hypot(x - 29.5, y - 38.5)
                c = mul(BODY, k)
                if d < 24.6 and x + y > 62: c = mul(c, .66)
                if d < 17: continue
                px(X + x, y, c)
        box(X + 4, 4, X + 21, 11, (92, 106, 112)); box(X + 4, 4, X + 21, 5, (62, 74, 82)); box(X + 9, 9, X + 16, 10, (150, 164, 164))      # where the powder goes
        for y in range(3, 13):
            for x in range(40, 50):
                d = math.hypot(x - 44.5, y - 7.5)
                if d < 4.6: px(X + x, y, (208, 212, 204) if d < 3.4 and x + y < 53 else (164, 172, 168) if d < 3.4 else (70, 82, 90))
        for q in range(4): px(X + 44 + q * (m * 2 - 1) // 2, 7 - q, (190, 64, 56))
        box(X + 5, 33, X + 8, 36, (96, 108, 112)); box(X + 5, 41, X + 8, 44, (96, 108, 112))
        if m:                                                                # this one takes coins, has a dent, and a plaster over the dent
            box(X + 26, 4, X + 34, 11, (70, 82, 90)); box(X + 29, 5, X + 31, 10, (24, 32, 40))
            for q in range(9): box(X + 47 + q // 2, 52 + q // 3, X + 48 + q // 2 + 1, 56 + q // 3, (204, 158, 118)); 
        else: box(X + 26, 5, X + 34, 10, (30, 52, 56)); box(X + 28, 7, X + 29, 8, (120, 200, 170)); box(X + 31, 7, X + 32, 8, (120, 200, 170))
        for q in range(7): x, y = int(r.integers(2, 56)), int(r.integers(17, 60)); (a[y, X + x, 3] and math.hypot(x - 29.5, y - 38.5) > 24) and px(X + x, y, mul(BODY, .72))
    for y in range(40):                                                     # the drum: holes in rings, and three ribs that show it turns
        for x in range(40):
            d, g = math.hypot(x - 19.5, y - 19.5), math.atan2(y - 19.5, x - 19.5)
            if d > 19.6: continue
            c = mul((74, 92, 102), .62 + .4 * (1 - d / 20)); ring = round(d / 3.6)
            if ring and abs(d - ring * 3.6) < .9 and (g / (2 * math.pi) * ring * 6) % 1 < .34: c = (40, 54, 66)
            if d > 11 and abs(((g / (2 * math.pi) * 3) % 1) - .5) < 1.5 / d: c = (142, 160, 164)
            px(x, 68 + y, c)
    def cloth(X, Y, w, h, seed):                                            # a wet lump, in light and dark: its colour comes with the machine
        for y in range(h):
            for x in range(w):
                u, v = (x + .5 - w / 2) / (w / 2), (y + .5 - h / 2) / (h / 2); g = math.atan2(v, u)
                if math.hypot(u, v) > .82 + .16 * math.sin(g * 3 + seed) + .06 * math.sin(g * 7 + seed * 2): continue
                f = math.sin(u * 5 + v * 3 + seed + 1.4 * math.sin(v * 3)); k = 250 if f > .45 else 206 if f > -.4 else 146
                if v > .55: k *= .8
                if seed == 2 and (x + y // 2) % 6 < 2: k = k * .62
                px(X + x, Y + y, (k, k, k))
    cloth(42, 68, 24, 17, 1); cloth(68, 68, 22, 18, 2); cloth(92, 68, 18, 15, 4)
    for y in range(18):
        for x in range(40):                                                 # suds against the glass
            top = 5 + 2.4 * math.sin(x * .5) + 1.6 * math.sin(x * 1.17 + 1)
            if y > top and (noise(x, y, 8) > .22 or y > top + 3): px(42 + x, 90 + y, (238, 246, 250) if y < top + 2 or noise(x // 2, y // 2, 4) > .7 else (178, 206, 220))
    return a
def vinyl():
    """128 x 128: three rings of a paddling pool, 42 high each, as they are printed. Light and dark, and white: the colour comes with the ring."""
    a = np.zeros((128, 128, 4), 'u1'); a[..., 3] = 255; a[..., :3] = 206
    STAR = ["....o....", "...ooo...", "...ooo...", "ooooooooo", ".ooooooo.", "..ooooo..", "..ooooo..", ".ooo.ooo.", ".oo...oo."]
    WHALE = ["..............oo...oo", "..............ooo.ooo", "...ooooooo.....ooooo.", "..oooooooooo....ooo..", ".oooooooooooo...oo...", "ooo.oooooooooo.ooo...", "ooooooooooooooooo....", "oooooooooooooooo.....", ".wwwwwwoooooooo......", "..wwwwwwoooooo.......", "....wwwwoooo........."]
    BOAT = [".......o.......", ".......oo......", ".......ooo.....", ".......oooo....", ".......ooooo...", ".......oooooo..", ".......o.......", "ooooooooooooooo", ".ooooooooooooo.", "..ooooooooooo..", "...ooooooooo..."]
    def pr(rows, x, y, k, w=255):
        for j, r in enumerate(rows):
            for i, ch in enumerate(r):
                if ch != '.': a[y + j, (x + i) % 128, :3] = w if ch == 'w' else k
    for x, y, t in ((6, 17, 0), (30, 11, 1), (50, 20, 0), (72, 13, 0), (94, 19, 0), (113, 12, 0)): pr(STAR, x, y, 255 if not t else 150)
    pr(WHALE, 8, 58, 255); pr(WHALE, 70, 60, 140, 232); pr(STAR, 44, 56, 150); pr(STAR, 108, 55, 255)
    pr(BOAT, 10, 100, 150); pr(BOAT, 56, 98, 255); pr(BOAT, 98, 101, 150)
    for x in range(128):                                                    # a wave of print under the boats
        y = 113 + int(1.6 * math.sin(x * 2 * math.pi / 16)); a[y:y + 2, x, :3] = 244
    for n in range(3):                                                      # it is gathered along every weld
        y0 = n * 42
        for q in range(26):
            x = int(noise(q, n, 1) * 128); up = q % 2; L = 3 + int(5 * noise(q, n, 2))
            for j in range(L):
                y = y0 + 1 + j if up else y0 + 40 - j; xx = (x + (j // 3) * (1 if q % 3 else -1)) % 128
                a[y, xx, :3] = (a[y, xx, :3] * (.72 + .03 * j)).astype('u1'); a[y, (xx + 1) % 128, :3] = np.minimum(255, a[y, (xx + 1) % 128, :3] * 1.14).astype('u1')
        a[y0, :, :3] = 96; a[y0 + 41, :, :3] = 120
        for x in range(0, 128, 3): a[y0, x, :3] = 190
    for y in range(12):                                                     # and once it had a hole
        for x in range(15):
            if min(x, 14 - x) + min(y, 11 - y) < 2: continue
            a[66 + y, 30 + x, :3] = 252 if (x // 3 + y // 3) % 2 else 176
            if x in (0, 14) or y in (0, 11): a[66 + y, 30 + x, :3] = 130
    a[126:, :, :3] = 255
    return a

def mosaic():
    """Small square tiles of a bath, 64 x 64, eight by eight. Only light and dark: the colour comes with the wall."""
    a = np.zeros((64, 64, 4), 'u1'); a[..., 3] = 255
    for y in range(64):
        for x in range(64):
            n = noise(x // 8, y // 8, 21); v = .90 + .08 * n
            if n > .93: v = .80
            if x % 8 == 0 or y % 8 == 0: v += .06
            if x % 8 == 7 or y % 8 == 7: v = .64
            a[y, x, :3] = int(255 * min(1, v))
    return a

def main():
    from art import TEX3DS
    os.makedirs(HERE + '/../obj/art', exist_ok=True)
    for name, make in (('kelp', kelp), ('bricks', bricks), ('ripples', ripples), ('hall_', hall), ('laundry', laundry), ('vinyl', vinyl), ('mosaic', mosaic)):
        png = f'{HERE}/../obj/art/{name}.png'; im = Image.fromarray(make()); im.save(png)
        subprocess.run([TEX3DS, '-f', 'rgba5551', '-z', 'auto', *(['-m', 'box'] if name == 'mosaic' else []), '-o', f'{HERE}/../romfs/{name.replace("hall_", "tower")}.t3x', png], check=True, stdout=subprocess.DEVNULL)
        if len(sys.argv) > 1: im.resize((im.width * 2, im.height * 2), 0).save(f'{sys.argv[1]}/{name}.png')
if __name__ == '__main__': main()
