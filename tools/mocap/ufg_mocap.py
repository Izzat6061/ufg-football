#!/usr/bin/env python3
"""UFG Football 2027 - motion capture import with retargeting to the engine skeleton.

Reads BVH, glTF/GLB (and FBX through an external converter) and writes the engine's
native `.anim` text format (13 bones, 100 frames per second), ready to drop into
`project/app/src/main/assets/media/animations/<category>/<speed>/`.

Only motion is read. No mesh, texture or material of the source file is used.

The retarget works on world-space rotations, so source rest poses that differ from ours
(T-pose, A-pose, other bone lengths, Y-up or Z-up, any facing, centimetres or metres) are
handled automatically:

    target_world(bone, t) = D(t) * A
    D(t) = source_world(bone, t) * source_world(bone, rest)^-1   (motion since rest pose)
    A    = rotation from our rest bone direction onto the source rest bone direction

so every target bone points exactly where the source bone points, with the source twist.
Feet and head use A = identity (a rest pose has flat feet and a level head).

Engine conventions (see src/utils/animation.cpp, media/objects/players/player.object):
  * z up, the player faces -y, the player's left is +x; quaternions are written x,y,z,w;
  * the 13 node rotations are local rotations that replace the node's rest rotation, and
    all-identity rotations give a straight standing body with the arms hanging down;
  * line 0 "player" holds the root translation (x, y, z offset of the pelvis from 0.96 m);
  * one frame is 10 ms.
UFG_MODIFIED_NOTICE: UFG Football 2027 stage 1 animation tooling, 2026-12-05.
"""
from __future__ import annotations

import argparse
import json
import math
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np

# ---- engine skeleton -----------------------------------------------------------------------
NAMES = ['body', 'middle', 'neck', 'left_shoulder', 'right_shoulder', 'left_elbow',
         'right_elbow', 'left_thigh', 'right_thigh', 'left_knee', 'right_knee', 'left_ankle',
         'right_ankle']
PARENT = [-1, 0, 1, 1, 1, 3, 4, 0, 0, 7, 8, 9, 10]
# Local offsets from player.object (metres).
OFFSETS = np.array([[0, 0, .96], [0, 0, .15], [0, -.03, .5], [.16, -.01, .48],
                    [-.16, -.01, .48], [-.01, 0, -.33], [.01, 0, -.33], [.087, 0, -.01],
                    [-.087, 0, -.01], [0, 0, -.42], [0, 0, -.42], [0, -.04, -.44],
                    [0, -.04, -.44]], float)
HAND = np.array([0, 0, -.285])  # forearm length (wrist below the elbow in rest)
PELVIS_HEIGHT = .96
FRAME_MS = 10
# Ankle joint height above the turf in the rest pose (0.96 - 0.01 - 0.42 - 0.44).
ANKLE_REST_HEIGHT = .09
# Direction of each target bone in the rest pose (identity rotations).
TARGET_DIR = {
    0: np.array([0, 0, 1.]),                    # pelvis -> lower spine
    1: OFFSETS[2] / np.linalg.norm(OFFSETS[2]),  # chest -> neck
    3: OFFSETS[5] / np.linalg.norm(OFFSETS[5]), 4: OFFSETS[6] / np.linalg.norm(OFFSETS[6]),
    5: np.array([0, 0, -1.]), 6: np.array([0, 0, -1.]),
    7: np.array([0, 0, -1.]), 8: np.array([0, 0, -1.]),
    9: OFFSETS[11] / np.linalg.norm(OFFSETS[11]), 10: OFFSETS[12] / np.linalg.norm(OFFSETS[12]),
}

# ---- source bone names ---------------------------------------------------------------------
# Logical source joints. For every logical joint the first name found in the file is used.
ALIASES = {
    'hips': ['hips', 'pelvis', 'hip', 'root_pelvis', 'bip01_pelvis'],
    'spine': ['spine', 'spine_01', 'spine01', 'lowerback', 'spine1', 'bip01_spine'],
    'chest': ['spine2', 'spine_03', 'chest', 'upperchest', 'spine_02', 'spine1', 'spine3',
              'bip01_spine2', 'bip01_spine1'],
    'neck': ['neck', 'neck_01', 'neck1', 'bip01_neck'],
    'head': ['head', 'bip01_head'],
    'head_end': ['headtop_end', 'head_end', 'headend', 'head_top', 'end_head'],
    'l_arm': ['leftarm', 'upperarm_l', 'l_upperarm', 'leftupperarm', 'bip01_l_upperarm',
              'arm_l', 'left_arm'],
    'l_forearm': ['leftforearm', 'lowerarm_l', 'l_forearm', 'leftlowerarm', 'bip01_l_forearm',
                  'forearm_l', 'left_forearm'],
    'l_hand': ['lefthand', 'hand_l', 'l_hand', 'bip01_l_hand', 'left_hand', 'leftwrist'],
    'r_arm': ['rightarm', 'upperarm_r', 'r_upperarm', 'rightupperarm', 'bip01_r_upperarm',
              'arm_r', 'right_arm'],
    'r_forearm': ['rightforearm', 'lowerarm_r', 'r_forearm', 'rightlowerarm', 'bip01_r_forearm',
                  'forearm_r', 'right_forearm'],
    'r_hand': ['righthand', 'hand_r', 'r_hand', 'bip01_r_hand', 'right_hand', 'rightwrist'],
    'l_thigh': ['leftupleg', 'thigh_l', 'l_thigh', 'leftupperleg', 'bip01_l_thigh', 'lefthip',
                'left_upleg', 'upperleg_l'],
    'l_shin': ['leftleg', 'calf_l', 'l_calf', 'leftlowerleg', 'bip01_l_calf', 'leftknee',
               'left_leg', 'lowerleg_l'],
    'l_foot': ['leftfoot', 'foot_l', 'l_foot', 'bip01_l_foot', 'leftankle', 'left_foot'],
    'l_toe': ['lefttoebase', 'ball_l', 'l_toe', 'lefttoe', 'bip01_l_toe0', 'lefttoes',
              'left_toe', 'lefttoe_end', 'toe_l'],
    'r_thigh': ['rightupleg', 'thigh_r', 'r_thigh', 'rightupperleg', 'bip01_r_thigh',
                'righthip', 'right_upleg', 'upperleg_r'],
    'r_shin': ['rightleg', 'calf_r', 'r_calf', 'rightlowerleg', 'bip01_r_calf', 'rightknee',
               'right_leg', 'lowerleg_r'],
    'r_foot': ['rightfoot', 'foot_r', 'r_foot', 'bip01_r_foot', 'rightankle', 'right_foot'],
    'r_toe': ['righttoebase', 'ball_r', 'r_toe', 'righttoe', 'bip01_r_toe0', 'righttoes',
              'right_toe', 'righttoe_end', 'toe_r'],
}
# target bone -> (rotation joint, direction from, direction to). None = keep rest direction.
BONE_SOURCE = {
    0: ('hips', 'hips', 'spine'),
    1: ('chest', 'chest', 'neck'),
    2: ('head', None, None),
    3: ('l_arm', 'l_arm', 'l_forearm'), 4: ('r_arm', 'r_arm', 'r_forearm'),
    5: ('l_forearm', 'l_forearm', 'l_hand'), 6: ('r_forearm', 'r_forearm', 'r_hand'),
    7: ('l_thigh', 'l_thigh', 'l_shin'), 8: ('r_thigh', 'r_thigh', 'r_shin'),
    9: ('l_shin', 'l_shin', 'l_foot'), 10: ('r_shin', 'r_shin', 'r_foot'),
    11: ('l_foot', None, None), 12: ('r_foot', None, None),
}

# Next joints to aim at when a direction's end joint coincides with its start joint.
DIRECTION_FALLBACK = {'spine': ['chest', 'neck', 'head'], 'neck': ['head', 'head_end'],
                      'l_hand': [], 'r_hand': []}


def canonical(name: str) -> str:
    """Lower case, without rig prefixes ("mixamorig:", "Character1_", "Bip01 ")."""
    n = name.split(':')[-1].split('|')[-1].strip()
    n = re.sub(r'^(character\d*_|armature_|rig_|def[-_])', '', n, flags=re.I)
    return re.sub(r'[\s\-.]', '_', n).lower()


# ---- math ----------------------------------------------------------------------------------
def norm(v):
    v = np.asarray(v, float)
    length = np.linalg.norm(v)
    return v / length if length > 1e-12 else v


def quat_to_matrix(q):
    """q = x, y, z, w."""
    x, y, z, w = norm(q)
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def matrix_to_quat(r):
    """Robust (Bar-Itzhack) rotation matrix -> unit quaternion x, y, z, w."""
    k = np.array([[r[0, 0] - r[1, 1] - r[2, 2], r[1, 0] + r[0, 1], r[2, 0] + r[0, 2],
                   r[2, 1] - r[1, 2]],
                  [r[1, 0] + r[0, 1], r[1, 1] - r[0, 0] - r[2, 2], r[2, 1] + r[1, 2],
                   r[0, 2] - r[2, 0]],
                  [r[2, 0] + r[0, 2], r[2, 1] + r[1, 2], r[2, 2] - r[0, 0] - r[1, 1],
                   r[1, 0] - r[0, 1]],
                  [r[2, 1] - r[1, 2], r[0, 2] - r[2, 0], r[1, 0] - r[0, 1], np.trace(r)]]) / 3
    values, vectors = np.linalg.eigh(k)
    q = vectors[:, np.argmax(values)]
    return norm(q if q[3] >= 0 else -q)


def axis_angle(axis, angle):
    x, y, z = norm(axis) * math.sin(angle / 2)
    return quat_to_matrix([x, y, z, math.cos(angle / 2)])


def between(a, b):
    """Shortest rotation taking direction a onto direction b."""
    a, b = norm(a), norm(b)
    d = float(np.clip(np.dot(a, b), -1, 1))
    if d > 1 - 1e-12:
        return np.eye(3)
    axis = np.cross(a, b)
    if np.linalg.norm(axis) < 1e-9:
        axis = np.cross(a, [1, 0, 0] if abs(a[0]) < .9 else [0, 1, 0])
    return axis_angle(axis, math.acos(d))


def euler_matrix(order: str, degrees):
    """BVH channel order, e.g. 'ZXY': R = Rz * Rx * Ry (intrinsic, as BVH applies them)."""
    r = np.eye(3)
    for axis, value in zip(order, degrees):
        a = math.radians(value)
        c, s = math.cos(a), math.sin(a)
        if axis == 'X':
            m = np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
        elif axis == 'Y':
            m = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
        else:
            m = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
        r = r @ m
    return r


def engine_heading(q):
    """Z of blunted::Quaternion::GetAngles (base/math/quaternion.cpp), q = x, y, z, w."""
    x, y, z, w = q[0], q[2], q[1], q[3]  # the engine swaps the y and z elements here
    test = x * y + z * w
    if abs(test) > .49999:
        return math.copysign(2 * math.atan2(x, z), test)
    return math.atan2(2 * y * w - 2 * x * z, 1 - 2 * y * y - 2 * z * z)


def fk(local, root):
    """Engine forward kinematics: positions and world rotations of the 13 nodes."""
    positions, world = [], []
    for i, p in enumerate(PARENT):
        if p < 0:
            positions.append(np.asarray(root, float).copy())
            world.append(local[i])
        else:
            positions.append(positions[p] + world[p] @ OFFSETS[i])
            world.append(world[p] @ local[i])
    return np.asarray(positions), world


# ---- source motion -------------------------------------------------------------------------
@dataclass
class Motion:
    """World transforms of every source joint, in the source's own coordinates."""
    names: list
    rest_pos: np.ndarray            # [joint, 3]
    rest_rot: np.ndarray            # [joint, 3, 3]
    pos: np.ndarray                 # [frame, joint, 3]
    rot: np.ndarray                 # [frame, joint, 3, 3]
    fps: float
    source: str = ''
    info: dict = field(default_factory=dict)

    def index(self):
        return {n: i for i, n in enumerate(self.names)}


def load_bvh(path: Path) -> Motion:
    tokens = path.read_text(encoding='utf-8', errors='replace').split()
    at = 0
    names, parents, offsets, channels = [], [], [], []
    stack = []

    def take():
        nonlocal at
        at += 1
        return tokens[at - 1]

    assert take().upper() == 'HIERARCHY', 'not a BVH file'
    while at < len(tokens):
        t = take()
        if t in ('ROOT', 'JOINT'):
            names.append(take())
            parents.append(stack[-1] if stack else -1)
            offsets.append(None)
            channels.append([])
        elif t == 'End':
            take()  # "Site"
            names.append(names[stack[-1]] + '_end')
            parents.append(stack[-1])
            offsets.append(None)
            channels.append([])
        elif t == '{':
            stack.append(len(names) - 1)
        elif t == '}':
            stack.pop()
        elif t == 'OFFSET':
            offsets[stack[-1]] = [float(take()) for _ in range(3)]
        elif t == 'CHANNELS':
            count = int(take())
            channels[stack[-1]] = [take() for _ in range(count)]
        elif t == 'MOTION':
            break
    assert take() == 'Frames:'
    frames = int(take())
    assert take() == 'Frame' and take() == 'Time:'
    frame_time = float(take())
    values = np.array([float(v) for v in tokens[at:]], float)
    width = sum(len(c) for c in channels)
    assert len(values) >= frames * width, 'truncated BVH motion'
    values = values[:frames * width].reshape(frames, width)
    offsets = np.array(offsets, float)
    count = len(names)
    pos = np.zeros((frames, count, 3))
    rot = np.zeros((frames, count, 3, 3))
    for f in range(frames):
        column = 0
        for j in range(count):
            translation = offsets[j].copy()
            order, angles = '', []
            for c in channels[j]:
                v = values[f, column]
                column += 1
                if c.endswith('position'):
                    translation['XYZ'.index(c[0].upper())] = v
                else:
                    order += c[0].upper()
                    angles.append(v)
            local = euler_matrix(order, angles) if order else np.eye(3)
            p = parents[j]
            if p < 0:
                pos[f, j] = translation
                rot[f, j] = local
            else:
                pos[f, j] = pos[f, p] + rot[f, p] @ translation
                rot[f, j] = rot[f, p] @ local
    rest_pos = np.zeros((count, 3))
    for j in range(count):
        rest_pos[j] = offsets[j] + (rest_pos[parents[j]] if parents[j] >= 0 else 0)
    rest_rot = np.repeat(np.eye(3)[None], count, axis=0)
    return Motion(names, rest_pos, rest_rot, pos, rot, 1.0 / frame_time, str(path),
                  {'format': 'bvh', 'frames': frames})


def _gltf_parts(path: Path):
    data = path.read_bytes()
    if data[:4] == b'glTF':
        magic, version, total = struct.unpack_from('<III', data)
        assert version == 2, 'only glTF 2.0'
        chunks, at = {}, 12
        while at < total:
            size, kind = struct.unpack_from('<II', data, at)
            chunks[kind] = data[at + 8:at + 8 + size]
            at += 8 + size
        return json.loads(chunks[0x4E4F534A]), [chunks.get(0x004E4942, b'')]
    g = json.loads(data.decode('utf-8'))
    buffers = []
    for b in g.get('buffers', []):
        uri = b.get('uri', '')
        if uri.startswith('data:'):
            import base64
            buffers.append(base64.b64decode(uri.split(',', 1)[1]))
        else:
            buffers.append((path.parent / uri).read_bytes())
    return g, buffers


def load_gltf(path: Path, clip=None) -> Motion:
    g, buffers = _gltf_parts(path)
    component = {5126: ('f', 4), 5122: ('h', 2), 5123: ('H', 2), 5120: ('b', 1), 5121: ('B', 1)}
    scale = {5122: 32767., 5123: 65535., 5120: 127., 5121: 255.}

    def accessor(index):
        a = g['accessors'][index]
        view = g['bufferViews'][a['bufferView']]
        code, size = component[a['componentType']]
        width = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]
        buffer = buffers[view.get('buffer', 0)]
        offset = view.get('byteOffset', 0) + a.get('byteOffset', 0)
        stride = view.get('byteStride', width * size)
        out = np.array([struct.unpack_from('<' + code * width, buffer, offset + i * stride)
                        for i in range(a['count'])], float)
        if a['componentType'] != 5126 and a.get('normalized', False):
            out = np.maximum(out / scale[a['componentType']], -1)
        return out

    animations = g.get('animations', [])
    assert animations, 'the file has no animation'
    if clip is None:
        chosen = animations[0]
    elif str(clip).isdigit():
        chosen = animations[int(clip)]
    else:
        chosen = next(a for a in animations if a.get('name') == clip)
    nodes = g['nodes']
    parents = {c: i for i, n in enumerate(nodes) for c in n.get('children', [])}
    tracks = {}
    for channel in chosen['channels']:
        sampler = chosen['samplers'][channel['sampler']]
        times = accessor(sampler['input'])[:, 0]
        values = accessor(sampler['output'])
        mode = sampler.get('interpolation', 'LINEAR')
        if mode == 'CUBICSPLINE':
            values = values[1::3]
        tracks[(channel['target']['node'], channel['target']['path'])] = (times, values, mode)
    start = min(t[0][0] for t in tracks.values())
    end = max(t[0][-1] for t in tracks.values())

    def sample(node, path_, t, default):
        key = (node, path_)
        if key not in tracks:
            return np.asarray(default, float)
        ts, vs, mode = tracks[key]
        if len(ts) == 1 or t <= ts[0]:
            v = vs[0]
        elif t >= ts[-1]:
            v = vs[-1]
        else:
            i = int(np.searchsorted(ts, t, side='right') - 1)
            f = (t - ts[i]) / max(ts[i + 1] - ts[i], 1e-9)
            a, z = vs[i], vs[i + 1]
            if mode == 'STEP':
                f = 0
            if path_ == 'rotation' and np.dot(a, z) < 0:
                z = -z
            v = a * (1 - f) + z * f
        return norm(v) if path_ == 'rotation' else v

    def local_matrix(i, t):
        n = nodes[i]
        m = np.eye(4)
        animated = any((i, p) in tracks for p in ('rotation', 'translation', 'scale'))
        if 'matrix' in n and not animated:
            return np.array(n['matrix'], float).reshape(4, 4).T
        m[:3, :3] = quat_to_matrix(sample(i, 'rotation', t, n.get('rotation', [0, 0, 0, 1])))
        m[:3, :3] = m[:3, :3] @ np.diag(sample(i, 'scale', t, n.get('scale', [1, 1, 1])))
        m[:3, 3] = sample(i, 'translation', t, n.get('translation', [0, 0, 0]))
        return m

    def world_all(t):
        cache = {}

        def visit(i):
            if i not in cache:
                cache[i] = (visit(parents[i]) if i in parents else np.eye(4)) @ local_matrix(i, t)
            return cache[i]
        return [visit(i) for i in range(len(nodes))]

    skins = g.get('skins', [])
    joints = skins[0]['joints'] if skins else list(range(len(nodes)))
    names = [nodes[j].get('name', f'node{j}') for j in joints]
    rest = {}
    if skins and 'inverseBindMatrices' in skins[0]:
        inverse = accessor(skins[0]['inverseBindMatrices'])
        # Bind matrices are skeleton-root relative; add the root's parent placement.
        for j, m in zip(joints, inverse):
            rest[j] = np.linalg.inv(m.reshape(4, 4).T)
    else:
        static = []
        cache = {}

        def visit_rest(i):
            if i not in cache:
                n = nodes[i]
                m = np.eye(4)
                if 'matrix' in n:
                    m = np.array(n['matrix'], float).reshape(4, 4).T
                else:
                    m[:3, :3] = quat_to_matrix(n.get('rotation', [0, 0, 0, 1])) @ np.diag(
                        n.get('scale', [1, 1, 1]))
                    m[:3, 3] = n.get('translation', [0, 0, 0])
                cache[i] = (visit_rest(parents[i]) if i in parents else np.eye(4)) @ m
            return cache[i]
        for j in joints:
            rest[j] = visit_rest(j)
        del static
    fps = 100.0
    count = max(2, int(round((end - start) * fps)) + 1)
    pos = np.zeros((count, len(joints), 3))
    rot = np.zeros((count, len(joints), 3, 3))
    # Inverse bind matrices are in the skin's space; animated worlds include any armature
    # node above the skeleton. Express both relative to the skeleton root's parent.
    root_parent = parents.get(joints[0])
    for f in range(count):
        worlds = world_all(start + f / fps)
        base = np.linalg.inv(worlds[root_parent]) if root_parent is not None and skins else np.eye(4)
        for k, j in enumerate(joints):
            m = base @ worlds[j]
            pos[f, k] = m[:3, 3]
            rot[f, k] = _orthonormal(m[:3, :3])
    rest_pos = np.array([rest[j][:3, 3] for j in joints])
    rest_rot = np.array([_orthonormal(rest[j][:3, :3]) for j in joints])
    return Motion(names, rest_pos, rest_rot, pos, rot, fps, str(path),
                  {'format': 'gltf', 'clip': chosen.get('name'), 'duration_s': end - start})


def _orthonormal(m):
    u, _, vt = np.linalg.svd(m)
    r = u @ vt
    if np.linalg.det(r) < 0:
        u[:, -1] *= -1
        r = u @ vt
    return r


def load_any(path: Path, clip=None) -> Motion:
    suffix = path.suffix.lower()
    if suffix == '.bvh':
        return load_bvh(path)
    if suffix in ('.glb', '.gltf'):
        return load_gltf(path, clip)
    if suffix == '.fbx':
        # No FBX parser in the standard library. Use FBX2glTF (BSD licence, Meta) or Blender.
        tool = shutil.which('FBX2glTF') or shutil.which('fbx2gltf')
        temporary = Path(tempfile.mkdtemp())
        if tool:
            subprocess.run([tool, '--binary', '--input', str(path), '--output',
                            str(temporary / 'motion')], check=True)
            return load_gltf(next(temporary.glob('*.glb')), clip)
        blender = shutil.which('blender')
        if blender:
            out = temporary / 'motion.glb'
            script = ('import bpy,sys;bpy.ops.wm.read_factory_settings(use_empty=True);'
                      f'bpy.ops.import_scene.fbx(filepath=r"{path}");'
                      f'bpy.ops.export_scene.gltf(filepath=r"{out}",export_format="GLB")')
            subprocess.run([blender, '-b', '--python-expr', script], check=True)
            return load_gltf(out, clip)
        raise SystemExit('FBX: install FBX2glTF (github.com/facebookincubator/FBX2glTF) or '
                         'Blender, or export the clip to GLB/BVH first.')
    raise SystemExit(f'unsupported file type: {suffix}')


# ---- retarget ------------------------------------------------------------------------------
def resolve_joints(motion: Motion, overrides=None):
    lookup = {canonical(n): i for i, n in enumerate(motion.names)}
    found = {}
    for logical, aliases in ALIASES.items():
        for alias in aliases:
            if alias in lookup:
                found[logical] = lookup[alias]
                break
    for logical, name in (overrides or {}).items():
        key = canonical(name)
        if key not in lookup:
            raise SystemExit(f'bone map: "{name}" not in the file')
        found[logical] = lookup[key]
    # A chest that is not between the spine and the neck would twist the trunk.
    if 'chest' not in found and 'spine' in found:
        found['chest'] = found['spine']
    missing = [k for k in ('hips', 'chest', 'neck', 'head', 'l_arm', 'l_forearm', 'l_hand',
                           'r_arm', 'r_forearm', 'r_hand', 'l_thigh', 'l_shin', 'l_foot',
                           'r_thigh', 'r_shin', 'r_foot') if k not in found]
    if 'spine' not in found and 'chest' in found:
        found['spine'] = found['chest']
    if missing:
        raise SystemExit('missing source bones: ' + ', '.join(missing) +
                         '\nuse --bone-map file.json, e.g. {"l_arm": "L_UpperArm"}; bones in the '
                         'file: ' + ', '.join(motion.names))
    return found


def source_basis(motion: Motion, j):
    """Rotation C taking source coordinates to engine axes (z up, left +x, forward -y),
    found from the rest pose itself, so the source up axis and facing do not matter."""
    up = motion.rest_pos[j['head']] - motion.rest_pos[j['hips']]
    left = motion.rest_pos[j['l_thigh']] - motion.rest_pos[j['r_thigh']]
    if np.linalg.norm(left) < 1e-6:
        left = motion.rest_pos[j['l_arm']] - motion.rest_pos[j['r_arm']]
    # Files are axis aligned: the vertical is the coordinate axis nearest to pelvis->head
    # (a rest pose often leans a little, which must not tilt the whole clip).
    axis = int(np.argmax(np.abs(up)))
    up = np.eye(3)[axis] * np.sign(up[axis])
    left = norm(left - up * np.dot(left, up))
    forward = np.cross(left, up)  # engine: left(+x) x up(+z) = -y = forward
    mirrored = False
    if 'l_toe' in j:
        toe = motion.rest_pos[j['l_toe']] - motion.rest_pos[j['l_foot']]
        # Toes point forward. If they point backwards, the file is left-handed (its "Left"
        # bones are on the actor's left, but the coordinates are reflected).
        mirrored = bool(np.dot(toe, forward) < -.3 * np.linalg.norm(toe))
    if mirrored:
        forward = -forward  # then C is a reflection; C R C^T stays a proper rotation
    source = np.column_stack([left, -forward, up])  # source vectors of engine x, y, z
    return source.T, mirrored


def retarget(motion: Motion, start_s=0., end_s=None, step=1, keep_heading=False,
             bone_map=None, keep_root_xy=True, rest_frame=None):
    if rest_frame is not None:
        # Use a frame of the clip as the rest pose (CMU BVH by B. Hahne: frame 0 is a T-pose,
        # while the zero-rotation pose has the legs spread).
        motion = Motion(motion.names, motion.pos[rest_frame].copy(), motion.rot[rest_frame].copy(),
                        motion.pos, motion.rot, motion.fps, motion.source, motion.info)
    j = resolve_joints(motion, bone_map)
    C, mirrored = source_basis(motion, j)
    # Engine-space rest pose of the source.
    rest_pos = motion.rest_pos @ C.T
    rest_rot = np.einsum('ab,jbc,dc->jad', C, motion.rest_rot, C)
    leg = (rest_pos[j['hips'], 2] - (rest_pos[j['l_foot'], 2] + rest_pos[j['r_foot'], 2]) / 2)
    target_leg = PELVIS_HEIGHT - ANKLE_REST_HEIGHT
    scale = target_leg / max(leg, 1e-6)

    align = {}
    for bone, (rot_joint, a, z) in BONE_SOURCE.items():
        if a is None:
            align[bone] = np.eye(3)
        else:
            # Rigs often stack joints at one point (CMU: Neck sits exactly on Spine1); a zero
            # length direction would turn the bone at random, so walk further up the chain.
            src = rest_pos[j[z]] - rest_pos[j[a]]
            for further in DIRECTION_FALLBACK.get(z, []):
                if np.linalg.norm(src) > .02 * leg or further not in j:
                    break
                src = rest_pos[j[further]] - rest_pos[j[a]]
            if np.linalg.norm(src) <= .02 * leg:
                raise SystemExit(f'{NAMES[bone]}: source bones {a} and {z} are at the same point')
            align[bone] = between(TARGET_DIR[bone], src)

    # The turf: where the feet are at their lowest over the whole source clip (2nd percentile
    # of the lowest foot/toe joint), not the rest pose - a rest frame can sit anywhere (CMU puts
    # its T-pose at the actor's first position, below the turf when the actor lies down).
    feet = [i for i, n in enumerate(motion.names) if any(k in canonical(n) for k in ('foot', 'toe'))]
    feet = feet or [j['l_foot'], j['r_foot']]
    clip_floor = float(np.percentile((motion.pos[:, feet] @ C.T)[:, :, 2].min(axis=1), 2))
    rest_floor = float(rest_pos[feet, 2].min())
    # A rest pose standing on the turf is the more exact reference (no toe-off dips); only a
    # rest pose placed elsewhere falls back to the clip's own floor.
    floor = rest_floor if abs(rest_floor - clip_floor) < .25 * leg else clip_floor
    ankle_above_floor = (rest_pos[j['l_foot'], 2] + rest_pos[j['r_foot'], 2]) / 2 - rest_floor

    first = int(round(start_s * motion.fps))
    last = len(motion.pos) - 1 if end_s is None else min(len(motion.pos) - 1,
                                                         int(round(end_s * motion.fps)))
    duration = (last - first) / motion.fps
    frames = int(math.floor(duration * 1000 / FRAME_MS + 1e-6)) + 1

    def at(time_s):
        x = first + time_s * motion.fps
        i = int(np.clip(math.floor(x), first, max(first, last - 1)))
        f = float(np.clip(x - i, 0, 1)) if last > first else 0.
        i2 = min(i + 1, last)
        p = motion.pos[i] * (1 - f) + motion.pos[i2] * f
        r = np.array([_slerp_matrix(motion.rot[i, k], motion.rot[i2, k], f)
                      for k in range(len(motion.names))])
        return p @ C.T, np.einsum('ab,jbc,dc->jad', C, r, C)

    out_root, out_local, out_world = [], [], []
    for frame in range(frames):
        p, r = at(frame * FRAME_MS / 1000.)
        world = [None] * 13
        for bone, (rot_joint, a, z) in BONE_SOURCE.items():
            k = j[rot_joint]
            delta = r[k] @ rest_rot[k].T
            world[bone] = _orthonormal(delta @ align[bone])
        local = [world[b] if PARENT[b] < 0 else world[PARENT[b]].T @ world[b] for b in range(13)]
        hips = p[j['hips']]
        root = np.array([hips[0] * scale, hips[1] * scale, 0.])
        # Our legs differ from the actor's: place the body so that the lowest ankle is exactly
        # as high above the turf as the actor's (scaled), so planted feet, jumps and a keeper
        # lying on the ground keep their contact with the turf.
        src_low = (min(p[j['l_foot'], 2], p[j['r_foot'], 2]) - floor - ankle_above_floor) * scale
        positions, _ = fk(local, [0, 0, PELVIS_HEIGHT])
        low = min(positions[11, 2], positions[12, 2])
        root[2] = ANKLE_REST_HEIGHT + src_low - low
        out_root.append(root)
        out_local.append(local)
        out_world.append(world)
    out_root = np.array(out_root)
    # Start at the origin, facing -y (unless the clip's heading is part of its meaning).
    out_root[:, :2] -= out_root[0, :2]
    if not keep_root_xy:
        out_root[:, :2] = 0
    if not keep_heading:
        # Same heading measure as the engine (Animation::GetIncomingBodyAngle), so that its
        # ConvertToStartFacingForwardIfIdle finds nothing left to turn.
        for _ in range(3):
            yaw = engine_heading(matrix_to_quat(out_local[0][0]))
            fix = axis_angle([0, 0, 1], -yaw)
            for f in range(frames):
                out_local[f][0] = fix @ out_local[f][0]
                out_root[f] = fix @ out_root[f]
    report = {'source': motion.source, 'source_format': motion.info.get('format'),
              'source_fps': motion.fps, 'frames': frames, 'duration_ms': (frames - 1) * FRAME_MS,
              'scale': scale, 'mirrored_source': mirrored,
              'bones': {NAMES[b]: motion.names[j[s[0]]] for b, s in BONE_SOURCE.items()}}
    return Clip(out_root, out_local, step), report


def _slerp_matrix(a, b, f):
    if f <= 0:
        return a
    if f >= 1:
        return b
    qa, qb = matrix_to_quat(a), matrix_to_quat(b)
    if np.dot(qa, qb) < 0:
        qb = -qb
    return quat_to_matrix(qa * (1 - f) + qb * f)


# ---- engine clip ---------------------------------------------------------------------------
@dataclass
class Clip:
    root: np.ndarray   # [frame, 3] "player" translation
    local: list        # [frame][13] 3x3 local rotations
    step: int = 1
    variables: dict = field(default_factory=dict)
    touch: tuple | None = None  # (frame, x, y, z) ball position at the touch

    @property
    def frames(self):
        return len(self.root)

    def world(self, frame):
        return fk(self.local[frame], self.root[frame] + [0, 0, PELVIS_HEIGHT])

    def key_frames(self):
        keys = list(range(0, self.frames, max(1, self.step)))
        if keys[-1] != self.frames - 1:
            keys.append(self.frames - 1)
        if self.touch and self.touch[0] not in keys:
            keys = sorted(set(keys) | {self.touch[0]})
        return keys

    def write(self, path: Path, header=None):
        keys = self.key_frames()
        lines = ['player,' + ','.join(
            f'{f},{self.root[f][0]:.6f},{self.root[f][1]:.6f},{self.root[f][2]:.6f}'
            for f in keys)]
        previous = [None] * 13
        quats = {}
        for f in keys:
            row = []
            for b in range(13):
                q = matrix_to_quat(self.local[f][b])
                if previous[b] is not None and np.dot(q, previous[b]) < 0:
                    q = -q
                previous[b] = q
                row.append(q)
            quats[f] = row
        for b, name in enumerate(NAMES):
            lines.append(name + ',' + ','.join(
                f'{f},{quats[f][b][0]:.6f},{quats[f][b][1]:.6f},{quats[f][b][2]:.6f},'
                f'{quats[f][b][3]:.6f}' for f in keys))
        if self.touch:
            frame, x, y, z = self.touch
            lines.append(f'extension,football,{frame},{x:.6f},{y:.6f},{z:.6f}')
        variables = dict(self.variables)
        variables.setdefault('type', 'movement')
        for key, value in variables.items():
            lines += [f'<{key}>', f'\t{value}', f'</{key}>']
        path.write_text('\n'.join(lines) + '\n', encoding='utf-8')


def read_anim(path: Path):
    """Parse an engine .anim (any key spacing) into a dense 100 fps Clip."""
    rows, variables, touch = [], {}, None
    text = path.read_text(encoding='utf-8', errors='replace').splitlines()
    i = 0
    while i < len(text):
        line = text[i].strip()
        if line.startswith('extension'):
            parts = line.split(',')
            if len(parts) >= 6 and parts[1] == 'football':
                touch = (int(float(parts[2])), *map(float, parts[3:6]))
        elif line.startswith('<') and not line.startswith('</'):
            key = line.strip('<>')
            value = []
            i += 1
            while i < len(text) and text[i].strip() != f'</{key}>':
                value.append(text[i].strip())
                i += 1
            variables[key] = ' '.join(v for v in value if v)
        elif line:
            rows.append(line.split(','))
        i += 1
    keys = {}
    for row in rows:
        name = row[0]
        width = 4 if name == 'player' else 5
        values = row[1:]
        keys[name] = {int(float(values[k])): np.array(values[k + 1:k + width], float)
                      for k in range(0, len(values) - width + 1, width)}
    frames = max(max(k) for k in keys.values()) + 1

    def dense(track, frame, rotation):
        ks = sorted(track)
        if frame <= ks[0]:
            return track[ks[0]]
        if frame >= ks[-1]:
            return track[ks[-1]]
        i = int(np.searchsorted(ks, frame, side='right') - 1)
        a, z = track[ks[i]], track[ks[i + 1]]
        f = (frame - ks[i]) / (ks[i + 1] - ks[i])
        if rotation and np.dot(a, z) < 0:
            z = -z
        v = a * (1 - f) + z * f
        return norm(v) if rotation else v

    root = np.array([dense(keys['player'], f, False) for f in range(frames)])
    local = [[quat_to_matrix(dense(keys[n], f, True)) for n in NAMES] for f in range(frames)]
    return Clip(root, local, 1, variables, touch)


def add_touch(clip: Clip, frame: int, foot: str = 'auto'):
    """Ball at the touch: in front of the kicking ankle, resting on the turf (r = 0.11)."""
    positions, world = clip.world(frame)
    if foot == 'auto':
        # The kicking foot is the faster one at the touch.
        a, b = max(frame - 2, 0), min(frame + 2, clip.frames - 1)
        speed = [np.linalg.norm(clip.world(b)[0][k] - clip.world(a)[0][k]) for k in (11, 12)]
        side = 11 if speed[0] >= speed[1] else 12
    else:
        side = 11 if foot.startswith('l') else 12
    ankle = positions[side]
    forward = world[side] @ np.array([0, -1., 0])
    forward[2] = 0
    ball = ankle + norm(forward) * .10
    clip.touch = (frame, float(ball[0]), float(ball[1]), .11)
    clip.variables.setdefault('touchfoot', 'left' if side == 11 else 'right')
    return clip.touch


def quality(clip: Clip):
    """Checks that matter in game: turf penetration, ankle skate while planted, joint speed."""
    ankles, worst_speed = [], 0.
    for f in range(clip.frames):
        positions, _ = clip.world(f)
        ankles.append(positions[[11, 12]])
    ankles = np.array(ankles)
    penetration = float(max(0., ANKLE_REST_HEIGHT - .015 - ankles[:, :, 2].min()))
    skate = []
    for side in range(2):
        z = ankles[:, side, 2]
        for f in range(1, clip.frames):
            if z[f] < ANKLE_REST_HEIGHT + .02 and z[f - 1] < ANKLE_REST_HEIGHT + .02:
                skate.append(np.linalg.norm(ankles[f, side, :2] - ankles[f - 1, side, :2]) /
                             (FRAME_MS / 1000))
    for f in range(1, clip.frames):
        for b in range(1, 13):
            qa, qb = matrix_to_quat(clip.local[f - 1][b]), matrix_to_quat(clip.local[f][b])
            angle = 2 * math.acos(min(1., abs(float(np.dot(qa, qb)))))
            worst_speed = max(worst_speed, math.degrees(angle) / (FRAME_MS / 1000))
    return {'turf_penetration_m': penetration,
            'planted_ankle_speed_mean_mps': float(np.mean(skate)) if skate else 0.,
            'planted_ankle_speed_p95_mps': float(np.percentile(skate, 95)) if skate else 0.,
            'max_joint_speed_deg_s': worst_speed}


# ---- export (inspection in Blender, and the round-trip test) ------------------------------
# Engine node -> BVH joint (Mixamo-like names, so this importer reads it back).
BVH_JOINTS = [  # name, engine bone or None (fixed helper joint), parent index, engine offset
    ('Hips', 0, -1, None), ('Spine', 1, 0, None), ('Neck', 2, 1, None),
    ('Head', None, 2, np.array([0, 0, .12])),
    ('LeftArm', 3, 1, None), ('LeftForeArm', 5, 4, None), ('LeftHand', None, 5, HAND),
    ('RightArm', 4, 1, None), ('RightForeArm', 6, 7, None), ('RightHand', None, 8, HAND),
    ('LeftUpLeg', 7, 0, None), ('LeftLeg', 9, 10, None), ('LeftFoot', 11, 11, None),
    ('LeftToeBase', None, 12, np.array([0, -.13, -.06])),
    ('RightUpLeg', 8, 0, None), ('RightLeg', 10, 14, None), ('RightFoot', 12, 15, None),
    ('RightToeBase', None, 16, np.array([0, -.13, -.06])),
]
END_SITES = {'Head': [0, 0, .10], 'LeftHand': [0, 0, -.08], 'RightHand': [0, 0, -.08],
             'LeftToeBase': [0, -.06, 0], 'RightToeBase': [0, -.06, 0]}


def euler_zxy(r):
    """R = Rz(a) Rx(b) Ry(c) -> degrees (a, b, c)."""
    b = math.asin(float(np.clip(r[2, 1], -1, 1)))
    a = math.atan2(-r[0, 1], r[1, 1])
    c = math.atan2(-r[2, 0], r[2, 2])
    return [math.degrees(a), math.degrees(b), math.degrees(c)]


def export_bvh(clip: Clip, path: Path, tpose=False, unit=1.0, yaw_deg=0., mirror=False,
               leg_scale=1., arm_scale=1.):
    """Writes the clip as a Y-up BVH. tpose=True uses a T-pose rest (arms horizontal), as
    most mocap files do, so re-importing it exercises the real retarget path. leg_scale and
    arm_scale give the "actor" other proportions (thigh/shin and upper/lower arm lengths)."""
    to_bvh = np.array([[1., 0, 0], [0, 0, 1], [0, -1, 0]]) @ axis_angle([0, 0, 1],
                                                                       math.radians(yaw_deg))
    if mirror:
        to_bvh = np.diag([-1., 1, 1]) @ to_bvh
    rest_offsets, rest_fix = [], []
    for name, bone, parent, extra in BVH_JOINTS:
        offset = OFFSETS[bone] if bone is not None else extra
        if name == 'Hips':
            offset = np.array([0, 0, PELVIS_HEIGHT])
        if tpose and name in ('LeftForeArm', 'RightForeArm', 'LeftHand', 'RightHand'):
            length = np.linalg.norm(offset)
            offset = np.array([length if name.startswith('Left') else -length, 0, 0])
        if name in ('LeftLeg', 'RightLeg', 'LeftFoot', 'RightFoot'):
            offset = offset * leg_scale
        if name in ('LeftForeArm', 'RightForeArm', 'LeftHand', 'RightHand'):
            offset = offset * arm_scale
        rest_offsets.append(offset)
    if leg_scale != 1.:
        rest_offsets[0] = np.array([0, 0, ANKLE_REST_HEIGHT + (PELVIS_HEIGHT - ANKLE_REST_HEIGHT)
                                    * leg_scale])
    # Rotation R_i with R_i * bvh_child_offset = engine_child_offset (identity unless T-pose).
    for k, (name, bone, parent, extra) in enumerate(BVH_JOINTS):
        child = next((c for c, j in enumerate(BVH_JOINTS) if j[2] == k), None)
        if child is None or not tpose or name not in ('LeftArm', 'RightArm', 'LeftForeArm',
                                                      'RightForeArm'):
            rest_fix.append(np.eye(3))
            continue
        engine_child = (OFFSETS[BVH_JOINTS[child][1]] if BVH_JOINTS[child][1] is not None
                        else BVH_JOINTS[child][3])
        rest_fix.append(between(rest_offsets[child], engine_child))
    lines = ['HIERARCHY']

    def write_joint(k, depth):
        name = BVH_JOINTS[k][0]
        pad = '  ' * depth
        o = to_bvh @ rest_offsets[k] * unit
        lines.append(f'{pad}{"ROOT" if k == 0 else "JOINT"} {name}')
        lines.append(pad + '{')
        lines.append(f'{pad}  OFFSET {o[0]:.6f} {o[1]:.6f} {o[2]:.6f}')
        lines.append(f'{pad}  CHANNELS ' + ('6 Xposition Yposition Zposition ' if k == 0 else '3 ')
                     + 'Zrotation Xrotation Yrotation')
        children = [c for c, j in enumerate(BVH_JOINTS) if j[2] == k]
        for c in children:
            write_joint(c, depth + 1)
        if not children:
            e = to_bvh @ np.array(END_SITES[name]) * unit
            lines.extend([f'{pad}  End Site', pad + '  {', f'{pad}    OFFSET {e[0]:.6f} {e[1]:.6f} '
                      f'{e[2]:.6f}', pad + '  }'])
        lines.append(pad + '}')

    write_joint(0, 0)
    lines += ['MOTION', f'Frames: {clip.frames}', f'Frame Time: {FRAME_MS / 1000:.6f}']
    for f in range(clip.frames):
        _, world = clip.world(f)
        bvh_world_engine = []  # world rotation of each BVH joint, engine axes
        for k, (name, bone, parent, extra) in enumerate(BVH_JOINTS):
            if bone is None:  # helper joints (head top, hands, toes) keep the parent's turn
                bvh_world_engine.append(bvh_world_engine[parent])
            else:
                bvh_world_engine.append(world[bone] @ rest_fix[k])
        values = []
        root = (clip.root[f] + [0, 0, PELVIS_HEIGHT])
        if leg_scale != 1.:
            # Same lowest-ankle height above the turf as the clip, scaled with the actor.
            engine_positions, _ = clip.world(f)
            low = min(engine_positions[11, 2], engine_positions[12, 2])
            joint_pos = [np.zeros(3)]
            for k in range(1, len(BVH_JOINTS)):
                parent = BVH_JOINTS[k][2]
                joint_pos.append(joint_pos[parent] + bvh_world_engine[parent] @ rest_offsets[k])
            bvh_low = min(joint_pos[12][2], joint_pos[16][2])
            root = np.array([root[0] * leg_scale, root[1] * leg_scale,
                             ANKLE_REST_HEIGHT * leg_scale + (low - ANKLE_REST_HEIGHT) * leg_scale
                             - bvh_low])
        values += list(to_bvh @ root * unit)
        for k, (name, bone, parent, extra) in enumerate(BVH_JOINTS):
            w = bvh_world_engine[k]
            local = w if parent < 0 else bvh_world_engine[parent].T @ w
            values += euler_zxy(to_bvh @ local @ to_bvh.T)
        lines.append(' '.join(f'{v:.6f}' for v in values))
    path.write_text('\n'.join(lines) + '\n', encoding='utf-8')


# ---- provenance ----------------------------------------------------------------------------
PROVENANCE = Path(__file__).resolve().parents[2] / 'docs' / 'animation_sources.csv'


def record_provenance(args, report):
    """One line per imported clip: output, source file and hash, URL, licence, date."""
    import csv
    import datetime
    import hashlib
    new = not PROVENANCE.exists()
    PROVENANCE.parent.mkdir(parents=True, exist_ok=True)
    digest = hashlib.sha256(Path(args.source).read_bytes()).hexdigest()
    try:
        output = Path(args.output).resolve().relative_to(PROVENANCE.parents[1])
    except ValueError:
        output = Path(args.output).name
    with PROVENANCE.open('a', newline='', encoding='utf-8') as f:
        w = csv.writer(f)
        if new:
            w.writerow(['anim', 'source_file', 'source_sha256', 'source_url', 'license', 'clip',
                        'start_s', 'end_s', 'imported'])
        w.writerow([str(output), Path(args.source).name, digest, args.source_url, args.license,
                    args.clip or '', args.start, args.end if args.end is not None else '',
                    datetime.date.today().isoformat()])


# ---- CLI -----------------------------------------------------------------------------------
TYPES = ['movement', 'ballcontrol', 'trap', 'shortpass', 'longpass', 'highpass', 'shot',
         'deflect', 'interfere', 'sliding', 'trip', 'special', 'celebration']


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('source', type=Path, help='.bvh, .glb, .gltf or .fbx')
    p.add_argument('output', type=Path, help='output .anim')
    p.add_argument('--clip', help='glTF animation name or index')
    p.add_argument('--start', type=float, default=0., help='trim start, seconds')
    p.add_argument('--end', type=float, help='trim end, seconds')
    p.add_argument('--type', default='movement', choices=TYPES)
    p.add_argument('--touch', type=float,
                   help='ball touch time in seconds after --start (kicks, passes, traps)')
    p.add_argument('--touch-foot', default='auto', choices=['auto', 'left', 'right'])
    p.add_argument('--var', action='append', default=[], metavar='KEY=VALUE',
                   help='extra anim variable, e.g. balldirection=0,-1,0 (repeatable)')
    p.add_argument('--step', type=int, default=2, help='key every N frames of 10 ms')
    p.add_argument('--keep-heading', action='store_true', help='do not turn frame 0 to face -y')
    p.add_argument('--in-place', action='store_true', help='drop horizontal root motion')
    p.add_argument('--bone-map', type=Path, help='JSON {logical: source bone name}')
    p.add_argument('--rest-frame', type=int,
                   help='take the rest pose from this source frame (CMU BVH: 0, the T-pose)')
    p.add_argument('--report', type=Path, help='write the import report as JSON')
    p.add_argument('--source-url', help='where the clip comes from (URL or "own capture ...")')
    p.add_argument('--license', help='licence of the source, e.g. "CC0", "CC BY 4.0 (author)"')
    p.add_argument('--no-provenance', action='store_true',
                   help='do not record the source (tests / private experiments only)')
    a = p.parse_args(argv)
    if not a.no_provenance and (not a.source_url or not a.license):
        raise SystemExit('pass --source-url and --license: every imported clip is recorded in '
                         'docs/animation_sources.csv (or --no-provenance for a private test)')

    motion = load_any(a.source, a.clip)
    overrides = json.loads(a.bone_map.read_text()) if a.bone_map else None
    clip, report = retarget(motion, a.start, a.end, a.step, a.keep_heading, overrides,
                            not a.in_place, a.rest_frame)
    clip.variables['type'] = a.type
    for item in a.var:
        key, _, value = item.partition('=')
        clip.variables[key.strip()] = value.strip()
    if a.touch is not None:
        frame = int(round(a.touch * 1000 / FRAME_MS))
        if not 0 <= frame < clip.frames:
            raise SystemExit('--touch is outside the trimmed clip')
        report['touch'] = add_touch(clip, frame, a.touch_foot)
    elif a.type not in ('movement', 'trip', 'special', 'celebration'):
        raise SystemExit(f'type "{a.type}" needs a ball touch: pass --touch <seconds>')
    report['quality'] = quality(clip)
    a.output.parent.mkdir(parents=True, exist_ok=True)
    clip.write(a.output)
    report['output'] = str(a.output)
    if not a.no_provenance:
        record_provenance(a, report)
    text = json.dumps(report, indent=2, default=float)
    if a.report:
        a.report.write_text(text, encoding='utf-8')
    print(text)


if __name__ == '__main__':
    main()
