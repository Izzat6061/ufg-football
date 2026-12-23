"""2027.57.2: walks of living people, step after step as they were recorded.

The walk-out used to loop one gait cycle of a take: every step was the same to the millimetre, and the
fitting of the feet bent the knees and dropped the body on every other step. A robot. Here a man walks
through one take after another of the same actor (CMU subjects 35, 7, 16, 91: some twenty different
steps each), the body keeps the height and the knees it had in the recording, and only the foot that
stands is held to its place on the turf.
"""
import math

import numpy as np

import film_lib as f

V = 1.25  # metres a second: a calm team on its way to the anthem


def along(seq):
    """The take walks straight along +y: the slow turns of its course are taken out of it. Returns
    (Seq, the frames of the longest straight stretch)."""
    way = np.gradient(f.gaussian(seq.root[:, :2], 40.), axis=0) * f.RATE
    speed = np.linalg.norm(way, axis=1)
    course = f.gaussian(np.unwrap(np.arctan2(way[:, 1], way[:, 0])), 25.)
    rate = np.abs(f.gaussian(np.gradient(course) * f.RATE, 20.))
    fine = (rate < .30) & (speed > .72 * np.percentile(speed, 80))
    runs, i = [], 0
    while i < len(fine):
        j = i
        while j < len(fine) and fine[j] == fine[i]:
            j += 1
        if fine[i]:
            runs.append((i, j - 1))
        i = j
    turn = math.pi / 2 - course
    out = seq.copy()
    c, s = np.cos(turn), np.sin(turn)
    v = np.diff(seq.root[:, :2], axis=0, prepend=seq.root[:1, :2])
    out.root[:, :2] = np.cumsum(np.stack([c * v[:, 0] - s * v[:, 1], s * v[:, 0] + c * v[:, 1]], 1), axis=0)
    out.q[:, 0] = f.qmul(f.qaxis(f.UP, turn), seq.q[:, 0])
    return out, runs


def pace(seq, v):
    """The same steps at `v` m/s: half of the difference is made by the time, half by their length. The
    legs reach a little further or shorter from the hips, so the standing foot stays where it stands."""
    own = (seq.root[-1, 1] - seq.root[0, 1]) / (len(seq) - 1) * f.RATE
    rate = (v / own) ** .55
    n = int((len(seq) - 1) / rate)
    out = seq.at(np.arange(n + 1) * rate)
    k = v / own / rate
    pos, world = out.fk()
    ankles = [pos[:, leg[2]] - out.root for leg in f.LEGS]
    out.root[:, 1] = out.root[0, 1] + (out.root[:, 1] - out.root[0, 1]) * k
    for side, a in enumerate(ankles):
        f.solve_leg(out, side, out.root + a * np.array([1., k, 1.]), np.ones(len(out)))
    return out


def chain(pieces, over=26):
    """One walk out of many: each goes over into the next where the bodies are placed and move alike."""
    out = pieces[0]
    for nxt in pieces[1:]:
        n = len(out)
        cost, i, j = f.join(out, max(0, n - 175), n - over - 3, nxt, 2, min(130, len(nxt) // 2), over)
        a, b = out[i:i + over + 1].copy(), nxt[j:j + over + 1].copy()
        w = f.smooth(np.arange(over + 1) / over)
        shift = a.root[over // 2] - b.root[over // 2]
        shift[2] = 0
        moved = nxt[j:].copy()
        moved.root += shift
        # the speeds are blended, not the places: nobody slides back while one take becomes the other
        va, vb = np.diff(a.root, axis=0), np.diff(b.root, axis=0)
        ww = (w[1:] + w[:-1])[:, None] / 2
        root = np.concatenate([a.root[:1], a.root[:1] + np.cumsum(va * (1 - ww) + vb * ww, axis=0)])
        moved.root[:, :2] += root[-1, :2] - moved.root[over, :2]
        root[:, 2] = a.root[:, 2] * (1 - w) + b.root[:, 2] * w
        mid = f.Seq(root, f.qlerp(a.q, b.q, w), np.where(w[:, None] < .5, a.contact, b.contact))
        tail = moved[over + 1:]
        out = f.Seq(np.concatenate([out.root[:i], mid.root, tail.root]),
                    f.continuous(np.concatenate([out.q[:i], mid.q, tail.q])),
                    np.concatenate([out.contact[:i], mid.contact, tail.contact]))
        out.cost = cost
    return out


def plant(seq, ease=10):
    """The standing foot keeps its place and does not turn on the grass; body and knees stay as they
    were recorded. Returns the longest and the mean correction (m)."""
    pos, world = seq.fk()
    n = len(seq)
    k = np.arange(n)
    longest, all_ = 0., []
    goals = []
    for side in range(2):
        ankle = f.LEGS[side][2]
        ball = pos[:, ankle] + f.qrot(world[:, ankle], f.BALL)
        stand = seq.contact[:, side] > .5
        knots, values = [], []
        i = 0
        while i < n:
            if not stand[i]:
                i += 1
                continue
            j = i
            while j + 1 < n and stand[j + 1]:
                j += 1
            if j - i >= 8 or i == 0 or j == n - 1:
                q = (j - i) // 5
                anchor = np.median(ball[i + q:j + 1 - q, :2], axis=0)
                for m in range(i, j + 1):
                    knots.append(m)
                    values.append([*(anchor - ball[m, :2]), np.clip(f.SOLE - ball[m, 2], -.03, .03) * min(1, (j - i) / 20)])
                middle = np.linalg.norm(anchor - ball[i + q:j + 1 - q, :2], axis=1)
                all_.append(middle.mean())
                longest = max(longest, middle.max())
            i = j + 1
        values = np.array(values)
        move = np.stack([np.interp(k, knots, values[:, c]) for c in range(3)], 1)
        # in the air the correction goes over from one place to the next as smoothly as the foot flies
        for a, b in zip(knots, knots[1:]):
            if b - a > 1:
                w = f.smooth((k[a:b + 1] - a) / (b - a))[:, None]
                move[a:b + 1] = move[a] * (1 - w) + move[b] * w
        goal = pos[:, ankle] + f.gaussian(move, 1.6)
        toe = np.minimum(ball[:, 2], pos[:, ankle, 2] + f.qrot(world[:, ankle], f.TOE)[:, 2]) + goal[:, 2] - pos[:, ankle, 2]
        goal[:, 2] += f.gaussian(np.maximum(0, .022 - toe), 1.5)
        goals.append(goal)
    for side in range(2):
        f.solve_leg(seq, side, goals[side], np.ones(n), pos, world)
    return longest, float(np.mean(all_))


def rail(seq, v):
    """He keeps his place in the column: what he drifts over the seconds is taken out, the sway and
    the push of every step stay."""
    t = np.arange(len(seq)) / f.RATE
    seq.root[:, :2] -= seq.root[0, :2]
    side = f.steady(seq.root[:, :1], 90.)[:, 0]
    ahead = f.steady(seq.root[:, 1:2], 90.)[:, 0] - v * t
    seq.root[:, 0] -= side
    seq.root[:, 1] -= ahead * .85
    return seq


def walk(takes, plan, seconds, v=V, start=0.):
    """`plan`: names of takes, or (name, stretch): one straight stretch of a long one."""
    seq, k = None, 0
    while seq is None or len(seq) < (seconds + start) * f.RATE + 60:
        item = plan[k % len(plan)]
        name, which = item if isinstance(item, tuple) else (item, None)
        take, runs = along(takes(name))
        a, b = max(runs, key=lambda r: r[1] - r[0]) if which is None else [r for r in runs if r[1] - r[0] > 250][which]
        piece = pace(take[a:b + 1], v)
        seq = piece if seq is None else chain([seq, piece])
        k += 1
    a = int(start * f.RATE)
    seq = rail(seq[a:a + int(seconds * f.RATE) + 1].copy(), v)
    return seq
