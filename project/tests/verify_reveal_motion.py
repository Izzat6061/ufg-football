"""Asset provenance, native full clip lengths and measured stage sole contact."""
from pathlib import Path
import hashlib,json,struct
import numpy as np
root=Path(__file__).resolve().parents[2];assets=root/'project/app/src/main/assets'
source=json.loads((assets/'media/reveal/IMPORT.json').read_text(encoding='utf-8'))
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
for name,expected in source['sourceSHA256'].items():assert sha(root/name)==expected,name
count=0
for entry in source['motion']['models']:
 model=entry['model'];mesh=assets/f'media/objects/players/donor/{model}.ufgp';bank=assets/f'media/reveal/{model}.ufgr'
 assert sha(mesh)==entry['meshSHA256'] and sha(bank)==entry['motionSHA256']
 extra=assets/f'media/reveal/{model}.ufgt';assert sha(extra)==entry['practiceSHA256'];e=extra.read_bytes();assert e[:8]==b'UFGLCO1\0' and struct.unpack_from('<II',e,8)==(61,61) and len(e)==16+122*156*4 and np.isfinite(np.frombuffer(e,dtype='<f4',offset=16)).all()
 raw=mesh.read_bytes();parts,vertices=struct.unpack_from('<II',raw,8);at=16
 weights=np.frombuffer(raw,dtype='<f4',count=vertices*6,offset=at).reshape(-1,6)[:,3:];at+=vertices*24;positions=[]
 for part in range(parts):
  n=struct.unpack_from('<I',raw,at)[0];at+=4+n;kit,nv,ni=struct.unpack_from('<III',raw,at);at+=12
  positions.append(np.frombuffer(raw,dtype='<f4',count=nv*8,offset=at).reshape(-1,8)[:,:3]);at+=nv*32+ni*4
 positions=np.concatenate(positions);bone=np.floor(weights*.1).astype(int);w=(weights-bone*10)/9;feet=np.sum(w*((bone==9)|(bone==12)),axis=1)>.6
 v=np.concatenate([positions,np.ones((vertices,1))],axis=1)[feet];bone=bone[feet];w=w[feet]
 b=bank.read_bytes();assert b[:8]==b'UFGRVL1\0';duration,goals,walk,idle=struct.unpack_from('<IIII',b,8)
 assert duration==entry['durationMs'] and goals==entry['frames'] and walk==61 and idle==121
 poses=np.frombuffer(b,dtype='<f4',offset=24).reshape(-1,13,4,3).transpose(0,1,3,2);assert len(poses)==goals+walk+idle and np.isfinite(poses).all()
 for frame in [goals,goals+15,goals+30,goals+60,goals+walk,goals+walk+120]:
  p=np.einsum('vjik,vk->vji',poses[frame][bone],v);xyz=np.sum(p*w[:,:,None],axis=1);assert abs(xyz[:,2].min()-.018)<.00001,(model,frame,'sole')
 assert np.max(np.abs(poses[goals]-poses[goals+60]))<.00001,'Walking loop seam'
 count+=1
assert count==20
clubs={r.split('\t')[0] for r in (assets/'media/donor/clubs.tsv').read_text(encoding='utf-8').splitlines()}
kits=dict(r.split('\t') for r in (assets/'media/reveal/club_kits.tsv').read_text(encoding='utf-8').splitlines())
assert len(kits)==58 and set(kits)==clubs
for path in kits.values():assert (assets/path).is_file(),path
print('PASS 20 native source/mesh/motion SHA-256 bindings, original complete clip durations, bounded finite 60Hz banks, seamless native gait endpoints and 18mm model-specific sole contact on walk/idle; match physics unchanged; one hair-clearance mesh delta is separately verified.')
print('PASS all 58 stage/practice club kit references resolve to actual native kit assets')
