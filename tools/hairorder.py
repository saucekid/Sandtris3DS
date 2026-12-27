"""Our own head parts in the order the console's may have, to try MiiParts::order() in the self-test build (source/mii.cpp).

hairorder.py out.dat pairs|halves [second]: every hairstyle twice, once pressed flat for under a hat; every fifth style gets a cap.
Put out.dat in the SD card as sandtris/parts-test.dat, and take it away again afterwards.
"""
import os
import struct
import sys

import parts
from PIL import Image  # noqa: F401  (parts needs it, too)

N = 132
d = open(os.path.join(os.path.dirname(__file__), '../romfs/parts.dat'), 'rb').read()


def items(s):
    o = struct.unpack_from('<I', d, 4 + 4 * s)[0]
    n = struct.unpack_from('<H', d, o)[0]
    t = struct.unpack_from('<%dI' % (n + 1), d, o + 4)
    base = o + 4 + 4 * (n + 1)
    out = []
    for i in range(n):
        k = (t[i] >> 22) - 1 if t[i] >> 22 else i
        out.append(d[base + (t[k] & 0x3FFFFF):base + (t[k + 1] & 0x3FFFFF)] or None)
    return out


def flat(b):                    # nothing of it above the brow
    b = bytearray(b)
    c, n, t = struct.unpack_from('<3H', b, 72)
    size = 6 + 6 * (n == c) + 4 * (t == c)
    for k in range(c):
        y = struct.unpack_from('<h', b, 80 + size * k + 2)[0]
        struct.pack_into('<h', b, 80 + size * k + 2, min(y, 40 * 256))
    return bytes(b)


secs = [items(s) for s in range(20)]
hair = [secs[5][i] for i in range(N)]
hat = next(b for b in secs[1] if b)
cap = [hat if i % 5 == 2 else None for i in range(N)]
bent = [flat(b) if b else None for b in hair]
swap = len(sys.argv) > 3
one, two = (bent, hair) if swap else (hair, bent)
c1, c2 = ([None] * N, cap) if swap else (cap, [None] * N)
mixed = (lambda a, b: [q for p in zip(a, b) for q in p]) if sys.argv[2] == 'pairs' else (lambda a, b: a + b)
secs[5], secs[1] = mixed(one, two), mixed(c1, c2)
secs[9] = [parts.tex(32, 32, lambda q, w, h: parts.el(q, w, h, .5, .5, .5, .5, parts.RED), True) if c else None for c in cap]


def packed(it):                 # the same content only once
    seen, out = {}, []
    for i, b in enumerate(it):
        if b is not None and b in seen:
            out.append(seen[b])
        else:
            if b is not None:
                seen[b] = i
            out.append(b)
    return out


def write():
    head, body, at = b'', b'', 84
    for it in secs:
        b = parts.section(packed(it))
        head += struct.pack('<I', at + len(body))
        body += b + b'\0' * (-len(b) % 4)
    open(sys.argv[1], 'wb').write(struct.pack('<2H', 20, 0x509) + head + body)


if __name__ == '__main__':
    write()
