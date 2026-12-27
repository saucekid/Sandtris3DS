"""Things that stand about in the pool, set pixel by pixel. Flat tones and hard edges, like the blocks and the sand:
each has an outline in a dark shade of its own colour, light from the upper left, and no more than a dozen colours."""
import math

import numpy as np

WHITE, INK = (252, 252, 242), (6, 38, 52)


def outline(a, c):
    """One pixel round whatever is there."""
    on = np.pad(a[..., 3] > 0, 1)
    near = np.zeros_like(on)
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        near |= np.roll(on, (dy, dx), (0, 1))
    b = np.pad(a, ((1, 1), (1, 1), (0, 0)))
    b[near & ~on] = tuple(v / 255 for v in c) + (1,)
    return b


def bands(w, tones):
    """A row across something round: tones as (share of the width, colour), left to right."""
    out, at = np.zeros((w, 3)), 0.0
    for k, (share, c) in enumerate(tones):
        end = w if k == len(tones) - 1 else at + share * w
        out[int(round(at)):int(round(end))] = np.array(c) / 255
        at = end
    return out


STEEL = [(.12, (176, 204, 206)), (.16, (252, 252, 242)), (.40, (222, 236, 232)), (.18, (176, 204, 206)), (.14, (112, 148, 158))]


def tones(c, k=(.86, 1.35, 1.0, .8, .62)):
    c = np.array(c, float)
    return [(s, np.clip(c * m if m <= 1 else c + (255 - c) * (m - 1) * 1.4, 0, 255)) for (s, _), m in zip(STEEL, k)]


def bucket(sand, full=True):
    """An enamel pail with a stripe in the colour of what is in it."""
    a = np.zeros((29, 24, 4))
    for t in np.linspace(math.pi, 2 * math.pi, 90):          # the handle
        a[int(round(11 + 10 * math.sin(t))), int(round(11.5 + 9.4 * math.cos(t)))] = (.44, .58, .62, 1)
    for y in range(12, 28):
        i = (y - 12) // 5
        row = tones(sand) if 16 <= y <= 20 else STEEL
        a[y, 1 + i:23 - i, :3], a[y, 1 + i:23 - i, 3] = bands(22 - 2 * i, row), 1
    a[10:12, 0:24] = tuple(v / 255 for v in WHITE) + (1,)
    a[12, 1:23, :3] *= .8
    if full:
        for x in range(3, 21):
            for y in range(10 - round(3.4 * math.sin((x - 2) / 19 * math.pi) ** .7), 11):
                k = (1, 1.18, .88)[(x * 7 + y * 5) % 3] if y > 7 else 1.2
                a[y, x] = tuple(np.clip(np.array(sand) / 255 * k, 0, 1)) + (1,)
    return outline(a, (20, 60, 76))


def turn(a, deg):
    """Turned without smearing: every pixel takes the colour that covers most of it."""
    n = int(math.hypot(*a.shape[:2])) + 2
    yy, xx = (np.mgrid[0:n * 5, 0:n * 5] + .5) / 5 - n / 2
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    u, v = np.floor(xx * c - yy * s + a.shape[1] / 2).astype(int), np.floor(xx * s + yy * c + a.shape[0] / 2).astype(int)
    ok = (u >= 0) & (v >= 0) & (u < a.shape[1]) & (v < a.shape[0])
    big = np.zeros((n * 5, n * 5, 4))
    big[ok] = a[v[ok], u[ok]]
    out = np.zeros((n, n, 4))
    for y in range(n):
        for x in range(n):
            q = big[y * 5:y * 5 + 5, x * 5:x * 5 + 5].reshape(-1, 4)
            col, cnt = np.unique(q, axis=0, return_counts=True)
            out[y, x] = col[cnt.argmax()]
    return out


def clock():
    """A pace clock, the kind swimmers time laps with. The game turns the hand."""
    n = 55
    yy, xx = np.mgrid[0:n, 0:n] - n // 2
    r = np.hypot(xx, yy)
    a = np.zeros((n, n, 4))

    def put(m, c):
        a[m] = tuple(v / 255 for v in c) + (1,)
    put(r < 27.4, (20, 60, 76)); put(r < 26.4, (112, 148, 158)); put((r < 26.4) & (xx + yy < 8), (222, 236, 232)); put(r < 23.4, (20, 60, 76)); put(r < 22.4, (252, 252, 242))
    put((r < 22.4) & (np.hypot(xx - 2, yy - 2) > 21.6), (206, 222, 216))
    quarter = ((60, 214, 90), (61, 109, 255), (255, 198, 31), (240, 66, 52))
    for k in range(12):
        t = math.radians(k * 30 - 90)
        along, off = xx * math.cos(t) + yy * math.sin(t), abs(-xx * math.sin(t) + yy * math.cos(t))
        big = k % 3 == 0
        put((along > (14.5 if big else 17)) & (along < 20.5) & (off < (2.1 if big else 1.1)), quarter[k // 3] if big else INK)
    return a


def wheel(step):
    """The valve on the small pipe, in one of four positions; it turns while the pump runs."""
    n = 21
    yy, xx = np.mgrid[0:n, 0:n] - n // 2
    r = np.hypot(xx, yy)
    a = np.zeros((n, n, 4))
    t = math.radians(step * 22.5)
    u, v = xx * math.cos(t) + yy * math.sin(t), -xx * math.sin(t) + yy * math.cos(t)
    m = ((r > 6.3) & (r < 9.4)) | ((np.minimum(abs(u), abs(v)) < 1.1) & (r < 8)) | (r < 3)
    a[m] = (.94, .26, .2, 1)
    a[m & (xx + yy > 5)] = (.70, .14, .17, 1)
    a[(abs(r - 8.2) < .7) & (xx + yy < -7)] = (1, .62, .54, 1)
    a[r < 1.5] = (.99, .99, .95, 1)
    return outline(a, (98, 16, 30))


def block(w, h, stripe=None):
    """A starting block: a gritty red step on a white box."""
    a = np.zeros((h + 8, w, 4))
    for y in range(8, h + 8):
        a[y, :, :3], a[y, :, 3] = np.array((236, 244, 236)) / 255, 1
        a[y, w - 8:, :3] = np.array((168, 196, 200)) / 255
        a[y, :2, :3] = 1
    a[h + 4:, :, :3] *= (.72, .80, .84)
    if stripe is not None:
        a[24:36, 2:w - 8, :3], a[24:36, w - 8:, :3] = np.array(stripe) / 255, np.array(stripe) / 255 * .7
    for y in range(0, 12):
        i = max(0, 5 - y // 2)
        a[y, i:w - i, :3], a[y, i:w - i, 3] = np.array((240, 66, 52)) / 255, 1
        if y in (3, 6, 9):
            a[y, i + 3 + (y % 2):w - i - 3:3, :3] = np.array((196, 40, 44)) / 255
    a[0, 5:w - 5, :3] = np.array((255, 142, 124)) / 255
    a[10:12, :, :3] = np.array((164, 30, 40)) / 255
    a[12, :, :3] = np.array((176, 196, 194)) / 255
    return outline(a, (20, 60, 76))


def pipe(r, y1, collars):
    """Painted pipe with bolted collars and a foot."""
    w = 2 * r + 8
    a = np.zeros((y1, w, 4))
    a[:, 4:-4, :3], a[:, 4:-4, 3] = bands(2 * r, STEEL), 1
    a[:, 3], a[:, -4] = (.08, .24, .30, 1), (.08, .24, .30, 1)
    for y in list(collars) + [y1 - 10]:
        a[y:y + 10, 1:-1, :3], a[y:y + 10, 1:-1, 3] = bands(w - 2, tones((240, 66, 52))), 1
        a[y + 8:y + 10, 1:-1, :3] *= .72
        a[y, 1:-1] = a[y + 9, 1:-1] = (.38, .06, .12, 1)
        a[y:y + 10, 0] = a[y:y + 10, -1] = (.38, .06, .12, 1)
        for x in ((4, w // 2, w - 5) if r > 6 else (w // 2,)):
            a[y + 4:y + 6, x:x + 2, :3] = (1, .86, .8)
    return a
