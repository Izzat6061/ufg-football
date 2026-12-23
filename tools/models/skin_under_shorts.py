#!/usr/bin/env python3
"""2027.57.1: no skin through the shorts.

On ronaldo and neymar the skin of the thighs goes on under the shorts up to the hips and is hung on one
bone, while the cloth over it follows both legs: in a wide stride or a shot it came through the
shorts at the crotch. Nobody ever sees it there, so
* the triangles more than `ABOVE` of the height over the hem, with cloth over every corner, are
  taken out;
* what is left between the hem and that line is tucked in towards the bone of the thigh.
Everything below the hem keeps its place. Idempotent.
skin_under_shorts.py <assets/media/objects/players/donor> <model>=<hem of the shorts, of the height> ...
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
"""
import os
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402
from fix_bodies import smooth  # noqa: E402

ABOVE = .045
CLOTH = .09  # metres from the skin to a corner of the cloth over it
TUCK = .30   # of the radius of the thigh


def hide(path, hem):
    parts = ufgp.read(path)
    h = max(p['pos'][:, 2].max() for p in parts)
    cloth = np.concatenate([p['pos'][np.unique(p['tri'])] for p in parts if p['club']])
    cloth = cloth[(cloth[:, 2] > hem * h) & (cloth[:, 2] < .68 * h)]
    b = path.read_bytes()
    parts_count, weight_count = struct.unpack_from('<II', b, 8)
    at = 16 + weight_count * 24
    keys = {b[i:i + 12]: b[i + 12:i + 24] for i in range(16, at, 24)}
    fresh, out, gone, tucked = [], [], 0, 0
    for part in parts:
        length = struct.unpack_from('<I', b, at)[0]
        club, nv, ni = struct.unpack_from('<III', b, at + 4 + length)
        start = at + 16 + length
        v = np.frombuffer(b, '<f4', nv * 8, start).reshape(-1, 8).copy()
        tri = np.frombuffer(b, '<u4', ni, start + nv * 32).reshape(-1, 3).copy()
        if not club and '_skin_' in part['texture']:
            p, z, w = v[:, :3], v[:, 2] / h, part['weights']
            legs = (w[:, 3:7].sum(1) < .05) & (np.abs(p[:, 0]) < .25) & (z < .62)
            under = np.zeros(nv, bool)
            for i in np.where(legs & (z > hem + ABOVE))[0]:
                under[i] = (np.linalg.norm(cloth - p[i], axis=1) < CLOTH).any()
            keep = ~under[tri].all(1)
            if not keep.all():  # else it has been here before
                gone += int((~keep).sum())
                tri = tri[keep]
                for side in (-1, 1):
                    mine = np.where(legs & (p[:, 0] * side > 0) & (z > hem - .02) & (z < hem + ABOVE + .02))[0]
                    if not len(mine):
                        continue
                    lo, hi = p[mine, :2].min(0), p[mine, :2].max(0)
                    bone = (lo + hi) / 2
                    share = 1 - TUCK * smooth(hem + .002, hem + .030, z[mine])
                    moved = share < 1
                    for i, s in zip(mine[moved], share[moved]):
                        code = keys[v[i, :3].astype('<f4').tobytes()]
                        v[i, :2] = bone + (v[i, :2] - bone) * s
                        fresh.append(v[i, :3].astype('<f4').tobytes() + code)
                        tucked += 1
        out.append(b[at:at + 4 + length] + struct.pack('<III', club, nv, tri.size) + v.astype('<f4').tobytes() + tri.astype('<u4').tobytes())
        at = start + nv * 32 + ni * 4
    if not gone:
        print(f'{path.stem}: nothing under the shorts')
        return
    new = path.with_suffix('.new')
    new.write_bytes(b[:8] + struct.pack('<II', parts_count, weight_count + len(fresh)) + b[16:16 + weight_count * 24] + b''.join(fresh) + b''.join(out) + b[at:])
    os.replace(new, path)
    print(f'{path.stem}: {gone} skin triangles under the shorts taken out, {tucked} corners tucked in')


if __name__ == '__main__':
    for item in sys.argv[2:]:
        name, hem = item.split('=')
        hide(Path(sys.argv[1]) / (name + '.ufgp'), float(hem))
