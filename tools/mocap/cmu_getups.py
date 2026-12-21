#!/usr/bin/env python3
"""Cuts CMU get-ups (139/140/111) into the engine's stand-up clips.

The engine plays a stand-up clip after a fall that ended lying on the front or on the back
(incoming_special_state lay_front / lay_back, folder movement_special/idle/special). Its own
two clips take 0.75 s; the CMU actors take 1.5-2.3 s from the moment the pelvis starts to rise.
The cut keeps that active part (from the last frame lying flat, minus 100 ms, to 250 ms standing),
played up to 1.5x faster so a player is down 1.0-1.5 s, which is closer to real players than 0.75 s.

The lying pose must continue the fall, so the clip is turned about the vertical axis until
its head points where the engine's own stand-up clip has it, both measured after the engine's
ConvertToStartFacingForwardIfIdle (Animation::Load turns standing-start clips by their
GetIncomingBodyAngle). Orientation (front/back) is measured, not taken from the CMU text.
UFG_MODIFIED_NOTICE: UFG Football 2027 animation tooling, 2026-12-05.
"""
import argparse
import json
import math
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufg_mocap as m  # noqa: E402

CLIPS = ['140_01', '140_02', '139_16', '139_17', '140_08', '140_09', '140_03', '140_04', '111_07']
MAX_SPEEDUP, TARGET_S = 1.5, 1.1
MAX_SECONDS = 1.9  # longer get-ups keep a fouled player down too long
LICENSE = ('CMU Graphics Lab Motion Capture Database: free for research and commercial use '
           '(tools/mocap/CMU_NOTICE.md)')
ENGINE = {'lay_front': '000_stand_up_from_front.anim', 'lay_back': '000_stand_up_from_back.anim'}


def engine_convert(clip):
    """What Animation::Load does to a clip starting below 1.8 m/s: turn it by -heading."""
    yaw = m.engine_heading(m.matrix_to_quat(clip.local[0][0]))
    turn(clip, -yaw)


def turn(clip, angle):
    fix = m.axis_angle([0, 0, 1], angle)
    for f in range(clip.frames):
        clip.local[f][0] = fix @ clip.local[f][0]
        clip.root[f] = fix @ clip.root[f]


def copy(clip):
    return m.Clip(np.array(clip.root, float), [list(x) for x in clip.local], clip.step,
                  dict(clip.variables), clip.touch)


def head_direction(clip):
    p, _ = clip.world(0)
    d = (p[2] - p[0])[:2]
    return d / max(np.linalg.norm(d), 1e-9)


def retime(clip, factor):
    """Play `factor` times faster (rotations slerped, root linear), 10 ms frames."""
    frames = int(math.floor((clip.frames - 1) / factor)) + 1
    root, local = [], []
    for f in range(frames):
        x = f * factor
        i = min(int(x), clip.frames - 2)
        t = x - i
        root.append(clip.root[i] * (1 - t) + clip.root[i + 1] * t)
        local.append([m._slerp_matrix(clip.local[i][b], clip.local[i + 1][b], t) for b in range(13)])
    return m.Clip(np.array(root), local, clip.step, dict(clip.variables), None)


def cut(source: Path, anim_root: Path, out_dir: Path, record=True):
    motion = m.load_bvh(source)
    full, _ = m.retarget(motion, 1 / motion.fps, None, 1, True, None, True, 0)
    pelvis = np.array([full.world(f)[0][0][2] for f in range(full.frames)])
    lying = np.where(pelvis < .25)[0]
    mid = (lying[0] + lying[-1]) // 2
    facing = (full.world(mid)[1][1] @ np.array([0, -1., 0]))[2]
    state = 'lay_front' if facing < -.6 else 'lay_back' if facing > .6 else None
    if state is None:
        return {'clip': source.stem, 'skipped': f'lying on the side (chest facing z {facing:.2f})'}
    # Lying flat = the pelvis axis (pelvis -> spine) close to horizontal; sitting up also has a
    # low pelvis, but the fall the engine ends with is flat on the turf.
    up = np.array([(full.world(f)[1][0] @ np.array([0, 0, 1.]))[2] for f in range(full.frames)])
    flat = np.where((pelvis < .25) & (np.abs(up) < .5))[0]
    lift = int(flat[-1])
    standing = np.where((np.arange(full.frames) > lift) & (pelvis > .85))[0]
    start, end = max(0, lift - 10), min(full.frames - 1, int(standing[0]) + 25)
    t0 = 1 / motion.fps
    clip, report = m.retarget(motion, t0 + start * .01, t0 + end * .01, 2, True, None, True, 0)
    natural = (int(standing[0]) - lift) / 100
    factor = min(MAX_SPEEDUP, max(1., natural / TARGET_S))
    clip = retime(clip, factor)
    clip.root -= clip.root[0] * np.array([1, 1, 0])
    # Align the head with the engine's own stand-up clip, both after the engine's turn on load.
    reference = m.read_anim(anim_root / 'movement_special/idle/special' / ENGINE[state])
    engine_convert(reference)
    want = head_direction(reference)

    def error(angle):
        trial = copy(clip)
        turn(trial, math.radians(angle))
        engine_convert(trial)
        return math.degrees(math.acos(float(np.clip(head_direction(trial) @ want, -1, 1))))
    best = min(np.arange(0, 360, 2.), key=error)
    best = min(np.arange(best - 2, best + 2, .25), key=error)
    head_error = error(best)
    turn(clip, math.radians(best))
    clip.step = 2
    clip.variables.update({'type': 'movement', 'incoming_special_state': state, 'ufg_mocap': '1'})
    # How far the first pose is from the engine's (the crossfade from the fall has to hide it).
    ours = copy(clip)
    engine_convert(ours)
    pose_gap = np.mean([math.degrees(2 * math.acos(min(1., abs(float(np.dot(
        m.matrix_to_quat(ours.local[0][b]), m.matrix_to_quat(reference.local[0][b]))))))) for b in range(13)])
    out = out_dir / f'ufg_cmu_{source.stem}_standup.anim'
    seconds = (clip.frames - 1) / 100
    if seconds > MAX_SECONDS or head_error > 5:
        return {'clip': out.name, 'skipped': f'{seconds:.2f} s, head off by {head_error:.0f} deg'}
    clip.write(out)
    if record:
        m.record_provenance(argparse.Namespace(
            source=source, output=out, clip=None, start=round(t0 + start * .01, 3),
            end=round(t0 + end * .01, 3),
            source_url=f'http://mocap.cs.cmu.edu ({source.stem}, BVH by B. Hahne, '
                       'github.com/una-dinosauria/cmu-mocap)', license=LICENSE), report)
    p, _ = clip.world(0)
    return {'clip': out.name, 'state': state, 'natural_s': round(natural, 2), 'speedup': round(factor, 2),
            'frames': clip.frames, 'seconds': round((clip.frames - 1) / 100, 2),
            'head_error_deg': round(head_error, 1), 'start_pelvis_z': round(float(p[0][2]), 2),
            'mean_bone_gap_to_engine_start_deg': round(float(pose_gap), 1)}


def main():
    root = Path(__file__).resolve().parents[2]
    anims = root / 'project/app/src/main/assets/media/animations'
    p = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    p.add_argument('--sources', type=Path, default=root / 'project/mocap_sources/cmu')
    p.add_argument('--out', type=Path, default=anims / 'movement_special/idle/special')
    p.add_argument('--no-provenance', action='store_true')
    a = p.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    for clip_id in CLIPS:
        print(json.dumps(cut(a.sources / f'{clip_id}.bvh', anims, a.out, not a.no_provenance)))


if __name__ == '__main__':
    main()
