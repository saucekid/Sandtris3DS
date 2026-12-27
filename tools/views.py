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

def main():
    from art import TEX3DS
    os.makedirs(HERE + '/../obj/art', exist_ok=True)
    for name, make in (('kelp', kelp), ('bricks', bricks), ('ripples', ripples), ('hall_', hall)):
        png = f'{HERE}/../obj/art/{name}.png'; im = Image.fromarray(make()); im.save(png)
        subprocess.run([TEX3DS, '-f', 'rgba5551', '-z', 'auto', '-o', f'{HERE}/../romfs/{name.replace("hall_", "tower")}.t3x', png], check=True, stdout=subprocess.DEVNULL)
        if len(sys.argv) > 1: im.resize((im.width * 2, im.height * 2), 0).save(f'{sys.argv[1]}/{name}.png')
if __name__ == '__main__': main()
