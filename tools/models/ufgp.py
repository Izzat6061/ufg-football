"""Reader for the engine's donor player format (.ufgp, UFGDNR2) written by
project/tools/import_donor_players.js. UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-06."""
import struct
from pathlib import Path

import numpy as np

# Bone order of the packed weights (DonorRig order).
BONES = ['body', 'middle', 'neck', 'left_shoulder', 'left_elbow', 'right_shoulder', 'right_elbow',
         'left_thigh', 'left_knee', 'left_ankle', 'right_thigh', 'right_knee', 'right_ankle']


def read(path):
    b = Path(path).read_bytes()
    at = 8

    def uint():
        nonlocal at
        v = struct.unpack_from('<I', b, at)[0]
        at += 4
        return v

    parts_count, weight_count = uint(), uint()
    weights = {}
    for _ in range(weight_count):
        pos = struct.unpack_from('<3f', b, at)
        enc = np.array(struct.unpack_from('<3f', b, at + 12))
        at += 24
        ids = np.floor(enc * .1).astype(int)
        w = (enc - ids * 10) / 9
        w = np.where(w > .01, w, 0)
        w /= max(w.sum(), 1e-12)
        full = np.zeros(len(BONES))
        for i, x in zip(ids, w):
            full[i] += x
        weights[pos] = full
    parts = []
    for _ in range(parts_count):
        length = uint()
        texture = b[at:at + length].decode()
        at += length
        club, nv, ni = uint(), uint(), uint()
        v = np.frombuffer(b, '<f4', nv * 8, at).reshape(nv, 8).copy()
        at += nv * 32
        idx = np.frombuffer(b, '<u4', ni, at).copy()
        at += ni * 4
        w = np.array([weights.get(tuple(np.float32(p)), np.zeros(len(BONES))) for p in v[:, :3]])
        parts.append({'texture': texture, 'club': club, 'pos': v[:, :3], 'normal': v[:, 3:6],
                      'uv': v[:, 6:8], 'tri': idx.reshape(-1, 3), 'weights': w})
    return parts
