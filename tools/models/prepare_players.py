#!/usr/bin/env python3
"""Prepares the user-supplied Sketchfab player GLBs for tools/../project/tools/import_donor_players.js.

For every model:
  * gltfpack (meshoptimizer, MIT) simplifies the skinned mesh to the game's budget (~25k
    triangles per player, like the existing donor bodies), keeping skin weights and UVs;
  * joint names are mapped to the Mixamo names the importer expects (Sketchfab adds "_NN"
    suffixes, Reallusion CC3 uses CC_Base_*);
  * garment materials get names containing "uniform"/"shirt", so the game recolours them with
    the club colours (shading and folds are kept from the texture);
  * parts the mobile shader cannot draw well are dropped (CC3 tongue/teeth inside the closed
    mouth, transparent corneas);
  * textures larger than the budget are downscaled.

football_player has one baked 4k atlas for everything; its triangles are split into a garment
material and a skin material by the colour under each triangle (skin = warm hue, hair = dark).

Usage: prepare_players.py <football_player.glb> <man_player.glb> <neymar.glb> <out dir>
Writes <out>/generic_fp.glb, generic_mp.glb, neymar.glb and models.json for the importer.
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-05.
"""
import io
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from glbtool import GLB  # noqa: E402

CC3 = {'Hip': 'Hips', 'Waist': 'Spine', 'Spine01': 'Spine1', 'Spine02': 'Spine2',
       'NeckTwist01': 'Neck', 'NeckTwist02': 'Neck1', 'Head': 'Head',
       'L_Clavicle': 'LeftShoulder', 'L_Upperarm': 'LeftArm', 'L_Forearm': 'LeftForeArm',
       'L_Hand': 'LeftHand', 'R_Clavicle': 'RightShoulder', 'R_Upperarm': 'RightArm',
       'R_Forearm': 'RightForeArm', 'R_Hand': 'RightHand', 'L_Thigh': 'LeftUpLeg',
       'L_Calf': 'LeftLeg', 'L_Foot': 'LeftFoot', 'L_ToeBase': 'LeftToeBase',
       'R_Thigh': 'RightUpLeg', 'R_Calf': 'RightLeg', 'R_Foot': 'RightFoot',
       'R_ToeBase': 'RightToeBase'}


def gltfpack(src, dst, ratio):
    if ratio >= 1:
        shutil.copy(src, dst)
        return
    subprocess.run(['npx', '-y', 'gltfpack@1.3.0', '-i', str(src), '-o', str(dst), '-si', str(ratio),
                    '-noq', '-kn', '-km'], check=True, capture_output=True)


def strip_suffix(name):
    name = re.sub(r'^mixamorig:?', '', name)
    return re.sub(r'_\d+$', '', name)


def rename_joints(g, mapping):
    for i in g.json['skins'][0]['joints']:
        node = g.json['nodes'][i]
        node['name'] = mapping(node.get('name', ''))


def downscale_images(g, limit, jpeg=True):
    for i in range(len(g.json.get('images', []))):
        img = Image.open(io.BytesIO(g.image_bytes(i)))
        if max(img.size) <= limit and img.mode != 'P':
            continue
        if max(img.size) > limit:
            img = img.resize((limit * img.size[0] // max(img.size), limit * img.size[1] // max(img.size)),
                             Image.LANCZOS)
        out = io.BytesIO()
        if 'A' in img.mode or img.mode == 'P':
            img.convert('RGBA').save(out, 'PNG', optimize=True)
            g.replace_image(i, out.getvalue(), 'image/png')
        elif jpeg:
            img.convert('RGB').save(out, 'JPEG', quality=90)
            g.replace_image(i, out.getvalue(), 'image/jpeg')


def drop_primitives(g, material_pattern):
    pattern = re.compile(material_pattern)
    for mesh in g.json['meshes']:
        mesh['primitives'] = [p for p in mesh['primitives']
                              if not pattern.search(g.json['materials'][p.get('material', 0)].get('name', ''))]
    # Nodes whose mesh lost every primitive are detached from the mesh.
    for node in g.json['nodes']:
        if 'mesh' in node and not g.json['meshes'][node['mesh']]['primitives']:
            del node['mesh']
            node.pop('skin', None)


def split_atlas(g):
    """football_player: one material/atlas for kit, skin and hair -> garment + skin materials."""
    img = np.asarray(Image.open(io.BytesIO(g.image_bytes(0))).convert('RGB'), float)
    h, w, _ = img.shape
    r, gg, b = img[..., 0], img[..., 1], img[..., 2]
    ratio = gg / np.maximum(r, 1)
    skin = (r > gg) & (gg > b) & (ratio > .5) & (ratio < .93) & ((r - b) / np.maximum(r, 1) > .1) & (r > 70)
    # Hair, boots' dark parts: keep the original colour. Dark red is the socks' fold shading
    # (kit fabric), not hair: it stays with the garment (2027.17).
    dark = ((.3 * r + .59 * gg + .11 * b) < 55) & ~((r > 1.6 * gg) & (r > 60))
    keep = skin | dark
    garment_material = dict(g.json['materials'][0])
    garment_material['name'] = 'uniform_atlas'
    g.json['materials'][0]['name'] = 'skin_atlas'
    g.json['materials'].append(garment_material)
    garment_index = len(g.json['materials']) - 1
    stats = [0, 0]
    for mesh in g.json['meshes']:
        new = []
        for p in mesh['primitives']:
            uv = g.accessor(p['attributes']['TEXCOORD_0'])
            tri = g.accessor(p['indices']).reshape(-1, 3)
            samples = [uv[tri[:, k]] for k in range(3)] + [uv[tri].mean(axis=1)]
            votes = np.zeros(len(tri))
            for s in samples:
                x = np.clip((s[:, 0] % 1) * w, 0, w - 1).astype(int)
                y = np.clip((s[:, 1] % 1) * h, 0, h - 1).astype(int)
                votes += keep[y, x]
            is_skin = votes >= 2
            stats[0] += int(is_skin.sum())
            stats[1] += int((~is_skin).sum())
            for mask, material in ((is_skin, p.get('material', 0)), (~is_skin, garment_index)):
                if mask.any():
                    q = {k: v for k, v in p.items() if k != 'indices'}
                    q['indices'] = g.add_indices(tri[mask].reshape(-1))
                    q['material'] = material
                    new.append(q)
        mesh['primitives'] = new
    return {'skin_triangles': stats[0], 'garment_triangles': stats[1]}


def _trs(n):
    if 'matrix' in n:
        return np.array(n['matrix'], float).reshape(4, 4).T
    x, y, z, w = n.get('rotation', [0, 0, 0, 1])
    sx, sy, sz = n.get('scale', [1, 1, 1])
    m = np.eye(4)
    m[:3, :3] = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                          [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                          [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]) @ np.diag([sx, sy, sz])
    m[:3, 3] = n.get('translation', [0, 0, 0])
    return m


def bake_skin(g):
    """Puts every skinned vertex where its joints place it in the file's node pose (glTF:
    sum_i w_i * jointWorld_i * inverseBind_i * v) and makes the mesh node an identity root.
    The importer reads joint positions from the nodes and vertices through the mesh node, which
    only agree for files exported that way; Sketchfab files put a root rotation/scale or another
    unit into the inverse bind matrices (bodies came out lying, 11 m long, or in centimetres)."""
    nodes = g.json['nodes']
    parent = {c: i for i, n in enumerate(nodes) for c in n.get('children', [])}
    cache = {}

    def world(i):
        if i not in cache:
            cache[i] = (world(parent[i]) if i in parent else np.eye(4)) @ _trs(nodes[i])
        return cache[i]
    for ni, node in enumerate(nodes):
        if 'mesh' not in node or 'skin' not in node:
            continue
        skin = g.json['skins'][node['skin']]
        ibm = g.accessor(skin['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1)
        palette = np.array([world(j) @ ibm[k] for k, j in enumerate(skin['joints'])])
        baked = {}  # primitives split from one (split_atlas) share their vertex accessors
        for prim in g.json['meshes'][node['mesh']]['primitives']:
            attrs = prim['attributes']
            key = (attrs['POSITION'], attrs['NORMAL'])
            if key in baked:
                attrs['POSITION'], attrs['NORMAL'] = baked[key]
                continue
            if id(attrs) in baked:
                continue
            pos = g.accessor(attrs['POSITION']).astype(float)
            nrm = g.accessor(attrs['NORMAL']).astype(float)
            joints = g.accessor(attrs['JOINTS_0']).astype(int)
            weights = g.accessor(attrs['WEIGHTS_0']).astype(float)
            if g.json['accessors'][attrs['WEIGHTS_0']]['componentType'] != 5126:
                weights /= np.maximum(weights.sum(1, keepdims=True), 1e-9)
            mats = np.einsum('vk,vkab->vab', weights, palette[joints])
            p4 = np.concatenate([pos, np.ones((len(pos), 1))], 1)
            new_pos = np.einsum('vab,vb->va', mats, p4)[:, :3]
            new_nrm = np.einsum('vab,vb->va', mats[:, :3, :3], nrm)
            new_nrm /= np.maximum(np.linalg.norm(new_nrm, axis=1, keepdims=True), 1e-9)
            original = key
            for attribute, data in (('POSITION', new_pos), ('NORMAL', new_nrm)):
                view = g.add_view(np.asarray(data, np.float32).tobytes(), 34962)
                acc = {'bufferView': view, 'componentType': 5126, 'count': len(data), 'type': 'VEC3'}
                if attribute == 'POSITION':
                    acc['min'] = data.min(0).tolist()
                    acc['max'] = data.max(0).tolist()
                g.json['accessors'].append(acc)
                attrs[attribute] = len(g.json['accessors']) - 1
            baked[original] = (attrs['POSITION'], attrs['NORMAL'])
            baked[id(attrs)] = True
        # Identity root: world(mesh node) == I, so importer vertices == baked positions.
        for n in ('matrix', 'translation', 'rotation', 'scale'):
            node.pop(n, None)
        if ni in parent:
            nodes[parent[ni]]['children'].remove(ni)
            g.json['scenes'][g.json.get('scene', 0)]['nodes'].append(ni)


def add_socks(g, material_name='Std_Skin_Leg', knee=.47):
    """man_player has bare shins: the leg skin below the knee becomes a sock garment (a plain
    knit texture, recoloured with the club colour in game like the shirt and shorts)."""
    rng = np.random.default_rng(7)
    knit = (215 + rng.normal(0, 6, (256, 256))).clip(0, 255)
    knit[::4, :] *= .93  # fine rib lines
    out = io.BytesIO()
    Image.fromarray(np.repeat(knit[..., None], 3, 2).astype(np.uint8)).save(out, 'PNG')
    g.json['images'].append({'bufferView': g.add_view(out.getvalue()), 'mimeType': 'image/png'})
    g.json['textures'].append({'source': len(g.json['images']) - 1})
    g.json['materials'].append({'name': 'uniform_socks', 'pbrMetallicRoughness': {
        'baseColorTexture': {'index': len(g.json['textures']) - 1}, 'metallicFactor': 0}})
    socks = len(g.json['materials']) - 1
    names = [m.get('name') for m in g.json['materials']]
    moved = 0
    for mesh in g.json['meshes']:
        new = []
        for p in mesh['primitives']:
            if names[p.get('material', 0)] != material_name:
                new.append(p)
                continue
            pos = g.accessor(p['attributes']['POSITION'])
            tri = g.accessor(p['indices']).reshape(-1, 3)
            height = pos[:, 1].max() - pos[:, 1].min()
            low = pos[tri][:, :, 1].mean(1) - pos[:, 1].min() < knee * height
            moved += int(low.sum())
            for mask, material in ((~low, p.get('material', 0)), (low, socks)):
                if mask.any():
                    q = {k: v for k, v in p.items() if k != 'indices'}
                    q['indices'] = g.add_indices(tri[mask].reshape(-1))
                    q['material'] = material
                    new.append(q)
        mesh['primitives'] = new
    return moved


def split_boots(g, fraction=.075):
    """football_player: the boots become their own material (same atlas image), so the game can
    give players different boot colourways without touching the kit or the skin (2027.17)."""
    first = g.json['materials'][0]
    g.json['materials'].append({**{k: v for k, v in first.items() if k != 'name'}, 'name': 'boots'})
    boots = len(g.json['materials']) - 1
    moved = 0
    for mesh in g.json['meshes']:
        new = []
        for p in mesh['primitives']:
            pos = g.accessor(p['attributes']['POSITION'])
            tri = g.accessor(p['indices']).reshape(-1, 3)
            height = pos[:, 1].max() - pos[:, 1].min()
            low = pos[tri][:, :, 1].max(1) - pos[:, 1].min() < fraction * height
            moved += int(low.sum())
            for mask, material in ((~low, p.get('material', 0)), (low, boots)):
                if mask.any():
                    q = {k: v for k, v in p.items() if k != 'indices'}
                    q['indices'] = g.add_indices(tri[mask].reshape(-1))
                    q['material'] = material
                    new.append(q)
        mesh['primitives'] = new
    return moved


def debrand_neymar(g):
    """2027.21: no third-party marks in the shipped textures - the PSG print (club crest, sponsor,
    kit maker) becomes neutral fabric with its folds, the boot swooshes and lettering are painted
    out (tools/models/debrand.py). Idempotent."""
    from debrand import boot_marks_neymar, debrand_boots, neutral_fabric
    for m in g.json['materials']:
        name = m.get('name')
        if name not in ('uniform_shirt', 'Material__105'):
            continue
        tex = g.json['textures'][m['pbrMetallicRoughness']['baseColorTexture']['index']]['source']
        img = Image.open(io.BytesIO(g.image_bytes(tex))).convert('RGB')
        if name == 'uniform_shirt':
            img = neutral_fabric(img)
        else:
            img, _ = debrand_boots(img, boot_marks_neymar)
        buf = io.BytesIO()
        img.save(buf, 'PNG', optimize=True)
        g.replace_image(tex, buf.getvalue(), 'image/png')


def triangles(g):
    return sum(g.json['accessors'][p['indices']]['count'] // 3 for m in g.json['meshes']
               for p in m['primitives'])


def main(fp_src, mp_src, ney_src, out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    report = {}

    # football_player: 186k triangles -> ~24k, 4k atlas -> 2k, kit/skin split.
    gltfpack(fp_src, out / 'fp_lo.glb', .13)
    g = GLB(out / 'fp_lo.glb')
    order = {'Spine02': 'Spine', 'Spine01': 'Spine1', 'Spine': 'Spine2', 'neck': 'Neck'}
    rename_joints(g, lambda n: order.get(strip_suffix(n), strip_suffix(n)))
    report['generic_fp'] = split_atlas(g)
    bake_skin(g)
    report['generic_fp']['boot_triangles'] = split_boots(g)
    downscale_images(g, 2048)
    g.save(out / 'generic_fp.glb')
    report['generic_fp']['triangles'] = triangles(g)

    # man_player (Reallusion CC3): drop mouth interior/corneas, simplify the hair cards.
    g = GLB(mp_src)
    drop_primitives(g, r'Tongue|Teeth|Cornea')
    for m in g.json['materials']:
        if m.get('name') == 'Classic_Shorts':
            m['name'] = 'uniform_shorts'
    rename_joints(g, lambda n: CC3.get(re.sub(r'^CC_Base_', '', strip_suffix(n)), strip_suffix(n)))
    g.save(out / 'mp_clean.glb')
    gltfpack(out / 'mp_clean.glb', out / 'mp_lo.glb', .62)
    g = GLB(out / 'mp_lo.glb')
    bake_skin(g)
    report['mp_sock_triangles'] = add_socks(g)
    downscale_images(g, 512)
    g.save(out / 'generic_mp.glb')
    report['generic_mp'] = {'triangles': triangles(g)}

    # Neymar: Mixamo rig; the PSG shirt becomes the club kit, so he wears his club's colours.
    g = GLB(ney_src)
    rename_joints(g, strip_suffix)
    for m in g.json['materials']:
        if m.get('name') == 'Material__54':
            m['name'] = 'uniform_shirt'
    debrand_neymar(g)
    bake_skin(g)
    downscale_images(g, 1024)
    g.save(out / 'neymar.glb')
    report['neymar'] = {'triangles': triangles(g)}

    (out / 'models.json').write_text(json.dumps({
        name: {'file': str(out / f'{name}.glb')} for name in ('generic_fp', 'generic_mp', 'neymar')},
        indent=2))
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main(*sys.argv[1:5])
