"""The puzzles in the game, core/shelf.h, in the order they are played.

    python tools/shelf.py                 lists them
    python tools/shelf.py 9 12 25         puts these from core/puzzles.h at the end (numbers as on the sheet, from 1)
    python tools/shelf.py CODE            or one that was made somewhere else

The menu, the pipe, the counter on the main menu and the file with what is solved all go by this list. A puzzle is known by its code, so
the lines can be put in any order without anybody losing what they have solved."""
import re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
HEAD = '''#pragma once
// The puzzles in the game, in the order they are played: one line each, as many as you like. tools/shelf.py adds some; how one is written is in puzzle.h.
namespace sand {
inline constexpr const char* kShelf[] = {
'''
f = R / 'core/shelf.h'
have = re.findall(r'^    "([^"]+)"', f.read_text(), re.M) if f.exists() else []
pool = re.findall(r'\{"([^"]+)"', (R / 'core/puzzles.h').read_text())
for a in sys.argv[1:]:
    c = pool[int(a) - 1] if a.isdigit() and len(a) < 5 else a
    if not re.fullmatch(r'[.1-4]{60}[CEH]\d[1-5](\d\d.\d)+', c): sys.exit('not a puzzle: ' + a)
    if c in have: sys.exit('it is in the game already: ' + a)
    have.append(c)
if sys.argv[1:]:
    f.write_text(HEAD + ''.join('    "%s",\n' % c for c in have) + '};\ninline constexpr int SHELF = sizeof kShelf / sizeof *kShelf;\n}\n', newline='\n')
for i, c in enumerate(have, 1): print('%3d  %-9s %s' % (i, 'no. %d' % (pool.index(c) + 1) if c in pool else 'another', c))
