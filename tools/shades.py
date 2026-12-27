"""The shadows of the bosses' limbs, reaching in from the left: for the depth board and the depth painted on the pump room's wall.
Usage: shades.py [sheet.png]"""
import math, os, sys
from PIL import Image, ImageDraw, ImageFilter
from club import pack
W, H, S = 84, 22, 8
class Pen:
    def __init__(s): s.i = Image.new('L', (W * S, H * S)); s.d = ImageDraw.Draw(s.i)
    def dot(s, x, y, r, c=255, ry=None): ry = ry or r; s.d.ellipse([(x - r) * S, (y - ry) * S, (x + r) * S, (y + ry) * S], fill=c)
    def box(s, x0, y0, x1, y1, c=255): s.d.rectangle([x0 * S, y0 * S, x1 * S, y1 * S], fill=c)
    def poly(s, *p, c=255): s.d.polygon([(x * S, y * S) for x, y in p], fill=c)
    def run(s, f, r, n=400):                                              # a limb through f(u), r(u) thick
        for k in range(n + 1): s.dot(*f(k / n), r(k / n))
    def path(s, pts, r, c=255):
        for (a, b), (e, g) in zip(pts, pts[1:]):
            n = int(math.hypot(e - a, g - b) * 4) + 1
            for k in range(n + 1): s.dot(a + (e - a) * k / n, b + (g - b) * k / n, r, c)
def hose(p):
    for x in range(60): m = 11 + 3 * math.sin(x / 12); r = 6.6 if x % 5 < 3 else 4.6; p.box(x, m - r, x + 1, m + r)
    p.box(60, 6, 65, 16); p.box(66, 1, 71, 21)
    for k in range(5): p.box(71, 1.5 + k * 4, 76, 3.5 + k * 4)
def necks(p):
    p.path([(0, 5), (40, 5)] + [(40 + 11 * math.sin(a / 10), 16 - 11 * math.cos(a / 10)) for a in range(0, 9)], 2)
    p.dot(30, 5, 3.4)
    p.path([(0, 16), (18, 16)], 1.8); p.poly((17, 14), (22, 10), (22, 22), (17, 18))
    p.poly((46, 7.5), (51, 5), (63, 11), (54, 20), (47, 13))
    for x, y in ((64, 16), (68, 19), (69, 13), (60, 20.5), (74, 17), (75, 21)): p.dot(x, y, 1)
def tubes(p):
    for y0, y1, x in ((3, 4, 66), (10, 12, 76), (19, 19, 60)):
        p.run(lambda u: (u * (x - 9), y0 + (y1 - y0) * u + 1.6 * math.sin(u * 6 + y0)), lambda u: 1.15)
        p.box(x - 10, y1 - 2.8, x - 4, y1 + 2.8); p.box(x - 3, y1 - 1.6, x, y1 + 1.6)
def coil(p):
    pts = [(x, 8 + 2 * math.sin(x * .07)) for x in range(0, 58)]
    cx, cy = 58, 13.2
    end = [(cx + (7 - a * 1.0) * math.sin(a * .9), cy - (6 - a * .9) * math.cos(a * .9)) for a in [k / 12 for k in range(0, 62)]]
    every = pts + end
    for k, (x, y) in enumerate(every): p.dot(x, y, 7 - 5.6 * min(1, k / (len(every) - 8)))
    for k in range(7): x = 4 + k * 7; p.dot(x, 8 + 2 * math.sin(x * .07) + 7 - 5.6 * x / len(every) + .8, 1.9 - k * .1)
def lane(p):
    p.box(0, 10, 58, 11.6)
    for k in range(7): p.dot(3 + k * 7.6, 10.8, 3.2, ry=5.2 if k % 2 else 3.8)
    p.path([(54, 10.8), (60, 5), (66, 4)], 1.5); p.path([(54, 10.8), (60, 17), (66, 18)], 1.5)
    p.dot(71, 11, 9.6); p.dot(71, 11, 4.4, 0)
def pipes(p):
    p.box(0, 8, 58, 19)
    for x in (12, 38): p.box(x, 6.4, x + 5, 20.6)
    p.box(57, 5, 63, 22); p.box(24, 3, 26.4, 9); p.box(18.5, 1.4, 32, 3.8)
    for x, y in ((67, 13), (70, 9.5), (72, 15), (76, 12), (68, 18), (75, 19), (79, 16)): p.box(x - 1, y - 1, x + 1, y + 1)
def roller(p):
    p.path([(0, 5), (22, 16), (42, 5), (50, 11)], 1.5)
    for q in ((22, 16), (42, 5)): p.dot(*q, 3)
    p.path([(50, 11), (54, 11), (54, 3.2), (66, 3.2)], 1.1)
    p.box(57, 5.5, 79, 18); p.box(55.4, 7.5, 80.6, 16)
    for x, y in ((60, 21), (67, 20), (74, 22)): p.box(x, 17, x + 1.8, y)
def chill(p):
    p.box(0, 5, 34, 17)
    for x in (9, 22): p.box(x, 5, x + 1.4, 17, 0)
    p.box(34, 7.4, 55, 14.6); p.box(48, 5.6, 53, 16.4)
    p.poly((54, 7.6), (60, 6), (68, .6), (68, 21.4), (60, 16), (54, 14.4))
    for x, y, r in ((72, 6, 1.2), (75, 11, 1.7), (72, 16, 1.1), (80, 8, 1), (80, 15, 1.2)): p.dot(x, y, r)
def clock(p):
    p.poly((0, 7), (50, 9), (50, 13), (0, 15)); p.poly((49, 11), (56, 3.4), (82, 11), (56, 18.6))
    p.box(36, 8, 41, 14, 0)
    p.path([(0, 21), (30, 16.6)], 1.2)
NAVY = (8, 46, 74)
SKULL = """
......##########......
....##############....
...################...
..##################..
.####################.
.####################.
######################
######################
####.....####.....####
###.......##.......###
###.......##.......###
###.......##.......###
.###.....####.....###.
.#########..#########.
..#######....#######..
...######.##.######...
.....############.....
.....##.##..##.##.....
.....##.##..##.##.....
......#.##..##.#......
""".split()
def skull():                                                              # its steps rounded off, so its edges are as smooth as the numbers'
    i = Image.new('L', (24, 22))
    for y, row in enumerate(SKULL):
        for x, c in enumerate(row): i.putpixel((1 + x, 1 + y), 255 * (c == '#'))
    i = i.resize((24 * S, 22 * S), 0).filter(ImageFilter.GaussianBlur(.5 * S)).point(lambda v: 255 * (v > 122))
    return i.resize((24, 22), Image.BOX)
def main():
    sheet = Image.new('RGBA', (128, 256))
    for k, f in enumerate((hose, necks, tubes, coil, lane, pipes, roller, chill, clock)):
        p = Pen(); f(p)
        a = p.i.resize((W, H), Image.BOX).point(lambda v: 255 if v > 118 else 96 if v > 44 else 0)      # a hard shadow with a thin soft edge
        t = Image.new('RGBA', (W, H), (6, 38, 52, 255)); t.putalpha(a); sheet.paste(t, (1, 1 + k * (H + 2)))
    q = skull(); t = Image.new('RGBA', q.size, NAVY + (255,)); t.putalpha(q); sheet.paste(t, (96, 1))      # for the depth board
    if len(sys.argv) > 1:
        o = Image.new('RGBA', sheet.size, (236, 242, 234, 255)); o.alpha_composite(sheet); o.crop((0, 0, 124, 220)).resize((1240, 2200), 0).convert('RGB').save(sys.argv[1])
    os.makedirs('build', exist_ok=True)
    pack('shades', sheet, 'rgba8')
if __name__ == '__main__': main()
