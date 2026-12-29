"""Synthesises every sound and all the music. Nothing is sampled: each sound is a stack of layers written below.

Palette: damp sand, glazed tile, a steel bucket, one echoing pool hall, and a band of the people who work there: a nylon
guitar, an upright bass, a wooden flute and whatever can be hit. Rewards are played by that band and everything with a pitch is
in D, so a chain of clears plays along with the music. Nothing repeats exactly: what is heard often has several takes.
Method after the MIT licensed skill github.com/owoevan-dev/sfx-skill (transient, body, low, tail; one shared space;
frequent sounds plain and quiet). None of its code is used.
Usage: sound.py [fx|old]   writes romfs/sfx.bin, romfs/*.ima, source/sounds.h, meta/banner.wav and build/audio for listening
"""
import glob
import os
import shutil
import subprocess
import sys
from multiprocessing import Pool

import numpy as np

SR = 32000
HERE = os.path.dirname(os.path.abspath(__file__))
OUT, ROM, META = HERE + '/../build/audio/', HERE + '/../romfs/', HERE + '/../meta/'
D4 = 293.665
NAMES = {'C': 0, 'C#': 1, 'Db': 1, 'D': 2, 'D#': 3, 'Eb': 3, 'E': 4, 'F': 5, 'F#': 6, 'G': 7, 'G#': 8, 'Ab': 8, 'A': 9, 'A#': 10, 'Bb': 10, 'B': 11}


# devkitPro's shell on Windows has a PATH of its own, so look where winget puts it as well
FFMPEG = shutil.which('ffmpeg') or next(iter(glob.glob(os.path.expanduser('~/AppData/Local/Microsoft/WinGet/Packages/*FFmpeg*/*/bin/ffmpeg.exe')) + glob.glob('C:/Users/*/AppData/Local/Microsoft/WinGet/Packages/*FFmpeg*/*/bin/ffmpeg.exe')), 'ffmpeg')

def hz(n):
    return 440 * 2 ** ((NAMES[n[:-1]] + 12 * int(n[-1]) - 57) / 12)


def T(sec):
    return np.arange(int(sec * SR)) / SR


def env(sec, a=.002, d=.2, hold=0.0):
    """Quick rise, then an exponential fall that reaches silence at the end."""
    t = T(sec)
    e = np.where(t < a, t / a, np.where(t < a + hold, 1, np.exp(-(t - a - hold) / d)))
    n = min(len(e), int(.012 * SR))
    e[-n:] *= np.linspace(1, 0, n)
    return e


def filt(x, lo=None, hi=None, order=2):
    n = len(x)
    m = 1 << int(np.ceil(np.log2(n + 2048)))
    f = np.fft.rfftfreq(m, 1 / SR)
    k = np.ones(len(f))
    if lo:
        k *= 1 / np.sqrt(1 + (lo / np.maximum(f, .01)) ** (2 * order))
    if hi:
        k *= 1 / np.sqrt(1 + (f / hi) ** (2 * order))
    return np.fft.irfft(np.fft.rfft(x, m) * k, m)[:n]


def fftconvolve(a, b):
    n = len(a) + len(b) - 1
    m = 1 << int(np.ceil(np.log2(n)))
    return np.fft.irfft(np.fft.rfft(a, m) * np.fft.rfft(b, m), m)[:n]


def noise(sec, seed, lo=None, hi=None):
    x = filt(np.random.default_rng(seed).normal(0, 1, int(sec * SR)), lo, hi)
    return x / (np.abs(x).max() + 1e-9)


def glide(sec, f0, f1, k):
    """A sine falling (or rising) from f0 to f1; k is how fast it gets there, in seconds."""
    f = f1 + (f0 - f1) * np.exp(-T(sec) / k)
    return np.sin(2 * np.pi * np.cumsum(f) / SR)


def modes(sec, f, parts, seed=0):
    """A struck thing: (ratio, level, decay seconds) for each of its modes."""
    t, r = T(sec), np.random.default_rng(seed)
    x = sum(a * np.exp(-t / d) * np.sin(2 * np.pi * f * k * t + r.uniform(0, .5)) for k, a, d in parts if f * k < SR * .45)
    x[:32] *= np.linspace(0, 1, 32)
    n = min(len(x), 400)
    x[-n:] *= np.linspace(1, 0, n)
    return x


def tile(f, sec=.25, hard=1.0, seed=0, ring=1.0):
    """A knuckle on a glazed tile: bright, very short, on a wall that gives nothing back."""
    x = modes(sec, f, ((1, 1, .050 * ring), (2.76, .5 * hard, .028 * ring), (5.4, .3 * hard, .014 * ring), (8.9, .16 * hard, .008)), seed)
    c = noise(.006, seed + 9, 2500) * np.linspace(1, 0, int(.006 * SR))
    x[:len(c)] += c * .35 * hard
    return x


def bar(f, sec=.9, seed=0):
    """A wooden bar over a resonator: the voice of clears and of the music's chords."""
    return modes(sec, f, ((1, 1, .26), (3.93, .28, .07), (9.2, .10, .02)), seed) + .25 * modes(sec, f * 2, ((1, .5, .12),), seed + 1)


def grit(sec, seed, density, lo, hi, shape=None):
    """Sand: thousands of tiny knocks, each a grain with its own size."""
    r = np.random.default_rng(seed)
    n = int(sec * SR)
    p = density / SR * (np.ones(n) if shape is None else shape)
    x = (r.random(n) < p) * r.normal(0, 1, n) * r.random(n) ** 1.5
    x = filt(x, lo, hi) + .35 * filt(x, 700, 1500)
    return x / (np.abs(x).max() + 1e-9)


def mix(*layers):
    """(start seconds, gain, sound) laid over each other."""
    n = max(int(s * SR) + len(x) for s, _, x in layers)
    out = np.zeros(n)
    for s, g, x in layers:
        i = int(s * SR)
        out[i:i + len(x)] += g * x
    return out


def soft(x, k=1.5):
    return np.tanh(x * k) / np.tanh(k)


_ir = {}


def hall(x, wet=.25, sec=1.5, seed=3, wrap=False):
    """The pool hall: hard walls, so the echo is long and stays bright."""
    key = (sec, seed)
    if key not in _ir:
        t = T(sec)
        r = np.random.default_rng(seed)
        h = r.normal(0, 1, len(t)) * np.exp(-t * 6.9 / sec)
        low = filt(h, None, 2600)
        h = filt(h * np.exp(-t * 5) + low, 180)
        h[:int(.018 * SR)] = 0
        for d, g in ((.013, .8), (.021, -.6), (.034, .55), (.047, -.4), (.061, .35)):
            h[int(d * SR)] += g * 9
        _ir[key] = h / np.sqrt((h ** 2).sum())
    y = fftconvolve(x, _ir[key])
    if wrap:
        n = len(x)
        z = y[:n].copy()
        z[:len(y) - n] += y[n:]
        return x + wet * z
    return np.concatenate([x, np.zeros(len(y) - len(x))]) + wet * y


def thump(f0, f1, sec, k=.03, d=.09):
    return glide(sec, f0, f1, k) * env(sec, .001, d)


def steel(sec=.5, f=410, seed=0, ring=.12):
    """A bucket: thin steel, held by its handle, so it clanks and stops."""
    r = np.random.default_rng(seed)
    p = [(k * r.uniform(.98, 1.02), a, ring * b) for k, a, b in ((1, .7, 1), (1.58, .8, .9), (2.24, .7, .8), (2.92, .6, .7), (3.6, .5, .5), (4.7, .45, .4), (6.1, .3, .3), (7.7, .25, .2))]
    x = modes(sec, f, p, seed)
    c = noise(.008, seed + 3, 1500) * np.linspace(1, 0, int(.008 * SR))
    x[:len(c)] += c
    return x


# ---- the effects: name -> (loudness, in dB under the loudest, variants, loop)

def struck(sec, f, ratios, seed, ring=.05, hard=.5, spread=.004):
    """Something real, hit somewhere: where it is hit decides which of its modes speak, so no two hits are alike."""
    r = np.random.default_rng(seed)
    spot = r.uniform(.12, .42)
    p = [(k * r.uniform(1 - spread, 1 + spread), abs(np.sin(np.pi * spot * (n + 1))) / (1 + n * (1.1 - hard)), ring / (1 + .55 * n)) for n, k in enumerate(ratios)]
    x = modes(sec, f, p, seed)
    n = int((.0025 + .006 * (1 - hard)) * SR)
    c = noise(n / SR + .001, seed + 1, 250, 1500 + 7000 * hard)[:n] * np.hanning(n)
    x[:n] += c * (.25 + .5 * hard)
    return x


GLAZE, GLASS, WOOD, FOAM = (1, 2.76, 5.4, 8.9), (1, 1.52, 2.33, 3.61, 5.2), (1, 1.63, 2.41, 3.9), (1, 1.4, 1.9)


def crunch(sec, seed, n, body=1.0, first=.0):
    """Damp sand giving way: a few big lumps first, then smaller and rarer ones, each with a size of its own."""
    r = np.random.default_rng(seed)
    out = np.zeros(int(sec * SR) + 900)
    for u in r.random(n) ** 2.4:
        big = r.random() ** 3
        m = int(SR * (.0006 + .004 * big))
        g = r.normal(0, 1, m) * np.hanning(m)
        k = int((first + u * (sec - first) * .97) * SR)
        out[k:k + m] += g * (.25 + big) * (1 - .75 * u)
    x = filt(out[:int(sec * SR)], 500 / body, 7500)
    return x / (np.abs(x).max() + 1e-9) * np.minimum(1, (sec - T(sec)) / .03)


def sfx_move(i):                                          # a block of damp sand shoved one place along the glass
    f = (205, 222, 196, 214, 230)[i]
    return mix((0, .5, crunch(.045, 1000 + i, 26, .7)), (.006, .8, struck(.07, f, FOAM, 1010 + i, .013, .25, .03)), (.008, .16, struck(.05, 1150, GLASS, 1020 + i, .008, .4, .04)))


def sfx_turn(i):                                          # lifted, and set down on another side
    return mix((0, .45, crunch(.04, 1030 + i, 20, .7)), (.004, .5, struck(.06, 300 + 14 * i, FOAM, 1040 + i, .010, .3, .03)), (.034 + .003 * (i % 3), .8, struck(.09, 212 + 9 * i, FOAM, 1050 + i, .016, .3, .03)), (.036, .3, crunch(.06, 1060 + i, 22)))


def sfx_land(i):                                          # set down; then it gives way, and a little runs off
    d = (0, 9, -7, 15, 4)[i]
    return mix((0, .95, soft(thump(138 + d, 60 + d / 4, .2, .017, .05), 2)), (0, .4, struck(.1, 170 + d, FOAM, 1070 + i, .02, .2, .03)), (.0, .5, noise(.04, 1085 + i, 350, 1900) * env(.04, .0008, .010)), (.012, .85, crunch(.30, 1080 + i, 170)), (.16, .16, crunch(.36, 1090 + i, 34, .8)))


def sfx_slam(i):                                          # dropped from the top: the whole tank feels it
    return mix((0, .8, soft(thump(225 + 9 * i, 43, .36, .026, .11), 4)), (0, 1.0, noise(.07, 1100 + i, 260, 3000) * env(.07, .0005, .016)), (0, .6, struck(.14, 330 + 12 * i, FOAM, 1105 + i, .030, .4)), (.004, 1.25, crunch(.42, 1110 + i, 700, 1.1)), (.014, .20, struck(.3, 640 + 23 * i, GLASS, 1120 + i, .05, .5)), (.05, .09, struck(.2, 655 + 23 * i, GLASS, 1130 + i, .03, .4)), (.22, .15, crunch(.5, 1140 + i, 44, .8)))


def sfx_hold(i):                                          # off one shelf, onto the other
    return mix((0, .4, crunch(.06, 1150 + i, 26, .7)), (.055, .9, struck(.16, 262 + 12 * i, WOOD, 1160 + i, .026, .35)), (.064, .3, crunch(.12, 1170 + i, 30)), (.088, .3, struck(.12, 280 + 12 * i, WOOD, 1180 + i, .018, .3)))


def harmonic(f, sec, seed):                               # a guitar string touched, not pressed: clear as a glass, with a finger behind it
    return string(f / 2, sec, seed, pos=.25, dull=.05, only=2) + .25 * string(f, sec, seed + 1, pos=.2, dull=.1)


def sfx_clear(i):                                         # wall to wall: it takes hold on the left, runs across, and the floor lets go. The game raises the pitch with the chain
    s = .95
    run = np.clip(T(.2) / .2, 0, 1) ** 2.2
    down = np.where(T(s) < .03, T(s) / .03, np.exp(-(T(s) - .03) / .22))
    fall = filt(noise(s, 1190 + i, 300, 7000) * down, None, 5200) * drift(s, 1193 + i, 24, .5)
    band = [(.185 + .013 * k + .003 * ((k * 7 + i) % 3), g, string(hz(n), 1.3, 1200 + 9 * i + k, pos=.17, dull=.06)) for k, (n, g) in enumerate((('D4', .42), ('A4', .42), ('D5', .46), ('F#5', .34)))]
    return hall(mix((0, .30, grit(.2, 1196 + i, 24000, 1500, 8000, run)), (0, .20, struck(.25, D4 * 4, GLASS, 1198 + i, .05, .6)), (.185, .34, struck(.5, D4 * 6, GLASS, 1202 + i, .12, .65)),
                    (.185, .85, soft(thump(172, 50, .34, .03, .11), 2.2)), (.19, .55, fall), (.19, .45, crunch(.5, 1205 + i, 330)), *band), .13)[:int(1.6 * SR)]


def sfx_pour(i):                                          # a loop: sand running through the grate, as loud as there is sand falling
    x = grit(2.8, 70, 30000, 900, 8500) * drift(2.8, 72, 7, .35) + .45 * noise(2.8, 71, 1500, 6500) * drift(2.8, 73, 3, .4)
    return around(x + .2 * filt(crunch(2.8, 74, 900, 1.3), None, 2600))


def slide(n0, n1, sec, seed, bend=.12):                   # an upright bass, its finger dragged down the string
    f = hz(n1) * (hz(n0) / hz(n1)) ** np.exp(-np.maximum(T(sec) - .09, 0) / bend)
    ph = 2 * np.pi * np.cumsum(f) / SR
    x = sum(np.sin(k * ph) * a * np.exp(-T(sec) * (1.5 + k * .8)) for k, a in ((1, 1), (2, .75), (3, .42), (4, .22), (5, .12)))
    return x * np.minimum(1, T(sec) / .004) * np.minimum(1, (sec - T(sec)) / .05) + mix((0, .3, noise(.02, seed, 200, 1800) * env(.02, .0005, .005)), (sec - .01, 0, np.zeros(int(.01 * SR))))[:len(x)]


def sfx_deeper(i):                                        # the lift goes down one: a catch lets go, the bass slides with it, and it bottoms out in water
    return hall(mix((0, .5, steel(.3, 260, 5, .05)), (.02, .55, struck(.3, 176, WOOD, 1220, .05, .4)), (.06, .85, slide('A3', 'D2', 1.5, 1221)), (.10, .22, rubber(.42, 1222, 240, 150)), (.56, .8, soft(thump(118, 46, .5, .04, .15), 2)),
                    (.58, .5, bubble(240, .16, .9)), (.72, .35, bubble(330, .12, .9)), (.83, .2, bubble(420, .10, .9)), (.60, .35, bubbles(.9, 1223, 60, 500, 1900, lambda u: 1 - u)), (.60, .26, string(hz('D4'), 1.3, 1224)), (.625, .26, string(hz('A4'), 1.3, 1225))), .2)[:int(2.2 * SR)]


def sfx_near(i):                                          # the sand is close to the top: a drip in an empty room
    return hall(mix((0, .8, bubble(1040, .055, .8)), (0, .12, noise(.012, 1230, 2500, 8000) * env(.012, .0003, .003)), (.105, .3, bubble(1420, .04, .9))), .26)[:int(1.0 * SR)]


def sfx_over(i):                                          # the pump runs down, a flap at a time, and the flute runs out of breath with it
    s = 1.9
    speed = np.exp(-T(s) / .62)
    ph = np.cumsum(21 * speed + 1.2) / SR
    flap = np.maximum(0, np.sin(2 * np.pi * ph)) ** 7
    motor = filt(soft(np.sin(2 * np.pi * np.cumsum(168 * speed + 18) / SR) + .5 * np.sin(4.02 * np.pi * np.cumsum(168 * speed + 18) / SR), 2.5), 50, 1500) * np.exp(-T(s) / .8)
    sigh = flute([(0, hz('F#4')), (.30, hz('E4')), (.62, hz('D4'))], 1.45, 1240, fail=.8)
    return hall(mix((0, .4, motor), (0, .5, filt(noise(s, 1241, 200, 2600), 150) * flap * np.exp(-T(s) / 1.1)), (.22, .42, sigh), (0, .4, crunch(1.3, 1242, 420)), (1.62, .5, struck(.3, 150, WOOD, 1243, .05, .3)), (1.62, .3, steel(.3, 240, 1244, .05))), .18)[:int(2.7 * SR)]


def horn(x, seed):                                        # out of a grey loudspeaker high on the wall
    y = filt(soft(filt(x, 420, 3400, 3), 3.2), 480, 3600, 3)
    return y + .02 * noise(len(x) / SR, seed, 600, 3000)[:len(x)]


def beep(f, sec):                                         # the electric starter at a swimming meet
    t = T(sec)
    x = np.sign(np.sin(2 * np.pi * f * t)) * .5 + np.sin(2 * np.pi * f * t)
    return horn(x * np.minimum(1, np.minimum(t / .003, (sec - t) / .012)), int(f))


def sfx_count(i):                                         # three, two, one: the three drips the theme starts with
    return hall(mix((0, .55, bubble(880, .11, .12)), (.002, .42, string(hz('A4'), .34, 1245, pos=.13)), (0, .34, flute([(0, hz('A4'))], .16, 1246)), (0, .30, struck(.10, 420, WOOD, 1247, .016, .5))), .17)[:int(.9 * SR)]


def sfx_go(i):                                            # and the leap it makes after them, with everybody in it
    return hall(mix((0, .40, string(hz('A5'), .5, 1250, pos=.13)), (0, .44, flute([(0, hz('A5'))], .50, 1251)), *strum(('D3', 'A3', 'D4', 'F#4', 'D5'), 1.1, 1252, .010, .32), (.004, .65, upright(hz('D2'), .8, 1258)),
                    (0, .5, clap(1259, 5)), (0, .5, board(1260, 1.2))), .18)[:int(1.5 * SR)]


def sfx_whistle(i):                                       # the attendant's whistle: a pea rattling in a small chamber, blown twice by somebody
    s = .66
    t = T(s)
    blow = np.interp(t, (0, .02, .13, .17, .23, .26, .52, s), (0, 1, .85, 0, 0, 1, .9, 0))
    rate = 31 + 9 * blow + 2 * (drift(s, 1260, 9, .8) - 1)
    pea = .5 + .5 * np.tanh(3 * np.sin(2 * np.pi * np.cumsum(rate) / SR))
    f = 2780 + 150 * blow + 95 * pea
    x = np.sin(2 * np.pi * np.cumsum(f) / SR) + .3 * np.sin(2 * np.pi * np.cumsum(f * 1.023) / SR) + .5 * noise(s, 1261, 2300, 4200)
    return hall(x * blow * (.45 + .55 * pea) * .5, .2)[:int(1.5 * SR)]


def sfx_bucket(i):                                        # yours goes over to the other side: the handle first, then the weight in it
    return mix((0, .4, steel(.3, 520, 11, .05)), (.05, .45, steel(.5, 405, 12, .10)), (.03, .22, rubber(.13, 1270, 620, 480, (1100, 2100, 3300))), (.06, .5, crunch(.4, 1271, 260)), (.07, .35, struck(.2, 190, WOOD, 1272, .04, .3)))


def sfx_warn(i):                                          # one hangs over you: its handle creaks, twice
    return mix((0, .5, rubber(.19, 1280, 88, 122, (520, 1180, 2400))), (.25, .45, rubber(.16, 1281, 112, 80, (520, 1180, 2400))), (.02, .3, steel(.45, 350, 14, .09)), (.27, .2, steel(.4, 343, 15, .08)))


def sfx_splat(i):                                         # wet sand arrives
    return mix((0, 1, soft(thump(165, 48, .36, .028, .1), 3)), (0, 1.1, noise(.24, 100, 300, 1900) * env(.24, .004, .05)), (.01, .9, crunch(.4, 1290, 420, 1.5)), (.03, .4, bubbles(.35, 1291, 130, 250, 1100, lambda u: (1 - u) ** 2)), (.16, .2, crunch(.4, 1292, 50, 1.2)))


def sfx_dry(i):
    return crunch(.32, 1300 + i, 46 + 9 * i, .6)


def sfx_block(i):                                         # a clear empties a bucket before it tips
    return hall(mix((0, .6, steel(.6, 560, 16, .15)), (.03, .5, crunch(.45, 1310, 300)), (.06, .3, string(hz('A4'), .8, 1311)), (.075, .3, string(hz('D5'), .8, 1312))), .13)[:int(1.1 * SR)]


def sfx_step(i):                                          # a wet knuckle along the tiles; no two of them are bedded alike
    return mix((0, 1, struck(.15, D4 * 2 * (1, 9 / 8, 5 / 4, 3 / 2, 5 / 3)[i], GLAZE, 1320 + i, .045, .45)), (0, .35, struck(.07, 240, FOAM, 1330 + i, .010, .2, .05)))


def sfx_yes(i):                                           # the catch of a locker, and two strings of the guitar left behind it
    return mix((0, .5, struck(.08, 820, WOOD, 1340, .012, .8)), (.045, .7, struck(.14, 410, WOOD, 1341, .022, .6)), (.05, .34, string(hz('D5'), .55, 1342, pos=.14)), (.064, .34, string(hz('A5'), .5, 1343, pos=.14)))


def sfx_back(i):
    return mix((0, .7, struck(.14, 350, WOOD, 1350, .022, .5)), (.05, .4, struck(.10, 300, WOOD, 1351, .016, .4)), (.012, .36, string(hz('A4'), .22, 1352, pos=.14)))


def sfx_no(i):                                            # somebody tries a locker, and it is locked: the door gives a little, twice, and hangs on its bolt
    def tug(k, g):
        return mix((0, .75 * g, struck(.16, 148 - 9 * k, (1, 1.47, 2.31, 3.4), 1360 + k, .034, .45)), (.004, .42 * g, steel(.12, 735 - 40 * k, 1363 + k, .018)), (.026, .30 * g, steel(.10, 610 - 30 * k, 1366 + k, .014)), (0, .5 * g, thump(128, 82, .10, .02, .03)))
    return mix((0, 1, tug(0, 1)), (.118, 1, tug(1, .82)))


def sfx_flick(i):                                         # a fingernail
    return mix((0, .8, struck(.05, 1720, WOOD, 1370, .006, 1)), (.013, .5, struck(.09, 950, WOOD, 1371, .012, .7)))


def sfx_knock(i):                                         # the sign: hollow plastic
    return hall(struck(.4, (210, 236, 262)[i], (1, 1.9, 2.7, 4.4), 1380 + i, .065, .35), .2)[:int(1.0 * SR)]


def sfx_leap(i):                                          # title to menu: two feet push off the block, and for the second it is in the air the water comes up after it
    s = .92
    u = T(s) / s
    swell = np.sin(np.pi * u ** .8) ** 1.6
    water = noise(s, 1407, 260, 5200)
    rise = filt(water, 200, 900) * (1 - u) + filt(water, 500, 3600) * u               # it opens up as it rises
    up = [(.05 + .115 * k, .26 + .03 * k, harmonic(hz(n), .75, 1408 + k)) for k, n in enumerate(('D5', 'A5', 'D6'))]
    return hall(mix((0, .55, soft(thump(172, 88, .14, .02, .04), 1.8)), (0, .5, struck(.09, 262, FOAM, 1411, .014, .3)), (.022, .35, struck(.09, 288, FOAM, 1412, .014, .3)),
                    (.02, .55, rise * swell), (.12, .42, bubbles(.75, 1413, 70, 300, 1300, lambda v: np.sin(np.pi * v))), *up), .13)[:int(1.3 * SR)]


def sfx_dive(i):                                          # into a game: the view moves in, and a whole wall of sand comes down over it
    s = 2.0
    t = T(s)
    fall = np.interp(t, (0, .25, .60, .85, 1.15, s), (0, .05, .40, 1, .62, 0)) ** 1.3
    sand = grit(s, 1405, 42000, 600, 7000) * drift(s, 1406, 7, .35)
    deep = noise(s, 1401, 70, 420) * drift(s, 1402, 5, .3)
    return hall(mix((0, .85, sand * fall), (0, .50, deep * fall), (.52, .45, crunch(.9, 1403, 420, 1.5) * np.minimum(1, T(.9) / .25)), (.80, .70, soft(thump(104, 38, .55, .06, .16), 2)), (.02, .10, noise(.6, 1404, 200, 1300) * np.sin(np.pi * T(.6) / .6) ** 2)), .10)[:int(2.2 * SR)]


def sfx_hop(i):                                           # two small shoes on a starting block
    return mix((0, .7, struck(.08, 260 + 20 * i, FOAM, 1400 + i, .012, .3)), (.022, .5, struck(.08, 285 + 20 * i, FOAM, 1410 + i, .012, .3)), (0, .12, rubber(.05, 1420 + i, 420, 640)))


def strum(notes, sec, seed, gap=.017, g=.4, at=0.0):
    r = np.random.default_rng(seed)
    return [(at + k * gap * r.uniform(.8, 1.25), g * r.uniform(.85, 1.1), string(hz(n), sec, seed + k, pos=.16)) for k, n in enumerate(notes)]


def sfx_join(i):                                          # somebody comes in: the guitar looks up
    return hall(mix(*strum(('A3', 'D4', 'F#4', 'A4', 'D5'), 1.1, 1430, .030), (0, .3, struck(.12, 300, WOOD, 1431, .02, .4))), .16)[:int(1.4 * SR)]


def tag(late, seed):
    """The tune in one breath, by all four of them at once: three drips, the leap, and the pipes knock back."""
    r = np.random.default_rng(seed)
    b = late / 2.04
    when = (0, b, b * 1.5, late)
    x = [(max(0, t + r.normal(0, .004)), .30, string(hz(n), .22, seed + k, pos=.13)) for k, (t, n) in enumerate(zip(when, ('A4', 'A4', 'A4', 'A5')))]
    x += [(t, .42, bubble(880, .10, .10)) for t in when[:3]] + [(t, .42, flute([(0, hz('A4'))], .17, seed + 8 + k)) for k, t in enumerate(when[:3])]
    x += [(late, .50, flute([(0, hz('A5'))], .62, seed + 9)), (0, .5, upright(hz('A2'), .22, seed + 10)), (b * 1.5, .5, upright(hz('A2'), .22, seed + 11))]
    x += strum(('D3', 'A3', 'D4', 'F#4', 'B4', 'D5'), 1.7, seed + 20, .012, .34, late) + [(late + .006, .7, upright(hz('D2'), 1.1, seed + 30)), (late, .5, clap(seed + 31, 6)), (late, .6, board(seed + 32, 1.2))]
    return x + [(late + .52 + .24 * k, .55, mix((0, .8, struck(.2, f, WOOD, seed + 40 + k, .03, .5)), (0, .3, pipe(f * 1.8, .35, seed + 50 + k, .06)))) for k, f in enumerate((400, 340))]


def sfx_bare(i):                                          # the tank is empty and there is daylight in it: a wide chord let ring, one long breath over it
    up = strum(('D3', 'A3', 'D4', 'F#4', 'A4', 'E5'), 2.6, 1470, .105, .36, .10)
    return hall(mix(*up, (.10, .5, upright(hz('D2'), 1.6, 1480)), (.86, .42, flute([(0, hz('A4')), (.42, hz('D5')), (.80, hz('F#5'))], 1.75, 1481)), (.62, .25, bubble(880, .10, .10))), .34)[:int(3.6 * SR)]


def sfx_win(i):
    return hall(mix(*tag(.82, 1440)), .2)[:int(3.0 * SR)]


def sfx_lose(i):                                          # the same three drips, but there is no leap: it only runs out
    drips = [(t, .5, bubble(880, .10, .10)) for t in (0, .42, .63)] + [(t, .4, flute([(0, hz('A4'))], .17, 1450 + k)) for k, t in enumerate((0, .42, .63))]
    x = flute([(0, hz('E5')), (.22, hz('D#5')), (.44, hz('D5')), (.70, hz('C#5'))], 1.35, 1455, fail=.5)
    return hall(mix(*drips, (.86, .5, x), (1.56, .5, upright(hz('A1'), .8, 1456)), (2.12, .35, struck(.3, 340, WOOD, 1457, .03, .4))), .2)[:int(2.8 * SR)]


def sfx_best(i):                                          # a record: the end of the tune, and whoever is in the pool claps
    r = np.random.default_rng(1460)
    hands = []
    for who in range(9):                                  # nine people, each at a speed of their own, who stop when they feel like it
        t, step, stop = 1.05 + r.uniform(0, .25), r.uniform(.15, .22), r.uniform(1.9, 2.7)
        while t < stop:
            hands.append((t, r.uniform(.10, .22) * (1 if t < stop - .4 else .6), clap(1470 + who * 40 + int(t * 20), 1)))
            t += step * r.uniform(.93, 1.08)
    return hall(mix(*tag(.82, 1461), *hands), .22)[:int(3.3 * SR)]


def sfx_toy(i):                                           # a dive toy is loose: it shoots up in its own air and breaks the surface, and a string answers
    return hall(mix((0, .42, bubbles(.20, 1480, 170, 320, 1500, lambda u: u ** .8)), (0, .40, glide(.17, 210, 620, .11) * np.sin(np.pi * T(.17) / .17) ** 1.4), (.16, .75, bubble(392, .12, 1.3)), (.165, .30, noise(.08, 1481, 900, 6000) * env(.08, .002, .018)),
                    (.17, .50, harmonic(hz('A5'), .7, 1482)), (.235, .42, harmonic(hz('D6'), .8, 1483))), .16)[:int(1.15 * SR)]


def sfx_bob(i):                                           # one drops in with a piece: hollow, light, and wet
    return hall(mix((0, .8, struck(.14, 372, (1, 1.83, 2.9, 4.6), 1484, .026, .35)), (.012, .45, bubble(520, .07, .9)), (.085, .35, struck(.10, 396, (1, 1.83, 2.9), 1485, .018, .3)), (.092, .2, bubble(690, .05, .9))), .12)[:int(.6 * SR)]


def sfx_plug(i):                                          # its chain runs out and pulls tight (0.6 s, as long as the plug shows what it will take), it lets go, and the tank goes down the hole
    r = np.random.default_rng(1600)
    links, at = [], 0.0
    for k in range(15):                                    # link after link over the edge, then the last ones slowly, higher and higher
        at = .40 * (k / 14) ** .8 if k < 12 else at + .055
        links.append((at + r.uniform(0, .004), (.16 + .016 * k) * r.uniform(.8, 1.1), steel(.10, 1180 + 46 * k + r.uniform(-60, 60), 1601 + k, .014 + .001 * k)))
    tight = rubber(.20, 1620, 70, 150, (330, 900, 1900)) * np.linspace(.2, 1, int(.20 * SR))
    s = .92                                                # the whirl: it turns faster as there is less of it, and narrower
    t = T(s)
    u = t / s
    spin = 2 * np.pi * np.cumsum(6.5 + 15 * u ** 1.7) / SR
    whirl = np.sin(2 * np.pi * np.cumsum(128 + 205 * u ** 2.2 + 16 * np.sin(spin)) / SR) * (.55 + .45 * np.sin(spin)) * (.35 + .65 * u) + .4 * tube(noise(s, 1621, 160, 1900) * (.4 + .6 * np.maximum(0, np.sin(spin))), 150, .72)
    whirl *= np.minimum(1, t / .05) * np.minimum(1, (s - t) / .06)
    glugs = [(.66 + .112 * k * (1 - .03 * k), .62 * (1 - .05 * k), bubble(206 * 1.07 ** k, .13, .9)) for k in range(7)]
    last = tube(bubbles(.30, 1622, 240, 420, 2300, lambda v: np.sin(np.pi * v) ** .6), 610, .62) * np.linspace(1, .5, int(.30 * SR))
    return hall(mix(*links, (.39, .30, tight), (.60, 1.0, soft(thump(118, 46, .34, .03, .09), 3)), (.598, .85, glide(.15, 150, 430, .035) * env(.15, .001, .030)), (.60, .35, noise(.03, 1623, 700, 6000) * env(.03, .0004, .006)),
                    (.63, .50, whirl), *glugs, (.64, .30, crunch(.9, 1624, 380)), (1.42, .42, last / np.abs(last).max()), (1.69, .5, bubble(330, .10, 1.4))), .15)[:int(2.3 * SR)]


def sfx_net(i):                                           # it slaps onto the water and waits, is drawn from wall to wall (0.6 s to 1.27 s), and comes up heavy and running
    s = .74
    t = T(s)
    mesh = noise(s, 1631, 700, 5200) * (.5 + .5 * np.sin(2 * np.pi * np.cumsum(20 + 26 * t / s) / SR) ** 2) * np.sin(np.pi * np.clip(t / s, 0, 1)) ** .7 * np.linspace(.5, 1, len(t))
    pull = tube(noise(s, 1632, 120, 1200) * np.sin(np.pi * np.clip(t / s, 0, 1)), 172, .7)
    fall = [(1.44 + .5 * k ** .8 / 5, .34 * .84 ** k, bubble(620 + 170 * ((k * 5) % 4), .05, .8)) for k in range(9)]
    return hall(mix((0, .5, noise(.10, 1630, 500, 5000) * env(.10, .002, .020)), (0, .45, thump(170, 90, .12, .02, .035)), (.03, .30, bubbles(.35, 1633, 60, 500, 1700, lambda u: 1 - u)), (.58, .50, mesh), (.58, .45, pull / np.abs(pull).max()),
                    (1.26, .75, soft(thump(140, 66, .24, .03, .06), 2)), (1.265, .55, crunch(.22, 1634, 130)), (1.27, .30, rubber(.12, 1635, 210, 330, (520, 1200, 2300))), *fall), .15)[:int(2.4 * SR)]


def sfx_bead(i):                                          # what the net catches, a stretch at a time: a wooden bar with a wet grain in it. The game goes up the scale with it
    return hall(mix((0, .80, bar(hz('D5'), .5, 1640 + i)), (0, .30, bubble(hz('D6'), .045, .3)), (0, .22, crunch(.05, 1645 + i, 22, .7))), .13)[:int(.75 * SR)]


def sfx_dye(i):                                           # a splash of colour goes over to the next three pieces: a drop on each, and each spreads out in its water
    when = (POUR_AT, POUR_AT + POUR_STEP, POUR_AT + 2 * POUR_STEP)
    x = [(0, .45, bubbles(.30, 1650, 90, 420, 1500, lambda u: 1 - u)), (.05, .28, glide(when[0] - .05, 330, 760, .16) * np.sin(np.pi * T(when[0] - .05) / (when[0] - .05)) ** 2)]
    for k, (at, n) in enumerate(zip(when, ('D5', 'F#5', 'A5'))):
        s = .62
        fizz = bubbles(s, 1651 + k, 190, 2300, 6400, lambda u: (1 - u) ** 1.8)
        x += [(at, .62, bubble(hz(n), .13, .18)), (at, .44, harmonic(hz(n), .8, 1655 + k)), (at + .015, .17, fizz), (at, .30, thump(170 + 22 * k, 92, .10, .02, .03))]
    return hall(mix(*x), .20)[:int(2.2 * SR)]


# ---- the bosses. Each is made from what really makes the noise: air in a ringed hose, bubbles, struck pipe, rubber on glass

def bubble(f, sec=None, rise=.35):
    """One bubble: it rings at a pitch set by its size, and climbs a little as it reaches the surface."""
    sec = sec or min(.16, 26 / f)
    t = T(sec)
    return np.sin(2 * np.pi * np.cumsum(f * (1 + rise * t / sec)) / SR) * np.exp(-t / (sec * .28)) * np.minimum(1, t / .0012) * np.minimum(1, (sec - t) / .002)


def bubbles(sec, seed, rate, lo, hi, shape=None):
    r = np.random.default_rng(seed)
    out = np.zeros(int(sec * SR) + SR // 4)
    for s in r.random(int(rate * sec)) * sec:
        k = 1 if shape is None else shape(s / sec)
        if r.random() > k:
            continue
        b = bubble(lo * (hi / lo) ** r.random(), rise=.15 + .5 * r.random()) * r.random() ** 1.3 * k
        i = int(s * SR)
        out[i:i + len(b)] += b
    out = out[:int(sec * SR)]
    return out / (np.abs(out).max() + 1e-9)


def tube(x, f, fb=.80):
    """Heard through a pipe whose air rings at f."""
    d, n = SR / f, int(np.log(.01) / np.log(fb)) + 1
    h = np.zeros(int(d * n) + 2)
    for k in range(n):
        h[int(d * k)] += fb ** k
    return filt(fftconvolve(x, h)[:len(x)], 40, 5200)


def around(x, sec=.4):
    """Closes a loop: the end is laid over the start."""
    n = int(sec * SR)
    k = np.linspace(0, 1, n)
    y = x[:-n].copy()
    y[:n] = x[:n] * np.sqrt(k) + x[-n:] * np.sqrt(1 - k)
    return y


def drift(sec, seed, f, deep):
    """A slow, uneven change of strength."""
    x = filt(np.random.default_rng(seed).normal(0, 1, int(sec * SR)), None, f, 3)
    return np.clip(1 + deep * x / (np.abs(x).max() + 1e-9), 0, 2)


def pipe(f, sec=.9, seed=0, ring=.34):
    """A length of steel pipe hit with something hard: its bending modes, slightly doubled, and a dull knock from the wall it is on."""
    p = [(k * w, a * g, ring * d) for k, a, d in ((1, 1, 1), (2.756, .75, .62), (5.404, .5, .36), (8.933, .28, .2), (13.34, .15, .1)) for w, g in ((1, .7), (1.006, .5))]
    x = modes(sec, f, p, seed)
    c = noise(.007, seed + 3, 1800) * np.linspace(1, 0, int(.007 * SR)) ** 2
    x[:len(c)] += .9 * c
    return mix((0, .8, x), (0, .7, thump(f * .55, f * .3, .16, .02, .04)))


def rubber(sec, seed, f0, f1, body=(620, 1450, 2700)):
    """Wet rubber dragged over glass: it sticks and slips, a few hundred times a second, never evenly."""
    n = int(sec * SR)
    f = np.linspace(f0, f1, n) * drift(sec, seed, 14, .22)
    saw = 2 * ((np.cumsum(f) / SR) % 1) - 1
    x = sum(filt(saw, b * .86, b * 1.16, 3) * g for b, g in zip(body, (1, .8, .45)))
    return x / (np.abs(x).max() + 1e-9) * drift(sec, seed + 1, 22, .7) * np.minimum(1, np.minimum(T(sec) / .02, (sec - T(sec)) / .05))


def shut(x, sec, a=.01, d=.2):
    return x * env(sec, a, d)


def sfx_gulp(i):                                          # a lump of sand goes into the hose
    s = .42
    return mix((0, .9, bubble((150, 128)[i], .20, 1.1)), (.07, .7, bubble((215, 190)[i], .15, .9)), (0, .5, tube(shut(noise(s, 200 + i, 200, 2600), s, .03, .07), 118 + 9 * i)), (.02, .35, grit(s, 202 + i, 14000, 900, 5200, np.exp(-T(s) / .09))))


def sfx_hack(i):                                          # it chokes: a cough of air in the hose, and wet sand spat out
    s = .6
    k = np.where(T(s) < .05, T(s) / .05, np.exp(-(T(s) - .05) / .07))
    return hall(mix((0, 1, soft(tube(noise(s, 210 + i, 120, 2400) * k, 92 + 11 * i, .84), 2.2)), (.035, .8, soft(thump(190, 62, .22, .02, .06), 2)), (.05, .6, grit(s - .05, 212 + i, 24000, 800, 6500, np.exp(-T(s - .05) / .1))), (.05, .4, bubbles(.35, 214 + i, 90, 300, 1500, lambda u: 1 - u))), .12)[:int(1.0 * SR)]


def sfx_pop(i):                                           # a sucker comes off the glass
    f = (420, 500, 575)[i]
    return mix((0, .45, rubber(.055, 220 + i, 380, 620)), (.05, 1, glide(.10, f, f * 2.5, .022) * env(.10, .0008, .020)), (.05, .6, noise(.02, 223 + i, 900, 7000) * env(.02, .0003, .004)), (.052, .35, tile(D4 * 5, .06, .5, i, .5)))


def sfx_clank(i):                                         # the plumbing takes a knock
    return hall(pipe((236, 281, 262)[i], .9, 230 + i), .22)[:int(1.4 * SR)]


def sfx_burst(i):                                         # a joint gives: it cracks, and the water is out
    s = 1.35
    jet = noise(s, 240, 700, 9000) * np.clip(T(s) / .012, 0, 1) * np.exp(-T(s) / .42) * drift(s, 241, 30, .35)
    return hall(mix((0, .9, pipe(392, .8, 242, .22)), (0, .8, soft(thump(260, 60, .25, .02, .07), 2.4)), (.012, .75, jet), (.06, .4, bubbles(1.1, 243, 260, 900, 4200, lambda u: (1 - u) ** 1.5))), .2)[:int(1.9 * SR)]


def sfx_strain(i):                                        # a metal neck with too much behind it
    s = .62
    f = (92, 78)[i]
    groan = soft(rubber(s, 250 + i, f, f * 1.5, (310, 780, 1650)), 1.6)
    return hall(mix((0, .8, groan), (.02, .35, tube(noise(s, 252 + i, 300, 1800) * np.linspace(.1, 1, int(s * SR)) ** 2 * np.minimum(1, (s - T(s)) / .04), 260)), (.34, .25, pipe(330, .5, 254 + i, .12))), .16)[:int(1.0 * SR)]


def sfx_press(i):                                         # a big button on a spring
    return mix((0, .8, soft(thump(170, 78, .14, .02, .035), 2)), (0, .5, noise(.012, 260, 1200, 6000) * env(.012, .0003, .003)), (.045, .5, modes(.16, 640, ((1, 1, .02), (2.3, .5, .012), (4.1, .3, .008)), 261)), (.05, .12, modes(.35, 1380, ((1, 1, .09), (1.51, .6, .06)), 262)))


def sfx_squirt(i):                                        # a tap opens: air first, then water
    s = .62
    k = np.minimum(1, T(s) / .09) * np.exp(-np.maximum(0, T(s) - .16) / .14)
    return mix((0, .5, tube(noise(s, 270 + i, 400, 3000) * env(s, .01, .05), 310 + 30 * i)), (.02, .8, noise(s - .02, 272 + i, 1300, 10000) * k[:int(s * SR) - int(.02 * SR)] * drift(s, 274 + i, 40, .4)[:int(s * SR) - int(.02 * SR)]), (.10, .4, bubbles(.45, 276 + i, 160, 1100, 4200, lambda u: 1 - u)))


def sfx_latch(i):                                         # a steel flap falls shut, and its padlock swings against it
    return hall(mix((0, .8, steel(.34, 330, 280, .06)), (0, .6, thump(190, 90, .14, .02, .035)), (.085, .35, steel(.2, 980, 281, .035)), (.15, .22, steel(.2, 1040, 282, .03)), (.20, .12, steel(.2, 1010, 283, .03))), .12)[:int(.8 * SR)]


def sfx_slurp(i):                                         # the last of a drink through a straw
    s = .62
    return mix((0, .8, tube(bubbles(s, 290 + i, 230, 380, 1700, lambda u: np.sin(np.pi * u) ** .6), 520 + 60 * i, .6)), (0, .4, tube(noise(s, 292 + i, 900, 5200) * np.sin(np.pi * T(s) / s) ** 1.5 * drift(s, 294 + i, 26, .9), 640, .7)))


def sfx_drip(i):                                          # a tube lets go, and one drop falls
    f = (980, 1180, 1420)[i]
    return hall(mix((0, .3, noise(.02, 300 + i, 2000, 8000) * env(.02, .0004, .004)), (.02, .8, bubble(f, .05, .8)), (.075, .35, bubble(f * 1.35, .04, .9))), .24)[:int(.7 * SR)]


def sfx_pump(i):                                          # one stroke of a foot pump
    s = .46
    t = T(s)
    k = np.where(t < .20, np.sin(np.pi * np.clip(t / .20, 0, 1)) ** .7, .45 * np.exp(-(t - .20) / .06))
    return mix((0, .8, tube(noise(s, 310 + i, 250, 3800) * k, 150 + 14 * i, .7)), (0, .5, thump(130, 80, .16, .03, .04)), (.20, .45, modes(.10, 760, ((1, 1, .012), (2.6, .5, .008)), 312 + i)), (.06, .3, rubber(.2, 314 + i, 190, 300)))


def sfx_slap(i):                                          # a wet rubber skin falls against the glass
    return hall(mix((0, 1, soft(thump(210, 58, .3, .018, .07), 2.6)), (0, .8, noise(.09, 320, 350, 5200) * env(.09, .0004, .016)), (.03, .6, soft(thump(150, 70, .2, .02, .05), 2)), (.035, .4, noise(.1, 321, 500, 4000) * env(.1, .001, .02)), (.09, .3, rubber(.16, 322, 330, 210)), (.05, .3, bubbles(.3, 323, 120, 700, 2600, lambda u: 1 - u))), .14)[:int(.9 * SR)]


def sfx_clap(i):                                          # one pair of hands, a little cupped, in a tiled hall
    return hall(mix((0, 1, clap(2210 + i * 7, 1)), (0, .35, soft(thump((330, 305, 350, 318)[i], 190, .07, .004, .018), 1.4))), .10)[:int(.45 * SR)]


def sfx_squeak(i):                                        # rubber dragged along the wall
    return hall(rubber((.42, .34)[i], 330 + i, (260, 390)[i], (430, 240)[i]), .12)[:int(.8 * SR)]


def sfx_rattle(i):                                        # floats knocking together along their rope
    r = np.random.default_rng(340 + i)
    at = np.cumsum(r.uniform(.022, .060, 11)) * (1 - .3 * i)
    return hall(mix(*[(a, .75 * r.uniform(.4, 1) * (1 - k * .06), modes(.12, r.uniform(520, 820), ((1, 1, .018), (1.72, .6, .012), (3.1, .4, .007), (5.3, .2, .004)), 341 + k)) for k, a in enumerate(at)]), .12)[:int(.9 * SR)]


def sfx_creak(i):                                         # a rope wound tighter than it likes: its strands slip one after the other, ever closer together and higher
    r = np.random.default_rng(1500)
    at, k = [.0], 0
    while at[-1] < 1.5:
        at.append(at[-1] + (.115 - .055 * at[-1]) * r.uniform(.6, 1.35))
    return hall(mix(*[(a, (.25 + .4 * a) * r.uniform(.6, 1), struck(.10, 240 + 190 * a + r.uniform(-14, 14), WOOD, 1501 + n, .018, .75)) for n, a in enumerate(at)],
                    (.1, .35, rubber(1.5, 1540, 58, 118, (340, 810, 1500)) * np.linspace(.15, 1, int(1.5 * SR)))), .14)[:int(2.0 * SR)]


def sfx_bore(i):                                          # half a turn of something blunt in damp sand
    s = .46
    t = T(s)
    return mix((0, .9, grit(s, 1550 + i, 42000, 380, 5200, np.sin(np.pi * t / s) ** .8)), (0, .5, noise(s, 1552 + i, 90, 420) * np.sin(np.pi * t / s) ** 1.2), (.05, .22, rubber(.34, 1554 + i, 74, 96, (300, 700, 1300))))


def sfx_box(i):                                           # a heavy lid comes down on a full box
    return hall(mix((0, .7, soft(thump(190, 62, .34, .02, .08), 4)), (0, 1.1, modes(.3, 285, ((1, 1, .06), (1.63, .8, .045), (2.41, .6, .03), (3.9, .4, .018), (6.2, .2, .01)), 350)), (0, .5, noise(.03, 351, 500, 5000) * env(.03, .0003, .006)), (.012, .35, noise(.2, 352, 120, 900) * env(.2, .004, .05)), (.075, .6, modes(.2, 310, ((1, 1, .04), (1.63, .7, .03), (2.9, .4, .015)), 353))), .16)[:int(1.0 * SR)]


def sfx_toss(i):                                          # a rope of floats comes past, turning: each end of it cuts the air, and the floats whistle a little
    s = .52
    t = T(s)
    near = np.exp(-((t - .20) / .13) ** 2)
    f = 1.09 - .17 / (1 + np.exp(-(t - .20) / .035))       # it is lower once it has gone by
    turn = 2 * np.pi * np.cumsum(13.5 * f) / SR
    cut = np.maximum(0, np.sin(turn)) ** 3 + .7 * np.maximum(0, np.sin(turn + np.pi)) ** 3
    whistle = np.sin(2 * np.pi * np.cumsum(505 * f * (1 + .05 * cut)) / SR) + .5 * np.sin(2 * np.pi * np.cumsum(742 * f * (1 + .05 * cut)) / SR)
    x = tube(noise(s, 360, 250, 3000) * cut * near, 205, .62)
    return mix((0, .9, x / np.abs(x).max()), (0, .20, whistle * (.25 + .75 * cut) * near), *[(.05 + .074 * k, .16 * g, struck(.07, 640 + 70 * (k % 3), WOOD, 361 + k, .010, .6)) for k, g in enumerate((.4, .8, 1, .7, .4))]) * np.minimum(1, (s - np.minimum(s, np.arange(int(s * SR)) / SR)) / .1)


def sfx_tumble(i):                                        # it lands among everything else in the box
    r = np.random.default_rng(370)
    hits = [(a, g, modes(.16, f, ((1, 1, .03), (1.8, .6, .02), (3.2, .4, .012), (5.1, .2, .006)), 371 + k)) for k, (a, g, f) in enumerate(((0, 1, 235), (.09, .6, 410), (.15, .45, 330), (.225, .3, 520), (.27, .2, 460)))]
    return hall(mix(*hits, (0, .8, soft(thump(170, 66, .24, .02, .06), 2)), (.02, .35, noise(.25, 376, 300, 2200) * env(.25, .01, .05))), .15)[:int(.9 * SR)]


def sfx_valve(i):                                         # an old hand wheel: it squeals, and bites home
    s = .95
    turn = rubber(s, 380, 690, 520, (1380, 2300, 3900)) * (.5 + .5 * np.sin(2 * np.pi * 5.2 * T(s) - 1.2)) ** 1.4
    return hall(mix((0, .55, turn), (0, .3, tube(noise(s, 381, 200, 1400) * np.linspace(1, .1, int(s * SR)), 140)), (.90, .8, pipe(208, .7, 382, .25))), .2)[:int(1.9 * SR)]


def sfx_heave(i):                                         # water hammer: everything in the pipe stops at once
    f = (118, 101)[i]
    return hall(mix((0, 1, soft(thump(f * 1.8, f * .55, .45, .03, .12), 5)), (.004, 1.0, pipe(f * 2.7, .8, 390 + i, .26)), (.05, .25, pipe(f * 2.3, .5, 392 + i, .1)), (.02, .35, tube(noise(.4, 394 + i, 100, 900) * env(.4, .01, .09), f)), (.11, .2, steel(.2, 720, 396 + i, .03))), .2)[:int(1.4 * SR)]


def sfx_ebb(i):                                           # the pressure goes back down: glug, glug, glug
    glugs = [(.05 + .135 * k + .01 * (k % 2), .9 * (1 - .07 * k), bubble(330 * .92 ** k, .15, .85)) for k in range(9)]
    s = 1.4
    return hall(mix(*glugs, (0, .45, tube(noise(s, 400, 150, 1500) * np.exp(-T(s) / .6) * (.5 + .5 * np.sin(2 * np.pi * 7.2 * T(s))), 96)), (0, .3, bubbles(1.3, 401, 70, 420, 1500, lambda u: 1 - u))), .16)[:int(1.8 * SR)]


def sfx_vacuum(i):                                        # a loop: a pool vacuum with its mouth on sand
    s = 2.6
    t = T(s)
    motor = sum(np.sin(2 * np.pi * (212 / 2.2) * k * t + k) / k for k in (1, 2, 3, 5)) * .22
    air = tube(noise(s, 410, 180, 3600) * drift(s, 411, 11, .45), 132, .82)
    return around(mix((0, .8, air / np.abs(air).max()), (0, .5, motor), (0, .5, tube(grit(s, 412, 5200, 1100, 6000) * drift(s, 413, 9, .8), 210, .5))))


def sfx_shower(i):                                        # a loop: water on glass and wet sand
    s = 2.6
    return around(mix((0, .55, noise(s, 420, 2200, 9500) * drift(s, 421, 8, .18)), (0, .35, noise(s, 422, 350, 1600) * drift(s, 423, 6, .3)), (0, .75, bubbles(s, 424, 420, 1300, 5200)), (0, .35, bubbles(s, 425, 34, 420, 1100))))


def sfx_sip(i):                                           # a loop: thin tubes drinking
    s = 2.6
    return around(mix((0, .8, tube(bubbles(s, 430, 75, 460, 1500), 560, .55)), (0, .25, tube(noise(s, 431, 1100, 5000) * drift(s, 432, 7, .9), 700, .65))))


def sfx_leak(i):                                          # a loop: air forced out between two lips of rubber
    s = 2.6
    f = 104 * drift(s, 440, 5, .16)
    lips = np.maximum(0, np.sin(2 * np.pi * np.cumsum(f) / SR)) ** 3
    return around(mix((0, .8, filt(noise(s, 441, 500, 6500) * (.25 + lips), 300)), (0, .55, filt(lips - lips.mean(), 90, 1500)), (0, .15, noise(s, 442, 4000, 9000))))


def sfx_gush(i):                                          # a loop: water and sand driven up a wide pipe
    s = 2.6
    low = tube(noise(s, 450, 60, 700) * drift(s, 451, 7, .5), 74, .86)
    return around(mix((0, .9, low / np.abs(low).max()), (0, .45, noise(s, 452, 500, 3800) * drift(s, 453, 10, .4)), (0, .5, bubbles(s, 454, 60, 130, 700)), (0, .3, grit(s, 455, 16000, 1200, 7000))))


def sfx_roll(i):                                          # a loop: a wet nap going over sand, tacky, a little louder once a turn
    s = 2.6
    lap = .72 + .28 * np.sin(2 * np.pi * 6 / s * T(s)) ** 2
    return around(mix((0, .55, noise(s, 1700, 420, 3400) * drift(s, 1701, 14, .35) * lap), (0, .7, grit(s, 1702, 9000, 700, 4600) * lap), (0, .45, bubbles(s, 1703, 130, 240, 1100)), (0, .25, noise(s, 1704, 90, 380) * lap)))


def sfx_dip(i):                                           # something thick closes over the roller
    s = .5
    return hall(mix((0, .9, bubble(168, .20, .75)), (.03, .5, tube(noise(s, 1710, 140, 1300) * env(s, .03, .11), 190, .6)), (.13, .6, bubble(226, .13, .8)), (.23, .4, bubble(312, .09, .85)), (.31, .25, bubble(268, .1, .8))), .14)[:int(1.0 * SR)]


def sfx_peel(i):                                          # it is stuck, and then it is not
    s = .42
    u = T(s) / s
    rip = grit(s, 1720, 30000, 700, 7000) * (.22 + .78 * u ** 1.6) * np.minimum(1, (1 - u) / .06)
    return hall(mix((0, .8, rip), (0, .45, rubber(s, 1721, 130, 420, (520, 1250, 2600)) * u ** .7), (.40, .8, bubble(420, .07, .9)), (.40, .6, soft(thump(210, 84, .2, .02, .05), 2))), .16)[:int(1.1 * SR)]


def sfx_flake(i):                                         # dry paint cracks from one side to the other
    r = np.random.default_rng(1730)
    at = np.sort(r.uniform(0, .8, 34))
    return hall(mix(*[(a, r.uniform(.2, .7), modes(.05, r.uniform(1100, 2900), ((1, 1, .006), (1.9, .5, .003)), 1731 + k)) for k, a in enumerate(at)], (0, .6, grit(.95, 1770, 16000, 900, 6000) * np.sin(np.pi * T(.95) / .95) ** .6)), .12)[:int(1.3 * SR)]


def sfx_frost(i):                                         # ice grows over something: it ticks, ever finer
    r = np.random.default_rng(1800)
    at = 1.3 * np.sort(r.uniform(0, 1, 46)) ** .8
    return hall(mix(*[(a, r.uniform(.15, .6), modes(.09, r.uniform(1700, 5200), ((1, 1, .011), (1.52, .6, .008), (2.33, .3, .004)), 1801 + k)) for k, a in enumerate(at)],
                    (0, .35, noise(1.4, 1860, 2600, 9000) * np.sin(np.pi * T(1.4) / 1.4) ** 2)), .22)[:int(1.9 * SR)]


def sfx_shatter(i):                                       # a sheet of ice comes down, and is a heap of pieces
    r = np.random.default_rng(1870)
    bits = [(.02 + .55 * u ** 1.7, .8 * (1 - u) + .1, struck(.16, r.uniform(900, 3300), GLASS, 1871 + k, .03, .9)) for k, u in enumerate(np.sort(r.uniform(0, 1, 22)))]
    return hall(mix((0, 1.1, soft(thump(180, 58, .3, .02, .08), 4)), (0, .9, crunch(.35, 1899, 60)), (0, .8, struck(.3, 620, GLASS, 1900, .06, .9)), *bits), .2)[:int(1.4 * SR)]


def sfx_tick(i):                                          # an old wall clock as big as a door: a pallet falls on a tooth, and the case answers
    f = (690, 560)[i]
    return hall(mix((0, 1, struck(.09, f, WOOD, 1910 + i, .014, .85)), (.012, .7, struck(.12, f * 2.9, GLAZE, 1912 + i, .010, .9)), (.004, .6, soft(thump(210, 120, .08, .01, .025), 2))), .13)[:int(.4 * SR)]


def sfx_rewind(i):                                       # sand falls, blocks land, a clock ticks: all of it from the end to the beginning
    s = 1.75
    u = T(s) / s
    fall = grit(s, 1941, 26000, 500, 6200) * (.25 + .75 * np.sin(np.pi * u) ** .7)
    lands = [(.10 + .30 * k, .9 - .08 * k, mix((0, 1, soft(thump(190 - 12 * k, 70, .26, .02, .10), 3)), (0, .5, struck(.22, 430 + 50 * k, WOOD, 1942 + k, .05, .9)))) for k in range(5)]
    ticks = [(.05 + .15 * k, .35, struck(.10, (690, 560)[k & 1], WOOD, 1950 + k, .02, .85)) for k in range(11)]
    x = mix((0, .55, fall), *lands, *ticks)
    return hall(x[::-1], .10)[:int(1.95 * SR)]


def sfx_sproing(i):                                       # the mainspring lets go of everything at once
    s = 1.3
    t = T(s)
    f = 92 + 210 * np.exp(-t / .22) + 16 * np.sin(2 * np.pi * (15 - 6 * t) * t) * np.exp(-t / .5)
    ph = 2 * np.pi * np.cumsum(f) / SR
    coil = sum(np.sin(ph * k * (1 + .004 * k * k)) / k ** .8 * np.exp(-t * (2.2 + .5 * k)) for k in range(1, 9)) * .3
    return hall(mix((0, .9, coil), (0, .7, struck(.2, 480, GLAZE, 1920, .05, .9)), *[(.12 + .085 * k + .006 * k * k, .5 * .84 ** k, struck(.08, 1250 + 130 * (k % 3), GLAZE, 1921 + k, .012, .9)) for k in range(9)]), .16)[:int(1.6 * SR)]


def sfx_breath(i):                                        # a loop: cold air out of a wide pipe
    s = 2.6
    low = tube(noise(s, 1930, 110, 900) * drift(s, 1931, 3, .4), 118, .84)
    return around(mix((0, .8, low / np.abs(low).max()), (0, .5, noise(s, 1932, 1500, 6000) * drift(s, 1933, 4, .5))))


POUR_AT, POUR_STEP = .72, .117                           # when tank.cpp's splash of dye reaches the first of them, and the next
OLD = ()                                                    # names of sounds to take from sound_old.py instead
LOOPS = ('breath', 'roll', 'pour', 'vacuum', 'shower', 'sip', 'leak', 'gush')
SFX = {'move': (-14, 5), 'turn': (-11, 4), 'land': (-8, 5), 'slam': (-3, 4), 'hold': (-9, 3), 'clear': (-1, 3), 'pour': (-12, 1), 'deeper': (-2, 1),
       'near': (-10, 1), 'over': (-2, 1), 'count': (-7, 1), 'go': (-4, 1), 'whistle': (-6, 1), 'bucket': (-6, 1), 'warn': (-7, 1), 'splat': (-2, 1),
       'dry': (-15, 2), 'block': (-5, 1), 'step': (-11, 5), 'yes': (-6, 1), 'back': (-8, 1), 'no': (-6, 1), 'flick': (-10, 1), 'knock': (-8, 3),
       'leap': (-7, 1), 'dive': (-4, 1), 'hop': (-15, 2), 'join': (-5, 1), 'win': (-1, 1), 'lose': (-3, 1), 'best': (-1, 1), 'toy': (-5, 1), 'bob': (-12, 1), 'plug': (-3, 1), 'net': (-6, 1), 'bead': (-8, 3), 'dye': (-4, 1),
       'gulp': (-6, 2), 'hack': (-3, 2), 'pop': (-8, 3), 'clank': (-6, 3), 'burst': (-2, 1), 'strain': (-8, 2), 'press': (-6, 1), 'squirt': (-8, 2), 'latch': (-6, 1),
       'slurp': (-9, 2), 'drip': (-11, 3), 'pump': (-8, 2), 'slap': (-3, 1), 'squeak': (-13, 2), 'rattle': (-8, 2), 'box': (-3, 1), 'toss': (-10, 1), 'tumble': (-5, 1),
       'valve': (-6, 1), 'heave': (-4, 2), 'ebb': (-5, 1), 'vacuum': (-10, 1), 'shower': (-13, 1), 'sip': (-14, 1), 'leak': (-10, 1), 'gush': (-9, 1), 'bare': (-3, 1), 'creak': (-7, 1), 'bore': (-8, 2), 'roll': (-12, 1), 'dip': (-6, 1), 'peel': (-4, 1), 'flake': (-8, 1),
       'frost': (-10, 1), 'shatter': (-2, 1), 'tick': (-7, 2), 'sproing': (-4, 1), 'breath': (-13, 1), 'clap': (-13, 4), 'rewind': (-6, 1)}


def loud(x):
    """Loudness of the loudest 100 ms, with the ear's dislike of bass."""
    y = filt(x, 120)
    n = int(.1 * SR)
    p = np.convolve(np.pad(y ** 2, (0, n)), np.ones(n) / n)[:len(y) + n]
    return 10 * np.log10(p.max() + 1e-12)


def one(a):
    name, i = a
    old = name in OLD
    if old:
        import sound_old
    x = (getattr(sound_old, 'sfx_' + name) if old else globals()['sfx_' + name])(i).astype(float)
    x -= x.mean()
    x *= 10 ** ((-13 + (sound_old.LOUD[name] if old else SFX[name][0]) - loud(x)) / 20)
    pk = np.abs(x).max()
    if pk > .89:                                           # rounds off the few peaks that stick out
        x = np.where(np.abs(x) > .6, np.sign(x) * (.6 + .3 * np.tanh((np.abs(x) - .6) / .3)), x)
    if name not in LOOPS:                                   # those go round; the rest must start and end on silence
        x[:32] *= np.linspace(0, 1, 32)
        rms = np.sqrt(np.convolve(x ** 2, np.ones(320) / 320, 'same'))
        x = x[:min(len(x), np.nonzero(rms > .0004)[0][-1] + 160)]                       # nobody hears what comes after that
        n = max(160, min(int(len(x) * (.16 if len(x) < .2 * SR else .34)), int(.40 * SR)))   # where a sound had to be cut it goes out slowly, not all at once
        x[-n:] *= np.cos(np.linspace(0, np.pi / 2, n)) ** 2
    return name, i, np.round(x * 32767).astype('<i2')


# ---- the music. Four people who work at the pool, after closing: a nylon guitar, an upright bass, a low wooden flute, and one who hits
# a kickboard, a bucket and a cup of sand. They can only play what hands and lungs can: the guitar has chord shapes with six
# strings, the flute stops to breathe, and everybody has a habit of being early or late.
# notes: name:beats, '-' is a rest

# The tune is the game: three drips on one note, a leap that gets bigger every time (the tank fills), a slide down by half steps
# (it drains), and the pipes knock back. Under it the chords go where they are not expected.
TUNE_A = ('A4:.5 -:.5 A4:.5 A4:.5 F#5:1 -:1 | E5:.5 D#5:.5 D5:.5 C#5:1 -:1.5 | B4:.5 -:.5 B4:.5 B4:.5 G5:1 -:1 | F#5:.5 F5:.5 E5:.5 D5:.5 C#5:1 -:1 | '
          'A4:.5 -:.5 A4:.5 A4:.5 A5:1 -:1 | G5:.5 F#5:.5 F5:.5 E5:1 -:.5 D5:.5 Bb4:.5 | A4:.5 D5:.5 F#5:.5 E5:1 D5:.5 B4:.5 C#5:.5 | D5:.5 -:3.5')
CH_A = 'D6 A7 Em7 E9/A7 D7 G6/Gm6 Bm7/A7 D6'.split()
TUNE_B = ('D5:1.5 F5:.5 G5:1.5 F5:.5 | D5:1 C5:.5 Bb4:1.5 -:1 | Eb5:1.5 G5:.5 F5:1 Eb5:1 | C5:1 D5:.5 F5:1.5 -:1 | '
          'G4:.5 -:.5 G4:.5 G4:.5 E5:1 -:1 | E5:.5 D#5:.5 D5:.5 C#5:1 -:1.5 | F#4:.5 -:.5 F#4:.5 F#4:.5 D#5:1 F#5:1 | E5:.5 F#5:.5 G#5:.5 B5:.5 A5:1 -:1')
CH_B = 'Bb6 Gm7 Cm7 F7 Em7 A7 D6/B7 E9/A7'.split()
TUNE_C = ('F#4:.5 -:.5 F#4:.5 F#4:.5 D5:1 -:1 | C#5:.5 C5:.5 B4:.5 A#4:1 -:1.5 | G4:.5 -:.5 G4:.5 G4:.5 E5:1 -:1 | D5:.5 C#5:.5 C5:.5 B4:.5 A#4:1 -:1 | '
          'B4:.5 -:.5 B4:.5 B4:.5 F#5:1 -:1 | E5:.5 D5:.5 C#5:.5 A4:1 -:.5 B4:.5 C#5:.5 | D5:.5 E5:.5 G5:.5 F#5:1 D5:.5 C#5:.5 A#4:.5 | B4:.5 -:3.5')
CH_C = 'Bm F#7 Em7 F#7 G6 D6 Em7/F#7 Bm'.split()
KNOCKS = {'A': ((1, 3), (1, 3.5), (7, 1), (7, 1.5)), 'B': ((5, 3), (5, 3.5)), 'C': ((1, 3), (1, 3.5), (7, 1), (7, 1.5))}      # who is there?
TUNES = {'A': (TUNE_A, CH_A), 'B': (TUNE_B, CH_B), 'C': (TUNE_C, CH_C)}
SHAPES = {'D6': 'xx0202', 'Bm7': 'x24232', 'E9': '020132', 'A7': 'x02020', 'G6': '320000', 'G7': '320001', 'Gm6': '3x233x', 'B7': 'x21202', 'Em7': '020000', 'F#7': '242322', 'Bm': 'x24432', 'D7': 'xx0212', 'Bb6': 'x13333', 'Gm7': '353333', 'Cm7': 'x35343', 'F7': '131211'}
ROOTS = {'D': 'D2', 'B': 'B1', 'E': 'E2', 'A': 'A1', 'G': 'G1', 'F#': 'F#2', 'Bb': 'Bb1', 'C': 'C2', 'F': 'F2'}
OPEN = (82.41, 110.0, 146.83, 196.0, 246.94, 329.63)


def shape(c):                                              # the strings that sound, lowest first
    return [OPEN[k] * 2 ** (int(f) / 12) for k, f in enumerate(SHAPES[c]) if f != 'x']


def parse(s):
    t, out = 0.0, []
    for w in s.replace('|', ' ').split():
        n, d = w.rsplit(':', 1)
        if n != '-':
            out.append((t, n, float(d)))
        t += float(d)
    return out


def string(f, sec, seed, pos=.18, dull=.09, decay=1.0, only=1, stiff=.00005):
    """A plucked nylon string: where it is plucked takes some partials away, the high ones die first, and a finger ends it."""
    r = np.random.default_rng(seed)
    t = T(sec + .05)
    pos *= r.uniform(.85, 1.15)
    life = .95 * decay * (220 / f) ** .35
    sharp = 1 + .0028 * np.exp(-t / .03)                   # pulled hard, it starts a little high
    turn = 2 * np.pi * np.cumsum(f * sharp * (1 + r.normal(0, .0007))) / SR
    x = np.zeros(len(t))
    for k in range(only, 26, only):
        fk = k * np.sqrt(1 + stiff * k * k)
        if f * fk > SR * .42:
            break
        a = np.sin(np.pi * k * pos) / k ** .85 * np.exp(-dull * k) * r.uniform(.8, 1.2)
        x += a * np.sin(fk * turn + r.uniform(0, .6)) * np.exp(-t * (1 + .10 * k + .012 * k * k) / life)
    n = int(.007 * SR)
    x[:n] += noise(.0075, seed + 5, 700, 4200)[:n] * np.hanning(n) * .22
    x *= np.minimum(1, t / .0012) * np.clip((sec + .05 - t) / .045, 0, 1) ** 1.5
    return x * 1.5


def upright(f, sec, seed):
    """A double bass, plucked with the side of a finger: slow to speak, then it swells and growls a little."""
    r = np.random.default_rng(seed)
    t = T(sec + .07)
    ph = 2 * np.pi * np.cumsum(f * (1 + .006 * np.exp(-t / .05)) * (1 + r.normal(0, .0012))) / SR
    x = sum(a * np.sin(k * ph + r.uniform(0, .5)) * np.exp(-t * (1.1 + .55 * k)) * np.minimum(1, t / (.006 + .012 * (k == 2))) for k, a in ((1, .8), (2, .72), (3, .46), (4, .26), (5, .16), (6, .09), (7, .05)))
    n = int(.03 * SR)
    x[:n] += filt(noise(.031, seed + 3, 90, 1300)[:n] * np.hanning(n), None, 1200) * .35
    return soft(x * .7, 1.3) * np.clip((sec + .07 - t) / .06, 0, 1) ** 1.3


def flute(notes, sec, seed, fail=0.0):
    """A low wooden flute: one breath, and the notes are changed under it. notes: (when, pitch). fail: the breath gives out, and the pitch with it."""
    r = np.random.default_rng(seed)
    t = T(sec + .06)
    at, f = np.zeros(len(t)), np.zeros(len(t))
    dip = np.ones(len(t))
    for k, (s, p) in enumerate(notes):
        i = int(s * SR)
        f[i:] = p
        at[i:] = t[i:] - s
        if k:
            m = min(int(.034 * SR), len(t) - i)
            dip[i:i + m] *= 1 - (.92 if abs(p / notes[k - 1][1] - 1) < .001 else .45) * np.hanning(m)        # a soft tongue, and another finger
    f *= 1 - .007 * np.exp(-at / .03)
    wob = np.clip((at - .24) / .25, 0, 1) * (1 + .6 * (drift(sec + .06, seed + 1, 3, .9)[:len(t)] - 1))      # only on notes held long enough, and never quite even
    rate = 4.9 + .5 * (drift(sec + .06, seed + 2, 2, .9)[:len(t)] - 1)
    f *= 1 + .0045 * wob * np.sin(2 * np.pi * np.cumsum(rate) / SR)
    breath = np.sin(np.pi / 2 * np.minimum(1, t / .06)) * (.80 + .20 * np.sin(np.pi * np.clip(t / sec, 0, 1))) * np.clip((sec + .06 - t) / .07, 0, 1) * drift(sec + .06, seed + 3, 8, .10)[:len(t)]
    if fail:
        u = np.clip(t / sec, 0, 1)
        breath *= (1 - fail * u ** 2) * (1 + fail * .35 * u * np.sin(2 * np.pi * 7 * t))
        f *= 2 ** (-fail * 1.3 * np.clip((u - .62) / .38, 0, 1) ** 1.6 / 12)
    ph = 2 * np.pi * np.cumsum(f) / SR
    x = sum(a * np.sin(k * ph + k) * breath ** (1 + .7 * k) for k, a in ((1, 1), (2, .16), (3, .075), (4, .018)))      # nearly all of it is the note itself; the edge comes only with more breath
    air = filt(noise(sec + .06, seed + 4, 500, 2600)[:len(t)], None, 2200) * breath * .05
    for s, _ in notes:                                     # the air is there just before the note
        i, m = int(s * SR), int(.03 * SR)
        air[i:i + m] += (noise(.031, seed + 6 + int(s * 90), 500, 2200)[:m] * np.hanning(m) * .07)[:len(air) - i]
    return (filt(x, None, 2600) * .62 + air) * dip


def clap(seed, people=3):
    r = np.random.default_rng(seed)
    return mix(*[(abs(r.normal(0, .009)) if people > 1 else 0, r.uniform(.5, 1), filt(noise(.09, seed * 3 + k, 500, 5200) * env(.09, .0006, r.uniform(.010, .018)), r.uniform(600, 1000), r.uniform(2200, 4200)) * 2) for k in range(people)])


def board(seed, big=1.0):                                  # the flat of a hand in the middle of a kickboard
    r = np.random.default_rng(seed)
    f = r.uniform(.96, 1.04) * 92
    return mix((0, .95, soft(thump(f * 1.5, f * .62, .22, .02, .06 * big), 1.8)), (0, .55, struck(.12, f * 4.4, FOAM, seed, .022, .4, .05)), (0, .5, noise(.03, seed + 1, 350, 1800) * env(.03, .0006, .008)))


def slap(seed):                                            # fingers at its edge
    r = np.random.default_rng(seed)
    return mix((0, .5, filt(noise(.11, seed, 350, 5000) * env(.11, .0008, r.uniform(.016, .026)), r.uniform(350, 520), r.uniform(3200, 5200))), (0, .5, struck(.1, r.uniform(430, 480), FOAM, seed + 1, .020, .5, .04)), (r.uniform(.004, .010), .2, noise(.03, seed + 2, 900, 5000) * env(.03, .0008, .006)))


def cup(seed, way):                                        # sand in a paper cup: forth it is thrown, back it slides
    r = np.random.default_rng(seed)
    s = (.075 if way else .11) * r.uniform(.9, 1.15)
    u = T(s) / s
    return grit(s, seed, 26000, 2200, 10500, np.clip(u / (.55 if way else .75), 0, 1) ** 2 * np.clip((1 - u) / .3, 0, 1))


class Hands:
    """Somebody playing. Early or late by habit, drifting about it for bars at a time, and never twice as loud."""
    def __init__(self, seed, habit, loose):
        self.r, self.habit, self.loose, self.lean = np.random.default_rng(seed), habit, loose, 0.0

    def when(self):                                        # seconds off the beat
        self.lean = self.lean * .93 + self.r.normal(0, self.loose * .30)
        return self.habit + self.lean + self.r.normal(0, self.loose * .45)

    def hard(self, g):
        return g * float(np.clip(self.r.normal(1, .11), .7, 1.3))


D, U = 1, -1                                               # down and up strokes: (beat, stroke, how hard, how long)
STYLES = {   # bpm, swing, form, what the guitar does, what the bass does; board, slaps, cup
    'menu': dict(bpm=108, swing=.18, form='AB', guitar='pick', echo=.24, walk=((0, 1.6, 0), (2, 1.2, 4), (3.5, .4, 9))),
    'day': dict(bpm=124, swing=.14, form='AABA', guitar=((0, D, .7, .22), (1, D, .45, .16), (1.5, U, .7, .22), (2.5, U, .8, .30), (3, D, .45, .16)), echo=.16,
                walk=((0, .7, 0), (1.5, .35, 4), (2, .7, 4), (3.5, .4, 9)), low=(0, 1.5, 2.5), high=(1, 3)),
    'evening': dict(bpm=112, swing=.10, form='ABAB', guitar='pick', echo=.20,
                    walk=((0, 1.35, 0), (1.5, 1.2, 4), (3, .8, 0), (3.5, .4, 9)), low=(0, 1.5, 3), high=(2, 3.5)),
    'night': dict(bpm=100, swing=.10, form='CBCA', guitar=((.5, D, .42, .10), (1.5, D, .55, .12), (2, D, .35, .08), (3, U, .6, .9)), echo=.30,
                  walk=((0, 2.2, 0), (2.5, .5, 4), (3, .8, 9)), low=(0, 2.5), high=(2,)),
    'versus': dict(bpm=142, swing=.06, form='ABAB', guitar=((0, D, .4, .10), (.5, U, .8, .22), (1, D, .4, .10), (1.5, U, .8, .22), (2, D, .4, .10), (2.5, U, .8, .22), (3, D, .4, .10), (3.5, U, .9, .35)), echo=.13,
                   walk=((0, .45, 0), (1, .45, 4), (2, .45, 0), (2.5, .4, 3), (3, .45, 4), (3.5, .4, 9)), low=(0, 1, 2, 3), high=(.5, 1.5, 2.5, 3.5)),
}


# The songs of the game are kept as five layers that run in step, and the console decides how loud each one is
# (source/audio.cpp): what it stands on, the drums, the tune, more hands for clears, and the pump for danger.
STEMS = ('base', 'beat', 'tune', 'joy', 'heat')
WOODEN = {'guitar': ((104, .9, 14), (208, .8, 26), (410, .35, 60)), 'bass': ((68, .5, 14), (112, .6, 20), (240, .4, 50)), 'flute': ((420, .25, 160),), 'hands': ()}


def phrases(tune):
    """The tune in breaths: a rest ends one, and so do lungs after six beats."""
    out = []
    for t, n, d in tune:
        if out and abs(out[-1][-1][0] + out[-1][-1][2] - t) < .01 and t + d - out[-1][0][0] <= 6.01:
            out[-1].append((t, n, d))
        else:
            out.append([(t, n, d)])
    return out


def music(name):
    s = STYLES[name]
    BLOCK = 1017                                           # frames in one block of the packed file: the loop must be whole blocks
    bars = 8 * len(s['form'])
    n = round(bars * 4 * 60 / s['bpm'] * SR / BLOCK) * BLOCK
    beat = n / SR / bars / 4
    split = name != 'menu'
    bus = {}
    stem = 'base'

    def at(b, off, x, g, p, w, who):                       # beat, seconds off it, sound, loudness, place, (how far away: see the blend), whose body it comes out of
        i = int(round((b * beat + off) * SR)) % n
        k = (np.arange(len(x)) + i) % n                    # what runs past the end goes on at the start
        if stem == 'tune':
            g *= {'day': .8, 'night': .62}.get(name, .95)      # the tune lies in the music, not on it
        y = bus.setdefault((stem, who), np.zeros((2, n)))
        y[0, k] += x * g * min(1, 1 - p)
        y[1, k] += x * g * min(1, 1 + p)

    def sw(b):                                             # swung eighths and sixteenths, by feel
        q = b * 2 % 1
        return b + (s['swing'] / 3 if abs(b % 1 - .5) < .01 else s['swing'] / 6 if q > .01 else 0)
    gtr, bas, mel, hit = Hands(11, .002, .007), Hands(12, .008, .006), Hands(13, .014, .010), Hands(14, -.003, .005)
    r = np.random.default_rng(len(name))
    seed = 5000
    for sec, letter in enumerate(s['form']):
        b0 = sec * 32
        tune, chords = parse(TUNES[letter][0]), TUNES[letter][1]
        again = letter in s['form'][:sec]
        # who has the tune: they pass it round, and the other one answers where it rests
        lead = {'menu': 'flute', 'day': ('flute', 'both', 'flute', 'both')[sec], 'evening': ('both', 'flute', 'string', 'flute')[sec], 'night': ('glass', 'flute', 'glass', 'flute')[sec], 'versus': 'flute' if sec != 2 else 'both'}[name]
        stem = 'tune'
        for ph in phrases(tune):
            t0, late = ph[0][0], mel.when()
            if lead in ('flute', 'both'):
                line = [((sw(t) - sw(t0)) * beat + (mel.r.normal(0, .006) if k else 0), hz(note)) for k, (t, note, d) in enumerate(ph)]
                if again and len(ph) > 3 and r.random() < .35:              # slides into the first note from below
                    line = [(0, line[0][1] / 2 ** (1 / 12)), (.045, line[0][1])] + [q for q in line[1:]]
                line = [(q, f * (1.0001 if k and f == line[k - 1][1] else 1)) for k, (q, f) in enumerate(line)]
                length = (sw(ph[-1][0]) - sw(t0) + ph[-1][2] * (.62 if ph[-1][2] < 1 else .80)) * beat      # short: the rests are part of the tune
                at(b0 + sw(t0), late, flute(line, length, seed := seed + 11), mel.hard(.125), .10, .60, 'flute')
            if lead in ('string', 'both', 'glass'):
                for k, (t, note, d) in enumerate(ph):
                    f, g = hz(note), mel.hard(1.12 if k == 0 or d >= 1 else .9)
                    off = late * .5 + mel.r.normal(0, .006)
                    if lead == 'glass':                    # bottles in the kiosk with water in them, struck with a spoon
                        at(b0 + sw(t), off, struck(1.5, f, GLASS, seed := seed + 11, .34, .5) * .8, .115 * g, .25, .7, 'hands')
                        at(b0 + sw(t), off, string(f / 2, d * beat, seed + 1, pos=.12), .10 * g, .1, .3, 'guitar')
                        continue
                    at(b0 + sw(t), off, string(f / (2 if lead == 'both' else 1), max(.25, d * beat * .97), seed := seed + 11, pos=.13, dull=.05), .215 * g * (.6 if lead == 'both' else 1), -.18, .4, 'guitar')
                    if d >= 1.5 and lead == 'string' and r.random() < .6:      # held notes get a second pluck an octave under
                        at(b0 + sw(t) + d / 2, off, string(f / 2, d * beat * .5, seed + 2, pos=.2), .12 * g, -.18, .3, 'guitar')
        for k, (t, note, d) in enumerate(tune):            # the drips fall in water, each at the pitch of the tune
            twin = [q for q in tune if q[1] == note and abs(q[0] - t) <= 1 and q is not tune[k]]
            if d <= .5 and twin:
                at(b0 + sw(t), mel.r.normal(.004, .004), bubble(hz(note) * (2 if hz(note) < 500 else 1), .10, .10), .16 * mel.hard(1), .2, .5, 'hands')
        for q, t in KNOCKS[letter]:
            at(b0 + q * 4 + sw(t), hit.when(), mix((0, .8, struck(.16, 340 if t % 1 else 400, WOOD, seed := seed + 11, .028, .5)), (0, .25, pipe(620 if t % 1 else 730, .3, seed, .05))), .30 * hit.hard(1), -.2, .45, 'hands')
        for m, c in enumerate(chords):
            b, both, last = b0 + m * 4, c.split('/'), m == 7
            stem = 'base'
            for half, ch in enumerate(both):
                strings = shape(ch)
                here = [q for q in ((0, 4) if len(both) == 1 else ((0, 2), (2, 4))[half],)][0]
                inside = lambda t: here[0] <= t < here[1]
                if s['guitar'] == 'pick':                  # thumb and three fingers: the thumb alternates, the top moves about
                    top, low = strings[-3:], strings[:-3]
                    order = ((0, 'p', .8), (.5, 1, .5), (1, 2, .62), (1.5, 'q', .66), (2, 0, .5), (2.5, 2, .6), (3, 1, .5), (3.5, 2, .42)) if name == 'menu' else ((0, 'p', .85), (.5, 0, .45), (1, 1, .55), (1.5, 'q', .8), (2, 2, .6), (2.5, 1, .5), (3, 'p', .75), (3.5, 2, .55))
                    for t, q, g in order:
                        if not inside(t) or (last and t > 2 and name != 'menu'):
                            continue
                        f = low[0] if q == 'p' else low[-1] if q == 'q' else top[q]
                        at(b + sw(t), gtr.when(), string(f, min(1.6, (here[1] - t)) * beat, seed := seed + 11, pos=.2), .185 * gtr.hard(g), -.22, .25, 'guitar')
                else:
                    for t, way, g, d in s['guitar']:
                        if not inside(t) or (last and t > 1.6 and name != 'night'):      # the last bar of a verse is left open for whoever wants it
                            continue
                        off, g = gtr.when(), gtr.hard(g)
                        which = strings if way == D else strings[::-1][:4]
                        rake = gtr.r.uniform(.009, .015) if way == D else gtr.r.uniform(.006, .010)
                        for k, f in enumerate(which):
                            mute = d < .15
                            at(b + sw(t), off + k * rake, string(f, d * beat, (seed := seed + 11), pos=.16 if way == D else .12, decay=.10 if mute else 1), .105 * g * (1.25 if mute else 1) * gtr.r.uniform(.8, 1.1), -.25, .22, 'guitar')
                f0 = hz(ROOTS[ch[:2] if ch[1] in '#b' else ch[0]])
                nxt = (both[half + 1] if half + 1 < len(both) else (chords[m + 1] if m < 7 else TUNES[s['form'][(sec + 1) % len(s['form'])]][1][0]).split('/')[0])
                f1 = hz(ROOTS[nxt[:2] if nxt[1] in '#b' else nxt[0]])
                third = f0 * 2 ** ((3 if 'm' in ch else 4) / 12)
                walk = s['walk'] if len(both) == 1 else ((here[0], .9, 0), (here[0] + 1, .5, 4), (here[0] + 1.5, .4, 9))
                for t, d, q in walk:
                    if not inside(t) or (last and 1.4 < t < 3 and name in ('day', 'versus')):
                        continue
                    f = {0: f0, 3: third, 4: f0 * 1.4983, 9: f1 * 2 ** ((1 if f1 < f0 else -1) / 12)}[q]      # 9: a half step from where it is going
                    while f > 115:
                        f /= 2
                    while f < 46:
                        f *= 2
                    at(b + sw(t), bas.when(), upright(f, d * beat, seed := seed + 11), .33 * bas.hard(1 if t == 0 else .84), .05, .05, 'bass')
            for k in range(16 if name in ('day', 'versus') else 8):      # the cup never stops, it only gets tired on the off beats
                t = k / 4 if name in ('day', 'versus') else k / 2
                g = (.105, .034, .070, .042)[k % 4] if name in ('day', 'versus') else (.060, .090)[k % 2]
                at(b + sw(t), hit.when(), cup(seed := seed + 11, k % 2), hit.hard(g) * (.8 if name in ('menu', 'night') else 1), .32, .08, 'hands')
            if name == 'menu' and not last:
                for t in (1, 3):
                    at(b + sw(t), hit.when(), struck(.1, 880, GLAZE, seed := seed + 11, .02, .5, .02), .065 * hit.hard(1), .3, .35, 'hands')
            stem = 'beat'
            for t in s.get('low', ()):
                if not (last and t > 1.6):
                    at(b + sw(t), hit.when(), board(seed := seed + 11), .42 * hit.hard(1 if t == 0 else .8), 0, .06, 'hands')
            for t in s.get('high', ()):
                if not (last and t > 1.6):
                    at(b + sw(t), hit.when(), slap(seed := seed + 11), .62 * hit.hard(1), .08, .22, 'hands')
            if s.get('low') and (last or m == 3 and sec % 2):      # and here he shows what he can do, differently each time
                licks = (((2, 'b', .8), (2.5, 's', .7), (2.75, 's', .5), (3, 'k', .8), (3.5, 'k', .65)), ((2, 's', .7), (2.33, 's', .55), (2.67, 's', .7), (3, 'b', .9), (3.5, 'k', .8)),
                         ((2.5, 'k', .75), (3, 'k', .6), (3.25, 'k', .5), (3.5, 'b', .9)), ((2, 'k', .6), (2.25, 's', .4), (2.5, 's', .6), (3, 'b', .8), (3.25, 'b', .55), (3.5, 's', .85)))
                for t, w, g in licks[(sec + (m == 3) * 2) % 4]:
                    x = board(seed := seed + 11) if w == 'b' else slap(seed) if w == 's' else steel(.35, 330 * hit.r.uniform(.98, 1.03), seed, .055)
                    at(b + sw(t), hit.when(), x, hit.hard(g) * (.40 if w == 'b' else .52 if w == 's' else .20), .15, .25, 'hands')
            if split:
                stem = 'joy'                               # the others in the room join in: hands on two and four, and a second guitar high up the neck
                for t in (1, 3) if name != 'versus' else (1, 2.5, 3):
                    at(b + sw(t), hit.when(), clap(seed := seed + 11, 5), .50 * hit.hard(1), 0, .45, 'hands')
                for half, ch in enumerate(both):
                    high = [f * 2 for f in shape(ch)[-4:]]
                    for t, way, g in ((.5, U, .7), (.75, D, .45), (1.5, U, .8), (2, D, .5), (2.5, U, .9), (2.75, D, .5), (3.5, U, .8)):
                        if len(both) == 1 or (t >= 2) == bool(half):
                            off = gtr.when()
                            for k, f in enumerate(high[::way]):
                                at(b + sw(t), off + k * .008, string(f, .26 * beat, seed := seed + 11, pos=.12, dull=.05), .115 * g * gtr.r.uniform(.8, 1.15), .1, .3, 'guitar')
                stem = 'heat'                              # danger: the pump behind the wall, somebody rapping on the pipe, and a string that will not stop
                for k in range(8):
                    at(b + k * .5, hit.when() * .5, mix((0, 1, soft(thump(98, 52, .19, .02, .06), 2.4)), (.01, .25, noise(.08, seed := seed + 11, 90, 700) * env(.08, .004, .02))), .27 if k % 2 == 0 else .13, 0, .15, 'hands')
                for t in (1.5, 3.5) if m % 2 else (1.5, 3.25, 3.5):
                    at(b + t, hit.when(), pipe(352, .4, seed := seed + 11, .07), .085 * hit.hard(1), .25, .4, 'hands')
                for k in range(16):
                    at(b + k / 4, gtr.when() * .6, string(110.0 if (k // 8) % 2 == 0 else 116.54, .16, seed := seed + 11, pos=.08, decay=.35), .15 * (1.15 if k % 4 == 0 else .75) * gtr.r.uniform(.85, 1.1), -.1, .15, 'guitar')
    # The blend. Each is heard through the body it comes out of and keeps to its own place: the bass below, the guitar leaves room
    # where the tune is, the hands stay under the hiss. All of them stand in one room, a few steps from the same microphone, so
    # they share its first echoes and what it does to the top. Only the bass and the drums stay close.
    dry, wet = {k: np.zeros((2, n)) for k in STEMS}, {k: np.zeros(n) for k in STEMS}
    fr = np.fft.rfftfreq(n, 1 / SR)
    first = sum(g * np.exp(-2j * np.pi * fr * d) for d, g in ((.0071, .30), (.0113, -.22), (.0187, .20), (.0268, -.14)))
    ROOM = {'guitar': (.34, .7), 'flute': (.42, .8), 'bass': (.07, .25), 'hands': (.24, .6)}      # of the hall, of the first echoes
    PLACE = {'guitar': lambda f: (1 - .42 / (1 + ((f - 660) / 300) ** 2)) / np.sqrt(1 + (f / 4800) ** 4), 'bass': lambda f: 1 / np.sqrt(1 + (f / 850) ** 4),
             'flute': lambda f: 1 / np.sqrt(1 + (220 / np.maximum(f, 1)) ** 4), 'hands': lambda f: 1 / np.sqrt(1 + (f / 5600) ** 4)}
    for (k, who), y in bus.items():
        G = (1 + sum(a / (1 + ((fr - f) / w) ** 2) for f, a, w in WOODEN[who])) * PLACE[who](fr) / np.sqrt(1 + (fr / 8500) ** 4)
        if k == 'joy':
            G = G * .58
        Y = np.fft.rfft(y) * G
        hall_, near_ = ROOM[who]
        dry[k] += np.fft.irfft(Y * (1 + near_ * first), n)
        wet[k] += np.fft.irfft(Y.mean(0), n) * hall_ * 2
    if name == os.environ.get('BLEND'):                    # who is how loud where, when they play
        for (k, who), y in bus.items():
            z = np.fft.rfft(y.mean(0)) * PLACE[who](fr)
            lev = [np.sqrt((np.abs(z[(fr >= a) & (fr < b)]) ** 2).sum()) / n * 1.414 for a, b in ((60, 200), (200, 450), (450, 1000), (1000, 2500), (2500, 8000))]
            print(name, k, who, ' '.join(f'{20 * np.log10(v + 1e-9):.0f}' for v in lev))
    out = {}
    for k in STEMS if split else STEMS[:1]:
        y = dry[k] if split else sum(dry.values())
        w = wet[k] if split else sum(wet.values())
        e = np.zeros((2, n))
        for c in range(2):
            q = fftconvolve(w, (hall(np.r_[1.0, np.zeros(8)], 1, 2.0, 11 + c)[1:]))
            z = q[:n].copy()
            z[:len(q) - n] += q[n:]
            e[c] = z * s['echo']
        X = np.fft.rfft(y + e)                             # round, so no filter has a start to hear
        fr = np.fft.rfftfreq(n, 1 / SR)
        X *= (fr / np.sqrt(fr ** 2 + 34 ** 2)) / np.sqrt(1 + (fr / 13500) ** 6)
        out[k] = np.fft.irfft(X, n)
    usual = sum(out[k] for k in out if k in ('base', 'beat', 'tune'))
    ear = np.fft.irfft(np.fft.rfft(usual) * (fr / np.sqrt(fr ** 2 + 300 ** 2)) ** 2, n)      # by what a small speaker gives of it
    g = .066 * 1.15 / np.sqrt((ear ** 2).mean())
    if not split:
        return name, [np.tanh(out['base'] * g) / 1.15]
    out = {k: np.tanh(v * g * 1.1) / 1.1 * .86 for k, v in out.items()}
    full = np.abs(sum(out.values())).max()                 # everything at once must still fit
    if full > .97:
        out = {k: v * .97 / full for k, v in out.items()}
    mono = {k: v.mean(0) for k, v in out.items()}
    return name, [out['base'], np.stack([mono['beat'], mono['tune']]), np.stack([mono['joy'], mono['heat']])]


# ---- packing: IMA ADPCM in blocks, 4 bits a sample, cheap for the console to unpack

def pack(name, streams):
    parts, notes = [], []
    for q, x in enumerate(streams):
        tag = OUT + name + ('' if len(streams) == 1 else ('_base', '_beat_tune', '_joy_heat')[q])
        raw = np.round(np.clip(x, -.99, .99).T * 32767).astype('<i2')
        wav(tag + '.wav', raw)
        subprocess.run([FFMPEG, '-v', 'error', '-y', '-i', tag + '.wav', '-c:a', 'adpcm_ima_wav', '-block_size', '1024', tag + '.ima.wav'], check=True)
        d = open(tag + '.ima.wav', 'rb').read()
        i = d.index(b'data') + 8
        n = int.from_bytes(d[i - 4:i], 'little')
        want = len(raw) // 1017 * 1024
        assert want <= n <= want + 1024, (name, n, want)
        parts.append(np.frombuffer(d[i:i + want], 'u1').reshape(-1, 1024))
        back = subprocess.run([FFMPEG, '-v', 'error', '-i', tag + '.ima.wav', '-f', 's16le', '-'], capture_output=True, check=True).stdout
        b = np.frombuffer(back, '<i2').reshape(-1, 2)[:len(raw)].astype(float)
        snr = 10 * np.log10((raw.astype(float) ** 2).mean() / ((b - raw) ** 2).mean())
        lr = 20 * np.log10(np.sqrt((x ** 2).mean(1)) + 1e-9)
        notes.append(f'rms {lr[0]:.0f}/{lr[1]:.0f} dB, noise -{snr:.0f}, loop step {np.abs(raw[0].astype(int) - raw[-1]).max() / 32767:.3f}')
    if len(streams) == 3:                                  # what the player hears calm, and with everything on
        m = streams[0] + streams[1].sum(0)
        wav(OUT + name + '.wav', np.round(np.clip(m, -.99, .99).T * 32767).astype('<i2'))
        full = np.abs(m + streams[2].sum(0)).max()
        notes.append(f'all together peaks at {full:.2f}')
    out = np.stack(parts, 1).tobytes()                     # a block of each in turn, so one file read feeds them all
    open(ROM + name + '.ima', 'wb').write(out)
    return f'{name}: {len(raw) / SR:.1f} s, {len(out) // 1024} K; ' + '; '.join(notes)


def wav(path, a, rate=SR):
    a = np.atleast_2d(a.T).T
    d = a.astype('<i2').tobytes()
    ch = a.shape[1]
    h = b'RIFF' + (36 + len(d)).to_bytes(4, 'little') + b'WAVEfmt ' + (16).to_bytes(4, 'little') + (1).to_bytes(2, 'little') + ch.to_bytes(2, 'little') + rate.to_bytes(4, 'little') + (rate * ch * 2).to_bytes(4, 'little') + (ch * 2).to_bytes(2, 'little') + (16).to_bytes(2, 'little') + b'data' + len(d).to_bytes(4, 'little')
    open(path, 'wb').write(h + d)


def song(name):
    return pack(*music(name))


def banner():
    """Three seconds for the HOME Menu: the end of the tune by the whole band, and sand running out."""
    x = hall(mix(*tag(.86, 1500), (.9, .3, crunch(1.7, 1501, 700))), .2)[:int(2.9 * SR)]
    x[-6000:] *= np.linspace(1, 0, 6000)
    x *= .75 / np.abs(x).max()
    a = np.round(np.stack([x, x], 1) * 32767).astype('<i2')
    wav(META + 'banner.wav', a)


def main():
    for d in (OUT, ROM, META):
        os.makedirs(d, exist_ok=True)
    if 'old' in sys.argv:
        global OLD
        import sound_old
        OLD = tuple(sound_old.LOUD)
        os.makedirs(OUT + 'old', exist_ok=True)
        for n in OLD:
            wav(OUT + f'old/{n}.wav', one((n, 0))[2][:, None])
        return
    fx = 'fx' in sys.argv                                  # only the effects: the music and the banner stay as they are
    with Pool() as pool:
        songs = None if fx else pool.map_async(song, STYLES, 1)
        done = pool.map(one, [(n, i) for n, (_, c) in SFX.items() for i in range(c)], 1)
        if not fx:
            banner()
        blob, table, first = bytearray(), [], {}
        for name, i, x in done:
            first.setdefault(name, len(table))
            table.append((len(blob) // 2, len(x)))
            blob += x.tobytes()
            blob += bytes(-len(blob) % 32)
            wav(OUT + f'sfx_{name}{i + 1}.wav', x[:, None])
            y = x / 32768
            sp = np.abs(np.fft.rfft(y * np.hanning(len(y)))) ** 2
            on = np.argmax(np.abs(y) > np.abs(y).max() * .1) / SR * 1000
            print(f'{name}{i + 1}: {len(x) / SR:.2f} s, starts {on:.0f} ms, peak {np.abs(y).max():.2f}, loudest {loud(y):.0f} dB, centre {(sp * np.fft.rfftfreq(len(y), 1 / SR)).sum() / sp.sum():.0f} Hz')
        open(ROM + 'sfx.bin', 'wb').write(blob)
        with open(HERE + '/../source/sounds.h', 'w', newline='\n') as f:
            f.write('#pragma once\n// Written by tools/sound.py\n#include <cstdint>\nenum Sfx {\n' + ''.join(f'    SFX_{n.upper()},\n' for n in SFX) + '    SFX_KINDS\n};\n')
            f.write('struct Take { uint32_t at, n; };                 // samples into sfx.bin\nconstexpr Take kTakes[] = {' + ', '.join('{%d, %d}' % t for t in table) + '};\n')
            f.write('struct Group { uint8_t first, count; };\nconstexpr Group kGroups[] = {' + ', '.join('{%d, %d}' % (first[n], SFX[n][1]) for n in SFX) + '};\n')
            f.write('constexpr bool endless(Sfx s) { return ' + ' || '.join('s == SFX_' + n.upper() for n in LOOPS) + '; }      // made to go round: played once, it has to be faded\n')
            f.write('enum Song { SONG_NONE, ' + ', '.join('SONG_' + n.upper() for n in STYLES) + ' };\nconstexpr const char* kSongs[] = {"", ' + ', '.join(f'"romfs:/{n}.ima"' for n in STYLES) + '};\nconstexpr int kStreams[] = {0, ' + ', '.join('1' if n == 'menu' else '3' for n in STYLES) + '};          // blocks of each in turn: base; beat and tune; joy and heat\n')
        print('sfx.bin', len(blob) // 1024, 'K')
        for s in songs.get() if songs else ():
            print(s)


if __name__ == '__main__':
    main()
