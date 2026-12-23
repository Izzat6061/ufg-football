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
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'models'))
import film_hold
import film_lib as f
import film_walk
import ufgp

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


def kick(takes, name, at, ball, towards, before, after, rate=1., run_up=None, tall=1.):
    """The take `name` laid so that the boot meets a ball at `ball` at `at` seconds and drives it
    `towards` another place. `run_up`: how fast the steps before the last one are played (a man who
    comes at a run). Returns (first second, Seq)."""
    contact = KICKS[name]
    if run_up:
        t = np.arange(int(round(before * f.RATE)) + int(round(after * f.RATE)) + 1) / f.RATE - before
        speed = rate + (run_up - rate) * f.smooth((-.12 - t) / .16)
        when = np.concatenate([[0.], np.cumsum((speed[1:] + speed[:-1]) / 2) / f.RATE])
        k = int(round(before * f.RATE))
        seq = takes(name).at(np.clip((contact + when - when[k]) * f.RATE, 0, len(takes(name)) - 1))
    else:
        seq = takes.cut(name, contact - before * rate, contact + after * rate, rate)
    k = int(round(before * f.RATE))
    boot = seq.sole()[:, 1]
    way = boot[k + 2, :2] - boot[k - 2, :2]
    aim = np.asarray(towards, float)[:2] - np.asarray(ball, float)[:2]
    turn = math.atan2(aim[1], aim[0]) - math.atan2(way[1], way[0])
    unit = aim / np.linalg.norm(aim)
    # the ball lies a boot's toe and its own radius ahead of the ball of the foot
    seq = seq.turned(turn, boot[k, :2], np.asarray(ball, float)[:2] / tall - unit * .13)
    return at - before, seq


class Player:
    """One actor of the film on the clock of the scene. `shape`: how he is drawn; his places and speeds
    are those of the scene, his takes those of the skeleton."""

    def __init__(self, gait, begin, end, shape=f.Seq.shape):
        self.actor, self.begin, self.end, self.shape, self.tall = f.Actor(gait), begin, end, shape, shape.tall
        self.pieces = []

    def clip(self, piece, fade=.16):
        self.actor.clip(piece[1], piece[0], fade)
        return self

    def run(self, start, end, places, **kw):
        s = 1. / self.tall
        if s != 1.:
            places = [(x * s, y * s) for x, y in places]
            kw.update({k: kw[k] * s for k in ('v0', 'v1') if kw.get(k) is not None})
            if kw.get('timed') is not None:
                kw['timed'] = [(t, x * s, y * s) for t, x, y in kw['timed']]
        self.actor.run(start, end, places, **kw)
        return self

    def stand_on_turf(self, others=()):
        """What the feet do is settled in the measures of the skeleton, then he gets his own height."""
        if others:
            give_way(self.seq.grow(self.shape), others)
            self.seq.grow(f.Seq.shape)
        f.drop_to_turf(self.seq)
        self.far = f.lock_feet(self.seq)
        self.seq.grow(self.shape)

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


class Boots:
    """The boots of a player as they are on his model: where they really are, and what they touch
    (2027.57.2: a boot that swings by ten centimetres off the ball kicks the air)."""

    def __init__(self, model):
        parts = ufgp.read(ASSETS.parent / 'objects/players/donor' / (model + '.ufgp'))
        rest = f.Seq(np.zeros((1, 3)), np.tile([0, 0, 0, 1.], (1, f.BONES, 1))).fk()[0][0]
        pos = np.concatenate([p['pos'][np.unique(p['tri'])] for p in parts]).astype(float)
        weight = np.concatenate([p['weights'][np.unique(p['tri'])] for p in parts])
        self.points = []
        for name, (_, _, ankle) in zip(('left_ankle', 'right_ankle'), f.LEGS):
            mine = pos[weight[:, ufgp.BONES.index(name)] > .6]
            self.points.append(mine[::max(1, len(mine) // 260)] - rest[ankle])

    def at(self, seq, i, side):
        """The surface of a boot at the frame i [n, 3]."""
        pos, world = seq[i:i + 1].drawn()
        ankle = f.LEGS[side][2]
        p = self.points[side] * seq.shape.tall
        return f.qrot(np.broadcast_to(world[0, ankle], (len(p), 4)), p) + pos[0, ankle]

    def ball(self, seq, i, side, way):
        """The place of a ball on the turf that this boot is just touching, on its side `way`."""
        boot = self.at(seq, i, side)
        way = np.asarray(way, float)[:2] / np.linalg.norm(way[:2])
        start = np.array([*seq[i:i + 1].sole()[0, side, :2], RADIUS])
        for s in np.arange(.60, 0., -.004):
            place = start + np.array([*(way * s), 0.])
            if np.linalg.norm(boot - place, axis=1).min() <= RADIUS + .002:
                break
        return place


def clear(path, players, boots, begin, ends, kicks=()):
    """The ball never goes through a boot: where it would, the boot pushes it on. What happens after
    a kick (`kicks`: frames) does not move the ball before it. Returns the deepest place left (m)."""
    marks = [0] + [x for k in sorted(kicks) for x in (k, k + 1)] + [len(path)]
    low = np.flatnonzero(path[:, 2] < .30)
    deepest = 0.
    for _ in range(9):
        push, deepest = np.zeros((len(path), 3)), 0.
        for p, b in zip(players, boots):
            root = p.seq.root[:len(path), :2]
            near = low[(np.linalg.norm(root[low] - path[low, :2], axis=1) < 1.3) & (low < ends)]
            for i in near:
                for side in (0, 1):
                    boot = b.at(p.seq, i, side)
                    d = np.linalg.norm(boot - path[i, :3], axis=1)
                    k = d.argmin()
                    if d[k] < RADIUS - .002:
                        away = path[i, :2] - boot[k, :2]
                        far = np.linalg.norm(away)
                        away = away / far if far > .02 else p.seq.root[min(i + 5, len(root) - 1), :2] - root[i]
                        push[i, :2] += away / max(np.linalg.norm(away), 1e-6) * (RADIUS - d[k]) * 1.05
                        deepest = max(deepest, RADIUS - d[k])
        if deepest < .004:
            break
        wide = np.zeros_like(push)
        for a, b in zip(marks, marks[1:]):
            part = np.zeros_like(push)
            part[a:b] = push[a:b]
            if part.any():
                wide[a:b] = np.stack([f.gaussian(part[:, c], 2.2) for c in range(3)], 1)[a:b]
        size = np.linalg.norm(push, axis=1).max() / max(np.linalg.norm(wide, axis=1).max(), 1e-9)
        path[:, :3] += wide * min(size, 2.2)
    return deepest


def dribble(player, ball, start, end, stop=None):
    """He runs with it: every push meets a boot. `stop`: (second, place) where the piece ends."""
    marks = player.touches(start, end)
    marks = [k for k in marks if stop is None or k[0] < stop[0] - .22]
    speed = np.linalg.norm(np.gradient(f.gaussian(player.seq.root[:, :2], 4.), axis=0), axis=1) * f.RATE
    for j, (t, side, place, way) in enumerate(marks):
        i = player.index(t)
        if speed[i + 20] < .75 * speed[i]:  # he slows down: the boot goes on past a ball touched too early
            ahead = (player.seq.sole()[i:i + 14, side, :2] * way).sum(1)
            k = int(ahead.argmax())
            marks[j] = (t + k / f.RATE, side, player.seq.sole()[i + k, side].copy(), way)
    points = [(t, player.boots.ball(player.seq, player.index(t), side, way), side) for t, side, p, way in marks]
    line = [(t, p) for t, p, _ in points] + ([(stop[0], np.asarray(stop[1], float))] if stop else [])
    for (a, p), (b, q) in zip(line, line[1:]):
        ball.push(a, p, b, q, ease=.55)
    return points


FILM = (0., 15.)  # seconds of the scene of the attack
# How the stars are drawn (players.tsv: the model, his height and his weight), and a man of whom the
# scene knows nothing: the mean of all players is 1.83 m.
STARS = dict(farrukh=('farrukh', 1.82, 77), abdu=('abdujabborov', 1.82, 77), neymar=('neymar', 1.75, 68),
             messi=('messi', 1.69, 67), ronaldo=('ronaldo', 1.87, 85))
MEAN = film_hold.shape('squad_luka', 1.82, 77)


def make_gait(takes):
    cycles = []
    for name, side in (('07_01', 0), ('16_35', 1), ('09_01', 1), ('78_12', 0)):
        cycle, _ = f.best_cycle(takes(name), side=side)
        cycles.append(cycle)
    return f.Gait(cycles)


def star_gait(takes):
    """The run of the scorer (2027.57.1): upright, elbows at a right angle, long even steps - two
    recordings of a trained runner (104_04, 104_37) and a sprint (78_12)."""
    return f.Gait([f.best_cycle(takes(name), side=side)[0]
                   for name, side in (('07_01', 0), ('104_04', 1), ('104_37', 0), ('78_12', 0))])


def attack(takes):
    """Farrukh > Abdujabborov > Neymar > Messi > Ronaldo > the top corner. Spain's keeper guards the
    goal at x = 55. Everything is on the clock of the scene; the lens has its own film clock."""
    gait = make_gait(takes)
    begin, end = FILM
    T1, T2, T3, T4, T5 = 2.05, 4.55, 8.05, 10.55, 11.85  # the four passes and the shot
    B1, B2, B3, B4 = (-5.6, 3.0), (8.4, 12.6), (26.0, -3.2), (36.6, -8.4)
    SHOT = np.array([35.3, 2.6])
    M2, M3, M4 = (4.2, 15.2), (18.2, 3.4), (33.0, -13.6)  # where they meet the ball
    # -- the five --
    farrukh = Player(gait, begin, end, film_hold.shape(*STARS['farrukh']))
    farrukh.run(begin, T1 - .42, [(-12.9, 1.2), (-10., 2.1)], v0=3.2)
    farrukh.clip(kick(takes, '10_05', T1, B1, M2, .62, .44, 1.2, tall=farrukh.tall))
    farrukh.run(T1 + .22, end, [(0., 6.2), (11., 7.), (27., 9.)], v1=3.)
    abdu = Player(gait, begin, end, film_hold.shape(*STARS['abdu']))
    abdu.run(begin, T2 - .40, [(-6.5, 19.4), (-2., 17.7), (4.3, 15.5)], v0=4.4)
    abdu.clip(kick(takes, '10_06', T2, B2, M3, .62, .44, 1.2, tall=abdu.tall))
    abdu.run(T2 + .22, end, [(14.5, 11.6), (27., 12.), (37., 13.)], v1=3.)
    neymar = Player(gait, begin, end, film_hold.shape(*STARS['neymar']))
    neymar.run(begin, T3 - .40, [(1.5, 11.5), (10.4, 7.6), (17.9, 3.6), (21.2, .9), (23.2, -1.9)], v0=2.4)
    neymar.clip(kick(takes, '10_02', T3, B3, M4, .62, .44, 1.15, tall=neymar.tall))
    neymar.run(T3 + .22, end, [(31., -2.4), (45., -2.5)], v1=2.5)
    messi = Player(gait, begin, end, film_hold.shape(*STARS['messi']))
    messi.run(begin, T4 - .40, [(4., -20.), (18.4, -18.2), (29.8, -15.4), (34.2, -12.6)], v0=2.)
    messi.clip(kick(takes, '10_03', T4, B4, SHOT, .62, .44, 1.15, tall=messi.tall))
    messi.run(T4 + .22, end, [(40., -7.2), (44., -6.)], v1=2.)
    ronaldo = Player(star_gait(takes), begin, end, film_hold.shape(*STARS['ronaldo']))
    # He comes to the ball at a run and takes it in his stride: the last steps are as long as those before.
    at, strike = kick(takes, '11_01', T5, SHOT, (GOAL_X, -2.6), .50, 1.38, 1.12, 1.5, ronaldo.tall)
    strike = f.longer_steps(strike, 1.16, int(.38 * f.RATE))
    ronaldo.run(begin, at + .16, [(-14., 7.), (0., 10.4), (15., 10.8), (26.5, 7.2)], v0=2.8)
    ronaldo.clip((at, strike), .20)
    ronaldo.run(T5 + 1.10, end, [(38.0, 2.0), (41.5, 1.4)], fade=.27, v1=2.4)  # he has seen it go in
    stars = [farrukh, abdu, neymar, messi, ronaldo]
    for p, model in zip(stars, ('farrukh', 'abdujabborov', 'neymar', 'messi', 'ronaldo')):
        p.build().stand_on_turf()
        p.boots = Boots(model)
    # Where the ball lies when it is played: on the boot of the man who plays it, on the side it goes to.
    at_boot = lambda p, t, to, side=1: tuple(p.boots.ball(p.seq, p.index(t), side, np.asarray(to, float)[:2] - p.boot(t, side)[:2])[:2])
    B1, B2, B3 = at_boot(farrukh, T1, M2), at_boot(abdu, T2, M3), at_boot(neymar, T3, M4)
    B4, SHOT = at_boot(messi, T4, SHOT), np.array(at_boot(ronaldo, T5, (GOAL_X, -2.6)))
    # -- the ball: from boot to boot --
    ball = Ball(begin, end)
    dribble(farrukh, ball, begin, T1, (T1, (*B1, RADIUS)))
    first = {}
    # Neymar turns to his right before he passes: the inside of the left boot takes the ball across and it
    # rolls there on its own until the right one plays it (2027.57.3; it used to lie in the way of the
    # left boot, and what kept it out of the boot threw it a foot aside within three frames).
    across = {'neymar': (6.94, 0, (.30, -1.))}
    for name, who, a, p, near, b, q in (('abdu', abdu, T1, B1, 3.2, T2, B2), ('neymar', neymar, T2, B2, 5.65, T3, B3),
                                        ('messi', messi, T3, B3, 9.1, T4, B4)):
        marks = who.touches(near - .5, b)
        k = min(range(len(marks)), key=lambda i: abs(marks[i][0] - near))
        t, side, place, way = marks[k]
        came = np.asarray(p, float) - place[:2]
        came /= np.linalg.norm(came)
        meet = who.boots.ball(who.seq, who.index(t), side, came + way[:2] * .8)  # it runs into his stride
        far = np.linalg.norm(meet[:2] - p)
        print('   %s takes it at %.2f with the %s boot, %.1f m at %.1f m/s' % (
            name, t, 'right' if side else 'left', far, far / (t - a)))
        ball.push(a, (*p, RADIUS), t, meet, ease=.22, hop=.16)
        first[name] = t
        after = [(s, who.boots.ball(who.seq, who.index(s), e, w)) for s, e, o, w in marks[k + 1:] if s < b - .24]
        if name in across:
            s1, side1, way1 = across[name]
            after = [o for o in after if o[0] < s1 - .30] + [(s1, who.boots.ball(who.seq, who.index(s1), side1, way1))]
        line = [(t, meet)] + after + [(b, np.array([*q, RADIUS]))]
        for (a1, p1), (b1, q1) in zip(line, line[1:]):
            ball.push(a1, p1, b1, q1, ease=.5)
    ball.push(T4, (*B4, RADIUS), T5, (*SHOT, RADIUS), ease=.25, hop=.05)
    # the shot: 30 m/s, rising, bent a little, under the bar and inside the far post
    corner = np.array([GOAL_X, -3.22, 2.14])
    fly = T5 + .70
    ball.fly(T5, [(T5, *SHOT, RADIUS), (T5 + .23, 41.9, 1.35, .98), (T5 + .47, 48.6, -.75, 1.74), (fly, *corner),
                  (fly + .055, 56.45, -3.50, 2.16)], np.array([6., -14., 26.]))
    # it dies in the net and drops
    drop = [(fly + .055, 56.45, -3.50, 2.16), (fly + .16, 56.62, -3.52, 2.02), (fly + .40, 56.3, -3.42, 1.30),
            (fly + .66, 56.0, -3.35, RADIUS)]
    ball.fly(fly + .055, drop, np.array([2., -4., 3.]))
    ball.push(fly + .66, (56.0, -3.35, RADIUS), fly + 1.5, (55.5, -3.1, RADIUS))
    return gait, stars, ball, first, dict(T1=T1, T2=T2, T3=T3, T4=T4, T5=T5, goal=fly, M2=M2, M3=M3, M4=M4, SHOT=SHOT)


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


# Where they are, and when: (second, x, y). They press the man who has the ball, come a step too late,
# turn and chase the next one; nobody strolls while Uzbekistan passes (2027.57.3). The passes are played
# at 2.05, 4.55, 8.05 and 10.55, the shot at 11.85.
SPAIN = [
    # closes Farrukh down from the front, then after the ball all the way
    [(0., 4.6, -6.6), (.8, 1.0, -4.6), (1.5, -2.8, -1.4), (2.1, -4.3, .9), (2.8, -3.3, 2.9), (3.7, 1.2, 5.6), (4.7, 6.6, 8.2),
     (5.6, 11.6, 6.6), (6.7, 17.0, 3.4), (8.1, 21.0, 2.2), (9.4, 24.0, 3.0), (10.6, 27.2, 2.8), (11.7, 30.6, 1.8), (12.5, 33.6, .8), (13.5, 37.0, -.2), (15., 40.2, -1.0)],
    # comes back behind Farrukh and goes on to Abdujabborov
    [(0., -17.6, -4.6), (1.0, -12.4, -1.8), (2.05, -7.7, .5), (3.0, -3.0, 5.6), (3.9, 2.0, 9.4), (4.7, 6.0, 11.0), (5.6, 10.2, 9.6),
     (6.8, 15.2, 7.2), (8.1, 20.2, 5.0), (9.6, 25.2, 4.2), (11.0, 30.4, 4.4), (12.2, 34.6, 4.8), (13.4, 37.4, 5.0), (15., 39.4, 5.0)],
    # rushes out at Abdujabborov: the ball goes past him
    [(0., 21.4, 1.0), (1.4, 18.6, 2.6), (2.6, 15.2, 5.4), (3.6, 11.8, 8.6), (4.5, 9.5, 10.5), (5.2, 10.5, 8.8), (6.0, 14.2, 5.0),
     (6.8, 18.4, 1.8), (7.6, 22.2, .2), (8.3, 25.0, -.8), (9.2, 28.0, -4.0), (10.2, 31.8, -8.0), (11.0, 33.8, -7.2), (12.4, 36.4, -4.6), (15., 38.6, -3.4)],
    # chases Abdujabborov along the wing
    [(0., -9.4, 25.0), (1.2, -5.0, 23.0), (2.4, .2, 20.0), (3.5, 4.0, 17.0), (4.5, 6.5, 14.9), (5.4, 10.2, 12.8), (6.8, 17.2, 10.2),
     (8.2, 22.8, 9.4), (9.8, 28.2, 8.6), (11.4, 34.4, 7.2), (12.3, 37.4, 6.2), (13.4, 40.0, 5.6), (15., 42.0, 5.2)],
    # goes with Neymar and stays on his heels
    [(0., 7.6, 14.6), (1.6, 9.6, 11.2), (3.0, 12.4, 9.0), (4.4, 15.6, 6.4), (5.4, 19.0, 3.6), (6.3, 21.2, 1.0), (7.0, 23.2, -.2), (7.9, 24.6, -1.2),
     (8.6, 26.0, -4.6), (9.4, 29.2, -9.4), (10.2, 32.6, -11.0), (10.8, 34.8, -10.6), (11.6, 36.6, -7.6), (13., 39.2, -5.0), (15., 40.6, -4.4)],
    # steps out of the line at Neymar
    [(0., 41.0, 5.6), (2.0, 38.6, 5.0), (4.0, 36.0, 4.4), (5.4, 34.0, 3.6), (6.5, 31.2, 1.8), (7.3, 28.6, -.4), (8.05, 27.5, -1.1),
     (8.8, 28.6, -2.0), (9.7, 30.6, -4.2), (10.6, 32.4, -4.6), (11.6, 34.2, -4.4), (12.6, 37.0, -4.2), (13.6, 39.8, -4.2), (15., 42.4, -4.2)],
    # runs at Messi from the goal side
    [(0., 44.6, -6.4), (3.0, 43.6, -6.8), (6.0, 43.4, -7.4), (7.6, 43.8, -9.4), (8.6, 43.6, -13.0), (9.4, 41.6, -14.6), (10.1, 39.6, -12.6), (10.6, 39.0, -10.6),
     (11.3, 40.2, -8.0), (12.3, 42.8, -5.6), (13.4, 44.8, -4.8), (15., 46.4, -4.6)],
    # tracks Messi on the wing
    [(0., 6.4, -23.0), (2., 11.4, -22.2), (4., 18.0, -21.2), (6.0, 24.6, -19.6), (7.6, 28.6, -18.4), (8.8, 31.0, -17.0), (9.7, 33.4, -14.6),
     (10.5, 35.4, -12.2), (11.2, 37.2, -9.6), (12.4, 40.6, -6.8), (13.6, 43.4, -6.0), (15., 45.0, -5.8)],
    # the last man: throws himself before the shot
    [(0., 46.4, 2.6), (4.0, 45.4, 3.2), (8.0, 45.6, 5.0), (9.6, 45.4, 8.0), (10.7, 43.0, 8.0), (11.5, 40.0, 5.8), (12.0, 39.0, 4.2), (12.7, 40.2, 2.8),
     (13.8, 43.2, 1.6), (15., 45.2, 1.4)],
    # comes across from the far wing: he covers behind the one who presses
    [(0., 23.0, 22.4), (1.4, 21.4, 19.4), (2.8, 18.8, 16.8), (3.9, 17.8, 14.2), (4.9, 19.4, 11.4), (6.0, 23.0, 8.0), (7.2, 26.8, 4.6),
     (8.2, 29.2, 2.2), (9.4, 32.2, .6), (10.6, 35.2, -.6), (11.4, 38.0, -2.6), (12.2, 41.0, -4.2), (13.4, 44.6, -4.0), (15., 47.0, -3.0)],
]
UZBEKISTAN = [([(8., 25.), (22., 23.), (37., 17.), (47., 8.)], 2.6, 3.), ([(-14., -9.), (2., -8.), (18., -7.), (30., -3.)], 1.8, 2.4),
              ([(-23., 8.), (-12., 6.), (2., 5.), (16., 6.)], 1.5, 2.)]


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
    gait, stars, ball, first, K = attack(takes)
    begin, end = FILM
    T1, T2, T3, T4, T5, goal = (K[k] for k in ('T1', 'T2', 'T3', 'T4', 'T5', 'goal'))
    path = ball.track()
    left = clear(path, stars, [p.boots for p in stars], begin, int((T5 - begin - .02) * f.RATE), [p.index(t) for p, t in zip(stars, (T1, T2, T3, T4))])
    print('   the ball is never deeper than %.0f mm in a boot' % (left * 1000))
    n = len(path)
    clock = begin + np.arange(n) / f.RATE
    out = {}
    eyes_ball = f.gaussian(path[:, :3], 6.)
    # whom the passer looks at just before he plays it, then the ball again
    glance = [(0, 1, T1), (1, 2, T2), (2, 3, T3), (3, 4, T4)]
    for i, (name, p) in enumerate(zip(('farrukh', 'abdu', 'neymar', 'messi', 'ronaldo'), stars)):
        target = eyes_ball.copy()
        for a, b, t in glance:
            if a == i:
                w = (f.smooth((clock - (t - 1.15)) / .2) * f.smooth((t - .42 - clock) / .2))[:, None]
                target = target * (1 - w) + (stars[b].seq.root[:, :] + np.array([0, 0, 1.5])) * w
        if name == 'ronaldo':
            w = f.smooth((clock - T5 - .15) / .3)[:, None]
            target = target * (1 - w) + np.array([55., -3., 1.6]) * w
        f.look(p.seq, target, np.full(n, .85))
        f.arms_clear(p.seq)
        film_hold.own_arms(p)
        k = {0: T1, 1: T2, 2: T3, 3: T4, 4: T5}[i]
        gap = np.linalg.norm(p.boots.at(p.seq, p.index(k), 1) - path[p.index(k), :3], axis=1).min() - RADIUS
        print('   %-8s steps %.0f mm, the ball leaves the boot at %.0f mm' % (name, p.far * 1000, gap * 1000))
        out[name] = (begin, p.seq)
    out['keeper'] = (begin, keeper(path, T5, goal, begin, end))
    for team, group in (('es', SPAIN), ('uz', UZBEKISTAN)):
        for i, plan in enumerate(group):
            p = Player(gait, begin, end, MEAN)
            if team == 'es':
                p.run(begin, end, [q[1:] for q in plan], timed=plan, phase=(begin, (i * .37) % 1)).build()
            else:
                way, v0, v1 = plan
                p.run(begin, end, way, v0=v0, v1=v1, phase=(begin, (i * .37) % 1)).build()
            p.stand_on_turf([s for k, (_, s) in out.items() if k != 'keeper'])
            f.look(p.seq, eyes_ball, np.full(n, .8))
            f.arms_clear(p.seq)
            film_hold.own_arms(p)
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

    def passer(man, T, to, first, off, ahead, high, wide, close, seed, face=1.50):
        """A man plays the ball, seen from the front: his face, the ball at his feet and the boot that
        meets it in one picture; the lens goes back with him, and when the ball has left past it, it
        comes to his face. `off`: degrees off his way, to his left; `wide`, `close`: fields of view."""
        at = f.steady(man.seq.root[:, :2], 45.)
        i, j = man.index(first), man.index(T)
        run = at[j] - at[i]
        aim = np.asarray(to, float)[:2] - man.seq.root[j, :2]
        way = run / np.linalg.norm(run) + aim / np.linalg.norm(aim)
        yaw = math.atan2(way[1], way[0]) + math.radians(off)
        soft = f.steady(man.seq.root[:, :2], 14.)
        def shot(t, u, s):
            c = lambda path, x: np.stack([np.interp(x, clock, path[:, 0]), np.interp(x, clock, path[:, 1]), 0 * x], 1)
            stays = T + .25 - .25 * np.exp(-np.maximum(0, t - T) / .25)  # it comes to rest when the ball is gone
            eye = c(at, np.where(t < T, t, stays)) + np.array([math.cos(yaw), math.sin(yaw), 0]) * ahead + up(high) + ease(u) * vec(0, 0, .16)
            w = step(t, T + .06, T + .62)
            focus = c(soft, t) + up(.90) * (1 - w) + up(face) * w
            return eye + hand(s, .006, seed), focus, wide + (close - wide) * w[:, 0]
        return shot
    farrukh, abdu, neymar, messi, _ = stars
    lens.shot([(0, .75), (1.05, 1.72), (1.75, 2.12), (2.75, 2.78)], passer(farrukh, T1, K['M2'], .7, 24., 5.3, .92, 28., 13.5, 0.))
    lens.shot([(0, 3.20), (1.05, 4.22), (1.75, 4.62), (2.75, 5.28)], passer(abdu, T2, K['M3'], 3.2, 22., 5.4, .96, 28., 13.5, 1.))
    lens.shot([(0, 6.30), (1.55, 7.72), (2.25, 8.12), (3.35, 8.84)], passer(neymar, T3, K['M4'], 6.3, -24., 5.2, .80, 29., 13.5, 2.))
    lens.shot([(0, 9.15), (1.05, 10.20), (1.70, 10.62), (2.70, 11.28)], passer(messi, T4, K['SHOT'], 9.1, -20., 5.1, .92, 28., 14., 3.))

    def s4(t, u, s):  # Ronaldo comes to the ball, from the front
        eye = vec(42.2, .15, .60) + ease(u) * vec(-1.5, .25, -.08)
        return eye + hand(s, .004, 4.), R(t) * vec(.7, .7, 1) + vec(35.3, 2.6, 0) * vec(.3, .3, 1) + up(.98), 25 + 3 * u
    lens.shot([(0, 10.92), (.55, 11.34), (1.45, 11.70)], s4)

    strike = np.array([35.3, 2.6, 0.])

    def s5(t, u, s):  # the strike: the backswing, the boot through the ball, the leg flying on
        eye = strike[None] + vec(2.15, -2.45, .30) + ease(u) * vec(.25, -.25, .22)
        focus = strike[None] + vec(-.10, .15, .62) + ease(u) * vec(.15, .0, .22)
        return eye, focus, 40 + 2 * u
    lens.shot([(0, 11.56), (.50, 11.70), (1.25, 11.80), (1.95, 11.875), (2.35, 12.00), (2.60, 12.12)], s5)

    aim = np.array([55., -3.22, 2.14]) - np.array([35.3, 2.6, .11])
    aim /= np.linalg.norm(aim)
    side = np.cross(aim, [0, 0, 1.])
    side /= np.linalg.norm(side)

    def s6(t, u, s):  # with the ball
        k = ease(u)
        eye = ball_true(t) - aim[None] * (1.05 + .85 * k) + side[None] * (.42 - .30 * k) + up(.20) + up(.12) * k
        focus = ball_true(t) + aim[None] * 6 + up(.12)
        return eye, focus, 46 + 6 * u
    lens.shot([(0, 11.93), (.7, 12.10), (1.55, 12.33)], s6)

    def s7(t, u, s):  # the keeper: every inch, and a hand too short
        eye = vec(49.4, -6.0, .78) + ease(u) * vec(.7, .35, .22)
        focus = vec(54.0, -1.0, 1.20) + step(t, 12.05, 12.55) * vec(.1, -1.35, .38)
        return eye + hand(s, .004, 5.), focus, 39 - 3 * u
    lens.shot([(0, 11.98), (.45, 12.22), (1.9, 12.545), (2.25, 12.64)], s7)

    def s8(t, u, s):  # from behind the net
        eye = vec(58.6, -4.9, 1.55) + ease(u) * vec(-.2, .5, -.15)
        return eye, vec(55.2, -2.7, 1.72) + ease(u) * vec(0, .2, -.2), np.full(len(t), 52.)
    lens.shot([(0, 12.46), (.55, 12.58), (1.15, 12.90), (1.5, 13.25)], s8)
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


def calm(p, w, yaw, up=None, sway=.30):
    """Who holds somebody does not turn about on his own: from the weight w(t) on the trunk keeps the
    mean pose of its stand, with a part (`sway`) of what it does in the take, and faces `yaw`; the chest
    leans to `up` (x, y of its axis in the scene)."""
    seq = p.seq
    t = p.begin + np.arange(len(seq)) / f.RATE
    use = w(t)
    pos, world = seq.fk()
    feet = [(pos[:, leg[2]].copy(), world[:, leg[2]].copy()) for leg in f.LEGS]
    stand = use > .99
    root = seq.root[stand].mean(0)
    whole = None
    for bone in (0, 1, 2):
        q = f.continuous(seq.q[:, bone])
        mean = f.qnorm(q[stand].mean(0))
        if bone == 0:
            turn = yaw - math.atan2(*f.qrot(mean, f.FRONT)[1::-1])
            turn = (turn + math.pi) % (2 * math.pi) - math.pi
            mean = f.qmul(f.qaxis(f.UP, np.array(turn)), mean)
            whole = mean
        elif bone == 1 and up is not None:
            now = f.qmul(whole, mean)
            axis = np.array([up[0], up[1], math.sqrt(1 - up[0] ** 2 - up[1] ** 2)])
            mean = f.qmul(f.qinv(whole), f.qmul(f.qbetween(f.qrot(now, f.UP), axis), now))
        if (q[stand][0] * mean).sum() < 0:
            mean = -mean
        seq.q[:, bone] = f.qlerp(q, np.broadcast_to(mean, q.shape).copy(), (1 - sway) * use)
    seq.root += (root - seq.root) * ((1 - sway) * use)[:, None] * [1, 1, 1]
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


def mate(takes, gait, begin, end, start, way, arrive, place, turn_to, hop=0., v0=4.2, source=None, shape=f.Seq.shape):
    """A team mate runs in, stops at `place` at `arrive` seconds and stays, looking at `turn_to`."""
    p = Player(gait, begin, end, shape)
    p.arrive = arrive
    look_way = math.atan2(turn_to[1] - place[1], turn_to[0] - place[0])
    name, a, b = source or STANDS
    long = end - arrive + .4
    parts = []
    s = takes.cut(name, a + hop, b)
    parts = [s]
    while sum(len(x) for x in parts) < long * f.RATE:
        parts.append(takes.cut(name, a, b))
    at, where = arrive, np.asarray(place, float) / shape.tall
    p.run(begin, arrive + .12, [start] + list(way), v0=v0)
    for i, s in enumerate(parts):
        s = facing(s, look_way, where)
        p.clip((at, s), .24 if i == 0 else .20)
        at += (len(s) - 1) / f.RATE - .20
        if at > end:
            break
    p.build()
    f.step_over(p.seq, arrive - .02, arrive + .30, 0, .05)
    f.pick_up(p.seq, arrive - begin - .75, arrive - begin + .05)
    return p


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
    return f.gaussian(p.seq.drawn()[0][:, 2] + np.array([0, 0, .12]), 5.)


WIDE = (lambda t: np.stack([.70 + 0 * t, -.10 + .05 * np.sin(t * 5.1), .52 + .10 * np.sin(t * 3.1)], 1),
        lambda t: np.stack([-.70 + 0 * t, -.10 + .05 * np.sin(t * 5.1 + 1.), .52 - .10 * np.sin(t * 3.1)], 1))
OPEN = ((.3, .8, -.5), (-.3, .8, -.5))  # elbows: back and down


def wings_run(takes, gait, begin, end, stop, long=13., stand=('14_24', 13.05, 15.2), shape=f.Seq.shape):
    """He flies: arms spread, a long bend, and stops in front of the stand with the arms still out."""
    p = Player(gait, begin, end, shape)
    slow = facing(takes.cut('104_56', .40, 1.96), math.pi / 2, (0, 0))  # a man needs his last six steps to stop
    slow.root[:, :2] -= slow.root[-20, :2]
    s = facing(takes.cut(*stand), math.pi / 2, (0, 0))
    at = stop - 1.32
    p.run(begin, at + .1, [(-2.6, -long), (.5, -long * .70), (.7, -long * .46)], v0=4.8)
    p.clip((at, slow), .22)
    p.clip((stop, s), .24)
    p.build()
    f.step_over(p.seq, stop - .02, stop + .30, 0, .04)
    return p


def joy_wings(takes, gait):
    end = 8.2
    shape = squad()
    hero = wings_run(takes, star_gait(takes), 0., end, 3.0, 10.2, shape=shape[0])
    # his flight goes over into open arms, then he opens them to his team mates
    gesture(hero, lambda t: .84 * window(t, -.5, 5.2, .3, .5), *WIDE, OPEN)  # the shoulders still run
    lean(hero, lambda t: window(t, 2.6, 5.0), -.13)
    f.arms_clear(hero.seq)
    return gather(takes, gait, hero, 4.75, end, shape, still=4.0), [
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
    shape = squad()
    hero = Player(star_gait(takes), 0., end, shape[0])
    down = 1.55
    hero.run(0., down + .12, [(-1.4, -11.), (-.4, -7.)], v0=4.9, v1=4.8)
    hero.clip((down, kneel(down, end, -4.2, down + 1.5)), .20)
    hero.build()
    meet = 4.55
    c = hero.seq.root[int((meet + .3) * f.RATE), :2] * hero.tall
    P = lambda x, y: (c[0] + x, c[1] + y)
    mates = []
    for i, (start, by, place, eyes, hop, yaw) in enumerate((
            (P(-5., -18.), P(-3., -7.), P(-.60, -.10), P(.1, 1.), 0., 62), (P(5., -20.), P(3.2, -8.), P(.60, -.08), P(-.1, 1.), .35, 118),
            (P(-1.5, -22.), P(-1.2, -8.), P(-.34, -.86), P(-.05, .4), .32, 84), (P(3., -23.), P(1.8, -8.), P(.36, -.88), P(.05, .4), .5, 96))):
        m = mate(takes, gait, 0., end, start, [by], meet + (0., .35, .7, 1.)[i], place, eyes, hop, shape=shape[i + 1])
        m.stand = (math.radians(yaw),)
        lean(m, lambda t, a=m.arrive: window(t, a - .15, end + 9, .7), .50 if i < 2 else .42)  # down to him
        mates.append(m)
    return together(hero, mates[:2], mates[2:], meet - .05, end, low=True), [
        (1.95, lambda t, u, s: (vec(-1.2, 6.2, .62) + ease(u) * vec(.3, -.6, -.1), hero_at(hero, t, .98 - .24 * u), 13 + 11 * f.smooth(u))),
        (2.55, lambda t, u, s: (orbit((0, -.6), 3.5, .75 - .9 * f.smooth(u), .55 + .25 * u), hero_at(hero, t, .92), 37 - 3 * u)),
        (3.10, lambda t, u, s: (orbit((0, -.3), 4.7, -.75 + .7 * f.smooth(u), 1.35 + .9 * f.smooth(u)), vec(0, -.25, .92) + 0 * ease(u), 38 + 2 * u))]


def open_arms(takes, seq, start, w, take=('132_01', 1.25, 10.6)):
    """His arms open and stay open as a man holds them (CMU 132_01 walks with his arms out): the
    shoulders and elbows of the recording, from the second `start` of `seq`, by the weight w(t)."""
    arms = takes.cut(*take)
    n = len(seq)
    t = np.arange(n) / f.RATE
    x = (t - start) * f.RATE
    long = len(arms) - 1
    x = np.where(x > 260, 260 + np.abs((x - 260 + (long - 260)) % (2 * (long - 260)) - (long - 260)), np.maximum(x, 0))  # there and back
    held = arms.at(x)
    use = w(t)
    for b in (3, 4, 5, 6):
        seq.q[:, b] = f.qlerp(seq.q[:, b], held.q[:, b], use)
    return seq


def arrives(takes, gait, end, stop, long, shape):
    """He runs to the stand (104_04, 104_37), eases off (104_57), walks the last steps and stands
    (16_34); he stops at (0, 0) at the second `stop`, looking along +y."""
    way = math.pi / 2
    walk_at, slow_at = stop - 1.72, stop - 1.72 - 1.02
    ends = facing(takes.cut('16_34', .52, 2.46), way, (0, 0))
    ends.root[:, :2] -= ends.root[int(1.72 * f.RATE), :2]
    slow = facing(takes.cut('104_57', .10, 1.36), way, (0, 0))
    slow.root[:, :2] += ends.root[12, :2] - slow.root[int(1.02 * f.RATE) + 12, :2]
    hero = Player(gait, 0., end, shape)
    first = slow.root[0, :2] * shape.tall
    hero.run(0., slow_at + .10, [(first[0] - 1.5, first[1] - long), (first[0] - .5, first[1] - long * .5)], v0=4.8)
    hero.clip((slow_at, slow), .22)
    hero.clip((walk_at, ends), .24)
    at = walk_at + (len(ends) - 1) / f.RATE - .34
    place = ends.root[-20, :2]
    while at < end:
        s = facing(takes.cut('77_02', 1., 6.4), way, place)
        hero.clip((at, s), .34)
        at += (len(s) - 1) / f.RATE - .3
    hero.build()
    f.step_over(hero.seq, stop + .02, stop + .44, 1, .03)
    return hero


# Whose body is whose in the embrace of a match, where anybody may stand there: two of the star models
# and the bodies of the squads (squadbody.hpp), all of a middling height and weight.
SQUAD = [(k, 1.82, 77) for k in ('ronaldo', 'squad_luka', 'valverde', 'squad_amir', 'squad_luka')]


def together(hero, beside, behind, at, end, still=None, low=False, settle=True, hand=-.08):
    """They have reached him: one at each side with an arm round his back and a palm on his chest, his
    own arms go over them and lie on their backs; the two who come last lay a hand on his
    shoulder and the other one on the back of the one before them. Every palm lies on a shirt and no arm goes through anybody: the
    places are given on the bodies (rest pose, metres), then film_hold makes the arms give way
    (2027.57.3). `still`: from when on he faces his people and does not turn about.
    `low`: he is on his knees, they bend down to him and he holds them by the near side.
    `hand`: where his palms lie on their backs, from the spine to the far shoulder (-: to his own side)."""
    people = {'man0': hero, **{'man%d' % (i + 1): m for i, m in enumerate(beside + behind)}}
    finish(people)
    centre = hero.seq.root[int(min(len(hero.seq) - 1, (at + .6 - hero.begin) * f.RATE)), :2] * hero.tall
    for m in beside + behind:
        calm(m, lambda t, a=m.arrive: window(t, a - .10, end + 9, .8), *m.stand)
    if not low:
        calm(hero, lambda t: window(t, at + .1 if still is None else still, end + 9, 1.), math.pi / 2, (0., .02), .45)
        huddle(hero, centre / hero.tall, lambda t: window(t, at + .2, end + 9, .9), 0.)
        for i, m in enumerate(beside + behind):
            huddle(m, centre / m.tall, lambda t, a=m.arrive: window(t, a - .15, end + 9, .55), .04 if i < 2 else .05, .03, .03 * i)
    for p in people.values():
        p.seq.grow(p.shape)
    head = shoulders(hero)
    for m in beside + behind:
        f.look(m.seq, head, np.full(len(m.seq), .60), .10)
    for p in people.values():
        film_hold.own_arms(p)
    clock = hero.begin + np.arange(len(hero.seq)) / f.RATE
    n = len(clock)

    def frame(p):
        pos, world = p.seq.drawn()
        return pos[:, 1].copy(), world[:, 1].copy(), p.shape

    def on(body, x, y, z):
        """A place on a man (his rest pose: x to his left, y to his back, z up), as he moves."""
        p = np.stack(np.broadcast_arrays(np.asarray(x, float), y, np.asarray(z, float)), -1) - body[2].bind[1]
        return body[0] + f.qrot(body[1], np.broadcast_to(p, (n, 3))) * body[2].tall

    def lay(seq, side, target, use, pole, twist=0.):
        f.solve_arm(seq, side, target, use, pole, seq.shape.palm[side], twist)

    def way(body, x, y, z):
        return f.qrot(body[1], np.broadcast_to(np.array([x, y, z], float), (n, 3)))
    frames = {k: frame(p) for k, p in people.items()}
    him = frames['man0']
    touch, sides = [], {}
    for i, m in enumerate(beside):
        name = 'man%d' % (i + 1)
        mine = frames[name]
        s = 1. if f.qrot(f.qinv(him[1]), mine[0] - him[0])[-60:, 0].mean() > 0 else -1.  # at his left: 1
        sides[s] = name
        inner, outer = (1, 0) if s > 0 else (0, 1)
        come = m.arrive
        w = f.smooth((clock - come + .85) / .60)
        # round his back, the palm on the far ribs: the hand is there before he is
        lay(m.seq, inner, on(him, -s * .05, .235 + .02 * i, 1.28 - .11 * i), w, way(him, s * .1, .35, -1.))
        # and the other one on his chest: it comes round from outside, by a place in front of his own
        # hip, and pats him; the elbow is out in front, there is no room for it between the two bodies
        pat = np.abs(np.sin(math.pi * 1.15 * (clock - come) + .9 * i)) * f.smooth((clock - come - .5) / .4)
        near = 1 - f.smooth((clock - come + .20) / .70)
        over = f.smooth((clock - come + .50) / .70)[:, None]
        out = 1. if outer == 0 else -1.
        goal = on(him, s * (.125 + .10 * near), -.225 - .20 * near - .03 * pat, 1.31 - .12 * i - .08 * near)
        lay(m.seq, outer, on(mine, out * .36, -.32, 1.16) * (1 - over) + goal * over, f.smooth((clock - come + 1.0) / .55),
            way(mine, out, -.1, -.9) * (1 - over) + way(him, s, -.5, -.5) * over)
        # his arm: up to let him in, over him, down on his back
        up = f.smooth((clock - come + 1.05) / .75)
        down = f.smooth((clock - come + .12) / 1.0)
        down = down[:, None]
        if low:
            goal = on(him, s * .52, .44, 1.48) * (1 - down) + on(mine, -s * .165, .10, 1.10) * down
            goal += way(him, 0, .08, 0) * np.sin(math.pi * down)
        else:
            goal = on(him, s * .58, .16, 2.12) * (1 - down) + on(mine, s * hand, .215, 1.40) * down
            goal += way(him, 0, .34, .10) * np.sin(math.pi * down)  # round behind his head
        lay(hero.seq, 0 if s > 0 else 1, goal, up, way(him, s * .1, 1., -.55))
        rest = lambda t, a=come + .85: f.smooth((t - a) / .35)
        touch += [(name, inner, 'man0', rest), (name, outer, 'man0', rest), ('man0', 0 if s > 0 else 1, name, rest)]
    for i, m in enumerate(behind):
        name = 'man%d' % (len(beside) + i + 1)
        s = 1. if f.qrot(f.qinv(him[1]), frames[name][0] - him[0])[-60:, 0].mean() > 0 else -1.
        friend = frames[sides[s]]
        w = f.smooth((clock - m.arrive + .85) / .60)
        lift = .20 * (1 - f.smooth((clock - m.arrive + .10) / .55))
        inner, outer = (1, 0) if s > 0 else (0, 1)
        lay(m.seq, inner, on(him, s * .185, .06, 1.535 + lift), w, way(him, -s * .5, .1, -.6), .7)
        lay(m.seq, outer, on(friend, -s * .05 if low else 0., .235 + lift, 1.20), w, way(him, s * .6, .1, -.6))
        rest = lambda t, a=m.arrive + .55: f.smooth((t - a) / .35)
        touch += [(name, inner, 'man0', rest), (name, outer, sides[s], rest)]
    if settle:
        deep = film_hold.settle(people, at - 1.1, end, touch)
        print('   the embrace: %.0f mm inside at the worst' % (deep * 1000))
    return people


COME = (((-7., -18.5), (-3.0, -6.)), ((6.5, -20.5), (3.2, -7.)), ((-2.5, -21.5), (-1.6, -8.)), ((3., -23.5), (1.8, -8.)))


def gather(takes, gait, hero, meet, end, shape, come=COME, v0=(4.2,) * 4, still=None, room=.58, face=28, hand=-.08):
    """The four come running from behind and take him in their arms: the first at the second `meet`,
    two beside him and two at his back - his face and his chest stay free. `come`: where each of them
    starts and what he runs by, seen from the scorer. `room`: from the middle of him to those beside,
    `face`: how far they turn to him (degrees)."""
    c = hero.seq.root[int((meet + .3) * f.RATE), :2] * hero.tall
    P = lambda x, y: (c[0] + x, c[1] + y)
    #        place         looks at    the take  yaw
    stand = ((-room, .06), (.05, 1.6), 0., 90 - face), ((room, .06), (-.05, 1.6), .35, 90 + face), \
            ((-.285, -.80), (-.10, .4), .2, 88), ((.295, -.82), (.10, .4), .5, 92)
    mates = []
    for i, ((start, by), (place, eyes, hop, yaw), late) in enumerate(zip(come, stand, (0., .35, .7, 1.))):
        m = mate(takes, gait, 0., end, P(*start), [P(*by)], meet + late, P(*place), P(*eyes), hop, v0[i], shape=shape[i + 1])
        m.stand = (math.radians(yaw), (.05 if yaw < 90 else -.05, .06 if abs(yaw - 90) > 9 else -.05))
        mates.append(m)
    return together(hero, mates[:2], mates[2:], meet - .05, end, still, hand=hand)


def squad():
    return [film_hold.shape(*k) for k in SQUAD]


def joy_open(takes, gait, end=8.3, stop=4.35, long=10., cast=SQUAD, room=.58, face=28, hand=-.08):
    """He runs to his people, slows down, opens his arms and stands there; the others come running
    from behind and fall round his neck. `cast`: the model, the height and the
    weight of the scorer, then of the others in the order they come."""
    shape = [film_hold.shape(*k) for k in cast]
    hero = arrives(takes, star_gait(takes), end, stop, long, shape[0])
    meet = stop + 1.25
    open_arms(takes, hero.seq, stop - 1.75, lambda t: window(t, stop - 1.75, end + 9, .75))
    lean(hero, lambda t: window(t, stop - 1.2, meet + .8, .8, .8), -.07)
    c = hero.seq.root[int((meet + .3) * f.RATE), :2] * hero.tall
    people = gather(takes, gait, hero, meet, end, shape, room=room, face=face, hand=hand)
    return people, [
        (stop - 1.95, lambda t, u, s: (vec(.9, 9.4, 1.15) + ease(u) * vec(-.5, -.6, .05), hero_at(hero, t, 1.04), 10.5 + 5. * f.smooth(u))),
        (2.75, lambda t, u, s: (vec(-1.5, 4.9, .92) + ease(u) * vec(.7, -.5, .22), hero_at(hero, t, 1.16), 29 - 1 * u)),
        (end - stop - .80, lambda t, u, s: (orbit(c, 4.6 - .2 * u, .42 - .80 * f.smooth(u), 1.22 + .40 * f.smooth(u)),
                                            vec(c[0], c[1], 1.20) + vec(0, 0, .10) * ease(u), 27 - 2 * u))]


def joy_fists(takes, gait):
    """A punch at the sky in the jump, then both fists to the stand, again and again."""
    end, top = 8.25, 2.9
    shape = squad()
    hero = Player(star_gait(takes), 0., end, shape[0])
    hop_at, slow_at = top - .56, top - 1.88
    slow = facing(takes.cut('104_56', .40, 1.96), math.pi / 2, (0, 0))
    hop = facing(takes.cut('142_09', 1.84, 2.98), math.pi / 2, slow.root[int((hop_at - slow_at) * f.RATE), :2])
    over = hop.root[-20, :2].copy()  # where he stands afterwards
    slow.root[:, :2] -= over
    hop.root[:, :2] -= over
    first = slow.root[0, :2] * hero.tall
    hero.run(0., slow_at + .10, [tuple(first + (1.1, -5.0)), tuple(first + (.3, -2.4))], v0=4.8)
    hero.clip((slow_at, slow), .22)
    hero.clip((hop_at, hop), .24)
    stand_at = hop_at + (len(hop) - 1) / f.RATE - .30
    s = facing(takes.cut('14_24', 1.2, 4.6), math.pi / 2, hop.root[-20, :2])
    at = stand_at
    while at < end:
        hero.clip((at, s), .3)
        at += (len(s) - 1) / f.RATE - .3
    hero.build()
    f.step_over(hero.seq, hop_at - .02, hop_at + .26, 1, .04)
    f.step_over(hero.seq, stand_at - .02, stand_at + .34, 0, .05)
    gesture(hero, lambda t: window(t, top - .32, top + .40, .28, .28), lambda t: np.stack([.40 + 0 * t, -.18 + 0 * t, .22 + 0 * t], 1),
            lambda t: np.stack([-.24 + 0 * t, -.22 + 0 * t, 1.12 + 0 * t], 1), ((.5, .6, -1), (-1, .1, .2)))
    beats = (3.84, 4.36, 4.88)
    gesture(hero, lambda t: window(t, top + .55, 5.55, .3, .5), lambda t: pump(t, beats, (.36, -.30, .16), (.34, -.34, .84)),
            lambda t: pump(t, beats, (-.36, -.30, .16), (-.34, -.34, .84)), ((1, .3, -.4), (-1, .3, -.4)))
    seq = hero.seq
    t = np.arange(len(seq)) / f.RATE
    hit = pump(t, beats, (1., 0, 0), (0., 0, 0))[:, 0]
    seq.root[:, 2] -= .06 * hit
    seq.q[:, 1] = f.qmul(f.qaxis(np.array([1., 0, 0]), .16 * hit), seq.q[:, 1])
    f.arms_clear(hero.seq)
    return gather(takes, gait, hero, 5.75, end, shape, still=4.75), [
        (2.40, lambda t, u, s: (vec(-2.2, 7.8, 1.0) + ease(u) * vec(.6, -.5, .0), hero_at(hero, t, 1.02), 12.5 + 9 * f.smooth(u))),
        (2.95, lambda t, u, s: (orbit((0, 0), 4.1 - .5 * u, .62 - .75 * f.smooth(u), .45 + .55 * u), hero_at(hero, t, 1.22), 38 - 3 * u)),
        (2.70, lambda t, u, s: (orbit((0, -.1), 4.7, -.70 + .7 * f.smooth(u), 1.25 + 1. * f.smooth(u)), vec(0, -.15, 1.12) + 0 * ease(u), 38 + 2 * u))]


def joy_sky(takes, gait):
    """He slows to a walk, both hands and his eyes go up: this one is for somebody up there."""
    end = 8.0
    shape = squad()
    hero = Player(star_gait(takes), 0., end, shape[0])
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
    f.arms_clear(hero.seq)
    return gather(takes, gait, hero, 5.1, end, shape, still=4.1), [
        (2.35, lambda t, u, s: (vec(2.0, 7.4, 1.05) + ease(u) * vec(-.4, -.6, .1), hero_at(hero, t, 1.10), 14 + 9 * f.smooth(u))),
        (2.65, lambda t, u, s: (orbit((0, -.2), 3.0 - .3 * u, -.75 + .55 * f.smooth(u), 1.05 - .1 * u), hero_at(hero, t, 1.46), 36 - 2 * u)),
        (3.00, lambda t, u, s: (orbit((0, -.1), 4.7, .75 - .75 * f.smooth(u), 1.25 + 1. * f.smooth(u)), vec(0, -.15, 1.12) + 0 * ease(u), 38 + 2 * u))]


def joy_crowd(takes, gait):
    """Along the stand with a hand at the ear, then both arms up: louder!"""
    end = 8.2
    shape = squad()
    hero = Player(star_gait(takes), 0., end, shape[0])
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
    beats = (3.70, 4.32, 4.94)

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
    f.arms_clear(hero.seq)
    return gather(takes, gait, hero, 5.75, end, shape, (((-13., -14.), (-5., -5.)),) + COME[1:], (4.4, 4.2, 4.2, 4.2), 4.75), [
        (2.75, lambda t, u, s: (vec(3.4, 4.2, 1.15) + ease(u) * vec(-.6, .2, .1), hero_at(hero, t, 1.20), 21 + 13 * f.smooth(u))),
        (2.60, lambda t, u, s: (orbit((0, 0), 4.0 - .4 * u, .70 - .5 * f.smooth(u), .75 + .2 * u), hero_at(hero, t, 1.20), 36 - 2 * u)),
        (2.85, lambda t, u, s: (orbit((0, -.1), 4.7, -.70 + .7 * f.smooth(u), 1.25 + 1. * f.smooth(u)), vec(0, -.15, 1.12) + 0 * ease(u), 38 + 2 * u))]


JOYS = (joy_wings, joy_knees, joy_open, joy_fists, joy_sky, joy_crowd)


# ---- the whole trailer ------------------------------------------------------------------------------
JOY = 20.       # the second of the scene the celebration begins at
SPOT = (-21., 31.2)  # in front of their own supporters
NET_TO_END = 12.75  # seconds of the film from the net to the last card (the music: five bars)
FANS = 1.95     # the stand explodes (a shot of the game itself, between two of ours)


# Whose steps they walk: the takes of one actor each, none of them looped (film_walk.py).
WALKS = (['35_%02d' % i for i in (1, 4, 8, 5, 13, 14, 16, 6, 2)],
         ['16_15', '16_32', '16_16', '16_31', '16_47', '16_58', '16_22'],
         ['07_06', '07_01', '07_02', '07_03', '07_08', '07_09', '07_01'],
         ['35_%02d' % i for i in (33, 29, 34, 28, 31, 3, 30, 32)],
         [('91_31', 0), ('91_31', 1), ('91_29', 0), ('91_29', 1)])


def walkers(takes, seconds=17.5):
    """Five men on their way out of the tunnel: everybody walks as he walks, at one pace."""
    out = {}
    for i, plan in enumerate(WALKS):
        seq = film_walk.walk(takes, plan, seconds)
        far, mean = film_walk.plant(seq)
        t = np.arange(len(seq)) / f.RATE
        # eyes: ahead; now and then a look at the stand, each in his own time
        a = np.sin(t * (.50 + .06 * i) + i * 1.7) * f.smooth(np.sin(t * .42 + i * 2.1) * 1.6)
        ahead = f.gaussian(seq.root, 60.) + np.stack([a * 4.5, np.full(len(t), 9.), 1.66 + .55 * np.clip(np.sin(t * .37 + i), -.2, 1.)], 1)
        f.look(seq, ahead, np.full(len(t), .72), .1)
        f.calm(seq, 1.2)
        print('   walk%d %s steps %.0f mm at most, %.0f mean, sliding %.1f cm/s' % (i, plan[0], far * 1000, mean * 1000, f.slide(seq)))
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
    T5, goal = 11.85, 12.55
    strike = film_at(T5, 13.)
    net = film_at(goal, strike + 2.)
    # -- joy: he runs to his people and opens his arms, and the others come running from behind --
    stop = 4.9
    people, _ = joy_open(takes, make_gait(takes), 10.9, stop, 13., [STARS[k] for k in ('ronaldo', 'messi', 'neymar', 'abdu', 'farrukh')], .545, 14, .03)
    names = {'man0': 'ronaldo', 'man1': 'messi', 'man2': 'neymar', 'man3': 'abdu', 'man4': 'farrukh'}
    hero = people['man0']
    c = hero.seq.root[int((stop + 1.6) * f.RATE), :2] + np.array(SPOT)
    for k, p in people.items():
        p.seq.root[:, :2] += np.array(SPOT)
        out['joy_' + names[k]] = (JOY, p.seq)
        if hasattr(p, 'far'):
            print('   joy %-8s steps %.0f mm' % (names[k], p.far * 1000))
    hero.begin = JOY
    lens = Lens()
    lens.now = done + FANS
    lens.shot([(0, JOY + .95), (2.0, JOY + 2.95)], lambda t, u, s: (
        vec(SPOT[0] + 1.0, SPOT[1] + 9.6, 1.15) + ease(u) * vec(-.5, -.6, .05), hero_at(hero, t, 1.04), 10.5 + 5. * f.smooth(u)))
    lens.shot([(0, JOY + 2.98), (.75, JOY + 3.73), (2.9, JOY + 5.62)], lambda t, u, s: (
        vec(SPOT[0] - 1.55, SPOT[1] + 5.0, .92) + ease(u) * vec(.8, -.55, .24), hero_at(hero, t, 1.16), 29 - 1 * u))
    left = net + NET_TO_END + 1.3 - lens.now
    lens.shot([(0, JOY + 5.66), (left, JOY + 5.66 + left * .96)], lambda t, u, s: (
        orbit(c, 4.6 - .2 * f.smooth(u), .42 - .80 * f.smooth(u), 1.22 + .40 * f.smooth(u)),
        vec(c[0], c[1], 1.20) + vec(0, 0, .14) * ease(u), 27 - 3 * u))
    n = len(cams)
    for i, (at, data) in enumerate(lens.shots):
        out['cam%02d' % (n + i)] = (at, data)
    kicks = [film_at(t) for t in (2.05, 4.55, 8.05, 10.55)]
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
        for i, (long, camera) in enumerate(shots):
            n = int(round(long * f.RATE)) + 13
            s = np.arange(n) / f.RATE
            eye, focus, fov = camera(now + s, np.clip(s / long, 0, 1), s)
            data = np.zeros((n, 8))
            data[:, 0:3], data[:, 3:6], data[:, 6], data[:, 7] = eye, focus, fov, now + s
            out['cam%02d' % i] = (now, data)
            now += long
        return out
    return scene


FINE = ('ball', 'farrukh', 'abdu', 'neymar', 'messi', 'ronaldo')  # a boot and a ball move ten centimetres in 10 ms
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
        size = f.write_film(Path(o.out) / (name + '.ufm'), tracks, fine=FINE if name == 'trailer' else ())
        for k, (start, seq) in tracks.items():
            print('   %-8s %.2f s from %.2f' % (k, (len(seq) - 1) / f.RATE, start))
        print('   %d KB' % (size // 1024))
