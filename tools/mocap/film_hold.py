"""People who hold each other (2027.57.3): no arm goes through a body.

The hands of an embrace used to be led to points of the other man's chest and back; the bones got
there, but a forearm has flesh and the other man a shirt, and an arm went in at one side and came out
at the other. Here a body is what the player's model is: the distance to its surface is read from a
grid made of its own vertices, the arms are the vertices of their own model, and where one is inside
another man - or inside his own shirt - the shoulder and the elbow give way until it lies on the cloth.
Only numpy.
UFG_MODIFIED_NOTICE: UFG Football 2027 animation tooling, 2026-12-23.
"""
import functools
import math
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'models'))
import film_lib as f
import ufgp

MODELS = Path(__file__).resolve().parents[2] / 'project/app/src/main/assets/media/objects/players/donor'
CHEST, HEAD = 1, 2
CELL = .02
LOW = np.array([-.36, -.36, .60])
SIZE = (37, 37, 70)
THIGH = (.60, .84)  # the part of the shorts that goes with the legs
REST = f.Seq(np.zeros((1, 3)), np.tile([0, 0, 0, 1.], (1, f.BONES, 1))).fk()[0][0]
BONE = [f.m.NAMES.index(n) for n in ufgp.BONES]


def thin(points, normals, cell):
    """One vertex for each little cube: the shape without the crowding."""
    _, keep = np.unique(np.round(points / cell).astype(int), axis=0, return_index=True)
    return points[keep], normals[keep]


class Body:
    """The shape of a player's model: a field of distances for the trunk with the head, and the
    vertices of the arms."""

    def __init__(self, model, girth, bind):
        parts = [p for p in ufgp.read(MODELS / (model + '.ufgp')) if 'numbers' not in p['texture']]
        pos = np.concatenate([p['pos'] for p in parts]).astype(float)
        nor = np.concatenate([p['normal'] for p in parts]).astype(float)
        kit = np.concatenate([np.full(len(p['pos']), bool(p['club'])) for p in parts])
        weight = np.zeros((len(pos), f.BONES))
        weight[:, BONE] = np.concatenate([p['weights'] for p in parts])
        self.bind = bind
        # what a man weighs widens him (HumanoidBase::PrepareFullbodyModel, `girth`)
        k = 1 + (girth - 1) * (1 - np.minimum(1, weight[:, [HEAD, 11, 12]].sum(1)))
        about = weight @ REST
        pos[:, 0] = about[:, 0] + (pos[:, 0] - about[:, 0]) * k
        pos[:, 1] = about[:, 1] + (pos[:, 1] - about[:, 1]) * (1 + (k - 1) * .35)
        arms = weight[:, [3, 4, 5, 6]].sum(1)
        trunk = (arms < .5) & (pos[:, 2] > .62)
        cloth, cloth_n = thin(pos[trunk & kit], nor[trunk & kit], .012)
        skin, skin_n = thin(pos[trunk & ~kit], nor[trunk & ~kit], .012)
        # the skin that lies under the shirt is not the surface of anybody
        near = self.nearest(skin, cloth)
        d = skin - cloth[near]
        hidden = (np.linalg.norm(d, axis=1) < .06) & ((d * cloth_n[near]).sum(1) < .002) & (skin[:, 2] < 1.60)
        self.skin = np.concatenate([cloth, skin[~hidden]])
        # A slice of the trunk is a star round its middle: how far it reaches to every side, also where
        # the sleeves have been cut away.
        turns, slices = 48, SIZE[2]
        reach, middle = np.full((slices, turns), np.nan), np.zeros(slices)
        z = LOW[2] + CELL * np.arange(slices)
        for i in range(slices):
            p = self.skin[np.abs(self.skin[:, 2] - z[i]) < CELL * .8]
            if len(p) < 8:
                continue
            middle[i] = (np.percentile(p[:, 1], 2) + np.percentile(p[:, 1], 98)) / 2
            angle = np.arctan2(p[:, 1] - middle[i], p[:, 0])
            far = np.hypot(p[:, 0], p[:, 1] - middle[i])
            k = np.round(angle / (2 * math.pi) * turns).astype(int) % turns
            top = np.full(turns, np.nan)
            for j in range(turns):
                if (k == j).any():
                    top[j] = np.percentile(far[k == j], 80)
            have = np.flatnonzero(~np.isnan(top))
            reach[i] = np.interp(np.arange(turns), have, top[have], period=turns)
        have = ~np.isnan(reach[:, 0])
        reach[~have] = 0
        # what lies deeper than the shirt is not a surface
        i = np.clip(np.round((self.skin[:, 2] - LOW[2]) / CELL).astype(int), 0, slices - 1)
        y = self.skin[:, 1] - middle[i]
        k = np.round(np.arctan2(y, self.skin[:, 0]) / (2 * math.pi) * turns).astype(int) % turns
        self.skin = self.skin[(np.hypot(self.skin[:, 0], y) > reach[i, k] - .022) | (self.skin[:, 2] > 1.52)]
        # the closed surface: the skin and what fills its holes
        angle = np.arange(turns) * 2 * math.pi / turns
        fill = np.stack([reach * np.cos(angle), middle[:, None] + reach * np.sin(angle), np.broadcast_to(z[:, None], reach.shape)], 2)[have].reshape(-1, 3)
        gap = np.linalg.norm(fill - self.skin[self.nearest(fill, self.skin)], axis=1)
        self.skin = np.concatenate([self.skin, fill[gap > .02]])
        axes = [LOW[k] + CELL * np.arange(SIZE[k]) for k in range(3)]
        grid = np.stack(np.meshgrid(*axes, indexing='ij'), -1)
        far = np.linalg.norm(grid.reshape(-1, 3) - self.skin[self.nearest(grid.reshape(-1, 3), self.skin)], axis=1).reshape(SIZE)
        layer = np.broadcast_to(np.arange(slices), SIZE)
        y = grid[..., 1] - middle[layer]
        k = np.mod(np.arctan2(y, grid[..., 0]) / (2 * math.pi) * turns, turns)
        low = k.astype(int) % turns
        limit = reach[layer, low] * (1 - k % 1) + reach[layer, (low + 1) % turns] * (k % 1)
        self.field = np.where(np.hypot(grid[..., 0], y) < limit, -far, far)
        self.slope = np.stack(np.gradient(self.field, CELL), -1)
        # A thigh goes its own way under the hips: slices of it, (middle, half widths) by the height.
        self.thigh = []
        for bone in (7, 8):
            p = pos[(weight[:, bone] > .6) & kit]
            rows = []
            for level in np.arange(THIGH[0] + .02, THIGH[1], .04):
                q = p[np.abs(p[:, 2] - level) < .025]
                rows.append(np.concatenate([(q.min(0) + q.max(0))[:2] / 2, np.ptp(q, 0)[:2] / 2]) if len(q) > 5 else rows[-1])
            self.thigh.append(np.array(rows))
        self.arm = []
        for side in (0, 1):
            upper, lower = f.ARMS[side]
            both = []
            for bone, cell in ((upper, .035), (lower, .022)):
                mine = weight[:, bone] > .6
                p, _ = thin(pos[mine], nor[mine], cell)
                both.append(p - bind[bone])
            self.arm.append(both)

    @staticmethod
    def nearest(a, b, k=1):
        a, b = a.astype(np.float32), b.astype(np.float32)
        square, out = (b * b).sum(1), []
        for i in range(0, len(a), 8000):
            d = square - 2 * (a[i:i + 8000] @ b.T)
            out.append(d.argmin(1) if k == 1 else np.argpartition(d, k, axis=1)[:, :k])
        return np.concatenate(out)

    def distance(self, pos, world, points, tall=1.):
        """points [n, m, 3] of the scene against this body with the joints pos, world [n, 13, ..]:
        the distance to its surface (inside: negative) and the way out [n, m, 3]."""
        best, way = np.full(points.shape[:2], 9.), np.zeros(points.shape)
        middle = (pos[:, CHEST] + pos[:, HEAD]) / 2
        near = np.argwhere(((points - middle[:, None]) ** 2).sum(2) < .95 ** 2)
        if not len(near):
            return best, way
        i, j = near.T
        cloud = points[i, j]
        found, out = np.full(len(i), 9.), np.zeros((len(i), 3))
        for bone, a, b in ((0, THIGH[1], 1.17), (CHEST, 1.13, 1.63), (HEAD, 1.60, 1.96)):
            q = world[i, bone]
            p = f.qrot(f.qinv(q), cloud - pos[i, bone]) / tall + self.bind[bone]
            x = (p - LOW) / CELL
            inside = np.flatnonzero(((x >= 0) & (x < np.array(SIZE) - 1.001)).all(1) & (p[:, 2] >= a) & (p[:, 2] <= b))
            if not len(inside):
                continue
            c = np.round(x[inside]).astype(int)
            g = self.slope[c[:, 0], c[:, 1], c[:, 2]]
            d = (self.field[c[:, 0], c[:, 1], c[:, 2]] + ((x[inside] - c) * CELL * g).sum(1)) * tall
            better = d < found[inside]
            at = inside[better]
            found[at] = d[better]
            g = g[better]
            out[at] = f.qrot(q[at], g / np.maximum(np.linalg.norm(g, axis=1), 1e-6)[:, None])
        for bone, rows in zip((7, 8), self.thigh):
            q = world[i, bone]
            p = f.qrot(f.qinv(q), cloud - pos[i, bone]) / tall + REST[bone]
            inside = np.flatnonzero((p[:, 2] >= THIGH[0]) & (p[:, 2] <= THIGH[1] + .02))
            if not len(inside):
                continue
            x = np.clip((p[inside, 2] - THIGH[0] - .02) / .04, 0, len(rows) - 1)
            row = np.stack([np.interp(x, np.arange(len(rows)), rows[:, k]) for k in range(4)], 1)
            g = (p[inside, :2] - row[:, :2]) / row[:, 2:]
            far = np.maximum(np.linalg.norm(g, axis=1), 1e-6)
            d = (far - 1) * np.linalg.norm(g / far[:, None] * row[:, 2:], axis=1) * tall
            better = d < found[inside]
            at = inside[better]
            found[at] = d[better]
            g = np.concatenate([g / row[:, 2:], np.zeros((len(g), 1))], 1)[better]
            out[at] = f.qrot(q[at], g / np.maximum(np.linalg.norm(g, axis=1), 1e-6)[:, None])
        best[i, j], way[i, j] = found, out
        return best, way


@functools.lru_cache(None)
def shape(model, height, weight):
    """How the game draws a player of this model, height (m) and weight (kg)."""
    data = (MODELS / (model + '.ufgp')).read_bytes()
    order = [ufgp.BONES.index(name) for name in f.m.NAMES]
    bind = np.frombuffer(data[-156:], '<f4').reshape(f.BONES, 3)[order]  # DonorVisualRig::bind
    out = f.Shape(height / 1.92, bind)
    out.model, out.girth = model, float(np.clip(1 + (weight / height ** 2 - 23.2) * .03, .92, 1.10))
    out.body = Body(model, out.girth, out.bind)
    out.palm = [np.array([0., 0., np.percentile(arm[:, 2], 1) + .105]) for arm in (np.concatenate(a[1:]) for a in out.body.arm)]
    return out


HOLD = 1.  # how firmly a palm keeps its place on a body (settle)
RADIUS = (.062, .046, .040)  # an upper arm in its sleeve, a forearm, a hand


def arm_points(shape, side, pos, world, step=1):
    """The surface of an arm in the scene [n, m, 3], and how many of the points are the upper arm's."""
    out, upper = [], 0
    for k, (bone, p) in enumerate(zip(f.ARMS[side], shape.body.arm[side])):
        p, n = p[::step] * shape.tall, len(pos)
        q = np.broadcast_to(world[:, None, bone], (n, len(p), 4))
        out.append(f.qrot(q, np.broadcast_to(p, (n, len(p), 3))) + pos[:, None, bone])
        upper = upper or len(p)
    return np.concatenate(out, 1), upper


def bones_of(shape, side, pos, world):
    """An arm as three rods: [(from, to, radius)]."""
    upper, lower = f.ARMS[side]
    down = lambda z: pos[:, lower] + f.qrot(world[:, lower], np.array([0, 0, z * shape.tall]))
    palm = shape.palm[side][2]
    # (the shoulder itself is a part of the trunk: hands lie on it)
    return [(pos[:, upper] * .66 + pos[:, lower] * .34, pos[:, lower], RADIUS[0]), (pos[:, lower], down(palm + .10), RADIUS[1]),
            (down(palm + .10), down(palm - .07), RADIUS[2])]


def from_rod(points, a, b, radius):
    """The distance of points [n, m, 3] to a rod and the way off it."""
    along = b - a
    u = ((points - a[:, None]) * along[:, None]).sum(2) / np.maximum((along ** 2).sum(1), 1e-9)[:, None]
    off = points - (a[:, None] + along[:, None] * np.clip(u, 0, 1)[..., None])
    far = np.linalg.norm(off, axis=2)
    return far - radius, off / np.maximum(far, 1e-6)[..., None]


def depths(people, start=0, stop=None, step=1):
    """How deep every arm is in every body: {(who, side, whom): [n] metres, positive inside}."""
    part = {k: p.seq[start:stop:step] for k, p in people.items()}
    joints = {k: s.drawn() for k, s in part.items()}
    out = {}
    for a in people:
        for side in (0, 1):
            pts, upper = arm_points(part[a].shape, side, *joints[a])
            for b in people:
                d, _ = part[b].shape.body.distance(*joints[b], pts[:, upper:] if a == b else pts, part[b].shape.tall)
                out[a, side, b] = np.maximum(0, -d.min(1))
    return out


def own_arms(p, step=4):
    """A man alone: his hands and forearms stay out of his own shirt and shorts."""
    end = p.begin + (len(p.seq) - 1) / f.RATE
    return settle({'he': p}, p.begin - .4, end, rounds=9, step=step, smooth=6.)


def settle(people, start, stop, touch=(), rounds=14, step=6, skin=.004, smooth=14.):
    """Between the seconds `start` and `stop` of the scene the arms of the people {name: player} give
    way until none of them is inside a body or another arm. `touch`: [(who, side, whom, weight(t))] -
    the hand lies on that body where it was laid, it does not hover before it. All arms are solved together: a turn of
    the shoulder and one of the elbow for every pose, smooth over time."""
    names = list(people)
    any_p = people[names[0]]
    a, b = any_p.index(start), any_p.index(stop)
    frames = np.arange(a, b + 1, step)
    t = any_p.begin + frames / f.RATE
    part = {k: people[k].seq.at(frames) for k in names}
    fade = f.smooth((t - start) / .30)
    before = {k: part[k].q.copy() for k in names}
    touches = {}
    for who, side, whom, use in touch:
        touches.setdefault((who, side), []).append((whom, use(t)))
    n, sigma = len(frames), smooth / step

    def palm(who, side, joints):
        elbow = f.ARMS[side][1]
        return joints[who][0][:, elbow] + f.qrot(joints[who][1][:, elbow], part[who].shape.palm[side]) * part[who].shape.tall
    laid = {k: part[k].drawn() for k in {who for who, _ in touches}}
    laid = {k: palm(*k, laid) for k in touches}
    for turn in range(rounds):
        last = turn >= rounds - 5  # at last only: out of the bodies
        joints = {k: part[k].drawn() for k in names}
        rods = {(k, s): bones_of(part[k].shape, s, *joints[k]) for k in names for s in (0, 1)}
        arms = {(k, s): arm_points(part[k].shape, s, *joints[k], 2) for k in names for s in (0, 1)}
        worst = 0.
        moves = {}
        for (who, side), (pts, upper) in arms.items():
            pos, world = joints[who]
            shoulder, elbow = f.ARMS[side]
            H, K = pos[:, shoulder], pos[:, elbow]
            hinge = f.qrot(world[:, elbow], np.array([1., 0, 0]))
            A = np.zeros((n, 4, 4)) + np.eye(4) * .035
            r = np.zeros((n, 4))

            def give(p, way, gap, lower, weight):
                turn_h = np.cross(p - H[:, None], way)
                turn_k = (np.cross(p - K[:, None], way) * hinge[:, None]).sum(2) * lower
                J = np.concatenate([turn_h, turn_k[..., None]], 2)
                A[:] += np.einsum('nmi,nmj,nm->nij', J, J, weight)
                r[:] += np.einsum('nmi,nm->ni', J, weight * gap)

            low = np.arange(pts.shape[1]) >= upper
            for whom in names:
                own = whom == who
                d, way = part[whom].shape.body.distance(*joints[whom], pts, part[whom].shape.tall)
                hit = (d < skin) & (low if own else True)
                worst = max(worst, float((-d * hit * fade[:, None]).max()))
                give(pts, way, np.clip(skin - d, 0, .05), low, hit * 4.)
                for w, use in () if last else ((w, u) for w, u in touches.get((who, side), ()) if w == whom):
                    hand = np.where(low & (np.arange(len(low)) >= upper + (len(low) - upper) // 2), 0., 9.)
                    k = (d + hand).argmin(1)[:, None]
                    gap = np.take_along_axis(d, k, 1)
                    give(np.take_along_axis(pts, k[..., None], 1), np.take_along_axis(way, k[..., None], 1),
                         np.clip(skin - gap, -.05, 0), 1., (use * 1.2)[:, None] * (gap > skin) * (gap < .30))
                    # and it lies where it was laid: back along the cloth, neither into it nor off it
                    out = np.take_along_axis(way, k[..., None], 1)[:, 0]
                    here = palm(who, side, joints)
                    back = laid[who, side] - here
                    back = back - (back * out).sum(1)[:, None] * out
                    far = np.maximum(np.linalg.norm(back, axis=1), 1e-6)
                    give(here[:, None], (back / far[:, None])[:, None], np.minimum(far, .06)[:, None], 1., (use * HOLD)[:, None])
                if own or last:
                    continue
                for s in (0, 1):
                    for p, q, radius in rods[whom, s]:
                        d, way = from_rod(pts, p, q, radius)
                        # both arms give way, each of them half
                        give(pts, way, np.clip(-d, 0, .03) * .5, low, (d < 0) * .3)
            x = np.linalg.solve(A, r[..., None])[..., 0]
            size = np.linalg.norm(x[:, :3], axis=1)
            x *= np.minimum(1, .22 / np.maximum(size, 1e-6))[:, None]
            x[:, 3] = np.clip(x[:, 3], -.25, .25)
            s = sigma if turn < rounds - 6 else sigma * .5
            moves[who, side] = np.stack([f.gaussian(x[:, c], s) for c in range(4)], 1) * fade[:, None]
        if '-v' in sys.argv:
            print('   round %d: %.0f mm' % (turn, worst * 1000))
        for (who, side), x in moves.items():
            shoulder, elbow = f.ARMS[side]
            world, seq = joints[who][1], part[who]
            angle = np.linalg.norm(x[:, :3], axis=1)
            new = f.qmul(f.qaxis(x[:, :3] + 1e-12, angle), world[:, shoulder])
            seq.q[:, shoulder] = f.qmul(f.qinv(world[:, f.PARENT[shoulder]]), new)
            seq.q[:, elbow] = f.qmul(seq.q[:, elbow], f.qaxis(np.array([1., 0, 0]), x[:, 3]))
    # the corrections go into the poses between
    where = np.arange(a, b + 1)
    for k in names:
        seq = people[k].seq
        for bone in (3, 4, 5, 6):
            fix = f.continuous(f.qmul(f.qinv(before[k][:, bone]), part[k].q[:, bone]))
            if fix[0, 3] < 0:
                fix = -fix
            full = f.qnorm(np.stack([np.interp(where, frames, fix[:, c]) for c in range(4)], 1))
            if b + 1 < len(seq):
                out = f.smooth((b - where) / 30.)[:, None]
                full = f.qnorm(full * out + np.array([0, 0, 0, 1.]) * (1 - out))
            seq.q[a:b + 1, bone] = f.qmul(seq.q[a:b + 1, bone], full)
    return worst
