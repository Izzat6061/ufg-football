#!/usr/bin/env python3
"""Prepares the owner's squad players (2027.46: "Distinct3_Players_Android_CPP" - Marcus, Luka,
Amir; MakeHuman/MPFB bodies with a UE-style 53-joint rig, supplied by the owner; they replace
the owner's first set of four, "Squad_4Players_3D") as donor bodies for
project/tools/import_donor_players.js. They replace the old generic bodies (generic_mp - the
moustached man the referees also wore - generic_fp and the menu's hammaga) for every player
without a model of his own.

Per model:
  * the Blender export gives every material a generated name ("Player1_Marcus_Player1_..."),
    so the parts are recognised by what they are (canonical_materials);
  * the facial shape keys (92 morph targets per part, ~55 MB) are removed;
  * parts the phone does not need are dropped: teeth and tongue inside the closed mouth, the
    transparent cornea, the eyelash cards;
  * UE joint names -> the Mixamo names the importer expects;
  * the plain-colour shirt and shorts become club-kit garments ("uniform_shirt"/"uniform_shorts",
    a light knit texture the game recolours through a kit map); the skin below the knee becomes
    the socks (add_socks); the ankle boots stay as "trainers" for transplant_boots.py, which
    puts the game's football boots on;
  * gltfpack (meshoptimizer, MIT) simplifies to the donor budget, the skin is baked into the
    node pose, textures at most 1024 px.

Usage: prepare_squad.py <dir with Player1_Marcus.glb ...> <out dir> [gltfpack binary]
Writes <out>/squad_<name>.glb and <out>/models.json (preserveBodyShape) for the importer.
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-19.
"""
import io
import json
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from glbtool import GLB  # noqa: E402
from prepare_players import add_socks, bake_skin, downscale_images, drop_primitives  # noqa: E402

SOURCES = {'marcus': 'Player1_Marcus.glb', 'luka': 'Player2_Luka.glb', 'amir': 'Player3_Amir.glb'}
UE = {'Root': 'Root', 'pelvis': 'Hips', 'spine_01': 'Spine', 'spine_02': 'Spine1', 'spine_03': 'Spine2',
      'neck_01': 'Neck', 'head': 'Head'}
for side, word in (('l', 'Left'), ('r', 'Right')):
    UE.update({f'clavicle_{side}': f'{word}Shoulder', f'upperarm_{side}': f'{word}Arm',
               f'lowerarm_{side}': f'{word}ForeArm', f'hand_{side}': f'{word}Hand',
               f'thigh_{side}': f'{word}UpLeg', f'calf_{side}': f'{word}Leg',
               f'foot_{side}': f'{word}Foot', f'ball_{side}': f'{word}ToeBase'})
TRIANGLE_RATIO = .70  # ~36k triangles after the drops -> ~25k, like the other donor bodies
# The GLBs share one pale MakeHuman skin texture and grey hair/eyebrow textures; the colours of
# the owner's renders (Distinct3_Faces.png, Distinct3_Lineup.png) were set in Blender's shader
# and are not in the export. They are baked here as albedo colours (sRGB): dark brown, light and
# olive skin; Marcus and Amir black hair, Luka dark brown; eyebrows dark brown.
HAIR = {'marcus': (24, 20, 18), 'luka': (74, 48, 30), 'amir': (26, 21, 19)}
EYEBROWS = (52, 38, 30)
SKIN_TONES = {'marcus': (108, 72, 54), 'luka': (226, 190, 163), 'amir': (200, 152, 114)}
MATERIAL_ORDER = ('Skin', 'Cloth_shoes', 'Cloth_shorts', 'Cloth_tshirt', 'Eyebrow', 'Eyelash', 'Eye',
                  'Cornea', 'Hair', 'Teeth', 'Tongue')
EXPECTED_MATERIALS = ['Skin', 'Cloth_shoes', 'Cloth_shorts', 'Cloth_tshirt', 'Eyebrow', 'Eyelash',
                      'Eye', 'Eye', 'Cornea', 'Hair', 'Teeth', 'Tongue']  # + socks: material 12
# Known MakeHuman images (by size in bytes): the part that uses them.
KNOWN_IMAGES = {105336: 'Eyebrow', 118432: 'Eyelash', 97990: 'Eye'}


def canonical_materials(g):
    """Names every material by its part: Skin, Teeth, Tongue (from the export's suffix), Eyebrow,
    Eyelash, Eye (by their MakeHuman image), Hair (the large alpha image), Cornea (no image, no
    colour), and the three plain-colour clothes: Cloth_shoes (darkest), Cloth_shorts (lightest),
    Cloth_tshirt (the other)."""
    plain = []
    for m in g.json['materials']:
        name, pbr = m.get('name', ''), m.get('pbrMetallicRoughness', {})
        for suffix in ('Skin', 'Teeth', 'Tongue'):
            if name.endswith('_' + suffix) or name == suffix:
                m['name'] = suffix
                break
        else:
            if 'baseColorTexture' in pbr:
                index = g.json['textures'][pbr['baseColorTexture']['index']]['source']
                size = len(g.image_bytes(index))
                m['name'] = KNOWN_IMAGES.get(size, 'Hair' if size > 300000 else 'Eye')
            elif 'baseColorFactor' in pbr:
                plain.append(m)
            else:
                m['name'] = 'Cornea'
    if len(plain) != 3:
        raise SystemExit(f'expected shoes, shorts and shirt, found {len(plain)} plain materials')
    light = lambda m: sum(m['pbrMetallicRoughness']['baseColorFactor'][:3])
    plain.sort(key=light)
    for m, part in zip(plain, ('Cloth_shoes', 'Cloth_tshirt', 'Cloth_shorts')):
        m['name'] = part
    # One material order for every body (the export's differs per file): the image names the
    # importer writes (donor_squad_<name>_{kit,skin}_<index>) then line up across the bodies, as
    # transplant_boots.py, share_squad_textures.py and kit_mapping.py expect.
    order = {n: i for i, n in enumerate(MATERIAL_ORDER)}
    mats = g.json['materials']
    new = sorted(range(len(mats)), key=lambda i: (order.get(mats[i]['name'], 99), i))
    if [mats[i]['name'] for i in new] != EXPECTED_MATERIALS:
        raise SystemExit(f'unexpected parts: {[mats[i]["name"] for i in new]}')
    where = {old: k for k, old in enumerate(new)}
    g.json['materials'] = [mats[i] for i in new]
    for mesh in g.json['meshes']:
        for p in mesh['primitives']:
            p['material'] = where[p.get('material', 0)]
    return [m['name'] for m in g.json['materials']]


def strip_morph_targets(g):
    for mesh in g.json['meshes']:
        mesh.pop('weights', None)
        mesh.get('extras', {}).pop('targetNames', None)
        for p in mesh['primitives']:
            p.pop('targets', None)
    prune_accessors(g)


def prune_accessors(g):
    """Drops accessors nothing refers to (glbtool.save then drops their buffer views)."""
    used = set()
    for mesh in g.json['meshes']:
        for p in mesh['primitives']:
            used.update(p['attributes'].values())
            if 'indices' in p:
                used.add(p['indices'])
    for skin in g.json.get('skins', []):
        if 'inverseBindMatrices' in skin:
            used.add(skin['inverseBindMatrices'])
    for anim in g.json.get('animations', []):
        for s in anim['samplers']:
            used.update((s['input'], s['output']))
    remap, kept = {}, []
    for i, a in enumerate(g.json['accessors']):
        if i in used:
            remap[i] = len(kept)
            kept.append(a)
    g.json['accessors'] = kept
    for mesh in g.json['meshes']:
        for p in mesh['primitives']:
            p['attributes'] = {k: remap[v] for k, v in p['attributes'].items()}
            if 'indices' in p:
                p['indices'] = remap[p['indices']]
    for skin in g.json.get('skins', []):
        if 'inverseBindMatrices' in skin:
            skin['inverseBindMatrices'] = remap[skin['inverseBindMatrices']]
    for anim in g.json.get('animations', []):
        for s in anim['samplers']:
            s['input'], s['output'] = remap[s['input']], remap[s['output']]


def knit_texture(seed, size=1024, base=226):
    """A light, even knit (the club kit replaces the colour; this only gives the fabric grain)."""
    rng = np.random.default_rng(seed)
    knit = base + rng.normal(0, 3.5, (size, size))
    knit[::4, :] -= 4  # fine rib lines
    out = io.BytesIO()
    Image.fromarray(np.repeat(knit.clip(0, 255)[..., None], 3, 2).astype(np.uint8)).save(out, 'PNG')
    return out.getvalue()


def make_garment(g, material_name, new_name, seed):
    for m in g.json['materials']:
        if m.get('name') != material_name:
            continue
        g.json['images'].append({'bufferView': g.add_view(knit_texture(seed)), 'mimeType': 'image/png'})
        g.json['textures'].append({'source': len(g.json['images']) - 1})
        m['name'] = new_name
        m['pbrMetallicRoughness'] = {'baseColorTexture': {'index': len(g.json['textures']) - 1},
                                     'metallicFactor': 0}
        m.pop('normalTexture', None)
        return
    raise SystemExit(f'material {material_name} not found')


def tint_skin(g, tone):
    """Multiplies the skin texture (linear light) so the torso reads as the given albedo."""
    lin = lambda c: (np.asarray(c, float) / 255) ** 2.2
    for m in g.json['materials']:
        if m.get('name') != 'Skin':
            continue
        index = g.json['textures'][m['pbrMetallicRoughness']['baseColorTexture']['index']]['source']
        img = np.asarray(Image.open(io.BytesIO(g.image_bytes(index))).convert('RGB'), float)
        h, w = img.shape[:2]
        torso = img[int(h * .26):int(h * .36), int(w * .32):int(w * .42)].reshape(-1, 3)
        gain = lin(tone) / lin(np.median(torso, 0))
        out = ((lin(img) * gain).clip(0, 1) ** (1 / 2.2) * 255).round().astype(np.uint8)
        buf = io.BytesIO()
        Image.fromarray(out).save(buf, 'JPEG', quality=90)
        g.replace_image(index, buf.getvalue(), 'image/jpeg')
        return gain
    raise SystemExit('Skin material not found')


def hide_covered_skin(g, garments=('uniform_shirt', 'uniform_shorts')):
    """MakeHuman keeps the whole body under the clothes. On the game's 13-joint skin the body
    and the shirt bend a little differently, so skin poked through at the shoulders. Skin
    triangles whose three corners lie right under a garment (the garment surface within 6 cm
    along the vertex normal, at most 2 cm to the side) are removed, except a 7 cm band under
    the garments' open edges - also ~40 % of the body's
    triangles less to draw. Small islands left under the garments (bits of chest and shoulder
    a little further from the shirt) are removed too: only pieces of 300+ triangles stay (head
    and neck, arms, lower legs)."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    from scipy.spatial import cKDTree
    names = [m.get('name') for m in g.json['materials']]
    samples = []
    w = np.array([(a, b, 1 - a - b) for a in np.linspace(0, 1, 5) for b in np.linspace(0, 1, 5)
                  if a + b <= 1 + 1e-9])
    for mesh in g.json['meshes']:
        for p in mesh['primitives']:
            if names[p.get('material', 0)] in garments:
                pos = g.accessor(p['attributes']['POSITION']).astype(float)
                tri = pos[g.accessor(p['indices']).reshape(-1, 3)]
                samples.append(np.einsum('kj,tjc->tkc', w, tri).reshape(-1, 3))
    tree = cKDTree(np.concatenate(samples))
    # The garments' open edges (collar, sleeve ends, hems): the skin within 7 cm of them stays,
    # or the pitch shows through the gap between collar and neck (seen in the 2027.46 preview).
    rims = []
    for mesh in g.json['meshes']:
        for p in mesh['primitives']:
            if names[p.get('material', 0)] in garments:
                pos = g.accessor(p['attributes']['POSITION']).astype(float)
                _, weld = np.unique(pos.round(5), axis=0, return_inverse=True)
                weld = weld.reshape(-1)
                tri = weld[g.accessor(p['indices']).reshape(-1, 3)]
                edges = np.sort(np.concatenate([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]]), 1)
                unique, count = np.unique(edges, axis=0, return_counts=True)
                first = np.zeros(weld.max() + 1, int)
                first[weld] = np.arange(len(weld))
                ends = pos[first[unique[count == 1]]]
                rims.append(np.concatenate([ends[:, 0] * (1 - t) + ends[:, 1] * t for t in np.linspace(0, 1, 6)]))
    rim = cKDTree(np.concatenate(rims))
    removed = 0
    for mesh in g.json['meshes']:
        for p in mesh['primitives']:
            if names[p.get('material', 0)] != 'Skin':
                continue
            pos = g.accessor(p['attributes']['POSITION']).astype(float)
            nrm = g.accessor(p['attributes']['NORMAL']).astype(float)
            nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9)
            hidden = np.zeros(len(pos), bool)
            garment = tree.data
            for i, near in enumerate(tree.query_ball_point(pos, .08)):
                if not near:
                    continue
                d = garment[near] - pos[i]
                along = d @ nrm[i]
                lateral = np.linalg.norm(d - along[:, None] * nrm[i], axis=1)
                hidden[i] = bool(((along > -.003) & (lateral < .02)).any())
            hidden &= rim.query(pos)[0] > .07
            tri = g.accessor(p['indices']).reshape(-1, 3)
            gone = hidden[tri].all(1)
            # Connected pieces of what is left (triangles sharing a vertex position).
            keep = np.flatnonzero(~gone)
            _, weld = np.unique(pos.round(5), axis=0, return_inverse=True)
            corners = weld.reshape(-1)[tri[keep]] if weld.ndim else weld[tri[keep]]
            n = len(keep)
            rows = np.repeat(np.arange(n), 3)
            graph = coo_matrix((np.ones(3 * n), (rows, n + corners.reshape(-1))), shape=(n + len(pos), n + len(pos)))
            _, label = connected_components(graph, directed=False)
            size = np.bincount(label[:n])
            gone[keep[size[label[:n]] < 300]] = True
            removed += int(gone.sum())
            p['indices'] = g.add_indices(tri[~gone].reshape(-1))
    return removed


def tint_texture(g, material_test, colour):
    """Hair and eyebrows are grey in the export (their colour was a Blender shader value): the
    texture is multiplied (linear light) so its opaque texels' median becomes the colour."""
    lin = lambda c: (np.asarray(c, float) / 255) ** 2.2
    done = set()
    for m in g.json['materials']:
        if not material_test(m.get('name', '')):
            continue
        index = g.json['textures'][m['pbrMetallicRoughness']['baseColorTexture']['index']]['source']
        if index in done:
            continue
        done.add(index)
        img = Image.open(io.BytesIO(g.image_bytes(index))).convert('RGBA')
        a = np.asarray(img, float)
        opaque = a[..., 3] > 128
        gain = lin(colour) / lin(np.median(a[opaque][:, :3], 0))
        a[..., :3] = (lin(a[..., :3]) * gain).clip(0, 1) ** (1 / 2.2) * 255
        buf = io.BytesIO()
        Image.fromarray(a.round().astype(np.uint8), 'RGBA').save(buf, 'PNG', optimize=True)
        g.replace_image(index, buf.getvalue(), 'image/png')


def triangles(g):
    return sum(g.json['accessors'][p['indices']]['count'] // 3
               for mesh in g.json['meshes'] for p in mesh['primitives'])


def main(src_dir, out, gltfpack='gltfpack'):
    src_dir, out = Path(src_dir), Path(out)
    out.mkdir(parents=True, exist_ok=True)
    report, models = {}, {}
    for name, file in SOURCES.items():
        g = GLB(src_dir / file)
        parts = canonical_materials(g)
        strip_morph_targets(g)
        drop_primitives(g, r'^(Teeth|Tongue|Cornea|Eyelash)$')
        prune_accessors(g)
        for i in g.json['skins'][0]['joints']:
            node = g.json['nodes'][i]
            node['name'] = UE.get(node.get('name', ''), node.get('name', ''))
        make_garment(g, 'Cloth_tshirt', 'uniform_shirt', 11)
        make_garment(g, 'Cloth_shorts', 'uniform_shorts', 12)
        for m in g.json['materials']:
            if m.get('name') == 'Cloth_shoes':
                m['name'] = 'squad_trainers'  # replaced by football boots (transplant_boots.py)
        clean = out / f'{name}_clean.glb'
        g.save(clean)
        packed = out / f'{name}_lo.glb'
        subprocess.run([gltfpack, '-i', str(clean), '-o', str(packed), '-si', str(TRIANGLE_RATIO),
                        '-noq', '-kn', '-km'], check=True, capture_output=True)
        g = GLB(packed)
        bake_skin(g)
        report[name] = {'parts': parts, 'hidden_skin_triangles': hide_covered_skin(g)}
        # Below the knee the bare leg becomes the sock (the body is one primitive: 26% of height).
        report[name]['sock_triangles'] = add_socks(g, 'Skin', knee=.26)
        # add_socks' knit is 256 px; the socks reuse the skin UVs (a small corner of the atlas),
        # so the kit map would get only ~900 texels per sock - give them the 1024 knit.
        socks = next(m for m in g.json['materials'] if m.get('name') == 'uniform_socks')
        g.replace_image(g.json['textures'][socks['pbrMetallicRoughness']['baseColorTexture']['index']]
                        ['source'], knit_texture(13), 'image/png')
        downscale_images(g, 1024)
        report[name]['skin_gain'] = tint_skin(g, SKIN_TONES[name]).round(3).tolist()
        tint_texture(g, lambda n: n.startswith('Hair'), HAIR[name])
        tint_texture(g, lambda n: n == 'Eyebrow', EYEBROWS)
        result = out / f'squad_{name}.glb'
        g.save(result)
        report[name]['triangles'] = triangles(g)
        report[name]['bytes'] = result.stat().st_size
        models[f'squad_{name}'] = {'file': str(result), 'preserveBodyShape': True}
    (out / 'models.json').write_text(json.dumps(models, indent=2))
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main(*sys.argv[1:4])
