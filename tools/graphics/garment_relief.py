#!/usr/bin/env python3
"""The folds of the kit (2027.59): one picture for every player.

All donor bodies stand in the same pose with the arms down, so the folds are drawn once, on the
clothes seen from the front (left half) and from the back (right half) in the bind pose, and the
shader (mobile.frag, player variant) looks them up by the place on the body: x -0.30..0.30 m,
z 1.66..0 m. The seam along the sides is hidden by blending the two views.
  R, G  slope of the cloth across (x) and up (z), 0.5 = flat, +-SLOPE at 0 and 1 (mobile.frag, ufgFolds)
  B     how much light reaches the cloth: 1 on the open cloth, darker in the bottom of a fold
A fold is a curve with a width and a height that fade out at its ends; where they lie is what a
loose match shirt does on a man: long ones from the arm pits and the shoulders, short zigzag ones
where the shirt bunches at the waist, diagonal ones over the sleeve, a fan from the crotch of the
shorts; seams with a double stitch at the cuffs and hems, ribs and ankle rolls on the socks.

With --mesh <tile.png> also the fabric itself: a tile of the fine perforated knit of a match shirt
(holes 2.6 mm wide every 6.5 mm, in rows set off by half a step), repeated over shirt and shorts.
  R, G  slope at the edge of a hole and over the ribs of the knit, B  shade (its mean is 0.5)

Usage: garment_relief.py <out.png> [preview.jpg] [--mesh <tile.png>]
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-23.
"""
import sys

import numpy as np
from PIL import Image

W, H = 512, 1024
X0, X1, Z1 = -.30, .30, 1.66
SLOPE = .60
DX, DZ = (X1 - X0) / W, Z1 / H
xs = X0 + (np.arange(W) + .5) * DX
zs = Z1 - (np.arange(H) + .5) * DZ
GX, GZ = np.meshgrid(xs, zs)


def noise(seed, cell, octaves=3):
    """Smooth noise about -1..1 on the grid; cell: size of its largest lumps in metres."""
    rng = np.random.default_rng(seed)
    out, amp = np.zeros((H, W)), 1.
    for _ in range(octaves):
        a, b = int(Z1 / cell) + 4, int((X1 - X0) / cell) + 4
        g = rng.uniform(-1, 1, (a, b))
        v, u = (Z1 - GZ) / cell + 1, (GX - X0) / cell + 1
        i, j = np.floor(v).astype(int), np.floor(u).astype(int)
        f, e = v - i, u - j
        f, e = f * f * f * (f * (f * 6 - 15) + 10), e * e * e * (e * (e * 6 - 15) + 10)
        out += amp * ((g[i, j] * (1 - e) + g[i, j + 1] * e) * (1 - f) +
                      (g[i + 1, j] * (1 - e) + g[i + 1, j + 1] * e) * f)
        amp *= .5
        cell *= .5
    return out


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def drape(seed, angle, short, long, warp=.018):
    """Soft folds without a beginning or an end, `short` wide and `long` long (m), lying at `angle`
    (degrees from upright): what fills the cloth between the drawn ones. About -1..1."""
    a = np.radians(angle)
    x = GX + warp * noise(seed + 1, .10, 2)
    z = GZ + warp * noise(seed + 2, .13, 2)
    u, v = (x * np.cos(a) + z * np.sin(a)) / short, (z * np.cos(a) - x * np.sin(a)) / long
    rng = np.random.default_rng(seed)
    g = rng.uniform(-1, 1, (64, 64))
    i, j = np.floor(v).astype(int), np.floor(u).astype(int)
    f, e = v - i, u - j
    f, e = f * f * (3 - 2 * f), e * e * (3 - 2 * e)
    at = lambda p, q: g[p % 64, q % 64]
    n = (at(i, j) * (1 - e) + at(i, j + 1) * e) * (1 - f) + (at(i + 1, j) * (1 - e) + at(i + 1, j + 1) * e) * f
    return np.where(n > 0, np.maximum(n, 0) ** .8, n * .6)  # round ridges, flat valleys


class Cloth:
    """One view: folds are added on slightly warped coordinates, so no line is a drawn line."""

    def __init__(self, seed):
        self.rng = np.random.default_rng(seed)
        self.x = GX + .010 * noise(seed + 1, .11) + .0030 * noise(seed + 2, .03, 2)
        self.z = GZ + .012 * noise(seed + 3, .12) + .0030 * noise(seed + 4, .03, 2)
        self.h = np.zeros((H, W))

    def fold(self, p0, p1, p2, width, height, mask=None, lean=.35, start=.18, end=.35):
        """A crease along the curve p0-p1-p2. width (m) of the ridge, height (m); lean: how much
        the ridge falls over to one side (a hanging fold is never symmetric)."""
        t = np.linspace(0, 1, 40)[:, None]
        c = (1 - t) ** 2 * np.array(p0) + 2 * t * (1 - t) * np.array(p1) + t * t * np.array(p2)
        reach = width * 4
        lo, hi = c.min(0) - reach, c.max(0) + reach
        i = np.where((zs < hi[1]) & (zs > lo[1]))[0]
        j = np.where((xs < hi[0]) & (xs > lo[0]))[0]
        if not len(i) or not len(j):
            return
        box = np.s_[i[0]:i[-1] + 1, j[0]:j[-1] + 1]
        x, z = self.x[box], self.z[box]
        best, along, side = np.full(x.shape, 1e9), np.zeros(x.shape), np.zeros(x.shape)
        for k in range(len(c) - 1):
            a, d = c[k], c[k + 1] - c[k]
            n = d @ d + 1e-12
            u = np.clip(((x - a[0]) * d[0] + (z - a[1]) * d[1]) / n, 0, 1)
            ex, ez = x - a[0] - u * d[0], z - a[1] - u * d[1]
            r = ex * ex + ez * ez
            m = r < best
            best = np.where(m, r, best)
            along = np.where(m, (k + u) / (len(c) - 1), along)
            side = np.where(m, np.sign(d[0] * ez - d[1] * ex), side)
        s = np.sqrt(best) * side / width
        # narrower and sharper where it starts, wide and flat where it runs out
        s = s / (.62 + .75 * along)
        fade = smooth(0, start, along) * smooth(0, end, 1 - along)
        ridge = np.exp(-(s + lean * .35) ** 2 * np.where(s > 0, 1.9, .8))
        valley = np.exp(-(s - 1.35) ** 2 * 1.6)
        v = height * fade * (ridge - .55 * valley)
        self.h[box] += v if mask is None else v * mask[box]


def torso_mask():
    return smooth(.178, .160, np.abs(GX)) * smooth(.945, .965, GZ)


def sleeve_mask(s):
    return smooth(.150, .172, GX * s) * smooth(1.27, 1.29, GZ) * smooth(1.60, 1.56, GZ)


def shirt(c, back):
    r, m = c.rng, torso_mask()
    u = lambda a, b: r.uniform(a, b)
    for s in (-1, 1):
        # from the arm pit across the ribs down to the belly; the deepest folds of a shirt
        for k in range(6):
            z = 1.40 - .035 * k + u(-.012, .012)
            end = (s * u(-.02, .05), z - u(.12, .30) - .02 * k)
            c.fold((s * u(.150, .168), z), (s * u(.09, .12), z - u(.03, .08)), end, u(.0075, .0125),
                   u(.0032, .0062) * (1.15 if back else 1.), m, end=.5)
        # down from the shoulder over the chest (behind: over the shoulder blade)
        for k in range(4):
            x = s * u(.05, .13)
            c.fold((x, u(1.47, 1.53)), (x * u(.85, 1.1), 1.36), (x * u(.5, .95), u(1.10, 1.26)),
                   u(.012, .019), u(.0016, .0034), m, end=.6, start=.45)
        # along the side, from the ribs to the hem
        for k in range(5):
            x = s * u(.10, .165)
            c.fold((x, u(1.16, 1.30)), (x + u(-.02, .02), 1.10), (x + u(-.03, .02), u(.95, 1.00)),
                   u(.007, .012), u(.0025, .0048), m, end=.25)
        # bunched at the waist: short, slanting, one into the other
        for k in range(9):
            x, z = s * u(.0, .16), u(.975, 1.13)
            l, a = u(.05, .13), u(-.55, .75) * s
            c.fold((x + s * l * .5, z + l * a * .5), (x, z + u(-.012, .012)), (x - s * l * .5, z - l * a * .5),
                   u(.0065, .0115), u(.0014, .0036) * (.55 + .45 * abs(x) / .16), m, start=.35, end=.45)
    if back:  # the shirt hangs free from the shoulder blades
        for k in range(7):
            x = u(-.09, .09)
            c.fold((x, u(1.28, 1.38)), (x * .8, 1.17), (x * u(.4, 1.3), u(.98, 1.06)), u(.010, .017),
                   u(.0025, .0050), m, start=.4)
    for k in range(2):  # across the chest between the arms, hardly there
        z = u(1.26, 1.40)
        c.fold((u(-.13, -.06), z + u(-.01, .01)), (0, z - u(.01, .035)), (u(.06, .13), z + u(-.01, .01)),
               u(.013, .019), u(.0006, .0012), m, start=.45, end=.45)


def sleeves(c):
    r = c.rng
    u = lambda a, b: r.uniform(a, b)
    for s in (-1, 1):
        m = sleeve_mask(s)
        for k in range(7):  # from the seam at the shoulder round the arm to its underside
            z = u(1.37, 1.53)
            c.fold((s * u(.24, .275), z), (s * .215, z - u(.02, .05)), (s * u(.165, .19), z - u(.05, .13)),
                   u(.006, .0105), u(.0024, .0046), m, start=.3, end=.3)
        for k in range(5):  # above the cuff
            z = u(1.30, 1.38)
            c.fold((s * u(.24, .27), z + u(-.02, .02)), (s * .215, z - .006), (s * u(.165, .19), z + u(-.02, .02)),
                   u(.005, .008), u(.0014, .0030), m, start=.35, end=.35)


def shorts(c, back):
    r = c.rng
    m = smooth(.98, .955, GZ) * smooth(.585, .60, GZ) * smooth(.21, .195, np.abs(GX))
    u = lambda a, b: r.uniform(a, b)
    for s in (-1, 1):
        for k in range(8):  # a fan from the crotch over the thigh and up to the hip
            a = np.radians(u(-62, 62))
            l = u(.09, .19)
            p = (s * u(.012, .055), .845 + u(-.045, .030))  # not one star: they start here and there
            q = (p[0] + s * l * np.cos(a), p[1] + l * np.sin(a))
            c.fold(p, ((p[0] + q[0]) / 2, (p[1] + q[1]) / 2 + u(-.015, .015)), q, u(.0065, .0115),
                   u(.0020, .0044), m, start=.3, end=.6)
        for k in range(6):  # hanging from the waistband
            x = s * u(.02, .17)
            c.fold((x, u(.93, .965)), (x + u(-.01, .01), .86), (x + s * u(.0, .03), u(.68, .80)), u(.009, .015),
                   u(.0024, .0046), m, start=.12, end=.5)
        for k in range(5):  # the loose leg above the hem
            x = s * u(.03, .18)
            c.fold((x, u(.70, .78)), (x + u(-.012, .012), .67), (x + u(-.02, .02), .605), u(.009, .015),
                   u(.0026, .0050), m, start=.5, end=.05)
    if back:
        c.fold((0, .95), (0, .90), (0, .84), .006, -.004, m)


def socks(c):
    r = c.rng
    u = lambda a, b: r.uniform(a, b)
    m = smooth(.475, .465, GZ)
    for s in (-1, 1):
        for k in range(9):  # rolls where the foot bends
            z = u(.085, .175)
            c.fold((s * .04, z + u(-.008, .008)), (s * .085, z - .006), (s * .13, z + u(-.008, .008)),
                   u(.0035, .006), u(.0010, .0024), m, start=.25, end=.25)
        for k in range(4):
            z = u(.18, .42)
            c.fold((s * .04, z + u(-.02, .02)), (s * .085, z), (s * .14, z + u(-.02, .02)), u(.005, .008),
                   u(.0006, .0012), m, start=.3, end=.3)


def seams(c, back):
    """Hems and joins: they follow the garment, so they lie on the unwarped grid."""
    h = np.zeros((H, W))

    def ditch(d, width, depth):
        return -depth * np.exp(-(d / width) ** 2)
    ax = np.abs(GX)
    # the join of sleeve and body: a curve over the shoulder to the arm pit
    join = .158 + .030 * smooth(1.40, 1.56, GZ) * -1 + .006 * np.sin((GZ - 1.38) * 14)
    on = smooth(1.36, 1.39, GZ) * smooth(1.58, 1.55, GZ)
    h += ditch(ax - join, .0020, .0014) * on
    h += .0007 * np.exp(-((ax - join - .006) / .0022) ** 2) * on
    return h


def view(seed, back):
    c = Cloth(seed)
    shirt(c, back)
    sleeves(c)
    shorts(c, back)
    socks(c)
    ax = np.abs(GX)
    body, leg = torso_mask(), smooth(.97, .94, GZ) * smooth(.585, .61, GZ)
    arm = np.maximum(sleeve_mask(1), sleeve_mask(-1))
    # from the shoulders to the belly they run together, below the chest they hang
    lean = np.where(GX > 0, drape(seed + 20, -24, .021, .16), drape(seed + 21, 24, .021, .16))
    middle = smooth(.0, .05, ax)
    hang = drape(seed + 22, 4 if back else -4, .026, .22)
    c.h += body * (.0021 * lean * middle + .0017 * hang * (1 - .6 * middle))
    c.h += leg * (.0024 * drape(seed + 24, 6, .024, .15) + .0012 * drape(seed + 25, 62, .020, .10))
    c.h += arm * .0017 * np.where(GX > 0, drape(seed + 26, -58, .015, .07), drape(seed + 27, 58, .015, .07))
    soft = .0011 * noise(seed + 9, .045, 2) * smooth(.58, .62, GZ)  # the cloth is never quite flat
    return c.h + soft + seams(c, back)


def blur(a, px):
    r = int(px * 3) + 1
    k = np.exp(-.5 * (np.arange(-r, r + 1) / px) ** 2)
    k /= k.sum()
    p = np.pad(a, r, mode='edge')
    p = np.apply_along_axis(np.convolve, 0, p, k, 'valid')
    return np.apply_along_axis(np.convolve, 1, p, k, 'valid')


def relief(h):
    # Light polyester: it falls in wide soft folds and does not keep a crease as cotton does - the
    # shorts and the sleeves least of all.
    limp = np.maximum(np.maximum(sleeve_mask(1), sleeve_mask(-1)), smooth(.99, .95, GZ))
    # (Slopes: a third less than in the first drawing.)
    h = (blur(h, 2.2) * (1 - limp) + blur(h, 2.6) * limp) * np.where(GZ > .475, .70 + .04 * limp, 1)
    gx = np.gradient(h, DX, axis=1)
    gz = -np.gradient(h, DZ, axis=0)
    steep = np.sqrt(gx * gx + gz * gz)
    k = np.tanh(steep / .85) * .85 / np.maximum(steep, 1e-6)  # no wall is steeper than about 40 degrees
    # open to the sky: how far the point lies under its surroundings, near and wide
    low = np.clip((blur(h, 5) - h) / .0020, 0, 1.4) * .6 + np.clip((blur(h, 14) - h) / .0036, 0, 1.4) * .5
    return gx * k, gz * k, np.clip(1 - .62 * low, .30, 1)


def mesh(px=128):
    """One tile: two rows of holes, 6.5 mm wide and 6.5 * sqrt(3) mm high."""
    v, u = np.meshgrid((np.arange(px) + .5) / px * np.sqrt(3), (np.arange(px) + .5) / px, indexing='ij')
    h = np.zeros((px, px))
    for cu in (-1, 0, 1, 2, -.5, .5, 1.5):
        for cv in ((0, np.sqrt(3)) if cu == int(cu) else (np.sqrt(3) / 2,)):
            h -= smooth(.27, .13, np.hypot(u - cu, v - cv))
    h += .10 * np.cos(u * 2 * np.pi * 4)  # the ribs of the knit between them
    gx, gy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * px / 2, (np.roll(h, 1, 0) - np.roll(h, -1, 0)) * px / 2 / np.sqrt(3)
    shade = h - h.mean()
    return np.stack([.5 + gx * .055, .5 + gy * .055, .5 + .42 * shade], -1)


def main():
    if '--mesh' in sys.argv:
        k = sys.argv.index('--mesh')
        Image.fromarray((mesh().clip(0, 1) * 255 + .5).astype(np.uint8)).save(sys.argv[k + 1], optimize=True)
        del sys.argv[k:k + 2]
    out = np.zeros((H, W * 2, 3))
    lit = np.zeros((H, W * 2))
    for n, back in enumerate((False, True)):
        gx, gz, ao = relief(view(11 + 40 * n, back))
        out[:, n * W:(n + 1) * W] = np.stack([.5 + .5 * gx / SLOPE, .5 + .5 * gz / SLOPE, ao], -1)
        nn = 1 / np.sqrt(1 + gx * gx + gz * gz)
        lit[:, n * W:(n + 1) * W] = np.clip((-gx * -.45 - gz * .55 + .70) * nn, 0, 1) * ao
    Image.fromarray((out.clip(0, 1) * 255 + .5).astype(np.uint8)).save(sys.argv[1], optimize=True)
    if len(sys.argv) > 2:
        Image.fromarray((lit * 255).astype(np.uint8)).save(sys.argv[2], quality=90)


if __name__ == '__main__':
    main()
