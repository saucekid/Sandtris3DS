"""Sand puzzles: runs the maker (tools/puzzles.cpp) on many cores, ranks what it finds and writes core/puzzles.h.

    tools\\puzzles.cmd                     build the maker
    python tools/puzzles.py make 230 1     look for puzzles, 230 seconds on 12 cores, seeds from 1
    python tools/puzzles.py make 230 1 more    the same, going on from what was found before
    python tools/puzzles.py rank 40        let players of ten strengths try them, rank them, keep 40, write core/puzzles.h
    python tools/puzzles.py sheet          build/puzzles.png: every puzzle, what comes, what is asked; build/puzzles-ways.png: how it is done

Hardness is on the scale of a Rasch model: a player as strong as a puzzle is hard gets it half the time. Strengths and hardnesses are fitted
together, from who got what. It is about these players, not about people.
"""
import json, sys, os, math, glob, random, subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
R = Path(__file__).resolve().parent.parent
EXE, OUT, CORES = R / 'build/host/puzzles.exe', R / 'build/puz', 12

def run(args, text=None):
    return subprocess.run([str(EXE), *map(str, args)], input=text, capture_output=True, text=True, creationflags=getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0)).stdout

def spread(op, codes):
    """Many at once: every core takes the next one."""
    with ThreadPoolExecutor(CORES) as e:
        return [l.strip() for l in e.map(lambda c: run(op, c + '\n'), codes)]

def fit(tables):
    """tables: code -> [got] * 10 of `runs` each. Strengths and hardnesses that make this most likely, with a weak pull to the middle."""
    codes = list(tables); runs = tables[codes[0]][0]
    got = [tables[c][1] for c in codes]
    a = [(s - 4.5) * .6 for s in range(10)]; d = [0.0] * len(codes)
    for _ in range(600):
        ga, ha = [-x / 9 for x in a], [1 / 9] * 10
        for i, g in enumerate(got):
            gd, hd = -d[i] / 9, 1 / 9
            for s in range(10):
                p = 1 / (1 + math.exp(d[i] - a[s])); e = g[s] - runs * p; w = runs * p * (1 - p)
                gd -= e; hd += w; ga[s] += e; ha[s] += w
            d[i] += max(-1, min(1, gd / hd))
        a = [x + max(-.5, min(.5, g / h)) for x, g, h in zip(a, ga, ha)]
        m = sum(a) / 10; a = [x - m for x in a]
    return a, dict(zip(codes, d))

def ranks(v):
    o = sorted(range(len(v)), key=lambda i: v[i]); r = [0] * len(v)
    for k, i in enumerate(o): r[i] = k
    return r
def spearman(x, y):
    a, b = ranks(x), ranks(y); n = len(a)
    return 1 - 6 * sum((p - q) ** 2 for p, q in zip(a, b)) / (n * (n * n - 1))

def plainly(heap, pieces, flip):
    """A heap and its way to do it, with the colours numbered as they come: the same puzzle in other colours reads the same."""
    if flip: heap = ''.join(heap[r * 10:r * 10 + 10][::-1] for r in range(6))
    names = {}
    for x in heap + ''.join(p[1] for p in pieces): names.setdefault(x, str(len(names)) if x != '.' else '.')
    return ''.join(names[x] for x in heap), [(p[0], names[p[1]]) for p in pieces]
def alike(a, b):
    """0..1: how much of two puzzles is the same, either way round and in whatever colours. The same pieces in the same colours weigh in too: another
    heap round the same solution is no other puzzle."""
    cut = lambda c: [c[i:i + 4] for i in range(63, len(c), 4)]
    A, pa = plainly(a[:60], cut(a), False); best = 0
    for flip in (False, True):
        B, pb = plainly(b[:60], cut(b), flip)
        turn = {'3': '4', '4': '3', '5': '6', '6': '5'} if flip else {}
        pb = [(turn.get(s, s), c) for s, c in pb]
        heap = sum(x == y != '.' for x, y in zip(A, B)) / max(1, sum(x != '.' or y != '.' for x, y in zip(A, B)))
        best = max(best, heap + (.25 if pa == pb else 0))
    return min(1, best)

def told(lines):
    """What the maker says of each: code -> numbers by name, and the idea as letters."""
    t = {}
    for l in lines:
        w = l.split()
        if len(w) > 20 and float(w[0]) >= 0: t[w[2]] = dict(fun=float(w[0]), about=float(w[1]), idea=w[-1], **{w[i]: float(w[i + 1]) for i in range(3, len(w) - 2, 2)})
    return t

def rank(want):
    found = {l.split()[2] for p in glob.glob(str(OUT / 'm*.txt')) for l in open(p) if len(l.split()) > 2}
    kept = OUT / 'rated.json'; memo = json.loads(kept.read_text()) if kept.exists() else {}      # what has been worked out once
    def ask(key, op, codes):
        new = [c for c in codes if f'{key} {c}' not in memo]
        for c, l in zip(new, spread(op, new)): memo[f'{key} {c}'] = l
        kept.write_text(json.dumps(memo)); return [memo[f'{key} {c}'] for c in codes]
    say = told(ask('fun3', ['tell', 1, 16], sorted(found)))
    shelf = {}
    for c in sorted(say, key=lambda c: -say[c]['fun']):
        if say[c]['about'] >= -4: shelf.setdefault((c[60], c[62], round(say[c]['about']), say[c]['idea']), []).append(c)      # what everybody gets is no puzzle
    codes = [c for v in shelf.values() for c in v[:4]]         # the most fun ones of every goal, length, hardness and idea
    print(len(found), 'found,', len(codes), 'to rank')
    halves = []
    for seed in (1, 2):
        t = {}
        for l in ask(seed, ['rate', seed, 20], codes):
            w = l.split()
            if len(w) == 12: t[w[0]] = (int(w[1]), [int(x) for x in w[2:]])
        halves.append(t)
    both = {c: (40, [x + y for x, y in zip(halves[0][c][1], halves[1][c][1])]) for c in codes if c in halves[0] and c in halves[1]}
    a, d = fit(both); d1, d2 = fit(halves[0])[1], fit(halves[1])[1]
    print('strengths', ' '.join(f'{x:.1f}' for x in a))
    print('the same order from two separate rounds: %.3f' % spearman([d1[c] for c in both], [d2[c] for c in both]))
    # Which can be in it at all.
    ok = [c for c in both if sum(both[c][1][7:]) >= 48 and sum(both[c][1][:3]) <= 100]            # the strong ones get it at least two times in five
    sure = {}
    for l in ask('sure3', ['sure'], ok):
        w = l.split()
        if len(w) > 12: sure[w[0]] = dict(early=int(w[2]), ways=int(w[4]), of=int(w[6]), first=int(w[8]), firsts=int(w[10]), firm=float(w[12]), apart=int(w[14]))
    def out(c):
        s = sure.get(c)
        if not s: return 'not tried out'
        if s['early']: return 'a way with fewer pieces'
        if s['firm'] < .7: return 'too exact'
        if say[c]['plain'] < .6: return 'too much to look at'
        if int(c[62]) < 4 and s['ways'] > .12 * s['of']: return 'done by dropping anything'       # who falls into it has learned nothing
        if s['first'] > .4 * s['firsts']: return 'nearly any start will do'
    why = {}
    for c in ok: why[out(c)] = why.get(out(c), 0) + 1
    print('left out:', ', '.join(f'{n} {w}' for w, n in why.items() if w), '; left', why.get(None, 0))
    ok = [c for c in ok if not out(c)]
    # From the easiest to the hardest, more of them in the middle, where most people have most fun; at each step the most fun one that is
    # not like those before it, in looks or in its idea.
    lo, hi = min(d[c] for c in ok), max(d[c] for c in ok); picked = []
    for k in range(want):
        u = k / (want - 1); at = lo + (hi - lo) * (u + .09 * math.sin(2 * math.pi * u)); best, top = None, -9
        for c in ok:
            if c in picked or any(alike(c, p) > .62 for p in picked): continue
            v = say[c]['fun'] - 1.6 * abs(d[c] - at) - 2 * max([alike(c, p) for p in picked] or [0]) - .25 * sum(p[60] == c[60] for p in picked[-2:]) - .06 * sum(p[60] == c[60] for p in picked)
            v -= 2 * sure[c]['ways'] / max(1, sure[c]['of']) + .15 * min(3, sure[c]['apart'] - 1)      # one way is a find, many are luck
            v -= .1 * sum(say[p]['idea'] == say[c]['idea'] for p in picked)
            if v > top: best, top = c, v
        if best: picked.append(best)
    picked.sort(key=lambda c: d[c])
    with open(R / 'core/puzzles.h', 'w', newline='\n') as f:
        f.write('#pragma once\n// Made and ranked by tools/puzzles.py, the easiest first. The number is how hard it is, in hundredths; how a puzzle is written is in puzzle.h.\n'
                'namespace sand {\ninline constexpr struct { const char* code; short hard; } kPuzzles[] = {\n')
        for c in picked: f.write(f'    {{"{c}", {round(d[c] * 100)}}},\n')
        f.write('};\ninline constexpr int PUZZLES = sizeof kPuzzles / sizeof *kPuzzles;\n}\n')
    print(' #  hard  asks  pieces idea  starts    weak mid strong  fun  click surprise close plain')
    for i, c in enumerate(picked):
        g = both[c][1]; s = sure[c]; t = say[c]
        print(f'{i+1:2d} {d[c]:5.1f}  {c[60:62]}   {c[62]}     {t["idea"]:4s} {s["apart"]:2d} of {s["firsts"]:2d}  {sum(g[:3])/1.2:3.0f}% {sum(g[3:7])/1.6:3.0f}% {sum(g[7:])/1.2:3.0f}%  {t["fun"]:.2f}  {t["click"]:.2f}  {t["surprise"]:.2f}  {t["close"]:.2f}  {t["plain"]:.2f}')
    hard = {c: d[c] for c in picked}
    print('to play them in:', ' '.join(str(picked.index(c) + 1) for c in course(hard, {c: say[c]['idea'] for c in picked})))

def course(hard, idea):
    """An order to play them in. It gets harder in waves: every fourth is a rest. An idea is met alone, in the easiest one that has it, before it is met
    together with another."""
    left = sorted(hard, key=hard.get); known, way = set(), []
    while left:
        n = len(way); reach = left[:max(4, len(left) // 4)]
        new = lambda c: len(set(idea[c]) - known)
        can = [c for c in reach if new(c) <= 1] or reach
        rest = n % 4 == 3
        c = can[0] if rest or n < 3 else can[min(len(can) - 1, n % 4 + 1)]
        way.append(c); left.remove(c); known |= set(idea[c])
    return way

def sheet():
    from PIL import Image, ImageDraw
    import re
    pal = [(16, 58, 74), (240, 72, 64), (250, 200, 50), (60, 110, 240), (60, 200, 90), (255, 255, 255), (90, 90, 90), (90, 90, 90)]
    src = (R / 'source/tank.cpp').read_text(errors='ignore')
    m = re.search(r'kInk\[6\]\s*=\s*\{([^}]*)\}', src)
    if m:
        v = [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]{8}', m[1])]
        for i in range(1, 5): pal[i] = (v[i - 1] & 255, v[i - 1] >> 8 & 255, v[i - 1] >> 16 & 255)      # (the first of them is written gfx::WHITE)
    shapes = [[int(x, 16) for x in r] for r in re.findall(r'\{\s*(0x\w+),\s*(0x\w+),\s*(0x\w+),\s*(0x\w+)\s*\}', (R / 'core/board.cpp').read_text(errors='ignore'))][:7]
    got = re.findall(r'"([^"]+)", (-?\d+)', (R / 'core/puzzles.h').read_text())
    def tank(raw, deep=120):
        im = Image.new('RGB', (120, deep)); p = im.load()
        for y in range(deep):
            for x in range(120):
                b = raw[(264 - deep + y) * 120 + x]; k = b & 7; c = pal[k]; s = (b >> 3 & 3) * 9 if k else 0
                p[x, y] = tuple(max(0, v - s) for v in c)
        return im
    def piece(d, x, y, sh, rot, col, u=7):
        for q in range(16):
            if shapes[sh][rot] >> (15 - q) & 1: d.rectangle([x + q % 4 * u, y + q // 4 * u, x + q % 4 * u + u - 2, y + q // 4 * u + u - 2], fill=pal[col])
    def asks(d, x, y, c):
        g, w = c[60], int(c[61])
        if g == 'C': d.text((x, y), 'DRAIN ALL', fill='white'); d.rectangle([x + 58, y + 1, x + 68, y + 10], fill=pal[w])
        else: d.text((x, y), 'EMPTY THE TANK' if g == 'E' else f'CHAIN OF {w}', fill='white')
    COLS = 8; CW, CH = 150, 190
    big = Image.new('RGB', (COLS * CW, -(-len(got) // COLS) * CH), (9, 34, 44)); D = ImageDraw.Draw(big)
    ways = Image.new('RGB', (6 * 134 + 60, len(got) * 134), (9, 34, 44)); E = ImageDraw.Draw(ways)
    for i, (c, h) in enumerate(got):
        f = OUT / 'draw.bin'; subprocess.run([str(EXE), 'draw', c, str(f)]); raw = f.read_bytes(); n = int(c[62]); x, y = i % COLS * CW + 12, i // COLS * CH + 6
        D.text((x, y), f'{i + 1}', fill=(255, 220, 90)); asks(D, x + 20, y, c); big.paste(tank(raw[:31680], 108), (x, y + 14))
        for k in range(n): piece(D, x + k * 26, y + 128, int(c[63 + k * 4]), 0, int(c[64 + k * 4]), 6)
        E.text((4, i * 134 + 4), f'{i + 1}', fill=(255, 220, 90))
        for k in range(n + 1):
            ways.paste(tank(raw[k * 31680:(k + 1) * 31680]), (60 + k * 134, i * 134 + 7))
            if k < n: piece(E, 60 + k * 134 + (ord(c[65 + k * 4]) - 100) * 12, i * 134 + 9, int(c[63 + k * 4]), int(c[66 + k * 4]), int(c[64 + k * 4]), 12)
    big.save(R / 'build/puzzles.png'); ways.save(R / 'build/puzzles-ways.png'); print(big.size, ways.size)

if __name__ == '__main__':
    OUT.mkdir(parents=True, exist_ok=True); op = sys.argv[1]
    if op == 'make':
        secs, first = sys.argv[2], int(sys.argv[3])
        old = sorted({l.split()[2] for p in glob.glob(str(OUT / 'm*.txt')) for l in open(p) if len(l.split()) > 2}) if 'more' in sys.argv else []
        random.Random(first).shuffle(old)
        def one(s): return run(['make', s, secs] + ['more'] * bool(old), '\n'.join(old[s - first::CORES]) + '\n')
        with ThreadPoolExecutor(CORES) as e:
            for s, o in zip(range(first, first + CORES), e.map(one, range(first, first + CORES))): (OUT / f'm{s}.txt').write_text(o)
    elif op == 'rank': rank(int(sys.argv[2]))
    else: sheet()
