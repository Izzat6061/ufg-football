#!/usr/bin/env python3
"""2027.58: an athlete's front.

Seen from the side the shirt of several models went straight down from the chest: the belly was
as far out as the chest (on ronaldo and neymar to the millimetre), and in a walk that read as a
round belly. The front of the shirt between the hem and the chest is brought in until the belly
lies BEHIND the chest by at least `IN`; the sides follow a little, the back, the chest, the
shorts and the arms keep their place. The field is smooth, so folds, numbers and prints stay.
Vertices and the keys of the weight table move by the same float32 maths. Idempotent: a model
whose belly is already flat is left alone.
Run after fix_bodies.py: flat_belly.py <assets/media/objects/players/donor> [model ...]
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402
from fix_bodies import rewrite, smooth  # noqa: E402

IN = .024
LOW, FULL0, FULL1, HIGH = .515, .575, .655, .725  # of the height: hem, belly, ribs, chest


def fronts(path):
    parts = ufgp.read(path)
    pos = np.concatenate([p['pos'] for p in parts])
    arms = np.concatenate([p['weights'] for p in parts])[:, 3:7].sum(1) > .3
    h = pos[:, 2].max()
    z = pos[:, 2] / h
    body = ~arms & (np.abs(pos[:, 0]) < .10)

    def front(at):
        band = body & (np.abs(z - at) < .013) & (pos[:, 1] < 0)
        return -pos[band, 1].min() if band.any() else np.nan
    chest = np.nanmax([front(a) for a in (.69, .705, .72)])
    belly = np.nanmax([front(a) for a in (.58, .60, .62, .64)])
    return h, chest, belly


def flatten(path):
    h, chest, belly = fronts(path)
    gives = belly - (chest - IN)
    if gives < .002:
        print(f'{path.stem}: chest {chest * 100:.1f} cm, belly {belly * 100:.1f} cm - flat already')
        return
    share = gives / belly

    def shape(p):
        z = p[:, 2] / h
        k = smooth(LOW, FULL0, z) * (1 - smooth(FULL1, HIGH, z))
        k = k * (1 - smooth(.13, .22, np.abs(p[:, 0]).astype(float)))  # the arms hang beside it
        out = p.copy()
        y = p[:, 1].astype(float)
        out[:, 1] = np.where(y < 0, y * (1 - share * k), y)
        return out.astype(np.float32)
    rewrite(path, shape)
    print(f'{path.stem}: belly {belly * 100:.1f} -> {fronts(path)[2] * 100:.1f} cm, chest {chest * 100:.1f} cm')


if __name__ == '__main__':
    folder = Path(sys.argv[1])
    for name in sys.argv[2:] or sorted(p.stem for p in folder.glob('*.ufgp')):
        flatten(folder / (name + '.ufgp'))
