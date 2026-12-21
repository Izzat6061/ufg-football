#!/usr/bin/env python3
"""Prepares the "cr7 3d free no money 3d model #free + animation" GLB (Sketchfab, CC BY 4.0,
by Ltti....................Ttg) as the game's Ronaldo body (2027.21, replaces ronaldo_v14).

Like neymar in prepare_players.py: Mixamo joint names without Sketchfab suffixes, the kit
material named "uniform_shirt" (the game dresses it in the club kit through a kit map), the
skin baked into the node pose, textures at 1024.
Third-party marks are not shipped: the kit texture becomes neutral fabric (its own fold shading,
prints removed) and the boot logos and lettering are painted out with the surrounding knit.

Usage: prepare_cr7.py <cr7.glb> <out dir>   ->  <out>/ronaldo.glb
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-10.
"""
import io
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from glbtool import GLB  # noqa: E402
from prepare_players import bake_skin, downscale_images, rename_joints, strip_suffix  # noqa: E402
from debrand import debrand_boots, neutral_fabric  # noqa: E402

KIT, BOOTS = 'Material__202', 'Material__252'


def main(src, out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    g = GLB(src)
    rename_joints(g, strip_suffix)
    report = {}
    for m in g.json['materials']:
        if m.get('name') not in (KIT, BOOTS):
            continue
        tex = g.json['textures'][m['pbrMetallicRoughness']['baseColorTexture']['index']]['source']
        img = Image.open(io.BytesIO(g.image_bytes(tex))).convert('RGB')
        if max(img.size) > 1024:
            img = img.resize((1024 * img.size[0] // max(img.size), 1024 * img.size[1] // max(img.size)),
                             Image.LANCZOS)
        if m['name'] == KIT:
            m['name'] = 'uniform_shirt'
            img = neutral_fabric(img)
        else:
            m['name'] = 'boots'
            img, report['boot_logo_pixels'] = debrand_boots(img)
        buf = io.BytesIO()
        img.save(buf, 'PNG', optimize=True)
        g.replace_image(tex, buf.getvalue(), 'image/png')
    bake_skin(g)
    downscale_images(g, 1024)
    g.save(out / 'ronaldo.glb')
    print(report)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
