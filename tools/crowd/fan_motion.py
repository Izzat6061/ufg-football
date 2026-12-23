#!/usr/bin/env python3
"""How the supporters move (2027.57.2): recorded people of the CMU database instead of keyed poses.

Every clip is a loop of a take: the end flows into the beginning, the standing foot stays where it is
and the hands stay clear of the man in the next seat. Nobody clapped or held a flag for the database:
there the legs, the trunk and the head are recorded and only the arms are led, palm to palm, with a
wrist of their own. Bones: the 13 of the engine + the two hands.

UFG_MODIFIED_NOTICE: UFG Football 2027 crowd tooling, 2026-12-23. Motion: mocap.cs.cmu.edu (free for
all uses), see project/mocap_sources/cmu.
"""
import math
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent / 'mocap')]
import film_lib as f  # noqa: E402

RATE = f.RATE  # poses a second in the texture
HANDS = (13, 14)
WRIST = np.array([[.190, -.007, .878], [-.190, -.007, .878]])  # standing, arms down
REST = f.Seq(np.zeros((1, 3)), np.tile([0, 0, 0, 1.], (1, f.BONES, 1))).fk()[0][0]
ELBOWS = (5, 6)
FORE = np.array([WRIST[s] - REST[ELBOWS[s]] for s in (0, 1)])
PALM = np.array([[-.022, -.012, -.085], [.022, -.012, -.085]])  # the skin of the palm, from the wrist
Z = np.array([0., 0., 1.])


def loop(takes, name, start, end, blend=.40, rate=1.):
    """Seconds start..end of a take as a loop that faces -y over (0, 0)."""
    n, b = int(round((end - start) * RATE / rate)), int(round(blend * RATE))
    s = takes.cut(name, start - blend * rate, end, rate)
    lead, body = s[:b + 1], s[b:b + n]
    turn = np.arange(b) / b
    way = f.heading(s.q[:, 0])
    seq = body.copy()
    tail = f.mix(body[n - b:], lead[:b], f.smooth(turn))
    seq.root[n - b:], seq.q[n - b:], seq.contact[n - b:] = tail.root, tail.q, tail.contact
    # it does not wander off
    drift = body.root[-1, :2] - lead.root[b - 1, :2]
    seq.root[n - b:, :2] = body.root[n - b:, :2] - drift * f.smooth(turn)[:, None]
    middle = seq.root[:, :2].mean(0)
    seq = seq.turned(-math.pi / 2 - way.mean(), middle, (0., 0.))
    seq.root[:, :2] = np.clip(seq.root[:, :2] * .8, -.16, .16)
    return seq


def closed(seq, work):
    """`work` on three rounds of the loop, the middle one is taken: no seam."""
    n = len(seq)
    three = f.Seq(np.tile(seq.root, (3, 1)), np.tile(seq.q, (3, 1, 1)), np.tile(seq.contact, (3, 1)))
    work(three)
    return three[n:2 * n]


def ground(seq, eyes=.7):
    """Feet on the floor; `eyes`: how much he looks at the game (it is in front of him and below)."""
    def work(s):
        f.look(s, np.array([0., -20., .3]), np.full(len(s), eyes), .2)
        f.drop_to_turf(s)
        f.lock_feet(s)
        f.calm(s, 1.2)
    return closed(seq, work)


def wave_of(n, seed, parts=3):
    """A loop of n frames that never does the same twice: -1..1."""
    r = np.random.default_rng(seed)
    t = np.arange(n) / n * 2 * np.pi
    v = sum(np.sin(k * t + r.uniform(0, 6.28)) / k for k in range(1, parts + 1))
    return v / np.abs(v).max()


def frame(x, z):
    """The rotation whose x axis is about `x` and whose z axis is `z`."""
    z = z / np.linalg.norm(z, axis=1, keepdims=True)
    x = x - z * (x * z).sum(1, keepdims=True)
    x = x / np.linalg.norm(x, axis=1, keepdims=True)
    return f.qmatrix(np.stack([x, np.cross(z, x), z], 2))


def lead_arm(seq, hand, side, palm, fingers, normal, pole, use=None):
    """The palm of a hand comes to `palm`, looks along `normal`, the fingers point along `fingers`
    (all [n, 3], in the world). hand: [n, 4] of this wrist, rewritten."""
    n = len(seq)
    use = np.ones(n) if use is None else use
    shoulder, elbow = f.ARMS[side]
    pos, world = seq.fk()
    turn = frame(-normal if side == 0 else normal, -fingers)
    wrist = palm - f.qrot(turn, PALM[side])
    H = pos[:, shoulder]
    l1, l2 = np.linalg.norm(f.OFFSETS[elbow]), np.linalg.norm(FORE[side])
    to = wrist - H
    d = np.clip(np.linalg.norm(to, axis=1), abs(l1 - l2) + .05, (l1 + l2) * .995)
    way = to / np.linalg.norm(to, axis=1, keepdims=True)
    out = pole - way * (pole * way).sum(1, keepdims=True)
    out /= np.linalg.norm(out, axis=1, keepdims=True)
    along = (l1 ** 2 - l2 ** 2 + d ** 2) / (2 * d)
    K = way * along[:, None] + out * np.sqrt(np.maximum(0, l1 ** 2 - along ** 2))[:, None]
    A = way * d[:, None]
    chest = world[:, f.PARENT[shoulder]]
    upper = f.qmul(f.limb(K, out), f.qbetween(f.OFFSETS[elbow], -Z))
    fore = f.qmul(f.hinged(A - K, np.cross(way, out)), f.qbetween(FORE[side], -Z))
    # the forearm rolls with the hand: the wrist bends, it does not turn
    axis = FORE[side] / l2
    rel = f.qmul(f.qinv(fore), turn)
    rel = np.where(rel[:, 3:] < 0, -rel, rel)
    roll = 2 * np.arctan2((rel[:, :3] * axis).sum(1), rel[:, 3])
    roll = np.unwrap((roll + np.pi) % (2 * np.pi) - np.pi)
    fore = f.qmul(fore, f.qaxis(np.broadcast_to(axis, (n, 3)), roll * .85))
    goals = {shoulder: f.qmul(f.qinv(chest), upper), elbow: f.qmul(f.qinv(upper), fore)}
    for bone, goal in goals.items():
        seq.q[:, bone] = f.qlerp(seq.q[:, bone], goal, use)
    hand[:] = f.qlerp(hand, f.qmul(f.qinv(fore), turn), use)


def loose_wrists(seq, late=.075, much=.95):
    """A hand is not a board: it comes a little later than the forearm that swings it."""
    n = len(seq)
    _, world = seq.fk()
    out = np.zeros((n, 2, 4))
    lag = int(round(late * RATE))
    for side in (0, 1):
        q = f.continuous(world[:, ELBOWS[side]])
        past = f.qnorm(sum(np.roll(q, k, 0) * np.where((np.roll(q, k, 0) * q).sum(1, keepdims=True) < 0, -1, 1)
                           for k in range(2 * lag + 1)))
        rel = f.qpow(f.qmul(f.qinv(q), past), much)
        angle = 2 * np.arccos(np.clip(np.abs(rel[:, 3]), 0, 1))
        rel = f.qlerp(np.broadcast_to([0, 0, 0, 1.], rel.shape), rel, np.minimum(1, .60 / np.maximum(angle, 1e-6)))
        out[:, side] = rel
    return out


def tuck(seq, wide=.40, over=1.98, roof=9., above=.22):
    """Seats are 67 cm apart: a hand below the heads stays before its own man. `roof`: no hand higher
    (the picture of a card ends there)."""
    pos, world = seq.fk()
    for side in (0, 1):
        s = 1. if side == 0 else -1.
        hand = pos[:, ELBOWS[side]] + f.qrot(world[:, ELBOWS[side]], f.HAND)
        x = hand[:, 0] * s
        limit = wide + above * f.smooth((hand[:, 2] - over + .15) / .3)
        goal = np.where(x > limit - .05, limit - .05 + .05 * np.tanh((x - limit + .05) / .25), x)
        move = np.zeros_like(hand)
        move[:, 0] = f.gaussian(np.tile((goal - x) * s, 3), 4.)[len(seq):2 * len(seq)]
        move[:, 2] = -f.gaussian(np.tile(np.maximum(0, hand[:, 2] - roof + .10) * .8, 3), 4.)[len(seq):2 * len(seq)]
        use = f.smooth(np.linalg.norm(move, axis=1) / .03)
        target = hand + move
        target[:, 1] -= np.abs(move[:, 0]) * .35
        f.solve_arm(seq, side, target, use)
    return seq


def recorded(takes, *cut, fist=None, roof=9., **more):
    """Arms and all from the take. `fist`: where the middle of the right hand's way goes. `roof`: for
    a card of 1.2 x 2.4 m."""
    seq = loop(takes, *cut, **more)
    if fist is not None:
        pos, world = seq.fk()
        hand = pos[:, 6] + f.qrot(world[:, 6], f.HAND)
        f.solve_arm(seq, 1, (hand - hand.mean(0)) * [.55, .8, .9] + np.asarray(fist, float), np.ones(len(seq)))
    seq = ground(tuck(seq, roof=roof) if roof > 3 else tuck(seq, .33, roof=roof, above=.10))
    return seq, loose_wrists(seq)


def chest_frame(seq):
    """Origin between the shoulders and the axes of the chest: left, ahead, up."""
    pos, world = seq.fk()
    mid = (pos[:, 3] + pos[:, 4]) / 2
    q = f.qlerp(world[:, 1], world[:, 0], .3)
    left, ahead, up = (f.qrot(q, np.array(v)) for v in ([1., 0, 0], [0, -1., 0], [0, 0, 1.]))
    return mid, left, ahead, up


def clapping(takes, cut, claps, ahead, height, gap, seed, up=.62, elbow=(.16, -.42, -1.), **more):
    """`claps` in the loop. The left hand waits, the right one does the most of the way; no clap is
    like the other. `elbow`: where the elbows go - down and back, beside the ribs: the forearms come
    forward and in, so the palms meet and the fingers look ahead and up."""
    seq = ground(loop(takes, *cut, **more))
    n = len(seq)
    rng = np.random.default_rng(seed)
    phase = np.arange(n) / n * claps
    # the time between two claps and their width change a little
    late = wave_of(n, seed + 1) * .10
    x = (phase + late) % 1
    wide = np.interp(np.arange(n) / n * claps, np.arange(claps + 1), np.tile(rng.uniform(.80, 1.15, claps), 2)[:claps + 1])
    open_ = np.sin(np.pi * x) ** .85 * gap * wide  # the palms: shut at x = 0
    beat = np.cos(2 * np.pi * x)
    # shoulders and trunk work with the hands
    seq.q[:, 1] = f.qmul(seq.q[:, 1], f.qaxis(np.broadcast_to([1., 0, 0], (n, 3)), .012 * beat + .02 * wave_of(n, seed + 2)))
    seq.q[:, 2] = f.qmul(seq.q[:, 2], f.qaxis(np.broadcast_to([1., 0, 0], (n, 3)), -.02 * beat))
    mid, L, A, U = chest_frame(seq)
    put = lambda a, b, c: L * np.reshape(a, (-1, 1)) + A * np.reshape(b, (-1, 1)) + U * np.reshape(c, (-1, 1))  # noqa: E731
    sway, rise = .030 * wave_of(n, seed + 3), .030 * wave_of(n, seed + 4)
    c = np.ones(n)
    hands = np.zeros((n, 2, 4))
    shut = .012  # the skin of two palms
    lx, rx = sway + shut + open_ * .32, sway - shut - open_ * .68
    lz, rz = height + rise + .010 * beat, height + rise + .022 - .15 * open_
    ly, ry = ahead - .04 * open_, ahead + .010 - .10 * open_
    out = .30 + open_ * .5  # the fingers of a hand at rest are bent: they look a little apart, so the tips meet
    lead_arm(seq, hands[:, 0], 0, mid + put(lx, ly, lz), put(out, .80 * c, up * c), put(-c, 0 * c, 0 * c),
             put(elbow[0] * c, elbow[1] * c, elbow[2] * c))
    lead_arm(seq, hands[:, 1], 1, mid + put(rx, ry, rz), put(-out, .62 * c, up * c + .20), put(c, 0 * c, 0 * c),
             put(-elbow[0] * c, elbow[1] * c, elbow[2] * c))
    return seq, hands


def flag_bearer(takes, *cut, **more):
    """Both hands on a pole that stands kPoleAhead before him (mobilecrowd.hpp), kPoleHeight high."""
    seq = ground(loop(takes, *cut, **more))
    n = len(seq)
    hands = np.zeros((n, 2, 4))
    a = 2 * np.pi * np.arange(n) / n
    row = lambda *v: np.stack([np.broadcast_to(x, n) for x in v], 1).astype(float)  # noqa: E731
    lean = .012 * np.sin(a)
    lead_arm(seq, hands[:, 0], 0, row(.030 + lean, -.33, 1.44), row(-.35, -.85, .25), row(-1., .12, 0), row(.7, .3, -1.))
    lead_arm(seq, hands[:, 1], 1, row(-.030 + lean, -.33, 1.20), row(.35, -.85, .20), row(1., .12, 0), row(-.7, .3, -1.))
    return seq, hands


def jumping(takes, legs, arms, **more):
    """Legs and trunk of a man who jumps on the spot, arms of one who throws them up."""
    seq = loop(takes, *legs, **more)
    n = len(seq)
    other = takes.cut(*arms)
    k = np.abs((np.arange(n) / n * 2 * (len(other) - 1)) % (2 * (len(other) - 1)) - (len(other) - 1))  # there and back
    up = other.at((len(other) - 1) - k)
    for bone in (3, 4, 5, 6):
        seq.q[:, bone] = f.qnorm(f.gaussian(np.tile(f.continuous(up.q[:, bone]), (3, 1)), 3.)[n:2 * n])
    # they are thrown up with the jump
    push = np.gradient(f.gaussian(np.tile(seq.root[:, 2], 3), 3.))[n:2 * n] * RATE
    for bone, s in ((3, -1.), (4, 1.)):
        seq.q[:, bone] = f.qmul(seq.q[:, bone], f.qaxis(np.broadcast_to([0, 1., 0], (n, 3)), s * .10 * np.clip(push, -1.4, 1.4)))
    seq = tuck(seq)
    seq = closed(seq, lambda s: (f.lock_feet(s), f.calm(s, 1.4)))
    return seq, loose_wrists(seq)


# what they do: 0 stand and watch, 1 applaud, 2 arms up, 3 jump for joy, 4 hold a pole
def clips(takes):
    return [
        ('watch', 0, recorded(takes, '77_02', 1.0, 6.6)),
        ('nerves', 0, clapping(takes, ('77_02', 1.0, 6.4), 1, .27, -.08, .0, 11, up=1.5)),
        ('applause', 1, clapping(takes, ('13_27', 7.1, 10.7), 12, .36, -.17, .17, 3)),
        ('chant', 1, clapping(takes, ('14_24', 5.9, 8.6), 5, .40, -.10, .36, 5, up=.85)),
        ('polite', 1, clapping(takes, ('77_02', 1.2, 5.6), 12, .34, -.27, .15, 8, up=.42)),
        ('overhead', 1, clapping(takes, ('13_27', 8.0, 11.0), 5, .13, .46, .40, 9, up=4., elbow=(1., .35, .1))),
        ('sway', 2, recorded(takes, '34_02', 1.32, 2.38, blend=.28, rate=.85)),
        ('up', 2, recorded(takes, '14_26', 10.35, 12.25)),
        ('up2', 2, recorded(takes, '13_26', .62, 2.12)),
        ('come_on', 2, recorded(takes, '14_24', 5.60, 8.55)),
        ('fist', 2, recorded(takes, '14_25', 20.45, 22.95, fist=(-.25, -.16, 1.98))),
        ('hello', 2, recorded(takes, '143_25', .95, 2.95)),
        ('joy', 3, jumping(takes, ('49_03', 1.12, 3.52), ('34_02', 1.3, 2.3))),
        ('joy2', 3, jumping(takes, ('49_03', 7.75, 9.3), ('14_26', 10.35, 12.2))),
        ('pole', 4, flag_bearer(takes, '77_02', 1.4, 6.2)),
    ]


def transforms(seq, hands):
    """For the 15 bones: rotation [n, 15, 4] and translation [n, 15, 3] of the standing mesh."""
    n = len(seq)
    pos, world = seq.fk()
    q, p = np.zeros((n, 15, 4)), np.zeros((n, 15, 3))
    q[:, :13], p[:, :13] = world, pos
    joint = np.concatenate([REST, WRIST])
    for s in (0, 1):
        e = ELBOWS[s]
        q[:, HANDS[s]] = f.qmul(world[:, e], hands[:, s])
        p[:, HANDS[s]] = pos[:, e] + f.qrot(world[:, e], FORE[s])
    q = f.qnorm(q)
    q = np.where(q[..., 3:] < 0, -q, q)
    return q, p - f.qrot(q, joint)


def with_hands(pos, weight):
    """Weights of the 13 bones (order of the engine) -> 15: the hands get their own."""
    out = np.concatenate([weight, np.zeros((len(pos), 2))], 1)
    for s in (0, 1):
        part = f.smooth((.905 - pos[:, 2]) / .055) * (np.sign(pos[:, 0]) == (1 if s == 0 else -1))
        out[:, HANDS[s]] = out[:, ELBOWS[s]] * part
        out[:, ELBOWS[s]] *= 1 - part
    keep = np.argsort(-out, 1)[:, :3]
    small = np.zeros_like(out)
    np.put_along_axis(small, keep, np.take_along_axis(out, keep, 1), 1)
    return small / small.sum(1, keepdims=True)


def skin(pos, weight, q, t):
    """One pose: q [15, 4], t [15, 3]."""
    out = np.zeros_like(pos)
    for b in range(15):
        w = weight[:, b:b + 1]
        if w.any():
            out += w * (f.qrot(np.broadcast_to(q[b], (len(pos), 4)), pos) + t[b])
    return out
