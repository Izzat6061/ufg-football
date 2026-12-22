"""Files of a 3D supporter: .ase mesh, .object and the two pictures (make_supporters.py).
UFG_MODIFIED_NOTICE: UFG Football 2027 crowd tooling, 2026-12-22."""
HEAD = '''*3DSMAX_ASCIIEXPORT 200
*SCENE {{
 *SCENE_FILENAME "{name}.max"
}}
*MATERIAL_LIST {{
 *MATERIAL_COUNT 1
 *MATERIAL 0 {{
 *MATERIAL_NAME "supporter {name}"
 *MATERIAL_SHINE 0.05
 *MATERIAL_SHINESTRENGTH 0.0
 *MATERIAL_SELFILLUM 0.0
 *MAP_DIFFUSE {{
 *BITMAP "media/objects/crowd/crowd_donor_{name}.png"
 }}
 *MAP_BUMP {{
 *BITMAP "media/objects/crowd/crowd_vat_{name}.png"
 }}
 }}
}}
*GEOMOBJECT {{
 *NODE_NAME "supporter {name}"
 *NODE_TM {{
 *NODE_NAME "supporter {name}"
 *INHERIT_POS 0 0 0
 *INHERIT_ROT 0 0 0
 *INHERIT_SCL 0 0 0
 *TM_ROW0 1 0 0
 *TM_ROW1 0 1 0
 *TM_ROW2 0 0 1
 *TM_ROW3 0 0 0
 }}
 *MESH {{
'''
OBJECT = '''<object>
 <geometry>
 <filename>fan_{name}.ase</filename>
 <name>supporter {name}</name>
 <properties>
 <dynamic>false</dynamic>
 <physicable>false</physicable>
 </properties>
 </geometry>
</object>
'''


def write_fan(folder, name, pos, uv, tri, normal, atlas, vat):
    n, f = len(pos), len(tri)
    out = [HEAD.format(name=name), f' *MESH_NUMVERTEX {n}\n *MESH_NUMFACES {f}\n *MESH_VERTEX_LIST {{\n']
    out += [f' *MESH_VERTEX {i} {p[0]:.4f} {p[1]:.4f} {p[2]:.4f}\n' for i, p in enumerate(pos)]
    out.append(' }\n *MESH_FACE_LIST {\n')
    out += [f' *MESH_FACE {i}: A: {a} B: {b} C: {c} AB: 1 BC: 1 CA: 1 *MESH_SMOOTHING 1 '
            f'*MESH_MTLID 0\n' for i, (a, b, c) in enumerate(tri)]
    out.append(f' }}\n *MESH_NUMTVERTEX {n}\n *MESH_TVERTLIST {{\n')
    # v counts from the bottom in an .ase; UV.z is the vertex number for the pose texture
    out += [f' *MESH_TVERT {i} {q[0]:.5f} {1 - q[1]:.5f} {i + 1}\n' for i, q in enumerate(uv)]
    out.append(f' }}\n *MESH_NUMTVFACES {f}\n *MESH_TFACELIST {{\n')
    out += [f' *MESH_TFACE {i} {a} {b} {c}\n' for i, (a, b, c) in enumerate(tri)]
    out.append(' }\n *MESH_NORMALS {\n')
    for i, t in enumerate(tri):
        out.append(f' *MESH_FACENORMAL {i} 0 -1 0\n')
        out += [' *MESH_VERTEXNORMAL {} {:.3f} {:.3f} {:.3f}\n'.format(v, *normal[v]) for v in t]
    out.append(' }\n }\n *MATERIAL_REF 0\n}\n')
    (folder / f'fan_{name}.ase').write_text(''.join(out))
    (folder / f'fan_{name}.object').write_text(OBJECT.format(name=name))
    atlas.save(folder / f'crowd_donor_{name}.png', optimize=True)
    vat.save(folder / f'crowd_vat_{name}.png', optimize=True)
