"""Draws a Mii on the PC from a parts file in the console's layout, the way source/mii.cpp does on the 3DS.

draw(mii, pose, size) -> RGBA picture. Used for the art preview and to check parts files by eye.
"""
import math
import os
import struct

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
SKIN = [(1, .827, .678), (1, .714, .42), (.87, .475, .259), (1, .667, .549), (.678, .318, .161), (.388, .173, .094)]
HAIRC = [(.118, .102, .094), (.251, .125, .063), (.361, .094, .039), (.486, .227, .078), (.471, .471, .502), (.306, .243, .063), (.533, .345, .094), (.816, .627, .29)]
EYEC = [(0, 0, 0), (.424, .439, .439), (.4, .235, .173), (.376, .369, .188), (.275, .329, .659), (.22, .439, .345)]
GLASS = [(.094, .094, .094), (.376, .219, .062), (.658, .062, .031), (.125, .188, .407), (.658, .376, 0), (.47, .439, .407)]
LIP = [(.847, .322, .031), (.941, .047, .031), (.961, .282, .282), (.941, .604, .455), (.549, .314, .251)]
LIPIN = [(.51, .188, .094), (.471, .047, .047), (.533, .125, .157), (.863, .471, .314), (.275, .118, .039)]
SHIRT = [(.824, .118, .078), (1, .431, .098), (1, .847, .125), (.471, .824, .125), (0, .471, .188), (.039, .282, .706), (.235, .667, .871),
         (.961, .353, .49), (.451, .157, .678), (.282, .22, .094), (.878, .878, .878), (.094, .094, .078)]
EYE_ROT = [3, 4, 4, 4, 3, 4, 4, 4, 3, 4, 4, 4, 4, 3, 3, 4, 4, 4, 3, 3, 4, 3, 4, 3, 3, 4, 3, 4, 4, 3, 4, 4, 4, 3, 3, 3, 4, 4, 3, 3, 3, 4, 4, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 3, 4, 4, 3, 4, 4]
BROW_ROT = [6, 6, 5, 7, 6, 7, 6, 7, 4, 7, 6, 8, 5, 5, 6, 6, 7, 7, 6, 6, 5, 6, 7, 5]

BASE = dict(face=0, skin=0, wrinkle=0, makeup=0, hair=33, hairc=1, eye=2, eyec=0, eyes=4, eyeys=3, eyerot=4, eyex=2, eyey=12, brow=6, browc=1, brows=4,
            browys=3, browrot=6, browx=2, browy=10, nose=1, noses=4, nosey=9, mouth=23, mouthc=0, mouths=4, mouthys=3, mouthy=13, must=0, musts=4, mustY=10, beard=0, glass=0, glassc=0,
            glasss=4, glassy=10, shirt=0)


class Parts:
    def __init__(self, path):
        self.d = open(path, 'rb').read()
        n, _ = struct.unpack_from('<2H', self.d)
        self.off = struct.unpack_from('<%dI' % n, self.d, 4)

    def item(self, s, i):
        o = self.off[s]
        n = struct.unpack_from('<H', self.d, o)[0]
        if not 0 <= i < n:
            return None
        base = o + 4 + 4 * (n + 1)
        at = lambda k: struct.unpack_from('<I', self.d, o + 4 + 4 * k)[0]
        if at(i) >> 22:
            i = (at(i) >> 22) - 1
        a, b = at(i) & 0x3fffff, at(i + 1) & 0x3fffff
        return base + a if b > a else None

    def mesh(self, s, i, prefix=0):
        p = self.item(s, i)
        if p is None:
            return None
        head = struct.unpack_from('<%df' % (prefix // 4), self.d, p)
        p += prefix
        C, N, T, _ = struct.unpack_from('<4H', self.d, p)
        if not C:
            return None
        k = 3 + (3 if N == C else 0) + (2 if T == C else 0)
        v = np.frombuffer(self.d, '<i2', C * k, p + 8).reshape(C, k).astype(float)
        q = p + 8 + C * k * 2
        nrm = v[:, 3:6] / 256
        if N == 1:
            nrm = np.tile(np.array(struct.unpack_from('<3h', self.d, q)) / 256, (C, 1))
            q += 6
        uv = v[:, -2:] / 8192 if T == C else np.zeros((C, 2))
        if T == 1:
            q += 4
        J = struct.unpack_from('<2H', self.d, q)[1]
        idx = np.frombuffer(self.d, 'u1', J, q + 4).reshape(-1, 3)
        return v[:, :3] / 256, nrm, uv, idx.astype(int), head

    def tex(self, s, i):
        p = self.item(s, i)
        if p is None:
            return None
        w, h, _, fmt = struct.unpack_from('<2H2B', self.d, p)
        assert fmt in (2, 10), 'only A4 and RGBA4 here; the game reads every format'
        if fmt == 2:
            b = np.frombuffer(self.d, 'u1', w * h // 2, p + 8)
            a = np.stack([b & 15, b >> 4], 1).ravel().astype('u2') | 0xF000
        else:
            a = np.frombuffer(self.d, '<u2', w * h, p + 8)
        y, x = np.mgrid[0:h, 0:w]
        m = sum(((x >> b & 1) << 2 * b) | ((y >> b & 1) << 2 * b + 1) for b in range(3))
        v = a[(y // 8 * (w // 8) + x // 8) * 64 + m]
        return np.stack([v >> 12, v >> 8 & 15, v >> 4 & 15, v & 15], -1) / 15.0


def sample(t, u, v):
    h, w = t.shape[:2]
    x, y = u * w - .5, v * h - .5
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = (x - x0)[..., None], (y - y0)[..., None]
    g = lambda yy, xx: t[np.clip(yy, 0, h - 1), np.clip(xx, 0, w - 1)]
    return (g(y0, x0) * (1 - fx) + g(y0, x0 + 1) * fx) * (1 - fy) + (g(y0 + 1, x0) * (1 - fx) + g(y0 + 1, x0 + 1) * fx) * fy


def over(dst, rgb, a):
    a = a[..., None]
    out = a + dst[..., 3:] * (1 - a)
    dst[..., :3] = np.where(out > 0, (rgb * a + dst[..., :3] * dst[..., 3:] * (1 - a)) / np.maximum(out, 1e-6), 0)
    dst[..., 3:] = out


def mask(P, m, res=256):
    """The features as a transparent sheet."""
    out = np.zeros((res, res, 4))
    yy, xx = (np.mgrid[0:res, 0:res] + .5) * 64 / res

    def put(t, x, y, w, h, deg, side, colour):
        if t is None:
            return
        # side -1: spreads to the left and is mirrored; 1: to the right; 0: centred
        dx, dy = (xx - x) / .88961464, (yy - y) / .9276675
        a = -math.radians(deg) * side
        rx, ry = dx * math.cos(a) + dy * math.sin(a), -dx * math.sin(a) + dy * math.cos(a)
        u = rx / w + .5 if side == 0 else 1 - rx / w * side
        v = ry / h + .5
        s = sample(t, u, v) * ((u > 0) & (u < 1) & (v > 0) & (v < 1))[..., None]
        al = s[..., 3]
        s = s / np.maximum(al, 1e-6)[..., None]
        over(out, np.clip(sum(s[..., k:k + 1] * np.array(colour[k]) for k in range(3)), 0, 1), al)

    size = lambda s, ys: (.4 * s + 1, (.4 * s + 1) * (.12 * ys + .64))
    ya = lambda p: p * 1.0760943 + 4.629278
    hc = HAIRC[m['browc']]
    k, ky = size(m['eyes'], m['eyeys'])
    for s in (-1, 1):
        put(P.tex(10, m['eye']), 32 + s * m['eyex'] * .88961464, ya(m['eyey']) + 13.822246, 5.34375 * k, 4.5 * ky, ((m['eyerot'] + 32 - EYE_ROT[m['eye']]) % 32) * 11.25, s,
            ((0, 0, 0), (1, 1, 1), EYEC[m['eyec']]))
    k, ky = size(m['brows'], m['browys'])
    for s in (-1, 1):
        put(P.tex(11, m['brow']), 32 + s * m['browx'] * .88961464, ya(m['browy']) + 11.920528, 5.0625 * k, 4.5 * ky, ((m['browrot'] + 32 - BROW_ROT[m['brow']]) % 32) * 11.25, s, [hc] * 3)
    k, ky = size(m['mouths'], m['mouthys'])
    put(P.tex(17, m['mouth']), 32, ya(m['mouthy']) + 24.629572, 6.1875 * k, 4.5 * ky, 0, 0, (LIP[m['mouthc']], LIPIN[m['mouthc']], (1, 1, 1)))
    if m['must']:
        for s in (-1, 1):
            put(P.tex(18, m['must']), 32, m['mustY'] * 1.0760943 + 31.763554, 4.5 * (.4 * m['musts'] + 1), 9 * (.4 * m['musts'] + 1), 0, s, [hc] * 3)
    return out


def rot(yaw=0, pitch=0, roll=0):
    a, b, c = map(math.radians, (yaw, pitch, roll))
    Y = np.array([[math.cos(a), 0, math.sin(a)], [0, 1, 0], [-math.sin(a), 0, math.cos(a)]])
    X = np.array([[1, 0, 0], [0, math.cos(b), -math.sin(b)], [0, math.sin(b), math.cos(b)]])
    Z = np.array([[math.cos(c), -math.sin(c), 0], [math.sin(c), math.cos(c), 0], [0, 0, 1]])
    return Z @ Y @ X


def lathe(profile, n=14, sx=1, sz=1):
    """profile: (radius, y) from the top down."""
    pos, nrm, idx = [], [], []
    for j, (r, y) in enumerate(profile):
        r0, y0 = profile[max(0, j - 1)]
        r1, y1 = profile[min(len(profile) - 1, j + 1)]
        ny = (r1 - r0)
        nr = (y0 - y1)
        for i in range(n):
            a = 2 * math.pi * i / (n - 1)
            pos.append((r * sx * math.sin(a), y, r * sz * math.cos(a)))
            q = np.array((nr * math.sin(a), ny, nr * math.cos(a)))
            nrm.append(q / max(np.linalg.norm(q), 1e-6))
    for j in range(len(profile) - 1):
        for i in range(n - 1):
            a, c = j * n + i, (j + 1) * n + i
            idx += [(a, c, a + 1), (a + 1, c, c + 1)]
    return np.array(pos), np.array(nrm), np.zeros((len(pos), 2)), np.array(idx), ()


def limb(a, b, ra, rb):
    a, b = np.array(a, float), np.array(b, float)
    L = np.linalg.norm(b - a)
    prof = [(ra * math.sin(t), L + ra * math.cos(t)) for t in np.linspace(.01, math.pi / 2, 4)] + [(rb * math.cos(t), -rb * math.sin(t)) for t in np.linspace(0, math.pi / 2 - .01, 4)]
    p, n, u, i, _ = lathe(prof, 9)
    y = (a - b) / L
    x = np.cross(y, (0, 0, 1.0)); x /= np.linalg.norm(x)
    M = np.stack([x, y, np.cross(x, y)], 1)
    return p @ M.T + b, n @ M.T, u, i, ()


# A pose: head turn, then shoulder->hand and hip->foot ends for both sides, and a lean.
POSES = {
    'stand': dict(head=(-16, 3, 5), hands=((-22, -37, 9), (28, -31, 2)), feet=((-7, -78, 5), (13, -77, -1)), up=0, lean=2.5),
    'cheer': dict(head=(9, -18, 11), hands=((-36, 18, 8), (27, 37, 4)), feet=((-7, -74, 0), (25, -60, 12)), up=8, lean=-5),
    'look': dict(head=(-8, -27, -7), hands=((-28, -30, 4), (15, 14, 21)), feet=((-13, -78, 6), (8, -78, 0)), up=0, lean=-2),
    'brace': dict(head=(15, 13, -14), hands=((-12, 27, 23), (24, 16, 20)), feet=((-19, -75, 6), (9, -78, -5)), up=-4, lean=5),
    'point': dict(head=(28, -3, 8), hands=((-17, -29, 15), (42, 4, 13)), feet=((-15, -78, 0), (10, -77, 7)), up=0, lean=-4),
    'smug': dict(head=(-20, -7, -9), hands=((-20, -33, 13), (19, -30, 14)), feet=((-13, -78, 6), (8, -78, 0)), up=0, lean=-3),
}


def draw(P, mii, pose='stand', size=120, body=True, ss=3):
    """size: height of the picture in pixels; the whole figure is about 150 units, the head alone about 78."""
    m = {**BASE, **mii}
    q = POSES[pose]
    n = size * ss
    wide = int(n * (.86 if body else 1.0))
    img = np.zeros((n, wide, 4))
    zb = np.full((n, wide), -1e9)
    k = n / (158 if body else 80)
    ox, oy = wide / 2, n - (88 if body else 6) * k if body else n - 8 * k
    light = np.array([-.42, .68, .6]); light /= np.linalg.norm(light)

    def raster(mesh, colour, tex=None, R=np.eye(3), t=(0, 0, 0), s=1.0, bias=0, shine=.0, lit=True):
        if mesh is None:
            return
        pos, nrm, uv, idx = mesh[:4]
        s = np.broadcast_to(np.array(s, float), (3,))
        p = (pos * s) @ R.T + np.array(t)
        nn = nrm * np.sign(s) @ R.T
        x, y, z = ox + p[:, 0] * k, oy - p[:, 1] * k, p[:, 2] + bias
        for a, b, c in idx:
            x0, x1, x2, y0, y1, y2 = x[a], x[b], x[c], y[a], y[b], y[c]
            det = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
            if abs(det) < 1e-9 or (det > 0) != (s[0] < 0):
                continue
            ax, bx = max(0, int(min(x0, x1, x2))), min(wide, int(max(x0, x1, x2)) + 2)
            ay, by = max(0, int(min(y0, y1, y2))), min(n, int(max(y0, y1, y2)) + 2)
            if ax >= bx or ay >= by:
                continue
            Y, X = np.mgrid[ay:by, ax:bx] + .5
            w1 = ((X - x0) * (y2 - y0) - (x2 - x0) * (Y - y0)) / det
            w2 = ((x1 - x0) * (Y - y0) - (X - x0) * (y1 - y0)) / det
            w0 = 1 - w1 - w2
            Z = w0 * z[a] + w1 * z[b] + w2 * z[c]
            on = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4) & (Z > zb[ay:by, ax:bx])
            if not on.any():
                continue
            N = w0[..., None] * nn[a] + w1[..., None] * nn[b] + w2[..., None] * nn[c]
            N /= np.maximum(np.linalg.norm(N, axis=-1, keepdims=True), 1e-6)
            col = np.broadcast_to(np.array(colour, float), X.shape + (3,))
            al = np.ones(X.shape)
            if tex is not None:
                U = w0[..., None] * uv[a] + w1[..., None] * uv[b] + w2[..., None] * uv[c]
                tx = sample(tex, U[..., 0], 1 - U[..., 1])
                col, al = tx[..., :3], tx[..., 3]
            if lit:
                d = np.clip(N @ light * .5 + .5, 0, 1)
                f = .56 + .5 * d ** 1.3
                rim = np.clip(1 - N[..., 2], 0, 1) ** 3 * np.clip(N[..., 1] + .3, 0, 1) * .3
                h = np.array(light) + (0, 0, 1); h /= np.linalg.norm(h)
                sp = np.clip(N @ h, 0, 1) ** 28 * shine
                col = np.clip(col * f[..., None] * (1, .985, .97) + rim[..., None] * (.7, .95, .95) + sp[..., None], 0, 1)
            al = al * on
            over(img[ay:by, ax:bx], col, al)
            if tex is None:
                zb[ay:by, ax:bx][on] = Z[on]

    skin, shirt = np.array(SKIN[m['skin']]), np.array(SHIRT[m['shirt']])
    if body:
        up, lean = q['up'], q['lean']
        T = rot(0, 0, lean)                                  # the hips stay, the shoulders go with the mood
        hip = np.array((0, up - 40, 0.))
        torso = [(.5, 0), (7, -1), (12, -5), (14.5, -13), (15.5, -24), (17, -36), (17.5, -41), (15, -43)]
        raster(lathe(torso, 18, 1, .8), shirt, R=T, t=hip - T @ np.array((0, -40, 0.)), shine=.08)
        dark = np.array((.24, .27, .33))
        for s, hand, foot in zip((-1, 1), q['hands'], q['feet']):
            raster(limb((s * 7.5, up - 38, 0), (foot[0], foot[1] + up + 5, foot[2]), 8, 6), dark)
            raster(limb((foot[0], foot[1] + up + 1, foot[2] - 2), (foot[0] * 1.08, foot[1] + up, foot[2] + 8), 6, 6), (.17, .19, .24))
            sh = hip + T @ np.array((s * 12, 32, 0.))
            h = np.array(hand, float) + (0, up, 0)
            raster(limb(sh, sh + (h - sh) * .82, 5.4, 4.4), shirt, shine=.08)
            raster(limb(sh + (h - sh) * .9, h, 5.2, 6), shirt, shine=.1)
    R = rot(*q['head']) if body else rot(-12, 2, 0)
    at = hip + T @ np.array((0, 39, 0.)) if body else np.array((0, -1, 0.))
    face = P.mesh(2, m['face'], 36)
    hair0, nose0 = np.array(face[4][0:3]), np.array(face[4][3:6])
    raster(face, skin, R=R, t=at, shine=.12)
    for i, col in ((14, m['makeup']), (13, m['wrinkle'])):
        t = P.tex(i, col)
        if t is not None:
            raster(face, skin, t, R, at, bias=.05)
    raster(P.mesh(5, m['hair'], 72), np.array(HAIRC[m['hairc']]) * .8 + .1, R=R, t=at + R @ hair0, shine=.3)
    if m['beard']:
        raster(P.mesh(0, m['beard']), np.array(HAIRC[m['hairc']]) * .8 + .1, R=R, t=at + R @ np.array(face[4][6:9]), shine=.2)
    fm = P.mesh(6, m['face'])
    raster(fm, skin, mask(P, m), R, at, bias=.3, lit=False)
    raster(P.mesh(8, m['nose']), skin, R=R, t=at + R @ (nose0 + (0, (m['nosey'] - 8) * -1.5, 0)), s=.175 * m['noses'] + .4, shine=.15)
    if m['glass']:
        t = P.tex(15, m['glass']).copy()
        t[..., :3] = np.where(t[..., 3:] > .9, 1, t[..., :3]) * np.array(GLASS[m['glassc']])
        raster(P.mesh(4, 0), skin, t, R, at + R @ (nose0 + (0, (m['glassy'] - 11) * -1.5 + 5, 2)), .15 * m['glasss'] + .4, bias=4, lit=False)
    a = img.reshape(size, ss, wide // ss, ss, 4) if wide % ss == 0 else img[:, :wide - wide % ss].reshape(size, ss, wide // ss, ss, 4)
    al = a[..., 3:].mean((1, 3))
    return np.concatenate([(a[..., :3] * a[..., 3:]).mean((1, 3)) / np.maximum(al, 1e-6), al], -1)


CAST = {
    'you': dict(hair=33, hairc=1, eye=2, mouth=23, shirt=0),
    'rival': dict(face=5, hair=12, hairc=3, eye=4, mouth=23, brow=0, browc=3, skin=1, shirt=5, makeup=1),
    'third': dict(face=2, hair=31, hairc=0, eye=60, mouth=36, glass=4, glassc=2, skin=4, shirt=2),
}

if __name__ == '__main__':
    import sys
    from PIL import Image
    P = Parts(sys.argv[2] if len(sys.argv) > 2 else HERE + '/../romfs/parts.dat')
    row = [draw(P, CAST['you'], p, 200) for p in POSES] + [draw(P, CAST['rival'], 'stand', 200), draw(P, CAST['third'], 'point', 200)]
    heads = [draw(P, dict(hair=h, hairc=h % 8, eye=h % 62, mouth=h % 37, face=h % 12), size=130, body=False) for h in range(3, 90, 9)]
    W = max(sum(a.shape[1] for a in r) for r in (row, heads))
    im = np.zeros((330, W, 3)) + (.32, .68, .68)
    for y, r in ((0, row), (200, heads)):
        x = 0
        for a in r:
            s = im[y:y + a.shape[0], x:x + a.shape[1]]
            s[:] = s * (1 - a[..., 3:]) + a[..., :3] * a[..., 3:]
            x += a.shape[1]
    Image.fromarray((im * 255).astype('uint8')).save(sys.argv[1])
