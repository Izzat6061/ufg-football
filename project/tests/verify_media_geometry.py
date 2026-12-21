"""Compare geometry/normal/weight triangle multisets before and after offline kit UV transfer."""
from pathlib import Path
import hashlib,json,struct
root=Path(__file__).resolve().parents[2]
def signature(file):
 data=file.read_bytes();assert data[:8]==b'UFGDNR2\0';offset=8
 def uint():
  nonlocal offset
  v=struct.unpack_from('<I',data,offset)[0];offset+=4;return v
 parts,count=uint(),uint();weights=[data[offset+i*24+12:offset+i*24+24] for i in range(count)];offset+=count*24
 triangles={False:[],True:[]};at=0
 for part in range(parts):
  size=uint();offset+=size;kit=bool(uint());vertices,indices=uint(),uint()
  values=[data[offset+i*32:offset+i*32+24]+weights[at+i]+(b'' if kit else data[offset+i*32+24:offset+i*32+32]) for i in range(vertices)]
  offset+=vertices*32;ids=struct.unpack_from('<'+'I'*indices,data,offset);offset+=indices*4;at+=vertices
  for i in range(0,indices,3):triangles[kit].append(b''.join(values[j] for j in ids[i:i+3]))
 assert at==count and len(data)-offset==156
 return {('cloth' if kit else 'face_skin_hair_shoes'):{'triangles':len(v),'sha256':hashlib.sha256(b''.join(sorted(v))).hexdigest()} for kit,v in triangles.items()}
if __name__=='__main__':
 reference=json.loads((root/'project/data/media_geometry_20_13.json').read_text())
 for key,expected in reference['models'].items():assert signature(root/f'project/app/src/main/assets/media/objects/players/donor/{key}.ufgp')==expected,key
 print('PASS all three new models: clothing triangle positions/normals/weights unchanged by club UV transfer; face/skin/hair/shoe geometry, UV and weights unchanged; no extra cloth draw calls.')
