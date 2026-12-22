#!/usr/bin/env python3
"""Rows of folding seats for the two tiers (2027.55): one record per block of a row, taken from the
places of the supporters' cards in the stadium mesh, so a seat stands behind every one of them.

  media/objects/stadiums/test/seat_rows.bin   int32 count, then 7 float32 per row block:
      x0 y0 x1 y1 (the two ends of the seat line, half a seat past the last seats), z of the
      step's floor, ax ay (unit vector towards the pitch)

    python3 seat_rows.py
UFG_MODIFIED_NOTICE: UFG Football 2027 crowd tooling, 2026-12-22.
"""
import re
import struct
from pathlib import Path

import numpy as np

STADIUM = (Path(__file__).resolve().parents[2] /
           'project/app/src/main/assets/media/objects/stadiums/test')
PITCH = 2 / 3      # distance between two seats
CARD_TO_FLOOR = .249
BACK = .70         # the seat's back stands this far behind the front edge of the step


def main():
    text = (STADIUM / 'mobile_stadium.ase').read_text(errors='replace')
    out = []
    for block in text.split('*GEOMOBJECT')[1:]:
        if not re.search(r'\*NODE_NAME "seats\d+"', block):
            continue
        v = np.array([[float(x) for x in q] for q in re.findall(
            r'\*MESH_VERTEX\s+\d+\s+(\S+)\s+(\S+)\s+(\S+)', block)])
        v = v[:len(v) // 4 * 4].reshape(-1, 4, 3)
        centre = (v[:, 0] + v[:, 1]) / 2  # bottom edge of each card
        across = v[0, 1, :2] - v[0, 0, :2]
        across /= np.linalg.norm(across)
        ahead = np.array([across[1], -across[0]])
        # a mesh can hold several rows (corners): split by height and by distance along the normal
        key = np.round(np.stack([centre[:, 2], centre[:, :2] @ ahead], 1), 1)
        for k in np.unique(key, axis=0):
            c = centre[(key == k).all(1)]
            t = np.sort(c[:, :2] @ across)
            for run in np.split(t, np.flatnonzero(np.diff(t) > PITCH * 1.5) + 1):
                origin = ahead * (c[:, :2] @ ahead).mean()
                face = ahead * (-1 if ahead @ c[0, :2] > 0 else 1)
                a = origin + across * (run[0] - PITCH / 2) - face * BACK
                b = origin + across * (run[-1] + PITCH / 2) - face * BACK
                out.append((*a, *b, c[0, 2] - CARD_TO_FLOOR, *face))
    seats = sum(np.hypot(r[2] - r[0], r[3] - r[1]) / PITCH for r in out)
    (STADIUM / 'seat_rows.bin').write_bytes(
        struct.pack('<i', len(out)) + np.array(out, '<f4').tobytes())
    print(len(out), 'row blocks', round(seats), 'seats')


if __name__ == '__main__':
    main()
