#!/usr/bin/env python3
"""Fewer draw calls for man_player (2027.19): his skin came as 4 textures (head, body, arms,
legs) and his eyes/lashes/nails as 4 more - 8 separate skinned draws per player. This packs
them into two 1024 x 1024 atlases (2 x 2 cells of 512, the original resolution):
  donor_generic_mp_skinatlas.png  head, body, arms, legs (the game recolours it for skin tones)
  donor_generic_mp_eyeatlas.png   nails, lashes (alpha kept), eyes
and merges the parts, with their UVs moved into the cells. Idempotent.
Run after shirt_numbers.py: atlas_parts.py <assets/media/objects/players/donor>
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-10.
"""
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from shirt_numbers import read_raw  # noqa: E402

ATLASES = {
    'donor_generic_mp_skinatlas.png': ['donor_generic_mp_skin_1.png', 'donor_generic_mp_skin_2.png',
                                       'donor_generic_mp_skin_3.png', 'donor_generic_mp_skin_4.png'],
    'donor_generic_mp_eyeatlas.png': ['donor_generic_mp_skin_5.jpg', 'donor_generic_mp_skin_6.png',
                                      'donor_generic_mp_skin_7.png', 'donor_generic_mp_skin_9.png'],
}
CELL = 512
PAD = 8  # gutter per cell side, filled with the cell's own edge pixels (bilinear and mips)


def parse_part(raw):
    length = struct.unpack_from('<I', raw, 0)[0]
    texture = raw[4:4 + length].decode()
    club, nv, ni = struct.unpack_from('<III', raw, 4 + length)
    at = 16 + length
    v = np.frombuffer(raw[at:at + nv * 32], '<f4').reshape(-1, 8).copy()
    idx = np.frombuffer(raw[at + nv * 32:at + nv * 32 + ni * 4], '<u4').copy()
    return texture, club, v, idx


def pack_part(texture, club, v, idx):
    name = texture.encode()
    return (struct.pack('<I', len(name)) + name + struct.pack('<III', club, len(v), len(idx)) +
            v.astype('<f4').tobytes() + idx.astype('<u4').tobytes())


def main():
    model_dir = Path(sys.argv[1])
    path = model_dir / 'generic_mp.ufgp'
    weight_count, weights_raw, parts_raw, tail = read_raw(path)
    names = [t.split('/')[-1] for t, _ in parts_raw]
    if not any(n in ATLASES[a] for a in ATLASES for n in names):
        print('generic_mp: already atlased')
        return
    out, merged = [], {}
    for (texture, raw), name in zip(parts_raw, names):
        atlas = next((a for a, members in ATLASES.items() if name in members), None)
        if atlas is None:
            out.append(raw)
            continue
        cell = ATLASES[atlas].index(name)
        _, club, v, idx = parse_part(raw)
        uv = v[:, 6:8]
        if uv.min() < -.001 or uv.max() > 1.001:
            raise SystemExit(f'{name}: UVs outside 0..1 (a repeating texture cannot go in an atlas)')
        inner = (CELL - 2 * PAD) / CELL
        v[:, 6] = (cell % 2 + PAD / CELL + np.clip(uv[:, 0], 0, 1) * inner) / 2
        v[:, 7] = (cell // 2 + PAD / CELL + np.clip(uv[:, 1], 0, 1) * inner) / 2
        m = merged.setdefault(atlas, {'v': [], 'idx': [], 'club': club, 'slot': len(out)})
        base = sum(len(x) for x in m['v'])
        m['v'].append(v)
        m['idx'].append(idx + base)
        if m['slot'] == len(out):
            out.append(None)  # placeholder keeps the part order
    for atlas, m in merged.items():
        image = Image.new('RGBA', (CELL * 2, CELL * 2), (0, 0, 0, 255))
        for cell, member in enumerate(ATLASES[atlas]):
            src = Image.open(model_dir / member).convert('RGBA').resize(
                (CELL - 2 * PAD, CELL - 2 * PAD), Image.LANCZOS)
            padded = np.pad(np.asarray(src), ((PAD, PAD), (PAD, PAD), (0, 0)), mode='edge')
            image.paste(Image.fromarray(padded), ((cell % 2) * CELL, (cell // 2) * CELL))
        image.save(model_dir / atlas)
        out[m['slot']] = pack_part(f'media/objects/players/donor/{atlas}', m['club'],
                                   np.concatenate(m['v']), np.concatenate(m['idx']))
    path.write_bytes(b'UFGDNR2\0' + struct.pack('<II', len(out), weight_count) + weights_raw +
                     b''.join(out) + tail)
    print(f'generic_mp: {len(parts_raw)} parts -> {len(out)}')


if __name__ == '__main__':
    main()
