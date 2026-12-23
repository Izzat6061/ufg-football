#!/usr/bin/env python3
"""2027.57.2: hands of living people.

Most of the models came with the hands of a mannequin: flat palms, straight fingers, spread wide. In a
walk or a run it is the first thing that reads as a robot. The fingers are bent the way a hand hangs
when nobody thinks of it: a little at the knuckles, more in the middle joints, the little finger more
than the index; they lie closer together and the thumb comes to them. The palm, the wrist and the
lengths stay.

Each hand is bent in its own frame (along the fingers, across them, out of the back of the hand) along
one smooth curve, so skin and nails keep their shape; the normals turn with it. The keys of the weight
table move with the vertices by the same maths. Idempotent: a hand that is bent already is left alone.
Run last: relaxed_hands.py <assets/media/objects/players/donor> [model ...]
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-23.
"""
import os
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402

LONG = .20                       # metres from the finger tips: the hand and the wrist
KNUCKLE, MIDDLE, LAST = .098, .056, .029  # joints of the middle finger, metres from its tip
INDEX = np.radians([16., 26., 12.])       # bend of the three joints
LITTLE = np.radians([26., 34., 14.])
CLOSE, THUMB = .062, np.radians(16.)      # metres over the four finger tips; the turn of the thumb
HANGS, DONE = .056, .040                  # the tips of a hanging hand off the line of the palm; bent already
NATURAL = ('ronaldo', 'neymar', 'generic_fp', 'squad_amir', 'squad_luka', 'squad_marcus')  # came with bent fingers


def smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def decode(enc):
    """Weights of the left and the right forearm from the packed triples."""
    ids = np.floor(enc * .1).astype(int)
    w = (enc - ids * 10) / 9
    w = np.where(w > .01, w, 0)
    w /= np.maximum(w.sum(1, keepdims=True), 1e-9)
    return [(w * (ids == ufgp.BONES.index(b))).sum(1) for b in ('left_elbow', 'right_elbow')]


class Hand:
    def __init__(self, points, side):
        """`points`: the forearm in the rest pose; side: 1 left, -1 right."""
        low = points[:, 2].min()
        p = points[points[:, 2] < low + LONG].astype(float)
        self.centre = p.mean(0)
        _, axes = np.linalg.eigh((p - self.centre).T @ (p - self.centre))
        along = axes[:, 2] * -np.sign(axes[2, 2])                  # to the tips
        across = axes[:, 1] * -np.sign(axes[1, 1])                 # to the thumb
        back = axes[:, 0] * np.sign(axes[0, 0] * side)             # out of the back of the hand
        self.axes = np.stack([along, across, back], 1)
        q = (p - self.centre) @ self.axes
        self.tip = q[:, 0].max()
        fingers = q[q[:, 0] > self.tip - .033]
        self.near, self.far = np.percentile(fingers[:, 1], [98, 2])  # index, little finger
        self.plane = np.median(q[np.abs(q[:, 0] - (self.tip - .11)) < .012][:, 2])
        # how far the finger tips stand off the line of the wrist and the palm, whatever the frame
        at = lambda a, b: q[(q[:, 0] < self.tip - a) & (q[:, 0] > self.tip - b) & (np.abs(q[:, 1]) < .03)].mean(0)
        tips, palm, wrist = at(0, .012), at(.09, .11), at(.16, .19)
        line = (palm - wrist) / np.linalg.norm(palm - wrist)
        self.bent = np.linalg.norm(np.cross(line, tips - palm))

    def move(self, points, normals=None):
        q = (points.astype(float) - self.centre) @ self.axes
        n = None if normals is None else normals.astype(float) @ self.axes
        width = self.near - self.far
        u = np.clip((self.near - q[:, 1]) / width, -.1, 1.1)       # 0 index .. 1 little finger
        middle = (self.near + self.far) / 2
        arc = .016 * ((q[:, 1] - middle) / (width / 2)) ** 2        # the knuckles stand on an arc
        thumb = smooth((q[:, 1] - self.near - .004) / .010)         # nothing of the thumb bends here
        s = q[:, 0] - (self.tip - KNUCKLE) + np.clip(arc, 0, .02)   # along a finger from its knuckle
        amount = np.clip((HANGS - self.bent) / (HANGS - .004), 0, 1)
        joints = np.array([0., KNUCKLE - MIDDLE, KNUCKLE - LAST])
        bend = amount * (INDEX[None] * (1 - u[:, None]) + LITTLE[None] * u[:, None])
        # the curve of the bone: the angle grows over 12 mm at every joint
        steps = np.linspace(0, 1, 65)[None]
        run = np.maximum(s, -.02)[:, None] + .02
        x = -.02 + run * steps
        angle = sum(bend[:, j:j + 1] * smooth((x - joints[j] + .007) / .014) for j in range(3))
        dx = run / 64
        c, d = np.cos(angle), np.sin(angle)
        forward = ((c[:, 1:] + c[:, :-1]) / 2).sum(1) * dx[:, 0]
        down = ((d[:, 1:] + d[:, :-1]) / 2).sum(1) * dx[:, 0]
        end = angle[:, -1]
        t = q[:, 2] - self.plane
        base = q[:, 0] - (s + .02)
        bentq = np.stack([base + forward + t * np.sin(end), q[:, 1], self.plane - down + t * np.cos(end)], 1)
        use = np.where(s > -.02, 1. - thumb, 0.)[:, None]
        out = q * (1 - use) + bentq * use
        centre = middle
        together = max(1 - CLOSE / width, 0) * smooth((s + .004) / .05) * (1 - thumb)
        out[:, 1] = out[:, 1] + (centre - out[:, 1]) * together
        # the thumb: towards the index and a little into the palm
        root = np.array([self.tip - .150, self.near - .012, self.plane - .010])
        near = smooth((q[:, 1] - self.near - .002) / .022) * smooth((q[:, 0] - root[0]) / .02) * (q[:, 0] < self.tip - .035)
        a = THUMB * near
        r = out - root
        ca, sa = np.cos(a), np.sin(a)
        turned = np.stack([r[:, 0] * ca + r[:, 1] * sa, r[:, 1] * ca - r[:, 0] * sa, r[:, 2] - .35 * np.abs(r[:, 0]) * sa], 1)
        out = np.where((near > 0)[:, None], root + turned, out)
        moved = (self.centre + out @ self.axes.T).astype(np.float32)
        if n is None:
            return moved
        e = end * use[:, 0]
        m = np.stack([n[:, 0] * np.cos(e) + n[:, 2] * np.sin(e), n[:, 1], n[:, 2] * np.cos(e) - n[:, 0] * np.sin(e)], 1)
        m = np.where((near > 0)[:, None], np.stack([m[:, 0] * ca + m[:, 1] * sa, m[:, 1] * ca - m[:, 0] * sa, m[:, 2]], 1), m)
        return moved, (m @ self.axes.T).astype(np.float32)


def relax(path):
    parts = ufgp.read(path)
    used = [(p['pos'][k], p['weights'][k]) for p in parts for k in [np.unique(p['tri'])]]
    pos, weight = np.concatenate([a for a, _ in used]), np.concatenate([b for _, b in used])
    hands = []
    for side, bone in ((1, 'left_elbow'), (-1, 'right_elbow')):
        hands.append(Hand(pos[weight[:, ufgp.BONES.index(bone)] > .9], side))
    if max(h.bent for h in hands) > DONE:
        print(f'{path.stem}: the hands are bent already ({hands[0].bent * 1000:.0f}, {hands[1].bent * 1000:.0f} mm)')
        return
    b = bytearray(path.read_bytes())
    parts_count, weight_count = struct.unpack_from('<II', b, 8)
    table = np.frombuffer(bytes(b[16:16 + weight_count * 24]), '<f4').reshape(-1, 6).copy()
    arm = decode(table[:, 3:].astype(float))
    old = table[:, :3].copy()
    code = {}
    for side, hand in enumerate(hands):
        mine = np.where((arm[side] > .9) & (((old - hand.centre) @ hand.axes)[:, 0] > hand.tip - .16))[0]
        if len(mine):
            table[mine, :3] = hand.move(old[mine])
        for i in mine:
            code[old[i].tobytes()] = side
    b[16:16 + weight_count * 24] = table.astype('<f4').tobytes()
    at, moved = 16 + weight_count * 24, 0
    for _ in range(parts_count):
        length = struct.unpack_from('<I', b, at)[0]
        _, nv, ni = struct.unpack_from('<III', b, at + 4 + length)
        start = at + 16 + length
        v = np.frombuffer(bytes(b[start:start + nv * 32]), '<f4').reshape(-1, 8).copy()
        whose = np.array([code.get(p.tobytes(), -1) for p in v[:, :3]])
        for side, hand in enumerate(hands):
            k = np.where(whose == side)[0]
            if len(k):
                v[k, :3], v[k, 3:6] = hand.move(v[k, :3], v[k, 3:6])
                moved += len(k)
        b[start:start + nv * 32] = v.astype('<f4').tobytes()
        at = start + nv * 32 + ni * 4
    new = path.with_suffix('.new')
    new.write_bytes(bytes(b))
    os.replace(new, path)
    print(f'{path.stem}: {moved} corners of the hands moved, fingers {100 * (hands[0].near - hands[0].far):.1f} cm wide')


if __name__ == '__main__':
    folder = Path(sys.argv[1])
    for name in sys.argv[2:] or sorted(p.stem for p in folder.glob('*.ufgp')):
        if name not in NATURAL:
            relax(folder / (name + '.ufgp'))
