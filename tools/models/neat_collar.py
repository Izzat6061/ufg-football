#!/usr/bin/env python3
"""2027.57.2: the neckline from close by.

The camera of the trailer looks into the faces now, and on the scanned heads with the common body the
neckline did not bear it: a piece of the chest stood 1-2 mm out of the shirt under the collar, and the
white band of the collar was cut along the flat layout of the kit, so on the body it was torn.

* The skin that lies under the shirt goes DEPTH behind it (the shirt itself does not change).
* The band of the collar is what lies within BAND of the shirt's edge, measured on the body.

Run once, after kit_mapping.py and relaxed_hands.py (a second run only moves single points by a
millimetre): neat_collar.py <assets/media/objects/players/donor> [model ...]
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-23.
"""
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import kit_mapping  # noqa: E402
import ufgp  # noqa: E402

DEPTH, BAND = .014, .019
OTHER_BODIES = ('ronaldo', 'neymar', 'generic_fp', 'model', 'Izzatjon_Character', 'squad_amir', 'squad_luka', 'squad_marcus')


def samples(part, share=6):
    w = np.array([(a, b, 1 - a - b) for a in np.linspace(0, 1, share) for b in np.linspace(0, 1, share) if a + b <= 1 + 1e-9])
    tri = part['tri'][part['pos'][part['tri']][:, :, 2].max(1) > 1.25]
    p, n = (np.einsum('kj,tjc->tkc', w, part[k][tri]).reshape(-1, 3) for k in ('pos', 'normal'))
    return p, n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def edge(part):
    """Points along the open edge of the shirt round the neck."""
    pos = part['pos'].astype(float)
    _, weld = np.unique(pos.round(4), axis=0, return_inverse=True)
    weld = weld.reshape(-1)
    first = np.zeros(weld.max() + 1, int)
    first[weld] = np.arange(len(weld))
    t = weld[part['tri']]
    e = np.sort(np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), 1)
    e, count = np.unique(e, axis=0, return_counts=True)
    ends = pos[first[e[(count == 1) & (e[:, 0] != e[:, 1])]]]
    ends = ends[(ends[:, :, 2].min(1) > 1.40) & (np.abs(ends[:, :, 0]).max(1) < .13)]
    return np.concatenate([ends[:, 0] * (1 - s) + ends[:, 1] * s for s in np.linspace(0, 1, 9)])


def nearest(points, cloud):
    out = np.empty(len(points), int)
    for i in range(0, len(points), 200):
        out[i:i + 200] = ((points[i:i + 200, None] - cloud[None]) ** 2).sum(2).argmin(1)
    return out


def covered_skin(path, parts, shirt):
    s, n = samples(shirt)
    move = {}
    for p in parts:
        if p['club'] or 'number' in p['texture']:
            continue
        q = p['pos'].astype(float)
        z = np.where((q[:, 2] > 1.28) & (q[:, 2] < 1.62) & (np.abs(q[:, 0]) < .20))[0]
        if not len(z):
            continue
        j = nearest(q[z], s)
        v = q[z] - s[j]
        out = (v * n[j]).sum(1)
        aside = np.linalg.norm(v - out[:, None] * n[j], axis=1)
        for i in np.where((aside < .012) & (out > -DEPTH + .0005))[0]:
            move[p['pos'][z[i]].tobytes()] = (q[z[i]] - n[j[i]] * (out[i] + DEPTH)).astype('<f4')
    b = bytearray(path.read_bytes())
    count, weights = struct.unpack_from('<II', b, 8)

    def shift(at, rows, stride):
        for i in range(rows):
            new = move.get(bytes(b[at + i * stride:at + i * stride + 12]))
            if new is not None:
                b[at + i * stride:at + i * stride + 12] = new.tobytes()
    shift(16, weights, 24)
    at = 16 + weights * 24
    for _ in range(count):
        length = struct.unpack_from('<I', b, at)[0]
        club, nv, ni = struct.unpack_from('<III', b, at + 4 + length)
        if not club:
            shift(at + 16 + length, nv, 32)
        at += 16 + length + nv * 32 + ni * 4
    path.write_bytes(b)
    return len(move)


def band(model_dir, parts, shirt):
    path = model_dir / (Path(shirt['texture']).stem + '.kitmap')
    raw = path.read_bytes()
    w, h = struct.unpack_from('<II', raw, 8)
    rec = np.frombuffer(raw[16:], [('u', '<u2'), ('v', '<u2'), ('s', 'u1'), ('d', 'u1')]).reshape(h, w).copy()
    pos, _, _ = kit_mapping.rasterise(shirt, w, 0.)
    rim = edge(shirt)
    # Where two pieces of the shirt share a texel the one at the neck decides.
    corner = np.sqrt(((shirt['pos'] - rim[nearest(shirt['pos'], rim)]) ** 2).sum(1))
    neck, _, _ = kit_mapping.rasterise({**shirt, 'tri': shirt['tri'][corner[shirt['tri']].min(1) < BAND]}, w, 0.)
    at = ~np.isnan(neck[..., 0])
    pos[at] = neck[at]
    here = ~np.isnan(pos[..., 0]) & (np.nan_to_num(pos[..., 2]) > 1.25) & (np.abs(np.nan_to_num(pos[..., 0])) < .27)
    for _ in range(2):  # and the two texels round the islands, or the edge frays
        for axis, step in ((0, 1), (0, -1), (1, 1), (1, -1)):
            q, h_ = np.roll(pos, step, axis), np.roll(here, step, axis)
            new = h_ & np.isnan(pos[..., 0])
            pos[new] = q[new]
            here |= new
    p = pos[here]
    far = np.sqrt(((p - rim[nearest(p, rim)]) ** 2).sum(1))
    d = rec['d'][here]
    was = int((d & 1).sum())
    rec['d'][here] = np.where(far < BAND, (d | 1) & ~np.uint8(4), d & ~np.uint8(1))
    path.write_bytes(raw[:16] + rec.tobytes())
    return was, int((far < BAND).sum())


def folded(path, model_dir, shirt):
    """At the seams of the shoulders the flat layout of the club shirt lies over itself, so a few faces
    of the collar took the colour of the shoulder. They get corners of their own on the band."""
    raw = (model_dir / (Path(shirt['texture']).stem + '.kitmap')).read_bytes()
    w, h = struct.unpack_from('<II', raw, 8)
    bit = np.frombuffer(raw[16:], 'u1').reshape(h, w, 6)[..., 5] & 1
    rim = edge(shirt)
    k = np.array([(a, b, 1 - a - b) for a in np.linspace(0, 1, 9) for b in np.linspace(0, 1, 9) if a + b < 1.001]) * .94 + .02
    near = shirt['tri'][shirt['pos'][shirt['tri']][:, :, 2].max(1) > 1.45]
    p, uv = np.einsum('kj,tjc->tkc', k, shirt['pos'][near]), np.einsum('kj,tjc->tkc', k, shirt['uv'][near])
    far = np.sqrt(((p.reshape(-1, 3) - rim[nearest(p.reshape(-1, 3), rim)]) ** 2).sum(1)).reshape(-1, len(k))
    white = bit[np.clip((uv[..., 1] * h).astype(int), 0, h - 1), np.clip((uv[..., 0] * w).astype(int), 0, w - 1)]
    bad = {tuple(x) for x in near[(far.mean(1) < BAND - .002) & ((white == 0) & (far < BAND)).any(1)]}
    if not bad:
        return 0
    b, at = path.read_bytes(), 16
    count, weights = struct.unpack_from('<II', b, 8)
    at += weights * 24
    for _ in range(count):
        length = struct.unpack_from('<I', b, at)[0]
        texture = b[at + 4:at + 4 + length].decode()
        head = at + 4 + length
        club, nv, ni = struct.unpack_from('<III', b, head)
        start, index = head + 12, head + 12 + nv * 32
        if club and texture == shirt['texture'] and nv == len(shirt['pos']):
            tri = np.frombuffer(b, '<u4', ni, index).reshape(-1, 3).copy()
            rows = np.array([i for i, x in enumerate(tri) if tuple(x) in bad])
            extra = np.frombuffer(b, '<f4', nv * 8, start).reshape(-1, 8)[tri[rows].reshape(-1)].copy()
            extra[:, 6:8] = np.tile([[.150, .005], [.162, .005], [.156, .011]], (len(rows), 1))
            tri[rows] = nv + np.arange(3 * len(rows)).reshape(-1, 3)
            b = (b[:head] + struct.pack('<III', club, nv + len(extra), ni) + b[start:index] + extra.astype('<f4').tobytes() +
                 tri.astype('<u4').tobytes() + b[index + ni * 4:])
            path.write_bytes(b)
            return len(rows)
        at = index + ni * 4
    raise ValueError(texture)


def main():
    model_dir = Path(sys.argv[1])
    for path in sorted(model_dir.glob('*.ufgp')):
        if path.stem in OTHER_BODIES or len(sys.argv) > 2 and path.stem not in sys.argv[2:]:
            continue
        parts = ufgp.read(path)
        shirt = max((p for p in parts if p['club']), key=lambda p: p['pos'][:, 2].max())
        print(path.stem, '%d points of the skin moved,' % covered_skin(path, parts, shirt),
              'collar %d -> %d texels,' % band(model_dir, parts, shirt),
              '%d faces of it unfolded' % (folded(path, model_dir, shirt) if '_clubkit_' in shirt['texture'] else 0))


if __name__ == '__main__':
    main()
