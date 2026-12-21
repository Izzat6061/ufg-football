#!/usr/bin/env python3
"""Cuts a looping walk cycle from CMU 09_12 for the trailer's walk-out.

The trailer's two columns used to "walk" with a jog clip blended half-way to the standing pose
(code, not motion capture: half the leg swing at a jogging cadence - players moved like
puppets). This tool takes one real gait cycle - left heel strike to the next left heel strike -
from CMU 09_12 ("navigate - walk forward, backward, sideways", the first 3 s walk forward):

* the path's slow turn (about 15 degrees per cycle) is removed from the root's yaw and from its
  translation, so the loop walks straight;
* the forward progress is removed (the engine moves the player along the walk-out rail), the
  side sway and the vertical bob of the pelvis stay;
* the last 12 frames are blended into the first pose, so the loop has no seam.

Output: media/trailer/ufg_cmu_walk_cycle.anim (outside media/animations, so the match never
selects it) with the variable walk_speed (m/s): onthepitch/mobiletrailer.hpp WalkSpeed must
match it, or the boots slide (tests/UFGMocapAnimLoadTest checks it).
UFG_MODIFIED_NOTICE: UFG Football 2027 animation tooling, 2026-12-12.
"""
import argparse
import json
import math
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufg_mocap as m  # noqa: E402

CLIP = '09_12'
WINDOW = (0.0, 3.4)  # forward walking part of the take
LICENSE = ('CMU Graphics Lab Motion Capture Database: free for research and commercial use '
           '(tools/mocap/CMU_NOTICE.md)')
SEAM = 12


def heading(rotation):
    f = rotation @ np.array([0, -1., 0])
    return math.atan2(f[1], f[0])


def left_strikes(clip):
    z = np.array([clip.world(f)[0][11][2] for f in range(clip.frames)])
    return [f for f in range(3, len(z) - 3)
            if z[f] <= z[f - 3:f + 4].min() and z[max(0, f - 30):f].max() > z[f] + .06]


def slerp(a, b, t):
    return m._slerp_matrix(a, b, t)


def cut(source, out, provenance):
    motion = m.load_any(source)
    full, report = m.retarget(motion, WINDOW[0], WINDOW[1], 1, True, None, True, 0)
    strikes = left_strikes(full)
    # The steadiest cycle: the pair of consecutive strikes whose length is closest to 0.95 s.
    pairs = [(a, b) for a, b in zip(strikes, strikes[1:]) if 70 <= b - a <= 130]
    a, b = min(pairs, key=lambda p: abs(p[1] - p[0] - 95))
    n = b - a
    yaw = [heading(full.local[f][0]) for f in range(a, b + 1)]
    turn = math.remainder(yaw[-1] - yaw[0], 2 * math.pi)
    root = np.array(full.root[a:b + 1], float)
    local = [list(full.local[f]) for f in range(a, b + 1)]
    # Remove the linear turn, re-integrate the path straight.
    straight = [root[0].copy()]
    for i in range(n):
        fix = m.axis_angle([0, 0, 1], -turn * i / n)
        straight.append(straight[-1] + fix @ (root[i + 1] - root[i]))
    for i in range(n + 1):
        local[i][0] = m.axis_angle([0, 0, 1], -turn * i / n) @ local[i][0]
    straight = np.array(straight)
    # Face -y (engine convention for frame 0).
    face = m.axis_angle([0, 0, 1], -math.pi / 2 - yaw[0])
    straight = (face @ (straight - straight[0]).T).T
    for i in range(n + 1):
        local[i][0] = face @ local[i][0]
    progress = straight[-1] - straight[0]
    speed = float(np.linalg.norm(progress[:2])) / (n * m.FRAME_MS / 1000)
    # In place: remove the steady progress, keep sway and bob.
    for i in range(n + 1):
        straight[i][:2] -= progress[:2] * i / n
    # Close the loop: frame n is the next cycle's frame 0.
    for k in range(SEAM):
        i = n - SEAM + k
        t = (k + 1) / (SEAM + 1)
        for bone in range(13):
            local[i][bone] = slerp(local[i][bone], local[0][bone], t)
        straight[i] = straight[i] * (1 - t) + straight[0] * t
    clip = m.Clip(straight[:n], local[:n], 1, {'type': 'movement', 'ufg_mocap': '1',
                                               'walk_speed': f'{speed:.3f}'})
    out.parent.mkdir(parents=True, exist_ok=True)
    clip.write(out)
    result = {'anim': str(out), 'source': CLIP, 'start_s': WINDOW[0] + a / 100,
              'end_s': WINDOW[0] + b / 100, 'cycle_s': n / 100, 'walk_speed_mps': round(speed, 3),
              'turn_removed_deg': round(math.degrees(turn), 1), 'quality': m.quality(clip)}
    if provenance:
        args = argparse.Namespace(source=str(source), output=str(out),
                                  source_url=f'http://mocap.cs.cmu.edu ({CLIP})', license=LICENSE,
                                  clip=None, start=result['start_s'], end=result['end_s'])
        m.record_provenance(args, report)
    return result


def main():
    root = Path(__file__).resolve().parents[2]
    p = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    p.add_argument('--sources', type=Path, default=root / 'project/mocap_sources/cmu')
    p.add_argument('--out', type=Path,
                   default=root / 'project/app/src/main/assets/media/trailer/ufg_cmu_walk_cycle.anim')
    p.add_argument('--no-provenance', action='store_true')
    a = p.parse_args()
    print(json.dumps(cut(a.sources / f'{CLIP}.bvh', a.out, not a.no_provenance), default=float))


if __name__ == '__main__':
    main()
