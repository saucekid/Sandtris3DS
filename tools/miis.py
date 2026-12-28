"""The pool's regulars, written as real Mii data: 92 bytes each, laid out as 3dbrew.org/wiki/Mii documents it.

They are our own inventions. They go through the same reader as a Mii from the console, so they also test it: between
them they use every feature a Mii can have. Writes romfs/miis.bin.
"""
import os
import struct

ROMFS = os.path.dirname(os.path.abspath(__file__)) + '/../romfs/'
BASE = dict(face=0, skin=0, wrinkle=0, makeup=0, hair=33, hairc=1, flip=0, eye=2, eyec=0, eyes=4, eyeys=3, eyerot=4, eyex=2, eyey=12, brow=6, browc=1, brows=4,
            browys=3, browrot=6, browx=2, browy=10, nose=1, noses=4, nosey=9, mouth=23, mouthc=0, mouths=4, mouthys=3, mouthy=13, must=0, musts=4, musty=10,
            beard=0, beardc=0, glass=0, glassc=0, glasss=4, glassy=10, mole=0, moles=4, molex=2, moley=20, shirt=0, tall=64, wide=64)
CAST = [
    ('PADDLER', dict(face=5, hair=12, hairc=3, eye=4, skin=1, shirt=5, makeup=1, brow=0, browc=3, mouth=19, tall=46, wide=70)),
    ('SWIMMER', dict(face=3, hair=33, hairc=0, eye=2, eyes=4, brow=12, browc=0, brows=4, nose=14, noses=4, mouth=15, mouths=5, skin=2, shirt=6, tall=72, wide=40)),
    ('CHAMPION', dict(face=2, hair=31, hairc=0, eye=60, mouth=22, mouths=5, glass=3, glassc=2, skin=4, shirt=2, tall=74, wide=88)),
    ('NEW', dict()),
    ('TILDA', dict(face=8, hair=18, hairc=4, eye=8, skin=3, shirt=7, wrinkle=1, brow=9, browc=4, glass=4, glassc=5, tall=30, wide=84, mouth=21)),
    ('BRUNO', dict(face=10, hair=30, eye=17, skin=2, shirt=4, beard=3, beardc=1, must=2, musts=5, brow=1, browc=1, brows=5, tall=104, wide=112)),
    ('IKE', dict(face=3, hair=2, hairc=7, eye=14, skin=5, shirt=1, mouth=14, tall=10, wide=36, eyes=5, eyex=3)),
    ('ODA', dict(face=7, hair=50, hairc=2, eye=7, skin=1, shirt=8, beard=1, beardc=2, tall=64, wide=20, mouths=6)),
    ('PETRA', dict(face=1, hair=60, hairc=5, eye=30, eyec=4, mouth=9, skin=0, shirt=6, makeup=1, mole=1, molex=12, moley=18, moles=6, tall=84, wide=60)),
    ('GUS', dict(face=11, hair=90, hairc=4, eye=26, skin=3, shirt=10, must=1, musts=6, musty=11, beardc=4, glass=8, tall=52, wide=127)),
]


def pack(name, look):
    m = dict(BASE, **look)
    b = bytearray(92)
    b[0], b[1], b[3] = 3, 1, 3 << 4
    struct.pack_into('<IIII', b, 4, 0x53414E44, 0x54524953, 0x80000000 | sum(map(ord, name)), 0)      # an id nobody's console has
    struct.pack_into('<H', b, 0x18, m['shirt'] << 10)
    b[0x1A:0x1A + 20] = name.encode('utf-16le').ljust(20, b'\0')
    b[0x2E], b[0x2F] = m['tall'], m['wide']
    b[0x30], b[0x31], b[0x32], b[0x33] = m['face'] << 1 | m['skin'] << 5, m['wrinkle'] | m['makeup'] << 4, m['hair'], m['hairc'] | m['flip'] << 3
    struct.pack_into('<I', b, 0x34, m['eye'] | m['eyec'] << 6 | m['eyes'] << 9 | m['eyeys'] << 13 | m['eyerot'] << 16 | m['eyex'] << 21 | m['eyey'] << 25)
    struct.pack_into('<I', b, 0x38, m['brow'] | m['browc'] << 5 | m['brows'] << 8 | m['browys'] << 12 | m['browrot'] << 16 | m['browx'] << 21 | m['browy'] << 25)
    struct.pack_into('<8H', b, 0x3C, m['nose'] | m['noses'] << 5 | m['nosey'] << 9, m['mouth'] | m['mouthc'] << 6 | m['mouths'] << 9 | m['mouthys'] << 13,
                     m['mouthy'] | m['must'] << 5, m['beard'] | m['beardc'] << 3 | m['musts'] << 6 | m['musty'] << 10,
                     m['glass'] | m['glassc'] << 4 | m['glasss'] << 7 | m['glassy'] << 11, m['mole'] | m['moles'] << 1 | m['molex'] << 5 | m['moley'] << 10, 0, 0)
    b[0x48:0x5C] = 'SANDTRIS'.encode('utf-16le').ljust(20, b'\0')
    return bytes(b)


if __name__ == '__main__':
    with open(ROMFS + 'miis.bin', 'wb') as f:
        for who in CAST:
            f.write(pack(*who))
    # the picker's own default Mii, as the emulator hands it out, must come out of the same rules
    got = pack('Citra', {})[0x34:0x48].hex(' ')
    assert got == '02 68 44 18 26 34 46 14 81 12 17 68 0d 00 00 29 00 52 48 50', got
    print(len(CAST), 'miis')
