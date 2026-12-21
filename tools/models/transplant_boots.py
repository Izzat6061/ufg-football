#!/usr/bin/env python3
"""man_player came with trainers (a thick-soled lifestyle shoe). This replaces them with
football_player's boots (2027.18): per foot the boot is scaled to the trainer's length, centred
on it and stood on the same sole height; its bone weights come along (both models are bound to
the game's 13-joint skeleton). The boots keep football_player's boot texture, so the game's
eight boot colourways apply to them too. Idempotent.
2027.46: the same for the squad bodies (prepare_squad.py), whose ankle boots become the
game's football boots; every model in MODELS that is present is processed.
Run after the importer and before fit_soles.py / shirt_numbers.py:
  transplant_boots.py <assets/media/objects/players/donor>
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-19.
"""
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402
from shirt_numbers import encode, read_raw  # noqa: E402

DONOR_BOOTS = 'donor_generic_fp_skin_2.jpg'  # football_player's boots material
# model: (its shoes to replace, its socks made from the lower leg)
MODELS = {'generic_mp': ('donor_generic_mp_skin_15.png', 'donor_generic_mp_kit_17.png'),
          # (share_squad_textures.py later renames the socks to the shared image)
          **{f'squad_{n}': (f'donor_squad_{n}_skin_1.png',
                            (f'donor_squad_{n}_kit_12.png', 'donor_squad_kit_12.png'))
             for n in ('marcus', 'luka', 'amir')}}


def boot_mesh(model_dir):
    """football_player's boot triangles: positions, normals, uvs, weights, per side."""
    feet = {}
    for p in ufgp.read(model_dir / 'generic_fp.ufgp'):
        if not p['texture'].endswith(DONOR_BOOTS):
            continue
        for side, sign in (('left', 1), ('right', -1)):
            tri = p['tri'][(p['pos'][p['tri']][:, :, 0].mean(1) * sign) > 0]
            used, inverse = np.unique(tri, return_inverse=True)
            mesh = feet.setdefault(side, {'pos': [], 'normal': [], 'uv': [], 'weights': [], 'tri': []})
            base = sum(len(x) for x in mesh['pos'])
            for key in ('pos', 'normal', 'uv', 'weights'):
                mesh[key].append(p[key][used])
            mesh['tri'].append(inverse.reshape(-1, 3) + base)
    return {s: {k: np.concatenate(v) for k, v in m.items()} for s, m in feet.items()}


def trim_socks(path, socks):
    """The socks were made from man_player's lower leg and foot. Inside the boots the old foot is
    longer at the heel and pokes out behind the boot. A sock triangle is removed when the boot
    surface right above it (within 2.5 cm across) is higher - it is inside or under the boot -
    and so is a piece of the old foot below 10 cm with no boot near it (the heel that stuck out
    behind). The sock then ends exactly at the boot's collar, front and back."""
    weight_count, weights_raw, parts_raw, tail = read_raw(path)
    boots = [p for p in ufgp.read(path) if p['texture'].endswith(DONOR_BOOTS)]
    B = np.concatenate([p['pos'][np.unique(p['tri'])] for p in boots])

    def covered(v):
        near = np.linalg.norm(B[:, :2] - v[:2], axis=1) < .025
        if not near.any():
            return v[2] < .10
        return v[2] < B[near, 2].max() - .004

    out, removed = [], 0
    for texture, raw in parts_raw:
        if texture.endswith(socks):
            length = struct.unpack_from('<I', raw, 0)[0]
            at = 4 + length
            club, nv, ni = struct.unpack_from('<III', raw, at)
            at += 12
            v = np.frombuffer(raw[at:at + nv * 32], '<f4').reshape(-1, 8)
            tri = np.frombuffer(raw[at + nv * 32:at + nv * 32 + ni * 4], '<u4').reshape(-1, 3)
            used = np.unique(tri)
            hidden_vertex = np.zeros(nv, bool)
            for i in used:
                hidden_vertex[i] = v[i, 2] < .25 and covered(v[i, :3])
            hidden = hidden_vertex[tri].all(1)
            removed = int(hidden.sum())
            if removed:
                tri = tri[~hidden]
                raw = (raw[:4 + length] + struct.pack('<III', club, nv, tri.size) +
                       raw[at:at + nv * 32] + tri.astype('<u4').tobytes())
        out.append(raw)
    if removed:
        path.write_bytes(b'UFGDNR2\0' + struct.pack('<II', len(out), weight_count) + weights_raw +
                         b''.join(out) + tail)
    print(f'{path.stem}: {removed} sock triangles inside or under the boots removed')


def transplant(model_dir, model, trainer_texture, socks):
    path = model_dir / f'{model}.ufgp'
    weight_count, weights_raw, parts_raw, tail = read_raw(path)
    if not any(t.endswith(trainer_texture) for t, _ in parts_raw):
        print(f'{model}: boots already in place')
        trim_socks(path, socks)
        return
    trainers = np.concatenate([p['pos'][np.unique(p['tri'])] for p in ufgp.read(path)
                               if p['texture'].endswith(trainer_texture)])
    boots = boot_mesh(model_dir)
    verts, idx, weights = [], [], []
    for side, sign in (('left', 1), ('right', -1)):
        target = trainers[trainers[:, 0] * sign > 0]
        boot = boots[side]
        length_t, length_b = np.ptp(target[:, 1]), np.ptp(boot['pos'][:, 1])
        scale = length_t / length_b
        centre_t = (target.max(0) + target.min(0)) / 2
        centre_b = (boot['pos'].max(0) + boot['pos'].min(0)) / 2
        pos = (boot['pos'] - centre_b) * scale
        pos[:, 0] += centre_t[0]
        pos[:, 1] += centre_t[1]
        pos[:, 2] += target[:, 2].min() - pos[:, 2].min()
        base = len(verts)
        for p, n, uv, w in zip(pos, boot['normal'], boot['uv'], boot['weights']):
            verts.append(np.r_[p, n, uv])
            weights.append((p, w))
        idx.extend((boot['tri'] + base).reshape(-1).tolist())
        print(f'{side} boot: {len(boot["pos"])} vertices, scale {scale:.3f}, '
              f'trainer {np.ptp(target, 0).round(3)} -> boot {np.ptp(pos, 0).round(3)}')
    verts = np.array(verts, np.float32)
    new_weights = b''.join(struct.pack('<6f', *np.float32(p), *encode(w)) for p, w in weights)
    name = f'media/objects/players/donor/{DONOR_BOOTS}'.encode()
    part = (struct.pack('<I', len(name)) + name + struct.pack('<III', 0, len(verts), len(idx)) +
            verts.astype('<f4').tobytes() + np.array(idx, '<u4').tobytes())
    # 2027.46: the trainers' rows leave the weight table too. The table is one row per vertex in
    # part order; the engine looks rows up by position (stale rows were harmless there), but the
    # transfer-market stage (UFGRevealAsset) reads them in order, so every part after the
    # trainers got the wrong bones and the stage refused the model ("Model rig length").
    kept, kept_rows, row = [], [], 0
    for texture, raw in parts_raw:
        length = struct.unpack_from('<I', raw, 0)[0]
        nv = struct.unpack_from('<III', raw, 4 + length)[1]
        if not texture.endswith(trainer_texture):
            kept.append(raw)
            kept_rows.append(weights_raw[row * 24:(row + nv) * 24])
        row += nv
    weights_kept = b''.join(kept_rows)
    if row != weight_count:  # older files with stale rows: keep the table as it was
        weights_kept = weights_raw
    out = (b'UFGDNR2\0' + struct.pack('<II', len(kept) + 1, len(weights_kept) // 24 + len(weights)) +
           weights_kept + new_weights + b''.join(kept) + part + tail)
    path.write_bytes(out)
    print(f'{model}: trainers replaced by boots ({len(idx) // 3} triangles)')
    trim_socks(path, socks)


def main():
    model_dir = Path(sys.argv[1])
    for model, (trainers, socks) in MODELS.items():
        if (model_dir / f'{model}.ufgp').exists():
            transplant(model_dir, model, trainers, socks)


if __name__ == '__main__':
    main()
