#!/usr/bin/env python3
"""Bakes where each kit texel of a donor model lands on the club kit layout
(databases/default/template_kit.png: shirt front/back with sleeve wings, shorts front/back,
right/left sock), so the game dresses the generic models in each team's real kit design
(stripes, trims, panels, socks) instead of one flat dominant colour (2027.17).

For every texel of a kit texture the surface point is found in the bind pose (rasterising the
model's triangles in UV space) and classified by its bones and height:
  torso  -> angle around the body (front panel / back panel), collar to hem by height;
  sleeve -> along the arm (shoulder seam to cuff) and around it (top to under-arm), front half
            to the front sleeve wing, back half to the back one;
  shorts -> across both legs and waist to hem, front/back by the normal;
  socks  -> around the shin (seam at the back) and sock top to ankle;
  boots, skin, anything else -> marked "keep the model's own texel".
A second channel keeps the fabric folds: the model texture's local luminance contrast.

Output next to the texture: <texture stem>.kitmap (UFGKMAP2, width, height, then per texel
u16 u*64, u16 v*64 in template pixels (0xFFFF = keep), u8 shade*128, u8 detail bits).
Detail bits mark where a real shirt has trims, for clubs whose kit image is one plain colour:
1 collar, 2 cuff, 4 side panel, 8 shorts waistband/hem, 16 sock bands, 32 shorts side stripe.
2027.21: every donor model gets a map, not only the generic ones - the real-player models wore
one flat tinted colour while their team-mates wore the club's design. Their kit textures are
found from the model (``*_kit_N``), mapped at 512 (memory), and ``*_clubkit_N`` textures, whose
UVs already are the club layout, keep those UVs (identity) and only gain the trim bits.
Usage: kit_mapping.py <assets/media/objects/players/donor> [model ...]
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-06.
"""
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ufgp  # noqa: E402

B = {n: i for i, n in enumerate(ufgp.BONES)}
TORSO_BONES = [B['body'], B['middle'], B['neck']]
ARM = {'left': [B['left_shoulder'], B['left_elbow']], 'right': [B['right_shoulder'], B['right_elbow']]}
THIGH = {'left': B['left_thigh'], 'right': B['right_thigh']}
SHIN = {'left': [B['left_knee'], B['left_ankle']], 'right': [B['right_knee'], B['right_ankle']]}
TEMPLATE = 1024
# Template rectangles (pixels of the 1024 layout, measured from template_kit.png).
SHIRT_FRONT_X, SHIRT_BACK_X = (108, 403), (620, 915)
SLEEVE_W, SLEEVE_TOP, SLEEVE_BOTTOM = 95, 8, 160
SHIRT_BOTTOM, SHORTS_Y = 412, (418, 576)
SOCK_Y, RIGHT_SOCK_X, LEFT_SOCK_X = (588, 764), (8, 270), (286, 548)

# Which part of the model each kit texture is (None: decide per point).
MODELS = {
    'generic_fp': {'donor_generic_fp_kit_1.jpg': None},
    # 2027.46: generic_mp (man_player, the moustached body) was removed from the game.
    'neymar': {'donor_neymar_kit_0.png': None},  # 2027.21: neutral fabric PNG
    'ronaldo': {'donor_ronaldo_kit_0.png': None},  # 2027.21: the cr7 GLB, full 1024 map
    # 2027.46: the squad bodies (prepare_squad.py) share their kit images and maps
    # (share_squad_textures.py): mapped once on Luka's body; shorts, shirt, socks; 1024 maps.
    'squad_luka': {'donor_squad_kit_2.png': 'shorts', 'donor_squad_kit_3.png': 'shirt',
                   'donor_squad_kit_12.png': 'socks'},
    'squad_marcus': {}, 'squad_amir': {},
}


def template_tops():
    """First garment row of the template for each column (the neckline)."""
    root = Path(__file__).resolve().parents[2]
    a = np.asarray(Image.open(root / 'project/app/src/main/assets/databases/default/template_kit.png').convert('RGB')).astype(int)
    garment = (a > 150).all(-1) & (np.arange(TEMPLATE)[:, None] < SHIRT_BOTTOM)
    tops = np.where(garment.any(0), garment.argmax(0), 8)
    return tops


def rasterise(part, size, z_low=-1.):
    """Per texel: 3D position, normal, bone weights (or NaN where no triangle covers it).
    Triangles wholly below z_low (lower socks, the part inside the boot) are drawn first, so where
    a model reuses their UVs for a piece higher up (the cr7 sleeve badge shares the sock-bottom
    texels) the higher piece wins."""
    pos = np.full((size, size, 3), np.nan)
    nrm = np.zeros((size, size, 3))
    wts = np.zeros((size, size, len(ufgp.BONES)))
    uv = part['uv'] * size
    uv[:, 1] = part['uv'][:, 1] * size  # the engine samples v from the top row
    tris = np.asarray(part['tri'])
    hidden = part['pos'][tris][:, :, 2].max(1) < z_low
    for a, b, c in np.concatenate([tris[hidden], tris[~hidden]]):
        p = uv[[a, b, c]]
        x0, y0 = np.floor(p.min(0)).astype(int)
        x1, y1 = np.ceil(p.max(0)).astype(int)
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, size - 1), min(y1, size - 1)
        if x1 < x0 or y1 < y0:
            continue
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5)
        d = (p[1, 1] - p[2, 1]) * (p[0, 0] - p[2, 0]) + (p[2, 0] - p[1, 0]) * (p[0, 1] - p[2, 1])
        if abs(d) < 1e-9:
            continue
        l0 = ((p[1, 1] - p[2, 1]) * (xs - p[2, 0]) + (p[2, 0] - p[1, 0]) * (ys - p[2, 1])) / d
        l1 = ((p[2, 1] - p[0, 1]) * (xs - p[2, 0]) + (p[0, 0] - p[2, 0]) * (ys - p[2, 1])) / d
        l2 = 1 - l0 - l1
        inside = (l0 >= -.02) & (l1 >= -.02) & (l2 >= -.02)
        if not inside.any():
            continue
        L = np.stack([l0[inside], l1[inside], l2[inside]], 1)
        X, Y = xs[inside].astype(int), ys[inside].astype(int)
        pos[Y, X] = L @ part['pos'][[a, b, c]]
        nrm[Y, X] = L @ part['normal'][[a, b, c]]
        wts[Y, X] = L @ part['weights'][[a, b, c]]
    return pos, nrm, wts


def classify(p, w, z_boot, z_waist, fixed):
    """'torso', 'sleeve_left/right', 'shorts', 'sock_left/right', 'keep'."""
    arm = {s: w[ARM[s]].sum() for s in ARM}
    shin = {s: w[SHIN[s]].sum() for s in SHIN}
    thigh = w[THIGH['left']] + w[THIGH['right']]
    torso = w[TORSO_BONES].sum()
    if p[2] < z_boot:  # the boot (the ankle bone also drives the lower sock)
        return 'keep'
    side = 'left' if p[0] > 0 else 'right'
    if fixed == 'socks' or (fixed is None and max(shin.values()) > max(thigh, torso, max(arm.values()))):
        return 'sock_' + side
    if fixed == 'shorts' or (fixed is None and (thigh > max(torso, max(arm.values())) or p[2] < z_waist)):
        return 'shorts'
    if max(arm.values()) > torso:
        return 'sleeve_' + max(arm, key=arm.get)
    return 'torso'


def template_detail(u, v, tops):
    """Trim bits by position on the club layout itself (for models whose UVs are that layout:
    their bones do not separate sleeves and shorts reliably)."""
    d = np.zeros(u.shape, np.uint8)
    col = np.clip(u.astype(int), 0, TEMPLATE - 1)
    shirt = (((u >= SHIRT_FRONT_X[0]) & (u <= SHIRT_FRONT_X[1])) |
             ((u >= SHIRT_BACK_X[0]) & (u <= SHIRT_BACK_X[1]))) & (v < SHIRT_BOTTOM)
    d[shirt & (v - tops[col] < 16)] |= 1                                       # collar band
    edges = np.array([SHIRT_FRONT_X[0], SHIRT_FRONT_X[1], SHIRT_BACK_X[0], SHIRT_BACK_X[1]])
    near_edge = np.abs(u[..., None] - edges).min(-1)
    d[shirt & (near_edge < 15) & (v - tops[col] >= 16)] |= 4                     # side panels
    sleeve = (v >= SLEEVE_TOP) & (v <= SLEEVE_BOTTOM) & ~shirt
    frac = np.full(u.shape, -1.)
    for lo, hi, out in ((SHIRT_FRONT_X[0] - SLEEVE_W, SHIRT_FRONT_X[0], -1),
                        (SHIRT_FRONT_X[1], SHIRT_FRONT_X[1] + SLEEVE_W, 1),
                        (SHIRT_BACK_X[0] - SLEEVE_W, SHIRT_BACK_X[0], -1),
                        (SHIRT_BACK_X[1], SHIRT_BACK_X[1] + SLEEVE_W, 1)):
        inside = (u >= lo) & (u <= hi)
        frac = np.where(inside, (u - lo) / SLEEVE_W if out > 0 else (hi - u) / SLEEVE_W, frac)
    d[sleeve & (frac > .87)] |= 2                                                # cuffs
    shorts = (v >= SHORTS_Y[0]) & (v <= SHORTS_Y[1])
    fz = (v - SHORTS_Y[0]) / (SHORTS_Y[1] - SHORTS_Y[0])
    d[shorts & ((fz < .07) | (fz > .94))] |= 8                                    # waistband, hem
    d[shorts & (near_edge < 12)] |= 32                                            # side stripes
    socks = (v >= SOCK_Y[0]) & (v <= SOCK_Y[1])
    fz = (v - SOCK_Y[0]) / (SOCK_Y[1] - SOCK_Y[0])
    d[socks & (((fz > .04) & (fz < .09)) | ((fz > .13) & (fz < .18)))] |= 16      # sock bands
    return d


def discover(model_dir):
    """Kit textures of every donor model: the fixed table first, then any *_kit_N/_clubkit_N."""
    found = {m: dict(t) for m, t in MODELS.items()}
    for path in sorted(model_dir.glob('*.ufgp')):
        model = path.stem
        if model in found:
            continue
        kits = sorted({Path(p['texture']).name for p in ufgp.read(path)
                       if '_kit_' in p['texture'] or '_clubkit_' in p['texture']})
        kits = [k for k in kits if (model_dir / k).exists()]
        if kits:
            found[model] = {k: None for k in kits}
    return found


def build(model_dir, model, texture, fixed, tops):
    parts = [p for p in ufgp.read(model_dir / f'{model}.ufgp') if p['texture'].endswith(texture)]
    image = Image.open(model_dir / texture).convert('RGB')
    identity = '_clubkit_' in texture  # UVs already in the club layout
    size = min(image.size[0], 1024 if model in MODELS else 512)
    pos = np.full((size, size, 3), np.nan)
    nrm = np.zeros((size, size, 3))
    wts = np.zeros((size, size, len(ufgp.BONES)))
    every = ufgp.read(model_dir / f'{model}.ufgp')
    allpos = np.concatenate([p['pos'] for p in every])
    height = allpos[:, 2].max()
    z_boot = .135 * height / 1.9
    # 2027.22: the boot line from the model's own boots (vertices of the non-kit parts driven by
    # the ankles): most real-player boots end at 8-11 cm, so a fixed 13 cm left a strip of sock
    # undressed (grey or the source colour) above the boot. Only ever lowered.
    a = [ufgp.BONES.index('left_ankle'), ufgp.BONES.index('right_ankle')]
    other = [p for p in every if not any(k in p['texture'] for k in ('_kit_', '_clubkit_', 'ufg_numbers'))]
    if other:
        P = np.concatenate([p['pos'] for p in other])
        W = np.concatenate([p['weights'] for p in other])
        boot = P[(W[:, a].sum(1) > .5) & (P[:, 2] < .25)]
        if len(boot) > 50:
            z_boot = min(z_boot, float(np.percentile(boot[:, 2], 98)) - .004)
    for part in parts:
        p, n, w = rasterise(part, size, .3 * height)  # below the knee
        ok = ~np.isnan(p[..., 0])
        pos[ok], nrm[ok], wts[ok] = p[ok], n[ok], w[ok]
    covered = ~np.isnan(pos[..., 0])
    z_waist = .505 * height
    labels = np.full((size, size), '', dtype=object)
    ys, xs = np.where(covered)
    for y, x in zip(ys, xs):
        labels[y, x] = classify(pos[y, x], wts[y, x], z_boot, z_waist, fixed)
    u = np.full((size, size), -1.)
    v = np.full((size, size), -1.)
    detail = np.zeros((size, size), np.uint8)

    # Torso: angle around the body axis (centre per height band), collar to hem.
    t = labels == 'torso'
    if t.any():
        P = pos[t]
        centre_y = np.median(P[:, 1])
        theta = np.degrees(np.arctan2(P[:, 0], -(P[:, 1] - centre_y)))  # 0 = chest, +90 = left side
        front = np.abs(theta) <= 90
        uf = SHIRT_FRONT_X[0] + (theta + 90) / 180 * (SHIRT_FRONT_X[1] - SHIRT_FRONT_X[0])
        phi = np.where(theta > 0, 180 - theta, -180 - theta)  # back: 0 = spine, - = left side
        ub = SHIRT_BACK_X[0] + (phi + 90) / 180 * (SHIRT_BACK_X[1] - SHIRT_BACK_X[0])
        uu = np.where(front, uf, ub)
        z_hem = np.percentile(P[:, 2], .5)
        # Collar height per column (the neckline dips at the front and back).
        col = np.clip(uu.astype(int), 0, TEMPLATE - 1)
        z_top = np.zeros(TEMPLATE)
        for c in range(TEMPLATE):
            sel = np.abs(col - c) <= 6
            z_top[c] = np.percentile(P[sel, 2], 99.5) if sel.sum() > 3 else P[:, 2].max()
        top = tops[col]
        frac = np.clip((z_top[col] - P[:, 2]) / np.maximum(z_top[col] - z_hem, .05), 0, 1)
        u[t], v[t] = uu, top + 2 + frac * (SHIRT_BOTTOM - 2 - top)
        d = np.zeros(len(P), np.uint8)
        d[(z_top[col] - P[:, 2]) < .028] |= 1                       # collar band
        d[(np.abs(np.abs(theta) - 90) < 9)] |= 4                     # side panels
        detail[t] = d

    # Sleeves: along the arm and around it.
    for side, sign in (('left', 1), ('right', -1)):
        s = labels == 'sleeve_' + side
        if s.sum() < 10:
            continue
        P = pos[s]
        c = P.mean(0)
        _, _, vt = np.linalg.svd(P - c, full_matrices=False)
        axis = vt[0] * (1 if vt[0][0] * sign > 0 or abs(vt[0][0]) < .2 and vt[0][2] < 0 else -1)
        if np.dot(axis, [sign, 0, -1]) < 0:
            axis = -axis
        along = (P - c) @ axis
        frac = np.clip((along - along.min()) / max(np.ptp(along), 1e-6), 0, 1)
        radial = (P - c) - np.outer(along, axis)
        up = np.cross(axis, [0, -1, 0])  # perpendicular to the arm, roughly "outer/top"
        if np.dot(up, [sign, 0, 1]) < 0:
            up = -up
        fwd = np.cross(up, axis)
        if fwd[1] > 0:
            fwd = -fwd
        psi = np.degrees(np.arctan2(radial @ fwd, radial @ up))  # 0 top, +90 front, -90 back
        front = psi >= 0
        depth = np.abs(psi) / 180  # 0 at the top line, 1 at the under-arm seam
        vv = SLEEVE_TOP + depth * (SLEEVE_BOTTOM - SLEEVE_TOP)
        if side == 'right':
            uf = SHIRT_FRONT_X[0] - frac * SLEEVE_W
            ub = SHIRT_BACK_X[1] + frac * SLEEVE_W
        else:
            uf = SHIRT_FRONT_X[1] + frac * SLEEVE_W
            ub = SHIRT_BACK_X[0] - frac * SLEEVE_W
        u[s], v[s] = np.where(front, uf, ub), vv
        detail[s] = np.where(frac > .87, 2, 0)                       # cuffs

    # Shorts: across both legs, waist to hem, front/back by the normal.
    s = labels == 'shorts'
    if s.any():
        P, N = pos[s], nrm[s]
        x0, x1 = np.percentile(P[:, 0], [.5, 99.5])
        z1, z0 = np.percentile(P[:, 2], [99.5, .5])
        fx = np.clip((P[:, 0] - x0) / max(x1 - x0, 1e-6), 0, 1)
        fz = np.clip((z1 - P[:, 2]) / max(z1 - z0, 1e-6), 0, 1)
        front = N[:, 1] <= 0
        uf = SHIRT_FRONT_X[0] + fx * (SHIRT_FRONT_X[1] - SHIRT_FRONT_X[0])
        ub = SHIRT_BACK_X[1] - fx * (SHIRT_BACK_X[1] - SHIRT_BACK_X[0])
        u[s], v[s] = np.where(front, uf, ub), SHORTS_Y[0] + fz * (SHORTS_Y[1] - SHORTS_Y[0])
        d = np.zeros(len(P), np.uint8)
        d[(fz < .07) | (fz > .94)] |= 8                               # waistband, hem
        # Outer side stripes: a narrow band where each leg's surface faces straight out.
        for sign in (1, -1):
            leg = P[:, 0] * sign > 0
            if leg.sum() < 10:
                continue
            cx, cy = np.median(P[leg, 0]), np.median(P[leg, 1])
            ang = np.degrees(np.arctan2((P[:, 0] - cx) * sign, -(P[:, 1] - cy)))
            d[leg & (np.abs(ang - 90) < 9)] |= 32
        detail[s] = d

    # Socks: around the shin, seam at the back.
    for side, rect in (('left', LEFT_SOCK_X), ('right', RIGHT_SOCK_X)):
        s = labels == 'sock_' + side
        if s.sum() < 10:
            continue
        P = pos[s]
        z1, z0 = np.percentile(P[:, 2], [99.5, .5])
        cx, cy = np.median(P[:, 0]), np.median(P[:, 1])
        theta = np.degrees(np.arctan2(P[:, 0] - cx, -(P[:, 1] - cy)))
        fu = (theta + 180) / 360
        fz = np.clip((z1 - P[:, 2]) / max(z1 - z0, 1e-6), 0, 1)
        u[s], v[s] = rect[0] + fu * (rect[1] - rect[0]), SOCK_Y[0] + fz * (SOCK_Y[1] - SOCK_Y[0])
        detail[s] = np.where(((fz > .04) & (fz < .09)) | ((fz > .13) & (fz < .18)), 16, 0)  # bands

    # Grow the mapped texels by a few pixels into uncovered gutters (mip/bilinear bleed).
    mapped = u >= 0
    for _ in range(4):
        grown_u, grown_v = u.copy(), v.copy()
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            su, sv = np.roll(u, (dy, dx), (0, 1)), np.roll(v, (dy, dx), (0, 1))
            fill = (grown_u < 0) & ~covered & (su >= 0)
            grown_u[fill], grown_v[fill] = su[fill], sv[fill]
            detail[fill] = np.roll(detail, (dy, dx), (0, 1))[fill]
        u, v = grown_u, grown_v

    # Fabric folds: the texture's luminance against its local mean (design edges excluded by
    # a gradient check, so a red/white stripe of the original does not ghost through).
    small = image.resize((size, size), Image.LANCZOS)
    lum = np.asarray(small.convert('L'), float) + 1
    # 2027.22: the local mean is taken over the garment texels only (mask-normalised blur): a
    # plain blur mixed in the background around every UV island and drew light/dark halos along
    # all the seams - streaks on the shirt in close-ups.
    fabric = (covered & (u >= 0)).astype(float)
    def blur(a, r):  # three box passes ~ a Gaussian of radius r (float, edge-clamped)
        k = max(1, int(round(r * .9)))
        out = a.astype(float)
        for axis in (0, 1):
            for _ in range(3):
                pad = np.pad(out, [(k + 1, k) if ax == axis else (0, 0) for ax in (0, 1)], mode='edge')
                c = np.cumsum(pad, axis=axis)
                hi = np.take(c, np.arange(2 * k + 1, 2 * k + 1 + out.shape[axis]), axis=axis)
                lo = np.take(c, np.arange(0, out.shape[axis]), axis=axis)
                out = (hi - lo) / (2 * k + 1)
        return out
    local = blur(lum * fabric, size / 85) / np.maximum(blur(fabric, size / 85), 1e-3)
    local = np.where(fabric > 0, local, lum)
    shade = np.clip(lum / np.maximum(local, 1), .72, 1.22)
    edges = np.asarray(small.convert('L').filter(ImageFilter.FIND_EDGES), float)
    shade = np.where(edges > 40, 1., shade)
    # Folds change the luminance by a few to ~18 %; more than that is a print of the source shirt
    # (names, numbers, stripes) and must not ghost through the new kit.
    print_mask = np.asarray(Image.fromarray((np.abs(shade - 1) > .17).astype(np.uint8) * 255)
                            .filter(ImageFilter.MaxFilter(5)), float) > 0
    shade = np.where(print_mask, 1., shade)
    # Folds only: a soft, garment-only smoothing (no 1-2 px grain, no seam bleed) and a gentle
    # range - a match shirt reads as clean fabric, not dirty cloth.
    shade = 1 + (shade - 1) * .85
    shade = np.where(fabric > 0, (blur((shade - 1) * fabric, 1.4) / np.maximum(blur(fabric, 1.4), 1e-3)) + 1, 1.)

    if identity:
        # The model's own UV is the club layout: sample the kit exactly there. The source
        # texture is a placeholder grid, not fabric, so it gives no folds.
        grid = (np.arange(size) + .5) / size * TEMPLATE
        # 2027.54: the whole sheet, so filtering at the island edges never meets the placeholder.
        mapped = np.ones((size, size), bool)
        u, v = np.where(mapped, grid[None, :], u), np.where(mapped, grid[:, None], v)
        shade = np.ones((size, size))
        detail = np.where(mapped, template_detail(u, v, tops), 0).astype(np.uint8)
    keep = u < 0
    U = np.where(keep, 65535, np.clip(u * 64, 0, 65534)).astype('<u2')
    V = np.where(keep, 65535, np.clip(v * 64, 0, 65534)).astype('<u2')
    S = np.clip(shade * 128, 0, 255).astype(np.uint8)
    out = model_dir / (Path(texture).stem + '.kitmap')
    rec = np.zeros((size, size), dtype=[('u', '<u2'), ('v', '<u2'), ('s', 'u1'), ('d', 'u1')])
    rec['u'], rec['v'], rec['s'], rec['d'] = U, V, S, np.where(keep, 0, detail)
    out.write_bytes(b'UFGKMAP2' + struct.pack('<II', size, size) + rec.tobytes())
    counts = {k: int((labels == k).sum()) for k in set(labels[covered])}
    return out, counts, (u, v, shade, keep)


def preview(maps, kit_path, out_path):
    kit = np.asarray(Image.open(kit_path).convert('RGB').resize((TEMPLATE, TEMPLATE)), float)
    tiles = []
    for u, v, shade, keep in maps:
        img = kit[np.clip(v, 0, TEMPLATE - 1).astype(int), np.clip(u, 0, TEMPLATE - 1).astype(int)]
        img = img * shade[..., None]
        img[keep] = 60
        tiles.append(Image.fromarray(img.clip(0, 255).astype(np.uint8)).resize((512, 512)))
    sheet = Image.new('RGB', (512 * len(tiles), 512))
    for i, t in enumerate(tiles):
        sheet.paste(t, (i * 512, 0))
    sheet.save(out_path)


def main():
    model_dir = Path(sys.argv[1])
    table = discover(model_dir)
    models = sys.argv[2:] or list(table)
    tops = template_tops()
    for model in models:
        for texture, fixed in table[model].items():
            out, counts, _ = build(model_dir, model, texture, fixed, tops)
            print(out.name, counts)


if __name__ == '__main__':
    main()
