"""source/digits.h: the ten digits and a full stop as cells of sand, out of the game's own stencil letters. The tank on the version tag
(source/spell.cpp) lets sand spell a version with them."""
import os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(__file__))
from font import glyph
H = 24
out = ['#pragma once', '// Written by tools/digits.py: which cells belong to a digit, a bit for each, from the left. The last one is a full stop.',
       '#include <cstdint>', f'constexpr int DIGIT_H = {H};', 'struct Digit { int w; uint32_t row[DIGIT_H]; };', 'constexpr Digit DIGITS[11] = {']
for ch in '0123456789.':
    a = np.asarray(glyph(ch, H, True), float)
    if a.max() > 1.5: a /= 255
    m = a > .5
    x = np.flatnonzero(m.any(0)); m = m[:, x[0]:x[-1] + 1]
    if ch == '.': m = np.zeros((H, 5), bool); m[H - 5:, :] = True; m[H - 5, [0, 4]] = m[H - 1, [0, 4]] = False
    y = np.flatnonzero(m.any(1)); m = m[y[0]:y[-1] + 1] if ch != '.' else m
    q = np.linspace(0, len(m) - 1, H).round().astype(int); m = m[q]
    if '-v' in sys.argv: print('\n'.join(''.join('#' if v else '.' for v in r) for r in m), '\n')
    out.append('    {%d, {%s}},' % (m.shape[1], ', '.join(hex(sum(1 << i for i, v in enumerate(r) if v)) for r in m)))
out.append('};')
open(os.path.join(os.path.dirname(__file__), '..', 'source', 'digits.h'), 'w').write('\n'.join(out) + '\n')
