#!/usr/bin/env python3
"""2027.54: a level upper edge of the socks on the three squad bodies.

prepare_squad.py split the source body into skin and socks by whole triangles, so the edge of the
sock ran in a zigzag of up to 4 cm around the knee: in the close shots the socks looked torn. The
vertices on that edge (shared by the sock and the skin) are put at one height, half way between the
highest ring that is all sock and the lowest ring that is all skin; nothing else moves.
Rebuild the shared sock map afterwards: kit_mapping.py <donor> squad_luka.
Idempotent. Usage: level_socks.py <assets/media/objects/players/donor>
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402
from fit_limbs import SQUAD, Model  # noqa: E402

KNEE = (.30, .60)  # metres: the edge at the boot is under the boot and stays


def corners(part):
    return {part['pos'][i].astype('<f4').tobytes() for i in np.unique(part['tri'])}


def level(path):
    parts = ufgp.read(path)
    sock = corners(next(p for p in parts if p['texture'].endswith('_squad_kit_12.png')))
    skin = corners(next(p for p in parts if p['texture'].endswith(f'_{path.stem}_skin_0.jpg')))
    model = Model(path)
    keys = [k.tobytes() for k in model.key]
    z = model.p[:, 2].copy()
    near = (z > KNEE[0]) & (z < KNEE[1])
    in_sock = np.array([k in sock for k in keys]) & near
    in_skin = np.array([k in skin for k in keys]) & near
    for side in (1, -1):
        leg = model.p[:, 0] * side > 0
        edge = leg & in_sock & in_skin
        low, high = z[leg & in_sock & ~in_skin].max(), z[leg & in_skin & ~in_sock].min()
        if not edge.any() or high <= low:
            raise ValueError(f'{path.name}: no clean edge ({low:.4f}, {high:.4f})')
        height = (low + high) / 2
        print(f'{path.stem} {"left" if side > 0 else "right"}: {edge.sum()} vertices '
              f'{z[edge].min():.4f}..{z[edge].max():.4f} -> {height:.4f}')
        model.p[edge, 2] = height
    model.save()


def main():
    for name in SQUAD:
        level(Path(sys.argv[1]) / f'{name}.ufgp')


if __name__ == '__main__':
    main()
