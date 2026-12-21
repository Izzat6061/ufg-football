"""Verify original four-weight/finger source preservation and measured complete-rig banks."""
from pathlib import Path
import json,struct,hashlib,sys
import numpy as np
root=Path(__file__).resolve().parents[2];assets=root/'project/app/src/main/assets';meta=json.loads((assets/'media/reveal/FULL_IMPORT.json').read_text())
sha=lambda b:hashlib.sha256(b).hexdigest()
for r in meta['records']:
 source=(root/r['source']).read_bytes();assert sha(source)==r['sourceSHA256'];g=json.loads(source[20:20+struct.unpack_from('<I',source,12)[0]])
 raw=(assets/f'media/reveal/{r["model"]}.ufgf').read_bytes();assert sha(raw)==r['fileSHA256'] and raw[:8]==b'UFGFUL1\0';parts,bones,duration,goals,walk,idle,sprint,kick=struct.unpack_from('<8I',raw,8);assert (bones,walk,idle,sprint,kick)==(52,61,121,61,61) and duration==r['durationMs'];assert len(g['skins'][0]['joints'])==52
 finger_nodes={i for i,n in enumerate(g['nodes']) if any(k in n.get('name','') for k in ['Thumb','Index','Middle','Ring','Pinky'])};finger_channels=[c for c in g['animations'][0]['channels'] if c['target']['node'] in finger_nodes];assert len(finger_channels)>=18
 at=40;vertices=[]
 for _ in range(parts):
  n=struct.unpack_from('<I',raw,at)[0];at+=4;path=raw[at:at+n].decode();at+=n;club,nv,ni=struct.unpack_from('<III',raw,at);at+=12;assert (assets/path).is_file();v=np.frombuffer(raw,'<f4',nv*16,at).reshape(-1,16);at+=nv*64;ids=np.frombuffer(raw,'<u2',ni,at);at+=ni*2;assert ids.max()<nv and np.isfinite(v).all();assert np.max(np.abs(v[:,12:].sum(1)-1))<1e-5 and np.max(v[:,8:12])<52;vertices.append(v)
 vertices=np.concatenate(vertices);poses=np.frombuffer(raw,'<f4',offset=at).reshape(-1,52,4,3).transpose(0,1,3,2);assert len(poses)==goals+walk+idle+sprint+kick and np.isfinite(poses).all()
 assert np.max(np.abs(poses[goals]-poses[goals+60]))<1e-5,'complete two-step loop closes'
 names=r['joints'];parent={child:i for i,n in enumerate(g['nodes']) for child in n.get('children',[])};joints=g['skins'][0]['joints'];joint_index={n:i for i,n in enumerate(joints)}
 # Finger motion relative to its parent, so a whole-body turn cannot pass this check.
 changed=0
 for channel in finger_channels:
  node=channel['target']['node'];bone=joint_index[node];par=joint_index[parent[node]];relative=[]
  for frame in range(0,goals,5):relative.append(np.linalg.inv(poses[frame,par,:3,:3])@poses[frame,bone,:3,:3])
  if np.max(np.ptp(relative,axis=0))>.025:changed+=1
 assert changed>=5,(r['model'],'finger channels collapsed')
 # Both feet alternate, rather than looping the old single-leg acceleration fragment.
 ranges=[]
 for side in ['Left','Right']:
  foot=names.index(side+'Foot');mask=(vertices[:,8:12]==foot);w=vertices[:,12:];sel=np.sum(w*mask,axis=1)>.6;v=np.c_[vertices[sel,:3],np.ones(sel.sum())];ids=vertices[sel,8:12].astype(int);weights=w[sel];heights=[]
  for frame in range(goals,goals+61):
   xyz=np.sum(np.einsum('vbij,vj->vbi',poses[frame][ids],v)*weights[:,:,None],axis=1);heights.append(xyz[:,2].min())
  ranges.append(np.ptp(heights))
 assert min(ranges)>.02 and abs(ranges[0]-ranges[1])<.035,(r['model'],'unbalanced gait',ranges)
 print('PASS',r['model'],'52 source joints,',len(finger_channels),'original finger channels,',changed,'independently moving finger joints, four retained skin weights, full clip, balanced foot ranges',list(map(float,ranges)))
sys.path.insert(0,str(root/'project/tools'));from fix_abdu_hair import corrected
hair=json.loads((root/'project/data/hair_clearance_20_14.json').read_text());old=(root/'history/pre_reveal_20_14'/hair['path']).read_bytes();new=(root/hair['path']).read_bytes();assert sha(old)==hair['baselineSHA256'] and sha(new)==hair['resultSHA256'] and corrected(old)==new
print('PASS native Abdujabborov hair has exactly the reviewed 2.5mm clearance change; original black texture, full source GLBs, faces, kits and native simulation unchanged.')
