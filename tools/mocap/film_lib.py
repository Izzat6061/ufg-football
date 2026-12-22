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
class Seq:
    """root [n, 3], q [n, 13, 4], contact [n, 2] (how firmly left / right stand, 0..1)."""

    def __init__(self, root, q, contact=None):
        self.root = np.asarray(root, float)
        self.q = np.asarray(q, float)
        self.contact = np.zeros((len(self.root), 2)) if contact is None else np.asarray(contact, float)

    def __len__(self):
        return len(self.root)

    def __getitem__(self, s):
        return Seq(self.root[s], self.q[s], self.contact[s])

    def copy(self):
        return Seq(self.root.copy(), self.q.copy(), self.contact.copy())

    def fk(self):
        n = len(self)
        pos, world = np.zeros((n, BONES, 3)), np.zeros((n, BONES, 4))
        for b, p in enumerate(PARENT):
            if p < 0:
                pos[:, b] = self.root + np.array([0, 0, PELVIS])
                world[:, b] = self.q[:, b]
            else:
                world[:, b] = qmul(world[:, p], self.q[:, b])
                pos[:, b] = pos[:, p] + qrot(world[:, p], OFFSETS[b])
        return pos, world

    def sole(self):
        """The balls of both feet [n, 2, 3]."""
        pos, world = self.fk()
        return np.stack([pos[:, a] + qrot(world[:, a], BALL) for _, _, a in LEGS], 1)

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
        return Seq(self.root[i] * (1 - w[:, None]) + self.root[j] * w[:, None],
                   qlerp(self.q[i], self.q[j], w), self.contact[i] * (1 - w[:, None]) + self.contact[j] * w[:, None])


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


class Takes:
    def __init__(self, sources, cache):
        self.sources, self.cache = File(sources), File(cache)
        self.loaded = {}

    def __call__(self, name):
        if name in self.loaded:
            return self.loaded[name].copy()
        store = self.cache / (name + '.npz')
        if store.exists():
            data = np.load(store)
            root, q = data['root'].astype(float), data['q'].astype(float)
        else:
            clip, _ = m.retarget(m.load_any(self.sources / (name + '.bvh')), 0., None, 1, True, None, True, 0)
            root, local = np.array(clip.root), np.array(clip.local)
            q = np.array([[m.matrix_to_quat(local[i, b]) for b in range(BONES)] for i in range(len(root))])
            self.cache.mkdir(parents=True, exist_ok=True)
            np.savez_compressed(store, root=root.astype(np.float32), q=q.astype(np.float32))
        seq = Seq(root[2:], continuous(q)[2:])  # frame 0 is the T-pose of the file
        seq.root, seq.q = gaussian(seq.root, 1.2), qnorm(gaussian(seq.q, 1.2))  # marker noise
        seq.contact = contacts(seq)
        self.loaded[name] = seq
        return seq.copy()

    def cut(self, name, start, end, rate=1.):
        """Seconds start..end of a take, `rate` times faster."""
        seq = self(name)
        n = int(round((end - start) * RATE / rate)) + 1
        return seq.at(start * RATE - 2 + np.arange(n) * rate)


# ---- gait -------------------------------------------------------------------------------------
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
        # Faster than the fastest take: the change from a run to a sprint goes on (longer strides,
        # higher knees), up to a third more of it.
        top = self.speeds[-1] + (.8 * (self.speeds[-1] - self.speeds[-2]) if len(self.speeds) > 1 else 0)
        v = np.clip(speed, self.speeds[0], top)
        i = np.clip(np.searchsorted(self.speeds, v) - 1, 0, max(0, len(self.speeds) - 2))
        if len(self.speeds) == 1:
            return i, np.zeros_like(v)
        return i, (v - self.speeds[i]) / (self.speeds[i + 1] - self.speeds[i])

    def stride(self, speed):
        i, w = self.weights(speed)
        length = np.array([c.stride for c in self.cycles])
        j = np.minimum(i + 1, len(length) - 1)
        out = length[i] * (1 - w) + length[j] * w
        top = np.maximum(np.asarray(speed, float) / (self.speeds[-1] * 1.22), 1.)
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

    def run(self, start, end, way=(), fade=.18, phase=None, v0=None, v1=None, face=None, timed=None,
            cadence=1.):
        """From one piece to the next along the places `way` [(x, y)]: the course is smooth, and so
        is the speed - from the speed of the piece before (or `v0`) to that of the piece after (or
        `v1`), with whatever it takes in between to be there in time. `timed`: [(second, x, y)] instead
        of `way` - where he is when. `face`(seconds, places, course) -> where he looks (rad): then he
        can go backwards as well. `cadence`: shorter, quicker steps than the pace asks for."""
        self.pieces.append([int(round(start * RATE)), None, int(round(fade * RATE)), 'run',
                            dict(end=int(round(end * RATE)), way=[tuple(p) for p in way], phase=phase,
                                 v0=v0, v1=v1, face=face, timed=timed, cadence=cadence)])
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
            if o['timed']:
                knots = [k[1:] for k in o['timed']]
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
            pos = np.zeros((len(frames), 2))
            if o['timed']:
                timed = [k for k in o['timed'] if tail is None or k[0] < t_to / RATE - .05]
                if tail is not None:  # and on into the piece that follows
                    timed.append((t_to / RATE, *tail[0]))
                ts = [k[0] for k in timed]
                way = spline(ts, [k[1:] for k in timed], (0., 0.) if o['v0'] is None else None, (0., 0.) if tail is None else to_v)
                at = way(np.clip(np.arange(t_from, t_to + 1) / RATE, ts[0], ts[-1]))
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
            facing = yaw.copy()
            if o['face'] is not None:
                facing = o['face'](frames / RATE, pos, yaw)
            # against the way he looks his steps run backwards
            onward = gaussian(np.clip(np.cos(yaw - facing) * 2.5, -1, 1), 8.)
            rate = speed * onward / np.maximum(self.gait.stride(speed), .25) / RATE * o['cadence']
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
def solve_leg(seq, side, target, use, pos=None, world=None):
    """The ankle of one leg goes to target [n, 3] where use > 0; the knee keeps its plane."""
    thigh, knee, ankle = LEGS[side]
    if pos is None:
        pos, world = seq.fk()
    H, K, A = pos[:, thigh], pos[:, knee], pos[:, ankle]
    l1, l2 = np.linalg.norm(K - H, axis=1), np.linalg.norm(A - K, axis=1)
    target = A + (target - A) * use[:, None]
    to = target - H
    d = np.clip(np.linalg.norm(to, axis=1), np.abs(l1 - l2) + 1e-3, (l1 + l2) * .9995)
    n = to / np.maximum(np.linalg.norm(to, axis=1), 1e-9)[:, None]
    pole = (K - H) - n * ((K - H) * n).sum(1, keepdims=True)
    toes = qrot(world[:, ankle], FRONT)
    toes -= n * (toes * n).sum(1, keepdims=True)
    # A foot pointed straight down the leg says little: then the front of the thigh.
    front = qrot(world[:, thigh], FRONT)
    front -= n * (front * n).sum(1, keepdims=True)
    toes = toes + front
    toes /= np.maximum(np.linalg.norm(toes, axis=1), 1e-9)[:, None]
    # A straight (or, in a take, an over-stretched) knee has no way of its own: it folds to the front.
    own = smooth((pole * toes).sum(1) / .05)[:, None]
    pole = pole / np.maximum(np.linalg.norm(pole, axis=1), 1e-4)[:, None] * own + toes * (1 - own)
    # ... and it does not change its mind from one frame to the next.
    pole = gaussian(pole / np.maximum(np.linalg.norm(pole, axis=1), 1e-9)[:, None], 4.)
    pole -= n * (pole * n).sum(1, keepdims=True)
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


def solve_arm(seq, side, target, use, pole=None):
    """The hand goes to target [n, 3]; `pole` [n, 3]: where the elbow points (nothing: out, back and
    down, as an elbow does). The elbow is a hinge, so both bones of the led arm lie in one plane. The
    arm of the take and the led arm are blended joint by joint: the hand swings on an arc round its
    shoulder, as a hand does, and there is one way round for the whole movement."""
    shoulder, elbow = ARMS[side]
    pos, world = seq.fk()
    chest = world[:, PARENT[shoulder]]
    H = pos[:, shoulder]
    l1, l2 = np.linalg.norm(OFFSETS[elbow]), np.linalg.norm(HAND)
    if pole is None:
        pole = qrot(chest, np.array([.6 if side == 0 else -.6, .6, -.5]))
    to = target - H
    d = np.clip(np.linalg.norm(to, axis=1), abs(l1 - l2) + .06, (l1 + l2) * .995)
    n = to / np.maximum(np.linalg.norm(to, axis=1), 1e-9)[:, None]
    out = pole - n * (pole * n).sum(1, keepdims=True)
    out /= np.maximum(np.linalg.norm(out, axis=1), 1e-6)[:, None]
    along = (l1 ** 2 - l2 ** 2 + d ** 2) / (2 * d)
    K = n * along[:, None] + out * np.sqrt(np.maximum(0, l1 ** 2 - along ** 2))[:, None]
    A = n * d[:, None]
    tilt = qbetween(OFFSETS[elbow], np.array([0., 0., -1.]))
    upper = qmul(limb(K, out), tilt)
    lower = limb(A - K, out)
    led = {shoulder: qmul(qinv(chest), upper), elbow: qmul(qinv(upper), lower)}
    w = np.asarray(use, float)[:, None]
    for bone, goal in led.items():
        way = continuous(qmul(qinv(seq.q[:, bone]), goal))
        if (way[:, 3:] * w).sum() < 0:
            way = -way
        # A part of the whole turn, not a straight blend: that one hurries through the middle of a
        # wide turn, and the forearm whirled.
        size = np.linalg.norm(way[:, :3], axis=1)
        whole = 2 * np.arctan2(size, way[:, 3])
        seq.q[:, bone] = qmul(seq.q[:, bone], qaxis(way[:, :3] + np.array([1e-12, 0, 0]), whole * w[:, 0]))


def posture(seq, pelvis=None, chest=None, neck=None):
    """How he holds himself. The marker sets of the takes put the spine of an upright man anywhere
    between 10 degrees back and 25 degrees forward, and a chest behind the pelvis reads as a belly.
    The middle lean (degrees, forward is positive) of the three bones is brought to the given one;
    the arms and the legs keep their own way."""
    pos, world = seq.fk()
    front = qrot(world[:, 0], FRONT)
    front[:, 2] = 0
    front /= np.maximum(np.linalg.norm(front, axis=1), 1e-6)[:, None]
    new = world.copy()
    for bone, wanted in ((0, pelvis), (1, chest), (2, neck)):
        if wanted is None:
            continue
        up = qrot(world[:, bone], UP)
        now = np.median(np.arctan2((up * front).sum(1), up[:, 2]))
        new[:, bone] = qmul(world[:, bone], qaxis(np.array([1., 0, 0]), np.full(len(seq), math.radians(wanted) - now)))
    for bone, parent in enumerate(PARENT):
        seq.q[:, bone] = new[:, bone] if parent < 0 else qmul(qinv(new[:, parent]), new[:, bone])
    seq.q = continuous(seq.q)
    return seq


def calm(seq, sigma=1.8):
    """Muscles do not jump: what is left of the seams of all corrections goes out of the arms and the
    head; the legs keep every step."""
    q = continuous(seq.q)
    for b in (2, 3, 4, 5, 6):
        seq.q[:, b] = qnorm(gaussian(q[:, b], sigma))
    return seq


def settle(seq, limit=5.):
    """A straight leg or a folded arm has no plane of its own: solved for one frame this way and for
    the next that way, the bone spins round its own length at once and the cloth with it. The spin is
    spread over the tenths of a second beside it. Knees, boots, elbows and hands stay where they are.
    Returns the greatest such spin that was found (degrees in a hundredth of a second)."""
    found = 0.
    for bone, end in ((7, OFFSETS[9]), (8, OFFSETS[10]), (9, OFFSETS[11]), (10, OFFSETS[12]),
                      (3, OFFSETS[5]), (4, OFFSETS[6]), (5, HAND), (6, HAND)):
        for sigma in (5., 8., 12.):
            _, world = seq.fk()
            w = continuous(world[:, bone])
            along = qrot(w, end / np.linalg.norm(end))
            rest = qmul(qmul(w[1:], qinv(w[:-1])), qinv(qbetween(along[:-1], along[1:])))
            rest = np.where(rest[:, 3:] < 0, -rest, rest)
            spin = np.degrees(2 * np.arctan2((rest[:, :3] * along[1:]).sum(1), rest[:, 3]))
            padded = np.pad(np.abs(spin), 9, mode='edge')
            near = np.median([padded[k:k + len(spin)] for k in (0, 1, 2, 3, 15, 16, 17, 18)], 0)
            hot = np.nonzero(np.abs(spin) > limit + near * 1.6)[0]
            if not len(hot):
                break
            found = max(found, float(np.abs(spin[hot]).max()))
            angle = np.concatenate([[0.], np.cumsum(spin)])
            use = np.zeros(len(w))
            wide = int(3 * sigma) + 10
            for i in hot:
                a, z = max(0, i - wide), min(len(w), i + wide + 2)
                use[a:z] = np.maximum(use[a:z], smooth((wide + .5 - np.abs(np.arange(a, z) - i - .5)) / 10.))
            fix = np.radians((gaussian(angle, sigma) - angle) * use)
            new = qmul(qaxis(along, fix), w)
            child = [k for k, p in enumerate(PARENT) if p == bone]
            seq.q[:, bone] = qmul(qinv(world[:, PARENT[bone]]), new)
            for k in child:
                seq.q[:, k] = qmul(qinv(new), world[:, k])
    return found


def lock_feet(seq, ease=7, lift=True):
    """The foot that stands does not move; nothing goes through the turf. Returns the longest
    correction (m): a large one means the plan of the path does not fit the steps."""
    longest = 0.
    for side in range(2):
        pos, world = seq.fk()
        ankle = LEGS[side][2]
        ball = pos[:, ankle] + qrot(world[:, ankle], BALL)
        stand = seq.contact[:, side] > .5
        offset, use = np.zeros((len(seq), 3)), np.zeros(len(seq))
        i, n, left = 0, len(seq), -99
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
                move[:, 2] = 0
                stronger = w > use[frames]
                offset[frames[stronger]] = move[stronger]
                use[frames] = np.maximum(use[frames], w)
                longest = max(longest, float(np.linalg.norm(move[(frames >= i) & (frames <= j)], axis=1).max()))
            i = j + 1
        target = pos[:, ankle] + offset * use[:, None]
        if lift:  # the sole on the turf, never in it
            sole = np.minimum(ball[:, 2], pos[:, ankle, 2] + qrot(world[:, ankle], TOE)[:, 2])
            low = np.maximum(0, .024 - sole)
            target[:, 2] += low
            heel = np.maximum(0, .088 - target[:, 2])
            target[:, 2] += heel
        solve_leg(seq, side, target, np.ones(len(seq)), pos, world)
    return longest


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
    pos, world = seq.fk()
    target = np.broadcast_to(np.asarray(target, float), (len(seq), 3))
    for bone, part in ((1, chest), (2, 1.)):
        eye = pos[:, 2] + np.array([0, 0, .12])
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
        pos, world = seq.fk()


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
def write_film(path, tracks, rate=50):
    """UFGM version 2. tracks {name: (first second, data)}: data is a Seq (a body), an array
    [n, 7] with 'ball' in the name (place and rotation) or any other [n, k] array (a lens, a clock:
    plain floats). Bodies: 16 bit integers, the root in the box of its own track."""
    step = RATE // rate
    blob = [struct.pack('<4sHH', b'UFGM', 2, len(tracks))]
    for name, (start, seq) in tracks.items():
        head = name.encode()[:15]
        if not isinstance(seq, Seq) and not name.startswith('ball'):
            data = np.asarray(seq, float)[::step].astype('<f4')
            blob.append(struct.pack('<16sfHHHH6f', head, start, rate, len(data), 0, data.shape[1], *[0.] * 6))
            blob.append(data.tobytes())
            continue
        if isinstance(seq, Seq):
            seq = seq.copy()
            found = settle(seq)
            if found:
                print('   %-12s a bone spun by %.0f degrees at once: settled' % (name, found))
            seq = calm(seq)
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
