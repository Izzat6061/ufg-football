#!/usr/bin/env python3
"""Supporters for the stands (2027.55): the 3D fans of the front rows and the cards behind them.

The people are the three MakeHuman (CC0) squad players the game already ships (squad_amir,
squad_luka, squad_marcus) dressed for the terraces: a T-shirt that takes the colour of the club or
the national team, jeans and white trainers. Their moves are recorded ones (fan_motion.py).

  media/objects/crowd/fan_<name>.ase/.object   mesh, UV.z = 1 + vertex number
  media/objects/crowd/crowd_donor_<name>.png   1024x1024 colour atlas (alpha: hair)
  media/objects/crowd/crowd_vat_<name>.png     the skeleton in motion (2027.57.2): rows 0..31 hold which
                                               three of the 15 bones move a vertex and how much, the
                                               rows below 100 poses a second of every clip, a bone in
                                               four texels: rotation and translation, 16 bits each
  media/textures/stadium/crowd01.png           4096x2048 cards: 32x8 cells of 128x256 (1.2x2.4 m)
  media/shaders/simple.vert                    the table of the clips (between two marks)

The shirt is stored in "magenta": texel = shade * (1, 0, 1) + the rest. No skin, hair or denim has
both red and blue over green, so min(r, b) - g gives the shade back exactly, also after bilinear
filtering and mip mapping, and the shader paints only the shirt (mobile.frag, FanShirt).

    python3 make_supporters.py --sources ../../project/mocap_sources/cmu --cache /tmp/film [--preview dir]
Needs numpy, Pillow and moderngl (EGL). Block 7 of the cards (two more people, front view only) is
kept as it is.
UFG_MODIFIED_NOTICE: UFG Football 2027 crowd tooling, 2026-12-23.
"""
import argparse
import re
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / 'models'), str(HERE.parent / 'mocap')]
import fan_motion as fm  # noqa: E402
import ufg_mocap as m  # noqa: E402
import ufgp  # noqa: E402
from fan_files import write_fan  # noqa: E402

ASSETS = HERE.parents[1] / 'project/app/src/main/assets'
DONOR = ASSETS / 'media/objects/players/donor'
OUT = ASSETS / 'media/objects/crowd'
PEOPLE = ['amir', 'luka', 'marcus']
DENIM = {'amir': (44, 56, 84), 'luka': (34, 36, 42), 'marcus': (74, 92, 124)}
BONE = [m.NAMES.index(n) for n in ufgp.BONES]
CELL_W, CELL_H, METRES = 128, 256, 2.4
ANGLES = [0, 40, 80, 155]  # how far a fan is turned away from the camera (mirrored for the left)


SHADER = ASSETS / 'media/shaders/simple.vert'
WEIGHT_ROWS, BONES, POSES_IN_ROW, REACH = 32, 15, 16, 4.


# ---- mesh and colours ----------------------------------------------------------------------
# cells of the colour atlas in pixels: x, y, w, h
CELLS = {'skin': (0, 0, 768, 768), 'brow': (768, 0, 256, 128), 'eye': (768, 128, 256, 256),
         'lash': (768, 384, 256, 128), 'hair': (0, 768, 512, 256), 'shirt': (512, 768, 256, 256),
         'denim': (768, 768, 128, 256), 'shoe': (896, 768, 128, 128), 'sole': (896, 896, 128, 128)}


def role(texture):
    name = texture.split('/')[-1]
    for key, cell in (('kit_3', 'shirt'), ('kit_2', 'denim'), ('kit_12', 'denim'),
                      ('_skin_0', 'skin'), ('_skin_9', 'hair'), ('squad_skin_4', 'brow'),
                      ('squad_skin_6', 'eye'), ('squad_skin_7', 'eye'), ('fp_skin_2', 'shoe')):
        if key in name:
            return cell
    return None


def person(name):
    """Vertices (position, uv in the atlas), triangles and weights of one supporter."""
    pos, uv, tri, weight, base = [], [], [], [], 0
    for part in ufgp.read(DONOR / f'squad_{name}.ufgp'):
        cell = role(part['texture'])
        if cell is None:
            continue
        p, q, f, w, n = part['pos'], part['uv'], part['tri'], part['weights'], part['normal']
        groups = [(cell, f)]
        if cell == 'skin':
            # what the shirt hides goes away; hips, thighs and calves become straight jeans
            k = ufgp.BONES.index
            legs = w[:, k('left_thigh'):].sum(1)
            foot = w[:, k('left_ankle')] + w[:, k('right_ankle')] > .5
            arm = w[:, k('left_elbow')] + w[:, k('right_elbow')]
            upper = (w[:, k('left_shoulder')] + w[:, k('right_shoulder')] > .6) & (p[:, 2] < 1.36)
            head = (w[:, k('neck')] > .3) | (p[:, 2] > 1.50)
            jeans = ~foot & (arm < .1) & ~upper & ~head & (p[:, 2] < 1.04) & (
                (legs > .5) | (w[:, 0] > .3)) & (np.abs(p[:, 0]) < .24)
            bare = (arm > .1) | upper | head
            of = f[:, 0]
            groups = [('skin', f[bare[f].all(1)]), ('denim', f[jeans[f].all(1)])]
        for cell_name, faces in groups:
            if not len(faces):
                continue
            used, faces = np.unique(faces, return_inverse=True)
            faces = faces.reshape(-1, 3)
            v, tex = p[used].astype(float), q[used].astype(float) % 1.0001
            if cell_name == 'denim':  # trousers stand off the leg
                calf = np.clip((.52 - v[:, 2:3]) / .25, 0, 1)
                flat = n[used] * [1, 1, 0]
                if 'kit_2' in part['texture']:  # the football shorts, taken in towards the knee
                    v -= flat * .014 * np.clip((.86 - v[:, 2:3]) / .22, 0, 1)
                else:
                    v += flat * (.026 + .006 * calf) * np.clip((.66 - v[:, 2:3]) / .08, 0, 1)
            if cell_name == 'shirt':  # worn over the trousers, a little loose
                hem = np.clip((1.10 - v[:, 2:3]) / .14, 0, 1) * (np.abs(v[:, :1]) < .23)
                v += n[used] * [1, 1, 0] * (.004 + .020 * hem) - [0, 0, .05] * hem
            if cell_name == 'shoe':  # trainers, no studs
                v[:, 2] = np.maximum(v[:, 2], .004) - .004
            x, y, cw, ch = CELLS[cell_name]
            if cell_name in ('shirt', 'denim', 'shoe'):
                # plain cloth: planar mapping, so the weave has one scale everywhere
                around = np.arctan2(v[:, 0], v[:, 1]) / (2 * np.pi) + .5
                height = np.clip((v[:, 2] - (.85 if cell_name == 'shirt' else 0)) /
                                 (.75 if cell_name == 'shirt' else 1.05), 0, 1)
                if cell_name == 'shoe':
                    height = np.clip(v[:, 2] / .12, 0, 1)
                    around = np.clip(.5 - v[:, 1] * 2, 0, 1)
                tex = np.stack([around, 1 - height], 1)
            tex = np.clip(tex, 0, 1)
            pad = 3
            px = np.stack([x + pad + tex[:, 0] * (cw - 2 * pad), y + pad + tex[:, 1] *
                           (ch - 2 * pad)], 1)
            pos.append(v)
            uv.append(px / 1024)
            tri.append(faces + base)
            weight.append(w[used])
            base += len(used)
    return (np.concatenate(pos), np.concatenate(uv), np.concatenate(tri), np.concatenate(weight))


def colours(name):
    rng = np.random.default_rng(7)
    atlas = np.zeros((1024, 1024, 4), np.uint8)

    def put(cell, picture):
        x, y, w, h = CELLS[cell]
        atlas[y:y + h, x:x + w] = np.asarray(picture.convert('RGBA').resize((w, h),
                                                                           Image.LANCZOS))

    put('skin', Image.open(DONOR / f'donor_squad_{name}_skin_0.jpg'))
    put('brow', Image.open(DONOR / 'donor_squad_skin_4.png'))
    put('eye', Image.open(DONOR / 'donor_squad_skin_6.jpg'))
    hair = Image.open(DONOR / f'donor_squad_{name}_skin_9.png').convert('RGBA')
    rgba = np.asarray(hair).copy()
    solid = rgba[..., 3] > 128
    rgba[..., :3][~solid] = rgba[..., :3][solid].mean(0)  # no dark fringe round the locks
    rgba[..., :3] = np.clip(rgba[..., :3] * 1.25, 0, 255)
    put('hair', Image.fromarray(rgba))
    for cell, colour, noise in (('shirt', None, .05), ('denim', DENIM[name], .16),
                                ('shoe', (212, 212, 208), .03), ('sole', (150, 150, 150), .03)):
        x, y, w, h = CELLS[cell]
        grain = rng.normal(0, 1, (h, w))
        shade = np.clip(1 + noise * grain * .5, .5, 1.3)
        if cell == 'shirt':
            value = np.clip(205 * shade, 0, 255)
            block = np.stack([value, np.zeros_like(value), value], 2)
        else:
            block = np.clip(np.array(colour) * shade[..., None], 0, 255)
        atlas[y:y + h, x:x + w, :3] = block
        atlas[y:y + h, x:x + w, 3] = 255
    # soles darker at the bottom of the shoe
    x, y, w, h = CELLS['shoe']
    atlas[y + int(h * .8):y + h, x:x + w, :3] = (92, 92, 94)
    return Image.fromarray(atlas)


def weld_normals(pos, tri):
    key = np.round(pos / 1e-5).astype(np.int64)
    _, same = np.unique(key, axis=0, return_inverse=True)
    same = same.ravel()
    face = np.cross(pos[tri[:, 1]] - pos[tri[:, 0]], pos[tri[:, 2]] - pos[tri[:, 0]])
    n = np.zeros((same.max() + 1, 3))
    for k in range(3):
        np.add.at(n, same[tri[:, k]], face)
    n = n[same]
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


# ---- the skeleton of the 3D fans --------------------------------------------------------------
def motion_picture(weight, moves):
    """The texture of simple.vert (fanBone). weight: [n, 15]; moves: [(rotation, translation)]."""
    q, p = (np.concatenate([v[k] for v in moves]) for k in (0, 1))
    poses = len(q)
    rows = WEIGHT_ROWS + -(-poses // POSES_IN_ROW)
    out = np.zeros((rows, 1024, 3), np.uint8)
    order = np.argsort(-weight, 1)[:, :3]
    share = np.take_along_axis(weight, order, 1)
    v = np.arange(len(weight))
    assert len(weight) <= WEIGHT_ROWS * 512
    out[v // 512, v % 512 * 2] = order
    out[v // 512, v % 512 * 2 + 1] = np.round(share / share.sum(1, keepdims=True) * 255)
    assert (q[..., 3] >= 0).all() and np.abs(p).max() < REACH, np.abs(p).max()
    turn = np.round((q[..., :3] * .5 + .5) * 65535).astype(int)
    shift = np.round((p / (2 * REACH) + .5) * 65535).astype(int)
    texel = np.stack([turn >> 8, turn & 255, shift >> 8, shift & 255], 2)  # [poses, bones, 4, 3]
    i = np.arange(poses)
    for b in range(BONES):
        for k in range(4):
            out[WEIGHT_ROWS + i // POSES_IN_ROW, i % POSES_IN_ROW * 60 + b * 4 + k] = texel[:, b, k]
    return Image.fromarray(out)


def write_table(table):
    """The clips by what they are for (0 watch, 1 applaud, 2 arms up, 3 joy, 4 pole) -> simple.vert."""
    kinds = [[i for i, c in enumerate(table) if c[1] == k] for k in range(5)]
    assert sorted(sum(kinds, [])) == list(range(len(table)))
    starts = np.cumsum([0] + [c[2] for c in table])[:-1]
    row = lambda name, values: f'const int {name}[{len(values)}]=int[{len(values)}]({",".join(map(str, values))});\n'  # noqa: E731
    text = ''.join(f'//   {i:2d} {n}\n' for i, (n, _, _) in enumerate(table))
    text += row('fanClipStart', starts.tolist()) + row('fanClipLength', [c[2] for c in table])
    text += row('fanKindFirst', [k[0] for k in kinds]) + row('fanKindCount', [len(k) for k in kinds])
    source = SHADER.read_text()
    new, n = re.subn(r'(?s)(// fan clips: begin[^\n]*\n).*?(// fan clips: end)', lambda g: g[1] + text + g[2], source)
    assert n == 1
    SHADER.write_text(new)


# what the people of the cards do: a loop of eight pictures each (about a second), and two who watch
def card_moves(takes):
    clap = fm.clapping
    rec = fm.recorded
    return {
        'amir': (clap(takes, ('13_27', 8.0, 8.7), 2, .36, -.17, .28, 3),
                 rec(takes, '34_02', 1.32, 2.38, blend=.28, roof=2.12)),
        'luka': (clap(takes, ('14_24', 6.4, 7.2), 1, .38, -.08, .40, 5, up=.85),
                 rec(takes, '14_26', 11.35, 12.25, roof=2.12)),
        'marcus': (clap(takes, ('13_27', 9.0, 10.0), 2, .13, .34, .34, 9, up=4., elbow=(1., .35, .1)),
                   rec(takes, '14_25', 21.5, 22.5, fist=(-.24, -.16, 1.90), roof=2.12)),
        'watch': (rec(takes, '77_02', 1.0, 6.6), clap(takes, ('77_02', 1.0, 6.4), 1, .27, -.08, 0., 11, up=1.5)),
    }


# ---- pictures ------------------------------------------------------------------------------
VERT = '''#version 330
in vec3 p; in vec3 n; in vec2 uv; uniform float yaw; uniform vec2 centre; uniform vec2 extent;
out vec3 N; out vec2 T; out vec3 W;
void main(){ float c=cos(yaw),s=sin(yaw); mat3 r=mat3(c,s,0,-s,c,0,0,0,1);
 vec3 q=r*p; N=r*n; T=uv; W=q;
 gl_Position=vec4((q.x-centre.x)/extent.x,(q.z-centre.y)/extent.y,(q.y)*.4,1); }'''
FRAG = '''#version 330
in vec3 N; in vec2 T; in vec3 W; uniform sampler2D tex; out vec4 o;
void main(){ vec4 c=texture(tex,T); if(c.a<.45)discard; vec3 n=normalize(N);
 if(!gl_FrontFacing)n=-n;
 vec3 lin=pow(c.rgb,vec3(2.2));
 float key=max(dot(n,normalize(vec3(-.45,-.75,.75))),0.),sky=.5+.5*n.z;
 float ao=mix(.62,1.,smoothstep(.0,.9,W.z));
 float l=(.26+.34*sky+.62*key)*ao;
 o=vec4(pow(clamp(lin*l*1.05,0.,1.),vec3(1./2.2)),1.); }'''


class Renderer:
    def __init__(self, w, h, scale=4):
        import moderngl
        self.gl = moderngl
        self.c = moderngl.create_standalone_context(backend='egl')
        self.size = (w * scale, h * scale)
        self.out = (w, h)
        self.fbo = self.c.framebuffer([self.c.texture(self.size, 4)],
                                      self.c.depth_renderbuffer(self.size))
        self.prog = self.c.program(vertex_shader=VERT, fragment_shader=FRAG)

    def picture(self, pos, uv, tri, atlas, yaw, metres=METRES, bottom=-.04, x=0.):
        rgba = atlas.convert('RGBA')
        tex = self.c.texture(rgba.size, 4, rgba.tobytes())
        tex.build_mipmaps()
        tex.filter = (self.gl.LINEAR_MIPMAP_LINEAR, self.gl.LINEAR)
        tex.use()
        n = weld_normals(pos, tri)
        data = np.concatenate([pos, n, uv], 1).astype('f4')
        vbo, ibo = self.c.buffer(data.tobytes()), self.c.buffer(tri.astype('i4').tobytes())
        vao = self.c.vertex_array(self.prog, [(vbo, '3f 3f 2f', 'p', 'n', 'uv')], ibo)
        self.fbo.use()
        self.fbo.clear(0, 0, 0, 0)
        self.c.enable(self.gl.DEPTH_TEST)
        w, h = self.size
        self.prog['yaw'].value = yaw
        self.prog['centre'].value = (x, bottom + metres / 2)
        self.prog['extent'].value = (metres * w / h / 2, metres / 2)
        vao.render()
        raw = np.frombuffer(self.fbo.read(components=4), np.uint8).reshape(h, w, 4)[::-1]
        k = w // self.out[0]
        a = raw[..., 3:].astype(float) / 255
        rgb = raw[..., :3].astype(float) * a
        box = lambda v: v.reshape(self.out[1], k, self.out[0], k, -1).mean((1, 3))  # noqa: E731
        a, rgb = box(a), box(rgb)
        rgb = np.where(a > 0, rgb / np.maximum(a, 1e-6), 0)
        for r in (tex, vbo, ibo, vao):
            r.release()
        return np.concatenate([rgb, a * 255], 2)


def bleed(cell):
    """The colour of the nearest covered pixels goes into the empty ones (mips, bilinear)."""
    rgb, a = cell[..., :3].copy(), cell[..., 3:] / 255
    known = (a > .3).astype(float)
    colour = rgb * known
    for _ in range(24):
        total, count = np.zeros_like(colour), np.zeros_like(known)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            total += np.roll(colour, (dy, dx), (0, 1))
            count += np.roll(known, (dy, dx), (0, 1))
        new = (known == 0) & (count > 0)
        colour = np.where(new, total / np.maximum(count, 1), colour)
        known = np.where(new, 1, known)
    rgb = np.where(known > 0, colour, 0)
    return np.concatenate([rgb, cell[..., 3:]], 2)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--sources', required=True)
    ap.add_argument('--cache', required=True)
    ap.add_argument('--preview')
    ap.add_argument('--no-cards', action='store_true')
    a = ap.parse_args()
    preview = Path(a.preview) if a.preview else None
    takes = fm.f.Takes(a.sources, a.cache)
    table = [(n, kind, fm.transforms(*v)) for n, kind, v in fm.clips(takes)]
    write_table([(n, kind, len(v[0])) for n, kind, v in table])
    print('%d clips, %.1f s' % (len(table), sum(len(v[0]) for _, _, v in table) / fm.RATE))
    moves = {k: [fm.transforms(*x) for x in v] for k, v in card_moves(takes).items()}
    draw = Renderer(CELL_W, CELL_H)
    path = ASSETS / 'media/textures/stadium/crowd01.png'
    cards = np.array(Image.open(path).convert('RGBA'))
    assert cards.shape == (8 * CELL_H, 32 * CELL_W, 4)

    def card(block, frame, picture):
        x, y = (block % 4 * 8 + frame) * CELL_W, block // 4 * CELL_H
        edge = picture[:, [0, -1], 3].max(), picture[0, :, 3].max()
        if max(edge) > 60:
            print('   card %d/%d is cut off at %s' % (block, frame, 'the top' if edge[1] > 60 else 'a side'))
        cards[y:y + CELL_H, x:x + CELL_W] = np.clip(np.round(bleed(picture)), 0, 255)

    for who, name in enumerate(PEOPLE):
        pos, uv, tri, engine = person(name)
        weight = np.zeros((len(pos), 13))
        weight[:, BONE] = engine
        weight = fm.with_hands(pos, weight)
        atlas = colours(name)
        print(name, len(pos), 'vertices', len(tri), 'triangles')
        write_fan(OUT, name, pos, uv, tri, weld_normals(pos, tri), atlas, motion_picture(weight, [v for _, _, v in table]))
        if a.no_cards:
            continue
        body = lambda move, share: fm.skin(pos, weight, *(v[int(share * len(v))] for v in move))  # noqa: E731
        # blocks of 8 frames: angle * 8 + person * 2 + (0 applause, 1 arms up)
        for k, angle in enumerate(ANGLES):
            turn = np.radians(angle)
            for f in range(8):
                for up in (0, 1):
                    card(k * 8 + who * 2 + up, f, draw.picture(body(moves[name][up], f / 8), uv, tri, atlas, turn))
            for calm in (0, 1):  # block 6: they watch, person * 2 + pose
                card(k * 8 + 6, who * 2 + calm, draw.picture(body(moves['watch'][calm], .1 + .3 * who), uv, tri, atlas, turn))
    if not a.no_cards:
        Image.fromarray(cards).save(path, optimize=True)
    if preview:
        flat = cards[..., :3] * (cards[..., 3:] / 255.) + 110 * (1 - cards[..., 3:] / 255.)
        Image.fromarray(flat.astype(np.uint8)).save(preview / 'cards.png')


if __name__ == '__main__':
    main()
