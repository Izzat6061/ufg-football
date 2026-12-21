#!/usr/bin/env python3
"""Cuts the six CMU soccer kicks (subjects 10 and 11) into engine shot clips.

Each source clip holds one right-foot instep kick after a short run-up (1.7-2.7 m/s). The kick
is found at the peak speed of the right ankle; the clip keeps 300 ms before that touch (last
stride, plant, backswing) and 400 ms after it (follow-through), like the game's own shot
clips. The root keeps the actor's pelvis path exactly (smoothing it moved the planted foot), the
ball leaves along the swing of the boot, and the engine creates the left-foot mirror itself.

Writes project/app/src/main/assets/media/animations/shot/<class>/ufg_cmu_<id>.anim, records
every clip in docs/animation_sources.csv. Run tools/mocap/fetch_cmu.sh first.
UFG_MODIFIED_NOTICE: UFG Football 2027 animation tooling, 2026-12-05.
"""
import argparse
import hashlib
import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufg_mocap as m  # noqa: E402

KICKS = ['10_01', '10_02', '10_03', '10_05', '10_06', '11_01']
AFTER = .40  # seconds after the touch
# The cut starts 300 ms before the touch. The engine classes a clip by the root speed between
# its first two keys (Animation::GetIncomingVelocity); with the actor's unsmoothed pelvis that is
# 1.8-2.9 m/s for most kicks (a shot while dribbling), below 1.8 m/s a shot from standing. The
# clip goes to the folder of the class the engine reads, so folder and behaviour agree.
BEFORE = .30
FOLDER = {0.: 'idle', 3.5: 'dribble'}
ROOT_SMOOTH = 13          # frames (10 ms) of the root moving average
SMOOTH_ROOT = False


def find_touch(motion):
    """Source time (s) of the strike: peak speed of the right ankle."""
    clip, _ = m.retarget(motion, 1 / motion.fps, None, 1, True, None, True, 0)
    ankle = np.array([clip.world(f)[0][12] for f in range(clip.frames)])
    speed = np.linalg.norm(np.diff(ankle, axis=0), axis=1) / .01
    frame = int(np.argmax(speed))
    return 1 / motion.fps + frame * .01, float(speed[frame])


def smooth_root(clip, window):
    xy = np.array(clip.root)[:, :2]
    padded = np.pad(xy, ((window // 2, window // 2), (0, 0)), mode='edge')
    kernel = np.ones(window) / window
    smoothed = np.stack([np.convolve(padded[:, k], kernel, mode='valid') for k in range(2)], 1)
    for f in range(clip.frames):
        clip.root[f][:2] = smoothed[f] - smoothed[0]


def incoming_velocity(clip):
    """Same measure as Animation::GetIncomingVelocity (first two keys), and its class."""
    keys = clip.key_frames()
    v = np.linalg.norm(clip.root[keys[1]][:2] - clip.root[keys[0]][:2]) / (keys[1] - keys[0]) * 100
    return v, 0. if v < 1.8 else 3.5 if v < 4.2 else 5. if v < 6 else 7.


def cut(source: Path, out_dir: Path, record=True):
    motion = m.load_bvh(source)
    touch_s, peak = find_touch(motion)
    clip, report = m.retarget(motion, touch_s - BEFORE, touch_s + AFTER, 2, False, None, True, 0)
    if SMOOTH_ROOT:  # off: smoothing the pelvis path drags the support foot over the turf
        smooth_root(clip, ROOT_SMOOTH)
    touch = int(round(BEFORE * 100))
    m.add_touch(clip, touch, 'right')
    # Ball direction: horizontal swing of the boot at the touch, in the clip's space.
    a = clip.world(touch - 1)[0][12]
    b = clip.world(min(touch + 1, clip.frames - 1))[0][12]
    swing = (b - a)[:2]
    direction = swing / max(np.linalg.norm(swing), 1e-6)
    clip.variables.update({
        'type': 'shot',
        'balldirection': f'{direction[0]:.6f},{direction[1]:.6f},0.000000',
        'steps': '2',
        'ufg_mocap': '1',
    })
    clip.variables.pop('touchfoot', None)  # the engine derives the foot; keep the format lean
    v, cls = incoming_velocity(clip)
    if cls not in FOLDER:
        return {'clip': source.stem, 'skipped': f'incoming {v:.2f} m/s, class {cls}'}
    variant = FOLDER[cls]
    out = out_dir / variant / f'ufg_cmu_{source.stem}.anim'
    out.parent.mkdir(parents=True, exist_ok=True)
    clip.write(out)
    q = m.quality(clip)
    info = {'clip': f'{variant}/{out.name}', 'source_touch_s': round(touch_s, 3), 'boot_speed_mps': round(peak, 1),
            'frames': clip.frames, 'touch_frame': touch, 'ball_direction': direction.round(3).tolist(),
            'incoming_mps': round(v, 2), 'engine_velocity_class': cls,
            'turf_penetration_cm': round(q['turf_penetration_m'] * 100, 1)}
    if record:
        args = argparse.Namespace(source=source, output=out, clip=None, start=round(touch_s - BEFORE, 3),
                                  end=round(touch_s + AFTER, 3),
                                  source_url=f'http://mocap.cs.cmu.edu ({source.stem}, BVH by B. Hahne, '
                                             'github.com/una-dinosauria/cmu-mocap)',
                                  license='CMU Graphics Lab Motion Capture Database: free for research '
                                          'and commercial use (tools/mocap/CMU_NOTICE.md)')
        m.record_provenance(args, report)
    return info


def main():
    root = Path(__file__).resolve().parents[2]
    p = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    p.add_argument('--sources', type=Path, default=root / 'project/mocap_sources/cmu')
    p.add_argument('--out', type=Path,
                   default=root / 'project/app/src/main/assets/media/animations/shot')
    p.add_argument('--no-provenance', action='store_true')
    a = p.parse_args()
    for kick in KICKS:
        print(json.dumps(cut(a.sources / f'{kick}.bvh', a.out, not a.no_provenance)))


if __name__ == '__main__':
    main()
