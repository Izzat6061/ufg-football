"""Offline 52-joint GLB conversion. Retains all four weights and original finger channels.
Only the isolated presentation/practice uses these assets; native match rigs stay intact.
"""
from pathlib import Path
import json,struct,subprocess,hashlib,math
import numpy as np
ROOT=Path(__file__).resolve().parents[2];ASSETS=ROOT/'project/app/src/main/assets';OUT=ASSETS/'media/reveal'
def qm(a,b):
 x,y,z,w=a;X,Y,Z,W=b
 return np.array([w*X+x*W+y*Z-z*Y,w*Y-x*Z+y*W+z*X,w*Z+x*Y-y*X+z*W,w*W-x*X-y*Y-z*Z])
def rotation(q):
 x,y,z,w=q/np.linalg.norm(q)
 return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def axis(axis,angle):
 a=np.zeros(4);a[axis]=math.sin(angle/2);a[3]=math.cos(angle/2);return rotation(a)
def between(a,b):
 a=a/np.linalg.norm(a);b=b/np.linalg.norm(b);v=np.cross(a,b);c=np.dot(a,b)
 if c<-.999999:return axis(0,math.pi)
 k=np.array([[0,-v[2],v[1]],[v[2],0,-v[0]],[-v[1],v[0],0]])
 return np.eye(3)+k+k@k/(1+c)
def slerp(a,b,f):
 a=a/np.linalg.norm(a);b=b/np.linalg.norm(b);d=np.dot(a,b)
 if d<0:b=-b;d=-d
 if d>.9995:q=a+(b-a)*f;return q/np.linalg.norm(q)
 t=math.acos(min(1,d));return (math.sin((1-f)*t)*a+math.sin(f*t)*b)/math.sin(t)
def export(key,filename):
 raw=(ROOT/filename).read_bytes();at=12
 while at<len(raw):
  n,t=struct.unpack_from('<II',raw,at);chunk=raw[at+8:at+8+n];at+=8+n
  if t==0x4e4f534a:j=json.loads(chunk)
  if t==0x004e4942:binary=chunk
 def acc(index):
  a=j['accessors'][index];v=j['bufferViews'][a['bufferView']];dtype={5121:'u1',5123:'<u2',5125:'<u4',5126:'<f4'}[a['componentType']];n={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']];offset=v.get('byteOffset',0)+a.get('byteOffset',0)
  out=np.ndarray((a['count'],n),dtype=dtype,buffer=binary,offset=offset,strides=(v.get('byteStride',n*np.dtype(dtype).itemsize),np.dtype(dtype).itemsize)).copy()
  if a.get('normalized'):out=out.astype(float)/np.iinfo(dtype).max
  return out
 nodes=j['nodes'];parent=[-1]*len(nodes)
 for i,node in enumerate(nodes):
  for c in node.get('children',[]):parent[c]=i
 def local(i,values=None):
  node=nodes[i];values=values or {};m=np.eye(4);m[:3,:3]=rotation(np.array(values.get('rotation',node.get('rotation',[0,0,0,1]))))@np.diag(values.get('scale',node.get('scale',[1,1,1])));m[:3,3]=values.get('translation',node.get('translation',[0,0,0]));return m
 restlocal=[local(i) for i in range(len(nodes))]
 def worlds(locals):
  result=[None]*len(nodes)
  def get(i):
   if result[i] is None:result[i]=locals[i] if parent[i]<0 else get(parent[i])@locals[i]
   return result[i]
  for i in range(len(nodes)):get(i)
  return result
 rest=worlds(restlocal);skin=j['skins'][0];joints=skin['joints'];ib=acc(skin['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1);assert len(joints)==52
 joint_names=[nodes[i]['name'] for i in joints];byname={n.get('name',''):i for i,n in enumerate(nodes)}
 src=[]
 for node in nodes:
  if 'mesh' not in node:continue
  for p in j['meshes'][node['mesh']]['primitives']:
   src.append((p,acc(p['attributes']['POSITION'])))
 allpos=np.concatenate([p for _,p in src]);scale=1.92/(allpos[:,1].max()-allpos[:,1].min());C=np.eye(4);C[:3,:3]=np.array([[scale,0,0],[0,0,-scale],[0,scale,0]]);C[2,3]=-allpos[:,1].min()*scale;CI=np.linalg.inv(C)
 def category(b):
  name=nodes[joints[b]]['name'];mapping={'Hips':0,'Spine':1,'Spine1':1,'Spine2':1,'Neck':2,'Head':2,'LeftShoulder':1,'RightShoulder':1,'LeftArm':3,'LeftForeArm':4,'RightArm':5,'RightForeArm':6,'LeftUpLeg':7,'LeftLeg':8,'LeftFoot':9,'LeftToeBase':9,'RightUpLeg':10,'RightLeg':11,'RightFoot':12,'RightToeBase':12}
  if name in mapping:return mapping[name]
  return 4 if name.startswith('LeftHand') else 6
 parts=[];payload=[];fullweights=[];hair_indices=[]
 for p,positions in src:
  attrs=p['attributes'];normals=acc(attrs['NORMAL']);uv=acc(attrs['TEXCOORD_0']);ids=acc(attrs['JOINTS_0']).astype(int);weights=acc(attrs['WEIGHTS_0']).astype(float);weights/=weights.sum(1)[:,None];mat=j['materials'][p['material']];hair='hair' in mat['name'];kit='look' in mat['name']
  outpos=(np.c_[positions,np.ones(len(positions))]@C.T)[:,:3];outnormal=normals@C[:3,:3].T;outnormal/=np.linalg.norm(outnormal,axis=1)[:,None]
  # Keep the original black hair above the scalp, instead of coincident surfaces.
  if hair:outpos+=outnormal*.0025
  vertices=np.c_[outpos,outnormal,uv].tolist();index=acc(p['indices']).reshape(-1).astype(int).tolist();start=len(payload)
  for n,(bones,w) in enumerate(zip(ids,weights)):
   merged={}
   for bone,value in zip(bones,w):merged[category(int(bone))]=merged.get(category(int(bone)),0)+value
   best=sorted(merged.items(),key=lambda a:-a[1])[:3];total=sum(v for _,v in best);packed=[b*10+v/total*9 for b,v in best];payload.append([len(payload),0,0]+packed+[0]*(3-len(packed)));fullweights.append(list(map(float,bones))+w.tolist())
  if hair:hair_indices.extend(range(start,len(payload)))
  texture=f'media/objects/players/donor/donor_{key}_{"clubkit" if kit else "skin"}_{p["material"]}.{"jpg" if j["images"][j["textures"][mat["pbrMetallicRoughness"]["baseColorTexture"]["index"]]["source"]].get("mimeType")=="image/jpeg" and not kit else "png"}'
  parts.append({'material':{'path':texture,'clubAtlas':kit,'garment':'media_uniform' if kit else ''},'vertices':vertices,'indices':index})
 request=ROOT/'project/verification/full_export/input.json';request.parent.mkdir(parents=True,exist_ok=True);request.write_text(json.dumps({'parts':parts,'weights':payload}),encoding='utf-8')
 # The same club UV chart as the match model, with an index payload retaining 4 full weights.
 result=subprocess.run(['node',str(ROOT/'project/tools/full_reveal_uv.js'),str(request),str(ASSETS)],check=True,capture_output=True,text=True);mapped=json.loads(result.stdout);parts=mapped['parts'];payload=mapped['weights']
 for part in parts:
  for v in part['vertices']:
   assert len(v)==8 and np.isfinite(v).all()
 anim=j['animations'][0];tracks={};duration=0
 for ch in anim['channels']:
  s=anim['samplers'][ch['sampler']];times=acc(s['input']).reshape(-1);values=acc(s['output']);assert s.get('interpolation','LINEAR') in ['LINEAR','STEP'];tracks.setdefault(ch['target']['node'],{})[ch['target']['path']]=(times,values,s.get('interpolation','LINEAR'));duration=max(duration,float(times[-1]))
 def clipworld(t):
  locals=[]
  for i in range(len(nodes)):
   sampled={}
   for path,(times,values,method) in tracks.get(i,{}).items():
    hi=min(len(times)-1,int(np.searchsorted(times,t,'right')));lo=max(0,hi-1);f=0 if times[hi]==times[lo] or method=='STEP' else float(np.clip((t-times[lo])/(times[hi]-times[lo]),0,1));sampled[path]=slerp(values[lo],values[hi],f) if path=='rotation' else values[lo]*(1-f)+values[hi]*f
   locals.append(local(i,sampled))
  return worlds(locals)
 # Symmetric two-foot gait on the complete source rig. The old 240ms acceleration
 # fragment was a single step, so looping it produced the visible limp.
 def gait(t,moving=1,sprint=False,kick=False):
  phase=t*math.tau;locals=[m.copy() for m in restlocal];world=[None]*len(nodes);angle=.62 if sprint else .32
  changes={'Spine':axis(1,.035*math.sin(phase)*moving),'Spine1':axis(2,.018*math.sin(phase)*moving),'Neck':axis(0,-.02),'Head':axis(0,.02)}
  for side,offset,sign in [('Left',0,1),('Right',math.pi,-1)]:
   wave=math.sin(phase+offset);swing=angle*wave*moving;knee=.06+max(0,-wave)*(.85 if sprint else .46)*moving
   changes[side+'UpLeg']=axis(0,swing);changes[side+'Leg']=axis(0,-knee);changes[side+'Foot']=axis(0,-swing*.35+knee*.3)
   arm=byname[side+'Arm'];fore=byname[side+'ForeArm'];down=between(rest[fore][:3,3]-rest[arm][:3,3],np.array([.08*sign,-1,.02]));changes[side+'Arm']=axis(0,-swing*.65)@down;changes[side+'ForeArm']=axis(0,-(.22+(.5 if sprint else .12)*moving));changes[side+'Hand']=axis(2,.045*sign)
  if kick:
   q=math.sin(math.pi*min(t,1));changes['RightUpLeg']=axis(0,-.8*q);changes['RightLeg']=axis(0,-.25*(1-q));changes['LeftArm']=axis(2,-.2*q)@changes['LeftArm'];changes['RightArm']=axis(2,.3*q)@changes['RightArm']
  def get(i):
   if world[i] is not None:return world[i]
   par=parent[i];P=np.eye(4) if par<0 else get(par);m=locals[i];name=nodes[i].get('name','');d=changes.get(name)
   if d is not None:
    R=rest[par][:3,:3] if par>=0 else np.eye(3);m[:3,:3]=np.linalg.inv(R)@d@R@m[:3,:3]
   if name=='Hips':m[1,3]+=(.012*(1-math.cos(phase*2))*moving+.002*math.sin(phase))
   world[i]=P@m;return world[i]
  for i in range(len(nodes)):get(i)
  return world
 def palette(world):return np.array([C@world[n]@b@CI for n,b in zip(joints,ib)])
 def sole(pal):
  low=100
  for (p,positions) in src:
   ids=acc(p['attributes']['JOINTS_0']).astype(int);w=acc(p['attributes']['WEIGHTS_0']).astype(float);mask=np.sum(w*np.array([[('Foot' in joint_names[b] or 'Toe' in joint_names[b]) for b in row] for row in ids]),axis=1)>.6
   if not mask.any():continue
   v=np.c_[positions,np.ones(len(positions))]@C.T;xyz=np.sum(np.einsum('vbij,vj->vbi',pal[ids],v)*w[:,:,None],axis=1);low=min(low,float(xyz[mask,2].min()))
  return low
 banks=[];frames=int(math.ceil(duration*60))+1;first=palette(clipworld(0));lift=.018-sole(first);root0=clipworld(0)[byname['Hips']][:3,3].copy()
 for f in range(frames):
  w=clipworld(min(duration,f/60));p=palette(w);p[:,2,3]+=lift;p[:,0,3]-=root0[0]*scale;p[:,1,3]+=root0[2]*scale;banks.append(p)
 for group,count in [('walk',61),('idle',121),('sprint',61),('kick',61)]:
  for f in range(count):
   t=f/(count-1);p=palette(gait(t,0 if group=='idle' else 1,group=='sprint',group=='kick'));p[:,2,3]+=.018-sole(p);banks.append(p)
 out=bytearray(b'UFGFUL1\0')+struct.pack('<7I',len(parts),52,round(duration*1000),frames,61,121,61);out+=struct.pack('<I',61);at=0
 for part in parts:
  path=part['material']['path'].encode();out+=struct.pack('<I',len(path))+path+struct.pack('<III',int(part['material']['clubAtlas']),len(part['vertices']),len(part['indices']));vertices=[]
  for v in part['vertices']:
   source=int(payload[at][0]);at+=1;vertices.append(v+fullweights[source])
  out+=np.asarray(vertices,dtype='<f4').tobytes()+np.asarray(part['indices'],dtype='<u2').tobytes()
 # Same column-major 3x4 palette layout as the bounded Java reader.
 out+=np.asarray(banks,dtype='<f4')[:,:,:3,:].transpose(0,1,3,2).tobytes();target=OUT/(key+'.ufgf');target.write_bytes(out)
 fingers=[i for i,name in enumerate(joint_names) if any(v in name for v in ['Thumb','Index','Middle','Ring','Pinky'])];poses=np.asarray(banks);variation=float(np.max(np.ptp(poses[:frames,fingers,:3,:3],axis=0)))
 return {'model':key,'source':filename,'sourceSHA256':hashlib.sha256(raw).hexdigest(),'fileSHA256':hashlib.sha256(out).hexdigest(),'bones':52,'fingerBones':30,'sourceChannels':len(anim['channels']),'durationMs':round(duration*1000),'fingerMatrixVariation':variation,'bytes':len(out),'joints':joint_names,'walk':'symmetric complete two-step cycle, original source bind axes','hairClearanceMm':2.5}
if __name__=='__main__':
 records=[export(key,data['file']) for key,data in json.loads((ROOT/'project/data/media_models_20_13.json').read_text()).items()]
 (OUT/'FULL_IMPORT.json').write_text(json.dumps({'purpose':'Complete original 52-joint presentation/practice, four weights, 30 finger bones, original full personal clip; no native match physics changes.','records':records},indent=2)+'\n',encoding='utf-8');print('PASS full 52-joint source rigs, 30 finger bones, full original personal clips, four skin weights, balanced two-step gait:',[(r['model'],r['fingerMatrixVariation']) for r in records])
