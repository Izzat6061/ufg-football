#!/usr/bin/env python3
"""2027.54: flat boots and human arm length for the match bodies (.ufgp).

Boots. The importer turns the bone ankle -> toe to the engine's horizontal foot axis, but in the
sources that bone slopes down to the toes, so every imported boot came out pitched up by 15-25
degrees: in close shots the players stood on their heels with the studs showing. The engine's own
foot is flat at rest. The sole (lower edge of the boot in the side view, heel studs to ball studs)
is turned level about the ankle pivot and put at the sole height of fit_soles.py.

Arms. The three squad bodies (squad_luka, squad_amir, squad_marcus: worn by everyone without an own
body) have a forearm with hand 11 % longer than a man of their height (fingertips at .32 of the
height; people have them at about .37) and hanging hands reached the knees. Forearm and hand are
shortened along the arm, the upper arm a little; the elbow pivot of the rig moves with them.

Mesh vertices and the weight table are keyed by position, so both get the same new float32 values.
Idempotent. Usage: fit_limbs.py <assets/media/objects/players/donor> [model ...]
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
"""
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402

SOLE = -.017                                    # fit_soles.TARGET
ANKLE = {'left': (.087, -.04, .10), 'right': (-.087, -.04, .10)}  # native pivots (leg palette)
SQUAD = ('squad_luka', 'squad_amir', 'squad_marcus')
FINGERTIP = .360                                # of the height, arm hanging (people: about .37)
B = {name: i for i, name in enumerate(ufgp.BONES)}


class Model:
    def __init__(self, path):
        self.path = Path(path)
        self.b = bytearray(self.path.read_bytes())
        parts, count = struct.unpack_from('<II', self.b, 8)
        self.table = np.frombuffer(bytes(self.b[16:16 + count * 24]), '<f4').reshape(-1, 6).copy()
        self.key = self.table[:, :3].copy()     # positions before the change
        enc = self.table[:, 3:].astype(float)
        ids = np.floor(enc * .1).astype(int)
        w = (enc - ids * 10) / 9
        w = np.where(w > .01, w, 0)
        w /= np.maximum(w.sum(1, keepdims=True), 1e-12)
        self.w = np.zeros((len(enc), 13))
        for k in range(3):
            np.add.at(self.w, (np.arange(len(enc)), ids[:, k]), w[:, k])
        self.p = self.table[:, :3].astype(float)
        self.rot = np.zeros(len(enc))           # pitch (about x) given to every vertex: normals
        at = 16 + count * 24
        self.meshes = []
        drawn = set()
        for _ in range(parts):
            at += 4 + struct.unpack_from('<I', self.b, at)[0]
            _, nv, ni = struct.unpack_from('<III', self.b, at)
            at += 12
            self.meshes.append((at, nv))
            # The squad bodies carry the bare foot of their source too: no triangle uses it.
            used = np.unique(np.frombuffer(self.b, '<u4', ni, at + nv * 32))
            v = np.frombuffer(self.b, '<f4', nv * 8, at).reshape(-1, 8)[used, :3]
            drawn.update(q.tobytes() for q in v)
            at += nv * 32 + ni * 4
        self.drawn = np.array([k.tobytes() in drawn for k in self.key])
        self.pivots = np.frombuffer(bytes(self.b[-156:]), '<f4').reshape(13, 3).copy()

    def height(self):
        return self.p[:, 2].max() - SOLE

    def save(self):
        new = self.p.astype('<f4')
        lookup = {k.tobytes(): i for i, k in enumerate(self.key)}
        for at, nv in self.meshes:
            v = np.frombuffer(bytes(self.b[at:at + nv * 32]), '<f4').reshape(-1, 8).copy()
            rows = np.array([lookup.get(q.tobytes(), -1) for q in v[:, :3]])
            assert (rows >= 0).all(), f'{self.path.name}: a vertex without weights'
            v[:, :3] = new[rows]
            c, s = np.cos(self.rot[rows]), np.sin(self.rot[rows])
            y, z = v[:, 4].copy(), v[:, 5].copy()
            v[:, 4], v[:, 5] = y * c - z * s, y * s + z * c
            self.b[at:at + nv * 32] = v.astype('<f4').tobytes()
        self.table[:, :3] = new
        self.b[16:16 + len(self.table) * 24] = self.table.astype('<f4').tobytes()
        self.b[-156:] = self.pivots.astype('<f4').tobytes()
        self.path.write_bytes(bytes(self.b))


def sole_line(q):
    """Lower edge (y, z) the boot rests on: the edge of the lower hull that spans the ankle."""
    pts = sorted(set(map(tuple, np.round(q[:, 1:], 5))))
    hull = []
    for x in pts:
        while len(hull) > 1 and (hull[-1][0] - hull[-2][0]) * (x[1] - hull[-2][1]) - (
                hull[-1][1] - hull[-2][1]) * (x[0] - hull[-2][0]) <= 0:
            hull.pop()
        hull.append(x)
    best = max(zip(hull, hull[1:]), key=lambda e: e[1][0] - e[0][0])  # the longest contact edge
    return np.array(best[0]), np.array(best[1])


def flatten_boots(m, report):
    for side in ('left', 'right'):
        w = m.w[:, B[side + '_ankle']]
        boot = (w > .5) & m.drawn
        toe, heel = sole_line(m.p[boot])
        angle = float(np.arctan2(toe[1] - heel[1], heel[0] - toe[0]))  # > 0: toes up
        c = np.array(ANKLE[side])
        turn = angle if abs(angle) > .02 else 0.
        # p' = pivot + R (p - pivot); about +x: y towards z. Toes (-y) go down for a turn > 0.
        a = turn * w
        r = m.p - c
        y = r[:, 1] * np.cos(a) - r[:, 2] * np.sin(a)
        z = r[:, 1] * np.sin(a) + r[:, 2] * np.cos(a)
        m.p[:, 1], m.p[:, 2] = c[1] + y, c[2] + z
        m.rot += a
        # The lowest studs at the turf height; the few millimetres are spread over the boot.
        lift = SOLE - np.percentile(m.p[boot][:, 2], 2)
        if abs(lift) > .0015:
            m.p[:, 2] += lift * w
        report.append(f'{side} boot {np.degrees(angle):+.1f} deg, sole {lift * 100:+.1f} cm')


def shorten_arms(m, report):
    for side in ('left', 'right'):
        s, e = m.pivots[B[side + '_shoulder']].astype(float), m.pivots[B[side + '_elbow']].astype(float)
        ws, we = m.w[:, B[side + '_shoulder']], m.w[:, B[side + '_elbow']]
        hand = m.p[we > .5]
        tip = hand[np.linalg.norm(hand - e, axis=1).argmax()]
        height = m.height()
        excess = FINGERTIP * height - (tip[2] - SOLE)
        if excess < .006:
            report.append(f'{side} arm fine ({(tip[2] - SOLE) / height:.3f} H)')
            continue
        upper, lower = np.linalg.norm(e - s), np.linalg.norm(tip - e)
        # Most of the excess is in the forearm and hand.
        ku, kl = 1 - .22 * excess / upper, 1 - .78 * excess / lower
        au, al = (e - s) / upper, (tip - e) / lower
        e2 = s + au * upper * ku

        def squeeze(p, origin, target, axis, k, girth):
            r = p - origin
            along = (r @ axis)[:, None] * axis
            return target + along * k + (r - along) * girth
        new_upper = squeeze(m.p, s, s, au, ku, 1.)
        new_lower = squeeze(m.p, e, e2, al, kl, .97)
        m.p = m.p + ws[:, None] * (new_upper - m.p) + we[:, None] * (new_lower - m.p)
        m.pivots[B[side + '_elbow']] = e2
        report.append(f'{side} arm {excess * 100:.1f} cm shorter')


def main():
    root = Path(sys.argv[1])
    names = sys.argv[2:] or sorted(f.stem for f in root.glob('*.ufgp'))
    for name in names:
        m = Model(root / f'{name}.ufgp')
        report = []
        flatten_boots(m, report)
        if name in SQUAD:
            shorten_arms(m, report)
        m.save()
        print(f'{name}: ' + '; '.join(report))


if __name__ == '__main__':
    main()
