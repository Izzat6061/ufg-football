#!/usr/bin/env python3
"""2027.58: no skin through the kit.

The arms and the legs of the models go on under the sleeves and the shorts up to the shoulder and
the hip. In a wide movement - a shot, a dive, a landing - the body there bends a little otherwise
than the cloth and came out of it as a hole in the shorts or in a sleeve. Skin that lies under
cloth deeper than a few centimetres from the edge of the sleeve or of the shorts can never be seen: it goes.
What is left under the edge moves a few millimetres inwards, more the deeper it lies.
Run ONCE after flat_belly.py: covered_skin.py <assets/media/objects/players/donor> [model ...]
(a second run would move the skin inwards again).
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
"""
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402
from fix_bodies import rewrite  # noqa: E402

# limb of ufgp.BONES: how much skin stays under the edge, how far it moves in, over which depth (m).
# The arms turn most (a dive, arms thrown up): little stays in the sleeve.
LIMBS = {3: (.024, .020, .030), 5: (.024, .020, .030), 7: (.055, .012, .050), 10: (.055, .012, .050),
         0: (.020, .012, .030), 1: (.020, .012, .030)}  # hips, chest: some models are whole men under the shirt
NECK = 1.30  # what the collar shows stays


def covered(points, normals, cloth):
    """Does the cloth (triangles [n,3,3]) lie outside these points, no further than 9 cm?"""
    a, e1, e2 = cloth[:, 0], cloth[:, 1] - cloth[:, 0], cloth[:, 2] - cloth[:, 0]
    middle, size = cloth.mean(1), np.sqrt(((cloth - cloth.mean(1)[:, None]) ** 2).sum(2)).max(1)
    out = np.zeros(len(points), bool)
    for i, (p, n) in enumerate(zip(points, normals)):
        near = ((middle - p) ** 2).sum(1) < (.095 + size) ** 2
        if not near.any():
            continue
        A, E1, E2 = a[near], e1[near], e2[near]
        h = np.cross(n, E2)
        det = (E1 * h).sum(1)
        ok = np.abs(det) > 1e-12
        inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
        s = p - A
        u = (s * h).sum(1) * inv
        q = np.cross(s, E1)
        v, t = (q @ n) * inv, (E2 * q).sum(1) * inv
        out[i] = (ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > -.012) & (t < .09)).any()
    return out


def hem(z, under):
    """The height from which on the cloth lies all around the limb; None: nowhere."""
    step = .02
    rings = []
    for low in np.arange(z.min(), z.max(), step):
        ring = (z >= low) & (z < low + step)
        rings.append((low, under[ring].mean() if ring.sum() >= 5 else None))
    known = [(low, part) for low, part in rings if part is not None]
    for (low, part), (_, above) in zip(known, known[1:]):
        if part >= .55 and part + above >= 1.25:
            return low
    return None


def work(path):
    parts = ufgp.read(path)
    cloth = [p['pos'][p['tri']] for p in parts if 'kit_' in p['texture']]
    if not cloth:
        return f'{path.stem}: no kit'
    cloth = np.concatenate(cloth)
    seam = {p.tobytes() for part in parts if '_skin_' not in part['texture'] for p in part['pos']}
    moves, deep, before, cut, hems = {}, {}, 0, 0, []
    for number, part in enumerate(parts):
        if '_skin_' not in part['texture']:
            continue
        pos, bone = part['pos'], part['weights'].argmax(1)
        n = part['normal'] / np.maximum(np.linalg.norm(part['normal'], axis=1, keepdims=True), 1e-9)
        far, k = np.zeros(len(pos), bool), np.zeros(len(pos))
        for limb, (keep, inwards, over) in LIMBS.items():
            at = np.flatnonzero((bone == limb) & (pos[:, 2] > .42) & ((limb != 1) | (pos[:, 2] < NECK)))
            if len(at) < 20:
                continue
            under = covered(pos[at].astype(float), n[at].astype(float), cloth.astype(float))
            edge = hem(pos[at, 2], under)
            if edge is None:
                continue
            hems.append(round(float(edge), 2))
            deepness = pos[at, 2] - edge
            far[at] = deepness > keep
            t = np.clip(deepness / over, 0, 1)
            k[at] = t * t * (3 - 2 * t) * inwards
        gone = far[part['tri']].all(1)
        before += len(part['tri'])
        cut += gone.sum()
        if gone.any():
            deep[number] = far
        for i in np.flatnonzero(k > 0):
            moves[pos[i].tobytes()] = (pos[i] - n[i] * k[i]).astype(np.float32)
    if any(at in seam for at in moves):
        return f'{path.stem}: skin and kit are one surface, nothing lies under the cloth'
    if not moves:
        return f'{path.stem}: nothing under the cloth'

    def shape(p):
        out = p.copy()
        for i, row in enumerate(p):
            new = moves.get(row.tobytes())
            if new is not None:
                out[i] = new
        return out

    order = iter(range(len(parts)))  # rewrite() goes through the parts in the same order

    def drop(_texture, _v, idx):
        far = deep.get(next(order))
        if far is None:
            return idx
        tri = idx.reshape(-1, 3)
        return tri[~far[tri].all(1)].reshape(-1)
    rewrite(path, shape, drop)
    return f'{path.stem}: {cut} of {before} triangles of skin under the cloth removed, {len(moves)} points moved in, edges {hems}'


if __name__ == '__main__':
    folder = Path(sys.argv[1])
    names = sys.argv[2:] or sorted(p.stem for p in folder.glob('*.ufgp'))
    with ProcessPoolExecutor(4) as pool:
        for line in pool.map(work, [folder / (n + '.ufgp') for n in names]):
            print(line, flush=True)
