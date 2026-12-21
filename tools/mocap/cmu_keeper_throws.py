#!/usr/bin/env python3
"""Cuts one-handed overarm throws (CMU 33_01) into the goalkeeper's long throw.

The keeper holds the ball at the right hand (retain state right_elbow, see humanoid.cpp). The
engine's own throws from the hands are two-handed over the head (pass/highpass .../*_throw.anim).
A real keeper distributes over longer distances with one arm - the overarm "javelin" throw.
CMU 33_01 ("football - throw, catch") is an actor throwing a ball with one hand: he holds it with
both hands at the chest (the same pose as the engine's hold-ball clips), winds up behind the head
and releases it at head height. Each cut keeps the hold, the wind-up, the release and the
follow-through; the touch (ball release) is the frame where the right hand moves fastest while
still rising, the ball sits in that hand, and balldirection is the hand's horizontal velocity.

Output: animations/pass/idle/special/ufg_cmu_gk_throw_<n>.anim (type shortpass - the engine
queries long passes with the short-pass clips) and animations/highpass/idle/special/
ufg_cmu_gk_throw_<n>.anim (type highpass), both incoming_retain_state right_elbow (only selected
while the keeper holds the ball) and specialvar1 1: humanoid.cpp asks for specialvar1 1 for long
throws (ufg::KeeperThrowOneHanded, keeperthrow.hpp) and 0 - the engine's two-handed throw - for
short ones. The engine mirrors every clip, so the keeper also throws left-handed.
UFG_MODIFIED_NOTICE: UFG Football 2027 animation tooling, 2026-12-10.
"""
import argparse
import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufg_mocap as m  # noqa: E402

# (clip, start s, end s): hold at the chest -> release -> follow-through.
# A third throw (15.95-16.95 s) peaks at 2800 deg/s in one joint - left out.
CUTS = [('33_01', 4.05, 5.10), ('33_01', 9.85, 10.75)]
LICENSE = ('CMU Graphics Lab Motion Capture Database: free for research and commercial use '
           '(tools/mocap/CMU_NOTICE.md)')


def hand(clip, f, side=6):
    p, w = clip.world(f)
    return p[side] + w[side] @ m.HAND


def release_frame(clip):
    """Fastest frame of the right hand while it is still above the shoulders and rising."""
    best, best_speed = None, 0.
    for f in range(1, clip.frames - 1):
        v = (hand(clip, f + 1) - hand(clip, f - 1)) / (2 * m.FRAME_MS / 1000)
        h = hand(clip, f)
        if h[2] > 1.55 and v[2] > -0.5 and np.linalg.norm(v) > best_speed:
            best, best_speed = f, float(np.linalg.norm(v))
    return best, best_speed


def cut(source, clip_id, start, end, out, kind, index, provenance):
    motion = m.load_any(source)
    clip, report = m.retarget(motion, start, end, 2, False, None, True, 0)
    frame, speed = release_frame(clip)
    if frame is None:
        raise SystemExit(f'{clip_id} {start}-{end}: no overarm release found')
    v = (hand(clip, frame + 1) - hand(clip, frame - 1)) / (2 * m.FRAME_MS / 1000)
    direction = m.norm(np.array([v[0], v[1], 0.]))
    ball = hand(clip, frame) + direction * .08
    clip.touch = (frame, float(ball[0]), float(ball[1]), float(ball[2]))
    clip.variables.update({
        'type': kind,
        'incoming_retain_state': 'right_elbow',
        'balldirection': f'{direction[0]:.6f}, {direction[1]:.6f}, 0.000000',
        'outgoingballdirection_maxdeviation': '0.5',
        'touch_maxpowerfactor': '0.8' if kind == 'shortpass' else '0.9',
        'touch_difficultyfactor': '0.0',
        'specialvar1': '1',
        'ufg_mocap': '1',
    })
    path = out / f'ufg_cmu_gk_throw_{index}.anim'
    clip.write(path)
    result = {'anim': str(path), 'source': clip_id, 'start': start, 'end': end,
              'release_s': frame * m.FRAME_MS / 1000, 'hand_speed_mps': round(speed, 2),
              'release_height_m': round(float(ball[2]), 2),
              'balldirection': [round(float(x), 3) for x in direction[:2]],
              'quality': m.quality(clip)}
    if provenance:
        args = argparse.Namespace(source=str(source), output=str(path),
                                  source_url=f'http://mocap.cs.cmu.edu ({clip_id})',
                                  license=LICENSE, clip=None, start=start, end=end)
        m.record_provenance(args, report)
    return result


def main():
    root = Path(__file__).resolve().parents[2]
    anims = root / 'project/app/src/main/assets/media/animations'
    p = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    p.add_argument('--sources', type=Path, default=root / 'project/mocap_sources/cmu')
    p.add_argument('--anims', type=Path, default=anims)
    p.add_argument('--no-provenance', action='store_true')
    a = p.parse_args()
    for kind, folder in (('shortpass', 'pass'), ('highpass', 'highpass')):
        out = a.anims / folder / 'idle/special'
        out.mkdir(parents=True, exist_ok=True)
        for i, (clip_id, start, end) in enumerate(CUTS):
            print(json.dumps(cut(a.sources / f'{clip_id}.bvh', clip_id, start, end, out, kind, i,
                                 not a.no_provenance), default=float))


if __name__ == '__main__':
    main()
