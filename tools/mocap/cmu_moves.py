#!/usr/bin/env python3
"""Cuts CMU running clips into engine movement clips: quick stops and turns at jogging pace.

NOT SHIPPED (2027.15): in desktop matches the planted foot slid 11.8 cm/s during these clips
against 6.3-7.0 cm/s for the engine's own movement clips (UFG_FOOT_METRICS=1, three matches),
with or without root smoothing and after retiming to the class speed. The engine moves the root
by its own physics (constant class speeds, its deceleration and turn rates); mocap stops and
turns follow the actor, so the feet do not match the ground motion. Needs root-motion matching
(or physics driven by the clip) before these clips can go in.

The CMU actors run at 2-4 m/s (a small capture volume), the engine's "dribble" velocity class
(1.8-4.2 m/s, Animation::GetIncomingVelocity), so the clips go to movement/dribble/:
  * stop: jog -> standing (class 3.5 -> 0), the first stop of the source clip;
  * turn: a 45-90 degree change of direction at jogging pace (3.5 -> 3.5).

Engine conventions taken from the shipped clips: every original clip starts with the LEFT
foot planted and the right foot swinging ("current foot" = right, the engine mirrors the
other side itself); "steps" is 1 when the clip ends on the right foot, 2 on the left. A cut
therefore starts on a left-foot stance frame, or the clip is mirrored when the source has
none near the wanted start. The root is low-pass filtered (pelvis sway per stride).

Writes project/app/src/main/assets/media/animations/movement/dribble/ufg_cmu_<id>_<kind>.anim
and records each clip in docs/animation_sources.csv. Run tools/mocap/fetch_cmu.sh first.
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
from cmu_kicks import incoming_velocity, smooth_root  # noqa: E402
from cmu_getups import retime  # noqa: E402

CLIPS = [('127_05', 'stop'), ('127_17', 'stop'), ('127_19', 'stop'), ('127_20', 'stop'),
         ('16_08', 'stop'), ('16_57', 'stop'),
         ('16_51', 'turn'), ('16_52', 'turn'), ('16_53', 'turn'), ('16_54', 'turn'),
         ('127_09', 'turn'), ('127_11', 'turn')]
ROOT_SMOOTH = 15   # for finding the stop/turn window only
SMOOTH_ROOT = False
LICENSE = ('CMU Graphics Lab Motion Capture Database: free for research and commercial use '
           '(tools/mocap/CMU_NOTICE.md)')


def velocity_class(v):
    return 0. if v < 1.8 else 3.5 if v < 4.2 else 5. if v < 6 else 7.


def outgoing_velocity(clip):
    keys = clip.key_frames()
    return np.linalg.norm(clip.root[keys[-1]][:2] - clip.root[keys[-2]][:2]) / (
        keys[-1] - keys[-2]) * 100


def track(motion):
    """Smoothed root speed (m/s) and heading (deg, unwrapped) per 10 ms of the source."""
    clip, _ = m.retarget(motion, 1 / motion.fps, None, 1, True, None, True, 0)
    xy = np.array(clip.root)[:, :2]
    kernel = np.ones(ROOT_SMOOTH) / ROOT_SMOOTH
    pad = ROOT_SMOOTH // 2
    xy = np.stack([np.convolve(np.pad(xy[:, k], pad, mode='edge'), kernel, 'valid') for k in range(2)], 1)
    v = np.diff(xy, axis=0) / .01
    speed = np.linalg.norm(v, axis=1)
    heading = np.degrees(np.unwrap(np.arctan2(v[:, 0], -v[:, 1])))
    return clip, speed, heading


def window(kind, speed, heading):
    """Start and end (in 10 ms frames of the source track) of the stop or the turn. Both ends
    of a cut must be at jogging pace (the engine reads the velocity class there)."""
    frames = np.arange(len(speed))
    first = int(np.where(speed > 2.0)[0][0])
    if kind == 'stop':
        stop = int(np.where((frames > first + 20) & (speed < .6))[0][0])
        fast = np.where((frames < stop) & (speed >= 2.3))[0]
        if not len(fast):
            fast = np.where((frames < stop) & (speed >= 2.0))[0]
        return max(int(fast[-1]) - 3, stop - 70), min(stop + 15, len(speed) - 1)
    # turn: from the steady heading of the run-up to the steady heading at the end
    steady = heading[first + 5:first + 20].mean()
    start = int(np.where((frames > first + 5) & (np.abs(heading - steady) > 8))[0][0])
    final = heading[np.where(speed > 1.8)[0][-1]]
    end = int(np.where((frames > start) & (np.abs(heading - final) < 6))[0][0])
    lead = np.where((frames <= start) & (speed >= 2.2))[0]
    begin = max(int(lead[0]) if len(lead) else start - 10, start - 15)
    return begin, min(end + 10, begin + 100, len(heading) - 1)


def normalize_heading(clip):
    """Turn the clip so frame 0 faces -y, with the engine's own heading measure."""
    for _ in range(3):
        yaw = m.engine_heading(m.matrix_to_quat(clip.local[0][0]))
        fix = m.axis_angle([0, 0, 1], -yaw)
        for f in range(clip.frames):
            clip.local[f][0] = fix @ clip.local[f][0]
            clip.root[f] = fix @ clip.root[f]


def mirror(clip):
    """The engine's Animation::Mirror: swap sides, negate x of the root, y and z of rotations."""
    swap = {i: m.NAMES.index(n.replace('left', 'right') if n.startswith('left') else n.replace('right', 'left'))
            for i, n in enumerate(m.NAMES)}
    flip = np.diag([-1., 1, 1])
    for f in range(clip.frames):
        clip.root[f] = clip.root[f] * np.array([-1, 1, 1])
        local = [None] * 13
        for b in range(13):
            local[swap[b]] = flip @ clip.local[f][b] @ flip
        clip.local[f] = local


def planted(clip, frame):
    p, _ = clip.world(frame)
    return 'left' if p[11][2] < p[12][2] else 'right', abs(p[11][2] - p[12][2])


def cut(source: Path, kind: str, out_dir: Path, record=True):
    motion = m.load_bvh(source)
    _, speed, heading = track(motion)
    a, b = window(kind, speed, heading)
    t0 = 1 / motion.fps
    # Start on a left-foot stance (right foot swinging), searching 150 ms back to 100 ms on.
    best, best_lift, mirrored = None, 0., False
    for f in range(max(0, a - 15), a + 11):
        clip, _ = m.retarget(motion, t0 + f * .01, t0 + (f + 2) * .01, 1, True, None, True, 0)
        foot, lift = planted(clip, 0)
        if foot == 'left' and lift > best_lift:
            best, best_lift = f, lift
    if best is None or best_lift < .04:
        mirrored = True  # the source runs right-foot-first here: mirror the whole clip
        for f in range(max(0, a - 15), a + 11):
            clip, _ = m.retarget(motion, t0 + f * .01, t0 + (f + 2) * .01, 1, True, None, True, 0)
            foot, lift = planted(clip, 0)
            if foot == 'right' and lift > best_lift:
                best, best_lift = f, lift
    start_s, end_s = t0 + best * .01, t0 + b * .01
    # Smooth the root on a wider cut and trim afterwards: at the edges of the cut itself a
    # moving average halves the speed (the engine reads the velocity class right there).
    margin = ROOT_SMOOTH // 2 + 1
    wide, report = m.retarget(motion, start_s - margin * .01, end_s + margin * .01, 2, True, None,
                              True, 0)
    # The root keeps the pelvis path exactly: smoothing it (2027.15 first try) carried the
    # planted foot along with the removed sway - 12.2 vs 6.7 cm/s of foot slide in matches.
    if SMOOTH_ROOT:
        smooth_root(wide, ROOT_SMOOTH)
    clip = m.Clip(np.array(wide.root[margin:-margin]), wide.local[margin:-margin], 2)
    clip.root -= clip.root[0] * np.array([1, 1, 0])
    normalize_heading(clip)
    if mirrored:
        mirror(clip)
    # The engine moves a "dribble" class player at 3.5 m/s; the CMU actors jog at 2.2-3.2 m/s,
    # so with their own timing the root outruns the steps and planted feet slide (+20 % slide in
    # the desktop A/B). Play the clip faster, up to 1.5x, so its entry speed is ~3.4 m/s.
    factor = float(np.clip(3.4 / max(incoming_velocity(clip)[0], .1), 1., 1.5))
    if factor > 1.01:
        clip = retime(clip, factor)
    end_foot, _ = planted(clip, clip.frames - 1)
    clip.variables.update({'type': 'movement', 'steps': '2' if end_foot == 'left' else '1',
                           'ufg_mocap': '1'})
    v_in, v_out = incoming_velocity(clip)[0], outgoing_velocity(clip)
    want_out = 0. if kind == 'stop' else 3.5
    ok = velocity_class(v_in) == 3.5 and velocity_class(v_out) == want_out
    d = clip.root[-1][:2] - clip.root[-10][:2]
    turn = math.degrees(math.atan2(d[0], -d[1])) if kind == 'turn' else 0.
    out = out_dir / f'ufg_cmu_{source.stem}_{kind}.anim'
    info = {'clip': out.name, 'source_s': [round(start_s, 2), round(end_s, 2)], 'frames': clip.frames,
            'in_mps': round(v_in, 2), 'out_mps': round(v_out, 2), 'turn_deg': round(turn),
            'mirrored': mirrored, 'steps': clip.variables['steps'], 'speedup': round(factor, 2)}
    if not ok:
        info['skipped'] = 'velocity class does not match'
        return info
    # Arms above the shoulders (the actor waving or balancing) do not belong in a footballer's
    # run; the game's own running clips keep the hands at least 14 cm below the shoulders.
    hands = max((p[el] + w[el] @ m.HAND)[2] - p[sh][2] for f in range(clip.frames)
                for p, w in [clip.world(f)] for sh, el in ((3, 5), (4, 6)))
    if hands > 0:
        info['skipped'] = f'hand {hands:.2f} m above the shoulder'
        return info
    q = m.quality(clip)
    info['turf_penetration_cm'] = round(q['turf_penetration_m'] * 100, 1)
    clip.write(out)
    if record:
        m.record_provenance(argparse.Namespace(
            source=source, output=out, clip=None, start=round(start_s, 3), end=round(end_s, 3),
            source_url=f'http://mocap.cs.cmu.edu ({source.stem}, BVH by B. Hahne, '
                       'github.com/una-dinosauria/cmu-mocap)', license=LICENSE), report)
    return info


def main():
    root = Path(__file__).resolve().parents[2]
    p = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    p.add_argument('--sources', type=Path, default=root / 'project/mocap_sources/cmu')
    p.add_argument('--out', type=Path,
                   default=root / 'project/app/src/main/assets/media/animations/movement/dribble')
    p.add_argument('--no-provenance', action='store_true')
    a = p.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    for clip_id, kind in CLIPS:
        print(json.dumps(cut(a.sources / f'{clip_id}.bvh', kind, a.out, not a.no_provenance)))


if __name__ == '__main__':
    main()
