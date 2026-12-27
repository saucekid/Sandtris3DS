"""Puts screenshots side by side for looking at: crop.py out.png top|bottom|both columns name... [--from dir]"""
import sys
from PIL import Image
a = sys.argv[1:]
d = 'build/shots'
if '--from' in a:
    i = a.index('--from'); d = a[i + 1]; del a[i:i + 2]
out, part, cols, names = a[0], a[1], int(a[2]), a[3:]
ims = []
for n in names:
    im = Image.open(f'{d}/{n}.png'); w, h = im.size
    ims.append(im.crop((0, 0, w, 480)) if part == 'top' else im.crop((w // 2 - 320, h - 480, w // 2 + 320, h)) if part == 'bottom' else im)
w, h = ims[0].size
g = Image.new('RGB', (cols * w, -(-len(ims) // cols) * h))
for i, im in enumerate(ims):
    g.paste(im, (i % cols * w, i // cols * h))
g.save(out)
