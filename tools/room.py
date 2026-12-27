"""The swimming pool itself: a tiled room traced per pixel, so every backdrop shares one light.

Sun comes through a row of windows in the left wall and lies in patches on the tile; glazed tile reflects; corners are
dark; at night the round lamps in the walls take over. Baked to flat pictures here, the 3DS only draws the result.
"""
import math

import numpy as np

# ambient, sun, window seen directly, lamp strength, sun direction (the way it travels)
HOURS = {                                                    # an even, friendly light: the sand is what should stand out
    'day': dict(amb=(.86, .97, .96), sun=(.26, .24, .17), sky=(1.5, 1.6, 1.5), lamp=0.0, to=(.72, -.62, .32)),
    'evening': dict(amb=(1.16, .90, .92), sun=(.60, .26, .06), sky=(1.7, 1.25, .85), lamp=.05, to=(.86, -.36, .36)),
    'night': dict(amb=(.56, .68, .90), sun=(.04, .06, .10), sky=(.45, .6, .95), lamp=.35, to=(.7, -.65, .3)),
}
MINT, DEEP, NAVY, CREAM = (.40, .83, .79), (.05, .30, .38), (.03, .19, .27), (.93, .96, .90)


def cloud(u, v, seed):
    """Soft blotches, -1..1, for dirt and damp."""
    t = np.random.default_rng(seed).uniform(-1, 1, (64, 64))
    out = np.zeros(np.shape(u))
    for k, amp in ((1, .55), (2.3, .3), (5.1, .2)):
        a, b = u * k, v * k
        i, j = np.floor(a).astype(int), np.floor(b).astype(int)
        f, g = a - i, b - j
        f, g = f * f * (3 - 2 * f), g * g * (3 - 2 * g)
        q = lambda x, y: t[x % 64, y % 64]
        out = out + amp * ((q(i, j) * (1 - f) + q(i + 1, j) * f) * (1 - g) + (q(i, j + 1) * (1 - f) + q(i + 1, j + 1) * f) * g)
    return out


class Room:
    def __init__(self, x0, x1, y1, z1, hour='day', tile=.5, seed=1, windows=(2.6, 4.4, 2.2), lamps=(), floor=MINT, wall=MINT, water=None, lanes=(), gloss=1.0, y0=0.0, ao=.4, wear=.3, drips=()):
        self.b = (x0, x1, y0, y1, z1)
        self.hour, self.tile, self.win, self.lamps = HOURS[hour], tile, windows, lamps
        self.wear, self.drips, self.seed = wear, drips, seed
        self.floor, self.wall, self.water, self.lanes, self.gloss, self.ao = floor, wall, water, lanes, gloss, ao
        r = np.random.default_rng(seed)
        self.n = r.normal(0, 1, (4, 97, 89))
        self.fate = r.random((97, 89))                       # what the years did to each tile
        self.off = r.uniform(-1, 1, (4, 97, 89))

    def hit(self, o, d):
        x0, x1, y0, y1, z1 = self.b
        best = np.full(d.shape[:2], 1e9)
        side = np.zeros(d.shape[:2], int)
        for k, (ax, at) in enumerate(((0, x0), (0, x1), (1, y0), (1, y1), (2, z1))):
            with np.errstate(divide='ignore', invalid='ignore'):
                t = (at - o[..., ax]) / d[..., ax]
            ok = (t > 1e-3) & (t < best)
            best = np.where(ok, t, best)
            side = np.where(ok, k, side)
        return o + d * best[..., None], side

    def pane(self, y, z):
        a, b, pitch = self.win
        q = (z / pitch) % 1
        v = (y - a) / (b - a)
        return (v > 0) & (v < 1) & (q > .1) & (q < .9) & (abs(q - .5) > .02) & (abs(v - .55) > .02)

    def shade(self, p, side, fine=True):
        x0, x1, y0, y1, z1 = self.b
        x, y, z = p[..., 0], p[..., 1], p[..., 2]
        N = np.array([(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, -1)], float)[side]
        u = np.where(side < 2, z, x)
        v = np.where((side == 2) | (side == 3), z, y)
        tu, tv = np.floor(u / self.tile), np.floor(v / self.tile)
        fu, fv = u / self.tile - tu, v / self.tile - tv
        iu, iv = (tu.astype(int) + side * 31) % 97, tv.astype(int) % 89
        col = np.where((side == 2)[..., None], self.floor, self.wall) * np.ones(p.shape)
        if self.water:                                                   # tide band: where the water used to stand
            col = np.where(((side != 2) & (y < self.water))[..., None], np.array(self.wall) * (.74, .86, .92), col)
            band = (side != 2) & (tv == math.floor(self.water / self.tile))
            chk = (tu + tv) % 2 == 0
            col = np.where(band[..., None], np.where(chk[..., None], CREAM, (.10, .36, .55)), col)
        for lx, lw in self.lanes:
            col = np.where(((side == 2) & (abs(x - lx) < lw))[..., None], np.array(NAVY) * 1.6, col)
        if fine:
            col = col * (1 + .04 * self.n[0][iu, iv])[..., None]
            w, fate, o = self.wear, self.fate[iu, iv], self.off[:, iu, iv]
            other = fate < .055 * w                              # replaced from a different batch, twice
            col = np.where(other[..., None], np.where((o[3] > 0)[..., None], np.array(self.wall) * 1.14, np.array(self.wall) * (.62, .84, .98)), col)
            crack = (fate > .055) & (fate < .055 + .05 * w)
            bend = .5 + o[0] * .25 + (fu - .5) * o[1] * 1.4 + .07 * np.sin(fu * 9 + o[2] * 5) + .04 * np.sign(np.sin(fu * 21 + o[3] * 9))
            col = np.where((crack & (abs(fv - bend) < .035))[..., None], col * .34, col)
            col = np.where((crack & (fv - bend > .035) & (fv - bend < .09))[..., None], col * 1.14, col)
            cu, cv = np.where(o[0] > 0, 1 - fu, fu), np.where(o[1] > 0, 1 - fv, fv)
            chip = (fate > .2) & (fate < .2 + .02 * w) & (cu + cv * (1 + .5 * o[2]) + .05 * np.sin(cu * 40) < .34)
            gone = np.zeros(fate.shape, bool)
            rough = cloud(u * 7, v * 7, 5)
            clay = np.array((.50, .47, .40)) * (.72 + .3 * rough)[..., None]
            clay = clay * np.where(gone & ((fu < .14) | (fv > .84)), .5, 1)[..., None]      # it sits deeper than its neighbours
            self.bare = gone | chip
            col = np.where(self.bare[..., None], clay, col)
            dirt = cloud(u * .55 + side * 9, v * .55, self.seed + 40)
            low = np.where(side == 2, 0, np.exp(-np.maximum(y - y0, 0) / .7))
            col = col * (1 - w * np.clip(.05 + .15 * dirt + .22 * low * (.6 + dirt), 0, .5)[..., None] * np.array((.7, .9, 1.15)))
            for dx, dy, long in self.drips:                      # rust runs down from whatever is bolted there
                for k in range(3):
                    cx = dx + (k - 1) * .13 + .03 * np.sin(y * 5 + k)
                    run = long * (1 - .3 * k)
                    a = (side == 4) & (y < dy) & (y > dy - run)
                    a = a * np.clip(1 - abs(x - cx) / (.05 + .03 * k), 0, 1) * (1 - np.clip((dy - y) / run, 0, 1)) ** .6
                    col = col * (1 - .75 * a[..., None]) + np.array((.50, .22, .08)) * (.75 * a[..., None])
        # one light a tile: a wall of glazed squares, no airbrushed gradients
        su, sv = (tu + .5) * self.tile, (tv + .5) * self.tile
        x, z = np.where(side < 2, x, su), np.where(side < 2, su, np.where((side == 2) | (side == 3), sv, z))
        y = np.where((side == 2) | (side == 3), y, sv)
        light = np.array(self.hour['amb']) * np.ones(p.shape) * np.array([.84, .92, 1.02, .8, .9])[side][..., None]
        occ = np.ones(x.shape)
        for d, own in ((x - x0, side == 0), (x1 - x, side == 1), (y - y0, side == 2), (z1 - z, side == 4)):
            occ *= np.where(own, 1, 1 - self.ao * .55 * np.exp(-np.maximum(d, 0) / (.09 * (y1 - y0))) - self.ao * .2 * np.exp(-np.maximum(d, 0) / (.4 * (y1 - y0))))
        light = light * occ[..., None]
        to = np.array(self.hour['to'])
        s = (x - x0) / to[0]
        qy, qz = y - to[1] * s, z - to[2] * s
        soft = sum(self.pane(qy + a * .02 * s, qz + b * .02 * s) for a in (-1, 0, 1) for b in (-1, 0, 1)) / 9.0
        nl = np.clip(-(N @ to), 0, 1)
        light = light + (soft * nl * (side != 0))[..., None] * np.array(self.hour['sun']) * 1.5
        for lx, ly, lz, r in self.lamps:
            L = np.stack([lx - x, ly - y, lz - z], -1)
            dist = np.linalg.norm(L, axis=-1)
            k = np.clip((N * L).sum(-1) / np.maximum(dist, .01) * .7 + .3, 0, 1) / (1 + (dist / 1.5) ** 2)
            light = light + (k * self.hour['lamp'])[..., None] * np.array((1.0, 1.35, 1.15)) * 1.5
        glow = (soft * nl * (side != 0) * occ)[..., None] * np.array(self.hour['sun']) * np.array((.42, .22, .04))
        col = col * light + glow                                 # low sun sits on the glaze, so it stays warm on green tile
        if fine:
            lip = np.where((fu < .1) | (fv > .9), 1.10, np.where((fu > .92) | (fv < .08), .90, 1))
            col = col * lip[..., None]
            j = .022 * self.wear * self.off[:, iu, iv]           # laid by hand: no joint is quite the same width
            g = np.minimum(np.minimum(fu + j[0], 1 - fu + j[1]), np.minimum(fv + j[2], 1 - fv + j[3]))
            self.edge = g
        x, y, z = p[..., 0], p[..., 1], p[..., 2]
        win = (side == 0) & self.pane(y, z)
        a, b, _ = self.win
        frame = (side == 0) & (y > a - .12) & (y < b + .12)
        col = np.where(frame[..., None], np.array(CREAM) * light * .8, col)
        col = np.where(win[..., None], np.array(self.hour['sky']) * (.75 + .3 * ((y - a) / (b - a)))[..., None], col)
        for lx, ly, lz, r in self.lamps:
            d = np.sqrt((x - lx) ** 2 + (y - ly) ** 2 + (z - lz) ** 2)
            on = self.hour['lamp']
            col = np.where((d < r * 1.3)[..., None], np.array((.62, .72, .74)) * (.5 + .8 * light), col)
            col = np.where((d < r)[..., None], np.array((1.5, 1.7, 1.5)) * on + np.array((.20, .40, .46)) * (1 - on), col)
        return col

    def render(self, w, h, cam, focal, cx=None, cy=None, ss=3):
        """cam (x, y, z) looks along +z; cx, cy: where it looks at on the picture (a shifted lens keeps verticals upright)."""
        cx, cy = w / 2 if cx is None else cx, h / 2 if cy is None else cy
        self.view = (cam, focal, cx, cy)
        v, u = (np.mgrid[0:h * ss, 0:w * ss] + .5) / ss
        d = np.stack([(u - cx) / focal, -(v - cy) / focal, np.ones(u.shape)], -1)
        d /= np.linalg.norm(d, axis=-1, keepdims=True)
        o = np.zeros(d.shape) + np.array(cam, float)
        p, side = self.hit(o, d)
        col = self.shade(p, side)
        edge, bare = self.edge, self.bare
        N = np.array([(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, -1)], float)[side]
        a, b = np.where(side < 2, p[..., 2], p[..., 0]), np.where((side == 2) | (side == 3), p[..., 2], p[..., 1])
        iu, iv = (np.floor(a / self.tile).astype(int) + side * 31) % 97, np.floor(b / self.tile).astype(int) % 89
        tilt = np.stack([self.n[k][iu, iv] for k in (1, 2, 3)], -1) * .022
        n = N + tilt
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        c = np.clip(-(d * n).sum(-1), 0, 1)
        r = d + 2 * c[..., None] * n
        q, s2 = self.hit(p + N * 1e-3, r)
        f = (.05 + .30 * (1 - c) ** 4) * self.gloss * np.where(bare, .1, 1)
        glass = (side == 0) & self.pane(p[..., 1], p[..., 2])
        col = np.where(glass[..., None], col, col * (1 - .5 * f)[..., None] + self.shade(q, s2, False) * f[..., None])
        px = np.linalg.norm(p - o, axis=-1) / focal / self.tile            # a pixel's size in tiles: thin grout fades with distance
        k = np.clip((np.maximum(.045, px * .5) - edge) / np.maximum(px, .01) + .5, 0, 1) * np.clip(1.25 - px * 2.4, 0, 1)
        col = np.where(glass[..., None], col, col * (1 - .34 * k)[..., None])
        col = col.reshape(h, ss, w, ss, 3)
        col = np.minimum(col, 1.6).mean((1, 3))
        col = np.where(col > .8, .8 + (1 - np.exp(-(col - .8) / .2 * 1.0)) * .2, col)      # soft shoulder
        return np.clip(col, 0, 1) * 255

    def at(self, x, y, z):
        """Where a point of the room is on the picture, and the size of one unit there."""
        (ex, ey, ez), f, cx, cy = self.view
        k = f / (z - ez)
        return cx + (x - ex) * k, cy - (y - ey) * k, k
