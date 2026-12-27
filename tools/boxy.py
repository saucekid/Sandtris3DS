"""Head parts shaped more like a console's: squarer than our own egg, and with the forehead as a piece of its own that lies over the
face. Caps that only fit our egg let the skin through on these. For the self-test build: write it as sandtris/parts-test.dat on the
emulator's SD card, look at `set start 1;set faces 11;set cap 6`, and take it away again.
A third word "open" also takes the crown off the face, so that only the forehead closes the head.
Usage: hairorder.py out.dat halves; boxy.py out.dat [exponent] [open]"""
import struct
import sys

import parts

path = sys.argv[1]
N = float(sys.argv[2]) if len(sys.argv) > 2 else 3.4
d = bytearray(open(path, 'rb').read())


def table(s):
    o = struct.unpack_from('<I', d, 4 + 4 * s)[0]
    n = struct.unpack_from('<H', d, o)[0]
    t = struct.unpack_from('<%dI' % (n + 1), d, o + 4)
    return o + 4 + 4 * (n + 1), n, t


def crown(b, at, most=52):
    for k in range(struct.unpack_from('<H', b, at)[0]):
        y = struct.unpack_from('<h', b, at + 10 + 16 * k)[0]
        struct.pack_into('<h', b, at + 10 + 16 * k, min(y, most * 256))


def square(b, at, grow=0.0):
    c = struct.unpack_from('<H', b, at)[0]
    for k in range(c):
        x, y, z = (v / 256 for v in struct.unpack_from('<3h', b, at + 8 + 16 * k))
        p = (x / parts.R, (y - parts.CY) / parts.R, z / parts.R)
        two, more = sum(v * v for v in p) ** .5, sum(abs(v) ** N for v in p) ** (1 / N)
        s = two / max(more, 1e-6) + grow / parts.R
        struct.pack_into('<3h', b, at + 8 + 16 * k, *[max(-32767, min(32767, round(v * 256))) for v in (x * s, (y - parts.CY) * s + parts.CY, z * s)])


for s, head in ((2, 36), (6, 0)):
    base, n, t = table(s)
    for i in range(n):
        if t[i] >> 22:
            continue
        a, e = t[i] & 0x3FFFFF, t[i + 1] & 0x3FFFFF
        if e > a:
            b = d[base + a:base + e]
            square(b, head)
            if s == 2 and len(sys.argv) > 3:
                crown(b, head)
            d[base + a:base + e] = b
# the forehead: the upper half of a head, for every hairstyle
p, n_, uv, idx = parts.surface(lambda u, v: parts.head_at(parts.FACES[0], (u - .5) * 360, 90 - v * 74), [k / 14 for k in range(15)], [.002, .2, .4, .6, .8, 1])
brow = bytearray(parts.mesh(p, n_, uv, idx))
square(brow, 0, 1.0)
n = table(3)[1]
sec = struct.pack('<HH', n, 0) + b''.join(struct.pack('<I', (1 << 22 | len(brow) if i else 0)) for i in range(n)) + struct.pack('<I', len(brow)) + bytes(brow)
while len(d) % 4:
    d.append(0)
struct.pack_into('<I', d, 4 + 4 * 3, len(d))
d += sec
open(path, 'wb').write(d)
