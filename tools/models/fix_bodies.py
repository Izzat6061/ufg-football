#!/usr/bin/env python3
"""Body fixes for the Sketchfab-derived donor models (2027.20), run after fit_soles.py and
before shirt_numbers.py:  fix_bodies.py <assets/media/objects/players/donor>

* football_player's upper body is a barrel: chest to back 0.37 m and 0.54 m across the
  shoulders, against 0.29-0.31 m / 0.46-0.51 m on every other model. From behind, running,
  it read as a hunched "monster". The torso is slimmed in depth to 0.80 and the shoulders in
  width to 0.92, with a smooth falloff (waist, neck and arms keep their place, nothing tears).
  Vertices and the weight-table keys move together (the same float32 maths).
* man_player's body skin showed through his shirt at the collar and the shoulders: skin
  triangles lying under the shirt (shirt surface outside them within 4 cm, along the shirt's
  normal) are removed - nobody can see them anyway.
Idempotent (a marker in the file's weight table is not needed: football_player is measured).
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-10.
"""
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402
from shirt_numbers import read_raw  # noqa: E402

TARGET_DEPTH = .30  # chest to back at 0.75 h, like the tuned models


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def torso_depth(path):
    parts = ufgp.read(path)
    P = np.concatenate([p['pos'][np.unique(p['tri'])] for p in parts])
    h = P[:, 2].max()
    band = P[(np.abs(P[:, 2] - .75 * h) < .02) & (np.abs(P[:, 0]) < .3)]
    return float(np.ptp(band[:, 1])), h, float(np.median(band[:, 1]))


def slim(pos, h, cy, depth_scale, width_scale):
    """Smooth field: full effect between 0.66 h and 0.80 h, none below the waist (0.55 h) and
    above the neck (0.86 h); across, full for |x| < 0.16, none beyond 0.30 (the arms)."""
    z, x = pos[:, 2], np.abs(pos[:, 0])
    k = smooth(.55 * h, .66 * h, z) * (1 - smooth(.80 * h, .86 * h, z))
    kx = 1 - smooth(.16, .30, x)
    out = pos.copy()
    out[:, 1] = cy + (pos[:, 1] - cy) * (1 + (depth_scale - 1) * k * (.35 + .65 * kx))
    # shoulders: narrow the top of the torso towards the middle, arms follow rigidly
    ks = smooth(.70 * h, .80 * h, z) * (1 - smooth(.84 * h, .88 * h, z))
    out[:, 0] = pos[:, 0] * (1 + (width_scale - 1) * ks)
    return out.astype(np.float32)


def rewrite(path, transform=None, drop=None, turn=None):
    """Apply transform(pos float32 [n,3]) to every vertex and weight key; drop(texture, v, idx)
    returns the triangles to keep; turn(pos, normals) the normals of the new surface."""
    b = bytearray(Path(path).read_bytes())
    parts_count, weight_count = struct.unpack_from('<II', b, 8)
    out = bytearray(b[:16])
    w = np.frombuffer(bytes(b[16:16 + weight_count * 24]), '<f4').reshape(-1, 6).copy()
    if transform:
        w[:, :3] = transform(w[:, :3])
    out += w.astype('<f4').tobytes()
    at = 16 + weight_count * 24
    for _ in range(parts_count):
        length = struct.unpack_from('<I', b, at)[0]
        texture = bytes(b[at + 4:at + 4 + length]).decode()
        club, nv, ni = struct.unpack_from('<III', b, at + 4 + length)
        vstart = at + 16 + length
        v = np.frombuffer(bytes(b[vstart:vstart + nv * 32]), '<f4').reshape(-1, 8).copy()
        idx = np.frombuffer(bytes(b[vstart + nv * 32:vstart + nv * 32 + ni * 4]), '<u4').copy()
        if turn:
            v[:, 3:6] = turn(v[:, :3].copy(), v[:, 3:6].copy())
        if transform:
            v[:, :3] = transform(v[:, :3])
        if drop:
            idx = drop(texture, v, idx)
        out += struct.pack('<I', length) + texture.encode() + struct.pack('<III', club, nv, len(idx))
        out += v.astype('<f4').tobytes() + idx.astype('<u4').tobytes()
        at = vstart + nv * 32 + ni * 4
    out += b[at:]
    Path(path).write_bytes(bytes(out))


def slim_football_player(model_dir):
    path = model_dir / 'generic_fp.ufgp'
    depth, h, cy = torso_depth(path)
    if depth < TARGET_DEPTH + .02:
        print(f'generic_fp: torso depth {depth:.3f} m, already slim')
        return
    scale = TARGET_DEPTH / depth
    rewrite(path, lambda p: slim(p, h, cy, scale, .92))
    print(f'generic_fp: torso depth {depth:.3f} -> {torso_depth(path)[0]:.3f} m, shoulders x0.92')


def hide_skin_under_shirt(model_dir):
    path = model_dir / 'generic_mp.ufgp'
    parts = ufgp.read(path)
    shirt = [p for p in parts if '_kit_13' in p['texture']]
    if not shirt:
        return
    S = np.concatenate([p['pos'][np.unique(p['tri'])] for p in shirt])
    SN = np.concatenate([p['normal'][np.unique(p['tri'])] for p in shirt])
    zmin, zmax = S[:, 2].min(), S[:, 2].max()
    removed = [0]

    def drop(texture, v, idx):
        if not any(k in texture for k in ('_skin_2.', '_skin_3.', 'skinatlas')):
            return idx
        tri = idx.reshape(-1, 3)
        P = v[:, :3]
        hidden = np.zeros(len(P), bool)
        cand = np.where((P[:, 2] > zmin + .01) & (P[:, 2] < zmax - .005))[0]
        for i in cand:
            d = np.linalg.norm(S - P[i], axis=1)
            j = d.argmin()
            # the shirt is outside this skin point, close by
            hidden[i] = d[j] < .04 and np.dot(S[j] - P[i], SN[j]) > -.002
        keep = ~hidden[tri].all(1)
        removed[0] += int((~keep).sum())
        return tri[keep].reshape(-1)

    rewrite(path, drop=drop)
    print(f'generic_mp: {removed[0]} skin triangles under the shirt removed')


def close_collar(model_dir):
    """man_player's shirt is cut low at the back of the neck and the body skin showed there as
    a bare patch. Body-skin triangles right at the shirt's neckline (every corner within 5 cm
    of the shirt, in its top 12 cm, at the back) become shirt: they move to the shirt part and take the UV
    of the nearest shirt point, so they read as the collar."""
    path = model_dir / 'generic_mp.ufgp'
    weight_count, weights_raw, parts_raw, tail = read_raw(path)
    parsed = []
    for texture, raw in parts_raw:
        length = struct.unpack_from('<I', raw, 0)[0]
        club, nv, ni = struct.unpack_from('<III', raw, 4 + length)
        at = 16 + length
        v = np.frombuffer(raw[at:at + nv * 32], '<f4').reshape(-1, 8).copy()
        idx = np.frombuffer(raw[at + nv * 32:at + nv * 32 + ni * 4], '<u4').copy()
        parsed.append([texture, club, v, idx])
    shirt = next((p for p in parsed if p[0].endswith('_kit_13.png')), None)
    body = next((p for p in parsed if p[0].endswith('_skin_2.png')), None)
    if shirt is None or body is None:
        print('generic_mp: collar already closed')
        return
    S = shirt[2][np.unique(shirt[3])]
    top = S[:, 2].max()
    tri = body[3].reshape(-1, 3)
    P = body[2][:, :3]
    near = np.array([np.linalg.norm(S[:, :3] - p, axis=1).min() < .05 for p in P])
    # Only the back of the neckline (the front V stays skin) and only below the collar line,
    # so a second run finds nothing new (the shirt's top does not rise).
    back_y = np.median(S[:, 1])
    high = (P[:, 2] > top - .12) & (P[:, 2] < top - .01) & (P[:, 1] > back_y)
    move = (near & high)[tri].all(1)
    if not move.any():
        print('generic_mp: collar already closed')
        return
    moved = tri[move]
    used = np.unique(moved)
    remap = {old: len(shirt[2]) + k for k, old in enumerate(used)}
    new_v = body[2][used].copy()
    for k, vert in enumerate(new_v):
        j = np.linalg.norm(S[:, :3] - vert[:3], axis=1).argmin()
        new_v[k, 6:8] = S[j, 6:8]
    shirt[2] = np.concatenate([shirt[2], new_v])
    shirt[3] = np.concatenate([shirt[3], np.array([remap[i] for i in moved.reshape(-1)], np.uint32)])
    body[3] = tri[~move].reshape(-1)
    out = []
    for texture, club, v, idx in parsed:
        name = texture.encode()
        out.append(struct.pack('<I', len(name)) + name + struct.pack('<III', club, len(v), len(idx)) +
                   v.astype('<f4').tobytes() + idx.astype('<u4').tobytes())
    path.write_bytes(b'UFGDNR2\0' + struct.pack('<II', len(out), weight_count) + weights_raw +
                     b''.join(out) + tail)
    print(f'generic_mp: {int(move.sum())} neckline skin triangles became collar')


def main():
    model_dir = Path(sys.argv[1])
    slim_football_player(model_dir)
    hide_skin_under_shirt(model_dir)
    close_collar(model_dir)


if __name__ == '__main__':
    main()
