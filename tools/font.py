"""The game's own lettering: a rounded stencil alphabet drawn from strokes, like depth marks on a pool's edge.

glyph(ch, px, stencil) -> greyscale coverage image. The small size leaves out the stencil breaks so that it stays readable.
"""
import math

import numpy as np

# Strokes in a box 0..1 wide and 0..1 tall (y down). ('L', x0, y0, x1, y1) or ('A', cx, cy, rx, ry, from, to) in degrees,
# clockwise from the right. Then where the stencil breaks go: ('v', x) or ('h', y), optionally limited to a span.
L, A = 'L', 'A'
G = {
    'A': (.74, [(L, 0, 1, .5, 0), (L, .5, 0, 1, 1), (L, .2, .66, .8, .66)], [('v', .5)]),
    'B': (.66, [(L, 0, 0, 0, 1), (L, 0, 0, .6, 0), (L, 0, .47, .65, .47), (L, 0, 1, .6, 1), (A, .6, .235, .36, .235, -90, 90), (A, .6, .735, .4, .265, -90, 90)], [('v', .3)]),
    'C': (.7, [(A, .5, .5, .5, .5, 42, 318)], [('v', .5)]),
    'D': (.7, [(L, 0, 0, 0, 1), (L, 0, 0, .45, 0), (L, 0, 1, .45, 1), (A, .45, .5, .55, .5, -90, 90)], [('v', .32)]),
    'E': (.58, [(L, 0, 0, 0, 1), (L, 0, 0, 1, 0), (L, 0, .5, .85, .5), (L, 0, 1, 1, 1)], [('v', .34)]),
    'F': (.56, [(L, 0, 0, 0, 1), (L, 0, 0, 1, 0), (L, 0, .5, .85, .5)], [('v', .34)]),
    'G': (.74, [(A, .5, .5, .5, .5, 0, 318), (L, .58, .5, 1, .5)], [('v', .45)]),
    'H': (.68, [(L, 0, 0, 0, 1), (L, 1, 0, 1, 1), (L, 0, .5, 1, .5)], [('v', .5)]),
    'I': (.0, [(L, .5, 0, .5, 1)], [('h', .5)]),
    'J': (.54, [(L, 1, 0, 1, .66), (A, .5, .66, .5, .34, 0, 170)], [('h', .56)]),
    'K': (.68, [(L, 0, 0, 0, 1), (L, .08, .55, .95, 0), (L, .36, .4, 1, 1)], [('v', .2)]),
    'L': (.54, [(L, 0, 0, 0, 1), (L, 0, 1, 1, 1)], [('v', .36)]),
    'M': (.86, [(L, 0, 1, 0, 0), (L, 0, 0, .5, .62), (L, .5, .62, 1, 0), (L, 1, 0, 1, 1)], [('v', .5)]),
    'N': (.72, [(L, 0, 1, 0, 0), (L, 0, 0, 1, 1), (L, 1, 1, 1, 0)], [('v', .5)]),
    'O': (.76, [(A, .5, .5, .5, .5, 0, 360)], [('v', .5)]),
    'P': (.64, [(L, 0, 0, 0, 1), (L, 0, 0, .55, 0), (L, 0, .56, .55, .56), (A, .55, .28, .45, .28, -90, 90)], [('v', .32)]),
    'Q': (.76, [(A, .5, .5, .5, .5, 0, 360), (L, .62, .68, 1, 1.04)], [('v', .42)]),
    'R': (.68, [(L, 0, 0, 0, 1), (L, 0, 0, .55, 0), (L, 0, .53, .55, .53), (A, .55, .265, .42, .265, -90, 90), (L, .5, .55, 1, 1)], [('v', .32)]),
    'S': (.64, [(A, .5, .25, .46, .25, 90, 335), (A, .5, .75, .5, .25, -90, 155)], [('v', .5)]),
    'T': (.66, [(L, 0, 0, 1, 0), (L, .5, 0, .5, 1)], [('h', .2)]),
    'U': (.7, [(L, 0, 0, 0, .6), (L, 1, 0, 1, .6), (A, .5, .6, .5, .4, 0, 180)], [('v', .5)]),
    'V': (.72, [(L, 0, 0, .5, 1), (L, .5, 1, 1, 0)], [('v', .5)]),
    'W': (1.0, [(L, 0, 0, .26, 1), (L, .26, 1, .5, .32), (L, .5, .32, .74, 1), (L, .74, 1, 1, 0)], [('v', .5)]),
    'X': (.7, [(L, 0, 0, 1, 1), (L, 1, 0, 0, 1)], [('v', .5)]),
    'Y': (.7, [(L, 0, 0, .5, .5), (L, 1, 0, .5, .5), (L, .5, .5, .5, 1)], [('h', .64)]),
    'Z': (.64, [(L, 0, 0, 1, 0), (L, 1, 0, 0, 1), (L, 0, 1, 1, 1)], [('v', .3)]),
    '0': (.64, [(A, .5, .32, .5, .32, 180, 360), (A, .5, .68, .5, .32, 0, 180), (L, 0, .32, 0, .68), (L, 1, .32, 1, .68)], [('v', .5)]),
    '1': (.34, [(L, 0, .2, .8, 0), (L, .8, 0, .8, 1)], [('h', .56)]),
    '2': (.62, [(A, .5, .3, .5, .3, 185, 395), (L, .93, .46, 0, 1), (L, 0, 1, 1, 1)], [('v', .5)]),
    '3': (.62, [(A, .46, .25, .46, .25, 200, 450), (A, .48, .74, .52, .26, -90, 160)], [('v', .4)]),
    '4': (.68, [(L, .72, 0, 0, .7), (L, 0, .7, 1, .7), (L, .72, 0, .72, 1)], [('v', .42)]),
    '5': (.62, [(L, .92, 0, .1, 0), (L, .1, 0, .06, .44), (A, .47, .68, .53, .32, 220, 505)], [('v', .5)]),
    '6': (.64, [(A, .5, .68, .5, .32, 0, 360), (L, .02, .6, .62, 0)], [('v', .5)]),
    '7': (.6, [(L, 0, 0, 1, 0), (L, 1, 0, .34, 1)], [('h', .34)]),
    '8': (.64, [(A, .5, .245, .43, .245, 0, 360), (A, .5, .745, .5, .255, 0, 360)], [('v', .5)]),
    '9': (.64, [(A, .5, .32, .5, .32, 0, 360), (L, .98, .4, .38, 1)], [('v', .5)]),
    '.': (.0, [(L, .5, 1, .5, 1)], []), ',': (.08, [(L, .7, .98, .2, 1.14)], []), ':': (.0, [(L, .5, .3, .5, .3), (L, .5, .86, .5, .86)], []),
    '!': (.0, [(L, .5, 0, .5, .64), (L, .5, 1, .5, 1)], []), '?': (.54, [(A, .5, .26, .5, .26, 185, 440), (L, .55, .52, .5, .66), (L, .5, 1, .5, 1)], []),
    '-': (.4, [(L, 0, .54, 1, .54)], []), '+': (.52, [(L, 0, .54, 1, .54), (L, .5, .26, .5, .82)], []), '/': (.44, [(L, 1, 0, 0, 1)], []),
    "'": (.0, [(L, .5, 0, .5, .2)], []), '"': (.24, [(L, 0, 0, 0, .2), (L, 1, 0, 1, .2)], []), '%': (.8, [(A, .2, .2, .18, .15, 0, 360), (A, .8, .8, .18, .15, 0, 360), (L, .85, 0, .15, 1)], []),
    '(': (.34, [(A, 1, .5, 1, .62, 125, 235)], []), ')': (.34, [(A, 0, .5, 1, .62, -55, 55)], []), '&': (.74, [(A, .42, .22, .27, .22, 0, 360), (L, .24, .36, .95, 1), (A, .4, .74, .4, .26, 20, 262)], []),
    '=': (.46, [(L, 0, .38, 1, .38), (L, 0, .7, 1, .7)], []), '_': (.5, [(L, 0, 1.1, 1, 1.1)], []), '<': (.4, [(L, 1, .2, 0, .54), (L, 0, .54, 1, .88)], []), '>': (.4, [(L, 0, .2, 1, .54), (L, 1, .54, 0, .88)], []),
    '#': (.62, [(L, .3, .1, .2, .95), (L, .8, .1, .7, .95), (L, 0, .36, 1, .36), (L, 0, .7, 1, .7)], []), '*': (.4, [(L, .5, .1, .5, .6), (L, .05, .22, .95, .48), (L, .95, .22, .05, .48)], []),
    ' ': (.3, [], []),
}
CHARS = [c for c in map(chr, range(32, 96)) if c in G]


def points(stroke):
    if stroke[0] == L:
        return [stroke[1:3], stroke[3:5]]
    _, cx, cy, rx, ry, a, b = stroke
    n = max(8, int(abs(b - a) / 9))
    return [(cx + rx * math.cos(math.radians(a + (b - a) * i / n)), cy + ry * math.sin(math.radians(a + (b - a) * i / n))) for i in range(n + 1)]


def glyph(ch, px, stencil=True, weight=.2, pad=0, ss=4):
    """Coverage (0..1 float array, H x W) of one glyph whose capitals are px tall, with pad pixels around it."""
    wide, strokes, breaks = G[ch]
    t = weight * px                       # stroke thickness
    bw, bh = wide * px, px - t
    if ch == ' ':
        return np.zeros((px + 2 * pad, max(1, int(wide * px)) + 2 * pad))
    w = int(math.ceil(max(bw - t, 0) + t)) + 2 * pad
    h = px + 2 * pad + (int(px * .16) if ch in ',_Q' else 0)
    yy, xx = np.mgrid[0:h * ss, 0:w * ss]
    xx = (xx + .5) / ss - pad - t / 2
    yy = (yy + .5) / ss - pad - t / 2
    sx = max(bw - t, 0)
    d = np.full(xx.shape, 1e9)
    for s in strokes:
        pts = [(x * sx if sx else 0, y * bh) for x, y in points(s)]
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            dx, dy = x1 - x0, y1 - y0
            q = np.clip(((xx - x0) * dx + (yy - y0) * dy) / max(dx * dx + dy * dy, 1e-9), 0, 1)
            d = np.minimum(d, np.hypot(xx - x0 - q * dx, yy - y0 - q * dy))
    on = d <= t / 2
    if stencil:
        gap = max(.9, px * .055)
        for kind, at in breaks:
            on &= np.abs(xx - at * sx) > gap / 2 if kind == 'v' else np.abs(yy - at * bh) > gap / 2
    return on.reshape(h, ss, w, ss).mean((1, 3))


def text(s, px, stencil=True, weight=.2, track=.12):
    """A whole line as one coverage array."""
    parts = [glyph(c, px, stencil, weight) for c in s.upper()]
    h = max(p.shape[0] for p in parts)
    gap = int(round(track * px))
    out = np.zeros((h, sum(p.shape[1] + gap for p in parts) - gap))
    x = 0
    for p in parts:
        out[:p.shape[0], x:x + p.shape[1]] = np.maximum(out[:p.shape[0], x:x + p.shape[1]], p)
        x += p.shape[1] + gap
    return out


if __name__ == '__main__':
    import sys
    from PIL import Image
    rows = [text('SANDTRIS 0123456789', 40), text('ABCDEFGHIJKLMNOPQRSTUVWXYZ', 24), text("LOCAL WIRELESS? YES! 100% (3:00) + A/B & C - 7,250.", 16, False, .17),
            text('THE QUICK BROWN FOX JUMPS OVER A LAZY DOG 0123456789', 9, False, .17)]
    W = max(r.shape[1] for r in rows) + 20
    im = np.zeros((sum(r.shape[0] + 12 for r in rows) + 12, W))
    y = 12
    for r in rows:
        im[y:y + r.shape[0], 10:10 + r.shape[1]] = r
        y += r.shape[0] + 12
    Image.fromarray((im * 255).astype('uint8')).resize((W * 2, im.shape[0] * 2), 0).save(sys.argv[1])
