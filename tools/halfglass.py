"""Our own head parts with only the left half of every pair of glasses, once around the middle in a mirror, as the console may keep them.

halfglass.py out.dat: put it in the SD card as sandtris/parts-test.dat for the self-test build, and take it away again afterwards.
Odd kinds have two bytes a pixel (brightness, how solid), even ones two plain channels.
"""
import struct
import sys

sys.argv = [sys.argv[0], sys.argv[1], 'halves']
import hairorder as h  # noqa: E402
import parts  # noqa: E402

import numpy as np  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402


def half(kind):
    im = Image.new('RGBA', (512, 512))
    parts.glasses(kind)(ImageDraw.Draw(im), 512, 512)
    a = np.asarray(im.resize((64, 64), Image.BOX))[:, :32]
    out = bytearray(32 * 64 * 2)
    for y in range(64):
        for x in range(32):
            m = sum((x >> b & 1) << 2 * b | (y >> b & 1) << 2 * b + 1 for b in range(3))
            k = (y // 8 * 4 + x // 8) * 64 + m
            lum, al = int(a[y, x, 0]), int(a[y, x, 3])
            struct.pack_into('<H', out, k * 2, lum << 8 | al if kind % 2 else al << 8 | lum)
    return struct.pack('<2H4B', 32, 64, 1, 5 if kind % 2 else 6, 0, 0) + bytes(out)


h.secs[15] = [None] + [half(k) for k in range(1, 9)]
h.secs[4] = [parts.mesh([(-31, 25, 0), (31, 25, 0), (-31, -25, 0), (31, -25, 0)], [(0, 0, 1)] * 4, [(0, 0), (2, 0), (0, 1), (2, 1)], [0, 2, 1, 1, 2, 3])]
h.write()
