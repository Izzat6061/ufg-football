#!/usr/bin/env python3
"""Converts the HighPSI Studios soccer ball (CC0 1.0, user-supplied pack
"soccer-ball-free-game-ready-pbr-3-lods") into the engine's ball: media/objects/balls/.

* LOD0 of HPS_SoccerBall.glb (1620 triangles; the old ball had 200), glTF Y-up -> engine Z-up;
* drawn 15 % larger than the real 22 cm ball so it reads on a phone screen (render only: the
  physics radius in ball.cpp is unchanged);
* base colour multiplied by the pack's ambient-occlusion map (the mobile shader has no AO slot).
Usage: ball_to_ase.py <HPS_SoccerBall.glb> <textures dir> <assets/media/objects/balls>
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-05.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from glbtool import GLB  # noqa: E402

VISUAL_SCALE = 1.15


def main(glb_path, textures, out_dir):
    g = GLB(glb_path)
    node = next(n for n in g.json['nodes'] if n.get('name') == 'SoccerBall_LOD0')
    prim = g.json['meshes'][node['mesh']]['primitives'][0]
    pos = g.accessor(prim['attributes']['POSITION']).astype(float)
    nrm = g.accessor(prim['attributes']['NORMAL']).astype(float)
    uv = g.accessor(prim['attributes']['TEXCOORD_0']).astype(float)
    tri = g.accessor(prim['indices']).reshape(-1, 3)
    pos -= (pos.max(0) + pos.min(0)) / 2  # origin at the centre (pack objects sit side by side)
    to_engine = lambda v: np.stack([v[:, 0], -v[:, 2], v[:, 1]], 1)
    pos, nrm = to_engine(pos) * VISUAL_SCALE, to_engine(nrm)
    out_dir = Path(out_dir)
    texture = 'media/objects/balls/ball_hps.jpg'
    base = Image.open(Path(textures) / 'T_SoccerBall_BC_4.png').convert('RGB')
    ao = Image.open(Path(textures) / 'T_SoccerBall_AO_1@channels=R.png').convert('L').resize(base.size)
    shaded = (np.asarray(base, float) * (.35 + .65 * np.asarray(ao, float)[..., None] / 255)).clip(0, 255)
    Image.fromarray(shaded.astype(np.uint8)).save(out_dir / 'ball_hps.jpg', quality=92)
    lines = ['*3DSMAX_ASCIIEXPORT\t200', '*COMMENT "UFG Football: HighPSI Studios soccer ball, CC0"',
             '*MATERIAL_LIST {', '\t*MATERIAL_COUNT 1', '\t*MATERIAL 0 {',
             '\t\t*MATERIAL_NAME "ball"', '\t\t*MATERIAL_CLASS "Standard"',
             '\t\t*MATERIAL_AMBIENT 0.5882\t0.5882\t0.5882', '\t\t*MATERIAL_DIFFUSE 0.5882\t0.5882\t0.5882',
             '\t\t*MATERIAL_SPECULAR 0.9000\t0.9000\t0.9000', '\t\t*MATERIAL_SHINE 0.1000',
             '\t\t*MATERIAL_SHINESTRENGTH 0.0500', '\t\t*MATERIAL_TRANSPARENCY 0.0000',
             '\t\t*MATERIAL_SELFILLUM 0.0000', '\t\t*MAP_DIFFUSE {', '\t\t\t*MAP_NAME "Map #1"',
             '\t\t\t*MAP_CLASS "Bitmap"', f'\t\t\t*BITMAP "{texture}"', '\t\t\t*UVW_U_OFFSET 0.0000',
             '\t\t\t*UVW_V_OFFSET 0.0000', '\t\t\t*UVW_U_TILING 1.0000', '\t\t\t*UVW_V_TILING 1.0000',
             '\t\t}', '\t}', '}', '*GEOMOBJECT {', '\t*NODE_NAME "ball"', '\t*NODE_TM {',
             '\t\t*NODE_NAME "ball"', '\t\t*TM_ROW0 1.0000\t0.0000\t0.0000', '\t\t*TM_ROW1 0.0000\t1.0000\t0.0000',
             '\t\t*TM_ROW2 0.0000\t0.0000\t1.0000', '\t\t*TM_ROW3 0.0000\t0.0000\t0.0000',
             '\t\t*TM_POS 0.0000\t0.0000\t0.0000', '\t\t*TM_SCALE 1.0000\t1.0000\t1.0000', '\t}',
             '\t*MESH {', '\t\t*TIMEVALUE 0', f'\t\t*MESH_NUMVERTEX {len(pos)}',
             f'\t\t*MESH_NUMFACES {len(tri)}', '\t\t*MESH_VERTEX_LIST {']
    lines += [f'\t\t\t*MESH_VERTEX {i}\t{p[0]:.6f}\t{p[1]:.6f}\t{p[2]:.6f}' for i, p in enumerate(pos)]
    lines += ['\t\t}', '\t\t*MESH_FACE_LIST {']
    lines += [f'\t\t\t*MESH_FACE {i}:    A: {a} B: {b} C: {c} AB: 1 BC: 1 CA: 1\t *MESH_SMOOTHING 1 \t*MESH_MTLID 0'
              for i, (a, b, c) in enumerate(tri)]
    lines += ['\t\t}', f'\t\t*MESH_NUMTVERTEX {len(uv)}', '\t\t*MESH_TVERTLIST {']
    lines += [f'\t\t\t*MESH_TVERT {i}\t{t[0]:.6f}\t{1 - t[1]:.6f}\t0.0000' for i, t in enumerate(uv)]
    lines += ['\t\t}', f'\t\t*MESH_NUMTVFACES {len(tri)}', '\t\t*MESH_TFACELIST {']
    lines += [f'\t\t\t*MESH_TFACE {i}\t{a}\t{b}\t{c}' for i, (a, b, c) in enumerate(tri)]
    lines += ['\t\t}', '\t\t*MESH_NORMALS {']
    for i, (a, b, c) in enumerate(tri):
        face = np.cross(pos[b] - pos[a], pos[c] - pos[a])
        face /= max(np.linalg.norm(face), 1e-12)
        lines.append(f'\t\t\t*MESH_FACENORMAL {i}\t{face[0]:.4f}\t{face[1]:.4f}\t{face[2]:.4f}')
        for v in (a, b, c):
            lines.append(f'\t\t\t\t*MESH_VERTEXNORMAL {v}\t{nrm[v][0]:.4f}\t{nrm[v][1]:.4f}\t{nrm[v][2]:.4f}')
    lines += ['\t\t}', '\t}', '\t*PROP_MOTIONBLUR 0', '\t*PROP_CASTSHADOW 1', '\t*PROP_RECVSHADOW 1',
              '\t*MATERIAL_REF 0', '}']
    (out_dir / 'hps.ase').write_text('\n'.join(lines) + '\n')
    (out_dir / 'generic.object').write_text(
        '<object>\n\n\t<geometry>\n\t\t<filename>hps.ase</filename>\n\t\t<name>generic ball</name>\n'
        '\t\t<position>0, 0, 0</position>\n\t\t<localmode>absolute</localmode>\n\t</geometry>\n\n</object>')
    print(f'ball: {len(tri)} triangles, radius {np.linalg.norm(pos, axis=1).max():.3f} m')


if __name__ == '__main__':
    main(*sys.argv[1:4])
