#!/usr/bin/env python3
"""The feints of the match (2027.58): clips of the engine with the ball at the boot.

    python3 tools/mocap/feints.py --cache <dir> [--out <animations dir>] [--sheet <png dir>]

  step1    one stepover, then the ball goes to the other side
  step2    two stepovers, one with each boot, then the ball goes to the side
  drop     the shoulder falls to one side, the ball goes from boot to boot to the other one
  rainbow  the ball is rolled up the calf and flicked by the heel over his own head

Every one is made to his right (the engine mirrors it) and from three speeds of the run. The run is a
recording of a person (CMU Graphics Lab Motion Capture Database, free for all uses); what the boot
does round the ball is led along the ball by the tools of the film (film_scenes.py).

A clip is an ordinary `special` clip: the engine moves the man by its root, collisions and tackles
work as always. Its variables: specialvar1 (which feint: ufg::Feint in feint.hpp), ufg_speed (metres a
second at the start), ufg_release (the frame the ball leaves the boot), ufg_ball (its places before
that, every fourth frame, "x y z" in the frame of the clip).
UFG_MODIFIED_NOTICE: UFG Football 2027 animation tooling, 2026-12-22.
"""
import argparse
import math
from pathlib import Path

import numpy as np

import film_lib as f
import film_scenes as fs
import ufg_mocap as m

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'project/app/src/main/assets/media/animations/special'
R = fs.RADIUS
IDS = dict(step1=41, step2=42, drop=43, rainbow=44)
STEP = 4  # frames between two places of the ball


def side_of(seq, t0, t, side):
    """The boot of `side` at second t."""
    return seq.sole()[int(round((t - t0) * f.RATE)), side]


def straight(gait, v, phase, turn_at, angle, v1, end, shift=None):
    """He runs along -y from (0, 0) at v; at `turn_at` he goes `angle` to his right at v1. `shift`:
    [(second, metres to his left)] on top of it."""
    p = fs.Player(gait, -1.2, end + 1.2)
    n = int(round((p.end - p.begin) * f.RATE)) + 1
    t = p.begin + np.arange(n) / f.RATE
    w = f.smooth((t - turn_at + .10) / .42)
    speed = v + (v1 - v) * w
    yaw = -math.pi / 2 - angle * w
    way = np.stack([np.cos(yaw), np.sin(yaw)], 1) * speed[:, None]
    pos = np.concatenate([[[0., 0.]], np.cumsum((way[1:] + way[:-1]) / 2 / f.RATE, axis=0)])
    if shift:
        pos[:, 0] += fs.soft(shift, t)[:, 0]
    pos -= pos[int(round(-p.begin * f.RATE))]
    p.run(p.begin, p.end, timed=[(t[i], *pos[i]) for i in range(0, n, 10)], phase=(0., phase), v0=v, cadence=1.26 if v < 5 else 1.16)
    return p.build()


def phase_for(gait, v, side, lift):
    """The phase of the run in which the boot of `side` leaves the turf `lift` seconds after 0."""
    best = None
    for k in range(40):
        p = straight(gait, v, k / 40, 9., 0., v, 1.6)
        found = [a for a, b in fs.swings(p, side, -.2, 1.) if b - a > .2]
        if not found:
            continue
        miss = min(abs(a - lift) for a in found)
        if best is None or miss < best[0]:
            best = (miss, k / 40)
    return best[1]


def boot_ahead(p, side, a, b, far=.86):
    """When the boot of `side` swings past the standing leg and meets the ball: between two seconds."""
    i, j = p.index(a), p.index(b)
    ahead = -(p.seq.sole()[i:j + 1, side, 1] - p.seq.root[i:j + 1, 1])
    level = ahead.min() + far * (ahead.max() - ahead.min())
    return p.begin + (i + int(np.argmax(ahead >= level))) / f.RATE, float(level)


def clear_of(ball, seq, begin):
    """How far the surface of the ball is from the nearest boot in every frame, metres."""
    pos, world = seq.fk()
    out = []
    for _, _, a in f.LEGS:
        for o in (f.BALL * .3, f.BALL, f.TOE):
            out.append(np.linalg.norm(pos[:len(ball), a] + f.qrot(world[:len(ball), a], o) - ball, axis=1) - R - .035)
    return np.min(out, 0)


def finished(p, ball, push, foot, end):
    """The common end: boots on the turf, the push meets a boot, the eyes on the ball."""
    seq = p.seq
    f.drop_to_turf(seq)
    far = f.lock_feet(seq)
    n = len(seq)
    track = np.zeros((n, 3))
    t = p.begin + np.arange(n) / f.RATE
    for c in range(3):
        track[:, c] = np.interp(t, ball[0], ball[1][:, c])
    f.look(seq, f.gaussian(track, 6.), np.full(n, .75))
    f.arms_clear(seq)
    gap = f.reach_ball(seq, foot, p.index(push), track[p.index(push)])
    return far, gap, track


def stepovers(gait, v, count):
    """`count` stepovers (the last one with the left boot), then the right boot takes it to his right."""
    first = 1 if count == 2 else 0
    phase = phase_for(gait, v, first, .06)
    p = straight(gait, v, phase, 9., 0., v, 1.8)
    marks = sorted([(a, b, s) for s in (0, 1) for a, b in fs.swings(p, s, -.05, 1.6) if b - a > .2])
    marks = [k for k in marks if k[0] > -.03]
    while marks[0][2] != first:
        marks.pop(0)
    marks = marks[:count + 1]
    push, reach = boot_ahead(p, 1, *marks[count][:2])
    v1 = min(v * 1.12 + .3, 7.4)
    angle = math.radians(50)
    p = straight(gait, v, phase, push, angle, v1, push + .7)
    end = push + .34
    t = p.begin + np.arange(len(p.seq)) / f.RATE
    pelvis = np.stack([np.interp(t, t, f.gaussian(p.seq.root[:, :2], 14.)[:, c]) for c in (0, 1)], 1)
    # the ball rolls in front of him: far enough for the boot that stands, near enough to go round it
    lead = fs.soft([(0., .60), (marks[0][1], .56), (push - .16, reach + .16), (push, reach + .10)], t)[:, 0]
    ball = np.stack([np.zeros(len(t)), pelvis[:, 1] - lead, np.full(len(t), R)], 1)
    i = p.index(push)
    side = np.array([-math.sin(angle), -math.cos(angle)])
    ball[:, 0] = -.05 * f.smooth((t - push + .25) / .25)
    ball[i:, :2] = ball[i, :2] + side * ((t[i:] - push) * v1 * 1.22)[:, None]
    where = lambda x: ball[p.index(x)]
    for a, b, s in marks[:count]:
        fs.stepover(p, s, (a, b), where)
    # he pushes off with the left boot and falls into the new way
    fs.sway(p, [(push - .12, 0, 0, 0, 0), (push + .04, -.07, .05, -.16, -.13), (push + .30, 0, 0, 0, 0)])
    far, gap, _ = finished(p, (t, ball), push, 1, end)
    return p, ball, push, end, far, gap


def drop(gait, v):
    """The shoulder and the boot go to his left, the ball from the right boot to the left one and with
    the outside of the right boot away to the right."""
    phase = phase_for(gait, v, 0, .02)
    p = straight(gait, v, phase, 9., 0., v, 1.8)
    marks = sorted([(a, b, s) for s in (0, 1) for a, b in fs.swings(p, s, -.05, 1.4) if b - a > .2])
    marks = [k for k in marks if k[0] > -.03]
    while marks[0][2] != 0:
        marks.pop(0)
    (a, b, _), (c, d, _) = marks[:2]
    push, reach = boot_ahead(p, 1, c, d)
    v1 = min(v * 1.15 + .5, 7.4)
    angle = math.radians(58)
    p = straight(gait, v, phase, push, angle, v1, push + .7, [(a, 0.), (b, .16), (push, .12), (push + .3, 0.)])
    end = push + .34
    t = p.begin + np.arange(len(p.seq)) / f.RATE
    pelvis = f.gaussian(p.seq.root[:, :2], 14.)
    lead = fs.soft([(0., .56), (b, .50), (push, reach + .10)], t)[:, 0]
    ball = np.stack([np.zeros(len(t)), pelvis[:, 1] - lead, np.full(len(t), R)], 1)
    ball[:, 0] = fs.soft([(a, 0.), (b - .04, .05), (push - .05, .0), (push, -.03)], t)[:, 0]
    i = p.index(push)
    side = np.array([-math.sin(angle), -math.cos(angle)])
    ball[i:, :2] = ball[i, :2] + side * ((t[i:] - push) * v1 * 1.22)[:, None]
    where = lambda x: ball[p.index(x)]
    # the left boot goes wide past the ball, as if to take it that way
    h = b - a
    fs.footwork(p, 0, [(a, 0), (a + .5 * h, -.02, .22, .15), (b, .04, .44, .092), (b + .16, .04, .44, .092), (b + .40, 0)], where)
    fs.sway(p, [(a - .02, 0, 0, 0, 0), (a + .55 * h, .05, .04, .22, .10), (b + .04, .16, .11, .36, .22),
                (b + .16, .06, .08, .06, .04), (push + .05, -.09, .06, -.24, -.17), (push + .30, 0, 0, 0, 0)])
    far, gap, _ = finished(p, (t, ball), push, 1, end)
    return p, ball, push, end, far, gap


def rainbow(gait, v, quick=1.28, lead=.16, far=.6):
    """film_scenes.rainbow, a quarter quicker (or half: from a run), out of the run and into it."""
    base = 2.3
    (start, hop), held = fs.rainbow(0., (0., 0.), (0., -1.), base)
    n = int((len(hop) - 1) / quick)
    hop = hop.at(np.arange(n + 1) * quick)
    start /= quick
    # lead: seconds of the run before the hop; far: how much of a run he has behind him
    push = lead - start - .16
    hop_at = push + start
    p = fs.Player(gait, -1.2, push + 1.6)
    y = hop.root[:, 1]
    first, last = y[0], y[-1]
    p.run(p.begin, hop_at + .10, [(0., first + v * (hop_at + far)), ], v0=v, cadence=1.1)
    p.clip((hop_at, hop), .12)
    p.run(push + .17, p.end, [(0., last - 5.6 * .55)], v1=5.4, cadence=1.1)  # off the other boot, which has landed
    p.build()
    p.seq.root[:, :2] -= p.seq.root[p.index(0.), :2] * np.array([1., 1.])
    off = (p.seq.root[p.index(push), :2] - hop.root[int(round((push - hop_at) * f.RATE)), :2])
    t = p.begin + np.arange(len(p.seq)) / f.RATE
    pelvis = f.gaussian(p.seq.root[:, :2], 10.)
    places = np.array([(push + a / quick, x + off[0], yy + off[1], z) for a, x, yy, z in held])
    grab = places[0, 0]
    ball = np.zeros((len(t), 3))
    ball[:, 2] = R
    ball[:, :2] = pelvis + np.array([0., -.52])
    # it stops between his boots: he runs over it
    i, j = p.index(0.), p.index(grab)
    a, b = ball[i, 1], places[0, 2]
    u = np.linspace(0, 1, j - i + 1)
    ball[i:j + 1, 1] = a + (b - a) * (u + .45 * u * (1 - u))
    ball[i:j + 1, 0] = ball[i, 0] + (places[0, 1] - ball[i, 0]) * u
    k = p.index(push)
    curve = f.spline(places[:, 0], places[:, 1:])
    ball[j:k + 1] = curve(np.clip(t[j:k + 1], grab, push))
    ball[k:] = ball[k]
    # and flies: up over his head, down four or five metres in front of the place
    s = t[k:] - push
    ball[k:, 1] -= 5.6 * s
    ball[k:, 2] = np.maximum(R, ball[k, 2] + 5.7 * s - 4.905 * s * s)
    seq = p.seq
    f.drop_to_turf(seq)
    far = f.lock_feet(seq)
    eyes = f.gaussian(ball, 8.)
    f.look(seq, eyes, np.full(len(seq), .7))
    f.arms_clear(seq)
    return p, ball, push, push + .42, far, 0.


def clip_of(p, end):
    """The piece from second 0 to `end` as a clip of the engine, from its own zero."""
    a, b = p.index(0.), p.index(end)
    whole = p.seq.copy()  # at full speed a boot led to its place may snap: no joint does that
    whole.q = f.qnorm(f.gaussian(f.continuous(whole.q), 3.))
    seq = whole[a:b + 1].copy()
    zero = np.array([seq.root[0, 0], seq.root[0, 1], 0.])
    seq.root -= zero
    local = [[m.quat_to_matrix(q) for q in frame] for frame in seq.q]
    return m.Clip(seq.root, local, 2), seq, zero, a


def sheet(path, seq, ball, release):
    """From his left side and from above, every eighth frame."""
    from PIL import Image, ImageDraw
    pos, world = seq.fk()
    toes = np.stack([pos[:, a] + f.qrot(world[:, a], f.TOE) for _, _, a in f.LEGS], 1)
    frames = list(range(0, len(seq), 6))
    w, h, k = 170, 420, 95
    im = Image.new('RGB', (w * min(10, len(frames)), h * ((len(frames) + 9) // 10)), 'white')
    d = ImageDraw.Draw(im)
    for n, i in enumerate(frames):
        ox, oy = (n % 10) * w, (n // 10) * h
        for view in (0, 1):
            def at(v):
                along = -(v[1] - seq.root[i, 1])
                return (ox + 60 + along * k, oy + 200 - v[2] * k) if view == 0 else (ox + 60 + along * k, oy + 320 - v[0] * k)
            for b, parent in enumerate(f.PARENT):
                if parent >= 0 and not (view and b in (3, 4, 5, 6)):
                    colour = (200, 40, 40) if b in (3, 5, 7, 9, 11) else (30, 60, 200) if b in (4, 6, 8, 10, 12) else (40, 40, 40)
                    d.line([at(pos[i, parent]), at(pos[i, b])], fill=colour, width=3)
            for s, (_, _, a) in enumerate(f.LEGS):
                d.line([at(pos[i, a]), at(toes[i, s])], fill=(200, 40, 40) if s == 0 else (30, 60, 200), width=5)
            head = at(pos[i, 2])
            d.ellipse([head[0] - 9, head[1] - 9, head[0] + 9, head[1] + 9], outline=(40, 40, 40))
            c = at(ball[i])
            r = R * k
            d.ellipse([c[0] - r, c[1] - r, c[0] + r, c[1] + r], outline=(0, 140, 0) if i <= release else (240, 140, 0), width=2)
        d.line([ox, oy + 201, ox + w, oy + 201], fill=(170, 200, 170))
        d.text((ox + 4, oy + 4), '%d' % i, fill=(0, 0, 0))
    im.save(path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sources', default=str(ROOT / 'project/mocap_sources/cmu'))
    parser.add_argument('--cache', required=True)
    parser.add_argument('--out', default=str(OUT))
    parser.add_argument('--sheet')
    parser.add_argument('--only')
    o = parser.parse_args()
    gait = fs.make_gait(f.Takes(o.sources, o.cache))
    paces = (('slow', 2.4), ('jog', 4.0), ('run', 6.0))
    plan = [('step%d' % k, pace, lambda k=k, v=v: stepovers(gait, v, k)) for k in (1, 2) for pace, v in paces]
    plan += [('drop', pace, lambda v=v: drop(gait, v)) for pace, v in paces]
    plan += [('rainbow', 'jog', lambda: rainbow(gait, 3.8)), ('rainbow', 'run', lambda: rainbow(gait, 6.0, 1.5, .34, 1.08))]
    for name, pace, make in plan:
        if o.only and o.only not in name + '_' + pace:
            continue
        p, ball, push, end, far, gap = make()
        clip, seq, zero, a = clip_of(p, end)
        release = p.index(push) - a
        track = ball[a:a + len(seq)] - zero
        track[:, 2] = np.maximum(track[:, 2], .11)  # (the radius of the ball)
        near = clear_of(track[:release + 1], seq[:release + 1], 0.)
        speed = np.linalg.norm(seq.root[6, :2] - seq.root[0, :2]) / .06
        out = np.linalg.norm(seq.root[-1, :2] - seq.root[-7, :2]) / .06
        away = math.degrees(math.atan2(seq.root[-1, 0] - seq.root[-7, 0], -(seq.root[-1, 1] - seq.root[-7, 1])))
        bones = np.abs(np.diff(f.continuous(seq.q), axis=0)).max()
        print('%-8s %-4s %3d frames, ball away at %3d, %.1f > %.1f m/s, %+.0f deg, steps %.0f mm, gap %.0f mm, '
              'nearest boot %.0f mm at %d, bone %.3f' % (name, pace, len(seq), release, speed, out, away, far * 1000, gap * 1000,
                                                near.min() * 1000, int(near.argmin()), bones))
        clip.variables = dict(type='special', specialvar1=IDS[name], ufg_speed='%.2f' % speed, ufg_release=release,
                              ufg_ball=' '.join('%.3f %.3f %.3f' % tuple(track[min(i, release)])
                                                for i in range(0, release + STEP, STEP)), ufg_mocap=1)
        clip.write(Path(o.out) / ('ufg_feint_%s_%s.anim' % (name, pace)))
        if o.sheet:
            sheet(Path(o.sheet) / ('%s_%s.png' % (name, pace)), seq, track, release)


if __name__ == '__main__':
    main()
