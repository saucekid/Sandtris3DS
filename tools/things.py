"""Draws what the LOST PROPERTY boss throws, grain by grain, into core/things.h. Usage: python tools/things.py [sheet.png]
Nothing has a hole in it: sand would lie in there and hold the thing up in the air."""
import math, sys
def seg(u, v, a, b):
    dx, dy = b[0]-a[0], b[1]-a[1]; k = min(1, max(0, ((u-a[0])*dx+(v-a[1])*dy)/(dx*dx+dy*dy)))
    return math.hypot(u-a[0]-k*dx, v-a[1]-k*dy)
def brick(u, v):                                 # moulded rubber: a raised edge, a grip sunk in the middle, two studs
    if abs(u) >= 14 or abs(v) >= 7 or abs(u)+abs(v) >= 19: return "."
    if abs(u) < 8 and abs(v) < 3: return "2" if v < -1 or abs(u) > 7 else "d"
    if abs(abs(u)-11) < 1 and abs(v) < 1: return "2"
    return "c" if abs(u) >= 13 or abs(v) >= 6 or abs(u)+abs(v) >= 18 else "1"
def flop(u, v):                                  # the sole seen from above, two straps from between the toes
    w = (5.6+1.3*math.sin(u*.17))*math.sqrt(max(0, 1-(abs(u)/15)**5)) if abs(u) < 15 else 0
    if abs(v) >= w: return "."
    d = min(seg(u, v, (8, 0), (-3, 5)), seg(u, v, (8, 0), (-3, -5)))
    if math.hypot(u-8, v) < 1.5: return "8"
    if d < 1.3: return "3"
    if d < 2.2 and v > 0: return "a"
    if abs(v) > w-1 or abs(u) > 14: return "a"
    return "a" if int(u+40) % 4 == 0 and int(v+40) % 2 == 0 and u < -4 else "4"      # the tread at the heel
def goggles(u, v):
    x, y = abs(u)-7.5, v
    d = math.hypot(x, y)
    if d < 4.7:
        if d > 3.9: return "2"
        s = u+7.5 if u < 0 else u-7.5
        return "3" if -3.4 < s+v < -2.2 and s < 1 else "6" if s+v < -1 else "5"
    if d < 6.8: return "3" if d < 6 or y < 0 else "e"
    if abs(u) < 3 and abs(v) < 1.6: return "8"
    if 13 < abs(u) < 17.5 and abs(v-(abs(u)-13)*.5) < 1.7: return "9" if int(abs(u)) == 15 else "7"
    return "."
def key(u, v):                                   # on its wristband, doubled over, with a number on it
    if math.hypot(u+1, v) < 4:                   # the tag
        if math.hypot(u+1, v) > 3: return "b"
        return "2" if (int(u+20), int(v+20)) in ((18, 18), (18, 19), (18, 20), (18, 21), (20, 18), (20, 19), (20, 20), (20, 21)) else "3"
    if -15 < u < -3 and abs(v) < (4 if u > -13 else 3): return "9" if abs(v) < .9 and u > -13 or abs(v) >= 3 else "7"
    if 2 < u < 15 and abs(v) < 1.6: return "b" if v > .5 else "8"
    if 9 < u < 14 and 1 < v < 4.5 and int(u) % 3 != 2: return "b" if v > 3.5 else "8"
    return "."
def band(u, v):                                  # an armband, seen through the end: the far wall lies in shadow
    d = math.hypot(u/12, v/10)
    if d >= 1: return "."
    if d < .46: return "9" if d > .36 or v < -2 else "f"
    if abs(u) < 2 and v < -7: return "3"
    if abs(d-.73) < .045 and v > -5: return "9"   # the weld
    return "g" if u+v < -10 and .74 < d < .92 else "7"
def cap(u, v):                                   # lies on its rim, as a cap does
    if v > 7 or v <= -9: return "."
    w = 13*math.sqrt(max(0, 1-((v-7)/16)**2)) if v < 5 else 13
    if abs(u) >= w: return "."
    if v > 5: return "i"
    if abs(u+v*.25-3) < 1.7: return "3"
    return "j" if u+v < -10 and abs(u) < w-1 else "i" if abs(u) > w-1.2 or abs(u+v*.25+3) < .6 or abs(u+v*.25-8) < .5 else "h"
def snorkel(u, v):                               # a long pipe with a bend and a bit to bite on
    d = min(seg(u, v, (-15, -5), (9, -5)), seg(u, v, (9, -5), (13, -1)), seg(u, v, (13, -1), (12, 5)))
    if seg(u, v, (12, 6), (8, 7)) < 2.3: return "2" if v > 6.5 else "1"
    if d >= 2.3: return "."
    if u < -11: return "9" if v > -4 else "7"
    if -3 < u < 0: return "2"                    # the clip for the strap
    return "e" if (v > -4 and u < 10) or (u > 13.6 and v > -2) else "3"
def bottle(u, v):
    if u > 11: return "." if abs(v) >= (3 if u < 15 else 0) else "2" if int(u) % 2 else "1"
    w = 5.6 if u < 7 else 5.6-(u-7)*.75
    if u <= -14 or abs(v) >= w or (u < -13 and abs(v) > 4.4): return "."
    if -7 < u < 3: return "3" if abs(u+2) < 1.1 and abs(v) < 3 or abs(v) < .9 and abs(u+2) < 3.2 else "a" if v > 4 else "4"      # the label
    if v < -3 and v > -4.6 and u < 8: return "3"
    return "l" if v > -1 else "k"                 # half full
def towel(u, v):                                 # rolled up; you look at the end of the roll on the right
    x = u-9
    d = math.hypot(x, v)
    if d < 7:
        a = math.atan2(v, x)/(2*math.pi)
        return "n" if (d/2.4-a) % 1 < .36 or d > 6.2 else "m"
    if -14 < u < 9 and abs(v) < 7 and not (u < -13 and abs(v) > 6):
        if 0 < u+9 < 2 or 0 < u+5 < 2: return "3"
        return "n" if v > 5 or (int(u*1.0+40)+2*int(v+40)) % 7 == 0 else "m"
    return "."
ALL = ((brick, .10, "diving brick"), (flop, -.30, "flip-flop"), (goggles, 0, "goggles"), (key, 0, "locker key"), (band, 0, "armband"), (cap, 0, "swimming cap"), (snorkel, 0, "snorkel"), (bottle, 0, "water bottle"), (towel, 0, "rolled towel"))
out = ["#pragma once", "// Written by tools/things.py: what LOST PROPERTY throws. A letter is a material (source/fight.cpp has their colours), a dot is nothing.",
       "namespace sand {", "struct Shape { int w, h; const char* row[26]; };", f"constexpr Shape kThings[{len(ALL)}] = {{"]
shapes = []
for f, turn, name in ALL:
    c, s, rows = math.cos(turn), math.sin(turn), []
    for y in range(-13, 13):
        rows.append("".join(str(f((x+.5)*c+(y+.5)*s, (y+.5)*c-(x+.5)*s)) for x in range(-18, 18)))
    rows = [r for r in rows if r.strip(".")]
    l = min(len(r)-len(r.lstrip(".")) for r in rows); e = max(len(r.rstrip(".")) for r in rows)
    rows = [r[l:e] for r in rows]
    w, h = e-l, len(rows)
    seen, todo = set(), [(-1, -1)]
    while todo:                                  # from outside: what cannot be reached is a hole
        p = todo.pop()
        if p in seen or not (-1 <= p[0] <= w and -1 <= p[1] <= h) or (0 <= p[0] < w and 0 <= p[1] < h and rows[p[1]][p[0]] != "."): continue
        seen.add(p); todo += [(p[0]+1, p[1]), (p[0]-1, p[1]), (p[0], p[1]+1), (p[0], p[1]-1)]
    assert all(rows[y][x] != "." or (x, y) in seen for y in range(h) for x in range(w)), name+" has a hole"
    assert math.hypot(w, h) < 39.5, (name, w, h)
    shapes.append((w, h, rows)); print(name, w, h)
    out.append(f"    {{{w}, {h}, {{                 // {name}\n" + ",\n".join(f'        "{r}"' for r in rows) + "}},")
out += ["};", "}"]
open("core/things.h", "w", newline="\n").write("\n".join(out)+"\n")
if len(sys.argv) > 1:                            # each as the game draws it, in five turns
    import re
    from PIL import Image
    src = open("source/fight.cpp", encoding="utf8").read()
    hexes = [int(x, 16) for x in re.findall(r"0x([0-9A-F]{6})", re.search(r"MATTER\[\] = \{(.*?)\}", src, re.S).group(1))]
    im = Image.new("RGB", (5*42, len(ALL)*42), (10, 44, 62))
    for n, (w, h, rows) in enumerate(shapes):
        for t in range(5):
            co, si = round(math.cos(t*math.pi/8)*256), round(math.sin(t*math.pi/8)*256)
            def at(x, y):
                dx, dy = 2*x-39, 2*y-39; i, j = (dx*co+dy*si+w*256) >> 9, (dy*co-dx*si+h*256) >> 9
                return rows[j][i] if 0 <= i < w and 0 <= j < h else "."
            for y in range(40):
                for x in range(40):
                    m = at(x, y)
                    if m == ".": continue
                    k = (1.22 if at(x, y-1) == "." else .62 if at(x, y+1) == "." else 1)*(.93+.0044*((x*13 ^ y*29) & 31))
                    c = hexes[int(m, 36)]
                    im.putpixel((t*42+x+1, n*42+y+1), tuple(min(255, int((c >> s & 255)*k)) for s in (16, 8, 0)))
    im.resize((im.width*4, im.height*4), Image.NEAREST).save(sys.argv[1])
