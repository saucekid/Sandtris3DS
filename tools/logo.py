"""The title's hanging letters as a GIF with nothing behind them: python tools/logo.py OUT.gif (after make dev=1, with the emulator).

The game draws them twice, on black and on white. What differs between the two is how much shows through.
"""
import math
import subprocess
import sys

import numpy as np
from PIL import Image

LOOP, STEP, WARM, SEAM = 240, 4, 5, 12           # frames of one swing, between two pictures, swings before the first picture; pictures to dissolve the end into the start
script = ['set seed 7', 'wait 1']
for k in range(0, LOOP * (WARM + 1) + SEAM * STEP, STEP):
    script.append('set tip %d' % round(330 * math.sin(2 * math.pi * k / LOOP) * min(1, k / 120)))
    if k >= LOOP * WARM:
        script.append('shot f%03d' % ((k - LOOP * WARM) // STEP))
    script.append('wait %d' % (STEP - (k >= LOOP * WARM)))      # a picture takes a frame itself
script.append('quit')


def film(n):
    out = 'build/logo%d' % n
    r = subprocess.run(['pwsh', '-NoProfile', '-File', 'tools/shots.ps1', '-Script', 'set logo %d\n' % n + '\n'.join(script), '-Out', out, '-Timeout', '100'], capture_output=True, text=True)
    print(r.stdout[-200:])
    return [np.asarray(Image.open('%s/f%03d.png' % (out, k)).convert('RGB').crop((0, 0, 800, 480)).resize((400, 240), 0)).astype(float) for k in range(LOOP // STEP + SEAM)]


black, white = film(1), film(2)
frames = []
for b, w in zip(black, white):
    a = 1 - np.clip((w - b).max(2) / 255, 0, 1)
    c = np.where(a[..., None] > .02, b / np.maximum(a, .02)[..., None], 0)
    frames.append(np.dstack([np.clip(c, 0, 255), (a >= .5) * 255]).astype(np.uint8))
print('drawn: %.1f%%, half covered: %.2f%%' % (100 * np.mean([f[..., 3] > 0 for f in frames]), 100 * np.mean([((w - b).max(2) > 20) & ((w - b).max(2) < 235) for b, w in zip(black, white)])))
frames = [f[16:152] for f in frames]
# the swing repeats, the grains do not: they change over one by one
order = np.random.default_rng(3).random(frames[0].shape[:2])
for k in range(SEAM):
    old = order > (k + 1) / (SEAM + 1)
    frames[k] = np.where(old[..., None], frames[LOOP // STEP + k], frames[k])
frames = frames[:LOOP // STEP]
# one palette for all of them, and pixels twice the size
sheet = Image.fromarray(np.concatenate([f[..., :3] * (f[..., 3:] > 0) for f in frames]))
palette = sheet.quantize(127, Image.Quantize.MEDIANCUT, dither=0)
clear, out = 127, []
for f in frames:
    q = np.asarray(Image.fromarray(f[..., :3]).quantize(palette=palette, dither=0)).copy()
    q[f[..., 3] == 0] = clear
    im = Image.fromarray(q.repeat(2, 0).repeat(2, 1), 'P')
    im.putpalette((palette.getpalette() + [0] * 768)[:127 * 3] + [0] * 129 * 3)
    out.append(im)
out[0].save(sys.argv[1], save_all=True, append_images=out[1:], duration=1000 * STEP // 60, loop=0, transparency=clear, disposal=2, optimize=False)
print('seam %.1f, step %.1f' % (np.abs(frames[0].astype(float) - frames[-1]).mean(), np.abs(frames[0].astype(float) - frames[1]).mean()))
