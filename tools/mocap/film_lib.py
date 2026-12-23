"""Performances of whole scenes from captured motion (2027.57): the library of film_scenes.py.

The clips of the engine are chosen and steered by its physics; close to a lens that reads as a robot.
A film scene is planned the other way round: every actor is a chain of real takes of the CMU
database laid along a planned path. This file has the building blocks, all vectorised:

  Take      a retargeted take (13 engine bones, 100 poses a second), cached on disk
  Gait      full gait cycles cut from walk / jog / run / sprint takes, blended by speed
  Path      a smooth path through timed places
  Actor     run / clip pieces cross-faded where the poses fit, eyes, foot contacts
  lock_feet the boot that stands on the turf stays exactly where it is (two-bone leg IK)

Convention of the engine: x right, y forward is -y for a rest pose, z up, metres; `root` is the
offset of the pelvis from its rest place (0, 0, .96).
UFG_MODIFIED_NOTICE: UFG Football 2027 animation tooling, 2026-12-22.
"""
import math
import struct
import sys
from pathlib import Path as File

import numpy as np

sys.path.insert(0, str(File(__file__).resolve().parent))
import ufg_mocap as m  # noqa: E402

RATE = 100
BONES = 13
PARENT = m.PARENT
OFFSETS = np.array(m.OFFSETS, float)
PELVIS = m.PELVIS_HEIGHT
BALL = np.array([0., -.13, -.065])  # the ball of the foot in the frame of the ankle
TOE = np.array([0., -.17, -.06])
HAND = np.array([0., 0., -.285])
LEGS = ((7, 9, 11), (8, 10, 12))
ARMS = ((3, 5), (4, 6))
FRONT = np.array([0., -1., 0.])
UP = np.array([0., 0., 1.])


# ---- quaternions as [..., 4] arrays (x, y, z, w) -----------------------------------------------
def qmul(a, b):
    ax, ay, az, aw = np.moveaxis(np.asarray(a, float), -1, 0)
    bx, by, bz, bw = np.moveaxis(np.asarray(b, float), -1, 0)
    return np.stack([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz], -1)


def qinv(q):
    return np.asarray(q, float) * np.array([-1., -1., -1., 1.])


def qrot(q, v):
    q, v = np.asarray(q, float), np.asarray(v, float)
    u, w = q[..., :3], q[..., 3:]
    t = 2 * np.cross(u, np.broadcast_to(v, np.broadcast_shapes(u.shape, v.shape)))
    return v + w * t + np.cross(u, t)


def qaxis(axis, angle):
    axis = np.asarray(axis, float)
    axis = axis / np.maximum(np.linalg.norm(axis, axis=-1, keepdims=True), 1e-9)
    half = np.asarray(angle, float)[..., None] * .5
    return np.concatenate([np.broadcast_to(axis, half.shape[:-1] + (3,)) * np.sin(half), np.cos(half)], -1)


def qnorm(q):
    return q / np.maximum(np.linalg.norm(q, axis=-1, keepdims=True), 1e-9)


def qbetween(a, b):
    a = a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-9)
    b = b / np.maximum(np.linalg.norm(b, axis=-1, keepdims=True), 1e-9)
    w = 1 + (a * b).sum(-1, keepdims=True)
    v = np.cross(a, b)
    flat = w[..., 0] < 1e-4
    q = np.concatenate([v, w], -1)
    if np.any(flat):
        q[flat] = np.array([1., 0, 0, 0])
    return qnorm(q)


def qmatrix(M):
    """Rotation matrices [n, 3, 3] as quaternions, by the safest of the four ways."""
    t = np.stack([M[:, 0, 0] - M[:, 1, 1] - M[:, 2, 2], -M[:, 0, 0] + M[:, 1, 1] - M[:, 2, 2],
                  -M[:, 0, 0] - M[:, 1, 1] + M[:, 2, 2], M[:, 0, 0] + M[:, 1, 1] + M[:, 2, 2]], 1)
    k = np.argmax(t, 1)
    q = np.zeros((len(M), 4))
    a, b, c = M[:, 2, 1] - M[:, 1, 2], M[:, 0, 2] - M[:, 2, 0], M[:, 1, 0] - M[:, 0, 1]
    d, e, g = M[:, 1, 0] + M[:, 0, 1], M[:, 0, 2] + M[:, 2, 0], M[:, 2, 1] + M[:, 1, 2]
    for i, parts in enumerate(((1 + t[:, 0], d, e, a), (d, 1 + t[:, 1], g, b), (e, g, 1 + t[:, 2], c), (a, b, c, 1 + t[:, 3]))):
        here = k == i
        q[here] = np.stack(parts, 1)[here]
    return qnorm(q)


def qlerp(a, b, w):
    """Shortest normalised blend, `w` broadcast over the poses."""
    dot = (a * b).sum(-1, keepdims=True)
    b = np.where(dot < 0, -b, b)
    w = np.asarray(w, float)
    while w.ndim < a.ndim:
        w = w[..., None]
    return qnorm(a * (1 - w) + b * w)


def qpow(q, w):
    """A part of the rotation."""
    return qlerp(np.broadcast_to(np.array([0., 0, 0, 1]), q.shape), q, w)


def continuous(q):
    q = q.copy()
    for i in range(1, len(q)):
        flip = (q[i] * q[i - 1]).sum(-1) < 0
        q[i][flip] *= -1
    return q


def smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def gaussian(values, sigma):
    if sigma <= 0:
        return values
    n = int(math.ceil(sigma * 3))
    k = np.exp(-.5 * (np.arange(-n, n + 1) / sigma) ** 2)
    k /= k.sum()
    v = np.asarray(values, float)
    padded = np.concatenate([np.repeat(v[:1], n, 0), v, np.repeat(v[-1:], n, 0)])
    shape = padded.shape
    flat = padded.reshape(shape[0], -1)
    out = np.stack([np.convolve(flat[:, c], k, 'valid') for c in range(flat.shape[1])], 1)
    return out.reshape((len(v),) + shape[1:])


def steady(path, sigma):
    """A smoothed path that keeps its speed at both ends."""
    n = int(math.ceil(sigma * 3))
    k = np.arange(1, n + 1)[:, None]
    m = min(len(path) - 1, 6)
    a, b = (path[m] - path[0]) / m, (path[-1] - path[-1 - m]) / m
    return gaussian(np.concatenate([path[0] - a * k[::-1], path, path[-1] + b * k]), sigma)[n:-n]


# ---- pose sequences ---------------------------------------------------------------------------
class Shape:
    """How the game draws a man (2027.57.3). The skeleton is one for all, of 1.92 m. Everybody is drawn
    in his own height, made smaller about the place he stands on (`tall`, HumanoidBase::zMultiplier),
    and the trunk, the shoulders and the arms hang on the joints of his own model (`bind`,
    ApplyDonorUpperRig): shoulders five centimetres wider and ten lower than those of the skeleton. The
    legs keep the joints of the skeleton. What happens between two men or between a man and the ball is
    measured on the drawn body - reckoned on the skeleton, a hand ended ten centimetres off or in it.
    `palm`: from the elbow to the middle of the palm of each arm."""

    def __init__(self, tall=1., bind=None, palm=(.445, .445)):
        rest = np.zeros((BONES, 3))
        for b, p in enumerate(PARENT):
            rest[b] = [0, 0, PELVIS] if p < 0 else rest[p] + OFFSETS[b]
        self.tall, self.offsets, self.bind = tall, OFFSETS.copy(), rest
        self.palm = [np.array([0., 0., -x]) for x in palm]
        if bind is not None:
            self.bind = np.concatenate([bind[:7], rest[7:]]).astype(float)
            for b in range(1, 7):
                self.offsets[b] = self.bind[b] - self.bind[PARENT[b]]


class Seq:
    """root [n, 3], q [n, 13, 4], contact [n, 2] (how firmly left / right stand, 0..1).

    `shape`: how the man is drawn whose poses these are; until grow() that is the skeleton itself."""
    shape = Shape()

    def __init__(self, root, q, contact=None):
        self.root = np.asarray(root, float)
        self.q = np.asarray(q, float)
        self.contact = np.zeros((len(self.root), 2)) if contact is None else np.asarray(contact, float)

    def __len__(self):
        return len(self.root)

    def __getitem__(self, s):
        return self.like(Seq(self.root[s], self.q[s], self.contact[s]))

    def like(self, other):
        other.shape = self.shape
        return other

    def copy(self):
        return self.like(Seq(self.root.copy(), self.q.copy(), self.contact.copy()))

    def grow(self, shape):
        """From the ground of the skeleton to that of the scene: a man who is drawn smaller makes
        smaller steps, and his boots stand still on the turf all the same."""
        self.root[:, :2] *= shape.tall / self.shape.tall
        self.shape = shape
        return self

    def drawn(self):
        """The joints where the game draws them."""
        pos, world = self.fk(self.shape.offsets)
        if self.shape.tall != 1.:
            foot = np.concatenate([self.root[:, :2], np.zeros((len(self), 1))], 1)[:, None]
            pos = foot + (pos - foot) * self.shape.tall
        return pos, world

    def fk(self, offsets=OFFSETS):
        n = len(self)
        pos, world = np.zeros((n, BONES, 3)), np.zeros((n, BONES, 4))
        for b, p in enumerate(PARENT):
            if p < 0:
                pos[:, b] = self.root + np.array([0, 0, PELVIS])
                world[:, b] = self.q[:, b]
            else:
                world[:, b] = qmul(world[:, p], self.q[:, b])
                pos[:, b] = pos[:, p] + qrot(world[:, p], offsets[b])
        return pos, world

    def sole(self):
        """The balls of both feet [n, 2, 3]."""
        pos, world = self.drawn()
        return np.stack([pos[:, a] + qrot(world[:, a], BALL) * self.shape.tall for _, _, a in LEGS], 1)

    def turned(self, yaw, about=(0, 0), to=None):
        """Turned by `yaw` about a place of the ground, which then goes `to` another."""
        r = qaxis(UP, np.array(float(yaw)))
        out = self.copy()
        a = np.array([about[0], about[1], 0.])
        b = a if to is None else np.array([to[0], to[1], 0.])
        out.root = qrot(r, self.root - a) + b
        out.q[:, 0] = qmul(np.broadcast_to(r, (len(self), 4)), self.q[:, 0])
        return out

    def at(self, times):
        """Sampled at fractional frames."""
        x = np.clip(np.asarray(times, float), 0, len(self) - 1)
        i = np.minimum(x.astype(int), max(0, len(self) - 2))
        j = np.minimum(i + 1, len(self) - 1)
        w = x - i
        return self.like(Seq(self.root[i] * (1 - w[:, None]) + self.root[j] * w[:, None],
                             qlerp(self.q[i], self.q[j], w), self.contact[i] * (1 - w[:, None]) + self.contact[j] * w[:, None]))


def mix(a, b, w):
    w = np.asarray(w, float)
    return Seq(a.root * (1 - w[:, None]) + b.root * w[:, None], qlerp(a.q, b.q, w),
               a.contact * (1 - w[:, None]) + b.contact * w[:, None])


def heading(q):
    """Where the pelvis faces on the ground, radians (0 = +x)."""
    f = qrot(q, FRONT)
    return np.unwrap(np.arctan2(f[..., 1], f[..., 0]))


def contacts(seq, high=.045, fast=.75):
    """Which foot stands: its ball is low and still."""
    sole = seq.sole()
    out = np.zeros((len(seq), 2))
    for side in range(2):
        z = sole[:, side, 2]
        floor = np.percentile(z, 4)
        v = np.linalg.norm(np.gradient(gaussian(sole[:, side, :2], 1.), axis=0), axis=1) * RATE
        stand = (z < floor + high) & (v < fast)
        # gaps of a frame or two are noise
        for i in range(1, len(stand) - 1):
            if not stand[i] and stand[max(0, i - 2):i].any() and stand[i + 1:i + 3].any():
                stand[i] = True
        out[:, side] = stand
    return out


SOLE = .027  # the ball of the foot over the turf when the boot stands on it


def upright(q, rest):
    """The trunk stands as the actor's stands (2027.57.1). The bones of his spine are not laid as ours:
    in the T-pose of the files, a man bolt upright, our chest leaned back by 9..13 degrees - and with
    it every walk and every run: chest back, belly out. The lean of the T-pose is taken out of the
    pelvis and of the chest; head, arms and legs keep the directions of the actor. What a pelvis is
    tipped forward against the chest all the time is limited too: that hollow back is the skeleton of
    the file, not the man."""
    n = len(q)
    world = np.zeros_like(q)
    for b in range(BONES):
        world[:, b] = q[:, b] if PARENT[b] < 0 else qmul(world[:, PARENT[b]], q[:, b])
    side = np.array([1., 0, 0])

    def pitch(w):
        front = qrot(w[:, 0], FRONT) * np.array([1., 1, 0])
        front /= np.maximum(np.linalg.norm(front, axis=1), 1e-6)[:, None]
        return [np.arcsin(np.clip((qrot(w[:, b], UP) * front).sum(1), -1, 1)) for b in (0, 1)]
    first = np.zeros((1, BONES, 4))
    for b in range(BONES):
        first[:, b] = rest[None, b] if PARENT[b] < 0 else qmul(first[:, PARENT[b]], rest[None, b])
    back = [float(x[0]) for x in pitch(first)]
    for b in (0, 1):
        world[:, b] = qmul(world[:, b], qaxis(side, np.full(n, -back[b])))
    pelvis, chest = pitch(world)
    hollow = float(np.median(pelvis - chest))
    limit = math.radians(5.)
    if hollow > limit:
        world[:, 0] = qmul(world[:, 0], qaxis(side, np.full(n, limit - hollow)))
    out = q.copy()
    for b in range(BONES):
        out[:, b] = world[:, b] if PARENT[b] < 0 else qmul(qinv(world[:, PARENT[b]]), world[:, b])
    return out


def fitted(motion, clip):
    """The actor in the size of our player (2027.57.1). His angles alone are not enough: his thigh and
    shin, his hips and feet are not in the proportions of our skeleton, so with angles only the body
    jerked (its height hung on whichever ankle was the lower one), the boots floated over the turf and
    slid along it. Here the body follows the actor's own hips, scaled by the length of the leg, and
    each boot follows his own foot; thigh and shin are solved between the two."""
    j = m.resolve_joints(motion)
    C, _ = m.source_basis(motion, j)
    n = len(clip.root)
    at = np.arange(n) / RATE * motion.fps
    frames = np.arange(len(motion.pos))
    at = np.maximum(at, 2 / RATE * motion.fps)
    place = lambda joint: np.stack([np.interp(at, frames, (motion.pos[:, j[joint]] @ C.T)[:, c]) for c in range(3)], 1)
    rest = motion.pos[0] @ C.T  # frame 0 is the T-pose
    foot = (rest[j['l_foot'], 2] + rest[j['r_foot'], 2]) / 2
    length = sum(np.linalg.norm(rest[j[s + a]] - rest[j[s + b]]) for s in ('l_', 'r_')
                 for a, b in (('thigh', 'shin'), ('shin', 'foot'))) / 2
    scale = (np.linalg.norm(OFFSETS[9]) + np.linalg.norm(OFFSETS[11])) / length
    q = np.array([[m.matrix_to_quat(clip.local[i][b]) for b in range(BONES)] for i in range(n)])
    late = np.maximum(np.arange(n), 2)  # nothing of the T-pose gets into the first poses
    q = continuous(upright(q[late], q[0]))
    hips = (place('l_thigh') + place('r_thigh')) / 2 * scale
    floor = foot * scale - m.ANKLE_REST_HEIGHT
    root = hips - qrot(q[:, 0], np.array([0, 0, OFFSETS[7, 2]])) - np.array([0, 0, PELVIS + floor])
    start = np.array([*root[2 if n > 2 else 0, :2], 0.])
    seq = Seq(root - start, q)
    seq.root, seq.q = gaussian(seq.root, 1.6), qnorm(gaussian(seq.q, 1.6))  # marker noise
    for side, name in enumerate(('l_foot', 'r_foot')):
        # A lost marker turns a boot where no ankle can go: those moments are filled from both sides.
        bone = LEGS[side][2]
        twist = np.degrees(2 * np.arctan(q[:, bone, 2] / np.maximum(np.abs(q[:, bone, 3]), 1e-6) * np.sign(q[:, bone, 3])))
        about = qnorm(np.stack([0 * twist, 0 * twist, q[:, bone, 2], q[:, bone, 3]], 1))
        swing = qmul(q[:, bone], qinv(about))
        bend, tip = np.degrees(2 * np.arcsin(np.clip(swing[:, :2] * np.sign(swing[:, 3:]), -1, 1))).T
        bad = (bend > 26) | (bend < -58) | (np.abs(twist) > 38) | (np.abs(tip) > 32)
        if bad.any() and not bad.all():
            bad = np.convolve(bad, np.ones(5), 'same') > 0
            good = np.flatnonzero(~bad)
            i = np.clip(np.searchsorted(good, np.arange(n)), 1, len(good) - 1)
            a, b = good[i - 1], good[i]
            fill = qlerp(q[a, bone], q[b, bone], smooth((np.arange(n) - a) / np.maximum(1, b - a)))
            seq.q[:, bone] = qnorm(gaussian(continuous(np.where(bad[:, None], fill, q[:, bone])[:, None])[:, 0], 2.))
        ankle = place(name) * scale - start
        ankle[:, 2] = m.ANKLE_REST_HEIGHT + (place(name)[:, 2] - rest[j[name], 2]) * scale
        pos, world = seq.fk()
        solve_leg(seq, side, gaussian(ankle, 1.6), np.ones(n), pos, world)
    return seq


def stand_on_turf(seq):
    """Which foot stands, and the slow correction of the height that puts it on the turf. The quick
    movement of the body stays the actor's."""
    for _ in range(3):
        seq.contact = contacts(seq)
        ball = seq.sole()[:, :, 2]
        total = seq.contact.sum(1)
        good = np.flatnonzero(total > 0)
        if not len(good):
            return
        error = (seq.contact * (ball - SOLE)).sum(1)[good] / total[good]
        seq.root[:, 2] -= gaussian(np.interp(np.arange(len(seq)), good, error), 22.)


class Takes:
    def __init__(self, sources, cache):
        self.sources, self.cache = File(sources), File(cache)
        self.loaded = {}

    def __call__(self, name):
        if name in self.loaded:
            return self.loaded[name].copy()
        store = self.cache / (name + '.npz')
        if not store.exists():
            motion = m.load_any(self.sources / (name + '.bvh'))
            clip, _ = m.retarget(motion, 0., None, 1, True, None, True, 0)
            made = fitted(motion, clip)
            self.cache.mkdir(parents=True, exist_ok=True)
            np.savez_compressed(store, root=made.root.astype(np.float32), q=made.q.astype(np.float32))
        data = np.load(store)  # also the first time: the films do not depend on what was cached
        root, q = data['root'].astype(float), data['q'].astype(float)
        seq = Seq(root[2:], continuous(q)[2:])
        stand_on_turf(seq)
        self.loaded[name] = seq
        return seq.copy()

    def cut(self, name, start, end, rate=1.):
        """Seconds start..end of a take, `rate` times faster."""
        seq = self(name)
        n = int(round((end - start) * RATE / rate)) + 1
        return seq.at(start * RATE - 2 + np.arange(n) * rate)


# ---- gait -------------------------------------------------------------------------------------
def bend_way(seq, angle, a, b):
    """The course of a take bends by `angle` (rad) between the frames a and b: he runs round a corner
    and leans into it."""
    t = np.arange(len(seq))
    yaw = angle * smooth((t - a) / max(1, b - a))
    v = np.diff(seq.root[:, :2], axis=0, prepend=seq.root[:1, :2])
    c, s = np.cos(yaw), np.sin(yaw)
    v = np.stack([c * v[:, 0] - s * v[:, 1], s * v[:, 0] + c * v[:, 1]], 1)
    out = seq.copy()
    out.root[:, :2] = seq.root[0, :2] + np.cumsum(v, axis=0)
    speed = gaussian(np.linalg.norm(v, axis=1) * RATE, 8.)
    lean = np.clip(gaussian(np.gradient(yaw) * RATE, 8.) * speed * .05, -.22, .22)
    ahead = heading(seq.q[:, 0]) + yaw
    axis = np.stack([np.cos(ahead), np.sin(ahead), 0 * ahead], 1)
    out.q[:, 0] = qmul(qaxis(axis, -lean), qmul(qaxis(UP, yaw), seq.q[:, 0]))
    return out


def longer_steps(seq, factor, until, over=14):
    """The same steps, longer: up to frame `until` the body covers `factor` times the way (the boots
    follow in lock_feet)."""
    t = np.arange(len(seq))
    k = 1 + (factor - 1) * (1 - smooth((t - until) / over))
    v = np.diff(seq.root[:, :2], axis=0, prepend=seq.root[:1, :2]) * k[:, None]
    out = seq.copy()
    way = np.cumsum(v, axis=0)
    out.root[:, :2] = way - way[until] + seq.root[until, :2]
    return out


def join(one, a, b, two, c, d, over=20):
    """Where one take can go over into another: the frames i (a..b) and j (c..d) at which the bodies,
    their feet above all, are placed and move most alike while the one fades into the other."""
    weight = np.array([1, .6, .3, .3, .3, .5, .5, 1, 1, 1.5, 1.5, 3, 3])
    def told(seq):
        yaw = gaussian(heading(seq.q[:, 0]), 8.)
        pos = seq.fk()[0]
        place = np.concatenate([steady(seq.root[:, :2], 6.), np.zeros((len(seq), 1))], 1)
        p = qrot(qaxis(UP, -yaw)[:, None], pos - place[:, None])
        return p, np.gradient(p, axis=0) * RATE
    p, v = told(one)
    q, w = told(two)
    best = None
    for i in range(a, b + 1, 2):
        for j in range(c, d + 1, 2):
            k = np.arange(0, over + 1, 4)
            if i + over >= len(one) or j + over >= len(two):
                continue
            cost = ((np.linalg.norm(p[i + k] - q[j + k], axis=-1) + .05 * np.linalg.norm(v[i + k] - w[j + k], axis=-1)) * weight).sum(-1).mean()
            if best is None or cost < best[0]:
                best = (cost, i, j)
    return best


class Cycle:
    """One full gait cycle of a take, straight and in place; phase 0 = the left foot lands."""
    N = 160

    def __init__(self, seq, first, last):
        n = last - first
        s = seq[first:last + 1].copy()
        way = heading(s.q[:, 0])
        turn = way[-1] - way[0]
        path = s.root.copy()
        straight = [path[0].copy()]
        for i in range(n):
            r = qaxis(UP, np.array(-turn * i / n))
            straight.append(straight[-1] + qrot(r, path[i + 1] - path[i]))
        s.root = np.array(straight)
        s.q[:, 0] = qmul(qaxis(UP, -turn * np.arange(n + 1) / n), s.q[:, 0])
        travel = s.root[-1] - s.root[0]
        s = s.turned(-math.pi / 2 - math.atan2(travel[1], travel[0]), s.root[0, :2], (0, 0))
        travel = s.root[-1] - s.root[0]
        self.stride = float(np.linalg.norm(travel[:2]))
        self.seconds = n / RATE
        self.speed = self.stride / self.seconds
        k = np.arange(n + 1) / n
        s.root[:, :2] -= travel[None, :2] * k[:, None]
        # close the loop: both ends give in halfway, each over its own half of the cycle
        first_q, last_q = s.q[0].copy(), s.q[-1].copy()
        a, b = .5 * (1 - smooth(k / .5)), .5 * smooth((k - .5) / .5)
        s.q = qlerp(s.q, np.broadcast_to(last_q, s.q.shape), a)
        s.q = qlerp(s.q, np.broadcast_to(first_q, s.q.shape), b)
        s.root = s.root + (s.root[-1] - s.root[0])[None] * (a - b)[:, None]
        body = s.at(np.linspace(0, n, self.N + 1))
        self.body = body[:self.N]
        self.body.root[:, :2] -= self.body.root[:, :2].mean(0)
        # phase 0 is the landing of the left foot, whichever foot the cycle was cut by
        on = self.body.contact[:, 0] > .5
        land = [i for i in range(self.N) if on[i] and not on[i - 1] and not on[i - 8]]
        if land:
            r = (np.arange(self.N) + land[0]) % self.N
            self.body = Seq(self.body.root[r], self.body.q[r], self.body.contact[r])

    def sample(self, phase):
        x = np.mod(phase, 1.) * self.N
        i = x.astype(int) % self.N
        j = (i + 1) % self.N
        w = x - np.floor(x)
        b = self.body
        return Seq(b.root[i] * (1 - w[:, None]) + b.root[j] * w[:, None], qlerp(b.q[i], b.q[j], w),
                   np.where(w[:, None] < .5, b.contact[i], b.contact[j]))


def strikes(seq, side=0):
    """Frames where the foot lands."""
    c = seq.contact[:, side] > .5
    return [i for i in range(1, len(c)) if c[i] and not c[max(0, i - 6):i].any()]


def best_cycle(seq, shortest=.5, longest=1.45, window=None, side=0):
    """The cycle whose ends fit best, from the landings of one foot."""
    marks = strikes(seq, side)
    if window:
        marks = [i for i in marks if window[0] * RATE <= i <= window[1] * RATE]
    best = None
    pos, _ = seq.fk()
    rel = pos - pos[:, :1]
    for a in marks:
        for b in marks:
            if shortest * RATE <= b - a <= longest * RATE:
                turn = heading(seq.q[[a, b], 0])
                r = qaxis(UP, np.array(turn[0] - turn[1]))
                error = np.linalg.norm(qrot(r, rel[b]) - rel[a], axis=-1).mean()
                if best is None or error < best[0]:
                    best = (error, a, b)
    if not best:
        raise SystemExit('no gait cycle, strikes at %s' % marks)
    return Cycle(seq, best[1], best[2]), best


class Gait:
    """Cycles sorted by speed; between two of them the poses are blended at the same phase."""

    def __init__(self, cycles):
        self.cycles = sorted(cycles, key=lambda c: c.speed)
        self.speeds = np.array([c.speed for c in self.cycles])

    def weights(self, speed):
        # Never beyond the fastest take: a pose nobody has made is a puppet's (2027.57.1).
        v = np.clip(speed, self.speeds[0], self.speeds[-1])
        i = np.clip(np.searchsorted(self.speeds, v) - 1, 0, max(0, len(self.speeds) - 2))
        if len(self.speeds) == 1:
            return i, np.zeros_like(v)
        return i, (v - self.speeds[i]) / (self.speeds[i + 1] - self.speeds[i])

    def stride(self, speed):
        i, w = self.weights(speed)
        length = np.array([c.stride for c in self.cycles])
        j = np.minimum(i + 1, len(length) - 1)
        out = length[i] * (1 - w) + length[j] * w
        top = np.maximum(np.asarray(speed, float) / self.speeds[-1], 1.)
        out = out * top ** .55  # a sprinter flies further between two steps
        slow = np.asarray(speed) < self.speeds[0]  # shorter steps below the slowest cycle
        return np.where(slow, out * np.clip(np.asarray(speed) / self.speeds[0], .35, 1) ** .5, out)

    def pose(self, phase, speed):
        i, w = self.weights(speed)
        out = None
        for k in range(len(self.cycles)):
            use = (i == k)
            if not use.any():
                continue
            a = self.cycles[k].sample(phase)
            b = self.cycles[min(k + 1, len(self.cycles) - 1)].sample(phase)
            part = mix(a, b, w)
            if out is None:
                out = part
            else:
                out.root[use], out.q[use], out.contact[use] = part.root[use], part.q[use], part.contact[use]
        # The faster he runs, the shorter a foot is on the ground.
        fast = np.maximum(np.asarray(speed, float) / self.speeds[-1], 1.)
        if (fast > 1.02).any():
            for side in range(2):
                shift = .5 * (1 - 1 / fast) * .16
                for d in (-1, 1):
                    other = np.mod(phase + d * shift, 1.)
                    i = np.clip(np.searchsorted(self.speeds, 99) - 1, 0, len(self.cycles) - 1)
                    on = self.cycles[i].body.contact[(other * Cycle.N).astype(int) % Cycle.N, side]
                    out.contact[:, side] = np.minimum(out.contact[:, side], np.where(fast > 1.02, on, 1))
        return out


# ---- paths ------------------------------------------------------------------------------------
def spline(ts, ys, v0=None, v1=None):
    """Cubic spline through (ts, ys), clamped where an end velocity is given."""
    ts, ys = np.asarray(ts, float), np.asarray(ys, float)
    n = len(ts)
    h = np.diff(ts)
    A, r = np.zeros((n, n)), np.zeros((n,) + ys.shape[1:])
    for i in range(1, n - 1):
        A[i, i - 1], A[i, i], A[i, i + 1] = 1 / h[i - 1], 2 * (1 / h[i - 1] + 1 / h[i]), 1 / h[i]
        r[i] = 3 * ((ys[i] - ys[i - 1]) / h[i - 1] ** 2 + (ys[i + 1] - ys[i]) / h[i] ** 2)
    if v0 is None:
        A[0, 0], A[0, 1] = 2 / h[0], 1 / h[0]
        r[0] = 3 * (ys[1] - ys[0]) / h[0] ** 2
    else:
        A[0, 0], r[0] = 1, v0
    if v1 is None:
        A[-1, -1], A[-1, -2] = 2 / h[-1], 1 / h[-1]
        r[-1] = 3 * (ys[-1] - ys[-2]) / h[-1] ** 2
    else:
        A[-1, -1], r[-1] = 1, v1
    d = np.linalg.solve(A, r)

    def value(t):
        t = np.asarray(t, float)
        i = np.clip(np.searchsorted(ts, t) - 1, 0, n - 2)
        u = (t - ts[i]) / h[i]
        u, H = u[..., None], h[i][..., None]
        return ((1 + 2 * u) * (1 - u) ** 2 * ys[i] + u * (1 - u) ** 2 * H * d[i] +
                u * u * (3 - 2 * u) * ys[i + 1] + u * u * (u - 1) * H * d[i + 1])
    return value


# ---- the actor --------------------------------------------------------------------------------
class Actor:
    """Pieces on the clock of the scene: [(first frame, Seq in the world)], cross-faded."""

    def __init__(self, gait):
        self.gait = gait
        self.pieces = []

    def clip(self, seq, start, fade=.16):
        """A take laid at `start` seconds, already in its place."""
        self.pieces.append([int(round(start * RATE)), seq, int(round(fade * RATE)), 'clip'])
        return self

    def run(self, start, end, way=(), fade=.18, phase=None, v0=None, v1=None, face=None, timed=None):
        """From one piece to the next along the places `way` [(x, y)]: the course is smooth, and so
        is the speed - from the speed of the piece before (or `v0`) to that of the piece after (or
        `v1`), with whatever it takes in between to be there in time. `timed` [(second, x, y)]: where he
        is at what time, with sprints, brakes and turns; then nothing else counts."""
        self.pieces.append([int(round(start * RATE)), None, int(round(fade * RATE)), 'run',
                            dict(end=int(round(end * RATE)), way=[tuple(p) for p in way], phase=phase,
                                 v0=v0, v1=v1, face=face, timed=timed)])
        return self

    def _fit(self, seq, k, speed):
        """The phase of the gait that looks most like pose k of a clip."""
        phases = np.arange(0, 1, 1 / 80)
        v = np.full(len(phases), speed)
        g = self.gait.pose(phases, v)
        gp, _ = g.fk()
        gp = gp - gp[:, :1]
        ahead = self.gait.pose(phases + .02, v).fk()[0]
        gv = (ahead - ahead[:, :1] - gp) / .02 * (speed / max(.3, float(self.gait.stride(np.array(speed)))))
        s = seq[max(0, k - 2):k + 3]
        yaw = heading(seq.q[k:k + 1, 0])[0]
        move = seq.root[min(len(seq) - 1, k + 8), :2] - seq.root[max(0, k - 8), :2]
        if np.linalg.norm(move) > .05:
            yaw = math.atan2(move[1], move[0])
        s = s.turned(-math.pi / 2 - yaw)
        p = s.fk()[0]
        p = p - p[:, :1]
        mid = min(len(p) - 1, 2)
        pv = (p[-1] - p[0]) * RATE / max(1, len(p) - 1)
        weight = np.array([1, .6, .4, .5, .5, .8, .8, 1, 1, 1.4, 1.4, 2, 2])
        cost = (np.linalg.norm(gp - p[mid], axis=-1) * weight).sum(-1) + \
            .07 * (np.linalg.norm(gv - pv, axis=-1) * weight).sum(-1)
        return phases[int(np.argmin(cost))]

    def build(self, begin, end):
        first, last = int(round(begin * RATE)), int(round(end * RATE))
        self.pieces.sort(key=lambda p: p[0])
        made = []
        for index, piece in enumerate(self.pieces):
            if piece[3] == 'clip':
                made.append((piece[0], piece[1], piece[2]))
                continue
            o = piece[4]
            before = self.pieces[index - 1] if index else None
            after = self.pieces[index + 1] if index + 1 < len(self.pieces) else None
            a, b = piece[0], o['end']
            frames = np.arange(a, b + 1)
            lead = tail = None
            knots, t_from, t_to, from_v, to_v = list(o['way']), a, b, None, None
            if before is not None:  # over the fade the run follows the end of the clip
                s0, clip = before[0], before[1]
                over = min(s0 + len(clip) - 1, a + piece[2]) - s0
                lead = steady(clip.root[:, :2], 9.)
                from_v = (lead[over] - lead[max(0, over - 8)]) * RATE / min(8, max(1, over))
                knots, t_from = [tuple(lead[over])] + knots, s0 + over
            if after is not None:
                tail = steady(after[1].root[:, :2], 9.)
                to_v = (tail[min(len(tail) - 1, 8)] - tail[0]) * RATE / 8
                knots, t_to = knots + [tuple(tail[0])], after[0]
            knots = np.array(knots, float)
            gaps = np.maximum(np.linalg.norm(np.diff(knots, axis=0), axis=1), .2)
            u = np.concatenate([[0.], np.cumsum(gaps)])
            unit = lambda v: None if v is None or np.linalg.norm(v) < .25 else v / np.linalg.norm(v)
            course = spline(u, knots, unit(from_v), unit(to_v))
            fine = course(np.linspace(0, u[-1], 1200))
            length = np.concatenate([[0.], np.cumsum(np.linalg.norm(np.diff(fine, axis=0), axis=1))])
            total, T = length[-1], (t_to - t_from) / RATE
            mean = total / T
            v_in = np.linalg.norm(from_v) if from_v is not None else o['v0'] if o['v0'] is not None else mean
            v_out = np.linalg.norm(to_v) if to_v is not None else o['v1'] if o['v1'] is not None else mean
            # speed: from v_in to v_out over .9 s at each end, at one pace in between
            x = np.linspace(0, T, max(2, t_to - t_from + 1))
            e = min(.9, T * .45)
            wi, wo = 1 - smooth(x / e), 1 - smooth((T - x) / e)
            wm = np.clip(1 - wi - wo, 0, 1)
            pace = max(0., (total - np.trapezoid(wi * v_in + wo * v_out, x)) / np.trapezoid(wm, x))
            v = wi * v_in + wo * v_out + wm * pace
            travel = np.concatenate([[0.], np.cumsum((v[1:] + v[:-1]) / 2) * (x[1] - x[0])])
            travel *= total / travel[-1]
            self.paces = getattr(self, 'paces', []) + ['%.1f>%.1f>%.1f' % (v_in, pace, v_out)]
            at = np.stack([np.interp(travel, length, fine[:, c]) for c in range(2)], 1)
            if o['timed'] is not None:
                plan = np.array(o['timed'], float)
                at = gaussian(spline(plan[:, 0], plan[:, 1:])(np.clip(frames / RATE, plan[0, 0], plan[-1, 0])), 12.)
            pos = np.zeros((len(frames), 2))
            middle = (frames >= t_from) & (frames <= t_to)
            pos[middle] = at[frames[middle] - t_from]
            if lead is not None:
                early = frames < t_from
                pos[early] = lead[np.clip(frames[early] - before[0], 0, len(lead) - 1)]
            if tail is not None:
                late = frames > t_to
                pos[late] = tail[np.clip(frames[late] - after[0], 0, len(tail) - 1)]
            pos = np.concatenate([pos[:1] * 2 - pos[12:0:-1], pos, pos[-1:] * 2 - pos[-2:-14:-1]])
            pos = gaussian(pos, 4.)[12:-12]
            vel = np.gradient(pos, axis=0) * RATE
            speed = gaussian(np.linalg.norm(vel, axis=1), 6.)
            yaw = np.unwrap(np.arctan2(vel[:, 1], vel[:, 0]))
            slow = speed < .35  # standing: keep the last direction
            if slow.any() and not slow.all():
                good = np.flatnonzero(~slow)
                yaw = np.interp(np.arange(len(yaw)), good, yaw[good])
            yaw = gaussian(yaw, 7.)
            rate = speed / np.maximum(self.gait.stride(speed), .25) / RATE
            advance = np.concatenate([[0.], np.cumsum(rate[:-1])])
            start_phase = end_phase = None
            if before is not None:
                k = min(len(before[1]) - 1, a + piece[2] // 2 - before[0])
                i = a + piece[2] // 2 - a
                start_phase = (i, self._fit(before[1], k, float(np.clip(speed[i], self.gait.speeds[0], 9))))
            if after is not None:
                i = min(len(frames) - 1, after[0] + after[2] // 2 - a)
                k = min(len(after[1]) - 1, a + i - after[0])
                end_phase = (i, self._fit(after[1], k, float(np.clip(speed[i], self.gait.speeds[0], 9))))
            if o['phase'] is not None:
                fixed = (int(round((o['phase'][0]) * RATE)) - a, o['phase'][1])
                if end_phase is None:
                    end_phase = fixed
                elif start_phase is None:
                    start_phase = fixed
            if start_phase and end_phase and end_phase[0] > start_phase[0]:
                got = advance[end_phase[0]] - advance[start_phase[0]]
                want = (end_phase[1] - start_phase[1]) % 1.
                want += round(got - want)
                if want <= 0:
                    want += 1
                stretch = want / max(got, 1e-3)
                self.stretch = getattr(self, 'stretch', []) + [round(stretch, 2)]
                phase = start_phase[1] + (advance - advance[start_phase[0]]) * stretch
            elif end_phase:
                phase = end_phase[1] + advance - advance[end_phase[0]]
            elif start_phase:
                phase = start_phase[1] + advance - advance[start_phase[0]]
            else:
                phase = advance
            s = self.gait.pose(phase, speed)
            facing = yaw.copy()
            if o['face'] is not None:
                facing = o['face'](frames / RATE, pos, yaw)
            turn = qaxis(UP, facing + math.pi / 2)
            # into the acceleration, and into the bend
            acc = gaussian(np.gradient(speed) * RATE, 9.)
            bend = gaussian(np.gradient(yaw) * RATE * speed, 9.)
            pitch, roll = np.clip(acc * .020, -.10, .13), np.clip(bend * .045, -.24, .24)
            tilt = qmul(qaxis(np.array([1., 0, 0]), pitch), qaxis(np.array([0., 1., 0]), roll))
            s.root = qrot(turn, qrot(tilt, s.root + np.array([0, 0, PELVIS]))) - np.array([0, 0, PELVIS])
            s.root[:, :2] += pos
            s.q[:, 0] = qmul(turn, qmul(tilt, s.q[:, 0]))
            made.append((a, s, piece[2]))
        # one film out of the pieces
        n = last - first + 1
        frames = np.arange(first, last + 1)
        out = None
        for start, s, fade in made:
            here = s.at(np.clip(frames - start, 0, len(s) - 1))
            if out is None:
                out = here
                continue
            w = smooth((frames - start) / max(1, fade))
            out = mix(out, here, w)
        self.film = out
        return out


# ---- bodies on the turf ---------------------------------------------------------------------------
def soft_reach(d, full, start=.97, most=.998):
    """How far a leg reaches: near its full length the knee gives less and less, it never snaps
    straight."""
    a, b = full * start, full * (most - start)
    return np.where(d > a, a + b * (1 - np.exp(-np.maximum(0, d - a) / b)), d)


def solve_leg(seq, side, target, use, pos=None, world=None):
    """The ankle of one leg goes to target [n, 3] where use > 0; the knee keeps its plane."""
    thigh, knee, ankle = LEGS[side]
    if pos is None:
        pos, world = seq.fk()
    H, K, A = pos[:, thigh], pos[:, knee], pos[:, ankle]
    l1, l2 = np.linalg.norm(K - H, axis=1), np.linalg.norm(A - K, axis=1)
    target = A + (target - A) * use[:, None]
    to = target - H
    d = np.maximum(soft_reach(np.linalg.norm(to, axis=1), l1 + l2), np.abs(l1 - l2) + 1e-3)
    n = to / np.maximum(np.linalg.norm(to, axis=1), 1e-9)[:, None]
    pole = (K - H) - n * ((K - H) * n).sum(1, keepdims=True)
    # Where a knee folds to: the front of the thigh and of the body. (It used to be asked of the toes as
    # well; behind a runner they point backwards, and the knee turned over within a frame.)
    front = qrot(world[:, thigh], FRONT) + .5 * qrot(world[:, 0], FRONT)
    front -= n * (front * n).sum(1, keepdims=True)
    front /= np.maximum(np.linalg.norm(front, axis=1), 1e-9)[:, None]
    # A straight (or, in a take, an over-stretched) knee has no way of its own: it folds to the front.
    own = smooth((pole * front).sum(1) / .05)[:, None]
    pole = pole / np.maximum(np.linalg.norm(pole, axis=1), 1e-4)[:, None] * own + front * (1 - own)
    pole /= np.maximum(np.linalg.norm(pole, axis=1), 1e-9)[:, None]
    along = (l1 ** 2 - l2 ** 2 + d ** 2) / (2 * d)
    K2 = H + n * along[:, None] + pole * np.sqrt(np.maximum(0, l1 ** 2 - along ** 2))[:, None]
    thigh_world = qmul(qbetween(K - H, K2 - H), world[:, thigh])
    knee_world = qmul(thigh_world, seq.q[:, knee])
    A2 = K2 + qrot(knee_world, OFFSETS[ankle])
    knee_world = qmul(qbetween(A2 - K2, H + n * d[:, None] - K2), knee_world)
    seq.q[:, thigh] = qmul(qinv(world[:, PARENT[thigh]]), thigh_world)
    seq.q[:, knee] = qmul(qinv(thigh_world), knee_world)
    seq.q[:, ankle] = qmul(qinv(knee_world), world[:, ankle])


def limb(down, back):
    """The frame of a bone that points along `down` and whose elbow side is `back` (both [n, 3])."""
    z = -down / np.maximum(np.linalg.norm(down, axis=1), 1e-9)[:, None]
    y = back - z * (back * z).sum(1, keepdims=True)
    y /= np.maximum(np.linalg.norm(y, axis=1), 1e-9)[:, None]
    return qmatrix(np.stack([np.cross(y, z), y, z], 2))


def hinged(down, axis):
    """The frame of a bone that points along `down` and turns round the hinge `axis`. Unlike limb() it
    has no blind side: a forearm bent past a right angle keeps its palm where it was."""
    z = -down / np.maximum(np.linalg.norm(down, axis=1), 1e-9)[:, None]
    return qmatrix(np.stack([axis, np.cross(z, axis), z], 2))


def solve_arm(seq, side, target, use, pole=None, hand=HAND, twist=0.):
    """The hand goes to target [n, 3]; `pole` [n, 3]: where the elbow points (nothing: out, back and
    down, as an elbow does). The elbow is a hinge, so both bones of the led arm lie in one plane. The
    arm of the take and the led arm are blended joint by joint: the hand swings on an arc round its
    shoulder, as a hand does, and there is one way round for the whole movement. `hand`: what goes to
    the target (the wrist; the middle of the palm of who holds somebody), `twist`: the palm turned
    down (radians)."""
    shoulder, elbow = ARMS[side]
    shape = seq.shape
    pos, world = seq.fk(shape.offsets)
    chest = world[:, PARENT[shoulder]]
    H = pos[:, shoulder]
    l1, l2 = np.linalg.norm(shape.offsets[elbow]), np.linalg.norm(hand)
    if pole is None:
        pole = qrot(chest, np.array([.6 if side == 0 else -.6, .6, -.5]))
    if shape.tall != 1.:
        foot = seq.root * [1, 1, 0]
        target = foot + (target - foot) / shape.tall
    to = target - H
    d = np.clip(np.linalg.norm(to, axis=1), abs(l1 - l2) + .06, (l1 + l2) * .995)
    n = to / np.maximum(np.linalg.norm(to, axis=1), 1e-9)[:, None]
    out = pole - n * (pole * n).sum(1, keepdims=True)
    out /= np.maximum(np.linalg.norm(out, axis=1), 1e-6)[:, None]
    along = (l1 ** 2 - l2 ** 2 + d ** 2) / (2 * d)
    K = n * along[:, None] + out * np.sqrt(np.maximum(0, l1 ** 2 - along ** 2))[:, None]
    A = n * d[:, None]
    tilt = qbetween(shape.offsets[elbow], np.array([0., 0., -1.]))
    upper = qmul(limb(K, out), tilt)
    lower = hinged(A - K, np.cross(n, out))
    if twist:
        lower = qmul(lower, qaxis(UP, np.array(float(twist) * (-1 if side == 0 else 1))))
    led = {shoulder: qmul(qinv(chest), upper), elbow: qmul(qinv(upper), lower)}
    w = np.asarray(use, float)[:, None]
    for bone, goal in led.items():
        way = continuous(qmul(qinv(seq.q[:, bone]), goal))
        if (way[:, 3:] * w).sum() < 0:
            way = -way
        seq.q[:, bone] = qmul(seq.q[:, bone], qnorm(way * w + np.array([0, 0, 0, 1.]) * (1 - w)))


def calm(seq, sigma=1.8):
    """Muscles do not jump: what is left of the seams of all corrections goes out of the arms and the
    head; the legs keep every step."""
    q = continuous(seq.q)
    for b in (2, 3, 4, 5, 6):
        seq.q[:, b] = qnorm(gaussian(q[:, b], sigma))
    return seq


def lock_feet(seq, ease=11, lift=True):
    """The foot that stands does not move; nothing goes through the turf. Where a standing leg would
    have to stretch to its full length for it, the body comes down a little instead: a knee that snaps
    straight is what makes a figure look like a puppet. Returns the longest correction (m): a large
    one means the plan of the path does not fit the steps."""
    longest = 0.
    pos, world = seq.fk()
    n = len(seq)
    goals, held = [], []
    for side in range(2):
        ankle = LEGS[side][2]
        ball = pos[:, ankle] + qrot(world[:, ankle], BALL)
        stand = seq.contact[:, side] > .5
        offset, use = np.zeros((n, 3)), np.zeros(n)
        i, left = 0, -99
        while i < n:
            if not stand[i]:
                i += 1
                continue
            j = i
            while j + 1 < n and stand[j + 1]:
                j += 1
            # Where two gaits meet, one of them may call a foot that is already on its way a standing
            # one: nobody lifts a foot and puts it down a step further in a tenth of a second.
            again = i - left < 13 and np.linalg.norm(ball[min(j, i + 2), :2] - ball[max(0, left), :2]) > .10
            if j - i >= 3 and not again:
                left = j
                k = np.arange(i, j + 1)
                middle = ball[i + (j - i) // 4:j + 1 - (j - i) // 4]
                anchor = np.array([*middle[:, :2].mean(0), 0.])
                a, b = max(0, i - ease), min(n - 1, j + ease)
                frames = np.arange(a, b + 1)
                w = np.ones(len(frames))
                w = np.where(frames < i, smooth((frames - a) / max(1, i - a)), w)
                w = np.where(frames > j, smooth((b - frames) / max(1, b - j)), w)
                near = np.clip(frames, i, j)
                move = anchor[None, :] - ball[near]
                move[:, 2] = np.clip(SOLE - ball[near, 2], -.05, .05) * min(1., (j - i) / 12.)
                stronger = w > use[frames]
                offset[frames[stronger]] = move[stronger]
                use[frames] = np.maximum(use[frames], w)
                longest = max(longest, float(np.linalg.norm(move[:, :2][(frames >= i) & (frames <= j)], axis=1).max()))
            i = j + 1
        target = pos[:, ankle] + gaussian(offset * use[:, None], 1.5)
        if lift:  # the sole on the turf, never in it
            sole = np.minimum(ball[:, 2], pos[:, ankle, 2] + qrot(world[:, ankle], TOE)[:, 2]) + target[:, 2] - pos[:, ankle, 2]
            target[:, 2] += gaussian(np.maximum(0, .024 - sole), 1.5)
            target[:, 2] += np.maximum(0, .088 - target[:, 2])
        goals.append(target)
        held.append(use)
    down = np.zeros(n)
    for side in range(2):
        thigh, knee, ankle = LEGS[side]
        full = np.linalg.norm(OFFSETS[knee]) + np.linalg.norm(OFFSETS[ankle])
        d = goals[side] - pos[:, thigh]
        room = np.sqrt(np.maximum((full * .972) ** 2 - (d[:, :2] ** 2).sum(1), 0))
        down = np.maximum(down, np.clip(-d[:, 2] - room, 0, .07) * held[side])
    if down.max() > 0:
        wide = np.max([np.roll(down, k) for k in range(-4, 5)], axis=0)
        seq.root[:, 2] -= gaussian(wide, 4.)
        pos, world = seq.fk()
    for side in range(2):
        solve_leg(seq, side, goals[side], np.ones(n), pos, world)
    return longest


def step_over(seq, a, b, first=0, lift=.06):
    """Between the seconds a and b he goes from one stance to another as a man does: one foot after
    the other is lifted and put down, instead of both of them creeping over the turf."""
    a, b = int(round(a * RATE)), int(round(b * RATE))
    a, b = max(0, a), min(len(seq) - 1, b)
    pos, world = seq.fk()
    middle = (a + b) // 2
    k = np.arange(len(seq))
    for side in (0, 1):
        ankle = LEGS[side][2]
        i, j = (a, middle + 2) if side == first else (middle - 2, b)
        u = smooth((k - i) / max(1, j - i))[:, None]
        target = pos[a, ankle] * (1 - u) + pos[b, ankle] * u
        target[:, 2] += lift * np.sin(np.pi * np.clip((k - i) / max(1, j - i), 0, 1)) ** 2
        inside = (k >= a) & (k <= b)
        target = np.where(inside[:, None], target, pos[:, ankle])
        solve_leg(seq, side, target, np.ones(len(seq)), pos, world)
        seq.contact[a:b + 1, side] = ((k < i + 3) | (k > j - 3))[a:b + 1]


def pick_up(seq, a, b, clear=.085):
    """Where a run becomes a walk the boot that swings through is carried over the turf, not dragged
    along it: between the seconds a and b a moving boot keeps `clear` metres of air under it."""
    pos, world = seq.fk()
    sole = seq.sole()
    k = np.arange(len(seq)) / RATE
    inside = smooth((k - a) / .12) * smooth((b - k) / .12)
    for side in (0, 1):
        over = gaussian(np.linalg.norm(np.gradient(sole[:, side, :2], axis=0), axis=1) * RATE, 2.)
        up = np.maximum(clear - sole[:, side, 2], 0) * smooth((over - .9) / 1.2) * inside
        if up.max() < .005:
            continue
        up = gaussian(up, 3.5)
        seq.contact[:, side] = np.where(up > .012, 0, seq.contact[:, side])
        solve_leg(seq, side, pos[:, LEGS[side][2]] + up[:, None] * UP, np.ones(len(seq)), pos, world)


def drop_to_turf(seq, sigma=7.):
    """The standing leg carries the body: where both soles float, the pelvis comes down."""
    ball = seq.sole()[:, :, 2]
    weight = seq.contact
    total = weight.sum(1)
    error = np.where(total > 0, (weight * (ball - .027)).sum(1) / np.maximum(total, 1e-6), np.nan)
    good = np.flatnonzero(~np.isnan(error))
    if not len(good):
        return
    error = gaussian(np.interp(np.arange(len(seq)), good, error[good]), sigma)
    seq.root[:, 2] -= np.clip(error, -.06, .06)


def look(seq, target, use, chest=.25, limit=1.15, down=.6):
    """Eyes: the head (and a part of the chest) turns to target [n, 3], weighted by use [n]."""
    use = gaussian(np.broadcast_to(np.asarray(use, float), (len(seq),)).copy(), 8.)
    pos, world = seq.drawn()
    target = np.broadcast_to(np.asarray(target, float), (len(seq), 3))
    for bone, part in ((1, chest), (2, 1.)):
        eye = pos[:, 2] + np.array([0, 0, .12 * seq.shape.tall])
        want = target - eye
        front = qrot(world[:, bone], FRONT)
        yaw = np.arctan2(want[:, 1], want[:, 0]) - np.arctan2(front[:, 1], front[:, 0])
        yaw = (yaw + math.pi) % (2 * math.pi) - math.pi
        yaw = np.clip(yaw, -limit, limit)
        rise = np.arctan2(want[:, 2], np.linalg.norm(want[:, :2], axis=1)) - np.arcsin(np.clip(front[:, 2], -1, 1))
        rise = np.clip(rise, -down, .45) if bone == 2 else rise * 0
        yaw, rise = gaussian(yaw * part, 6.) * use, gaussian(rise * part, 6.) * use
        side = np.cross(front, UP)
        side /= np.maximum(np.linalg.norm(side, axis=1), 1e-6)[:, None]
        fix = qmul(qaxis(UP, yaw), qaxis(side, rise))
        new = qmul(fix, world[:, bone])
        seq.q[:, bone] = qmul(qinv(world[:, PARENT[bone]]), new)
        pos, world = seq.drawn()


def reach_ball(seq, side, frame, ball, before=9, after=7, on=.10):
    """The boot meets the ball: around `frame` the foot is led to it."""
    pos, world = seq.fk()
    ankle = LEGS[side][2]
    middle = pos[:, ankle] + qrot(world[:, ankle], (BALL + 0) * .75)
    d = ball - middle[frame]
    gap = np.linalg.norm(d)
    move = d * max(0., gap - .11 - .035) / max(gap, 1e-6)
    move[2] = np.clip(move[2], -.04, .12)
    k = np.arange(len(seq))
    use = np.where(k <= frame, smooth((k - frame + before) / before), smooth((frame + after - k) / after))
    solve_leg(seq, side, pos[:, ankle] + move[None] * use[:, None], np.ones(len(seq)), pos, world)
    return float(gap)


def arms_clear(seq, radii=(.19, .15, .32)):
    """The donor bodies are wider than the actors of the takes: hands stay out of the shirt."""
    for side, (shoulder, elbow) in enumerate(ARMS):
        for _ in range(5):
            pos, world = seq.fk()
            centre = pos[:, 1] + qrot(world[:, 1], np.array([0, 0, .16]))
            worst, push = np.zeros(len(seq)), np.zeros((len(seq), 3))
            point = np.zeros((len(seq), 3))
            for k in (.0, .5, 1.):
                p = pos[:, elbow] + qrot(world[:, elbow], HAND * k)
                d = qrot(qinv(world[:, 1]), p - centre)
                e = 1 - ((d / np.array(radii)) ** 2).sum(1)
                out = d / np.array(radii) ** 2
                out[:, 0] = np.where(np.abs(out[:, 0]) < 1e-3, (1 if side == 0 else -1) * .5, out[:, 0])
                out = qrot(world[:, 1], out)
                more = e > worst
                worst = np.where(more, e, worst)
                push[more], point[more] = out[more], p[more]
            if not (worst > .01).any():
                break
            arm = point - pos[:, shoulder]
            axis = np.cross(arm, push)
            angle = np.where(worst > .01, np.minimum(.28, .06 + worst * .5), 0.)
            # Smooth as a turn, not only as an angle: the side it is pushed to changes slowly too.
            turn = gaussian(axis / np.maximum(np.linalg.norm(axis, axis=1), 1e-9)[:, None] * angle[:, None], 5.)
            fix = qaxis(turn + 1e-12, np.linalg.norm(turn, axis=1))
            new = qmul(fix, world[:, shoulder])
            seq.q[:, shoulder] = qmul(qinv(world[:, PARENT[shoulder]]), new)


def slide(seq):
    """Mean speed of the standing feet (cm/s)."""
    ball = seq.sole()
    total, count = 0., 0
    for side in range(2):
        v = np.linalg.norm(np.gradient(ball[:, side, :2], axis=0), axis=1) * RATE
        on = seq.contact[:, side] > .5
        inner = on & np.roll(on, 3) & np.roll(on, -3)
        total += v[inner].sum()
        count += inner.sum()
    return 100 * total / max(1, count)


# ---- files --------------------------------------------------------------------------------------
def write_film(path, tracks, rate=50, fine=()):
    """UFGM version 2. tracks {name: (first second, data)}: data is a Seq (a body), an array
    [n, 7] with 'ball' in the name (place and rotation) or any other [n, k] array (a lens, a clock:
    plain floats). Bodies: 16 bit integers, the root in the box of its own track. The tracks named in
    `fine` keep every frame of the scene."""
    usual = rate
    blob = [struct.pack('<4sHH', b'UFGM', 2, len(tracks))]
    for name, (start, seq) in tracks.items():
        head = name.encode()[:15]
        rate = RATE if name in fine else usual
        step = RATE // rate
        if not isinstance(seq, Seq) and not name.startswith('ball'):
            data = np.asarray(seq, float)[::step].astype('<f4')
            blob.append(struct.pack('<16sfHHHH6f', head, start, rate, len(data), 0, data.shape[1], *[0.] * 6))
            blob.append(data.tobytes())
            continue
        if isinstance(seq, Seq):
            seq = calm(seq.copy())
            root, q = seq.root[::step], continuous(seq.q[::step])
        else:
            root, q = seq[::step, :3], continuous(seq[::step, None, 3:])
        n = len(root)
        low, high = root.min(0), root.max(0)
        origin, scale = (low + high) / 2, np.maximum((high - low) / 2, 1e-3) / 32700.
        blob.append(struct.pack('<16sfHHHH6f', head, start, rate, n, q.shape[1], 0, *origin, *scale))
        data = np.concatenate([np.round((root - origin) / scale), np.round(q.reshape(n, -1) * 32767.)], 1)
        blob.append(np.clip(data, -32767, 32767).astype('<i2').tobytes())
    data = b''.join(blob)
    File(path).parent.mkdir(parents=True, exist_ok=True)
    File(path).write_bytes(data)
    return len(data)
