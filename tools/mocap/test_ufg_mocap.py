#!/usr/bin/env python3
"""Round-trip test of the mocap importer on the game's own animations.

Each engine clip is exported as a BVH that looks like typical mocap (T-pose rest, Y-up,
centimetres, turned 37 degrees, optionally mirrored handedness), imported back with the
retarget and compared bone by bone. Also checks GLB import on a synthetic glTF file and
that the written .anim parses back to the same pose.
Usage: test_ufg_mocap.py <assets/media/animations> [out dir for UFGMocapAnimLoadTest]
UFG_MODIFIED_NOTICE: UFG Football 2027 stage 1 animation tooling, 2026-12-05.
"""
import json
import math
import struct
import sys
import tempfile
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufg_mocap as m  # noqa: E402

CLIPS = ['movement/walk/000_accel.anim', 'movement/sprint', 'shot/idle', 'deflect/idle',
         'trip/trip_t1', 'celebration/happy_extreme', 'sliding/walk', 'trap/walk']


def angle_deg(a, b):
    qa, qb = m.matrix_to_quat(a), m.matrix_to_quat(b)
    return math.degrees(2 * math.acos(min(1., abs(float(np.dot(qa, qb))))))


def compare(original, imported, label):
    assert imported.frames == original.frames, (label, imported.frames, original.frames)
    worst, root_xy, root_z = 0., 0., 0.
    for f in range(original.frames):
        for b in range(13):
            worst = max(worst, angle_deg(original.local[f][b], imported.local[f][b]))
        o = original.root[f] - [original.root[0][0], original.root[0][1], 0]
        root_xy = max(root_xy, float(np.linalg.norm(o[:2] - imported.root[f][:2])))
        root_z = max(root_z, abs(float(o[2] - imported.root[f][2])))
    return worst, root_xy, root_z


def pick(base: Path, entry):
    p = base / entry
    return p if p.is_file() else sorted(p.rglob('*.anim'))[0]


def write_glb(path: Path, clip: m.Clip):
    """Minimal skinned glTF: the engine skeleton in a T-pose, Y-up, 30 fps keys."""
    to_gltf = np.array([[1., 0, 0], [0, 0, 1], [0, -1, 0]])
    joints = m.BVH_JOINTS
    rest_offsets = []
    for name, bone, parent, extra in joints:
        offset = m.OFFSETS[bone] if bone is not None else extra
        if name == 'Hips':
            offset = np.array([0, 0, m.PELVIS_HEIGHT])
        if name in ('LeftForeArm', 'RightForeArm', 'LeftHand', 'RightHand'):
            length = np.linalg.norm(offset)
            offset = np.array([length if name.startswith('Left') else -length, 0, 0])
        rest_offsets.append(offset)
    fix = []
    for k, (name, bone, parent, extra) in enumerate(joints):
        child = next((c for c, j in enumerate(joints) if j[2] == k), None)
        if child is None or name not in ('LeftArm', 'RightArm', 'LeftForeArm', 'RightForeArm'):
            fix.append(np.eye(3))
        else:
            engine_child = m.OFFSETS[joints[child][1]] if joints[child][1] is not None \
                else joints[child][3]
            fix.append(m.between(rest_offsets[child], engine_child))
    frames = list(range(0, clip.frames, 3))
    times = np.array([f * m.FRAME_MS / 1000 for f in frames], np.float32)
    rotations = {k: [] for k in range(len(joints))}
    translations = []
    for f in frames:
        _, world = clip.world(f)
        jw = []
        for k, (name, bone, parent, extra) in enumerate(joints):
            jw.append(jw[parent] if bone is None else world[bone] @ fix[k])
            local = jw[k] if parent < 0 else jw[parent].T @ jw[k]
            rotations[k].append(m.matrix_to_quat(to_gltf @ local @ to_gltf.T))
        translations.append(to_gltf @ (clip.root[f] + [0, 0, m.PELVIS_HEIGHT]))
    blob = bytearray()
    views, accessors = [], []

    def add(array, kind):
        array = np.asarray(array, np.float32)
        views.append({'buffer': 0, 'byteOffset': len(blob), 'byteLength': array.nbytes})
        blob.extend(array.tobytes())
        accessors.append({'bufferView': len(views) - 1, 'componentType': 5126,
                          'count': len(array), 'type': kind})
        return len(accessors) - 1
    t_index = add(times, 'SCALAR')
    nodes, channels, samplers = [], [], []
    for k, (name, bone, parent, extra) in enumerate(joints):
        node = {'name': 'mixamorig:' + name, 'translation': list(map(float, to_gltf @
                                                                     rest_offsets[k]))}
        node['children'] = [c for c, j in enumerate(joints) if j[2] == k]
        if not node['children']:
            del node['children']
        nodes.append(node)
        samplers.append({'input': t_index, 'output': add(rotations[k], 'VEC4')})
        channels.append({'sampler': len(samplers) - 1, 'target': {'node': k, 'path': 'rotation'}})
    samplers.append({'input': t_index, 'output': add(translations, 'VEC3')})
    channels.append({'sampler': len(samplers) - 1, 'target': {'node': 0, 'path': 'translation'}})
    gltf = {'asset': {'version': '2.0'}, 'nodes': nodes, 'scenes': [{'nodes': [0]}],
            'animations': [{'name': 'test', 'channels': channels, 'samplers': samplers}],
            'buffers': [{'byteLength': len(blob)}], 'bufferViews': views,
            'accessors': accessors}
    text = json.dumps(gltf).encode()
    text += b' ' * (-len(text) % 4)
    blob += b'\0' * (-len(blob) % 4)
    body = struct.pack('<II', len(text), 0x4E4F534A) + text + struct.pack('<II', len(blob),
                                                                         0x004E4942) + blob
    path.write_bytes(struct.pack('<III', 0x46546C67, 2, 12 + len(body)) + body)
    return frames


def main(base: Path, out_dir: Path | None = None):
    if out_dir:
        out_dir.mkdir(parents=True, exist_ok=True)
    failures = 0
    tmp = Path(tempfile.mkdtemp())
    for entry in CLIPS:
        path = pick(base, entry)
        original = m.read_anim(path)
        for variant in ('tpose_cm_yaw', 'mirrored', 'other_actor'):
            bvh = tmp / f'{path.stem}_{variant}.bvh'
            m.export_bvh(original, bvh, tpose=True, unit=100., yaw_deg=37.,
                         mirror=variant == 'mirrored',
                         leg_scale=1.12 if variant == 'other_actor' else 1.,
                         arm_scale=.93 if variant == 'other_actor' else 1.)
            imported, report = m.retarget(m.load_bvh(bvh), step=1, keep_heading=True)
            worst, root_xy, root_z = compare(original, imported, entry)
            ok = worst < .5 and root_xy < .01 and root_z < .03 and \
                report['mirrored_source'] == (variant == 'mirrored')
            failures += not ok
            print(f'{"PASS" if ok else "FAIL"} bvh {variant:12} {path.relative_to(base)}: '
                  f'{original.frames} frames, worst bone {worst:.3f} deg, root xy '
                  f'{root_xy * 100:.2f} cm, root z {root_z * 100:.2f} cm')
        if out_dir and variant == 'other_actor':
            # For the engine-side check (UFGMocapAnimLoadTest): the clip as the importer's
            # CLI writes it (keys every 20 ms) and the values the engine must read back.
            fixture, _ = m.retarget(m.load_bvh(bvh), step=2)  # CLI default heading
            fixture.variables = dict(original.variables)
            if original.touch:
                m.add_touch(fixture, original.touch[0])
            anim = out_dir / f'{path.stem}.anim'
            fixture.write(anim)
            imported_for_check = imported
            imported = fixture
            lines = [f'frames {imported.frames}', f'type {original.variables.get("type")}']
            if imported.touch:
                lines.append('touch {} {:.6f} {:.6f} {:.6f}'.format(*imported.touch))
            for f in imported.key_frames():
                r = imported.root[f]
                lines.append(f'pos {f} {r[0]:.6f} {r[1]:.6f} {r[2]:.6f}')
                for b, name in enumerate(m.NAMES):
                    q = m.matrix_to_quat(imported.local[f][b])
                    lines.append(f'rot {name} {f} {q[0]:.6f} {q[1]:.6f} {q[2]:.6f} {q[3]:.6f}')
            anim.with_suffix('.expect').write_text('\n'.join(lines) + '\n')
            imported = imported_for_check
        # .anim written by the importer parses back to the same pose.
        out = tmp / f'{path.stem}.anim'
        imported.variables = dict(original.variables)
        imported.touch = original.touch
        imported.write(out)
        again = m.read_anim(out)
        worst, root_xy, root_z = compare(imported, again, entry)
        ok = worst < .05 and root_xy < 1e-4 and again.variables.get('type') == \
            original.variables.get('type') and (again.touch is None) == (original.touch is None)
        failures += not ok
        print(f'{"PASS" if ok else "FAIL"} anim write/read {path.name}: {worst:.4f} deg')
    # glTF/GLB (Mixamo-like names, 30 fps keys) - compared on the key frames.
    original = m.read_anim(pick(base, 'shot/idle'))
    glb = tmp / 'shot.glb'
    keys = write_glb(glb, original)
    imported, report = m.retarget(m.load_gltf(glb), step=1, keep_heading=True)
    worst = max(angle_deg(original.local[f][b], imported.local[f][b]) for f in keys
                if f < imported.frames for b in range(13))
    ok = worst < .5
    failures += not ok
    print(f'{"PASS" if ok else "FAIL"} glb shot: worst bone on keys {worst:.3f} deg')
    # Stacked joints (CMU: Neck sits exactly on Spine1): the trunk must still point up.
    stacked = tmp / 'stacked.bvh'
    m.export_bvh(original, stacked, tpose=True)
    clip, _ = m.retarget(m.load_bvh(stacked), step=1, keep_heading=True,
                         bone_map={'chest': 'Neck', 'neck': 'Neck'})
    pos, _ = clip.world(0)
    trunk = m.norm(pos[2] - pos[1])
    ok = trunk[2] > .9
    failures += not ok
    print(f'{"PASS" if ok else "FAIL"} stacked joints: trunk direction {trunk.round(3)}')
    # Touch helper puts the ball in front of the kicking foot on the turf.
    frame = original.frames // 2
    touch = m.add_touch(original, frame)
    ok = abs(touch[3] - .11) < 1e-6 and touch[0] == frame
    failures += not ok
    print(f'{"PASS" if ok else "FAIL"} touch {touch}')
    print('failures:', failures)
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main(Path(sys.argv[1]), Path(sys.argv[2]) if len(sys.argv) > 2 else None))
