"""Turns the self-test's screenshots into PNGs, both screens on one picture, plus grid.png with all of them."""
import glob
import os
import struct
import sys

from PIL import Image

src, out = sys.argv[1:3]
os.makedirs(out, exist_ok=True)
pages = []
for f in sorted(glob.glob(src + '/*.bin'), key=os.path.getmtime):
    d, at, page = open(f, 'rb').read(), 0, Image.new('RGB', (400, 496), (10, 14, 17))
    for y in (0, 256):
        w, h = struct.unpack_from('<2H', d, at)
        im = Image.frombytes('RGB', (w, h), d[at + 4:at + 4 + w * h * 3], 'raw', 'BGR').transpose(Image.Transpose.ROTATE_90)
        at += 4 + w * h * 3
        page.paste(im, ((400 - im.width) // 2, y))
    page = page.resize((800, 992), 0)
    page.save(f'{out}/{os.path.basename(f)[:-4]}.png')
    pages.append(page)
if pages:
    n = min(4, len(pages))
    g = Image.new('RGB', (810 * n, 1002 * ((len(pages) + n - 1) // n)))
    for i, p in enumerate(pages):
        g.paste(p, (810 * (i % n), 1002 * (i // n)))
    g.save(out + '/grid.png')
    print(len(pages), 'shots')
