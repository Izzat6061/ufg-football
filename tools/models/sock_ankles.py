#!/usr/bin/env python3
"""2027.56: the sock goes into the boot.

In the close shots the boots looked like separate things: the sock was cut off above the boot
(on the squad bodies in steps of up to 4 cm), the collar of the boot was an open, empty hole and
the bare foot showed between the two; when the ankle bent the gap opened further. For every leg:
  - squad bodies only: the boot (33 cm long, the heel 6 cm behind the leg) is brought to a
    31 cm boot whose heel lies behind the ankle, as on the other models;
  - everything that is not boot is cut off level a few centimetres above the collar;
  - from that cut a new piece of sock runs down, widens to the collar and goes on inside the
    boot, closed at the bottom. At the top it follows the shin, at the collar the foot, so the
    ankle bends like cloth and the boot is always full;
  - squad bodies: the torn lining that stood up from the collar is taken out (the sock fills the
    boot now), stray corners of the collar are laid level.
On the squad bodies the bone weights along the top edge of the sock are evened out too.
Run after fit_soles.py / level_socks.py; rebuild nothing: the new vertices reuse the sock's own
texture coordinates. Idempotent (a finished model has the marker ring).
Usage: sock_ankles.py <assets/media/objects/players/donor> [model ...]
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
"""
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402
from shirt_numbers import encode, read_raw  # noqa: E402

KNEE = {1: 8, -1: 11}
ANKLE = {1: 9, -1: 12}
BINS = 48
LIFT = .046            # the cut is this far above the highest point of the collar
RINGS = (0., .14, .29, .45, .62, .80, 1.)
SQUAD = ('squad_luka', 'squad_amir', 'squad_marcus')
WHOLE = ('ronaldo', 'neymar')  # their own socks already end inside the boot


def circular(values, width):
    """Smooth a closed row of values: median against spikes, then a soft average."""
    n = len(values)
    at = (np.arange(n)[:, None] + np.arange(-width, width + 1)) % n
    v = np.median(values[at], axis=1)
    k = np.exp(-.5 * (np.arange(-width, width + 1) / (width * .5)) ** 2)
    return (v[at] * k).sum(1) / k.sum()


class Part:
    def __init__(self, texture, raw, rows):
        length = struct.unpack_from('<I', raw, 0)[0]
        self.texture, self.name = texture, raw[4:4 + length]
        self.club, nv, ni = struct.unpack_from('<III', raw, 4 + length)
        at = 16 + length
        self.v = np.frombuffer(raw, '<f4', nv * 8, at).reshape(-1, 8).astype(float)
        self.tri = np.frombuffer(raw, '<u4', ni, at + nv * 32).reshape(-1, 3).astype(int)
        self.w = rows

    def used(self):
        return np.unique(self.tri)

    def compact(self):
        used, inverse = np.unique(self.tri, return_inverse=True)
        self.v, self.w, self.tri = self.v[used], self.w[used], inverse.reshape(-1, 3)

    def add(self, v, w, tri):
        self.tri = np.concatenate([self.tri, np.asarray(tri, int).reshape(-1, 3) + len(self.v)])
        self.v, self.w = np.concatenate([self.v, v]), np.concatenate([self.w, w])

    def bytes(self):
        return (struct.pack('<I', len(self.name)) + self.name +
                struct.pack('<III', self.club, len(self.v), self.tri.size) +
                self.v.astype('<f4').tobytes() + self.tri.astype('<u4').tobytes())


def load(path):
    count, weights_raw, parts_raw, tail = read_raw(path)
    parsed = ufgp.read(path)
    return [Part(t, raw, p['weights'].copy()) for (t, raw), p in zip(parts_raw, parsed)], tail


def save(path, parts, tail):
    rows = b''.join(struct.pack('<6f', *np.float32(v[:3]), *encode(w))
                    for p in parts for v, w in zip(p.v, p.w))
    path.write_bytes(b'UFGDNR2\0' + struct.pack('<II', len(parts), len(rows) // 24) + rows +
                     b''.join(p.bytes() for p in parts) + tail)


def is_boot(p):
    return len(p.tri) and p.v[p.used(), 2].max() < .165


def refit_boots(boots, side):
    """The squad bodies' boot: 31 cm long, 11 cm wide, the heel just behind the ankle."""
    feet = [p.used()[p.v[p.used(), 0] * side > 0] for p in boots]
    q = np.concatenate([p.v[i, :3] for p, i in zip(boots, feet)])
    heel, toe = q[:, 1].max(), q[:, 1].min()
    if heel < .05:
        return
    x0, sx = (q[:, 0].max() + q[:, 0].min()) / 2, .110 / np.ptp(q[:, 0])
    sy = .308 / (heel - toe)
    for p, i in zip(boots, feet):
        p.v[i, 1] = (p.v[i, 1] - heel) * sy + .036
        p.v[i, 0] = (p.v[i, 0] - x0) * sx + x0 + side * .003
        n = p.v[i, 3:6] / [sx, sy, 1]
        p.v[i, 3:6] = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def drop_lining(boots, side, centre, folder):
    """The boot's lining is plain red in its picture (it is above the red mark on the side)."""
    for p in boots:
        picture = np.asarray(Image.open(folder / Path(p.texture).name).convert('RGB')) / 255.
        h, w = picture.shape[:2]
        q = p.v[p.tri]
        mid = q[:, :, :3].mean(1)
        uv = q[:, :, 6:8].mean(1) % 1
        c = picture[(uv[:, 1] * h).astype(int) % h, (uv[:, 0] * w).astype(int) % w]
        r = np.hypot(*(mid[:, :2] - centre).T)
        lining = ((mid[:, 0] * side > 0) & (r < .09) & (mid[:, 2] > .074) &
                  (c[:, 0] > .3) & (c[:, 1] < .45 * c[:, 0]) & (c[:, 2] < .45 * c[:, 0]))
        p.tri = p.tri[~lining]


def cut(p, side, height):
    """Clip a mesh above a level plane on one leg; returns the segments of the new edge."""
    leg = p.v[p.tri][:, :, 0].mean(1) * side > 0
    above = p.v[p.tri][:, :, 2] >= height
    low = leg & ~above.all(1)
    crossing = np.nonzero(low & above.any(1))[0]
    keep = p.tri[~low]
    verts, weights, tris, edge, made = [], [], [], [], {}
    base = len(p.v)

    def point(a, b):  # on the plane, between a (above) and b (below)
        key = (min(a, b), max(a, b))
        if key not in made:
            t = (p.v[a, 2] - height) / (p.v[a, 2] - p.v[b, 2])
            made[key] = base + len(verts)
            verts.append(p.v[a] * (1 - t) + p.v[b] * t)
            weights.append(p.w[a] * (1 - t) + p.w[b] * t)
        return made[key]

    for i in crossing:
        t = list(p.tri[i])
        while not (p.v[t[0], 2] >= height and p.v[t[-1], 2] < height):
            t = t[1:] + t[:1]
        if p.v[t[1], 2] >= height:  # two corners above
            a, b = point(t[1], t[2]), point(t[0], t[2])
            tris += [[t[0], t[1], a], [t[0], a, b]]
        else:
            a, b = point(t[0], t[1]), point(t[0], t[2])
            tris += [[t[0], a, b]]
        edge.append((a, b))  # the open edge runs a -> b in the triangle's own turn
    if verts:
        p.v, p.w = np.concatenate([p.v, verts]), np.concatenate([p.w, weights])
    p.tri = np.concatenate([keep, np.array(tris, int).reshape(-1, 3)])
    return edge


def collar(boots, side, centre):
    """Inner radius and height of the boot's collar around the ankle, by angle."""
    q = np.concatenate([p.v[p.used(), :3] for p in boots])
    q = q[q[:, 0] * side > 0]
    d = q[:, :2] - centre
    r = np.hypot(d[:, 0], d[:, 1])
    a = np.arctan2(d[:, 1], d[:, 0])
    height, radius = np.full(BINS, np.nan), np.full(BINS, np.nan)
    for k in range(BINS):
        near = (np.abs((a - k * 2 * np.pi / BINS + np.pi) % (2 * np.pi) - np.pi) < .12) & (r < .088)
        if near.any():
            top = q[near, 2].max()
            height[k] = top
            radius[k] = np.quantile(r[near & (q[:, 2] > top - .007)], .25)
    good = ~np.isnan(height)
    x = np.arange(BINS)
    height = np.interp(x, x[good], height[good], period=BINS)
    radius = np.interp(x, x[good], radius[good], period=BINS)
    return circular(height, 3), circular(radius, 4)


def at_angle(row, angle):
    x = (angle % (2 * np.pi)) / (2 * np.pi) * BINS
    k = np.floor(x).astype(int)
    t = x - k
    return row[k % BINS] * (1 - t) + row[(k + 1) % BINS] * t


class OldSock:
    """The sock as it was, to take its picture from: what lies at an angle and a height."""

    def __init__(self, p, side, centre, top):
        q = p.v[p.tri]
        near = (q[:, :, 0].mean(1) * side > 0) & (q[:, :, 2].min(1) < top + .02)
        q = q[near]
        d = q[:, :, :2] - centre
        self.r = np.hypot(d[..., 0], d[..., 1])
        self.a = np.arctan2(d[..., 1], d[..., 0])
        self.z, self.uv = q[:, :, 2], q[:, :, 6:8]

    def at(self, angle, z, last):
        """Texture coordinates there; of several (a seam) the nearest to the ones before."""
        a = (self.a - angle + np.pi) % (2 * np.pi) - np.pi
        ok = np.abs(a).max(1) < 1.2
        x0, x1, x2, y0, y1, y2 = a[:, 0], a[:, 1], a[:, 2], self.z[:, 0], self.z[:, 1], self.z[:, 2]
        area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        area = np.where(np.abs(area) < 1e-12, 1e-12, area)
        l1 = ((0 - x0) * (y2 - y0) - (x2 - x0) * (z - y0)) / area
        l2 = ((x1 - x0) * (z - y0) - (0 - x0) * (y1 - y0)) / area
        hit = np.nonzero(ok & (l1 >= -.02) & (l2 >= -.02) & (l1 + l2 <= 1.02))[0]
        if not len(hit):
            return last
        uv = (self.uv[hit, 0] * (1 - l1[hit] - l2[hit])[:, None] + self.uv[hit, 1] * l1[hit, None] +
              self.uv[hit, 2] * l2[hit, None])
        jump = np.linalg.norm(uv - last, axis=1)
        return uv[jump.argmin()] if jump.min() < .05 else last


def sleeve(p, edge, side, centre, height, radius, old):
    segments = np.arange(len(edge) * 2).reshape(-1, 2)  # every piece keeps its own picture
    ids = np.array(edge).reshape(-1)
    start, w0 = p.v[ids], p.w[ids]
    d = start[:, :2] - centre
    angle = np.arctan2(d[:, 1], d[:, 0])
    other = angle[segments[:, ::-1]].reshape(-1)
    inner = angle + .1 * ((other - angle + np.pi) % (2 * np.pi) - np.pi)
    way = np.c_[np.cos(angle), np.sin(angle)]
    rim_z, rim_r = at_angle(height, angle), at_angle(radius, angle) - .0015
    foot = np.zeros(len(ufgp.BONES))
    foot[ANKLE[side]] = 1
    rings, weights = [], []
    for t in RINGS:
        q = start.copy()
        out = t ** 1.6
        q[:, :2] = start[:, :2] * (1 - out) + (centre + way * rim_r[:, None]) * out
        q[:, 2] = start[:, 2] * (1 - t) + (rim_z - .001) * t
        if t > 0:
            q[:, 6:8] = [old.at(a, z, uv) for a, z, uv in zip(inner, q[:, 2], rings[-1][:, 6:8])]
        s = t * t * (3 - 2 * t)
        rings.append(q)
        weights.append(w0 * (1 - s) + foot * s)
    for shrink, down in ((.90, .014), (.62, .028), (.02, .034)):  # inside the boot
        q = rings[-1].copy()
        q[:, :2] = centre + way * rim_r[:, None] * shrink
        q[:, 2] = rim_z - down
        rings.append(q)
        weights.append(np.tile(foot, (len(q), 1)))
    n, v = len(ids), np.concatenate(rings)
    tris = []
    for k in range(len(rings) - 1):
        for a, b in segments:  # b -> a: the other side of the open edge
            tris += [[k * n + b, k * n + a, (k + 1) * n + a], [k * n + b, (k + 1) * n + a, (k + 1) * n + b]]
    # Smooth normals over the whole sleeve (its pieces share the positions).
    corner = v[np.array(tris), :3]
    face = np.cross(corner[:, 1] - corner[:, 0], corner[:, 2] - corner[:, 0])
    keys, index = np.unique(np.round(v[:, :3], 5), axis=0, return_inverse=True)
    index = index.reshape(-1)
    N = np.zeros((len(keys), 3))
    for k in range(3):
        np.add.at(N, index[np.array(tris)[:, k]], face)
    N = N[index]
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
    N[:n] = start[:, 3:6]
    N[n:2 * n] = N[n:2 * n] * .5 + start[:, 3:6] * .5
    v[:, 3:6] = N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
    p.add(v, np.concatenate(weights), tris)
    return len(tris)


def smooth_top(parts, side):
    """The upper edge of the sock (level_socks.py laid it level): its vertices kept the bone
    weights of the heights they came from, so on a bent knee the edge was a row of teeth."""
    z = [np.unique(np.round(p.v[p.used()][(p.v[p.used(), 0] * side > 0) & (p.v[p.used(), 2] > .30) &
                                          (p.v[p.used(), 2] < .60)][:, :3], 5), axis=0)
         for p in parts if '_skin_0' in p.texture or 'squad_kit_12' in p.texture]
    both = set(map(tuple, z[0])) & set(map(tuple, z[1]))
    level = np.median([q[2] for q in both])
    ring = np.array([q for q in both if abs(q[2] - level) < 2e-4])
    centre = ring[:, :2].mean(0)
    rows = {}
    for p in parts:
        for i in p.used():
            rows.setdefault(tuple(np.round(p.v[i, :3], 5)), []).append((p, i))
    w = np.array([rows[tuple(q)][0][0].w[rows[tuple(q)][0][1]] for q in ring])
    a = np.arctan2(*(ring[:, :2] - centre).T[::-1])
    gap = (a[:, None] - a[None] + np.pi) % (2 * np.pi) - np.pi
    k = np.exp(-.5 * (gap / .45) ** 2)
    smooth = k @ w / k.sum(1, keepdims=True)
    for q, s in zip(ring, smooth):
        for p, i in rows[tuple(q)]:
            p.w[i] = s
    return len(ring)


def fit(path):
    parts, tail = load(path)
    boots = [p for p in parts if is_boot(p)]
    others = [p for p in parts if not is_boot(p) and len(p.tri)]
    report = []
    for side in (1, -1):
        if path.stem in SQUAD:
            refit_boots(boots, side)
            smooth_top([p for p in others if len(p.tri)], side)
        ring = np.concatenate([p.v[p.used(), :3] for p in others])
        ring = ring[(ring[:, 0] * side > 0) & (ring[:, 2] > .125) & (ring[:, 2] < .175)]
        centre = (ring[:, :2].max(0) + ring[:, :2].min(0)) / 2
        if path.stem in SQUAD:
            drop_lining(boots, side, centre, path.parent)
        height, radius = collar(boots, side, centre)
        level = height.max() + LIFT
        for p in boots:  # stray corners above the collar (not the laces in front)
            i = p.used()
            d = p.v[i, :2] - centre
            a = np.arctan2(d[:, 1], d[:, 0])
            near = (p.v[i, 0] * side > 0) & (np.hypot(d[:, 0], d[:, 1]) < .088) & (np.sin(a) > -.75)
            i, a = i[near], a[near]
            p.v[i, 2] = np.minimum(p.v[i, 2], at_angle(height, a) + .002)
        edges = [(OldSock(p, side, centre, level), cut(p, side, level), p) for p in others]
        old, edge, sock = max(edges, key=lambda e: len(e[1]))
        n = sleeve(sock, edge, side, centre, height, radius, old)
        report.append(f'cut {level:.3f}, collar {height.min():.3f}..{height.max():.3f} '
                      f'r {radius.min():.3f}..{radius.max():.3f}, {n} triangles')
    for p in parts:
        p.compact()
    save(path, parts, tail)
    print(path.stem, '|', ' | '.join(report))


def finished(path):
    """The closed bottom of a sleeve: a cluster of sock vertices in the middle of the boot."""
    for p in ufgp.read(path):
        q = p['pos'][np.unique(p['tri'])] if len(p['tri']) else p['pos']
        if len(q) and q[:, 2].max() > .165:
            low = q[(q[:, 2] < .10) & (q[:, 0] > 0)]
            if len(low) > 12 and np.sum(np.linalg.norm(low[:, :2] - np.median(low[:, :2], 0), axis=1) < .003) > 12:
                return True
    return False


def main():
    folder = Path(sys.argv[1])
    for path in sorted(folder.glob('*.ufgp')):
        if len(sys.argv) > 2 and path.stem not in sys.argv[2:]:
            continue
        if path.stem in WHOLE or finished(path):
            print(path.stem, 'done before')
            continue
        fit(path)


if __name__ == '__main__':
    main()
