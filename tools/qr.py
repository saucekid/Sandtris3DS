"""The QR code that installs the newest release with FBI, on the game's own update plate: python tools/qr.py OUT.png

It holds the address GitHub keeps for the newest release, so it never changes. The corner of the plate comes loose in pieces, which
turn into blocks and crumble. Needs an ffmpeg with qrencode; one with quirc also reads the picture back, small, turned and blurred.
"""
import os
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

from font import text

URL = 'https://github.com/saucekid/Sandtris3DS/releases/latest/download/sandtris.cia'
M = 6                                                           # pixels to a module, and to a cell of a block
INK, PLATE, RIM, DARK, BLUE = (8, 38, 54), (246, 250, 246), (240, 66, 52), (186, 34, 34), (34, 92, 150)
SAND = [(255, 75, 58), (255, 198, 31), (61, 109, 255), (60, 214, 90)]
rng = np.random.default_rng(12)


def ffmpeg(*a, **k):
    return subprocess.run(['ffmpeg', '-v', 'info', '-hide_banner', '-y', *a], capture_output=True, **k)


def modules():
    with tempfile.TemporaryDirectory() as d:
        open(d + '/t', 'w', newline='').write(URL)
        r = ffmpeg('-f', 'lavfi', '-i', 'qrencodesrc=textfile=t:level=M:case_sensitive=1:q=400:Q=400:bc=white:fc=black', '-frames:v', '1', 'q.png', cwd=d)
        if not os.path.exists(d + '/q.png'):
            sys.exit(r.stderr.decode()[-600:])
        a = np.asarray(Image.open(d + '/q.png').convert('L')) < 128
    y, x = np.where(a)
    a = a[y.min():y.max() + 1, x.min():x.max() + 1]
    run = int(np.argmin(a[0]))                                  # the edge of a finder is seven modules
    n = round(a.shape[0] / (run / 7))
    c = ((np.arange(n) + .5) * a.shape[0] / n).astype(int)
    return a[np.ix_(c, c)]


def picture():
    q = modules()
    n = len(q)
    assert n % 4 == 1 and all(q[:7, k].all() for k in (0, 6)), n
    side = (n + 8) * M                                          # with the four empty modules around it that a reader needs
    PX, PY, HEAD, R = 26, 34, 34, M
    PW, PH = side + 2 * R, HEAD + side + 2 * R
    W, FLOOR = PW + 2 * PX, PY + PH + 104
    im = np.zeros((FLOOR + 14, W, 4), np.uint8)

    def box(x0, y0, x1, y1, c, a=255):
        im[max(0, y0):y1, max(0, x0):x1] = (*c, a)

    def block(x, y, c):                                         # one cell of a piece, as the game draws it
        light, dark = (tuple(int(min(255, v * k + add)) for v in c) for k, add in ((1, 56), (.66, 0)))
        box(x, y, x + M, y + M, c)
        box(x, y, x + M, y + 1, light); box(x, y, x + 1, y + M, light)
        box(x, y + M - 1, x + M, y + M, dark); box(x + M - 1, y, x + M, y + M, dark)
        box(x + 2, y + 2, x + 4, y + 4, light)

    def write(s, px, x, y, c):                                  # in the middle of x
        t = text(s, px, False, .19)
        h, w = t.shape
        x -= w // 2
        im[y:y + h, x:x + w, :3] = im[y:y + h, x:x + w, :3] * (1 - t[..., None]) + np.array(c) * t[..., None]

    # the chain, the ring and the lug it hangs by
    cx = W // 2
    for k, y in enumerate(range(0, 14, 5)):
        box(cx - (2 if k % 2 else 1), y, cx + (2 if k % 2 else 1), y + 5, (196, 206, 206) if k % 2 else (128, 142, 146))
    box(cx - 24, PY - 16, cx + 24, PY + 2, RIM); box(cx - 24, PY - 16, cx + 24, PY - 14, (255, 122, 104))
    yy, xx = np.mgrid[:im.shape[0], :W]
    r = np.hypot(xx + .5 - cx, yy + .5 - (PY - 8))
    im[(r < 11) & (r >= 6)] = (*(170, 182, 184), 255); im[(r < 10) & (r >= 8)] = (*(226, 232, 230), 255)
    im[r < 6] = (*DARK, 255)
    # the plate
    box(PX, PY, PX + PW, PY + PH, RIM)
    box(PX, PY, PX + PW, PY + 2, (255, 122, 104)); box(PX, PY + PH - 2, PX + PW, PY + PH, DARK); box(PX + PW - 2, PY, PX + PW, PY + PH, DARK)
    X, Y = PX + R, PY + R + HEAD
    box(X, PY + R, X + side, Y, BLUE); box(X, Y - 2, X + side, Y, (24, 66, 112))
    write('SCAN TO DOWNLOAD', 16, cx, PY + R + 8, (246, 250, 246))
    box(X, Y, X + side, Y + side, PLATE)
    for j, i in zip(*np.where(q)):
        box(X + (i + 4) * M, Y + (j + 4) * M, X + (i + 5) * M, Y + (j + 5) * M, INK)

    # the corner that comes away: only the rim, never the empty modules
    right, low = X + side, Y + side
    gone = [(k, 0) for k in range(-9, 1)] + [(0, -k) for k in range(1, 8)]
    for i, j in gone:
        box(right + i * M, low + j * M, right + (i + 1) * M, low + (j + 1) * M, (0, 0, 0), 0)
    # pieces of code, further down pieces of the game
    shapes = {'S': [(1, 0), (2, 0), (0, 1), (1, 1)], 'L': [(0, 0), (0, 1), (0, 2), (1, 2)], 'T': [(0, 0), (1, 0), (2, 0), (1, 1)], 'O': [(0, 0), (1, 0), (0, 1), (1, 1)], 'I': [(0, 0), (1, 0), (2, 0), (3, 0)]}
    for s, x, y, c in (('I', -9, 2, RIM), ('L', 1, -3, RIM), ('S', -3, 2, SAND[1]), ('T', -14, 3, SAND[2]), ('O', -6, 4, SAND[3])):
        for i, j in shapes[s]:
            block(right + (x + i) * M, low + (y + j) * M, c)

    # the heap: every piece falls apart where it lands, and what stands too steep runs down
    heap = [[] for _ in range(W)]
    kinds = list(shapes.values())
    count = 62
    for k in range(count):
        colour = [2, 0, 3, 1, 2, 0, 1][k * 7 // count] if rng.random() < .9 else int(rng.integers(4))
        x0 = int(np.clip(rng.normal(W * .66, W * .13), 6, W - 34))
        for i, j in kinds[rng.integers(5)]:
            for g in range(M * M):
                x = x0 + i * M + g % M
                while True:
                    d = [(len(heap[x + s]), s) for s in (-1, 1) if 4 <= x + s < W - 4]
                    z, s = min(d, key=lambda v: (v[0], rng.random()))
                    if len(heap[x]) - z < 1 + (rng.random() < .35):
                        break
                    x += s
                heap[x].append(colour)
    for x, col in enumerate(heap):
        for z, c in enumerate(col):
            if FLOOR - 1 - z > low + R + 4:
                f = .93 + .14 * rng.random()
                im[FLOOR - 1 - z, x] = (*np.clip(np.array(SAND[c]) * f, 0, 255).astype(int), 255)
    # one piece half gone, and what trickles from it
    px, py = right - 3 * M, low + 7 * M
    for i, j in shapes['T']:
        block(px + i * M, py + j * M, SAND[0])
    hole = np.zeros((2 * M, 3 * M), bool)
    for _ in range(105):
        a, b = min(2 * M - 1, int(2 * M - abs(rng.normal(0, 4)))), int(rng.integers(3 * M))
        if im[py + a, px + b, 3] and not hole[a, b]:
            hole[a, b] = True
    for a, b in zip(*np.where(hole)):
        if len(heap[px + b]) < FLOOR - py - 2 * M - 2:
            im[py + a, px + b] = 0
            y = int(rng.integers(py + a + 2, FLOOR - len(heap[px + b])))
            im[y, px + b + int(rng.integers(-1, 2))] = (*SAND[0], 255)
    # the edge of the pool
    for k in range(W % 14 // 2 - 14, W, 14):
        c = (246, 248, 238) if (k + 14) // 14 % 2 else (24, 66, 104)
        box(k, FLOOR, min(W, k + 14), FLOOR + 14, c)
        box(k, FLOOR, min(W, k + 14), FLOOR + 2, tuple(min(255, v + 34) for v in c)); box(k, FLOOR + 12, min(W, k + 14), FLOOR + 14, tuple(int(v * .7) for v in c))
        box(k, FLOOR, k + 1, FLOOR + 14, tuple(int(v * .8) for v in c))
    return Image.fromarray(im).resize((W * 2, im.shape[0] * 2), 0)


def read(im):
    with tempfile.TemporaryDirectory() as d:
        im.save(d + '/i.png')
        r = ffmpeg('-i', d + '/i.png', '-vf', 'format=gray,quirc,metadata=print', '-f', 'null', '-')
        return URL.encode() in r.stderr + r.stdout


def main():
    im = picture()
    im.save(sys.argv[1], optimize=True)
    print(im.size, os.path.getsize(sys.argv[1]) // 1024, 'KB')
    for name, back in (('white', (255, 255, 255)), ('dark', (13, 17, 23))):
        page = Image.new('RGB', (im.width + 160, im.height + 160), back)
        page.paste(im, (80, 80), im)
        out = []
        for wide in (1000, 640, 480, 400, 320, 260):              # the whole picture as a camera would see it
            s = page.resize((wide, page.height * wide // page.width), Image.LANCZOS)
            t = page.rotate(8, Image.BICUBIC, fillcolor=back).resize(s.size, Image.BILINEAR)
            out.append('%d %s%s' % (wide, 'yes' if read(s) else 'NO', '/yes' if read(t) else '/NO'))
        print('read on %s, straight/turned:' % name, ', '.join(out))


if __name__ == '__main__':
    main()
