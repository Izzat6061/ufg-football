"""Extract user supplied GLB motion and retarget it to the existing UFG rig.
No mesh, material, image, texture or vertex buffer is copied. Requires numpy.
UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-18.
"""
import argparse, hashlib, json, math, struct
from pathlib import Path
import numpy as np

NAMES=['body','middle','neck','left_shoulder','right_shoulder','left_elbow','right_elbow','left_thigh','right_thigh','left_knee','right_knee','left_ankle','right_ankle']
SOURCE=['Hips','Spine2','Head','LeftArm','RightArm','LeftForeArm','RightForeArm','LeftUpLeg','RightUpLeg','LeftLeg','RightLeg','LeftFoot','RightFoot']
PARENT=[-1,0,1,1,1,3,4,0,0,7,8,9,10]
OFFSETS=np.array([[0,0,.96],[0,0,.15],[0,-.03,.5],[.16,-.01,.48],[-.16,-.01,.48],[-.01,0,-.33],[.01,0,-.33],[.087,0,-.01],[-.087,0,-.01],[0,0,-.42],[0,0,-.42],[0,-.04,-.44],[0,-.04,-.44]])
C=np.array([[1,0,0],[0,0,-1],[0,1,0]],float)
def native_foot_mesh(root,model):
 # Only read the project's existing mesh for offline sole calibration. None of
 # the GLB's geometry is used or copied into the game.
 b=(root/'project/app/src/main/assets/media/objects/players/donor'/f'{model}.ufgp').read_bytes();at=8
 def uint():
  nonlocal at
  v=struct.unpack_from('<I',b,at)[0];at+=4;return v
 parts,count=uint(),uint();weights=[];jointids=[]
 native_order=['body','middle','neck','left_shoulder','left_elbow','right_shoulder','right_elbow','left_thigh','left_knee','left_ankle','right_thigh','right_knee','right_ankle']
 for i in range(count):
  at+=12;enc=np.array(struct.unpack_from('<3f',b,at));at+=12
  ids=np.floor(enc*.1).astype(int);w=(enc-ids*10)/9;w=np.where(w>.01,w,0);w/=max(w.sum(),1e-12)
  weights.append(w);jointids.append([NAMES.index(native_order[j]) for j in ids])
 vertices=[]
 for i in range(parts):
  length=uint();at+=length;club,nv,ni=uint(),uint(),uint()
  values=np.frombuffer(b,dtype='<f4',count=nv*8,offset=at).reshape(nv,8);vertices.extend(values[:,:3].copy());at+=nv*32+ni*4
 vertices=np.asarray(vertices);weights=np.asarray(weights);jointids=np.asarray(jointids)
 mask=np.sum(weights*((jointids==11)|(jointids==12)),axis=1)>.6
 bind,_=fk([np.eye(3)]*13,OFFSETS[0])
 return vertices[mask],weights[mask],jointids[mask],bind
def norm(v):return v/max(np.linalg.norm(v),1e-12)
def matrix(q):
 x,y,z,w=norm(np.asarray(q,float))
 return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def quaternion(r):
 # Stable matrix-to-quaternion conversion, XYZW (the native engine convention).
 k=np.array([[r[0,0]-r[1,1]-r[2,2],r[1,0]+r[0,1],r[2,0]+r[0,2],r[2,1]-r[1,2]],
 [r[1,0]+r[0,1],r[1,1]-r[0,0]-r[2,2],r[2,1]+r[1,2],r[0,2]-r[2,0]],
 [r[2,0]+r[0,2],r[2,1]+r[1,2],r[2,2]-r[0,0]-r[1,1],r[1,0]-r[0,1]],
 [r[2,1]-r[1,2],r[0,2]-r[2,0],r[1,0]-r[0,1],r.trace()]])/3
 vals,vecs=np.linalg.eigh(k);return norm(vecs[:,np.argmax(vals)])
def between(a,b):
 a,b=norm(a),norm(b);d=np.clip(np.dot(a,b),-1,1)
 if d>.999999:return np.eye(3)
 axis=np.cross(a,b)
 if np.linalg.norm(axis)<1e-8:axis=np.cross(a,[0,1,0] if abs(a[1])<.8 else [1,0,0])
 axis=norm(axis);s=math.sqrt(max(0,(1-d)*.5));return matrix([*(axis*s),math.sqrt(max(0,(1+d)*.5))])
def fk(rotations,root,offsets=OFFSETS):
 positions=[];world=[]
 for i,p in enumerate(PARENT):
  positions.append(root.copy() if p<0 else positions[p]+world[p]@offsets[i])
  world.append(rotations[i] if p<0 else world[p]@rotations[i])
 return np.asarray(positions),world
def arm_ik(local,root,side,hand,pole):
 shoulder,elbow=(3,5) if side==0 else (4,6)
 pos,world=fk(local,root);origin=pos[shoulder];delta=hand-origin;d=np.clip(np.linalg.norm(delta),.08,.33+.285-.008);n=norm(delta)
 bend=pole-origin-n*np.dot(pole-origin,n)
 if np.linalg.norm(bend)<1e-8:bend=np.cross(n,[0,0,1])
 along=(.33**2-.285**2+d*d)/(2*d);joint=origin+n*along+norm(bend)*math.sqrt(max(0,.33**2-along**2))
 upper=between(world[shoulder]@OFFSETS[elbow],joint-origin)@world[shoulder]
 local[shoulder]=world[PARENT[shoulder]].T@upper
 oldlower=upper@local[elbow];newlower=between(oldlower@np.array([0,0,-.285]),origin+n*d-joint)@oldlower
 local[elbow]=upper.T@newlower

def angles(r):
 # Inverse of the rig's Y*Z*X composition. The legacy engine GetAngles uses
 # another order, so using it to clamp this pose would create new twists.
 return np.array([math.atan2(-r[1,2],r[1,1]),math.atan2(-r[2,0],r[0,0]),math.asin(np.clip(r[1,0],-1,1))])

def euler(a):
 x,y,z=a;c1,s1=math.cos(y/2),math.sin(y/2);c2,s2=math.cos(z/2),math.sin(z/2);c3,s3=math.cos(x/2),math.sin(x/2)
 return matrix([c1*c2*s3+s1*s2*c3,s1*c2*c3+c1*s2*s3,c1*s2*c3-s1*c2*s3,c1*c2*c3-s1*s2*s3])

def anatomical_pose(local,hip,previous):
 """Bake bounded shoulder swing and pure elbow hinges, fitting the source hand
 targets. No per-render solver, no modification of locomotion/physics poses.
 Child offsets remain local: lifting a shoulder already carries its elbow.
 """
 oldpos,oldworld=fk(local,hip);offsets=OFFSETS.copy();middle=angles(local[1]);body=angles(local[0])
 body[:2]+=middle[:2]*.30;middle[:2]*=.70;middle[0]=np.clip(middle[0],-.26,.26);middle[1]=np.clip(middle[1],-.18,.18)
 local[0]=euler(body);local[1]=euler(middle)
 pos,world=fk(local,hip);errors=[];solution=[]
 for side,(shoulder,elbow) in enumerate([(3,5),(4,6)]):
  target_hand=oldpos[elbow]+oldworld[elbow]@np.array([0,0,-.285]);target_elbow=oldpos[elbow]
  lift=float(np.clip((norm(oldpos[elbow]-oldpos[shoulder])[2]+.25)/.95,0,1))
  offsets[shoulder]+=np.array([-.018 if side==0 else .018,0,.038])*lift
  origin=pos[1]+world[1]@offsets[shoulder];parent=world[1]
  raw=angles(local[shoulder]);hinge=angles(local[elbow])[0]
  # Thirty percent of suppressed elbow twist is carried at the shoulder.
  raw[2]+=angles(local[elbow])[2]*.30
  low=np.array([-2.8,-1.52,-.42,-2.05]);high=np.array([2.8,1.52,.42,-.04])
  initial=np.clip(np.r_[raw,hinge],low,high);prior=initial if previous is None else previous[side]
  def residual(a):
   upper=parent@euler(a[:3]);joint=origin+upper@offsets[elbow];hand=joint+upper@euler([a[3],0,0])@np.array([0,0,-.285])
   return np.r_[(hand-target_hand)*3,(joint-target_elbow)*.18,(a-prior)*.018]
  candidates=[initial,prior]
  a=min(candidates,key=lambda a:np.dot(residual(a),residual(a))).copy()
  for iteration in range(24):
   r=residual(a);jac=np.column_stack([(residual(a+np.eye(4)[k]*.0001)-r)/.0001 for k in range(4)])
   step=np.linalg.solve(jac.T@jac+np.eye(4)*.003,-jac.T@r)
   best=a;score=float(r@r)
   for weight in [1.,.5,.2]:
    candidate=np.clip(a+step*weight,low,high);rr=residual(candidate);value=float(rr@rr)
    if value<score:best=candidate;score=value
   if np.linalg.norm(best-a)<1e-7:break
   a=best
  local[shoulder]=euler(a[:3]);local[elbow]=euler([a[3],0,0]);solution.append(a)
  errors.append(float(np.linalg.norm(residual(a)[:3])/3))
 return offsets,solution,errors

def extract(source,root,asset_key,model):
 b=source.read_bytes();magic,version,total=struct.unpack_from('<III',b);assert magic==0x46546c67 and version==2 and total==len(b)
 chunks={};at=12
 while at<len(b):
  size,kind=struct.unpack_from('<II',b,at);chunks[kind]=b[at+8:at+8+size];at+=8+size
 g=json.loads(chunks[0x4e4f534a]);binary=chunks[0x004e4942]
 def accessor(index):
  a=g['accessors'][index];v=g['bufferViews'][a['bufferView']];assert a['componentType']==5126
  width={'SCALAR':1,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']];offset=v.get('byteOffset',0)+a.get('byteOffset',0);stride=v.get('byteStride',width*4)
  return np.array([struct.unpack_from('<'+'f'*width,binary,offset+i*stride) for i in range(a['count'])])
 assert len(g['animations'])==1
 clip=g['animations'][0];nodes=g['nodes'];ids={n.get('name'):i for i,n in enumerate(nodes)};parents={c:i for i,n in enumerate(nodes) for c in n.get('children',[])}
 channels=[];tracks={}
 for c in clip['channels']:
  s=clip['samplers'][c['sampler']];assert s.get('interpolation','LINEAR')=='LINEAR'
  times=accessor(s['input'])[:,0];values=accessor(s['output']);key=(c['target']['node'],c['target']['path']);tracks[key]=(times,values)
  channels.append({'node':nodes[key[0]]['name'],'path':key[1],'interpolation':'LINEAR','times':times.tolist(),'values':values.tolist()})
 times=tracks[(ids['Hips'],'translation')][0];duration=float(times[-1]-times[0]);assert .5<duration<30
 skin=g['skins'][0];inverse=accessor(skin['inverseBindMatrices']);bind={j:np.linalg.inv(m.reshape(4,4).T) for j,m in zip(skin['joints'],inverse)}
 def sample(index,path,t,default):
  if (index,path) not in tracks:return np.asarray(default,float)
  ts,vs=tracks[index,path];i=int(np.clip(np.searchsorted(ts,t,side='right')-1,0,len(ts)-2));f=np.clip((t-ts[i])/(ts[i+1]-ts[i]),0,1);a=vs[i];z=vs[i+1]
  if path=='rotation' and np.dot(a,z)<0:z=-z
  v=a*(1-f)+z*f;return norm(v) if path=='rotation' else v
 def source_world(t):
  result={}
  def visit(i):
   if i in result:return result[i]
   n=nodes[i];m=np.eye(4);m[:3,:3]=matrix(sample(i,'rotation',t,n.get('rotation',[0,0,0,1])))@np.diag(n.get('scale',[1,1,1]));m[:3,3]=sample(i,'translation',t,n.get('translation',[0,0,0]))
   if 'matrix' in n and (i,'rotation') not in tracks and (i,'translation') not in tracks:m=np.array(n['matrix']).reshape(4,4).T
   result[i]=visit(parents[i])@m if i in parents else m;return result[i]
  for i in range(len(nodes)):visit(i)
  return result
 directions={0:('Hips','Spine'),1:('Spine2','Neck'),2:('Neck','Head'),3:('LeftArm','LeftForeArm'),4:('RightArm','RightForeArm'),5:('LeftForeArm','LeftHand'),6:('RightForeArm','RightHand'),7:('LeftUpLeg','LeftLeg'),8:('RightUpLeg','RightLeg'),9:('LeftLeg','LeftFoot'),10:('RightLeg','RightFoot'),11:('LeftFoot','LeftToeBase'),12:('RightFoot','RightToeBase')}
 align=[]
 for i,(a,z) in directions.items():
  target=OFFSETS[{0:1,1:2,2:2,3:5,4:6,5:5,6:6,7:9,8:10,9:11,10:12,11:11,12:12}[i]]
  if i==2:target=np.array([0,0,1.])
  if i in [11,12]:target=np.array([0,-1.,0])
  align.append(between(target,C@(bind[ids[z]][:3,3]-bind[ids[a]][:3,3])))
 frames=[];source_feet=[];worlds=[source_world(t) for t in times];previous_anatomy=None;hand_errors=[]
 feet,foot_weights,foot_joints,target_bind=native_foot_mesh(root,model)
 for world in worlds:source_feet.append(min(world[ids['LeftFoot']][1,3],world[ids['RightFoot']][1,3]))
 source_floor=float(np.percentile(source_feet,5));first_hips=C@worlds[0][ids['Hips']][:3,3]
 for f,world in enumerate(worlds):
  target_world=[];local=[]
  for i,name in enumerate(SOURCE):
   source_rot=world[ids[name]][:3,:3];source_rot=source_rot/np.linalg.norm(source_rot,axis=0)
   bind_rot=bind[ids[name]][:3,:3];bind_rot=bind_rot/np.linalg.norm(bind_rot,axis=0)
   r=C@source_rot@bind_rot.T@C.T@align[i];target_world.append(r);local.append(r if PARENT[i]<0 else target_world[PARENT[i]].T@r)
  hip=C@world[ids['Hips']][:3,3];hip[:2]-=first_hips[:2]
  hip[2]*=.96/float(bind[ids['Hips']][1,3])
  # Match hand targets to the native arm lengths; the source elbow is the IK
  # pole so its characteristic clapping/bent-arm motion is preserved.
  for side,label in enumerate(['Left','Right']):
   hand=C@(world[ids[label+'Hand']][:3,3]-world[ids['Hips']][:3,3])+hip
   elbow=C@(world[ids[label+'ForeArm']][:3,3]-world[ids['Hips']][:3,3])+hip
   arm_ik(local,hip,side,hand,elbow)
  offsets,previous_anatomy,errors=anatomical_pose(local,hip,previous_anatomy);hand_errors.extend(errors)
  pos,world_rot=fk(local,hip,offsets);foot_skin=np.zeros_like(feet)
  for influence in range(3):
   influence_ids=foot_joints[:,influence];r=np.asarray(world_rot)[influence_ids]
   foot_skin+=(np.einsum('nij,nj->ni',r,feet-target_bind[influence_ids])+pos[influence_ids])*foot_weights[:,influence,None]
  hip[2]+=.025+max(0,source_feet[f]-source_floor)-float(foot_skin[:,2].min())
  qs=np.array([quaternion(r) for r in local])
  if frames:
   old=np.array(frames[-1]['rotations']);qs=np.array([-q if np.dot(q,p)<0 else q for q,p in zip(qs,old)])
  frames.append({'root':hip.tolist(),'rotations':qs.tolist(),'offsets':offsets.tolist()})
 data={'format':'UFG animation only 1','name':clip.get('name'),'source_sha256':hashlib.sha256(b).hexdigest(),'duration_seconds':duration,'source_first_time':float(times[0]),'channels':channels,'skeleton':[{'name':n.get('name'),'parent':nodes[parents[i]].get('name') if i in parents else None,'translation':n.get('translation',[0,0,0]),'rotation':n.get('rotation',[0,0,0,1])} for i,n in enumerate(nodes) if i in skin['joints']], 'retarget':{'names':NAMES,'parents':PARENT,'offsets':OFFSETS.tolist(),'fps':(len(frames)-1)/duration,'frames':frames}}
 dest=root/'project/app/src/main/assets/media/animations/celebration'/asset_key;dest.mkdir(parents=True,exist_ok=True);(dest/(asset_key+'.animation.json')).write_text(json.dumps(data,separators=(',',':')),encoding='utf-8')
 lines=['// UFG_MODIFIED_NOTICE: Animation-only extraction from user-provided model.glb, 2026-10-18.','#pragma once','#include <algorithm>','#include <cmath>','namespace ufg {',f'constexpr unsigned ImportedGoalDuration={round(duration*1000)};',f'constexpr unsigned ImportedGoalFrames={len(frames)};','struct ImportedGoalFrame {float root[3];float q[13][4];float offsets[13][3];};','inline constexpr float ImportedGoalOffsets[13][3]={'+','.join('{'+','.join(f'{x:.8f}f' for x in v)+'}' for v in OFFSETS)+'};','inline constexpr ImportedGoalFrame ImportedGoalData[]={']
 for frame in frames:
  v=lambda a:'{'+','.join(f'{x:.8f}f' for x in a)+'}'
  lines.append('{'+v(frame['root'])+',{'+','.join(v(q) for q in frame['rotations'])+'},{'+','.join(v(p) for p in frame['offsets'])+'}},')
 lines+=['};','}'];prefix=asset_key.capitalize()+'Goal'
 lines=[line.replace('ImportedGoalDuration',prefix+'Duration').replace('ImportedGoalFrames',prefix+'Frames').replace('ImportedGoalOffsets',prefix+'Offsets').replace('ImportedGoalData',prefix+'Data') for line in lines if not line.startswith('struct ImportedGoalFrame ')]
 lines.insert(2,'#include "importedgoaldata.hpp"')
 header=root/('upstream/League-Soccer-master/src/onthepitch/'+asset_key+'goaldata.hpp');content='\n'.join(lines)+'\n'
 if not header.exists() or header.read_text(encoding='utf-8')!=content:
  temporary=header.with_suffix('.tmp');temporary.write_text(content,encoding='utf-8');temporary.replace(header)
 report={'clip':data['name'],'source_sha256':data['source_sha256'],'duration_ms':round(duration*1000),'frames':len(frames),'source_channels':len(channels),'target_bones':len(NAMES),'meshes_copied':0,'textures_copied':0,'source_floor':source_floor,'motion_root_range':np.ptp(np.array([f['root'] for f in frames]),axis=0).tolist()}
 report['anatomy']={'elbow_hinge_x':[-2.05,-.04],'elbow_yz':0,'shoulder_z_limit':.42,'middle_pitch_limit':.26,'middle_roll_limit':.18,'shoulder_lift_max_m':.038,'parent_translation_only':True,'hand_target_error_max_m':max(hand_errors),'hand_target_error_mean_m':float(np.mean(hand_errors)),'runtime_solver':False}
 (dest/'IMPORT.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report,indent=2))
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[2]);p.add_argument('--key',required=True,choices=['farrukh','abdujabborov','israilov']);p.add_argument('--model',required=True);a=p.parse_args();extract(a.source,a.root,a.key,a.model)
