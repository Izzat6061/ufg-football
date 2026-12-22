#!/usr/bin/env python3
"""Two-handed throw-in over the head: the hold and the throw (2027.55).

There is no throw-in in the CMU recordings, so the arms are keyed here as a path of the hands and
solved with a two-bone IK on the engine's skeleton; the legs start from the engine's own hold-ball
clip. Law 15 is the brief: both hands, from behind and over the head, both feet on the ground.

  hold   ufg_throwin_hold_000 / _045 (movement_special/idle/special): the engine's hold-ball clips
         with the ball over the head instead of at the chest, so the taker can still turn
  throw  ufg_throwin_000 (pass and highpass /idle/special): a short step, the trunk arches back,
         the ball goes behind the head, both arms throw it over, the hands follow through

All carry specialvar1 5: humanoid.cpp asks for it only for the taker of a throw-in
(ufg::kThrowInClip, keeperthrow.hpp), a goalkeeper keeps his own throws.
UFG_MODIFIED_NOTICE: UFG Football 2027 animation tooling, 2026-12-22.
"""
import copy
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufg_mocap as m  # noqa: E402

ANIMS = Path(__file__).resolve().parents[2] / 'project/app/src/main/assets/media/animations'
RELEASE = 36
VAR = '5'


def rx(a):
    c, s = np.cos(a), np.sin(a)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def limb(start, end, upper, lower, pole, knee):
    """World rotations of the two bones of a limb that ends at `end` (reached or pointed at)."""
    to = end - start
    reach = np.linalg.norm(to)
    d = to / reach
    reach = np.clip(reach, abs(upper - lower) + .01, (upper + lower) * .995)
    along = (upper ** 2 - lower ** 2 + reach ** 2) / (2 * reach)
    out = np.sqrt(max(upper ** 2 - along ** 2, 0))
    side = pole - d * (pole @ d)
    side /= np.linalg.norm(side)
    joint = start + d * along + side * out
    a = (joint - start) / np.linalg.norm(joint - start)
    b = start + d * reach - joint
    b /= np.linalg.norm(b)
    x = np.cross(a, b) * (1 if knee else -1)
    n = np.linalg.norm(x)
    x = x / n if n > 1e-4 else np.array([1., 0, 0])
    result = []
    for direction in (a, b):
        z = -direction
        y = np.cross(z, x)
        result.append(np.stack([x, y / np.linalg.norm(y), z], 1))
    return result


def set_limb(local, root, joints, target, pole, knee):
    """joints: indices of the upper and lower bone; replaces their local rotations."""
    p, w = m.fk(local, root + [0, 0, m.PELVIS_HEIGHT])
    upper, lower = joints
    lengths = (.33, float(np.linalg.norm(m.HAND))) if not knee else (.42, .44)
    a, b = limb(p[upper], target, *lengths, pole, knee)
    local[upper] = w[m.PARENT[upper]].T @ a
    local[lower] = a.T @ b


def hands_over(local, root, centre, half, heading):
    """Both hands on the ball at `centre` (y forward is negative), elbows out and forward."""
    side = heading @ np.array([1., 0, 0])
    front = heading @ np.array([0, -1., 0])
    for sign, joints in ((1, (3, 5)), (-1, (4, 6))):
        pole = front * .75 + side * sign * .65 + np.array([0, 0, .25])
        set_limb(local, root, joints, centre + side * sign * half, pole, False)


def spline(keys, frame):
    """Monotone-ish cubic through (frame, value...) keys."""
    ks = [k[0] for k in keys]
    v = np.array([k[1:] for k in keys], float)
    if frame <= ks[0]:
        return v[0]
    if frame >= ks[-1]:
        return v[-1]
    i = max(j for j, k in enumerate(ks) if k <= frame)
    slope = np.zeros_like(v)
    for j in range(1, len(ks) - 1):
        a = (v[j] - v[j - 1]) / (ks[j] - ks[j - 1])
        b = (v[j + 1] - v[j]) / (ks[j + 1] - ks[j])
        slope[j] = np.where(a * b > 0, 2 * a * b / np.where(a + b == 0, 1, a + b), 0)
    h = ks[i + 1] - ks[i]
    t = (frame - ks[i]) / h
    return (v[i] * (2 * t ** 3 - 3 * t ** 2 + 1) + slope[i] * h * (t ** 3 - 2 * t ** 2 + t) +
            v[i + 1] * (3 * t ** 2 - 2 * t ** 3) + slope[i + 1] * h * (t ** 3 - t ** 2))


def flat(rotation):
    """Heading (yaw only) of a world rotation."""
    f = rotation @ np.array([0, -1., 0])
    f = np.array([f[0], f[1], 0]) / np.hypot(f[0], f[1])
    return np.stack([np.array([-f[1], f[0], 0]), -f, [0, 0, 1.]], 1)


HOLD_Y, HOLD_Z, HALF = .06, 1.90, .115


def hold(source, out):
    clip = m.read_anim(ANIMS / 'movement_special/idle/special' / source)
    n = clip.frames
    for f in range(n):
        local = clip.local[f]
        breath = np.sin(2 * np.pi * f / max(n - 1, 1))
        local[2] = rx(-.10)  # the head up, eyes on the receiver
        p, w = m.fk(local, clip.root[f] + [0, 0, m.PELVIS_HEIGHT])
        heading = flat(w[1])
        centre = p[1] * [1, 1, 0] + heading @ np.array([0, HOLD_Y, 0]) + [0, 0, HOLD_Z + .008 * breath]
        hands_over(local, clip.root[f], centre, HALF, heading)
    clip.step = max(1, n // 12)
    clip.variables['specialvar1'] = VAR
    clip.write(out)
    return clip


def throw(base, out, kind, power, turn=0.):
    frames = 88
    first = copy.deepcopy(base.local[0])
    root0 = base.root[0].copy()
    p0, _ = m.fk(first, root0 + [0, 0, m.PELVIS_HEIGHT])
    feet = [p0[11].copy(), p0[12].copy()]
    # frame, pelvis y, pelvis z, body pitch, spine pitch, head pitch
    trunk = [(0, 0, 0, .0, -.02, -.10), (18, -.05, -.035, -.06, -.26, .10),
             (28, -.12, -.03, .02, -.08, .02), (RELEASE, -.17, -.02, .10, .20, -.20),
             (48, -.20, -.045, .16, .42, -.30), (64, -.19, -.03, .08, .24, -.18),
             (frames - 1, -.17, -.02, .0, .04, -.04)]
    # frame, hands y (from the pelvis), z, half distance
    hands = [(0, HOLD_Y, HOLD_Z, HALF), (18, .27, 1.70, HALF), (28, .10, 1.97, HALF),
             (RELEASE, -.27, 2.03, HALF), (48, -.62, 1.50, .15), (62, -.50, 1.12, .20),
             (frames - 1, -.10, .90, .30)]
    # the left foot makes a short step and stays; the right one is dragged on its toe
    step = [(0, 0, 0), (9, -.13, .05), (18, -.26, 0), (frames - 1, -.26, 0)]
    drag = [(0, 0, 0), (30, 0, 0), (46, -.06, .045), (70, -.12, .02), (frames - 1, -.13, 0)]
    # aiming aside: the hips turn a little, the chest more, and both come back
    twist = [(0, 0, 0), (18, -.05 * turn, -.1 * turn), (RELEASE, .35 * turn, .6 * turn),
             (52, .35 * turn, .6 * turn), (frames - 1, .05 * turn, .1 * turn)]
    root, local = [], []
    for f in range(frames):
        hips, chest = spline(twist, f)
        y, z, body, spine, head = spline(trunk, f)
        r = root0 + [0, y, z]
        pose = copy.deepcopy(first)
        pose[0] = m.axis_angle([0, 0, 1], hips) @ rx(body)
        pose[1] = m.axis_angle([0, 0, 1], chest) @ rx(spine)
        pose[2] = rx(head)
        for foot, path, joints in ((feet[0], step, (7, 9)), (feet[1], drag, (8, 10))):
            dy, dz = spline(path, f)
            target = foot + [0, dy, dz]
            side = np.sign(foot[0]) * .12
            set_limb(pose, r, joints, target, np.array([side, -1., 0]), True)
        # soles level (the dragged foot rolls onto its toe)
        _, w = m.fk(pose, r + [0, 0, m.PELVIS_HEIGHT])
        lift = spline(drag, f)[1]
        for ankle, knee, pitch in ((11, 9, 0.), (12, 10, lift * 9)):
            pose[ankle] = w[knee].T @ rx(pitch)
        hy, hz, half = spline(hands, f)
        heading = m.axis_angle([0, 0, 1], hips + chest)
        centre = r * [1, 1, 0] + heading @ np.array([0, hy, 0]) + [0, 0, hz + r[2] - root0[2]]
        hands_over(pose, r, centre, half, heading)
        root.append(r)
        local.append(pose)
    clip = m.Clip(np.array(root), local, 2)
    p, w = clip.world(RELEASE)
    ball = (p[5] + w[5] @ m.HAND + p[6] + w[6] @ m.HAND) / 2
    aim = m.axis_angle([0, 0, 1], turn) @ np.array([0, -1., 0])
    ball += aim * .05 + [0, 0, .03]
    clip.touch = (RELEASE, float(ball[0]), float(ball[1]), float(ball[2]))
    clip.variables = {'type': kind, 'incoming_retain_state': 'right_elbow',
                      'balldirection': f'{aim[0]:.6f}, {aim[1]:.6f}, 0.000000',
                      'touch_maxpowerfactor': power, 'touch_difficultyfactor': '0.0',
                      'specialvar1': VAR}
    clip.write(out)
    return clip


def main():
    special = ANIMS / 'movement_special/idle/special'
    base = hold('000_holdball.anim', special / 'ufg_throwin_hold_000.anim')
    hold('045_holdball.anim', special / 'ufg_throwin_hold_045.anim')
    for folder, kind, power in (('pass', 'shortpass', '0.55'), ('highpass', 'highpass', '0.65')):
        for name, turn in (('000', 0.), ('045', np.pi / 4)):
            clip = throw(base, ANIMS / folder / f'idle/special/ufg_throwin_{name}.anim', kind,
                         power, turn)
            print(folder, name, m.quality(clip))


if __name__ == '__main__':
    main()
