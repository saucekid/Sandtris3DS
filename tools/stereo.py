"""Left eye in red over right eye in cyan, so a wrong depth shows as a wide fringe: stereo.py out.png name... (from name-l and name-r)"""
import sys
from PIL import Image
out, names = sys.argv[1], sys.argv[2:]
g = Image.new('RGB', (800 * min(2, len(names)), 480 * ((len(names) + 1) // 2)))
for i, n in enumerate(names):
    l, r = (Image.open(f'build/shots/{n}-{e}.png').crop((0, 0, 800, 480)) for e in 'lr')
    g.paste(Image.merge('RGB', (l.split()[0], r.split()[1], r.split()[2])), (i % 2 * 800, i // 2 * 480))
g.save(out)
