"""Writes what a GitHub release of the game needs beside the two builds: the signed note the game looks for (core/release.h).

    python tools/release.py --key FILE [--out DIR] [--at URL] "NOTE" "NOTE"
    python tools/release.py --key FILE --public            core/release_key.h, once, or when the key is a new one

Reads sandtris.cia and sandtris.3dsx in this folder and the version in the Makefile. Upload the files of DIR to the release with the tag
of that version, all but scan.md, which goes under the change log there. The key is an RSA key of 2048 bits (openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:2048); it stays out of the
repository. Whoever has it can put anything on every console that updates, and without it no update will ever be accepted again.
"""
import argparse
import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys

import qr

HERE = os.path.dirname(os.path.abspath(__file__)) + '/../'
AT = 'https://github.com/saucekid/Sandtris3DS/releases/download/v%s/'


def openssl(*a, data=None):
    return subprocess.run([shutil.which('openssl') or 'C:/Program Files/Git/usr/bin/openssl.exe', *a], input=data, check=True, capture_output=True).stdout


def modulus(key):
    n = bytes.fromhex(openssl('rsa', '-in', key, '-noout', '-modulus').decode().strip().split('=')[1])
    assert len(n) == 256, 'the key must have 2048 bits'
    return n


def note(version, files, notes, key):
    """files: {'cia': (bytes, address), '3dsx': ...}"""
    s = 'sandtris release 2\nversion %s\n' % version
    for k in ('cia', '3dsx'):
        d, at = files[k]
        s += '%s %d %s %s\n' % (k, len(d), hashlib.sha256(d).hexdigest(), at)
    for n in notes:
        assert 0 < len(n) <= 28 and n.isascii(), 'a note has at most 28 characters: ' + n
        s += 'note %s\n' % n
    assert len(notes) <= 3
    return s.encode() + b'sign ' + openssl('dgst', '-sha256', '-sign', key, data=s.encode()).hex().encode() + b'\n'


def title(cia):
    up = lambda n: (n + 63) & ~63
    h, _, _, cert, tik = struct.unpack_from('<IHHII', cia, 0)
    return cia[up(h) + up(cert) + up(tik) + 0x18C:][:8].hex()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--key', required=True)
    ap.add_argument('--public', action='store_true')
    ap.add_argument('--out', default=HERE + 'build/release')
    ap.add_argument('--at')
    ap.add_argument('notes', nargs='*')
    a = ap.parse_args()
    if a.public:
        n = modulus(a.key)
        rows = '\n'.join('    ' + ' '.join('0x%02x,' % b for b in n[k:k + 16]) for k in range(0, 256, 16))
        with open(HERE + 'core/release_key.h', 'w', newline='\n') as f:
            f.write('#pragma once\n// The public half of the key that signs releases (tools/release.py writes this file).\n#include <cstdint>\nnamespace release {\nconstexpr uint8_t OURS[256] = {\n%s\n};\n}\n' % rows)
        return
    version = re.search(r'^VERSION\s*:=\s*(\S+)', open(HERE + 'Makefile').read(), re.M)[1]
    at = a.at or AT % version
    d = {k: open(HERE + 'sandtris.' + k, 'rb').read() for k in ('cia', '3dsx')}
    want = '00040000%08x' % (int(re.search(r'^ID\s*\?=\s*(\S+)', open(HERE + 'Makefile').read(), re.M)[1], 16) << 8)
    assert title(d['cia']) == want, 'sandtris.cia is not the game: ' + title(d['cia'])
    assert d['3dsx'][:4] == b'3DSX'
    for k in d:
        assert version.encode() in d['3dsx'], 'the builds are of another version'
    os.makedirs(a.out, exist_ok=True)
    for k in d:
        shutil.copy(HERE + 'sandtris.' + k, a.out)
    with open(a.out + '/sandtris.txt', 'wb') as f:
        f.write(note(version, {k: (d[k], at + 'sandtris.' + k) for k in d}, a.notes, a.key))
    qr.picture().save(a.out + '/scan-to-download.png', optimize=True)       # always leads to the newest release
    with open(a.out + '/scan.md', 'w', newline='\n') as f:                    # goes under the change log on the release's page
        f.write('\n<img src="%sscan-to-download.png" alt="QR code: scan it with FBI to install the newest version" width="260">\n\nIn FBI: Remote Install, then Scan QR Code.\n' % at)
    print('release %s in %s' % (version, os.path.normpath(a.out)))
    print(open(a.out + '/sandtris.txt').read()[:-520])


if __name__ == '__main__':
    sys.exit(main())
