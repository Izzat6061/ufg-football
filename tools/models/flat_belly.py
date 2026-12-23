#!/usr/bin/env python3
"""2027.57.1: an athlete's front.

Seen from the side the shirt of the models went straight down from the chest: the belly and the
waistband were as far out as the chest (on ronaldo and neymar to the millimetre), and in a walk
that read as a round belly. A sportsman's line goes in under the ribs. The front of the body is
brought to that line: the belly `BELLY` behind the chest, the waistband and the hem `HEM` behind
it. The back, the chest, the thighs and the arms keep their place, and all layers (skin, shirt,
shorts) move by one smooth field, so nothing shows through and folds, numbers and prints stay;
the normals turn with the surface.
Vertices and the keys of the weight table move by the same float32 maths. Idempotent: a front
that is already inside the line is left alone.
Run after fix_bodies.py: flat_belly.py <assets/media/objects/players/donor> [model ...]
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402
from fix_bodies import rewrite, smooth  # noqa: E402

BELLY, HEM = .028, .013
STEPS = np.arange(.44, .74, .005)  # of the height


def front(path):
    """How far the middle of the body reaches forward at every step of the height."""
    parts = ufgp.read(path)
    pos = np.concatenate([p['pos'] for p in parts])
    arms = np.concatenate([p['weights'] for p in parts])[:, 3:7].sum(1) > .3
    h = pos[:, 2].max()
    z = pos[:, 2] / h
    body = ~arms & (np.abs(pos[:, 0]) < .10) & (pos[:, 1] < 0)
    out = [-pos[body & (np.abs(z - a) < .013), 1].min(initial=0.) for a in STEPS]
    chest = max(out[int(np.argmin(np.abs(STEPS - a)))] for a in (.71, .72, .73))
    return h, chest, np.array(out)


def line(chest):
    """The line of the front: nothing is asked of the thighs and of the chest."""
    knots = [(.44, .02), (.468, .0), (.492, -HEM), (.535, -HEM), (.580, -BELLY), (.640, -BELLY), (.700, -.004), (.725, .02)]
    z, d = np.array(knots).T
    return chest + np.interp(STEPS, z, d)


def flatten(path):
    h, chest, before = front(path)
    gives = np.maximum(before - line(chest), 0) / np.maximum(before, 1e-3)
    k = np.exp(-.5 * (np.arange(-6, 7) / 2.2) ** 2)
    gives = np.convolve(np.pad(gives, 6, 'edge'), k / k.sum(), 'valid') * smooth(.44, .475, STEPS) * (1 - smooth(.655, .70, STEPS))
    if gives.max() * chest < .008:
        print(f'{path.stem}: flat already')
        return

    def share(x, z):
        return np.interp(z / h, STEPS, gives, 0, 0) * (1 - smooth(.13, .22, np.abs(x)))  # the arms hang beside it

    def shape(p):
        x, y, z = p.astype(float).T
        out = p.copy()
        out[:, 1] = np.where(y < 0, y * (1 - share(x, z)), y)
        return out.astype(np.float32)

    def turn(p, n):
        """The light must see the new line too: the normals of the moved surface."""
        x, y, z = p.astype(float).T
        n, e = n.astype(float), 1e-3
        s = share(x, z)
        out = n.copy()
        out[:, 1] = n[:, 1] / (1 - s)
        out[:, 0] += n[:, 1] * y * (share(x + e, z) - share(x - e, z)) / (2 * e) / (1 - s)
        out[:, 2] += n[:, 1] * y * (share(x, z + e) - share(x, z - e)) / (2 * e) / (1 - s)
        out *= (np.linalg.norm(n, axis=1) / np.maximum(np.linalg.norm(out, axis=1), 1e-9))[:, None]
        return np.where((y < 0)[:, None], out, n).astype(np.float32)
    rewrite(path, shape, turn=turn)
    after = front(path)[2]
    at = lambda v, a: v[int(np.argmin(np.abs(STEPS - a)))] * 100
    print(f'{path.stem}: chest {chest * 100:.1f} cm, belly {at(before, .61):.1f} -> {at(after, .61):.1f}, hem {at(before, .515):.1f} -> {at(after, .515):.1f}')


if __name__ == '__main__':
    folder = Path(sys.argv[1])
    for name in sys.argv[2:] or sorted(p.stem for p in folder.glob('*.ufgp')):
        flatten(folder / (name + '.ufgp'))
