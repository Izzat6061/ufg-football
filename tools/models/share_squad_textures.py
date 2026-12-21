#!/usr/bin/env python3
"""The squad bodies (prepare_squad.py, 2027.46) are one MakeHuman mesh with the same UVs and
the same garments: their kit fabric, eyes and eyebrows are byte-identical images, and their kit
maps differ by under one template pixel. Writing them once saves ~55 MB of assets (one 6 MB kit
map per garment instead of one per body): each identical texture becomes donor_squad_<kind>_<material>.<ext>, the
.ufgp parts point there, and images no part uses (teeth, tongue, cornea, eyelashes, the
replaced ankle boots) are deleted. Run after transplant_boots.py, before fit_soles.py;
idempotent.  Usage: share_squad_textures.py <assets/media/objects/players/donor>
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-19.
"""
import hashlib
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from shirt_numbers import read_raw  # noqa: E402

NAMES = ('marcus', 'luka', 'amir')
PREFIX = 'media/objects/players/donor/'


def rewrite(path, rename):
    weight_count, weights_raw, parts_raw, tail = read_raw(path)
    out = []
    for texture, raw in parts_raw:
        length = struct.unpack_from('<I', raw, 0)[0]
        new = rename.get(texture, texture).encode()
        out.append(struct.pack('<I', len(new)) + new + raw[4 + length:])
    path.write_bytes(b'UFGDNR2\0' + struct.pack('<II', len(out), weight_count) + weights_raw +
                     b''.join(out) + tail)


def main():
    model_dir = Path(sys.argv[1])
    digest = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
    pattern = re.compile(r'donor_squad_(%s)_(kit|skin)_(\d+)\.(png|jpg)$' % '|'.join(NAMES))
    files = {}
    for p in model_dir.glob('donor_squad_*'):
        m = pattern.match(p.name)
        if m:
            files.setdefault((m[2], m[3], m[4]), {})[m[1]] = p
    rename, shared = {}, 0
    for (kind, mi, ext), per_model in sorted(files.items()):
        if len(per_model) == len(NAMES) and len({digest(p) for p in per_model.values()}) == 1:
            target = model_dir / f'donor_squad_{kind}_{mi}.{ext}'
            next(iter(per_model.values())).replace(target)
            for p in per_model.values():
                p.unlink(missing_ok=True)
                rename[PREFIX + p.name] = PREFIX + target.name
            shared += 1
    used = set()
    for n in NAMES:
        path = model_dir / f'squad_{n}.ufgp'
        rewrite(path, rename)
        used.update(Path(t).name for t, _ in read_raw(path)[2])
    removed = 0
    for p in model_dir.glob('donor_squad_*'):
        if p.suffix in ('.png', '.jpg') and p.name not in used:
            p.unlink()
            removed += 1
    print(f'squad: {shared} textures shared by the bodies, {removed} unused images removed; '
          f'parts use {len(used)} images')


if __name__ == '__main__':
    main()
