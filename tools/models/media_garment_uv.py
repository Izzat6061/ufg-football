#!/usr/bin/env python3
"""The club layout for the garments of Farrukh, Abdujabborov and Israilov (2027.54).

project/tools/club_kit_uv.js laid their shirt over the rows 0-576 of the club kit sheet and their
shorts over the two sock panels (588-764). Every other model reads the sheet as its template is
labelled - shirt to 412, shorts 418-576, socks 588-764 (kit_mapping.py) - so in a match these three
had a waistband across the belly, sock bands on the thighs and shorts in the colour of the socks.
This rewrites the UVs of the garment part (nothing else, in place) to the common layout:

* shirt: the chest keeps its scale (badges stay round), below it the rows are drawn together so
  that the hem ends at 411; the sides stay inside the shirt panels;
* shorts: front and back panels, waist to hem; socks: unchanged.
Run once after import_donor_players.js, before kit_mapping.py; a converted model is recognised and
left alone.  media_garment_uv.py <assets/media/objects/players/donor>
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
"""
import struct
import sys
from pathlib import Path

import numpy as np

MODELS = ('farrukh', 'abdujabborov', 'israilov')
SHEET = 1024.
CHEST = 120.                         # rows above keep their place
WAIST = 1.03                         # metres: between the ring at the waist and the next one
FRONT, BACK = (110., 401.), (622., 913.)  # shirt and shorts panels, a little inside the edge


def garment(b):
    """Offset of the club garment part (its texture length), vertices and triangles."""
    parts, weights = struct.unpack_from('<II', b, 8)
    at = 16 + weights * 24
    for _ in range(parts):
        n, = struct.unpack_from('<I', b, at)
        texture = b[at + 4:at + 4 + n].decode()
        _, nv, ni = struct.unpack_from('<III', b, at + 4 + n)
        data = at + 16 + n
        if '_clubkit_' in texture:
            return data, np.frombuffer(b, '<f4', nv * 8, data).reshape(nv, 8).copy(), \
                np.frombuffer(b, '<u4', ni, data + nv * 32).reshape(-1, 3).astype(int)
        at = data + nv * 32 + ni * 4
    raise ValueError('no club garment')


def convert(path):
    b = path.read_bytes()
    at, v, tri = garment(b)
    old_size = v.nbytes + tri.size * 4
    uv = v[:, 6:8].astype(float) * SHEET
    z = v[:, 2].astype(float)
    legs = (uv[tri][:, :, 1].min(1) >= 580) & (z[tri].mean(1) > .5)
    if not legs.any():  # already between the shirt and the socks
        return None
    # The importer split shirt and shorts by triangle centres: a row of teeth. The row of
    # triangles above the ring at the waist all goes to the shirt (own vertices, the importer's
    # formula for the shirt).
    teeth = np.where(legs & (z[tri].max(1) > WAIST))[0]
    body = (uv[:, 1] < 560) & (np.abs(v[:, 0]) < .1) & (z < 1.4)
    high = np.median(uv[body, 1] / SHEET / .9 + z[body])
    for t in teeth:
        new = v[tri[t]].copy()
        side = 1 if new[:, 1].mean() < 0 else -1
        new[:, 6] = (.25 if side > 0 else .75) + side * new[:, 0] * .9
        new[:, 7] = (high - new[:, 2]) * .9
        tri[t] = np.arange(3) + len(v)
        v = np.concatenate([v, new])
    legs[teeth] = False
    uv = v[:, 6:8].astype(float) * SHEET
    z = v[:, 2].astype(float)
    shorts = np.zeros(len(v), bool)
    shorts[tri[legs]] = True
    shirt = (uv[:, 1] < 580) & ~shorts
    hem = uv[shirt, 1].max()
    # Shirt
    s = uv[shirt]
    low = s[:, 1] > CHEST
    s[low, 1] = CHEST + (s[low, 1] - CHEST) * (411. - CHEST) / (hem - CHEST)
    below = s[:, 1] > 165  # below the sleeves
    front = s[:, 0] < SHEET / 2
    for side, (a, e) in ((front, FRONT), (~front, BACK)):
        s[below & side, 0] = np.clip(s[below & side, 0], a, e)
    uv[shirt] = s
    # Shorts: undo the importer's formula across (club_kit_uv.js), then the panels of the template.
    q = uv[shorts] / SHEET
    front = q[:, 0] < .271
    t = np.where(front, (q[:, 0] - .007) / .257, (q[:, 0] - .278) / .257)  # both along the sheet
    top, bottom = z[shorts].max(), z[shorts].min()
    uv[shorts] = np.c_[np.where(front, FRONT[0] + t * (FRONT[1] - FRONT[0]),
                                BACK[0] + t * (BACK[1] - BACK[0])),
                       420. + (top - z[shorts]) / (top - bottom) * 154.]
    v[:, 6:8] = uv / SHEET
    head = b[:at - 8] + struct.pack('<II', len(v), tri.size)
    path.write_bytes(head + v.astype('<f4').tobytes() + tri.astype('<u4').tobytes() +
                     b[at + old_size:])
    return int(shirt.sum()), int(shorts.sum()), len(teeth), hem, bottom, top, z[shirt].min()


def main():
    for model in MODELS:
        done = convert(Path(sys.argv[1]) / f'{model}.ufgp')
        print(model, 'already in the club layout' if done is None else
              'shirt %d, shorts %d vertices, %d teeth; the hem was at row %.0f; shorts z %.2f-%.2f, '
              'shirt from %.2f' % done)


if __name__ == '__main__':
    main()
