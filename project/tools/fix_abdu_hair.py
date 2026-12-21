"""20.14 scalp/hair clearance correction. Original GLB and black texture are retained.
Reapply from the backed-up 20.13 mesh, never accumulate the 2.5mm offset.
"""
from pathlib import Path
import json,hashlib,struct
import numpy as np
root=Path(__file__).resolve().parents[2];relative='project/app/src/main/assets/media/objects/players/donor/abdujabborov.ufgp';backup=root/'history/pre_reveal_20_14'/relative
def corrected(raw):
 data=bytearray(raw);parts,total=struct.unpack_from('<II',data,8);at=16+total*24;start=0;changed=0
 for _ in range(parts):
  n=struct.unpack_from('<I',data,at)[0];at+=4;texture=bytes(data[at:at+n]).decode();at+=n;club,nv,ni=struct.unpack_from('<III',data,at);at+=12
  if texture.endswith('donor_abdujabborov_skin_1.png'):
   for i in range(nv):
    pos=np.array(struct.unpack_from('<3f',data,at+i*32));normal=np.array(struct.unpack_from('<3f',data,at+i*32+12));normal/=np.linalg.norm(normal);point=(pos+normal*.0025).astype('<f4').tobytes();data[at+i*32:at+i*32+12]=point;offset=16+(start+i)*24;data[offset:offset+12]=point;changed+=1
  at+=nv*32+ni*4;start+=nv
 assert changed==480 and start==total;return bytes(data)
if __name__=='__main__':
 current=root/relative
 if not backup.exists():backup.parent.mkdir(parents=True,exist_ok=True);backup.write_bytes(current.read_bytes())
 baseline=backup.read_bytes();new=corrected(baseline);current.write_bytes(new)
 refpath=root/'project/tests/reference_reveal_20_14.json';ref=json.loads(refpath.read_text());assert ref['files'][relative]==hashlib.sha256(baseline).hexdigest()
 if relative not in ref['allowed']:ref['allowed'].append(relative)
 refpath.write_text(json.dumps(ref,indent=2)+'\n',encoding='utf-8')
 meta={'model':'abdujabborov','scope':'480 hair vertices only; normals, UV, triangle indices, black texture, face, body, clothing, skeleton and source GLB unchanged','clearanceMetres':.0025,'baselineSHA256':hashlib.sha256(baseline).hexdigest(),'resultSHA256':hashlib.sha256(new).hexdigest(),'path':relative}
 (root/'project/data/hair_clearance_20_14.json').write_text(json.dumps(meta,indent=2)+'\n',encoding='utf-8');print('PASS 480 Abdujabborov hair vertices and matching skin keys lifted 2.5mm off scalp; original black texture and GLB unchanged')
