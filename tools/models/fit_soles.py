#!/usr/bin/env python3
"""Puts the soles of the Sketchfab-derived donor models at the same height as the game's tuned
donor models (2027.18). Measured in the bind pose (2nd percentile of the foot vertices): the
tuned models (messi, mbappe, ronaldo, ...) sit at -0.017 m; football_player was at -0.052
(boots sank 3.5 cm into the turf), man_player at +0.017 (floated 3.4 cm), Neymar at -0.034.
The whole mesh moves (vertices and the weight table keys together); the bones do not.
Idempotent. Run after the importer: fit_soles.py <assets/media/objects/players/donor>
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-06.
"""
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402

TARGET = -.017
MODELS = ('generic_fp', 'neymar', 'ronaldo',  # 2027.21: new Ronaldo (cr7 GLB); 2027.46: no generic_mp
          'squad_marcus', 'squad_luka', 'squad_amir')  # 2027.46: prepare_squad.py
NORMALIZE = ('generic_fp',  # 2027.24: imported with its own skeleton, see normalize_height
             # 2027.46: the squad bodies came in at 1.836-1.849 m (the generic bodies they
             # replace: 1.87 m)
             'squad_marcus', 'squad_luka', 'squad_amir')


def sole(path):
    parts = ufgp.read(path)
    P = np.concatenate([p['pos'] for p in parts])
    W = np.concatenate([p['weights'] for p in parts])
    foot = W[:, [ufgp.BONES.index('left_ankle'), ufgp.BONES.index('right_ankle')]].sum(1) > .5
    return float(np.percentile(P[foot, 2], 2))


def shift(path, dz):
    """Moves the mesh (vertices + weight keys) and, since 2027.24, the torso/arm pivots 1-6 of the
    rig tail with it. The engine turns the upper body about these model pivots (legs keep the
    native palette, pelvis pivot = native 0.96 m), so pivots left behind made the shoulders
    turn about a point below the real shoulder: the shirt's sides followed the arms ("wings").
    Moving pivots 1-6 keeps the rest pose identical (their offsets chain from the pelvis)."""
    b = bytearray(Path(path).read_bytes())
    parts_count, weight_count = struct.unpack_from('<II', b, 8)
    dz = np.float32(dz)
    w = np.frombuffer(bytes(b[16:16 + weight_count * 24]), '<f4').reshape(-1, 6).copy()
    w[:, 2] += dz
    b[16:16 + weight_count * 24] = w.astype('<f4').tobytes()
    at = 16 + weight_count * 24
    for _ in range(parts_count):
        length = struct.unpack_from('<I', b, at)[0]
        at += 4 + length
        _, nv, ni = struct.unpack_from('<III', b, at)
        at += 12
        v = np.frombuffer(bytes(b[at:at + nv * 32]), '<f4').reshape(-1, 8).copy()
        v[:, 2] += dz  # the same float32 sum as the weight keys: the keys still match
        b[at:at + nv * 32] = v.astype('<f4').tobytes()
        at += nv * 32 + ni * 4
    tail = np.frombuffer(bytes(b[-156:]), '<f4').reshape(13, 3).copy()
    tail[1:7, 2] += dz
    b[-156:] = tail.astype('<f4').tobytes()
    Path(path).write_bytes(bytes(b))


MATCH_HEIGHT = 1.87  # top of the head with the soles at TARGET (what the player scaling assumes)


def normalize_height(path):
    """2027.24: football_player imported with its own skeleton is 1.93 m from sole to crown; the
    engine scales every mesh by playerHeight / default, so it played 3 % taller than the rest
    (and 4.5 % shorter right after the import, which leaves its feet 14 cm below the pelvis
    pivot). A uniform scale about the native pelvis pivot (0, 0, 0.96): that pivot - which the
    engine's rest pose relies on - stays put, everything else (mesh, weight keys, pivots)
    scales. Idempotent."""
    parts = ufgp.read(path)
    P = np.concatenate([p['pos'] for p in parts])
    length = P[:, 2].max() - sole(path)
    k = (MATCH_HEIGHT - TARGET) / length
    if abs(k - 1) < .003:
        return
    b = bytearray(Path(path).read_bytes())
    tail = np.frombuffer(bytes(b[-156:]), '<f4').reshape(13, 3).copy()
    c = np.array([0, 0, tail[0, 2]], np.float32)
    k = np.float32(k)

    def scale(a):
        return ((a - c) * k + c).astype('<f4')
    parts_count, weight_count = struct.unpack_from('<II', b, 8)
    w = np.frombuffer(bytes(b[16:16 + weight_count * 24]), '<f4').reshape(-1, 6).copy()
    w[:, :3] = scale(w[:, :3])
    b[16:16 + weight_count * 24] = w.astype('<f4').tobytes()
    at = 16 + weight_count * 24
    for _ in range(parts_count):
        length_ = struct.unpack_from('<I', b, at)[0]
        at += 4 + length_
        _, nv, ni = struct.unpack_from('<III', b, at)
        at += 12
        v = np.frombuffer(bytes(b[at:at + nv * 32]), '<f4').reshape(-1, 8).copy()
        v[:, :3] = scale(v[:, :3])  # the weight keys got the same float32 maths: still match
        b[at:at + nv * 32] = v.astype('<f4').tobytes()
        at += nv * 32 + ni * 4
    tail = scale(tail)
    b[-156:] = tail.astype('<f4').tobytes()
    Path(path).write_bytes(bytes(b))


def main():
    model_dir = Path(sys.argv[1])
    for model in MODELS:
        path = model_dir / f'{model}.ufgp'
        if model in NORMALIZE:
            normalize_height(path)
        before = sole(path)
        dz = TARGET - before
        if abs(dz) > .002:
            shift(path, dz)
        print(f'{model}: sole {before:+.3f} -> {sole(path):+.3f} m')


if __name__ == '__main__':
    main()
