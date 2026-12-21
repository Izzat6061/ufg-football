#!/usr/bin/env python3
"""UFG Football 2027.39: motion-capture walk-out for the 52-joint presentation rigs.

The transfer-market presentation of the full-rig players (Farrukh, Abdujabborov, Israilov:
media/reveal/<key>.ufgf, built by project/tools/export_full_reveal.py) walked with a procedural
sine gait - straight swinging arms, the "robot" the owner complained about. This tool replaces
only the 61 walk frames of each .ufgf with real motion capture: the engine's CMU 09_12 walk
cycle (media/trailer/ufg_cmu_walk_cycle.anim, already used for the match walk-out), carried
onto the model's own skeleton with the same world-rotation retarget as tools/mocap/ufg_mocap.py:

    target_world(bone, t) = engine_world(bone, t) * A(bone) * rest_world(bone)
    A(bone) = rotation from the model's rest bone direction onto the engine's rest direction

so every limb points where the actor's limb points while the model keeps its proportions.
Spine joints share the pelvis -> chest motion, hands/fingers/toes follow their parent at rest
offsets, the pelvis keeps the actor's vertical bob (scaled to the model's legs) and the soles
are put 1.8 cm over the turf exactly like the exporter does. Goal, idle, sprint and kick banks,
meshes and weights are left untouched.

Usage: reveal_full_walk_mocap.py            (all keys of project/data/media_models_20_13.json)
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-18.
"""
import json
import math
import struct
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / 'project/app/src/main/assets'
sys.path.insert(0, str(ROOT / 'tools/mocap'))
import ufg_mocap as um  # noqa: E402

WALK = ASSETS / 'media/trailer/ufg_cmu_walk_cycle.anim'
# Model joint -> engine bone (ufg_mocap.NAMES order) and its child used for the direction.
MAP = {
    'Hips': (0, 'Spine'), 'Spine2': (1, 'Neck'), 'Neck': (2, 'Head'),
    'LeftArm': (3, 'LeftForeArm'), 'RightArm': (4, 'RightForeArm'),
    'LeftForeArm': (5, 'LeftHand'), 'RightForeArm': (6, 'RightHand'),
    'LeftUpLeg': (7, 'LeftLeg'), 'RightUpLeg': (8, 'RightLeg'),
    'LeftLeg': (9, 'LeftFoot'), 'RightLeg': (10, 'RightFoot'),
    'LeftFoot': (11, None), 'RightFoot': (12, None),
}
# Engine rest directions (all-identity pose): ufg_mocap.TARGET_DIR, plus the neck.
ENGINE_DIR = dict(um.TARGET_DIR)
ENGINE_DIR[2] = np.array([0, 0, 1.])


def slerp_m(a, b, f):
    return um._slerp_matrix(a, b, f)


def glb(path):
    raw = path.read_bytes()
    at, j, binary = 12, None, None
    while at < len(raw):
        n, t = struct.unpack_from('<II', raw, at)
        chunk = raw[at + 8:at + 8 + n]
        at += 8 + n
        if t == 0x4e4f534a:
            j = json.loads(chunk)
        if t == 0x004e4942:
            binary = chunk

    def acc(index):
        a = j['accessors'][index]
        v = j['bufferViews'][a['bufferView']]
        dtype = {5121: 'u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}[a['componentType']]
        n = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]
        offset = v.get('byteOffset', 0) + a.get('byteOffset', 0)
        out = np.ndarray((a['count'], n), dtype=dtype, buffer=binary, offset=offset,
                         strides=(v.get('byteStride', n * np.dtype(dtype).itemsize),
                                  np.dtype(dtype).itemsize)).copy()
        if a.get('normalized'):
            out = out.astype(float) / np.iinfo(dtype).max
        return out
    return j, acc


def rig(path):
    """Rest transforms, skin and mesh of the source GLB, with the exporter's own conversion C."""
    j, acc = glb(path)
    nodes = j['nodes']
    parent = [-1] * len(nodes)
    for i, node in enumerate(nodes):
        for c in node.get('children', []):
            parent[c] = i

    def local(i):
        node = nodes[i]
        m = np.eye(4)
        m[:3, :3] = um.quat_to_matrix(np.array(node.get('rotation', [0, 0, 0, 1]), float)) @ \
            np.diag(node.get('scale', [1, 1, 1]))
        m[:3, 3] = node.get('translation', [0, 0, 0])
        return m
    restlocal = [local(i) for i in range(len(nodes))]
    rest = [None] * len(nodes)

    def world(i):
        if rest[i] is None:
            rest[i] = restlocal[i] if parent[i] < 0 else world(parent[i]) @ restlocal[i]
        return rest[i]
    for i in range(len(nodes)):
        world(i)
    skin = j['skins'][0]
    joints = skin['joints']
    ib = acc(skin['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1)
    byname = {n.get('name', ''): i for i, n in enumerate(nodes)}
    src = []
    for node in nodes:
        if 'mesh' in node:
            for p in j['meshes'][node['mesh']]['primitives']:
                src.append((acc(p['attributes']['POSITION']), acc(p['attributes']['JOINTS_0']).astype(int),
                            acc(p['attributes']['WEIGHTS_0']).astype(float)))
    allpos = np.concatenate([p for p, _, _ in src])
    scale = 1.92 / (allpos[:, 1].max() - allpos[:, 1].min())
    C = np.eye(4)
    C[:3, :3] = np.array([[scale, 0, 0], [0, 0, -scale], [0, scale, 0]])
    C[2, 3] = -allpos[:, 1].min() * scale
    names = [nodes[i]['name'] for i in joints]
    return dict(nodes=nodes, parent=parent, restlocal=restlocal, rest=rest, joints=joints, ib=ib,
                byname=byname, src=src, C=C, CI=np.linalg.inv(C), names=names, scale=scale)


def walk_palettes(r, clip, count=61):
    nodes, parent, rest, C = r['nodes'], r['parent'], r['rest'], r['C']
    by = r['byname']
    Cr = C[:3, :3] / r['scale']  # pure axis change glTF -> engine
    # Rest world rotations/positions of the model in engine axes (unit scale).
    rrot = [Cr @ rest[i][:3, :3] @ Cr.T for i in range(len(nodes))]
    for i in range(len(nodes)):
        u, _, vt = np.linalg.svd(rrot[i])
        rrot[i] = u @ vt
    rpos = [(C @ rest[i][:, 3])[:3] for i in range(len(nodes))]
    align = {}
    for name, (bone, child) in MAP.items():
        if child is None:
            align[name] = np.eye(3)  # feet: a rest pose has flat feet (as ufg_mocap)
            continue
        d = rpos[by[child]] - rpos[by[name]]
        align[name] = um.between(d / np.linalg.norm(d), ENGINE_DIR[bone])
    leg_model = rpos[by['Hips']][2] - (rpos[by['LeftFoot']][2] + rpos[by['RightFoot']][2]) / 2
    leg_engine = um.PELVIS_HEIGHT - um.ANKLE_REST_HEIGHT
    frames = clip.frames
    palettes = []
    for k in range(count):
        x = (frames - 1) * k / (count - 1)
        i0 = int(math.floor(x)) % frames
        i1 = (i0 + 1) % frames
        f = x - math.floor(x)
        _, w0 = clip.world(i0)
        _, w1 = clip.world(i1)
        ew = [slerp_m(w0[b], w1[b], f) for b in range(13)]
        bob = (clip.root[i0][2] * (1 - f) + clip.root[i1][2] * f) * leg_model / leg_engine
        sway = (clip.root[i0][:2] * (1 - f) + clip.root[i1][:2] * f) * leg_model / leg_engine
        target = {}
        for name, (bone, _) in MAP.items():
            target[name] = um._orthonormal(ew[bone] @ align[name] @ rrot[by[name]])
        # Spine and Spine1 share the pelvis -> chest turn.
        hips_d = target['Hips'] @ rrot[by['Hips']].T
        chest_d = target['Spine2'] @ rrot[by['Spine2']].T
        for name, share in (('Spine', 1 / 3), ('Spine1', 2 / 3)):
            if name in by:
                target[name] = slerp_m(hips_d, chest_d, share) @ rrot[by[name]]
        if 'Head' in by:
            target['Head'] = target['Neck'] @ rrot[by['Neck']].T @ rrot[by['Head']]
        # World transforms in engine axes, top-down: mapped joints take the target rotation,
        # every other joint keeps its rest local rotation under its parent.
        world = [None] * len(nodes)

        def get(i):
            if world[i] is not None:
                return world[i]
            p = parent[i]
            name = nodes[i].get('name', '')
            m = np.eye(4)
            if p < 0:
                rr = rrot[i]
                pos = rpos[i]
            else:
                P = get(p)
                rest_local_pos = rrot[p].T @ (rpos[i] - rpos[p])  # offset in the parent frame
                pos = P[:3, :3] @ rest_local_pos + P[:3, 3]
                rr = P[:3, :3] @ (rrot[p].T @ rrot[i])
            if name in target:
                rr = target[name]
            if name == 'Hips':
                pos = rpos[i] + np.array([sway[0], sway[1], bob])
            m[:3, :3] = rr
            m[:3, 3] = pos
            world[i] = m
            return m
        for i in range(len(nodes)):
            get(i)
        # Back to the exporter's palette: C * world_gltf * ib * CI, with world_gltf in glTF
        # units: world_engine = C * world_gltf * CI.
        pal = []
        for n, b in zip(r['joints'], r['ib']):
            E = world[n].copy()
            # Re-attach the rest scale of the joint's world matrix (glTF nodes can be scaled).
            Sg = r['rest'][n][:3, :3]
            scl = np.linalg.norm(Sg, axis=0)
            E[:3, :3] = E[:3, :3] @ np.diag(scl)
            Wg = r['CI'] @ E @ C  # world in glTF coordinates
            # the scale conversion: E positions are in engine metres, Wg is in glTF units
            pal.append(C @ Wg @ b @ r['CI'])
        pal = np.array(pal)
        palettes.append(pal)
    return palettes


def sole(r, pal):
    low = 100.
    for positions, ids, w in r['src']:
        names = r['names']
        mask = np.sum(w * np.array([[('Foot' in names[b] or 'Toe' in names[b]) for b in row]
                                    for row in ids]), axis=1) > .6
        if not mask.any():
            continue
        v = np.c_[positions, np.ones(len(positions))] @ r['C'].T
        xyz = np.sum(np.einsum('vbij,vj->vbi', pal[ids], v) * w[:, :, None], axis=1)
        low = min(low, float(xyz[mask, 2].min()))
    return low


def patch(key, glb_path, clip):
    target = ASSETS / f'media/reveal/{key}.ufgf'
    data = bytearray(target.read_bytes())
    count, bones, duration, goal, walk, idle, sprint = struct.unpack_from('<7I', data, 8)
    kick = struct.unpack_from('<I', data, 36)[0]
    assert bones == 52 and walk == 61
    frames = goal + walk + idle + sprint + kick
    bank = frames * 52 * 12 * 4
    start = len(data) - bank + goal * 52 * 12 * 4
    r = rig(glb_path)
    pals = walk_palettes(r, clip, walk)
    out = []
    for p in pals:
        p = p.copy()
        p[:, 2, 3] += .018 - sole(r, p)
        out.append(p)
    block = np.asarray(out, dtype='<f4')[:, :, :3, :].transpose(0, 1, 3, 2).tobytes()
    assert len(block) == walk * 52 * 12 * 4
    old = np.frombuffer(bytes(data[start:start + len(block)]), '<f4')
    data[start:start + len(block)] = block
    target.write_bytes(bytes(data))
    new = np.frombuffer(block, '<f4')
    print(f'{key}: walk frames replaced with motion capture (max change {np.abs(new - old).max():.3f})')


def main():
    clip = um.read_anim(WALK)
    models = json.loads((ROOT / 'project/data/media_models_20_13.json').read_text())
    for key, data in models.items():
        patch(key, ROOT / data['file'], clip)


if __name__ == '__main__':
    main()
