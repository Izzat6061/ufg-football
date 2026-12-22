#!/usr/bin/env python3
"""Goal celebrations for players without a personal clip (2027.17), replacing the earlier
"Brag_n_Claps" clip. Writes upstream/.../onthepitch/cmugoaldata.hpp in the format of
importedgoaldata.hpp (13 engine bones, root, per-bone offsets; ~33 frames a second).

Two kinds:
  * captured: a CMU actor's own celebration-like take (very happy, flexing, joyful jumps);
  * designed: a real CMU standing or jumping body, with the arms (and head) driven by keyed
    hand targets through IK - pointing to the sky, a hand to the ear for the crowd, kissing the
    badge then opening the arms, a jump with a punch in the air.
Every clip then goes through the same anatomical arm limits and turf contact as the imported
goal clips (project/tools/import_goal_motion.py: anatomical_pose, sole on the turf).

Usage: cmu_celebrations.py [--sources project/mocap_sources/cmu] (tools/mocap/fetch_cmu.sh
downloads the takes listed in cmu_selection.csv). Licence: CMU Graphics Lab Motion Capture
Database, free for research and commercial use (tools/mocap/CMU_NOTICE.md).
UFG_MODIFIED_NOTICE: UFG Football 2027 animation tooling, 2026-12-06.
"""
import argparse
import json
import math
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(ROOT / 'project/tools'))
import ufg_mocap as m  # noqa: E402
import import_goal_motion as g  # noqa: E402

STEP = 3  # 30 ms frames

# 2027.20: captured motion only (the arm-keyed celebrations of 2027.17 looked robotic and their
# swaying still frame slid the feet). name, CMU take, start s, end s, turn in degrees, lean of the
# captured spine in degrees (see upright) (clips that
# travel are turned away from the camera axis, so the player does not run into the lens).
CLIPS = [
    ('very_happy', '79_69', .70, 5.10, 0, 13),
    # 2027.27: flex (79_94) dropped: the retargeted actor stands on hyperextended knees (the
    # knee behind the hip-ankle line, ~165 deg from the toes in every frame) - in game the legs
    # looked narrow and knock-kneed.
    ('happy_clap', '80_43', 1.00, 5.50, 0, 20),
    ('jump', '13_40', .30, 2.50, 0, 0),
    # joy_jumps (142_09) and elated (142_06) were dropped: skipping across the turf, their feet
    # sweep along the ground faster than any contact (40-80 cm/s), which reads as sliding.
]


def ease(a, b, t):
    x = float(np.clip((t - a) / max(b - a, 1e-6), 0, 1))
    return x * x * (3 - 2 * x)


def blend(keys, t):
    """keys: [(time, vec)]; smooth (eased) interpolation, held at the ends."""
    if t <= keys[0][0]:
        return np.asarray(keys[0][1], float)
    for (t0, a), (t1, b) in zip(keys, keys[1:]):
        if t <= t1:
            f = ease(t0, t1, t)
            return np.asarray(a, float) * (1 - f) + np.asarray(b, float) * f
    return np.asarray(keys[-1][1], float)


def shoulders(local, root):
    pos, world = g.fk(local, root)
    return pos[3], pos[4], world[1]


def rotate_x(angle):
    c, s = math.cos(angle), math.sin(angle)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def rotate_y(angle):
    c, s = math.cos(angle), math.sin(angle)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def rotate_z(angle):
    c, s = math.cos(angle), math.sin(angle)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def arm_script(kind, t, local, root):
    """Hand targets (chest frame offsets from each shoulder: +x = player's left, -y = front,
    +z = up), elbow poles and head/torso tweaks for the designed celebrations."""
    left_s, right_s, chest = shoulders(local, root)
    rest_l, rest_r = np.array([.05, -.04, -.57]), np.array([-.05, -.04, -.57])
    neck_pitch, torso_pitch, torso_yaw = 0., 0., 0.
    if kind == 'sky_point':
        # Both arms up, index fingers to the sky, head back; two small pumps, then down.
        up_l, up_r = np.array([.10, -.12, .56]), np.array([-.10, -.12, .56])
        pump = .05 * math.sin(max(0., t - 1.0) * 2 * math.pi / .9) * (1 - ease(2.6, 2.9, t))
        hl = blend([(0, rest_l), (.55, up_l), (2.9, up_l), (3.5, rest_l)], t) + [0, 0, pump]
        hr = blend([(0, rest_r), (.55, up_r), (2.9, up_r), (3.5, rest_r)], t) + [0, 0, pump]
        neck_pitch = -.35 * ease(.2, .7, t) * (1 - ease(2.8, 3.4, t))
        torso_pitch = -.10 * ease(.2, .7, t) * (1 - ease(2.8, 3.4, t))
        poles = ([1, .3, 0], [-1, .3, 0])
    elif kind == 'cup_ear':
        # Right hand cupped behind the right ear, left arm out to the crowd, a lean and turn.
        ear = np.array([-.05, .02, .22])
        wide = np.array([.48, -.22, .08])
        lift = .06 * math.sin(max(0., t - .9) * 2 * math.pi / 1.1) * (1 - ease(2.6, 3.0, t))
        hr = blend([(0, rest_r), (.5, ear), (2.9, ear), (3.5, rest_r)], t)
        hl = blend([(0, rest_l), (.6, wide), (2.9, wide), (3.5, rest_l)], t) + [0, 0, lift]
        torso_yaw = .30 * ease(.3, .8, t) * (1 - ease(2.9, 3.5, t))
        torso_pitch = .06 * ease(.3, .8, t) * (1 - ease(2.9, 3.5, t))
        neck_pitch = -.12 * ease(.3, .8, t) * (1 - ease(2.9, 3.5, t))
        poles = ([1, .4, -.4], [-1, .5, 0])
    elif kind == 'badge':
        # Grab the badge (left chest) with the right hand, kiss it, then open both arms wide.
        badge = np.array([.24, -.12, -.10])
        open_l, open_r = np.array([.50, -.22, .02]), np.array([-.50, -.22, .02])
        hr = blend([(0, rest_r), (.5, badge), (1.5, badge), (2.1, open_r), (3.5, open_r),
                    (4.1, rest_r)], t)
        hl = blend([(0, rest_l), (1.5, rest_l), (2.1, open_l), (3.5, open_l), (4.1, rest_l)], t)
        neck_pitch = .45 * ease(.6, 1.0, t) * (1 - ease(1.3, 1.7, t)) - .25 * ease(1.9, 2.4, t) * (
            1 - ease(3.4, 4.0, t))
        torso_pitch = .10 * ease(.6, 1.0, t) * (1 - ease(1.3, 1.7, t)) - .08 * ease(1.9, 2.4, t) * (
            1 - ease(3.4, 4.0, t))
        poles = ([1, .2, -.5], [-1, .6, -.2])
    elif kind == 'jump_punch':
        # The actor's jump; the right fist punches the air from take-off to landing.
        punch = np.array([-.06, -.10, .58])
        hr = blend([(0, rest_r), (.9, np.array([-.12, -.10, .05])), (1.15, punch), (1.6, punch),
                    (2.1, rest_r)], t)
        hl = None
        poles = (None, [-1, .3, 0])
    else:
        raise ValueError(kind)
    # Head and torso first (the hand targets follow the chest), then the arms.
    local[1] = local[1] @ rotate_z(torso_yaw) @ rotate_x(torso_pitch)
    local[2] = local[2] @ rotate_x(neck_pitch)
    left_s, right_s, chest = shoulders(local, root)
    for side, (origin, hand, pole) in enumerate(((left_s, hl, poles[0]), (right_s, hr, poles[1]))):
        if hand is None:
            continue
        target = origin + chest @ hand
        pole_world = origin + chest @ (np.array(pole, float) * .3 + np.array([0, 0, -.1]))
        g.arm_ik(local, root, side, target, pole_world)


def designed_frames(motion, start, end, kind):
    """A still standing frame of the take, held, with breathing and a slight weight shift."""
    clip, _ = m.retarget(motion, start, end, STEP, False, None, True, 0)
    base_local = [r.copy() for r in clip.local[len(clip.local) // 2]]
    base_root = np.array(clip.root[len(clip.root) // 2], float)
    seconds = DESIGNED_SECONDS[kind]
    out = []
    for f in range(int(round(seconds / (STEP * .01))) + 1):
        t = f * STEP * .01
        local = [r.copy() for r in base_local]
        root = base_root.copy()
        root[0] += .012 * math.sin(t * 2 * math.pi / 2.3)
        root[2] += .004 * math.sin(t * 2 * math.pi / 1.7)
        local[1] = local[1] @ rotate_x(.025 * math.sin(t * 2 * math.pi / 1.7))  # breathing
        local[0] = local[0] @ rotate_y(.02 * math.sin(t * 2 * math.pi / 2.3))
        arm_script(kind, t, local, root)
        out.append((root, local))
    return out


def captured_frames(motion, start, end, kind):
    clip, _ = m.retarget(motion, start, end, STEP, False, None, True, 0)
    out = []
    for f in range(0, clip.frames, STEP):  # retarget samples every 10 ms
        local = [r.copy() for r in clip.local[f]]
        root = np.array(clip.root[f], float)
        if kind:
            arm_script(kind, f * .01, local, root)
        out.append((root, local))
    return out


def turn_about(axis, angle):
    x, y, z = axis
    k = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    return np.eye(3) + math.sin(angle) * k + (1 - math.cos(angle)) * k @ k


def upright(frames, lean):
    """2027.54: an upright chest and a head that looks at the stand.

    The marker sets of subjects 79 and 80 put the spine 15-25 degrees behind the engine's: the
    players applauded leaning back, belly out, the face to the sky, and in the close shot the neck
    looked broken. The chest is turned forward by `lean` degrees about the player's own side axis
    (the arms go with it), then chest and head keep a third of what is still beyond a natural
    range. Changes local rotations 1 and 2 in place of the captured ones."""
    def soft(v, lo, hi, keep=.33):
        return lo + (v - lo) * keep if v < lo else hi + (v - hi) * keep if v > hi else v

    def rise(world, axis):
        return math.degrees(math.asin(float(np.clip((world @ np.array(axis, float))[2], -1, 1))))

    out = []
    for root, local in frames:
        local = [r.copy() for r in local]
        chest = local[0] @ local[1]
        head = chest @ local[2]
        side = chest @ np.array([1., 0., 0.])
        side[2] = 0
        side /= np.linalg.norm(side)
        pitch = rise(chest, (0, -1, 0))
        chest = turn_about(side, math.radians(pitch - soft(pitch - lean, -18, 9))) @ chest
        side = head @ np.array([1., 0., 0.])
        side[2] = 0
        side /= np.linalg.norm(side)
        pitch = rise(head, (0, -1, 0))
        head = turn_about(side, math.radians(pitch - soft(pitch - lean * .7, -8, 11))) @ head
        front = head @ np.array([0., -1., 0.])
        roll = rise(head, (1, 0, 0))
        head = turn_about(front, math.radians(roll - soft(roll, -5, 5))) @ head
        if abs(rise(head, (1, 0, 0))) > abs(roll) + 1e-6:  # the other way round
            head = turn_about(front, -2 * math.radians(roll - soft(roll, -5, 5))) @ head
        local[1] = local[0].T @ chest
        local[2] = chest.T @ head
        out.append((root, local))
    return out


def two_bone(frame, thigh, knee, ankle, target):
    """Bend the leg so the ankle reaches target, the knee staying in its own plane."""
    hip, local, offsets = frame
    pos, world = g.fk(local, hip, offsets)
    H, K, A = pos[thigh], pos[knee], pos[ankle]
    l1, l2 = np.linalg.norm(K - H), np.linalg.norm(A - K)
    to = target - H
    d = float(np.clip(np.linalg.norm(to), abs(l1 - l2) + 1e-4, l1 + l2 - 1e-4))
    n = to / max(np.linalg.norm(to), 1e-9)
    pole = (K - H) - n * np.dot(K - H, n)
    if np.linalg.norm(pole) < 1e-6:
        pole = np.array([0., -1., 0.])
    pole /= np.linalg.norm(pole)
    along = (l1 * l1 - l2 * l2 + d * d) / (2 * d)
    K2 = H + n * along + pole * np.sqrt(max(0., l1 * l1 - along * along))
    thigh_world = g.between(K - H, K2 - H) @ world[thigh]
    local[thigh] = world[g.PARENT[thigh]].T @ thigh_world
    knee_world = thigh_world @ local[knee]
    A2 = K2 + knee_world @ offsets[ankle]
    knee_world2 = g.between(A2 - K2, H + n * d - K2) @ knee_world
    local[knee] = thigh_world.T @ knee_world2
    local[ankle] = knee_world2.T @ world[ankle]  # the foot keeps its orientation


def foot_lock(frames):
    """A foot on the turf and nearly still stays exactly where it is (two-bone leg IK), with
    3-frame ease in/out: no sliding while the body moves above it."""
    locked = 0
    for thigh, knee, ankle in ((7, 9, 11), (8, 10, 12)):
        A = np.array([g.fk(l, h, o)[0][ankle] for h, l, o in frames])
        floor = A[:, 2].min()
        speed = np.r_[0., np.linalg.norm(np.diff(A[:, :2], axis=0), axis=1) / (STEP * .01)]
        planted = (A[:, 2] < floor + .035) & (speed < .9)
        i, n = 0, len(frames)
        while i < n:
            if not planted[i]:
                i += 1
                continue
            j = i
            while j + 1 < n and planted[j + 1]:
                j += 1
            if j - i >= 1:
                anchor = A[i:j + 1, :2].mean(0)
                for f in range(i, j + 1):
                    w = min(1., (f - i + 1) / 3., (j - f + 1) / 3.)
                    target = A[f].copy()
                    target[:2] = A[f, :2] * (1 - w) + anchor * w
                    two_bone(frames[f], thigh, knee, ankle, target)
                    locked += 1
            i = j + 1
    return locked


def align_knees(frames):
    """2027.27: every knee bends towards its own toes and never backwards.

    The legs are re-solved with the two-bone IK of two_bone(): the hip and the ankle (position
    and orientation) stay, only the plane of the knee changes - it is turned to the foot's
    forward direction (a little of the pelvis forward is mixed in, so a foot turned out keeps a
    natural knee). Before, a nearly straight CMU leg could bend backwards or inwards (the knee
    ~140-175 deg from the toes in some frames); on the player that reads as narrow, knock-kneed
    legs. Returns the number of legs whose knee plane moved more than 25 degrees."""
    changed = 0
    for frame in frames:
        hip, local, offsets = frame
        for thigh, knee, ankle in ((7, 9, 11), (8, 10, 12)):
            pos, world = g.fk(local, hip, offsets)
            H, K, A = pos[thigh], pos[knee], pos[ankle]
            l1, l2 = np.linalg.norm(K - H), np.linalg.norm(A - K)
            to = A - H
            d = float(np.clip(np.linalg.norm(to), abs(l1 - l2) + 1e-4, l1 + l2 - 1e-4))
            n = to / max(np.linalg.norm(to), 1e-9)
            toe = world[ankle] @ np.array([0., -1., 0.])
            pelvis = world[0] @ np.array([0., -1., 0.])
            pole = toe + .35 * pelvis
            pole = pole - n * np.dot(pole, n)
            if np.linalg.norm(pole) < 1e-6:
                continue
            pole /= np.linalg.norm(pole)
            old = (K - H) - n * np.dot(K - H, n)
            if np.linalg.norm(old) > 1e-6 and np.dot(old / np.linalg.norm(old), pole) < math.cos(math.radians(25)):
                changed += 1
            along = (l1 * l1 - l2 * l2 + d * d) / (2 * d)
            K2 = H + n * along + pole * np.sqrt(max(0., l1 * l1 - along * along))
            thigh_world = g.between(K - H, K2 - H) @ world[thigh]
            local[thigh] = world[g.PARENT[thigh]].T @ thigh_world
            knee_world = thigh_world @ local[knee]
            A2 = K2 + knee_world @ offsets[ankle]
            knee_world2 = g.between(A2 - K2, H + n * d - K2) @ knee_world
            local[knee] = thigh_world.T @ knee_world2
            local[ankle] = knee_world2.T @ world[ankle]  # the foot keeps its orientation
    return changed


def limit_arms_behind(frames, limit=.06):
    """2027.27: a hand never goes more than `limit` metres behind the chest.

    very_happy (79_69) swings one arm far behind the back in 28% of its frames; on the donor
    models (torso and arms skinned about their own pivots) that reads as an arm stuck behind the
    body and pulls the shirt. The shoulder is turned forward about the chest's side axis just
    enough to bring the hand back to the limit. Returns the number of corrected arms."""
    fixed = 0
    for frame in frames:
        hip, local, offsets = frame
        for shoulder, elbow in ((3, 5), (4, 6)):
            for _ in range(3):
                pos, world = g.fk(local, hip, offsets)
                chest = world[1]
                forward = chest @ np.array([0., -1., 0.])
                side = chest @ np.array([1., 0., 0.])
                hand = pos[elbow] + world[elbow] @ m.HAND
                behind = -np.dot(hand - pos[2], forward)
                if behind <= limit:
                    break
                arm = hand - pos[shoulder]
                reach = np.linalg.norm(arm - side * np.dot(arm, side))
                if reach < .05:
                    break
                angle = min(.9, (behind - limit) / reach)
                # Turn the hand forward around the side axis through the shoulder.
                turn = m.axis_angle(side, angle)
                if np.dot(np.cross(side, arm), forward) < 0:
                    turn = m.axis_angle(side, -angle)
                shoulder_world = turn @ world[shoulder]
                local[shoulder] = world[g.PARENT[shoulder]].T @ shoulder_world
                fixed += 1
    return fixed


def keep_arms_out_of_torso(frames, radii=(.17, .13, .30)):
    """2027.28: the elbow, the forearm and the hand stay outside the chest.

    The donor bodies are wider than the CMU actors: a hand swung across the body (happy_clap,
    very_happy) went through the shirt in a third of happy_clap's frames. The torso is an
    ellipsoid around the chest (radii: side, front, up); an arm point inside it is pushed out by
    turning the shoulder about the axis that moves that point straight away from the chest
    centre. Returns the number of corrected arms."""
    fixed = 0
    for frame in frames:
        hip, local, offsets = frame
        for shoulder, elbow in ((3, 5), (4, 6)):
            for _ in range(8):
                pos, world = g.fk(local, hip, offsets)
                chest = world[1]
                centre = pos[1] + chest @ np.array([0., 0., .18])
                axes = [chest @ np.array(v, float) for v in ((1, 0, 0), (0, -1, 0), (0, 0, 1))]
                worst, point = 0., None
                for k in (0., .5, 1.):
                    pt = pos[elbow] + world[elbow] @ (m.HAND * k)
                    d = pt - centre
                    e = sum((np.dot(d, a) / r) ** 2 for a, r in zip(axes, radii))
                    if e < 1 and 1 - e > worst:
                        worst, point = 1 - e, pt
                if point is None:
                    break
                d = point - centre
                outward = sum(a * np.dot(d, a) / (r * r) for a, r in zip(axes, radii))
                outward /= max(np.linalg.norm(outward), 1e-9)
                arm = point - pos[shoulder]
                axis = np.cross(arm, outward)
                if np.linalg.norm(axis) < 1e-6:
                    break
                axis /= np.linalg.norm(axis)
                turn = m.axis_angle(axis, min(.35, .15 + worst))
                local[shoulder] = world[g.PARENT[shoulder]].T @ (turn @ world[shoulder])
                fixed += 1
    return fixed


def gaussian(values, sigma):
    """Smooths along axis 0 (sigma in frames), the ends held."""
    n = int(math.ceil(sigma * 3))
    k = np.exp(-.5 * (np.arange(-n, n + 1) / sigma) ** 2)
    k /= k.sum()
    padded = np.concatenate([np.repeat(values[:1], n, 0), values, np.repeat(values[-1:], n, 0)])
    return np.stack([np.tensordot(k, padded[i:i + 2 * n + 1], 1) for i in range(len(values))])


def tracks(frames):
    """[(root, local 3x3)] -> root [n, 3], quaternions [n, 13, 4] with continuous signs."""
    roots = np.array([r for r, _ in frames], float)
    q = np.array([[m.matrix_to_quat(r) for r in local] for _, local in frames])
    for i in range(1, len(q)):
        flip = (q[i] * q[i - 1]).sum(-1) < 0
        q[i][flip] *= -1
    return roots, q


def frames_of(roots, q):
    q = q / np.linalg.norm(q, axis=-1, keepdims=True)
    return [(r.copy(), [m.quat_to_matrix(x) for x in row]) for r, row in zip(roots, q)]


def human_tempo(frames, limit=520., upper_sigma=1.7, lower_sigma=.9, slowest=1.7):
    """2027.54: no jerks and no arm faster than a person's in a celebration.

    The takes were retargeted frame by frame: marker noise and fast swings (up to 930 deg/s at a
    shoulder) played back as mechanical snaps. The upper body is smoothed (sigma 50 ms), the legs
    a little, and where an arm still turns faster than `limit` deg/s the time itself stretches
    (at most `slowest` times, eased, not in the air: a jump keeps its gravity)."""
    roots, q = tracks(frames)
    upper, lower = [1, 2, 3, 4, 5, 6], [0, 7, 8, 9, 10, 11, 12]
    smooth = q.copy()
    smooth[:, upper] = gaussian(q[:, upper], upper_sigma)
    smooth[:, lower] = gaussian(q[:, lower], lower_sigma)
    q = smooth / np.linalg.norm(smooth, axis=-1, keepdims=True)
    roots = gaussian(roots, lower_sigma)
    dt = STEP * .01
    turn = np.degrees(2 * np.arccos(np.clip(np.abs((q[1:] * q[:-1]).sum(-1)), 0, 1)))
    need = np.clip(turn[:, [3, 4, 5, 6]].max(1) / (limit * dt), 1., slowest)
    air = np.abs(np.diff(roots[:, 2])) / dt > .8
    need[air] = 1.
    need = np.maximum(need, gaussian(need[:, None], 2.)[:, 0])
    need = gaussian(need[:, None], 2.)[:, 0]
    time = np.r_[0., np.cumsum(need * dt)]
    out_r, out_q = [], []
    for t in np.arange(0., time[-1] + 1e-6, dt):
        i = int(np.clip(np.searchsorted(time, t, side='right') - 1, 0, len(need) - 1))
        f = float(np.clip((t - time[i]) / (time[i + 1] - time[i]), 0, 1))
        out_r.append(roots[i] * (1 - f) + roots[i + 1] * f)
        out_q.append(q[i] * (1 - f) + q[i + 1] * f)
    return frames_of(np.array(out_r), np.array(out_q))


def level_feet(frames, contact=.05):
    """2027.54: a planted boot lies flat (the donor boots are flat since fit_limbs.py).

    The CMU ankle bone sits 6-12 degrees toes-up on our foot in every frame: that constant is
    taken out of the clip, and a foot near the turf never lifts its toes by more than 4 degrees."""
    shift = []
    for ankle in (11, 12):
        pitch, height = [], []
        for hip, local, offsets in frames:
            pos, world = g.fk(local, hip, offsets)
            pitch.append(math.asin(float(np.clip((world[ankle] @ [0., -1., 0.])[2], -1, 1))))
            height.append(pos[ankle][2])
        pitch, height = np.array(pitch), np.array(height)
        low = height < height.min() + contact
        rest = float(np.median(pitch[low]))
        shift.append(round(math.degrees(rest), 1))
        # Per frame: how much of the toes-up angle to take away, smoothed over the clip.
        extra = np.where(low, np.maximum(0., pitch - rest - math.radians(4)), 0.)
        extra = gaussian(extra[:, None], 1.5)[:, 0]
        for (hip, local, offsets), more in zip(frames, extra):
            local[ankle] = local[ankle] @ rotate_x(rest + more)
    return shift


def to_goal_frames(frames):
    feet, foot_weights, foot_joints, target_bind = g.native_foot_mesh(ROOT)
    ankles = [min(g.fk(local, root)[0][11][2], g.fk(local, root)[0][12][2]) for root, local in frames]
    floor = float(np.percentile(ankles, 5))
    out, staged, previous = [], [], None
    for (root, local), ankle in zip(frames, ankles):
        hip = root.copy()
        local = [r.copy() for r in local]
        offsets, previous, _ = g.anatomical_pose(local, hip, previous)
        pos, world = g.fk(local, hip, offsets)
        skin = np.zeros_like(feet)
        for k in range(3):
            ids = foot_joints[:, k]
            r = np.asarray(world)[ids]
            skin += (np.einsum('nij,nj->ni', r, feet - target_bind[ids]) + pos[ids]) * foot_weights[:, k, None]
        # 2027.28: the lowest ankle at the engine's standing ankle height (0.09 m, the height the
        # donor soles were fitted to by fit_soles.py), plus the take's own lift off the floor
        # (jumps). The native foot mesh used before sits lower than the donor boots, so every
        # celebration floated 5-6 cm above the turf.
        del skin
        lowest = min(pos[11][2], pos[12][2])
        hip[2] += m.ANKLE_REST_HEIGHT + max(0., ankle - floor) - float(lowest)
        staged.append([hip, local, offsets])
    locked = foot_lock(staged)
    align_knees(staged)
    limit_arms_behind(staged)
    keep_arms_out_of_torso(staged)
    level_feet(staged)
    for hip, local, offsets in staged:
        qs = np.array([g.quaternion(r) for r in local])
        if out:
            qs = np.array([-q if np.dot(q, p) < 0 else q for q, p in zip(qs, out[-1][1])])
        out.append((hip, qs, offsets))
    return out, locked


def header(clips):
    v = lambda a: '{' + ','.join(f'{x:.6f}f' for x in a) + '}'
    lines = ['// UFG_MODIFIED_NOTICE: generated by tools/mocap/cmu_celebrations.py, 2026-12-22.',
             '// CMU Graphics Lab Motion Capture Database (tools/mocap/CMU_NOTICE.md).',
             '#pragma once', '#include "importedgoaldata.hpp"', 'namespace ufg {',
             f'constexpr int CmuGoalCount={len(clips)};']
    for i, (name, frames) in enumerate(clips):
        lines.append(f'// {name}')
        lines.append(f'inline constexpr ImportedGoalFrame CmuGoal{i}Data[]={{')
        for hip, qs, offsets in frames:
            lines.append('{' + v(hip) + ',{' + ','.join(v(q) for q in qs) + '},{' +
                         ','.join(v(o) for o in offsets) + '}},')
        lines.append('};')
    lines.append('inline constexpr const ImportedGoalFrame* CmuGoalData[]={' +
                 ','.join(f'CmuGoal{i}Data' for i in range(len(clips))) + '};')
    lines.append('inline constexpr unsigned CmuGoalFrames[]={' +
                 ','.join(str(len(f)) for _, f in clips) + '};')
    lines.append('inline constexpr unsigned long CmuGoalDuration[]={' +
                 ','.join(f'{(len(f) - 1) * STEP * 10}ul' for _, f in clips) + '};')
    lines.append('inline constexpr const char* CmuGoalName[]={' +
                 ','.join(f'"{n}"' for n, _ in clips) + '};')
    lines += ['}', '']
    return '\n'.join(lines)


def main():
    p = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    p.add_argument('--sources', type=Path, default=ROOT / 'project/mocap_sources/cmu')
    p.add_argument('--out', type=Path,
                   default=ROOT / 'upstream/League-Soccer-master/src/onthepitch/cmugoaldata.hpp')
    a = p.parse_args()
    clips, report = [], []
    for name, take, start, end, turn, lean in CLIPS:
        motion = m.load_bvh(a.sources / f'{take}.bvh')
        t0 = 1 / motion.fps  # frame 0 of a CMU take is its T-pose
        raw = captured_frames(motion, t0 + start, t0 + end, None)
        if turn:
            r = rotate_z(np.radians(turn))
            raw = [(r @ root, [r @ local[0]] + local[1:]) for root, local in raw]
        if lean:
            raw = upright(raw, lean)
        frames, locked = to_goal_frames(human_tempo(raw))
        clips.append((name, frames))
        hips = np.array([h for h, _, _ in frames])
        report.append({'name': name, 'take': take, 'source_s': [start, end], 'turn_deg': turn,
                       'locked_foot_frames': locked,
                       'frames': len(frames), 'duration_ms': (len(frames) - 1) * STEP * 10,
                       'pelvis_min_max': [round(float(hips[:, 2].min()), 3), round(float(hips[:, 2].max()), 3)],
                       'travel_m': round(float(np.linalg.norm(hips[-1, :2] - hips[0, :2])), 2)})
    a.out.write_text(header(clips), encoding='utf-8')
    print(json.dumps(report, indent=1))


if __name__ == '__main__':
    main()
