#!/usr/bin/env python3
"""Shirt numbers for the donor player models (2027.18).

1. Renders the digit atlas media/objects/players/donor/ufg_numbers.png: 16 cells of 128 x 256
   (cells 0-9 the digits, 10-15 empty), Ubuntu Bold (shipped with the game, Ubuntu Font
   Licence) condensed like football numbers. R = fill, G = outline, A = coverage; the game
   colours it per team (fill and outline contrasting with the shirt).
2. Adds a thin number layer to each model (.ufgp): three digit slots on the back (tens, units,
   a centred single digit), three small ones on the chest and three on the left leg of the
   shorts. Every slot is a 4 x 6 grid ray-cast onto the shirt surface and lifted 6 mm, with
   the bone weights of the cloth underneath, so it bends and moves with the shirt.
   Each vertex's u is 2 * slot + local u (the game picks the digit per player and rewrites it).
Run after project/tools/import_donor_players.js (which rewrites the .ufgp) and before
tools/models/kit_mapping.py:  shirt_numbers.py <assets/media/objects/players/donor>
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-06.
"""
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ATLAS = 'media/objects/players/donor/ufg_numbers.png'
CELL_W, CELL_H, CELLS = 128, 256, 16
LIFT = .009  # 2027.20: 9 mm (6 mm let football_player's folds poke through)
NX, NZ = 8, 12  # 2027.20: denser, follows the cloth (4 x 6 left the shirt above the digits)
SKIP = {'hammaga'}  # the old generic body, only shown in the menu reveal


def is_garment(texture):
    return '_kit_' in texture or '_clubkit_' in texture


def atlas(out_path):
    font = ImageFont.truetype(str(ROOT / 'project/app/src/main/assets/media/fonts/ubuntu/Ubuntu-B.ttf'), 300)
    img = np.zeros((CELL_H, CELL_W * CELLS, 4), np.uint8)
    for d in range(10):
        big = Image.new('L', (400, 400), 0)
        draw = ImageDraw.Draw(big)
        draw.text((200, 200), str(d), font=font, fill=255, anchor='mm')
        box = big.getbbox()
        glyph = big.crop(box)
        # Football numbers: tall and condensed, filling the cell with room for the outline.
        h = CELL_H - 34
        w = min(CELL_W - 26, int(glyph.width * h / glyph.height * .78))
        glyph = glyph.resize((w, h), Image.LANCZOS)
        fill = Image.new('L', (CELL_W, CELL_H), 0)
        fill.paste(glyph, ((CELL_W - w) // 2, (CELL_H - h) // 2))
        outline = fill.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(.8))
        f = np.asarray(fill, float) / 255
        o = np.asarray(outline, float) / 255
        cell = img[:, d * CELL_W:(d + 1) * CELL_W]
        cell[..., 0] = (f * 255).astype(np.uint8)
        cell[..., 1] = (np.clip(o - f, 0, 1) * 255).astype(np.uint8)
        cell[..., 2] = 0
        cell[..., 3] = (np.maximum(f, o) * 255).astype(np.uint8)
    Image.fromarray(img, 'RGBA').save(out_path)


def read_raw(path):
    b = Path(path).read_bytes()
    assert b[:8] == b'UFGDNR2\0', path
    parts_count, weight_count = struct.unpack_from('<II', b, 8)
    at = 16
    weights_raw = b[at:at + weight_count * 24]
    at += weight_count * 24
    parts_raw = []
    for _ in range(parts_count):
        start = at
        length = struct.unpack_from('<I', b, at)[0]
        texture = b[at + 4:at + 4 + length].decode()
        at += 4 + length
        _, nv, ni = struct.unpack_from('<III', b, at)
        at += 12 + nv * 32 + ni * 4
        parts_raw.append((texture, b[start:at]))
    return weight_count, weights_raw, parts_raw, b[at:]


def raycast(origins, direction, tri_pos):
    """First hit of each ray (Moller-Trumbore): triangle index and barycentrics, or -1."""
    v0, v1, v2 = tri_pos[:, 0], tri_pos[:, 1], tri_pos[:, 2]
    e1, e2 = v1 - v0, v2 - v0
    p = np.cross(direction, e2)
    det = np.einsum('ij,ij->i', e1, p)
    ok = np.abs(det) > 1e-12
    inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
    hits = []
    for o in origins:
        t_vec = o - v0
        u = np.einsum('ij,ij->i', t_vec, p) * inv
        q = np.cross(t_vec, e1)
        v = (q @ direction) * inv
        t = np.einsum('ij,ij->i', e2, q) * inv
        m = ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 0)
        if not m.any():
            hits.append((-1, None, None))
            continue
        i = np.where(m)[0][np.argmin(t[m])]
        hits.append((i, np.array([1 - u[i] - v[i], u[i], v[i]]), t[i]))
    return hits


def slots(height):
    """(centre x, top z, bottom z, width, side) of every digit slot, side +1 back / -1 front."""
    s = []
    top, bottom, w = .745 * height, .615 * height, .118
    for x in (.064, -.064, 0.):  # back, seen from behind: tens on the player's left (+x)
        s.append((x, top, bottom, w, 1))
    top, bottom, w = .735 * height, .690 * height, .046
    for x in (-.025, .025, 0.):  # chest, seen from the front: tens on the player's right (-x)
        s.append((x, top, bottom, w, -1))
    top, bottom, w = .505 * height, .468 * height, .036
    for x in (.075, .113, .094):  # shorts, front of the left leg
        s.append((x, top, bottom, w, -1))
    return s


def number_layer(parts, height):
    garment = [p for p in parts]
    tri_pos = np.concatenate([p['pos'][p['tri']] for p in garment])
    tri_nrm = np.concatenate([p['normal'][p['tri']] for p in garment])
    tri_w = np.concatenate([p['weights'][p['tri']] for p in garment])
    verts, idx, weights = [], [], []
    for k, (cx, top, bottom, w, side) in enumerate(slots(height)):
        direction = np.array([0., -side, 0.])
        xs = cx + (np.arange(NX + 1) / NX - .5) * w * side * -1  # local u runs left->right as seen
        zs = top - (np.arange(NZ + 1) / NZ) * (top - bottom)
        grid = []
        for j, z in enumerate(zs):
            origins = [np.array([x, side * 1.5, z]) for x in xs]
            for i, (o, (t_i, bary, _)) in enumerate(zip(origins, raycast(origins, direction, tri_pos))):
                grid.append((i, j, o, t_i, bary))
        good = [g for g in grid if g[3] >= 0]
        if len(good) < len(grid) * .8:
            raise ValueError(f'slot {k}: the shirt surface was not found under the number')
        base = len(verts)
        for i, j, o, t_i, bary in grid:
            if t_i < 0:  # rare gap: borrow the nearest hit of the same row
                near = min(good, key=lambda g: abs(g[0] - i) + 10 * abs(g[1] - j))
                t_i, bary = near[3], near[4]
                o = np.array([o[0], o[1], o[2]])
            p = bary @ tri_pos[t_i]
            hit = np.array([o[0], p[1], o[2]])
            n = bary @ tri_nrm[t_i]
            n /= max(np.linalg.norm(n), 1e-9)
            if n[1] * side < 0:
                n = -n
            wt = bary @ tri_w[t_i]
            verts.append(np.r_[hit + n * LIFT, n, 2 * k + i / NX, j / NZ])
            weights.append((hit + n * LIFT, wt))
        for j in range(NZ):
            for i in range(NX):
                a, b = base + j * (NX + 1) + i, base + j * (NX + 1) + i + 1
                c, d = base + (j + 1) * (NX + 1) + i, base + (j + 1) * (NX + 1) + i + 1
                for t in ((a, c, b), (b, c, d)):
                    pa, pb, pc = (verts[t[0]][:3], verts[t[1]][:3], verts[t[2]][:3])
                    face = np.cross(pb - pa, pc - pa)
                    out = verts[t[0]][3:6]
                    idx.extend(t if np.dot(face, out) > 0 else (t[0], t[2], t[1]))
    return np.array(verts, np.float32), np.array(idx, np.uint32), weights


def encode(weight_vector):
    """Three strongest bones, renormalised after dropping the negligible ones: the game's
    loader rejects weights that do not add up to 1 within 0.0001."""
    order = [int(b) for b in np.argsort(-weight_vector)[:3]]
    w = np.array([weight_vector[b] for b in order], float)
    keep = (w > .02) | (np.arange(3) == 0)
    w = np.where(keep, w, 0)
    w = w / w.sum()
    enc = [b * 10 + float(x) * 9 if k else 0. for b, x, k in zip(order, w, keep)]
    # float32 round trip, as the game reads it
    dec = [(np.float32(e) - np.floor(np.float32(e) * np.float32(.1)) * 10) / 9 for e in enc]
    assert abs(sum(dec) - 1) < 5e-5, (enc, dec)
    return enc


def add_layer(model_dir, model):
    path = model_dir / f'{model}.ufgp'
    weight_count, weights_raw, parts_raw, tail = read_raw(path)
    if any(t.endswith('ufg_numbers.png') for t, _ in parts_raw):
        return None  # already done (the importer rewrites the file without it)
    parts = [p for p in ufgp.read(path) if is_garment(p['texture'])]
    height = max(p['pos'][:, 2].max() for p in ufgp.read(path))
    verts, idx, weights = number_layer(parts, height)
    new_weights = b''.join(struct.pack('<6f', *pos, *encode(w)) for pos, w in weights)
    name = ATLAS.encode()
    part = (struct.pack('<I', len(name)) + name + struct.pack('<III', 0, len(verts), len(idx)) +
            verts.astype('<f4').tobytes() + idx.astype('<u4').tobytes())
    out = (b'UFGDNR2\0' + struct.pack('<II', len(parts_raw) + 1, weight_count + len(weights)) +
           weights_raw + new_weights + b''.join(r for _, r in parts_raw) + part + tail)
    path.write_bytes(out)
    return len(verts), len(idx) // 3


def main():
    model_dir = Path(sys.argv[1])
    atlas(model_dir / Path(ATLAS).name)
    for path in sorted(model_dir.glob('*.ufgp')):
        if path.stem in SKIP:
            continue
        try:
            done = add_layer(model_dir, path.stem)
        except ValueError as error:
            print(path.stem, 'NO number layer:', error)
            continue
        print(path.stem, 'number layer: %d vertices, %d triangles' % done if done else 'already has its number layer')


if __name__ == '__main__':
    main()
