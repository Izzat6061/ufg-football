#!/usr/bin/env python3
"""Supporters for the stands (2027.55): the 3D fans of the front rows and the cards behind them.

The people are the three MakeHuman (CC0) squad players the game already ships (squad_amir,
squad_luka, squad_marcus) dressed for the terraces: a T-shirt that takes the colour of the club or
the national team, jeans and white trainers. Their moves are keyed here on the engine's skeleton.

  media/objects/crowd/fan_<name>.ase/.object   mesh, UV.z = 1 + vertex number
  media/objects/crowd/crowd_donor_<name>.png   1024x1024 colour atlas (alpha: hair)
  media/objects/crowd/crowd_vat_<name>.png     16-bit positions, 64 poses, 4 clips of 16: applause, applause over
                                               the head, arms up, both hands on a flag pole
  media/textures/stadium/crowd01.png           4096x2048 cards: 32x8 cells of 128x256 (1.2x2.4 m)

The shirt is stored in "magenta": texel = shade * (1, 0, 1) + the rest. No skin, hair or denim has
both red and blue over green, so min(r, b) - g gives the shade back exactly, also after bilinear
filtering and mip mapping, and the shader paints only the shirt (mobile.frag, FanShirt).

    python3 make_supporters.py <old crowd01.png> [preview-dir]
Needs numpy, Pillow and moderngl (EGL). The old picture gives two more people (front view only).
UFG_MODIFIED_NOTICE: UFG Football 2027 crowd tooling, 2026-12-22.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / 'models'), str(HERE.parent / 'mocap')]
import throw_in as t  # noqa: E402
import ufg_mocap as m  # noqa: E402
import ufgp  # noqa: E402
from fan_files import write_fan  # noqa: E402

ASSETS = HERE.parents[1] / 'project/app/src/main/assets'
DONOR = ASSETS / 'media/objects/players/donor'
OUT = ASSETS / 'media/objects/crowd'
PEOPLE = ['amir', 'luka', 'marcus']
DENIM = {'amir': (44, 56, 84), 'luka': (34, 36, 42), 'marcus': (74, 92, 124)}
BONE = [m.NAMES.index(n) for n in ufgp.BONES]
VAT_LOW = np.array([-.80, -.75, -.05])
VAT_SIZE = np.array([1.60, 1.40, 2.45])
CELL_W, CELL_H, METRES = 128, 256, 2.4
TWIST, TWIST_UP = 1.2, -.9
ANGLES = [0, 40, 80, 155]  # how far a fan is turned away from the camera (mirrored for the left)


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


# ---- poses ---------------------------------------------------------------------------------
def stand(phase, sway=.02, knees=.0, lean=.0, turn=.0, head=(-.02, 0.)):
    """A relaxed standing body: the weight goes from foot to foot. phase: 0..1, a loop."""
    a = 2 * np.pi * phase
    root = np.array([sway * np.sin(a), 0, -.012 - knees])
    local = [np.eye(3) for _ in m.NAMES]
    local[0] = m.axis_angle([0, 1, 0], .8 * sway * np.sin(a)) @ t.rx(lean * .5)
    local[1] = (m.axis_angle([0, 0, 1], turn) @ m.axis_angle([0, 1, 0], -1.6 * sway * np.sin(a)) @
                t.rx(lean))
    local[2] = m.axis_angle([0, 0, 1], head[1] - turn) @ t.rx(head[0] - lean)
    for sign, joints in ((1, (7, 9)), (-1, (8, 10))):
        foot = np.array([sign * .135, -.02 if sign > 0 else .03, .09])
        t.set_limb(local, root, joints, foot, np.array([sign * .25, -1., 0]), True)
    _, w = m.fk(local, root + [0, 0, m.PELVIS_HEIGHT])
    for ankle, knee, out in ((11, 9, .22), (12, 10, -.22)):
        local[ankle] = w[knee].T @ m.axis_angle([0, 0, 1], out)
    return root, local


def arms(root, local, left, right, pole_l, pole_r, twist=0.):
    """twist: the forearms roll about their own axis, so that the palms face each other."""
    for joints, target, pole in (((3, 5), left, pole_l), ((4, 6), right, pole_r)):
        t.set_limb(local, root, joints, np.asarray(target, float), np.asarray(pole, float), False)
    local[5] = local[5] @ m.axis_angle([0, 0, 1], twist)
    local[6] = local[6] @ m.axis_angle([0, 0, 1], -twist)


def beat(x):
    """0 apart .. 1 together: the hands meet quickly and open slowly."""
    x = x % 1
    return .5 + .5 * np.cos(2 * np.pi * (x ** .8 if x < 1 else 1))


def applause(phase, claps=2):
    # there is no wrist: the hands go on in the line of the forearms and meet at the fingers
    root, local = stand(phase, .022, lean=.03)
    b = beat(phase * claps)
    x = root[0]
    half = .115 + .085 * (1 - b)
    z = 1.36 + .025 * b
    arms(root, local, (x + half, -.235, z), (x - half, -.215, z - .025), (.55, .1, -1),
         (-.55, .1, -1), TWIST)
    return root, local


def applause_up(phase, claps=2):
    root, local = stand(phase, .03, head=(-.10, 0))
    b = beat(phase * claps)
    x = root[0] * 1.3
    half = .125 + .12 * (1 - b)
    z = 1.985 + .025 * b
    arms(root, local, (x + half, -.12, z), (x - half, -.11, z - .02), (.9, .3, -.1),
         (-.9, .3, -.1), TWIST_UP)
    return root, local


def arms_up(phase):
    a = 2 * np.pi * phase
    root, local = stand(phase, .035, knees=.018 - .018 * np.cos(2 * a), head=(-.12, 0))
    x = root[0] * 1.6
    pump = .055 * np.cos(2 * a)
    arms(root, local, (x + .30 + .03 * np.sin(a), -.12, 2.00 + pump),
         (x - .30 + .03 * np.sin(a), -.12, 1.98 + pump), (.8, .5, .1), (-.8, .5, .1))
    return root, local


def pole(phase):
    a = 2 * np.pi * phase
    root, local = stand(phase, .035, lean=-.02)
    x = .5 * root[0]
    lean = .05 * np.sin(a)
    arms(root, local, (x + .10 + lean, -.27, 1.42), (x - .10 - lean, -.27, 1.20), (.7, .2, -1),
         (-.7, .2, -1))
    return root, local


def idle(phase, crossed):
    root, local = stand(phase, .010)
    x = root[0]
    if crossed:
        arms(root, local, (x + .02, -.215, 1.27), (x - .02, -.185, 1.23), (.8, .25, -.9),
             (-.8, .25, -.9))
    else:
        arms(root, local, (x + .27, -.05, .86), (x - .27, -.03, .86), (.4, 1, 0), (-.4, 1, 0))
    return root, local


REST, _ = m.fk([np.eye(3)] * 13, [0, 0, m.PELVIS_HEIGHT])


def skin(pos, weight, pose):
    root, local = pose
    p, w = m.fk(local, np.asarray(root) + [0, 0, m.PELVIS_HEIGHT])
    out = np.zeros_like(pos)
    for k, b in enumerate(BONE):
        out += weight[:, k:k + 1] * ((pos - REST[b]) @ w[b].T + p[b])
    return out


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


# ---- poses of the 3D fans ---------------------------------------------------------------------
def vat_picture(frames):
    """64 poses, 16 bits per coordinate: the upper half holds the high bytes, the lower the low."""
    n = len(frames[0])
    rows = 1 << int(np.ceil(np.log2(-(-n // 1024))))
    high, low = np.zeros((2, 64 * rows, 1024, 3), np.uint8)
    for f, v in enumerate(frames):
        flat = np.zeros((rows * 1024, 3), int)
        flat[:n] = np.round(np.clip((v - VAT_LOW) / VAT_SIZE, 0, 1) * 65535)
        flat = flat.reshape(rows, 1024, 3)
        high[f * rows:(f + 1) * rows], low[f * rows:(f + 1) * rows] = flat >> 8, flat & 255
    return Image.fromarray(np.concatenate([high, low]))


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


def old_person(sheet, variant, row, frame):
    """A cell of the picture shipped before 2027.55 (170x256, 1.289x2.2 m), shirt in magenta."""
    x0 = (variant * 8 + frame) * 170 + 2
    src = sheet.crop((x0, row * 256, x0 + 165, row * 256 + 256))
    w, h = round(1.289 / METRES * CELL_H), round(2.2 / METRES * CELL_H)
    src = np.asarray(src.resize((w, h), Image.LANCZOS)).astype(float)
    cell = np.zeros((CELL_H, CELL_W, 4))
    left = (w - CELL_W) // 2
    # the old feet end 14 of 256 lines over the bottom, the new ones 4
    cell[CELL_H - h + 9:, :] = src[:h - 9, left:left + CELL_W]
    rgb = cell[..., :3]
    yy = np.arange(CELL_H)[:, None] / CELL_H
    top, bottom = (.415, .68) if row == 3 else (.385, .66)
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    warm = (r > g * 1.10) & (r > b * 1.18)
    bright = rgb.max(2) > (52 if variant == 2 else 95)
    shirt = (yy > top) & (yy < bottom) & ~warm & bright
    if row == 3 and variant == 1:  # raised sleeves reach over the head: everything white or grey away from it
        xx = np.abs(np.arange(CELL_W)[None] - CELL_W / 2)
        shirt |= (yy > .04) & (yy < bottom) & (xx > 13) & ~warm & (rgb.min(2) > 118)
    shade = rgb.mean(2) / max(np.percentile(rgb.mean(2)[shirt & (cell[..., 3] > 200)], 90), 1)
    value = np.clip(200 * shade, 0, 235)
    rgb[shirt] = np.stack([value, 0 * value, value], 2)[shirt]
    cell[..., :3] = rgb
    return cell


def main():
    sheet = Image.open(sys.argv[1]).convert('RGBA')
    preview = Path(sys.argv[2]) if len(sys.argv) > 2 else None
    draw = Renderer(CELL_W, CELL_H)
    cards = np.zeros((8 * CELL_H, 32 * CELL_W, 4), np.uint8)

    def card(block, frame, picture):
        x, y = (block % 4 * 8 + frame) * CELL_W, block // 4 * CELL_H
        cards[y:y + CELL_H, x:x + CELL_W] = np.clip(np.round(bleed(picture)), 0, 255)

    for who, name in enumerate(PEOPLE):
        pos, uv, tri, weight = person(name)
        atlas = colours(name)
        print(name, len(pos), 'vertices', len(tri), 'triangles')
        frames = [skin(pos, weight, clip(i / 16)) for clip in (applause, applause_up, arms_up, pole)
                  for i in range(16)]
        low, high = np.min(frames, (0, 1)), np.max(frames, (0, 1))
        assert (low > VAT_LOW).all() and (high < VAT_LOW + VAT_SIZE).all(), (low, high)
        write_fan(OUT, name, pos, uv, tri, weld_normals(pos, tri), atlas, vat_picture(frames))
        # blocks of 8 frames: angle * 8 + person * 2 + (0 applause, 1 arms up)
        for k, angle in enumerate(ANGLES):
            for f in range(8):
                turn = np.radians(angle)
                card(k * 8 + who * 2, f, draw.picture(
                    skin(pos, weight, applause(f / 8, 1)), uv, tri, atlas, turn))
                card(k * 8 + who * 2 + 1, f, draw.picture(
                    skin(pos, weight, arms_up(f / 8)), uv, tri, atlas, turn))
            for crossed in (0, 1):  # block 6: standing still, person * 2 + pose
                card(k * 8 + 6, who * 2 + crossed, draw.picture(
                    skin(pos, weight, idle(.2 + .3 * who, crossed)), uv, tri, atlas,
                    np.radians(angle)))
        if preview:
            big = Renderer(256, 512, 2)
            poses = [applause(0, 1), applause(.5, 1), applause_up(0), applause_up(.25), arms_up(.1),
                     pole(.2), idle(.2, 0), idle(.2, 1)]
            strip = np.concatenate([np.concatenate([big.picture(
                skin(pos, weight, q), uv, tri, atlas, np.radians(a)) for q in poses], 1)
                for a in (0, 40)], 0)
            grey = strip[..., :3] * (strip[..., 3:] / 255) + 110 * (1 - strip[..., 3:] / 255)
            Image.fromarray(grey.astype(np.uint8)).save(preview / f'{name}.png')
            atlas.save(preview / f'{name}_atlas.png')
    # block 7 of the four angles: two more people (front view): applause, arms up
    for k, (variant, row) in enumerate(((1, 2), (1, 3), (2, 2), (2, 3))):
        for f in range(8):
            card(k * 8 + 7, f, old_person(sheet, variant, row, f))
    Image.fromarray(cards).save(ASSETS / 'media/textures/stadium/crowd01.png', optimize=True)
    if preview:
        flat = cards[..., :3] * (cards[..., 3:] / 255.) + 110 * (1 - cards[..., 3:] / 255.)
        Image.fromarray(flat.astype(np.uint8)).save(preview / 'cards.png')


if __name__ == '__main__':
    main()
