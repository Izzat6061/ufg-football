#!/usr/bin/env python3
"""2027.57.3: no skin through the sleeves.

The skin of the arm goes on under the sleeve almost to the shoulder and is hung on the arm alone, while
the cloth over it follows the chest as well: with the elbow lifted (an arm round a team mate) a patch
of skin came through the sleeve. Nobody ever sees it there, so
* the triangles more than `ABOVE` over the hem of the sleeve, with cloth over every corner, are
  taken out;
* what is left between the hem and that line is tucked in towards the bone of the arm.
Everything below the hem keeps its place. Idempotent.
skin_under_sleeves.py <assets/media/objects/players/donor> <model>...
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-23.
"""
import os
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402
from fix_bodies import smooth  # noqa: E402

ABOVE = .045  # metres over the hem
TUCK = .45    # of the radius of the arm
ARMS = ((3, 4), (5, 6))  # shoulder, elbow in the order of the packed bones


def hide(path):
    b = path.read_bytes()
    if b[:8] != b'UFGDNR2\0':
        print(f'{path.stem}: no rig')
        return
    parts = ufgp.read(path)
    bind = np.frombuffer(b[-156:], '<f4').reshape(13, 3)
    parts_count, weight_count = struct.unpack_from('<II', b, 8)
    at = 16 + weight_count * 24
    keys = {b[i:i + 12]: b[i + 12:i + 24] for i in range(16, at, 24)}
    kit = [p for p in parts if p['club'] and 'numbers' not in p['texture']]
    fresh, out, gone, tucked = [], [], 0, 0
    for part in parts:
        length = struct.unpack_from('<I', b, at)[0]
        club, nv, ni = struct.unpack_from('<III', b, at + 4 + length)
        start = at + 16 + length
        v = np.frombuffer(b, '<f4', nv * 8, start).reshape(-1, 8).copy()
        tri = np.frombuffer(b, '<u4', ni, start + nv * 32).reshape(-1, 3).copy()
        if not club and '_skin_' in part['texture']:
            for upper, lower in ARMS:
                axis = bind[lower] - bind[upper]
                axis = axis / np.linalg.norm(axis)

                def along(p):
                    """How far down the arm, and what is left across it."""
                    d = (p - bind[upper]) @ axis
                    return d, p - bind[upper] - d[:, None] * axis

                sleeve = np.concatenate([p['pos'][p['weights'][:, upper] > .5] for p in kit])
                down, across = along(sleeve)
                angle = np.arctan2(across[:, 1], across[:, 0])
                mine = np.where(part['weights'][:, [upper, lower]].sum(1) > .5)[0]
                if not len(mine) or not len(sleeve):
                    continue
                d, r = along(v[mine, :3])
                turn = np.arctan2(r[:, 1], r[:, 0])
                # the hem over each corner of the skin: the lowest cloth in its direction
                near = np.abs((turn[:, None] - angle[None] + np.pi) % (2 * np.pi) - np.pi) < np.radians(35)
                hem = np.where(near, down[None], -np.inf).max(1)
                over = hem - d  # metres the corner is under the cloth
                under = np.zeros(nv, bool)
                under[mine] = over > ABOVE
                keep = ~under[tri].all(1)
                if keep.all():  # it has been here before
                    continue
                gone += int((~keep).sum())
                tri = tri[keep]
                left = np.zeros(nv, bool)
                left[tri] = True
                share = 1 - TUCK * smooth(.004, .030, over)
                for i, s, x in zip(mine, share, r):
                    if s < 1 and left[i]:
                        code = keys[v[i, :3].astype('<f4').tobytes()]
                        v[i, :3] -= x * (1 - s)
                        fresh.append(v[i, :3].astype('<f4').tobytes() + code)
                        tucked += 1
        out.append(b[at:at + 4 + length] + struct.pack('<III', club, nv, tri.size) + v.astype('<f4').tobytes() + tri.astype('<u4').tobytes())
        at = start + nv * 32 + ni * 4
    if not gone:
        print(f'{path.stem}: nothing under the sleeves')
        return
    new = path.with_suffix('.new')
    new.write_bytes(b[:8] + struct.pack('<II', parts_count, weight_count + len(fresh)) + b[16:16 + weight_count * 24] + b''.join(fresh) + b''.join(out) + b[at:])
    os.replace(new, path)
    print(f'{path.stem}: {gone} skin triangles under the sleeves taken out, {tucked} corners tucked in')


if __name__ == '__main__':
    for name in sys.argv[2:]:
        hide(Path(sys.argv[1]) / (name + '.ufgp'))
