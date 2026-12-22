#!/usr/bin/env python3
"""UFG Football 2027 (2027.44): the assistant referees' flag - our own asset, no third-party data.

Writes media/objects/officials/flag.ase (3ds Max ASCII, the format of yellowcard.ase) and flag.png
(red/yellow quarters like the flags used in FIFA/UEFA matches, a black handle strip).

Model space is the referee's elbow frame used for the cards (Officials::Put): the forearm runs along
-z, so the handle starts in the fist (z = +0.05) and runs on along -z; the cloth (40 x 30 cm, a 10 x 5 grid) hangs
at the far end beside the handle (+x). Arm down, the flag points at the ground along the leg; with
the arm raised (card animation) it stands above the head.

Usage: make_linesman_flag.py <assets/media/objects/officials dir>
"""
import sys
from pathlib import Path

from PIL import Image


def box(x0, x1, y0, y1, z0, z1, u0, u1, v0, v1):
    """8 vertices, 12 faces (two per side), per-face normals and one UV rectangle for every side."""
    v = [(x, y, z) for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)]
    # index = zi*4 + yi*2 + xi
    sides = [  # (quad indices counter-clockwise seen from outside, normal)
        ((0, 2, 3, 1), (0, 0, -1)), ((4, 5, 7, 6), (0, 0, 1)),
        ((0, 1, 5, 4), (0, -1, 0)), ((2, 6, 7, 3), (0, 1, 0)),
        ((0, 4, 6, 2), (-1, 0, 0)), ((1, 3, 7, 5), (1, 0, 0)),
    ]
    faces = []
    for quad, n in sides:
        a, b, c, d = quad
        faces.append(((a, b, c), n))
        faces.append(((c, d, a), n))
    uv = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
    return v, faces, uv


def cloth_mesh(nx=10, nz=5, half=0.0015):
    """2027.53: the cloth as a grid (both sides, own vertices and normals) so the game can wave it;
    the first column of vertices is on the stick and never moves (onthepitch/linesmanflag.hpp)."""
    x0, x1, z0, z1, u0, u1, v0, v1 = 0.009, 0.409, -0.52, -0.22, 0.27, 0.98, 0.02, 0.98
    verts, uvs, faces, tfaces = [], [], [], []
    for side in (1, -1):
        base = len(verts)
        for j in range(nz + 1):
            for i in range(nx + 1):
                a, b = i / nx, j / nz
                verts.append((x0 + (x1 - x0) * a, side * half, z0 + (z1 - z0) * b))
                uvs.append((u0 + (u1 - u0) * a, v0 + (v1 - v0) * b))
        for j in range(nz):
            for i in range(nx):
                p = base + j * (nx + 1) + i
                q = (p, p + 1, p + nx + 2, p + nx + 1)
                for t in ((q[0], q[1], q[2]), (q[2], q[3], q[0])):
                    faces.append((t if side < 0 else t[::-1], (0, side, 0)))
    return verts, faces, uvs


def write_ase(path: Path, parts):
    verts, faces, tverts, tfaces, normals = [], [], [], [], []
    for pv, pf, puv in parts:
        base, tbase = len(verts), len(tverts)
        verts += pv
        tverts += puv
        for i, ((a, b, c), n) in enumerate(pf):
            faces.append((base + a, base + b, base + c))
            # quads split as (0,1,2) and (2,3,0) of the UV rectangle
            if len(puv) == len(pv):  # the cloth: one UV per vertex
                tfaces.append((tbase + a, tbase + b, tbase + c))
            else:
                tfaces.append((tbase, tbase + 1, tbase + 2) if i % 2 == 0 else (tbase + 2, tbase + 3, tbase))
            normals.append((n, (base + a, base + b, base + c)))
    f = lambda x: f"{x:.4f}"
    out = ["*3DSMAX_ASCIIEXPORT\t200", '*COMMENT "UFG Football 2027 linesman flag (tools/graphics/make_linesman_flag.py)"',
           "*SCENE {", '\t*SCENE_FILENAME "flag.max"', "\t*SCENE_FIRSTFRAME 0", "\t*SCENE_LASTFRAME 100",
           "\t*SCENE_FRAMESPEED 30", "\t*SCENE_TICKSPERFRAME 160", "\t*SCENE_BACKGROUND_STATIC 0.0000\t0.0000\t0.0000",
           "\t*SCENE_AMBIENT_STATIC 0.0000\t0.0000\t0.0000", "}",
           "*MATERIAL_LIST {", "\t*MATERIAL_COUNT 1", "\t*MATERIAL 0 {", '\t\t*MATERIAL_NAME "flag"',
           '\t\t*MATERIAL_CLASS "Standard"', "\t\t*MATERIAL_AMBIENT 0.5882\t0.5882\t0.5882",
           "\t\t*MATERIAL_DIFFUSE 0.5882\t0.5882\t0.5882", "\t\t*MATERIAL_SPECULAR 0.9000\t0.9000\t0.9000",
           "\t\t*MATERIAL_SHINE 0.1000", "\t\t*MATERIAL_SHINESTRENGTH 0.0000", "\t\t*MATERIAL_TRANSPARENCY 0.0000",
           "\t\t*MATERIAL_WIRESIZE 1.0000", "\t\t*MATERIAL_SHADING Blinn", "\t\t*MATERIAL_XP_FALLOFF 0.0000",
           "\t\t*MATERIAL_SELFILLUM 0.0000", "\t\t*MATERIAL_FALLOFF In", "\t\t*MATERIAL_XP_TYPE Filter",
           "\t\t*MAP_DIFFUSE {", '\t\t\t*MAP_NAME "Map #1"', '\t\t\t*MAP_CLASS "Bitmap"', "\t\t\t*MAP_SUBNO 1",
           "\t\t\t*MAP_AMOUNT 1.0000", '\t\t\t*BITMAP "media/objects/officials/flag.png"', "\t\t\t*MAP_TYPE Screen",
           "\t\t\t*UVW_U_OFFSET 0.0000", "\t\t\t*UVW_V_OFFSET 0.0000", "\t\t\t*UVW_U_TILING 1.0000",
           "\t\t\t*UVW_V_TILING 1.0000", "\t\t\t*UVW_ANGLE 0.0000", "\t\t\t*UVW_BLUR 1.0000",
           "\t\t\t*UVW_BLUR_OFFSET 0.0000", "\t\t\t*UVW_NOUSE_AMT 1.0000", "\t\t\t*UVW_NOISE_SIZE 1.0000",
           "\t\t\t*UVW_NOISE_LEVEL 1", "\t\t\t*UVW_NOISE_PHASE 0.0000", "\t\t\t*BITMAP_FILTER Pyramidal",
           "\t\t}", "\t}", "}",
           "*GEOMOBJECT {", '\t*NODE_NAME "Flag01"', "\t*NODE_TM {", '\t\t*NODE_NAME "Flag01"',
           "\t\t*INHERIT_POS 0 0 0", "\t\t*INHERIT_ROT 0 0 0", "\t\t*INHERIT_SCL 0 0 0",
           "\t\t*TM_ROW0 1.0000\t0.0000\t0.0000", "\t\t*TM_ROW1 0.0000\t1.0000\t0.0000",
           "\t\t*TM_ROW2 0.0000\t0.0000\t1.0000", "\t\t*TM_ROW3 0.0000\t0.0000\t0.0000",
           "\t\t*TM_POS 0.0000\t0.0000\t0.0000", "\t\t*TM_ROTAXIS 0.0000\t0.0000\t0.0000",
           "\t\t*TM_ROTANGLE 0.0000", "\t\t*TM_SCALE 1.0000\t1.0000\t1.0000",
           "\t\t*TM_SCALEAXIS 0.0000\t0.0000\t0.0000", "\t\t*TM_SCALEAXISANG 0.0000", "\t}",
           "\t*MESH {", "\t\t*TIMEVALUE 0", f"\t\t*MESH_NUMVERTEX {len(verts)}", f"\t\t*MESH_NUMFACES {len(faces)}",
           "\t\t*MESH_VERTEX_LIST {"]
    out += [f"\t\t\t*MESH_VERTEX {i}\t{f(x)}\t{f(y)}\t{f(z)}" for i, (x, y, z) in enumerate(verts)]
    out += ["\t\t}", "\t\t*MESH_FACE_LIST {"]
    out += [f"\t\t\t*MESH_FACE {i}:    A: {a} B: {b} C: {c} AB: 1 BC: 1 CA: 0\t *MESH_SMOOTHING {i // 2 + 1} \t*MESH_MTLID 0"
            for i, (a, b, c) in enumerate(faces)]
    out += ["\t\t}", f"\t\t*MESH_NUMTVERTEX {len(tverts)}", "\t\t*MESH_TVERTLIST {"]
    out += [f"\t\t\t*MESH_TVERT {i}\t{f(u)}\t{f(v)}\t0.0000" for i, (u, v) in enumerate(tverts)]
    out += ["\t\t}", f"\t\t*MESH_NUMTVFACES {len(tfaces)}", "\t\t*MESH_TFACELIST {"]
    out += [f"\t\t\t*MESH_TFACE {i}\t{a}\t{b}\t{c}" for i, (a, b, c) in enumerate(tfaces)]
    out += ["\t\t}", "\t\t*MESH_NUMCVERTEX 0", "\t\t*MESH_NORMALS {"]
    for i, (n, idx) in enumerate(normals):
        out.append(f"\t\t\t*MESH_FACENORMAL {i}\t{f(n[0])}\t{f(n[1])}\t{f(n[2])}")
        out += [f"\t\t\t\t*MESH_VERTEXNORMAL {k}\t{f(n[0])}\t{f(n[1])}\t{f(n[2])}" for k in idx]
    out += ["\t\t}", "\t}", "\t*PROP_MOTIONBLUR 0", "\t*PROP_CASTSHADOW 1", "\t*PROP_RECVSHADOW 1",
            "\t*MATERIAL_REF 0", "}"]
    path.write_text("\n".join(out) + "\n")


def write_png(path: Path):
    # 64x64: u 0-0.125 black handle, u 0.25-1 the cloth in red/yellow quarters (V flipped by the loader).
    im = Image.new("RGB", (64, 64), (20, 20, 22))
    red, yellow = (214, 26, 32), (250, 214, 22)
    for y in range(64):
        for x in range(16, 64):
            right = x >= 40
            top = y < 32
            im.putpixel((x, y), red if right == top else yellow)
    im.save(path)


def main():
    out = Path(sys.argv[1])
    stick = box(-0.009, 0.009, -0.009, 0.009, -0.52, 0.05, 0.02, 0.10, 0.02, 0.98)
    write_ase(out / "flag.ase", [stick, cloth_mesh()])
    write_png(out / "flag.png")
    print("wrote", out / "flag.ase", out / "flag.png")


if __name__ == "__main__":
    main()
