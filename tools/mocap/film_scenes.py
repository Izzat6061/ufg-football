#!/usr/bin/env python3
"""The scenes of UFG Football 2027 that are played from recordings of living people (2027.57).

    python3 tools/mocap/film_scenes.py sent_off trailer joy_wings ... --cache <dir>

  sent_off   a player who has been shown the red card: his reaction and the walk to the tunnel
  trailer    the film of Settings -> "Трейлер": five passes, the shot, the keeper, the joy, the walk-out
  joy_*      six celebrations of a goal

Sources: CMU Graphics Lab Motion Capture Database (mocap.cs.cmu.edu), free for all uses; the takes
are listed in cmu_selection.csv. Output: project/app/src/main/assets/media/film/<scene>.ufm.
UFG_MODIFIED_NOTICE: UFG Football 2027 animation tooling, 2026-12-22.
"""
import argparse
import math
from pathlib import Path

import numpy as np

import film_lib as f

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / 'project/app/src/main/assets/media/film'
DOWN = -math.pi / 2  # a scene in its own frame starts at (0, 0) and goes along -y, as a rest pose


def grounded(seq):
    """Feet on the turf, arms outside the shirt."""
    f.drop_to_turf(seq)
    f.arms_clear(seq)
    far = f.lock_feet(seq)
    print('   steps corrected by up to %.0f mm, sliding %.1f cm/s' % (far * 1000, f.slide(seq)))
    return seq


def bow(seq, neck, chest, start=0., ease=1.):
    """The head hangs: radians for the neck and the chest, eased in from `start`."""
    t = np.arange(len(seq)) / f.RATE
    w = f.smooth((t - start) / ease)
    side = np.array([1., 0, 0])
    seq.q[:, 1] = f.qmul(seq.q[:, 1], f.qaxis(side, chest * w))
    seq.q[:, 2] = f.qmul(seq.q[:, 2], f.qaxis(side, neck * w))
    return seq


def shake(seq, start, seconds, angle, turns):
    """He shakes his head."""
    t = (np.arange(len(seq)) / f.RATE - start) / seconds
    inside = (t > 0) & (t < 1)
    yaw = np.where(inside, np.sin(np.clip(t, 0, 1) * math.pi) * np.sin(t * 2 * math.pi * turns) * angle, 0)
    seq.q[:, 2] = f.qmul(f.qaxis(f.UP, yaw), seq.q[:, 2])
    return seq


def sent_off(takes):
    out = {}
    # He cannot believe it: both arms fly up, then the hands stay on the head (17_02 "anger").
    anger = takes.cut('17_02', 11.62, 15.30)
    way = f.heading(anger.q[:12, 0]).mean()
    anger = anger.turned(DOWN - way, anger.root[0, :2], (0, 0))
    out['anger'] = (0., grounded(anger))
    # The walk: a real slow and heavy gait (82_10 "sad walk"), the head down.
    sad, fit = f.best_cycle(takes('82_10'), .9, 1.5)
    print('   sad gait %.2f m/s, stride %.2f m, seam %.3f' % (sad.speed, sad.stride, fit[0]))
    gait = f.Gait([sad])
    seconds = 13.
    t = np.arange(int(seconds * f.RATE) + 1) / f.RATE
    speed = sad.speed * (1 + .05 * np.sin(t * .9) + .03 * np.sin(t * 2.3 + 1))
    phase = np.cumsum(speed / sad.stride) / f.RATE
    walk = gait.pose(phase, np.full(len(t), sad.speed))
    walk.root[:, 1] -= np.cumsum(speed) / f.RATE
    # no two steps of a living man are the same
    drift = f.gaussian(np.random.default_rng(57).normal(0, 1, (len(t), 3)), 60) * 9
    walk.q[:, 1] = f.qmul(walk.q[:, 1], f.qaxis(np.array([0, 1., 0]), drift[:, 0] * .02))
    walk.q[:, 0] = f.qmul(f.qaxis(f.UP, drift[:, 1] * .03), walk.q[:, 0])
    bow(walk, .36, .10)
    shake(walk, 1.5, 2.2, .26, 2.)
    shake(walk, 7.2, 1.8, .18, 1.5)
    out['walk'] = (0., grounded(walk))
    return out


# ---- the film of the trailer --------------------------------------------------------------------
GOAL_X, POST, BAR, RADIUS = 55., 3.66, 2.44, .11
# The right-footed kicks of the takes 10_01 .. 11_01: the second the boot meets the ball.
KICKS = {'10_01': 4.98, '10_02': 2.93, '10_03': 1.15, '10_05': 2.50, '10_06': 3.42, '11_01': 3.38}


def kick(takes, name, at, ball, towards, before, after, rate=1.):
    """The take `name` laid so that the boot meets a ball at `ball` at `at` seconds and drives it
    `towards` another place. Returns (first second, Seq)."""
    contact = KICKS[name]
    seq = takes.cut(name, contact - before * rate, contact + after * rate, rate)
    k = int(round(before * f.RATE))
    boot = seq.sole()[:, 1]
    way = boot[k + 2, :2] - boot[k - 2, :2]
    aim = np.asarray(towards, float)[:2] - np.asarray(ball, float)[:2]
    turn = math.atan2(aim[1], aim[0]) - math.atan2(way[1], way[0])
    unit = aim / np.linalg.norm(aim)
    # the ball lies a boot's toe and its own radius ahead of the ball of the foot
    seq = seq.turned(turn, boot[k, :2], np.asarray(ball, float)[:2] - unit * .13)
    return at - before, seq


class Player:
    """One actor of the film on the clock of the scene."""

    def __init__(self, gait, begin, end):
        self.actor, self.begin, self.end = f.Actor(gait), begin, end
        self.pieces = []

    def clip(self, piece, fade=.16):
        self.actor.clip(piece[1], piece[0], fade)
        return self

    def run(self, start, end, places=(), **kw):
        self.actor.run(start, end, places, **kw)
        return self

    def build(self):
        self.seq = self.actor.build(self.begin, self.end)
        return self

    def index(self, t):
        return int(np.clip(round((t - self.begin) * f.RATE), 0, len(self.seq) - 1))

    def boot(self, t, side=1):
        return self.seq.sole()[self.index(t), side]

    def touches(self, start, end, gap=.34):
        """The moments a boot swings past the standing leg close to the turf: when a man who runs
        with the ball can push it on. [(seconds, side, place)]"""
        sole = self.seq.sole()
        pelvis = self.seq.root[:, :2]
        way = f.gaussian(np.gradient(pelvis, axis=0), 8.)
        way /= np.maximum(np.linalg.norm(way, axis=1), 1e-6)[:, None]
        out = []
        for side in (0, 1):
            ahead = ((sole[:, side, :2] - pelvis) * way).sum(1)
            for i in range(self.index(start), self.index(end)):
                near = ahead[max(0, i - 45):i + 45]
                level = near.min() + .84 * (near.max() - near.min())
                if ahead[i - 1] < level <= ahead[i] and level > .05:
                    out.append((self.begin + i / f.RATE, side, sole[i, side].copy(), way[i].copy()))
        out.sort(key=lambda x: x[0])
        kept = []
        for o in out:
            if not kept or o[0] - kept[-1][0] >= gap:
                kept.append(o)
        return kept


class Ball:
    """The path of the ball, piece by piece; its roll follows from the way it makes."""

    def __init__(self, begin, end):
        self.begin = begin
        n = int(round((end - begin) * f.RATE)) + 1
        self.pos = np.full((n, 3), np.nan)
        self.spin = np.full((n, 3), np.nan)  # rad/s where it is not rolling

    def index(self, t):
        return int(np.clip(round((t - self.begin) * f.RATE), 0, len(self.pos) - 1))

    def push(self, a, p, b, q, ease=.45, hop=0.):
        """From p at second a to q at b: fast at first, then the turf slows it down."""
        i, j = self.index(a), self.index(b)
        u = np.linspace(0, 1, j - i + 1)
        s = u + ease * u * (1 - u)
        p, q = np.asarray(p, float), np.asarray(q, float)
        self.pos[i:j + 1, :2] = p[:2] + (q[:2] - p[:2]) * s[:, None]
        z = np.full(len(u), RADIUS)
        if hop:
            first = u < .42
            z[first] += hop * 4 * (u[first] / .42) * (1 - u[first] / .42)
            second = (u >= .42) & (u < .66)
            v = (u[second] - .42) / .24
            z[second] += hop * .25 * 4 * v * (1 - v)
        self.pos[i:j + 1, 2] = z

    def fly(self, a, points, spin):
        """Through the timed places [(t, x, y, z)] in the air."""
        ts = [p[0] for p in points]
        curve = f.spline(ts, [p[1:] for p in points])
        i, j = self.index(ts[0]), self.index(ts[-1])
        t = self.begin + np.arange(i, j + 1) / f.RATE
        self.pos[i:j + 1] = curve(np.clip(t, ts[0], ts[-1]))
        self.spin[i:j + 1] = spin

    def track(self):
        n = len(self.pos)
        good = np.flatnonzero(~np.isnan(self.pos[:, 0]))
        for c in range(3):
            self.pos[:, c] = np.interp(np.arange(n), good, self.pos[good, c])
        v = np.gradient(self.pos, axis=0) * f.RATE
        q = np.zeros((n, 4))
        q[0] = (0, 0, 0, 1)
        for i in range(1, n):
            w = np.cross([0, 0, 1], v[i]) / RADIUS if np.isnan(self.spin[i, 0]) else self.spin[i]
            speed = np.linalg.norm(w)
            q[i] = q[i - 1] if speed < 1e-3 else f.qnorm(f.qmul(f.qaxis(w, speed / f.RATE), q[i - 1]))
        return np.concatenate([self.pos, q], 1)


def dribble(player, ball, start, end, stop=None):
    """He runs with it: every push meets a boot. `stop`: (second, place) where the piece ends."""
    marks = player.touches(start, end)
    marks = [k for k in marks if stop is None or k[0] < stop[0] - .22]
    points = [(t, np.array([*(p[:2] + way * .17), RADIUS]), side) for t, side, p, way in marks]
    line = [(t, p) for t, p, _ in points] + ([(stop[0], np.asarray(stop[1], float))] if stop else [])
    for (a, p), (b, q) in zip(line, line[1:]):
        ball.push(a, p, b, q, ease=.55)
    return points


FILM = (0., 23.)  # seconds of the scene of the attack
FARRUKH, ABDU, NEYMAR, MESSI, RONALDO = range(5)
T1, T2, TR, T3, T4, T5 = 2.05, 4.55, 8.55, 12.05, 16.05, 19.45  # the passes, the rainbow and the shot
GOAL_AT = T5 + .70


def make_gait(takes):
    cycles = []
    for name, side in (('07_01', 0), ('16_35', 1), ('09_01', 1), ('78_12', 0)):
        cycle, _ = f.best_cycle(takes(name), side=side)
        cycles.append(cycle)
    f.posture(cycles[0].body, 3., 1.5)
    return f.Gait(cycles)


def attack(takes):
    """Farrukh > Abdujabborov > Neymar, who sends the ball over a man's head > Messi, who leaves two
    behind > Ronaldo, two stepovers > the top corner. Spain's keeper guards the goal at x = 55.
    Everything is on the clock of the scene; the lens has its own film clock."""
    gait = make_gait(takes)
    begin, end = FILM
    B1, B2, B3, B4 = (-19.0, 3.0), (-5.3, 12.6), (19.3, 2.5), (31.5, -9.3)
    SHOT = np.array([35.3, 2.6])
    M2, M3, M4 = (-9.5, 15.2), (2.6, 4.6), (21.4, -11.2)  # where they meet the ball
    R = np.array([10.2, 2.7])  # the turf Neymar stands on when he flicks it
    LAND = (15.5, 3.35)
    # -- the five --
    farrukh = Player(gait, begin, end)
    farrukh.run(begin, T1 - .42, [(-26.3, 1.2), (-23.4, 2.1)], v0=3.2)
    farrukh.clip(kick(takes, '10_05', T1, B1, M2, .62, .44, 1.2))
    farrukh.run(T1 + .22, end, [(-13.4, 6.2), (-2., 7.), (12., 9.), (22., 10.)], v1=2.)
    abdu = Player(gait, begin, end)
    abdu.run(begin, T2 - .40, [(-20.2, 19.4), (-15.7, 17.7), (-9.4, 15.5)], v0=4.4)
    abdu.clip(kick(takes, '10_06', T2, B2, M3, .62, .44, 1.2))
    abdu.run(T2 + .22, end, [(1., 11.6), (12., 12.), (24., 13.), (35., 12.)], v1=2.)
    neymar = Player(gait, begin, end)
    hop, held = rainbow(TR, R, (1., -.02))
    neymar.run(begin, hop[0] + .12, [(-11., 9.8), (-5.3, 7.0), (2.0, 4.5), (5.4, 3.3)], v0=1.6, cadence=1.25)
    neymar.clip(hop, .20)
    neymar.run(TR + .48, T3 - .40, [(13.5, 3.75), (16.0, 3.5)], cadence=1.05)
    neymar.clip(kick(takes, '10_05', T3, B3, M4, .62, .44, 1.2))
    neymar.run(T3 + .22, end, [(23., 1.), (29., -2.4), (37., -4.6), (43., -5.)], v1=1.5)
    messi = Player(gait, begin, end)
    messi.run(begin, T4 - .40, timed=[(0., -2., -17.), (4., 4., -14.6), (8., 10., -12.6), (11., 15.2, -11.6), (12.2, 18.2, -11.2), (13.0, 20.9, -11.25),
                                      (13.6, 23.1, -11.75), (14.1, 25.1, -12.3), (14.5, 26.6, -11.9), (14.9, 28.0, -10.8)],
              v0=1.5, cadence=1.10)
    messi.clip(kick(takes, '10_03', T4, B4, (30.8, 3.4), .62, .44, 1.15))
    messi.run(T4 + .22, end, [(38., -7.6), (42., -6.)], v1=1.5)
    ronaldo = Player(gait, begin, end)
    ronaldo.run(begin, T5 - .62, [(-14., 9.), (4., 11.8), (18., 9.6), (29.6, 4.0), (32.0, 3.25)], v0=2., cadence=1.12)
    ronaldo.clip(kick(takes, '11_01', T5, SHOT, (GOAL_X, -2.6), .80, .95, 1.12), .20)
    ronaldo.run(T5 + .70, end, [(41.5, 1.6)], v1=1.5)
    stars = [farrukh, abdu, neymar, messi, ronaldo]
    for p in stars:
        p.build()
    # -- the ball: from boot to boot --
    ball = Ball(begin, end)
    dribble(farrukh, ball, begin, T1, (T1, (*B1, RADIUS)))
    first = {}

    def receive(name, who, a, p, near, b, q, hop=.16):
        """The pass is taken near a second, then every push meets a boot until he has it at q at b."""
        marks = who.touches(near - .5, b)
        k = min(range(len(marks)), key=lambda i: abs(marks[i][0] - near))
        t, side, place, way = marks[k]
        came = np.asarray(p, float) - place[:2]
        came /= np.linalg.norm(came)
        meet = np.array([*(place[:2] + came * .14), RADIUS])
        far = np.linalg.norm(meet[:2] - p)
        print('   %s takes it at %.2f with the %s boot, %.1f m at %.1f m/s' % (
            name, t, 'right' if side else 'left', far, far / (t - a)))
        ball.push(a, (*p, RADIUS), t, meet, ease=.22, hop=hop)
        first[name] = t
        after = [(s, np.array([*(o[:2] + w * .17), RADIUS])) for s, _, o, w in marks[k + 1:] if s < b - .24]
        line = [(t, meet)] + after + [(b, np.array([*q[:2], RADIUS]))]
        for (a1, p1), (b1, q1) in zip(line, line[1:]):
            ball.push(a1, p1, b1, q1, ease=.5)
        return line
    receive('abdu', abdu, T1, B1, 3.2, T2, B2)
    # Neymar: he takes it, lets it roll, two stepovers over it, and it lies between his boots
    between = np.array(held[0][1:3])
    ROLL = 6.15
    marks = neymar.touches(5.95, 6.9)
    t0, _, place, way = min(marks, key=lambda k: abs(k[0] - ROLL))
    receive('neymar', neymar, T2, B2, 5.65, t0, place[:2] + way * .17)
    ball.push(t0, (*(place[:2] + way * .17), RADIUS), held[0][0], (*between, RADIUS), ease=.30)
    ball.fly(held[0][0], held, np.array([0., 9., 0.]))
    up, down = TR, TR + 1.40
    vz = (RADIUS - held[-1][3] + 4.905 * (down - up) ** 2) / (down - up)
    arc = [(up + u * (down - up), *(np.array(held[-1][1:3]) * (1 - u) + np.array(LAND) * u),
            held[-1][3] + vz * u * (down - up) - 4.905 * (u * (down - up)) ** 2) for u in np.linspace(0, 1, 9)]
    ball.fly(up, arc, np.array([0., -13., 2.]))
    # it bounces once, low, and he has it again
    marks = neymar.touches(down + .1, T3 - .3)
    t1, _, place, way = min(marks, key=lambda k: abs(k[0] - down - .32))
    again = place[:2] + way * .17
    first['again'] = t1
    ball.fly(down, [(down + u * (t1 - down), *(np.array(LAND) * (1 - u) + again * u), RADIUS + .30 * 4 * u * (1 - u)) for u in np.linspace(0, 1, 6)],
             np.array([0., 16., 0.]))
    rest = [(t1, again)] + [(s, o[:2] + w * .17) for s, _, o, w in marks if t1 + .1 < s < T3 - .24] + [(T3, np.array(B3))]
    for (a1, p1), (b1, q1) in zip(rest, rest[1:]):
        ball.push(a1, (*p1, RADIUS), b1, (*q1, RADIUS), ease=.5)
    # Messi: the ball is never more than a step away
    receive('messi', messi, T3, B3, 13.10, T4, B4)
    # Ronaldo: takes it, two stepovers, one touch to set it, the shot
    marks = ronaldo.touches(T5 - 1.6, T5 - .7)
    t2, _, place, way = marks[-1]
    set_at = place[:2] + way * .17
    t3 = T4 + 1.16
    receive('ronaldo', ronaldo, T4, B4, T4 + .92, t3, ronaldo.seq.root[ronaldo.index(t3), :2] + course(ronaldo.seq)[ronaldo.index(t3)] * .55)
    ball.push(t3, ball.pos[ball.index(t3)].copy(), t2, (*set_at, RADIUS), ease=.15)
    ball.push(t2, (*set_at, RADIUS), T5, (*SHOT, RADIUS), ease=.45)
    # -- the feints --
    where = lambda t: ball.pos[ball.index(t)]
    done = []
    for who, a, b in ((neymar, t0 - .06, held[0][0] - .10), (ronaldo, T4 + 1.0, t2 - .02)):
        steps = sorted([(*w, side) for side in (0, 1) for w in swings(who, side, a, b)])
        steps = [w for w in steps if w[1] - w[0] > .24 and w[1] < b + .04]
        for lift, land, side in steps:
            stepover(who, side, (lift, land), where)
            done.append((lift, land, side))
        print('   stepovers', ' '.join('%s %.2f-%.2f' % ('LR'[s], x, y) for x, y, s in done))
    # Messi falls to one side and goes to the other, twice
    for t, s in ((14.32, 1.), (15.32, -1.)):
        sway(messi, [(t - .34, 0, 0, 0, 0), (t - .10, s * -.10, .05, -s * .26, -s * .14), (t + .16, s * .08, .08, s * .22, s * .12), (t + .46, 0, 0, 0, 0)])
    # the shot: 30 m/s, rising, bent a little, under the bar and inside the far post
    corner = np.array([GOAL_X, -3.22, 2.14])
    fly = GOAL_AT
    ball.fly(T5, [(T5, *SHOT, RADIUS), (T5 + .23, 41.9, 1.35, .98), (T5 + .47, 48.6, -.75, 1.74), (fly, *corner),
                  (fly + .055, 56.45, -3.50, 2.16)], np.array([6., -14., 26.]))
    # it dies in the net and drops
    drop = [(fly + .055, 56.45, -3.50, 2.16), (fly + .16, 56.62, -3.52, 2.02), (fly + .40, 56.3, -3.42, 1.30),
            (fly + .66, 56.0, -3.35, RADIUS)]
    ball.fly(fly + .055, drop, np.array([2., -4., 3.]))
    ball.push(fly + .66, (56.0, -3.35, RADIUS), fly + 1.5, (55.5, -3.1, RADIUS))
    return gait, stars, ball, first


def frame_of(up, front):
    """The rotation of a body whose spine goes along `up` and whose chest looks along `front`."""
    up = np.asarray(up, float) / np.linalg.norm(up)
    front = np.asarray(front, float) - up * np.dot(front, up)
    front /= np.linalg.norm(front)
    side = np.cross(front, up)  # engine: x is the left of a body that looks along -y
    return f.m.matrix_to_quat(np.stack([-side, -front, up], 1))


def keyed(keys, begin, end, eyes=None):
    """A body from key frames, for what nobody has recorded: dicts with t, pelvis, up, front, feet
    (left, right), hands (left, right), and optional knees / elbows (where they point), chest (how
    much more the chest turns that way than the pelvis), stand (which feet carry him)."""
    n = int(round((end - begin) * f.RATE)) + 1
    t = begin + np.arange(n) / f.RATE
    ts = np.array([k['t'] for k in keys], float)

    def path(values):
        """Smooth, without overshoot (monotone cubic)."""
        y = np.asarray(values, float)
        h, d = np.diff(ts)[:, None], np.diff(y, axis=0) / np.diff(ts)[:, None]
        slope = np.zeros_like(y)
        for i in range(1, len(ts) - 1):
            a, b = d[i - 1], d[i]
            w1, w2 = 2 * h[i] + h[i - 1], h[i] + 2 * h[i - 1]
            with np.errstate(divide='ignore', invalid='ignore'):
                m = (w1 + w2) / (w1 / a + w2 / b)
            slope[i] = np.where(a * b > 0, m, 0)
        i = np.clip(np.searchsorted(ts, t) - 1, 0, len(ts) - 2)
        u = np.clip((t - ts[i]) / (ts[i + 1] - ts[i]), 0, 1)[:, None]
        H = h[i]
        return ((1 + 2 * u) * (1 - u) ** 2 * y[i] + u * (1 - u) ** 2 * H * slope[i] +
                u * u * (3 - 2 * u) * y[i + 1] + u * u * (u - 1) * H * slope[i + 1])
    q = np.zeros((n, f.BONES, 4))
    q[..., 3] = 1
    body = np.array([frame_of(k['up'], k['front']) for k in keys])
    chest = np.array([frame_of(np.asarray(k['up'], float) + np.asarray(k.get('chest', (0, 0, 0)), float), k['front']) for k in keys])
    for quats in (body, chest):
        for i in range(1, len(quats)):
            if (quats[i] * quats[i - 1]).sum() < 0:
                quats[i] *= -1
    world = f.qnorm(path(body))
    q[:, 0] = world
    q[:, 1] = f.qmul(f.qinv(world), f.qnorm(path(chest)))
    seq = f.Seq(path([k['pelvis'] for k in keys]) - np.array([0, 0, f.PELVIS]), q)
    ones = np.ones(n)
    for side in (0, 1):
        # a hint of bend, so that the joints know which way to fold
        hip, knee, _ = f.LEGS[side]
        knees = path([k.get('knees', (k['front'], k['front']))[side] for k in keys])
        seq.q[:, hip] = f.qaxis(np.array([1., 0, 0]), np.full(n, -.35))
        seq.q[:, knee] = f.qaxis(np.array([1., 0, 0]), np.full(n, .7))
        pos, turn = seq.fk()
        fold_leg(seq, side, path([k['feet'][side] for k in keys]), knees)
        shoulder, elbow = f.ARMS[side]
        seq.q[:, elbow] = f.qaxis(np.array([1., 0, 0]), np.full(n, -.5))
        elbows = path([k.get('elbows', ((0, 0, -1), (0, 0, -1)))[side] for k in keys])
        f.solve_arm(seq, side, path([k['hands'][side] for k in keys]), ones, elbows)
        stand = [k.get('stand', (0, 0))[side] for k in keys]
        seq.contact[:, side] = np.array([stand[min(len(ts) - 1, max(0, int(np.searchsorted(ts, x, 'right')) - 1))] for x in t])
    if eyes is not None:
        f.look(seq, eyes(t), ones, .15, 1.2, .8)
    return seq


def fold_leg(seq, side, ankle, knee_way):
    """Both the place of the ankle and the way the knee points; the boot follows the shin."""
    thigh, knee, foot = f.LEGS[side]
    pos, world = seq.fk()
    H = pos[:, thigh]
    l1, l2 = np.linalg.norm(f.OFFSETS[knee]), np.linalg.norm(f.OFFSETS[foot])
    to = ankle - H
    d = np.clip(np.linalg.norm(to, axis=1), .3, (l1 + l2) * .9985)
    n = to / np.maximum(np.linalg.norm(to, axis=1), 1e-6)[:, None]
    pole = knee_way - n * (knee_way * n).sum(1, keepdims=True)
    pole /= np.maximum(np.linalg.norm(pole, axis=1), 1e-6)[:, None]
    along = (l1 ** 2 - l2 ** 2 + d ** 2) / (2 * d)
    K = H + n * along[:, None] + pole * np.sqrt(np.maximum(0, l1 ** 2 - along ** 2))[:, None]
    A = H + n * d[:, None]
    # the thigh: down along the bone, its front towards the knee's side
    def bone(down, front):
        up = -down / np.linalg.norm(down, axis=1, keepdims=True)
        front = front - up * (front * up).sum(1, keepdims=True)
        front /= np.maximum(np.linalg.norm(front, axis=1, keepdims=True), 1e-6)
        side_ = np.cross(front, up)
        M = np.stack([-side_, -front, up], 2)
        return np.array([f.m.matrix_to_quat(x) for x in M])
    w1 = bone(K - H, pole)
    tilt = f.qbetween(np.broadcast_to(f.OFFSETS[foot], (len(seq), 3)).copy(), np.broadcast_to(np.array([0, 0, -1.]), (len(seq), 3)).copy())
    w2 = f.qmul(bone(A - K, pole), tilt)
    seq.q[:, thigh] = f.qmul(f.qinv(world[:, 0]), w1)
    seq.q[:, knee] = f.qmul(f.qinv(w1), w2)
    # the boot: flat while he stands, pointed when the leg hangs free
    flat = f.smooth(1 - (A[:, 2] - .09) / .12)
    yaw = np.arctan2(knee_way[:, 1], knee_way[:, 0]) + math.pi / 2
    level = f.qaxis(f.UP, yaw)
    hang = f.qmul(w2, f.qaxis(np.array([1., 0, 0]), np.full(len(seq), .55)))
    seq.q[:, foot] = f.qmul(f.qinv(w2), f.qlerp(hang, level, flat))


def keeper(ball, T5, fly, begin, end):
    """Set, a step, the push-off, full stretch towards the top corner to his left; beaten by a hand."""
    X, Y = 53.95, .15
    s = T5 + .10  # he reads the ball
    at = lambda t: ball[int(np.clip(round((t - begin) * f.RATE), 0, len(ball) - 1)), :3]
    ready = lambda t, y, z, spread=.29: dict(
        t=t, pelvis=(X + .10, y, z), up=(-.42, 0, 1), front=(-1, 0, -.2), chest=(-.12, 0, 0),
        feet=((X - .02, y - spread, .09), (X - .02, y + spread, .09)), knees=((-1, -.25, 0), (-1, .25, 0)),
        hands=((X - .62, y - .33, z + .12), (X - .62, y + .33, z + .12)), elbows=((.1, -1, -.6), (.1, 1, -.6)), stand=(1, 1))
    keys = [ready(begin, Y + .9, .82), ready(T5 - 2.6, Y + .8, .80), ready(T5 - 1.7, Y + .55, .81), ready(T5 - .9, Y + .30, .79),
            ready(T5 - .42, Y + .12, .80)]
    hop = ready(T5 - .16, Y, .90, .26)
    hop['feet'] = tuple((a, b, c + .06) for a, b, c in hop['feet'])
    hop['stand'] = (0, 0)
    keys += [hop, ready(T5 + .04, Y, .71, .36)]
    lead = Y - .98
    keys.append(dict(t=s + .13, pelvis=(X + .08, Y - .26, .69), up=(-.42, -.26, 1), front=(-1, -.1, -.1), chest=(-.1, -.1, 0),
                     feet=((X - .10, Y - .66, .17), (X - .02, Y + .34, .10)), knees=((-1, -.6, 0), (-1, -.1, 0)),
                     hands=((X - .42, Y - .50, .62), (X - .45, Y - .06, .66)), elbows=((.2, -1, -.4), (.2, 1, -.4)), stand=(0, 1)))
    keys.append(dict(t=s + .25, pelvis=(X + .05, Y - .74, .72), up=(-.36, -.50, 1), front=(-1, -.2, .05), chest=(-.05, -.15, 0),
                     feet=((X - .12, lead, .09), (X + .02, Y + .30, .14)), knees=((-1, -.7, .1), (-1, -.5, 0)),
                     hands=((X - .52, Y - 1.12, 1.02), (X - .50, Y - .62, 1.0)), elbows=((.2, -.7, -.6), (.2, .8, -.6)), stand=(1, 0)))
    keys.append(dict(t=s + .37, pelvis=(X, Y - 1.28, 1.00), up=(-.20, -.95, 1), front=(-1, -.1, .25), chest=(0, -.2, .1),
                     feet=((X - .06, lead - .02, .15), (X - .10, Y - .52, .52)), knees=((-1, .1, .2), (-1, -.5, .5)),
                     hands=((X - .36, Y - 2.02, 1.86), (X - .40, Y - 1.62, 1.86)), elbows=((-.4, .3, -1), (-.2, 1, -.5)), stand=(1, 0)))
    b = at(s + .56)
    keys.append(dict(t=s + .56, pelvis=(X - .05, Y - 1.94, 1.20), up=(-.08, -1.35, .92), front=(-1, .05, .25), chest=(0, -.15, .22),
                     feet=((X + .18, Y - 1.10, .62), (X - .02, Y - 1.16, .95)), knees=((-1, .2, .1), (-1, -.3, .5)),
                     hands=(b + np.array([.16, .21, -.13]), b + np.array([.10, .46, -.02])), elbows=((-.4, .5, -1), (-.3, .8, .4)), stand=(0, 0)))
    keys.append(dict(t=s + .70, pelvis=(X - .06, Y - 2.38, 1.03), up=(-.05, -1.5, .30), front=(-1, .1, .05), chest=(0, -.1, .1),
                     feet=((X + .30, Y - 1.54, .72), (X + .08, Y - 1.62, 1.02)), knees=((-1, .2, .1), (-1, -.1, .5)),
                     hands=((X - .26, Y - 3.55, 1.66), (X - .22, Y - 3.42, 1.74)), elbows=((-.3, .3, -1), (-.3, .4, .8)), stand=(0, 0)))
    keys.append(dict(t=s + .88, pelvis=(X - .05, Y - 2.86, .42), up=(-.06, -1.5, .10), front=(-1, .05, -.25), chest=(0, 0, .10),
                     feet=((X + .34, Y - 2.02, .34), (X + .12, Y - 2.12, .66)), knees=((-1, .1, 0), (-1, .1, .4)),
                     hands=((X - .36, Y - 3.86, .42), (X - .46, Y - 3.62, .62)), elbows=((-.4, 0, -1), (-.4, .4, .7)), stand=(0, 0)))
    keys.append(dict(t=s + 1.02, pelvis=(X - .04, Y - 3.05, .19), up=(-.08, -1.5, .06), front=(-1, .05, -.35), chest=(0, 0, .06),
                     feet=((X + .24, Y - 2.26, .12), (X - .10, Y - 2.36, .30)), knees=((-1, .1, -.05), (-1, .1, .3)),
                     hands=((X - .42, Y - 3.98, .10), (X - .50, Y - 3.60, .14)), elbows=((-.4, .2, .5), (-.4, .6, .7)), stand=(0, 0)))
    keys.append(dict(t=s + 1.45, pelvis=(X - .08, Y - 3.18, .165), up=(-.12, -1.5, .10), front=(-.75, .05, -.8), chest=(0, 0, .16),
                     feet=((X + .30, Y - 2.40, .10), (X - .16, Y - 2.52, .18)), knees=((-1, .1, -.3), (-1, .1, .1)),
                     hands=((X - .46, Y - 3.96, .06), (X - .50, Y - 3.52, .07)), elbows=((-.5, .4, .6), (-.4, .8, .6)), stand=(0, 0)))
    keys.append(dict(t=s + 2.3, pelvis=(X - .10, Y - 3.18, .17), up=(-.2, -1.5, .34), front=(-.55, .12, -.9), chest=(0, .05, .34),
                     feet=((X + .34, Y - 2.42, .10), (X - .14, Y - 2.56, .14)), knees=((-1, .1, -.4), (-1, .1, 0)),
                     hands=((X - .44, Y - 3.86, .06), (X - .44, Y - 3.30, .07)), elbows=((-.5, .5, .8), (-.4, .9, .7)), stand=(0, 0)))
    last = dict(keys[-1])
    last['t'] = max(end, s + 2.4)
    keys.append(last)

    def eyes(t):
        i = np.clip(np.round((t - begin) * f.RATE).astype(int), 0, len(ball) - 1)
        return f.gaussian(ball[i, :3], 4.)
    seq = keyed(keys, begin, end, eyes)
    seq.root, seq.q = f.gaussian(seq.root, 1.6), f.qnorm(f.gaussian(f.continuous(seq.q), 1.6))
    return seq


# ---- tricks ---------------------------------------------------------------------------------------
# Nobody has recorded the feints of the great dribblers for everybody's use. The run under them is a
# recorded one; the feet are led round the ball in it, the body leans with them, and where the whole
# body does something no run has (the rainbow, the slide) it is keyed, like the keeper.
def course(seq, sigma=14.):
    """Where he is going: a unit vector for every frame [n, 2]."""
    v = f.gaussian(np.gradient(seq.root[:, :2], axis=0), sigma)
    return v / np.maximum(np.linalg.norm(v, axis=1), 1e-6)[:, None]


def swings(p, side, start, end):
    """When a boot is in the air between two seconds: [(lift, landing)] in seconds."""
    on = p.seq.contact[:, side] > .5
    out, i, last = [], p.index(start), p.index(end)
    while i < last:
        if on[i - 1] and not on[i]:
            j = i
            while j < len(on) - 1 and not on[j]:
                j += 1
            if j - i > 12:
                out.append((p.begin + (i - 1) / f.RATE, p.begin + j / f.RATE))
            i = j
        i += 1
    return out


def soft(keys, t):
    """Values at the times t through keys [(t, ...)], without overshoot, still outside of them."""
    ts, ys = np.array([k[0] for k in keys], float), np.array([k[1:] for k in keys], float)
    out = np.stack([Lens.monotone(ts, ys[:, c], np.clip(t, ts[0], ts[-1])) for c in range(ys.shape[1])], 1)
    return out


def sway(p, keys):
    """The body of a feint: [(t, to his left m, down m, turn to the left rad, lean to the left rad)].
    The boots stay where they are."""
    seq = p.seq
    t = p.begin + np.arange(len(seq)) / f.RATE
    inside = (t >= keys[0][0]) & (t <= keys[-1][0])
    k = soft(keys, t) * inside[:, None]
    way = course(seq)
    left = np.stack([-way[:, 1], way[:, 0]], 1)
    pos, world = seq.fk()
    feet = [(pos[:, leg[2]].copy(), world[:, leg[2]].copy()) for leg in f.LEGS]
    chest, head = world[:, 1].copy(), world[:, 2].copy()
    seq.root[:, :2] += left * k[:, :1]
    seq.root[:, 2] -= k[:, 1]
    ahead = np.stack([way[:, 0], way[:, 1], np.zeros(len(seq))], 1)
    turn = f.qmul(f.qaxis(f.UP, k[:, 2]), f.qaxis(ahead, -k[:, 3]))
    seq.q[:, 0] = f.qmul(turn, world[:, 0])
    # the chest goes further than the hips, the head stays with the ball
    more = f.qmul(f.qaxis(f.UP, k[:, 2] * 1.35), f.qaxis(ahead, -k[:, 3] * 1.7))
    seq.q[:, 1] = f.qmul(f.qinv(seq.q[:, 0]), f.qmul(more, chest))
    seq.q[:, 2] = f.qmul(f.qinv(f.qmul(more, chest)), f.qmul(f.qpow(more, .35), head))
    for side, (ankle, boot) in enumerate(feet):
        f.solve_leg(seq, side, ankle, np.ones(len(seq)))
        knee = seq.fk()[1][:, f.LEGS[side][1]]
        seq.q[:, f.LEGS[side][2]] = f.qmul(f.qinv(knee), boot)


def footwork(p, side, keys, where):
    """The boot led round the ball: keys [(t, ahead, to his left, height)] from the ball (`where`(t)
    gives its place); before the first and after the last key the boot is where the run has it."""
    seq = p.seq
    t = p.begin + np.arange(len(seq)) / f.RATE
    way = course(seq)
    left = np.stack([-way[:, 1], way[:, 0]], 1)
    pos, _ = seq.fk()
    ankle = pos[:, f.LEGS[side][2]]
    moves = []
    for key in keys:
        i = p.index(key[0])
        if len(key) == 2:  # back in the run
            moves.append((key[0], 0., 0., 0.))
            continue
        b = np.asarray(where(key[0]), float)[:2]
        target = np.array([*(b + way[i] * key[1] + left[i] * key[2]), key[3]])
        moves.append((key[0], *(target - ankle[i])))
    inside = (t >= moves[0][0]) & (t <= moves[-1][0])
    f.solve_leg(seq, side, ankle + soft(moves, t) * inside[:, None], np.ones(len(seq)))
    # The boot looks where he looks, the toes a little down in the air and flat on the turf: in the
    # run they hang behind him at this moment.
    pos, world = seq.fk()
    _, knee, foot = f.LEGS[side]
    w = f.smooth((t - moves[0][0]) / .14) * f.smooth((moves[-1][0] - t) / .22)
    level = f.qmul(f.qaxis(f.UP, f.heading(seq.q[:, 0]) + math.pi / 2), f.qaxis(np.array([1., 0, 0]), .34 * f.smooth((pos[:, foot, 2] - .10) / .09)))
    seq.q[:, foot] = f.qmul(f.qinv(world[:, knee]), f.qlerp(world[:, foot], level, w))


def stepover(p, side, swing, where):
    """The boot of `side` flies from behind the ball round its front to the outside; the body falls to
    that side and comes back. Returns the second it lands."""
    a, b = swing
    d = b - a
    s = 1. if side == 0 else -1.  # his left is positive
    footwork(p, side, [(a, 0), (a + .22 * d, -.27, -s * .02, .17), (a + .45 * d, .03, -s * .20, .20), (a + .64 * d, .27, s * .00, .21),
                       (a + .83 * d, .13, s * .25, .17), (b, -.06, s * .36, .092), (b + .16, -.06 - .0, s * .36, .092), (b + .42, 0)], where)
    sway(p, [(a - .06, 0, 0, 0, 0), (a + .5 * d, -s * .02, .03, -s * .16, s * .03), (b + .03, s * .10, .085, s * .24, s * .15),
             (b + .17, s * .06, .06, s * .10, s * .08), (b + .42, 0, 0, 0, 0)])
    return b


def rainbow(at, place, way, speed=2.3):
    """The ball between his boots, rolled up the calf of the standing leg by the other one and flicked
    by the heel over his own head and the man in front of him. Second `at`: the heel meets the ball.
    Returns ((first second, Seq), the ball while his feet have it: [(t, x, y, z)])."""
    # in a frame of its own: he comes along -y, x is his left; y = 0: the boot he stands on
    v = speed
    def key(t, z, right, left, lean, hands, chest=.0, stand=(0, 0), front=(0, -1, 0), roll=0.):
        y = -(v * t + .42)  # the pelvis
        return dict(t=t, pelvis=(0, y, z), up=(roll, -lean, 1), front=front, chest=(0, -chest, 0),
                    feet=((left[0], -left[1], left[2]), (right[0], -right[1], right[2])),
                    knees=((.14, -1, -.1), (-.14, -1, -.1)),
                    hands=tuple((s * h[0], y - h[1], z + h[2]) for s, h in ((1, hands[0]), (-1, hands[1]))),
                    elbows=((.7, .8, -.3), (-.7, .8, -.3)), stand=stand)
    out = ((.46, .05, .22), (.46, .05, .22))
    keys = [
        key(-.82, .93, (-.10, -1.30, .22), (.11, -1.02, .09), .10, ((.32, -.14, .10), (.32, .22, .16)), stand=(1, 0)),
        key(-.64, .92, (-.10, -.52, .20), (.11, -1.02, .10), .10, ((.36, .10, .12), (.36, .06, .12)), stand=(1, 0)),
        key(-.50, .90, (-.09, .0, .092), (.12, -.92, .20), .12, ((.42, .14, .14), (.42, -.02, .16)), .03, (0, 1)),
        key(-.34, .90, (-.09, .0, .09), (.03, -.40, .15), .16, ((.48, .10, .18), (.50, .0, .22)), .06, (0, 1), roll=-.04),
        key(-.20, .91, (-.09, .0, .09), (-.05, -.34, .26), .22, ((.54, .06, .26), (.56, .04, .30)), .08, (0, 1), roll=-.06),
        key(-.09, .93, (-.09, -.02, .12), (-.05, -.36, .40), .26, ((.58, .06, .34), (.58, .06, .36)), .10, (0, 1), roll=-.05),
        key(.0, .98, (-.08, -.22, .47), (.03, -.18, .40), .28, ((.60, .02, .38), (.60, .02, .38)), .10),
        key(.09, 1.0, (-.09, -.36, .72), (.10, .16, .26), .24, ((.58, .0, .36), (.58, .0, .36)), .06),
        key(.22, .93, (-.10, -.22, .56), (.11, .66, .092), .16, ((.44, .06, .22), (.44, -.04, .20)), .02, (1, 0)),
        key(.38, .92, (-.10, .52, .30), (.11, .66, .09), .13, ((.34, .20, .16), (.34, -.16, .10)), .0, (1, 0)),
        key(.52, .93, (-.10, 1.30, .10), (.11, .72, .16), .12, ((.32, .26, .16), (.32, -.20, .10)), .0, (0, 1)),
        key(.66, .93, (-.10, 1.30, .09), (.11, 1.30, .30), .12, ((.32, .10, .14), (.32, .02, .12)), .0, (0, 1))]
    seq = keyed(keys, keys[0]['t'], keys[-1]['t'])
    seq.root, seq.q = f.gaussian(seq.root, 1.5), f.qnorm(f.gaussian(f.continuous(seq.q), 1.5))
    turn = math.atan2(way[1], way[0]) + math.pi / 2
    seq = seq.turned(turn, (0, 0), place)
    r = f.qaxis(f.UP, np.array(turn))
    # the ball: caught between the heel and the toes, up the calf, off the heel
    held = [(-.50, 0., -.24, RADIUS), (-.34, -.03, -.22, RADIUS), (-.20, -.06, -.215, .22), (-.09, -.07, -.235, .36), (.0, -.08, -.36, .53)]
    ball = [(at + t, *(f.qrot(r, np.array([x, -y, 0.]))[:2] + np.asarray(place, float)), z) for t, x, y, z in held]
    return (at + keys[0]['t'], seq), ball


def tackle(at, place, way, speed=5.4, after=1.6, far=2.1):
    """A slide: at second `at` he is on the turf, his boot reaches `place` when he has slid most of
    `far` metres. He stays there and looks after the ball. Returns (first second, Seq)."""
    slow = 2 * far / speed  # seconds of the slide
    def travel(t):
        return speed * t if t < 0 else speed * t - speed * t * t / (2 * slow) if t < slow else far
    def key(t, z, lead, other, back, hands, stand=(0, 0), side=.0, chest=0.):
        y = -travel(t)
        return dict(t=t, pelvis=(side, y, z), up=(-side * 2., back, 1 if back < .8 else .75), front=(-.25, -1, .1), chest=(0, -chest, 0),
                    feet=((other[0], y - other[1], other[2]), (lead[0], y - lead[1], lead[2])),
                    knees=((.75, -.8, .15), (-.15, -.5, .8)),
                    hands=((hands[0][0], y - hands[0][1], hands[0][2]), (hands[1][0], y - hands[1][1], hands[1][2])),
                    elbows=((.6, .9, .2), (-.6, .9, .1)), stand=stand)
    keys = [
        key(-.42, .92, (-.10, -.44, .28), (.11, .10, .09), -.12, ((.34, .10, 1.06), (-.34, -.16, 1.02)), (1, 0)),
        key(-.26, .84, (-.10, .20, .16), (.12, -.22, .09), .02, ((.42, -.06, 1.02), (-.44, .06, 1.06)), (1, 0)),
        key(-.12, .60, (-.10, .62, .13), (.16, -.20, .10), .34, ((.48, -.30, .74), (-.52, .02, .96)), (0, 0), .02),
        key(.02, .30, (-.10, .80, .12), (.24, .16, .11), .80, ((.42, -.52, .30), (-.56, -.06, .74)), (0, 0), .05),
        key(.16, .165, (-.10, .86, .11), (.30, .26, .10), .95, ((.40, -.52, .07), (-.58, .02, .66)), (0, 0), .06, .1),
        key(slow * .6, .155, (-.10, .87, .11), (.32, .28, .10), .90, ((.42, -.50, .06), (-.56, .06, .62)), (0, 0), .06, .12),
        key(slow, .16, (-.10, .84, .11), (.32, .28, .10), .62, ((.42, -.44, .06), (-.46, .02, .46)), (0, 0), .06, .15),
        key(slow + .45, .16, (-.11, .74, .10), (.32, .28, .10), .34, ((.40, -.38, .06), (-.42, -.34, .08)), (0, 0), .05, .10),
        key(max(after, slow + .8), .16, (-.11, .72, .10), (.32, .28, .10), .30, ((.40, -.38, .06), (-.42, -.36, .07)), (0, 0), .05, .06)]
    seq = keyed(keys, keys[0]['t'], keys[-1]['t'])
    seq.root, seq.q = f.gaussian(seq.root, 1.6), f.qnorm(f.gaussian(f.continuous(seq.q), 1.6))
    seq.contact[:] = 0
    turn = math.atan2(way[1], way[0]) + math.pi / 2
    unit = np.asarray(way, float) / np.linalg.norm(way)
    return at + keys[0]['t'], seq.turned(turn, (0, 0), np.asarray(place, float) - unit * (far + .85))


def calf(t, held):
    """The place of the ball in his feet."""
    return soft(held, np.atleast_1d(np.asarray(t, float)))[0]


# Who plays against them. `way`: places with the speed at the start and at the end; `timed`: where he is
# when, and whom he keeps his eyes and his front on (a star, or the ball) from a second on.
SPAIN = [
    dict(way=[(-9., -1.6), (-15., 1.0), (-21., .4), (-26., 1.5)], v=(2.4, 1.2)),       # closes Farrukh down, too late
    dict(way=[(9.3, 19.5), (3.8, 16.2), (-1.1, 13.9), (-1.2, 9.6), (5., 5.), (12., 4.), (24., 5.)], v=(1.6, 2.)),
    dict(timed=[(0., 12., 6.), (3., 10.6, 5.2), (5.4, 9.8, 4.0), (6.4, 10.5, 3.4), (7.5, 12.0, 2.95), (8.3, 13.0, 2.7), (8.9, 13.35, 2.62), (9.5, 13.3, 2.45),
                (10.1, 13.6, 2.2), (11., 14.2, 1.7), (12.5, 15.4, 1.0), (15., 19., .2), (18., 27., .2), (23., 36., .5)],
         faces=((0., 'neymar'), (8.85, 'ball'), (10.2, None))),                                      # over his head
    dict(timed=[(0., 24., -14.), (6., 26.4, -12.6), (12.4, 29.6, -11.6), (13.6, 29.0, -11.8), (14.05, 28.4, -12.3), (14.4, 27.9, -13.0), (14.9, 27.6, -13.4),
                (15.6, 27.6, -13.5), (16.6, 27.8, -13.3), (18., 29.4, -12.4), (23., 37., -8.)],
         faces=((0., 'messi'), (14.7, 'ball'), (17.4, None))),                                       # bites, and Messi is gone
    dict(timed=[(0., 34., 7.), (8., 36.5, 5.4), (13., 38., 4.0), (16.4, 35.2, 3.9), (17.1, 34.9, 3.55), (17.7, 35.2, 3.5), (18.15, 35.7, 4.1), (18.7, 36.3, 4.9), (19.4, 36.8, 5.3), (20.2, 37.6, 5.0), (23., 42., 3.)],
         faces=((0., 'ball'), (16., 'ronaldo'), (19.55, 'ball'))),                                    # the stepovers send him the wrong way
    dict(way=[(38., -8.), (41., -6.8), (42.4, -5.2), (42.6, -3.6), (44.2, -2.4)], v=(.8, .8)),
    dict(way=[(-8., 7.5), (4., 13.6), (18., 11.4), (28., 6.6)], v=(2., 5.), slide=(T5 - .20, (35.8, 4.35), (.95, -.30), 5.4)),  # the last hope
    dict(way=[(20., -1.), (24., -3.), (27.4, -5.6)], v=(1., 4.6), slide=(14.58, (28.5, -11.0), (.12, -1.), 5.)),    # and past this one
    dict(way=[(22., 20.), (28., 17.), (36., 13.5), (43., 9.), (47., 6.)], v=(1.2, 1.5)),
    dict(way=[(12., 0.), (22., -1.), (31., -2.2), (38., -2.), (42., -1.6)], v=(1.8, 1.))]
UZBEKISTAN = [dict(way=[(-5., 25.), (10., 24.), (28., 18.), (45., 9.)], v=(2., 2.)), dict(way=[(-27., -9.), (-10., -8.), (8., -7.), (28., -3.)], v=(1.6, 2.)),
              dict(way=[(-36., 8.), (-24., 6.), (-8., 5.), (12., 6.)], v=(1.5, 2.))]


class Lens:
    """The film clock: shots one after another, each with its own curve of scene time."""

    def __init__(self):
        self.shots, self.now = [], 0.

    def shot(self, warp, camera):
        """`warp`: [(film seconds of the shot, scene second)], `camera`(t, u, s) -> eye, focus, fov
        for scene seconds t, the part of the shot u (0..1) and its seconds s (arrays)."""
        long = warp[-1][0]
        n = int(round(long * f.RATE)) + 13  # a little more than is shown
        s = np.arange(n) / f.RATE
        ts, ys = np.array([w[0] for w in warp], float), np.array([w[1] for w in warp], float)
        t = self.monotone(ts, ys, s)
        eye, focus, fov = camera(t, np.clip(s / long, 0, 1), s)
        out = np.zeros((n, 8))
        out[:, 0:3], out[:, 3:6], out[:, 6], out[:, 7] = eye, focus, fov, t
        self.shots.append((self.now, out))
        self.now += long

    @staticmethod
    def monotone(ts, ys, x):
        h, d = np.diff(ts), np.diff(ys) / np.diff(ts)
        m = np.concatenate([[d[0]], [0 if a * b <= 0 else 2 * a * b / (a + b) for a, b in zip(d, d[1:])], [d[-1]]])
        i = np.clip(np.searchsorted(ts, x) - 1, 0, len(ts) - 2)
        u = (x - ts[i]) / h[i]
        over = u > 1
        v = np.clip(u, 0, 1)
        y = ((1 + 2 * v) * (1 - v) ** 2 * ys[i] + v * (1 - v) ** 2 * h[i] * m[i] + v * v * (3 - 2 * v) * ys[i + 1] +
             v * v * (v - 1) * h[i] * m[i + 1])
        return np.where(over, ys[-1] + (x - ts[-1]) * m[-1], y)


def ease(u):
    return f.smooth(u)[:, None]


def vec(*c):
    return np.array(c, float)[None, :]


def hand(s, amount, seed=0.):
    """The life of a stabilised camera: slow and tiny."""
    return np.stack([np.sin(s * 1.3 + seed) + .4 * np.sin(s * 2.9 + 2 * seed), .8 * np.cos(s * 1.1 + seed),
                     .6 * np.sin(s * 1.7 + 1 + seed)], 1) * amount


def give_way(seq, others, room=1.05):
    """Nobody runs through anybody: where he would, his path bends round the other man in good time."""
    n = len(seq)
    for _ in range(12):
        worst = None
        for o in others:
            d = seq.root[:, :2] - o.root[:n, :2]
            far = np.linalg.norm(d, axis=1)
            k = int(np.argmin(far))
            if far[k] < room - .02 and (worst is None or far[k] < worst[0]):
                worst = (far[k], k, d, o)
        if worst is None:
            return
        near, k, d, o = worst
        a, b = max(0, k - 6), min(n - 1, k + 6)
        way = (d[b] - d[a]) / max(np.linalg.norm(d[b] - d[a]), 1e-6)  # how he passes him
        side = np.array([-way[1], way[0]])
        side *= 1. if side @ d[k] >= 0 else -1.
        t = (np.arange(n) - k) / f.RATE
        seq.root[:, :2] += side * (room - near) * np.exp(-.5 * (t / 1.4) ** 2)[:, None]


def attack_film(takes):
    gait, stars, ball, first = attack(takes)
    begin, end = FILM
    goal = GOAL_AT
    path = ball.track()
    n = len(path)
    clock = begin + np.arange(n) / f.RATE
    out = {}
    eyes_ball = f.gaussian(path[:, :3], 6.)
    names = ('farrukh', 'abdu', 'neymar', 'messi', 'ronaldo')
    kicks = (T1, T2, T3, T4, T5)
    # whom the passer looks at just before he plays it, then the ball again
    for i, (name, p) in enumerate(zip(names, stars)):
        target = eyes_ball.copy()
        if i < RONALDO:
            t = kicks[i]
            w = (f.smooth((clock - (t - 1.15)) / .2) * f.smooth((t - .42 - clock) / .2))[:, None]
            target = target * (1 - w) + (stars[i + 1].seq.root[:, :] + np.array([0, 0, 1.5])) * w
        else:
            w = f.smooth((clock - T5 - .15) / .3)[:, None]
            target = target * (1 - w) + np.array([55., -3., 1.6]) * w
        f.drop_to_turf(p.seq)
        far = f.lock_feet(p.seq)
        f.look(p.seq, target, np.full(n, .85))
        f.arms_clear(p.seq)
        k = p.index(kicks[i])
        gap = f.reach_ball(p.seq, 1, k, path[k, :3])
        print('   %-8s steps %.0f mm, the boot met the ball at %.0f mm' % (name, far * 1000, gap * 1000))
        out[name] = (begin, p.seq)
    out['keeper'] = (begin, keeper(path, T5, goal, begin, end))
    seen = {name: p.seq.root[:, :2] for name, p in zip(names, stars)}
    seen['ball'] = eyes_ball[:, :2]
    for team, group in (('es', SPAIN), ('uz', UZBEKISTAN)):
        for i, plan in enumerate(group):
            p = Player(gait, begin, end)
            if 'timed' in plan:
                def face(t, pos, yaw, faces=plan['faces']):
                    k = np.clip(np.round((t - begin) * f.RATE).astype(int), 0, n - 1)
                    want = np.stack([np.cos(yaw), np.sin(yaw)], 1)
                    for since, whom in faces:
                        w = f.smooth((t - since) / .30)[:, None]
                        if whom is None:
                            new = np.stack([np.cos(yaw), np.sin(yaw)], 1)
                        else:
                            new = seen[whom][k] - pos
                            new = new / np.maximum(np.linalg.norm(new, axis=1), .3)[:, None]
                        want = want * (1 - w) + new * w
                    return f.gaussian(np.unwrap(np.arctan2(want[:, 1], want[:, 0])), 11.)
                p.run(begin, end, timed=plan['timed'], face=face, phase=(begin, (i * .37) % 1)).build()
            elif 'slide' in plan:
                slide = tackle(*plan['slide'][:3], speed=plan['slide'][3], after=2.2)
                p.run(begin, slide[0] + .12, plan['way'], v0=plan['v'][0])
                p.clip(slide, .20).build()
            else:
                p.run(begin, end, plan['way'], v0=plan['v'][0], v1=plan['v'][1], phase=(begin, (i * .37) % 1)).build()
                give_way(p.seq, [s for k, (_, s) in out.items() if k != 'keeper'])
            f.drop_to_turf(p.seq)
            f.lock_feet(p.seq)
            f.look(p.seq, eyes_ball, np.full(n, .8))
            f.arms_clear(p.seq)
            out['%s%d' % (team, i)] = (begin, p.seq)
    out['ball'] = (begin, path)
    # -- the lens --
    def man(p, sigma=30.):
        r = f.steady(p.seq.root[:, :2], sigma)
        return lambda t: np.stack([np.interp(t, clock, r[:, 0]), np.interp(t, clock, r[:, 1]), np.zeros(len(t))], 1)
    b_soft = f.gaussian(path[:, :3], 9.)
    ball_at = lambda t: np.stack([np.interp(t, clock, b_soft[:, c]) for c in range(3)], 1)
    ball_true = lambda t: np.stack([np.interp(t, clock, path[:, c]) for c in range(3)], 1)
    F, A, N, M, R = (man(p) for p in stars)
    step = lambda t, a, b: f.smooth((t - a) / (b - a))[:, None]
    up = lambda z: vec(0, 0, z)
    lens = Lens()

    def s0(t, u, s):  # Farrukh finds Abdujabborov: one move from the man to the pass to the man
        w1, w2 = step(t, T1 + .02, T1 + .55), step(t, T1 + .45, first['abdu'] + .15)
        focus = F(t) + up(.95)
        focus = focus * (1 - w1) + (ball_at(t) + up(.55)) * w1
        focus = focus * (1 - w2) + (A(t) + up(.95)) * w2
        eye = F(np.minimum(t, T1 + .1)) + vec(-1.2, -5.0, 1.05) + ease(u) * vec(1.6, .5, .45)
        return eye + hand(s, .006), focus, 41 - 13 * step(t, T1 + .1, first['abdu'] + .3)[:, 0]
    lens.shot([(0, .55), (3.0, 3.55)], s0)

    def s1(t, u, s):  # over Abdujabborov's shoulder: the ball he sends and the man it goes to
        w1, w2 = step(t, T2 + .04, T2 + .5), step(t, T2 + .5, first['neymar'] + .1)
        focus = (A(t) + up(1.0)) * (1 - w1) + (ball_at(t) + up(.6)) * w1
        focus = focus * (1 - w2) + (N(t) + up(1.0)) * w2
        eye = A(np.minimum(t, T2)) + vec(-3.0, 3.9, 1.62) + ease(u) * vec(.7, -.8, -.12)
        return eye + hand(s, .006, 1.), focus, 40 - 14 * step(t, T2 + .1, first['neymar'] + .2)[:, 0]
    lens.shot([(0, 3.55), (2.40, 5.95)], s1)

    def n1(t, u, s):  # Neymar comes at his man: the boots fly round the ball
        eye = N(t) + vec(6.7, -1.45, .56) + ease(u) * vec(-1.2, .05, .08)
        return eye + hand(s, .005, 2.), N(t) + vec(.35, .12, .78), 26 - 1. * u
    lens.shot([(0, 6.0), (.30, 6.27), (2.30, 7.88)], n1)

    def n2(t, u, s):  # the rainbow, from the side: up the calf, off the heel, over both
        w = step(t, TR - .05, TR + .45)
        eye = vec(11.3, -3.75, .52) + ease(u) * vec(.7, .25, .10)
        return eye + hand(s, .004, 2.5), vec(10.6, 2.6, .92) + vec(1.15, 0, .62) * w, 34 + 3 * u
    lens.shot([(0, TR - .52), (.55, TR - .16), (1.30, TR + .02), (2.30, TR + .30), (3.05, TR + .62)], n2)

    def n3(t, u, s):  # he goes round the man and the ball falls before his feet
        eye = N(t) + vec(-3.3, 2.5, .95) + ease(u) * vec(.6, .3, -.15)
        w = step(t, TR + .62, TR + 1.2)
        return eye + hand(s, .006, 3.), N(t) + vec(.9, -.2, 1.62) - vec(0, 0, .68) * w, 47 - 4 * u
    lens.shot([(0, TR + .60), (1.60, TR + 2.0)], n3)

    def n4(t, u, s):  # and he sees Messi
        w1, w2 = step(t, T3 + .03, T3 + .5), step(t, T3 + .45, first['messi'] + .1)
        focus = (N(t) + up(.95)) * (1 - w1) + (ball_at(t) + up(.6)) * w1
        focus = focus * (1 - w2) + (M(t) + up(1.0)) * w2
        eye = N(np.minimum(t, T3)) + vec(-2.6, 4.2, 1.55) + ease(u) * vec(.6, -.7, -.12)
        return eye + hand(s, .006, 3.4), focus, 40 - 14 * step(t, T3 + .1, first['messi'] + .2)[:, 0]
    lens.shot([(0, TR + 2.32), (2.20, first['messi'] + .06)], n4)

    def m1(t, u, s):  # Messi, from the front: the first one bites
        eye = M(t) + vec(7.4, 2.3, .52) + ease(u) * vec(-2.0, -.2, .10)
        return eye + hand(s, .004, 4.), M(t) + vec(.2, 0, .82), 26 + 2 * u
    lens.shot([(0, 13.20), (.65, 13.82), (2.05, 14.74)], m1)

    def m2(t, u, s):  # beside him, close to the turf: the second one slides into nothing
        eye = M(t) + vec(1.7, -3.7, .40) + ease(u) * vec(-1.5, .3, .16)
        return eye + hand(s, .005, 4.4), M(t) + vec(.1, .3, .66), 37 - 3 * u
    lens.shot([(0, 14.66), (.30, 14.86), (1.55, 15.42), (1.80, 15.60)], m2)

    def m3(t, u, s):  # and rolls it across the box
        w1, w2 = step(t, T4 + .03, T4 + .45), step(t, T4 + .35, T4 + .95)
        focus = (M(t) + up(.92)) * (1 - w1) + (ball_at(t) + up(.6)) * w1
        focus = focus * (1 - w2) + (R_(t) + up(1.0)) * w2
        eye = M(np.minimum(t, T4)) + vec(-1.9, -4.7, 1.15) + ease(u) * vec(1.0, .4, .35)
        return eye + hand(s, .006, 5.), focus, 38 - 9 * step(t, T4, T4 + .9)[:, 0]
    R_ = R
    lens.shot([(0, 15.50), (1.52, T4 + .98)], m3)

    def r1(t, u, s):  # Ronaldo and the last man: two stepovers, low, from the front
        eye = R(t) + vec(6.0, -1.9, .50) + ease(u) * vec(-1.1, .1, .10)
        return eye + hand(s, .004, 5.5), R(t) + vec(.35, .08, .78), 27 - 1. * u
    lens.shot([(0, T4 + 1.02), (.30, T4 + 1.28), (1.95, T5 - .88)], r1)

    D = T5 - 11.85  # the shot itself is a film of its own, set to the second of the strike

    def s4(t, u, s):  # Ronaldo comes to the ball, from the front
        eye = vec(42.2, .15, .60) + ease(u) * vec(-1.5, .25, -.08)
        return eye + hand(s, .004, 4.), R(t) * vec(.7, .7, 1) + vec(35.3, 2.6, 0) * vec(.3, .3, 1) + up(.98), 25 + 3 * u
    lens.shot([(0, D + 10.98), (.45, D + 11.36), (1.30, D + 11.70)], s4)

    strike = np.array([35.3, 2.6, 0.])

    def s5(t, u, s):  # the strike: the backswing, the boot through the ball, the leg flying on
        eye = strike[None] + vec(2.15, -2.45, .30) + ease(u) * vec(.25, -.25, .22)
        focus = strike[None] + vec(-.10, .15, .62) + ease(u) * vec(.15, .0, .22)
        return eye, focus, 40 + 2 * u
    lens.shot([(0, D + 11.56), (.50, D + 11.70), (1.25, D + 11.80), (1.95, D + 11.875), (2.35, D + 12.00), (2.60, D + 12.12)], s5)

    aim = np.array([55., -3.22, 2.14]) - np.array([35.3, 2.6, .11])
    aim /= np.linalg.norm(aim)
    side = np.cross(aim, [0, 0, 1.])
    side /= np.linalg.norm(side)

    def s6(t, u, s):  # with the ball
        k = ease(u)
        eye = ball_true(t) - aim[None] * (1.05 + .85 * k) + side[None] * (.42 - .30 * k) + up(.20) + up(.12) * k
        focus = ball_true(t) + aim[None] * 6 + up(.12)
        return eye, focus, 46 + 6 * u
    lens.shot([(0, D + 11.93), (.7, D + 12.10), (1.55, D + 12.33)], s6)

    def s7(t, u, s):  # the keeper: every inch, and a hand too short
        eye = vec(49.4, -6.0, .78) + ease(u) * vec(.7, .35, .22)
        focus = vec(54.0, -1.0, 1.20) + step(t, D + 12.05, D + 12.55) * vec(.1, -1.35, .38)
        return eye + hand(s, .004, 5.), focus, 39 - 3 * u
    lens.shot([(0, D + 11.98), (.45, D + 12.22), (1.9, D + 12.545), (2.25, D + 12.64)], s7)

    def s8(t, u, s):  # from behind the net
        eye = vec(58.6, -4.9, 1.55) + ease(u) * vec(-.2, .5, -.15)
        return eye, vec(55.2, -2.7, 1.72) + ease(u) * vec(0, .2, -.2), np.full(len(t), 52.)
    lens.shot([(0, D + 12.46), (.55, D + 12.58), (1.15, D + 12.90), (1.5, D + 13.25)], s8)
    for i, (start, data) in enumerate(lens.shots):
        out['cam%02d' % i] = (start, data)
    print('   film %.2f s' % lens.now)
    return out


# ---- joy ------------------------------------------------------------------------------------------
# A scene of joy in its own frame: the scorer runs along +y to the stand and is at (0, 0) when he
# gets there; the lens works from the side of the stand.
def facing(seq, way, place, at=0):
    """The take turned to look along `way` (rad) with the pelvis of frame `at` over `place`."""
    n = max(1, min(12, len(seq) - at))
    mean = np.unwrap(f.heading(seq.q[at:at + n, 0])).mean()
    return seq.turned(way - mean, seq.root[at, :2], place)


def window(t, a, b, rise=.35, fall=.35):
    return f.smooth((t - a) / rise) * f.smooth((b - t) / fall)


def gesture(player, w, left=None, right=None, poles=None):
    """Hands led by the chest: `left` / `right` (t) -> [n, 3] in the frame of the chest
    (x to his left, -y ahead, z up), with the weight w(t)."""
    seq = player.seq
    t = player.begin + np.arange(len(seq)) / f.RATE
    use = w(t)
    if use.max() <= 0:
        return
    for side, where in ((0, left), (1, right)):
        if where is None:
            continue
        pos, world = seq.fk()
        v = np.broadcast_to(np.asarray(where(t), float), (len(seq), 3)).copy()
        target = pos[:, 1] + f.qrot(world[:, 1], v)
        pole = None
        if poles is not None:
            p = np.broadcast_to(np.asarray(poles[side], float), (len(seq), 3)).copy()
            pole = f.qrot(world[:, 1], p)
        f.solve_arm(seq, side, target, use, pole)


def lean(player, w, pitch, roll=None):
    """The chest goes back (pitch < 0) or forward and the head with it, half of it."""
    seq = player.seq
    t = player.begin + np.arange(len(seq)) / f.RATE
    use = w(t)
    seq.q[:, 1] = f.qmul(f.qaxis(np.array([1., 0, 0]), pitch * use), seq.q[:, 1])
    seq.q[:, 2] = f.qmul(f.qaxis(np.array([1., 0, 0]), pitch * .5 * use), seq.q[:, 2])


def embrace(who, whom, w, high=0, beside=False):
    """Arms round him: one hand over the shoulder, the other round the back (`high`: which). Who
    stands beside him has one arm round his shoulders and pats his chest with the other hand."""
    seq, other = who.seq, whom.seq
    t = who.begin + np.arange(len(seq)) / f.RATE
    use = w(t)
    pos, world = other.fk()
    chest = pos[:, 1]
    own = seq.fk()[0][:, 1]
    to = own - chest
    to[:, 2] = 0
    far = np.linalg.norm(to, axis=1)
    use = use * f.smooth((1.15 - far) / .35)
    to /= np.maximum(far, 1e-6)[:, None]
    across = np.stack([-to[:, 1], to[:, 0], np.zeros(len(to))], 1)  # to the right hand of `who`
    front = f.qrot(world[:, 1], f.FRONT)
    front[:, 2] = 0
    front /= np.maximum(np.linalg.norm(front, axis=1), 1e-6)[:, None]
    ahead = float((across * front).sum(1)[-60:].mean())  # his front is at the right hand of `who`: 1
    if beside:
        high = 0 if ahead > 0 else 1
    pat = np.abs(np.sin(math.pi * 1.6 * (t + .37 * high)))[:, None]
    for side in (0, 1):
        s = -1. if side == 0 else 1.
        if beside and side != high:
            target = chest + front * (.17 + .035 * pat) + to * .06 + np.array([0, 0, .22])
            pole = across * s * .6 + to * .3 + np.array([0, 0, -.8])
        else:
            rise = .47 if side == high else .20
            target = chest - to * .13 + across * (s * .15) + np.array([0, 0, rise])
            pole = across * s + np.array([0, 0, -.35 if side != high else .25])
        f.solve_arm(seq, side, target, use, np.broadcast_to(pole, (len(seq), 3)).copy())


def huddle(p, centre, w, bend=.17, chest=.16, phase=0.):
    """They hold each other: hips back, chests in, and all of them bounce to one beat and sway
    together. The boots stay where they stand."""
    seq = p.seq
    t = p.begin + np.arange(len(seq)) / f.RATE
    use = w(t)
    pos, world = seq.fk()
    feet = [(pos[:, leg[2]].copy(), world[:, leg[2]].copy()) for leg in f.LEGS]
    if bend > 0:
        to = np.asarray(centre, float)[None, :2] - pos[:, 0, :2]
        to = f.gaussian(to / np.maximum(np.linalg.norm(to, axis=1), 1e-6)[:, None], 8.)
        axis = np.stack([-to[:, 1], to[:, 0], np.zeros(len(to))], 1)
        seq.q[:, 0] = f.qmul(f.qaxis(axis, bend * use), seq.q[:, 0])
        seq.root[:, :2] -= to * (.05 * use)[:, None]
        body = seq.fk()[1]
        seq.q[:, 1] = f.qmul(f.qinv(body[:, 0]), f.qmul(f.qaxis(axis, chest * use), body[:, 1]))
    fall = 1 - f.smooth((t - t[-1] + 1.6) / 1.4) * .5  # the noise goes down a little at the end
    beat = 2 * math.pi * 1.75 * (t - phase)
    seq.root[:, 2] -= use * fall * (.020 + .030 * (.5 - .5 * np.cos(beat)))
    seq.root[:, 0] += use * .022 * np.sin(2 * math.pi * .55 * (t - phase))
    for side, (ankle, boot) in enumerate(feet):
        f.solve_leg(seq, side, ankle, np.ones(len(seq)))
        knee = seq.fk()[1][:, f.LEGS[side][1]]
        seq.q[:, f.LEGS[side][2]] = f.qmul(f.qinv(knee), boot)


def pump(t, beats, low, high):
    """A fist between two places of the chest frame: driven down on every beat."""
    u = np.zeros(len(t))
    for b in beats:
        u = np.maximum(u, f.smooth((t - b + .16) / .16) * f.smooth((b + .42 - t) / .34))
    return np.asarray(high, float) * (1 - u[:, None]) + np.asarray(low, float) * u[:, None]


STANDS = ('14_24', 1.2, 4.6)  # on both feet, alive
CLOSE = .50  # chest to chest in the embrace


def mate(takes, gait, begin, end, start, way, arrive, place, turn_to, hop=0., v0=4.2, source=None):
    """A team mate runs in, stops at `place` at `arrive` seconds and stays, looking at `turn_to`."""
    p = Player(gait, begin, end)
    p.arrive = arrive
    look_way = math.atan2(turn_to[1] - place[1], turn_to[0] - place[0])
    name, a, b = source or STANDS
    long = end - arrive + .4
    parts = []
    s = takes.cut(name, a + hop, b)
    parts = [s]
    while sum(len(x) for x in parts) < long * f.RATE:
        parts.append(takes.cut(name, a, b))
    at, where = arrive, np.asarray(place, float)
    p.run(begin, arrive + .12, [start] + list(way), v0=v0)
    for i, s in enumerate(parts):
        s = facing(s, look_way, where)
        p.clip((at, s), .24 if i == 0 else .20)
        at += (len(s) - 1) / f.RATE - .20
        if at > end:
            break
    return p.build()


def finish(players, eyes=None, steps=True):
    for name, p in players.items():
        if steps:
            f.drop_to_turf(p.seq)
            p.far = f.lock_feet(p.seq)
        if eyes and name in eyes:
            t = p.begin + np.arange(len(p.seq)) / f.RATE
            target, use = eyes[name](t)
            f.look(p.seq, target, use, .2)


def shoulders(p):
    """Where his head is, for the eyes of the others."""
    return f.gaussian(p.seq.fk()[0][:, 2] + np.array([0, 0, .12]), 5.)


WIDE = (lambda t: np.stack([.70 + 0 * t, -.10 + .05 * np.sin(t * 5.1), .52 + .10 * np.sin(t * 3.1)], 1),
        lambda t: np.stack([-.70 + 0 * t, -.10 + .05 * np.sin(t * 5.1 + 1.), .52 - .10 * np.sin(t * 3.1)], 1))
OPEN = ((.3, .8, -.5), (-.3, .8, -.5))  # elbows: back and down


def wings_run(takes, gait, begin, end, stop, long=13., stand=('14_24', 13.05, 15.2)):
    """He flies: arms spread, a long bend, and stops in front of the stand with the arms still out."""
    p = Player(gait, begin, end)
    s = facing(takes.cut(*stand), math.pi / 2, (0, 0))
    p.run(begin, stop + .1, [(-3.6, -long), (.7, -long * .62), (1.1, -long * .32), (.35, -1.4)], v0=5.2)
    p.clip((stop, s), .3)
    return p.build()


def joy_wings(takes, gait):
    end = 8.2
    hero = wings_run(takes, gait, 0., end, 3.0, 14.)
    # his flight goes over into open arms, then he opens them to his team mates
    gesture(hero, lambda t: window(t, -.5, 5.2, .3, .5), *WIDE, OPEN)
    lean(hero, lambda t: window(t, 2.6, 5.0), -.13)
    r = list(ring(ROUND))
    mates = {'man1': mate(takes, gait, 0., end, (-6., -17.), [(-3.6, -7.)], 4.75, r[0], (0, 0), 0.),
             'man2': mate(takes, gait, 0., end, (4.5, -19.), [(3.8, -8.)], 5.1, r[1], (0, 0), .35),
             'man3': mate(takes, gait, 0., end, (-1., -21.), [(-.4, -9.)], 5.45, r[2], (0, 0), .2),
             'man4': mate(takes, gait, 0., end, (8., -20.), [(5., -7.), (2.2, .2)], 5.9, r[3], (0, 0), .5)}
    return crowd_round(hero, mates, 4.7, end), [
        (2.15, lambda t, u, s: (vec(1.9, 7.6, 1.05) + ease(u) * vec(-.6, -.4, .1), hero_at(hero, t, 1.02), 12.5 + 7 * f.smooth(u))),
        (2.45, lambda t, u, s: (vec(-2.6, 3.5, .62) + ease(u) * vec(1.1, -.2, .25), hero_at(hero, t, 1.12), 36 - 3 * u)),
        (3.40, lambda t, u, s: (orbit((0, -.1), 4.6 - .3 * u, .95 - .75 * f.smooth(u), 1.25 + .95 * f.smooth(u)),
                                vec(0, -.2, 1.12) + 0 * ease(u), 38 + 2 * u))]


def hero_at(p, t, z, sigma=26.):
    r = f.steady(p.seq.root[:, :2], sigma)
    clock = p.begin + np.arange(len(r)) / f.RATE
    return np.stack([np.interp(t, clock, r[:, 0]), np.interp(t, clock, r[:, 1]), np.full(len(t), z)], 1)


def orbit(centre, radius, angle, height):
    """Round a place; angle 0: from the stand, positive: from his left."""
    n = np.broadcast_arrays(np.asarray(radius, float), np.asarray(angle, float), np.asarray(height, float))
    return np.stack([centre[0] - np.sin(n[1]) * n[0], centre[1] + np.cos(n[1]) * n[0], n[2]], -1)


ROUND = ((-.56, -.20), (.58, -.16), (.02, -.62), (.52, .66))  # in front of the stand he looks at


def ring(places, centre=(0, 0), close=CLOSE):
    """The same sides of the scorer, at the distance of an embrace."""
    for x, y in places:
        d = math.hypot(x, y)
        yield centre[0] + x / d * close, centre[1] + y / d * close


def crowd_round(hero, mates, at, end, hug=True, low=False):
    """They fall round his neck; he has an arm for the two beside him. `low`: he is on his knees."""
    people = {'man0': hero, **mates}
    finish(people)
    centre = hero.seq.root[int(min(len(hero.seq) - 1, (at + .6 - hero.begin) * f.RATE)), :2].copy()
    if hug and not low:
        huddle(hero, centre, lambda t: window(t, at + .1, end + 9, .9), 0.)
        for i, m in enumerate(mates.values()):
            huddle(m, centre, lambda t, a=m.arrive: window(t, a - .15, end + 9, .55), .16 + .02 * (i % 2), .17, .03 * i)
    head = shoulders(hero)
    for i, m in enumerate(mates.values()):
        f.look(m.seq, head, np.full(len(m.seq), .75), .2)
        if hug:
            embrace(m, hero, lambda t, a=m.arrive: window(t, a - .35, end + 9, .5), i % 2, i < 2 and not low)
    if hug:
        for side, name in ((0, 'man1'), (1, 'man2')):
            if name in mates:
                other = mates[name].seq.fk()[0][:, 1]
                t = hero.begin + np.arange(len(hero.seq)) / f.RATE
                pos, world = hero.seq.fk()
                near = np.linalg.norm(other[:, :2] - pos[:, 1, :2], axis=1)
                use = window(t, at + .1, end + 9, .9) * f.gaussian(f.smooth((1.2 - near) / .6), 12.)
                left = f.qrot(world[:, 1], np.array([1., 0, 0]))
                right_side = ((other - pos[:, 1]) * left).sum(1).mean() < 0
                past = other - pos[:, 1]
                past[:, 2] = 0
                past /= np.maximum(np.linalg.norm(past, axis=1), 1e-6)[:, None]
                # the elbow hangs under the arm that lies on the other's shoulders
                f.solve_arm(hero.seq, 1 if right_side else 0, other + past * .06 + np.array([0, 0, .45]), use,
                            f.qrot(world[:, 1], np.array([0., .5, -.9])))
    for p in people.values():
        f.arms_clear(p.seq)
    return people


def kneel(begin, end, y0, stop, x=0.):
    """Down on the knees and over the wet grass: y0 is where they touch it, `stop` when he halts."""
    def key(t, y, z, back, hands, spread=.17, chest=0., feet=.42):
        return dict(t=t, pelvis=(x, y, z), up=(0, -back, 1), front=(0, 1, 0), chest=(0, -chest, 0),
                    feet=((x - spread, y - feet, .10), (x + spread, y - feet, .10)), knees=((-.18, 1, -.55), (.18, 1, -.55)),
                    hands=tuple((x + s * h[0], y + h[1], z + h[2]) for s, h in ((-1, hands[0]), (1, hands[1]))),
                    elbows=((-1, -.5, -.5), (1, -.5, -.5)))
    wide = ((.72, .02, .78), (.72, .02, .82))
    v = 2 * abs(y0) / max(.4, stop - begin)
    at = lambda t: y0 + v * (t - begin) - v * (t - begin) ** 2 / (2 * (stop - begin)) if t < stop else y0 + v * (stop - begin) / 2
    keys = [key(begin, at(begin), .74, -.12, ((.42, .22, .42), (.42, .22, .42)), .13, feet=.50),
            key(begin + .16, at(begin + .16), .55, .02, ((.58, .15, .50), (.58, .15, .52)), .15, feet=.45)]
    for i, k in enumerate(np.linspace(.36, stop - begin, 5)):
        t = begin + k
        keys.append(key(t, at(t), .50 + .01 * math.sin(i * 2.), .12 + .10 * f.smooth(np.array(k / (stop - begin))), wide, .17, .22))
    # he comes up from it, both fists driven down with every roar
    up = ((.40, .30, .98), (.40, .30, .98))
    down = ((.34, .30, .36), (.34, .30, .36))
    t, i = stop + .30, 0
    while t < end + .4:
        keys.append(key(t, at(t), .50, .04 if i % 2 == 0 else -.06, up if i % 2 == 0 else down, .17, .08 if i % 2 == 0 else -.05))
        t += .34 if i % 2 == 0 else .46
        i += 1
    seq = keyed(keys, begin, end)
    seq.root, seq.q = f.gaussian(seq.root, 2.4), f.qnorm(f.gaussian(f.continuous(seq.q), 2.4))
    seq.contact[:] = 0
    return seq


def joy_knees(takes, gait):
    end = 7.8
    hero = Player(gait, 0., end)
    down = 1.55
    hero.run(0., down + .12, [(-1.5, -11.5), (-.4, -7.)], v0=5.4, v1=5.2)
    hero.clip((down, kneel(down, end, -4.2, down + 1.5)), .20)
    hero.build()
    mates = {'man1': mate(takes, gait, 0., end, (-5., -18.), [(-3., -7.)], 4.5, (-.58, -.30), (0, 0), 0.),
             'man2': mate(takes, gait, 0., end, (5., -20.), [(3.2, -8.)], 4.9, (.60, -.22), (0, 0), .35),
             'man3': mate(takes, gait, 0., end, (0., -23.), [(-.2, -9.)], 5.3, (.04, -.74), (0, 0), .32),
             'man4': mate(takes, gait, 0., end, (8., -19.), [(5., -7.), (2.2, .2)], 5.8, (.74, .52), (0, 0), .5)}
    for i, m in enumerate(mates.values()):  # down to him
        lean(m, lambda t, i=i: window(t, 4.4 + .35 * i, end + 9, .7), .62)
    return crowd_round(hero, mates, 4.5, end, low=True), [
        (1.95, lambda t, u, s: (vec(-1.2, 6.2, .62) + ease(u) * vec(.3, -.6, -.1), hero_at(hero, t, .98 - .24 * u), 13 + 11 * f.smooth(u))),
        (2.55, lambda t, u, s: (orbit((0, -.6), 3.5, .75 - .9 * f.smooth(u), .55 + .25 * u), hero_at(hero, t, .92), 37 - 3 * u)),
        (3.10, lambda t, u, s: (orbit((0, -.3), 4.7, -.75 + .7 * f.smooth(u), 1.35 + .9 * f.smooth(u)), vec(0, -.25, .92) + 0 * ease(u), 38 + 2 * u))]


FLIGHT = .72     # seconds in the air
HOLD = 1.75     # how long he stands there


def siuuu(begin_before=.40, after=2.9):
    """The leap, the turn and the stand, key by key, in a frame of its own: he comes along -y, jumps
    at second 0 at the origin, is turned half round in the air and lands at FLIGHT with his feet far
    apart; both arms, high over the head in the jump, are flung down and back at that very moment and
    stay there: chest out, chin up. Returns (first second, Seq); second 0 = both boots leave the turf."""
    def key(t, z, feet, hands, up=(0, 0, 1), y=0., chest=(0, 0, 0), stand=(0, 0), knees=None, elbows=None):
        # feet / hands: (out to his side, ahead, height); hands from the pelvis
        ways = knees or ((.25, -1, 0), (.25, -1, 0))
        bend = elbows or ((.7, .8, -.3), (.7, .8, -.3))
        return dict(t=t, pelvis=(0, y, z), up=(0, -up[1], up[2]), front=(0, -1, 0), chest=(0, -chest[1], chest[2]),
                    feet=tuple((s * o, -a, h) for s, (o, a, h) in zip((1, -1), feet)),
                    hands=tuple((s * o, y - a, z + h) for s, (o, a, h) in zip((1, -1), hands)),
                    knees=tuple((s * w[0], w[1], w[2]) for s, w in zip((1, -1), ways)),
                    elbows=tuple((s * w[0], w[1], w[2]) for s, w in zip((1, -1), bend)), stand=stand)
    L = FLIGHT
    over = ((.8, .5, .2), (.8, .5, .2))      # elbows of raised arms: out
    down = ((.35, 1, .1), (.35, 1, .1))       # and of flung arms: back
    kick = ((.30, -1, -.35), (.30, -1, -.35))  # knees in the air: to the ground, the heels go up
    keys = [
        key(-.40, .93, ((.10, .16, .10), (.10, -.30, .22)), ((.28, .22, .16), (.30, -.12, .12)), (0, .10, 1), .06, stand=(1, 0)),
        key(-.24, .84, ((.15, .16, .09), (.15, .10, .10)), ((.40, -.26, .06), (.40, -.28, .06)), (0, .24, 1), .03, (0, .10, 0), (1, 1)),
        key(-.12, .76, ((.15, .12, .09), (.15, .10, .09)), ((.44, -.34, .14), (.44, -.34, .14)), (0, .30, 1), .0, (0, .14, 0), (1, 1)),
        key(-.02, .97, ((.15, .06, .13), (.15, .04, .13)), ((.36, .34, .48), (.36, .34, .48)), (0, .06, 1), .0, (0, .0, 0), (1, 1), elbows=over),
        key(.10, 1.26, ((.17, -.10, .36), (.17, -.12, .36)), ((.30, .24, .98), (.30, .24, .98)), (0, -.04, 1), .0, (0, -.08, 0), elbows=over, knees=kick),
        key(.22, 1.47, ((.20, -.34, .66), (.20, -.38, .68)), ((.30, .08, 1.12), (.30, .08, 1.12)), (0, -.10, 1), .0, (0, -.14, 0), elbows=over, knees=kick),
        key(.36, 1.55, ((.26, -.36, .76), (.26, -.40, .78)), ((.40, .00, 1.10), (.40, .00, 1.10)), (0, -.12, 1), .0, (0, -.18, 0), elbows=over, knees=kick),
        key(.50, 1.44, ((.38, -.16, .60), (.38, -.18, .61)), ((.70, .04, .82), (.70, .04, .82)), (0, -.04, 1), .0, (0, -.10, 0), elbows=over, knees=kick),
        key(.62, 1.21, ((.46, .0, .34), (.46, .0, .34)), ((.84, .08, .42), (.84, .08, .42)), (0, .04, 1), .0, (0, .0, 0), elbows=down),
        key(L, .95, ((.47, .04, .09), (.47, .02, .09)), ((.72, .0, .06), (.72, .0, .06)), (0, .12, 1), .0, (0, .04, 0), (1, 1), elbows=down),
        key(L + .13, .79, ((.47, .04, .09), (.47, .02, .09)), ((.56, -.36, .06), (.56, -.36, .06)), (0, .22, 1), .03, (0, .06, 0), (1, 1), elbows=down),
        key(L + .34, .865, ((.47, .04, .09), (.47, .02, .09)), ((.55, -.32, -.03), (.55, -.32, -.03)), (0, -.02, 1), -.02, (0, -.16, 0), (1, 1), elbows=down),
        key(L + .55, .88, ((.47, .04, .09), (.47, .02, .09)), ((.56, -.27, -.07), (.56, -.27, -.07)), (0, -.06, 1), -.03, (0, -.22, 0), (1, 1), elbows=down)]
    t, i = L + .55 + .42, 0
    while t < after + .5:  # he stands and roars: the breath of it goes through the chest and the arms
        keys.append(key(t, .872 + .008 * (i % 2), ((.47, .04, .09), (.47, .02, .09)),
                        ((.565 + .015 * (i % 2), -.28, -.06 - .015 * (i % 2)),) * 2, (0, -.05 - .015 * (i % 2), 1), -.03,
                        (0, -.19 - .05 * (i % 2), 0), (1, 1), elbows=down))
        t, i = t + .42, i + 1
    seq = keyed(keys, -begin_before, after)
    t = -begin_before + np.arange(len(seq)) / f.RATE
    seq.root, seq.q = f.gaussian(seq.root, 1.4), f.qnorm(f.gaussian(f.continuous(seq.q), 1.4))
    # the chin: up in the air, up again when he stands there
    chin = .20 * window(t, .02, L - .1, .2, .2) - .10 * window(t, L - .02, L + .25, .08, .2) + .20 * f.smooth((t - L - .22) / .25)
    seq.q[:, 2] = f.qmul(f.qaxis(np.array([1., 0, 0]), -chin), seq.q[:, 2])
    # half a turn, all of it between the turf and the turf
    q = f.qaxis(f.UP, math.pi * f.smooth((t + .05) / (L + .03)))
    seq.root = f.qrot(q, seq.root)
    seq.q[:, 0] = f.qmul(q, seq.q[:, 0])
    # the way of the run goes on: 2.6 m/s into the jump, a little less in the air, nothing after it
    v = 2.6 * (1 - f.smooth((t + .30) / .30) * .35) * (1 - f.smooth((t - L + .04) / .12))
    way = np.cumsum(v) / f.RATE
    planted = (t > -.24) & (t < -.02)
    seq.root[:, 1] -= way - np.interp(0., t, way)
    seq.contact[:] = np.where(((t > -.22) & (t < -.03))[:, None] | ((t > L + .01) & (t < after - .36))[:, None], seq.contact, 0)
    return -begin_before, seq


def leaper(takes, gait, end, top, long, wings, stand=('14_24', 1.2, 4.2), until=None):
    """Runs, leaps, turns round in the air and lands with his feet apart and both arms flung down.
    `top`: the second he lands; `until`: when he lets go of it."""
    hero = Player(gait, 0., end)
    until = until or top + HOLD
    first, body = siuuu(after=until - top + FLIGHT + .42)
    zero = int(round(-first * f.RATE))
    land = zero + int(round(FLIGHT * f.RATE))
    body = body.turned(math.pi, body.root[land, :2], (0, 0))  # he runs along +y to the stand
    start = top - FLIGHT + first
    run_in = body.root[0, :2]
    hero.run(0., start + .10, [(-3.2, -long), (.5, -long * .60), (float(run_in[0]) + .2, float(run_in[1]) - 2.6)], v0=5.4)
    hero.clip((start, body), .20)
    s = facing(takes.cut(*stand), -math.pi / 2, body.root[-1, :2])
    f.posture(s, 2., 1., 4.)
    s.contact[:45] = 0  # out of the wide stand: another pair of places
    at = until
    while at < end:
        hero.clip((at, s), .42)
        at += (len(s) - 1) / f.RATE - .3
    hero.build()
    if wings:
        gesture(hero, lambda t: window(t, -.5, start + .1, .3, .3), *WIDE, OPEN)
    return hero


def leap_shots(hero, c, top, last, pace=1.35):
    """The lens of the leap: he comes to the stand; low from the pitch he flies up in front of it, turns
    to us and stands; then all of them. `c`: the turf he stands on, `pace`: how long the flight lasts."""
    fly = top - FLIGHT
    high = f.gaussian(hero.seq.root[:, 2], 9.)
    clock = hero.begin + np.arange(len(high)) / f.RATE

    def run(t, u, s):
        return vec(c[0] + 2.4, c[1] + 8.4, 1.0) + ease(u) * vec(-.7, -.5, .1), hero_at(hero, t, 1.02), 12.5 + 8 * f.smooth(u)

    def flight(t, u, s):
        rise = np.interp(t, clock, high)[:, None]
        near = f.smooth((t - top + .25) / 1.3)
        focus = vec(c[0], c[1], 1.24) + vec(0, 0, .62) * np.clip(rise, -.12, 1.) - vec(0, 0, .02) * ease(u)
        # the turf shakes when he lands
        after = np.clip(t - top, 0, None)
        jolt = (t >= top) * np.exp(-after * 7.) * np.sin(after * 48.)
        eye = orbit(c, 6.9 - 3.0 * near - .3 * u, math.pi + .36 - .32 * f.smooth(u), .28 + .40 * near)
        eye[:, 2] += .030 * jolt
        focus[:, 2] += .045 * jolt
        return eye, focus, 37 - 2 * u

    def together(t, u, s):
        return orbit(c, 4.6 + .6 * f.smooth(u), math.pi - .60 + .85 * f.smooth(u), 1.05 + 1.25 * f.smooth(u)), \
            vec(c[0], c[1], 1.16) + vec(0, 0, .22) * ease(u), 38 + 3 * u
    # (the cut hides the step out of the wide stand)
    return [([(0, fly - .30), (.30, fly), (pace, top), (pace + HOLD - .08, top + HOLD - .08)], flight),
            ([(0, top + HOLD + .38), (last, top + HOLD + .38 + last)], together)], run


def joy_leap(takes, gait, wings=False, end=9.0, top=2.75, long=12.):
    hero = leaper(takes, gait, end, top, long, wings)
    c = hero.seq.root[int((top + 1) * f.RATE), :2]
    m = top + HOLD + .35
    r = list(ring([(-.60, -.02), (.60, .06), (-.26, .60), (.40, .58)], c))
    mates = {'man1': mate(takes, gait, 0., end, (-9., -19.), [(-6., -6.), (-2.6, -.4)], m + .1, r[0], c, 0.),
             'man2': mate(takes, gait, 0., end, (9., -20.), [(6.4, -6.), (2.6, -.2)], m + .4, r[1], c, .35),
             'man3': mate(takes, gait, 0., end, (-11., -16.), [(-6., -3.), (-2.6, .9)], m + .8, r[2], c, .2),
             'man4': mate(takes, gait, 0., end, (11., -18.), [(6.5, -4.), (2.6, .9)], m + 1.1, r[3], c, .5)}
    people = crowd_round(hero, mates, m, end)
    shots, run = leap_shots(hero, c, top, end - top - HOLD - .38)
    return people, [(top - FLIGHT - .30, run)] + shots


def joy_fists(takes, gait):
    """A punch at the sky in the jump, then both fists to the stand, again and again."""
    end, top = 7.8, 2.45
    hero = Player(gait, 0., end)
    jump = facing(takes.cut('118_05', 1.55, 3.35), math.pi / 2, (0, 0))
    k = int(np.argmax(jump.root[:, 2]))
    jump.root[:, :2] -= jump.root[k, :2]
    air = jump.root[:, 2:3] > np.median(jump.root[:20, 2]) + .28
    jump.contact[:] = np.where(air, 0, jump.contact)
    start = top - k / f.RATE
    hero.run(0., start + .14, [(2.6, -9.6), (-.4, -6.2), (-.4, -3.)], v0=5.2)
    hero.clip((start, jump), .24)
    s = facing(takes.cut('14_24', 1.2, 4.6), math.pi / 2, jump.root[-20, :2])
    at = start + (len(jump) - 1) / f.RATE - .26
    while at < end:
        hero.clip((at, s), .3)
        at += (len(s) - 1) / f.RATE - .3
    hero.build()
    gesture(hero, lambda t: window(t, top - .32, top + .40, .28, .28), lambda t: np.stack([.40 + 0 * t, -.18 + 0 * t, .22 + 0 * t], 1),
            lambda t: np.stack([-.24 + 0 * t, -.22 + 0 * t, 1.12 + 0 * t], 1), ((.5, .6, -1), (-1, .1, .2)))
    beats = (3.42, 3.98, 4.54)
    gesture(hero, lambda t: window(t, top + .55, 5.1, .3, .5), lambda t: pump(t, beats, (.36, -.30, .16), (.34, -.34, .84)),
            lambda t: pump(t, beats, (-.36, -.30, .16), (-.34, -.34, .84)), ((1, .3, -.4), (-1, .3, -.4)))
    seq = hero.seq
    t = np.arange(len(seq)) / f.RATE
    hit = pump(t, beats, (1., 0, 0), (0., 0, 0))[:, 0]
    seq.root[:, 2] -= .06 * hit
    seq.q[:, 1] = f.qmul(f.qaxis(np.array([1., 0, 0]), .16 * hit), seq.q[:, 1])
    r = list(ring(ROUND))
    mates = {'man1': mate(takes, gait, 0., end, (-6., -19.), [(-3.6, -7.)], 4.95, r[0], (0, 0), 0.),
             'man2': mate(takes, gait, 0., end, (5., -21.), [(3.6, -8.)], 5.25, r[1], (0, 0), .35),
             'man3': mate(takes, gait, 0., end, (-1., -23.), [(-.4, -9.)], 5.6, r[2], (0, 0), .2),
             'man4': mate(takes, gait, 0., end, (8., -21.), [(5., -7.), (2.2, .2)], 6.0, r[3], (0, 0), .5)}
    return crowd_round(hero, mates, 4.95, end), [
        (1.95, lambda t, u, s: (vec(-2.2, 7.8, 1.0) + ease(u) * vec(.6, -.5, .0), hero_at(hero, t, 1.02), 12.5 + 9 * f.smooth(u))),
        (2.95, lambda t, u, s: (orbit((0, 0), 4.1 - .5 * u, .62 - .75 * f.smooth(u), .45 + .55 * u), hero_at(hero, t, 1.22), 38 - 3 * u)),
        (2.70, lambda t, u, s: (orbit((0, -.1), 4.7, -.70 + .7 * f.smooth(u), 1.25 + 1. * f.smooth(u)), vec(0, -.15, 1.12) + 0 * ease(u), 38 + 2 * u))]


def joy_sky(takes, gait):
    """He slows to a walk, both hands and his eyes go up: this one is for somebody up there."""
    end = 8.0
    hero = Player(gait, 0., end)
    s = facing(takes.cut('14_24', 1.2, 4.6), math.pi / 2, (0, 0))
    hero.run(0., 3.5, [(-2.4, -9.4), (-.8, -5.6), (-.2, -2.2)], v0=4.6, v1=1.)
    at = 3.4
    while at < end:
        hero.clip((at, s), .4)
        at += (len(s) - 1) / f.RATE - .3
    hero.build()
    gesture(hero, lambda t: window(t, 1.75, 5.0, .7, .6),
            lambda t: np.stack([.30 + .03 * np.sin(t * 1.7), -.22 + 0 * t, 1.04 + .02 * np.sin(t * 2.3)], 1),
            lambda t: np.stack([-.28 + .03 * np.sin(t * 1.9), -.24 + 0 * t, 1.05 + .02 * np.sin(t * 2.1)], 1), ((1, .2, -.2), (-1, .2, -.2)))
    lean(hero, lambda t: window(t, 1.9, 5.0, .7, .6), -.20)
    r = list(ring(ROUND))
    mates = {'man1': mate(takes, gait, 0., end, (-6., -20.), [(-3.6, -7.)], 5.0, r[0], (0, 0), 0., 3.8),
             'man2': mate(takes, gait, 0., end, (5., -21.), [(3.6, -8.)], 5.3, r[1], (0, 0), .35, 3.8),
             'man3': mate(takes, gait, 0., end, (-1., -24.), [(-.4, -10.)], 5.7, r[2], (0, 0), .2),
             'man4': mate(takes, gait, 0., end, (8., -22.), [(5., -7.), (2.2, .2)], 6.1, r[3], (0, 0), .5)}
    return crowd_round(hero, mates, 5.0, end), [
        (2.35, lambda t, u, s: (vec(2.0, 7.4, 1.05) + ease(u) * vec(-.4, -.6, .1), hero_at(hero, t, 1.10), 14 + 9 * f.smooth(u))),
        (2.65, lambda t, u, s: (orbit((0, -.2), 3.0 - .3 * u, -.75 + .55 * f.smooth(u), 1.05 - .1 * u), hero_at(hero, t, 1.46), 36 - 2 * u)),
        (3.00, lambda t, u, s: (orbit((0, -.1), 4.7, .75 - .75 * f.smooth(u), 1.25 + 1. * f.smooth(u)), vec(0, -.15, 1.12) + 0 * ease(u), 38 + 2 * u))]


def joy_crowd(takes, gait):
    """Along the stand with a hand at the ear, then both arms up: louder!"""
    end = 8.2
    hero = Player(gait, 0., end)
    s = facing(takes.cut('14_24', 1.2, 4.6), math.pi / 2, (0, 0))
    hero.run(0., 3.1, [(-7.6, -5.2), (-4.4, -1.6), (-1.6, -.4)], v0=4.6, v1=1.2)
    at = 3.0
    while at < end:
        hero.clip((at, s), .4)
        at += (len(s) - 1) / f.RATE - .3
    hero.build()
    gesture(hero, lambda t: window(t, .5, 3.1, .4, .4), None, None)
    gesture(hero, lambda t: window(t, .5, 3.0, .45, .4), lambda t: np.stack([.17 + 0 * t, -.02 + 0 * t, .70 + 0 * t], 1), None,
            ((1, .3, .1), (-1, 0, 0)))
    beats = (3.75, 4.45, 5.15)

    def scoop(sign):
        def where(t):
            u = pump(t, beats, (1., 0, 0), (0., 0, 0))[:, 0]
            rise = 1 - u
            return np.stack([sign * (.42 + .06 * rise), -.34 - .08 * np.sin(rise * math.pi), .30 + .66 * rise], 1)
        return where
    gesture(hero, lambda t: window(t, 3.05, 5.7, .4, .5), scoop(1.), scoop(-1.), ((1, .4, -.6), (-1, .4, -.6)))
    lean(hero, lambda t: window(t, 3.0, 5.6, .5), -.08)
    seq = hero.seq
    t = np.arange(len(seq)) / f.RATE
    f.look(seq, np.stack([hero.seq.root[:, 0] * .6, np.full(len(t), 9.), np.full(len(t), 3.)], 1), window(t, .3, 5.4, .5), .5, 1.3)
    r = list(ring(ROUND))
    mates = {'man1': mate(takes, gait, 0., end, (-13., -14.), [(-5., -4.)], 5.4, r[0], (0, 0), 0., 4.4),
             'man2': mate(takes, gait, 0., end, (4., -21.), [(3.0, -8.)], 5.6, r[1], (0, 0), .35),
             'man3': mate(takes, gait, 0., end, (-2., -24.), [(-.6, -10.)], 5.95, r[2], (0, 0), .2),
             'man4': mate(takes, gait, 0., end, (8., -22.), [(5., -7.), (2.2, .2)], 6.3, r[3], (0, 0), .5)}
    return crowd_round(hero, mates, 5.4, end), [
        (2.75, lambda t, u, s: (vec(3.4, 4.2, 1.15) + ease(u) * vec(-.6, .2, .1), hero_at(hero, t, 1.20), 21 + 13 * f.smooth(u))),
        (2.60, lambda t, u, s: (orbit((0, 0), 4.0 - .4 * u, .70 - .5 * f.smooth(u), .75 + .2 * u), hero_at(hero, t, 1.20), 36 - 2 * u)),
        (2.85, lambda t, u, s: (orbit((0, -.1), 4.7, -.70 + .7 * f.smooth(u), 1.25 + 1. * f.smooth(u)), vec(0, -.15, 1.12) + 0 * ease(u), 38 + 2 * u))]


JOYS = (joy_wings, joy_knees, joy_leap, joy_fists, joy_sky, joy_crowd)


# ---- the whole trailer ------------------------------------------------------------------------------
JOY = 28.       # the second of the scene the celebration begins at
SPOT = (-21., 31.2)  # in front of their own supporters
NET_TO_END = 12.75  # seconds of the film from the net to the last card (the music: five bars)
FANS = 1.95     # the stand explodes (a shot of the game itself, between two of ours)


def walkers(takes, seconds=16., speed=1.35):
    """Four men on their way out of the tunnel: everybody walks as he walks, at one pace."""
    out = {}
    for i, (name, side) in enumerate((('07_01', 0), ('35_01', 0), ('08_04', 0), ('39_01', 0))):
        cycle, _ = f.best_cycle(takes(name), side=side)
        f.posture(cycle.body, 3., 2.5 + .8 * (i % 2), 1.)
        p = Player(f.Gait([cycle]), 0., seconds)
        p.run(0., seconds, [(0., 0.), (0., speed * seconds)], v0=speed, v1=speed).build()
        seq = p.seq
        t = np.arange(len(seq)) / f.RATE
        # eyes: ahead, over the stand, to the turf; each in his own time
        a = np.sin(t * (.55 + .07 * i) + i * 1.7) * f.smooth(np.sin(t * .42 + i * 2.1) * 1.6)
        ahead = seq.root + np.stack([a * 5., np.full(len(t), 7.), 1.72 + .9 * np.clip(np.sin(t * .37 + i), -.35, 1.)], 1)
        f.look(seq, ahead, np.full(len(t), .8), .2)
        f.drop_to_turf(seq)
        f.arms_clear(seq)
        far = f.lock_feet(seq)
        print('   walk%d %s steps %.0f mm, sliding %.1f cm/s' % (i, name, far * 1000, f.slide(seq)))
        out['walk%d' % i] = (0., seq)
    return out


def trailer(takes):
    out = attack_film(takes)
    cams = sorted(k for k in out if k.startswith('cam'))
    start, data = out[cams[-1]]
    done = start + (len(data) - 13) / f.RATE
    clock = np.concatenate([np.stack([out[k][0] + np.arange(len(out[k][1]) - 13) / f.RATE, out[k][1][:-13, 7]], 1) for k in cams])

    def film_at(scene, after=0.):
        k = np.flatnonzero((clock[:, 1] >= scene) & (clock[:, 0] >= after))
        return float(clock[k[0], 0])
    strike = film_at(T5, 13.)
    net = film_at(GOAL_AT, strike + 2.)
    # -- joy: he flies to the corner, leaps, and they fall round his neck --
    top = 2.75
    people, _ = joy_leap(takes, make_gait(takes), True, 11.2, top, 12.)
    names = {'man0': 'ronaldo', 'man1': 'messi', 'man2': 'neymar', 'man3': 'abdu', 'man4': 'farrukh'}
    hero = people['man0']
    c = hero.seq.root[int((top + 1) * f.RATE), :2] + np.array(SPOT)
    for k, p in people.items():
        p.seq.root[:, :2] += np.array(SPOT)
        out['joy_' + names[k]] = (JOY, p.seq)
        if hasattr(p, 'far'):
            print('   joy %-8s steps %.0f mm' % (names[k], p.far * 1000))
    hero.begin = JOY
    lens = Lens()
    lens.now = done + FANS
    shots, run = leap_shots(hero, c, JOY + top, 8.5, 1.55)
    lens.shot([(0, JOY + .32), (1.41, JOY + top - FLIGHT - .30)], run)
    lens.shot(*shots[0])
    left = net + NET_TO_END + 1.3 - lens.now
    lens.shot([(0, shots[1][0][0][1]), (left, shots[1][0][0][1] + left * .86)], shots[1][1])
    n = len(cams)
    for i, (at, data) in enumerate(lens.shots):
        out['cam%02d' % (n + i)] = (at, data)
    kicks = [film_at(t) for t in (T1, T2, T3, T4)]
    marks = [strike, net, done, done + FANS, net + NET_TO_END] + kicks
    out['marks'] = (0., np.array([marks, marks]))
    print('   film: strike %.2f, net %.2f, fans %.2f, joy %.2f, last card %.2f; passes %s; %.2f s' % (
        *marks[:5], ' '.join('%.2f' % k for k in kicks), lens.now))
    out.update(walkers(takes))
    return out


def joy_scene(make):
    """One celebration of a goal in its own frame: man0 the scorer, man1.. the team mates, cam00.. the
    shots (eye, focus, field of view, the second of the scene)."""
    def scene(takes):
        people, shots = make(takes, make_gait(takes))
        out, now = {}, 0.
        for k, p in people.items():
            print('   %s steps %.0f mm' % (k, getattr(p, 'far', 0.) * 1000))
            out[k] = (0., p.seq)
        scene_now = 0.
        for i, (long, camera) in enumerate(shots):
            # `long`: seconds at the pace of life, or [(seconds of the shot, second of the scene)]
            warp = long if isinstance(long, list) else [(0., scene_now), (long, scene_now + long)]
            long = warp[-1][0]
            n = int(round(long * f.RATE)) + 13
            s = np.arange(n) / f.RATE
            t = Lens.monotone(np.array([w[0] for w in warp], float), np.array([w[1] for w in warp], float), s)
            eye, focus, fov = camera(t, np.clip(s / long, 0, 1), s)
            data = np.zeros((n, 8))
            data[:, 0:3], data[:, 3:6], data[:, 6], data[:, 7] = eye, focus, fov, t
            out['cam%02d' % i] = (now, data)
            now += long
            scene_now = warp[-1][1]
        return out
    return scene


SCENES = dict(sent_off=sent_off, trailer=trailer, **{m.__name__: joy_scene(m) for m in JOYS})

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('scenes', nargs='+', choices=sorted(SCENES))
    parser.add_argument('--sources', default=str(ROOT / 'project/mocap_sources/cmu'))
    parser.add_argument('--cache', required=True)
    parser.add_argument('--out', default=str(ASSETS))
    o = parser.parse_args()
    takes = f.Takes(o.sources, o.cache)
    for name in o.scenes:
        print(name)
        tracks = SCENES[name](takes)
        size = f.write_film(Path(o.out) / (name + '.ufm'), tracks)
        for k, (start, seq) in tracks.items():
            print('   %-8s %.2f s from %.2f' % (k, (len(seq) - 1) / f.RATE, start))
        print('   %d KB' % (size // 1024))
