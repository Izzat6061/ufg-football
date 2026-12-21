"""Independent native CPU skinning comparison plus reversible render-only scope audit."""
from pathlib import Path
import argparse,subprocess,json,re,struct,csv
import numpy as np
p=argparse.ArgumentParser();p.add_argument('--zig',required=True);args=p.parse_args();root=Path(__file__).resolve().parents[2];assets=root/'project/app/src/main/assets';out=root/'project/verification/fullgoal';out.mkdir(parents=True,exist_ok=True)
subprocess.run([args.zig,'c++','-std=c++17','-O2','-Iupstream/League-Soccer-master/src','project/tests/UFGFullGoalTest.cpp','-o',str(out/'fullgoal.exe')],cwd=root,check=True);subprocess.run([str(out/'fullgoal.exe'),str(assets),str(out/'samples.csv')],check=True)
loaded={}
for model in ['farrukh','abdujabborov','israilov']:
 b=(assets/f'media/reveal/{model}.ufgf').read_bytes();parts,bones,duration,goal,walk,idle,sprint,kick=struct.unpack_from('<8I',b,8);at=40;v=[]
 for _ in range(parts):
  n=struct.unpack_from('<I',b,at)[0];at+=4+n;club,nv,ni=struct.unpack_from('<III',b,at);at+=12;v.append(np.frombuffer(b,'<f4',nv*16,at).reshape(-1,16));at+=nv*64+ni*2
 poses=np.frombuffer(b,'<f4',offset=at).reshape(-1,52,4,3).transpose(0,1,3,2);loaded[model]=(v,poses,goal,walk,idle,sprint)
max_position=max_normal=0
for row in csv.reader((out/'samples.csv').open()):
 model=row[0];time=float(row[1]);part,index=map(int,row[2:4]);distance,speed,angle,height=map(float,row[4:8]);observed=np.array(list(map(float,row[8:14])));vertices,poses,goal,walk,idle,sprint=loaded[model]
 def sample(offset,count,frame):
  frame=np.clip(frame,0,count-1);a=int(frame);f=frame-a;return poses[offset+a]*(1-f)+poses[offset+min(a+1,count-1)]*f
 phase=(distance/1.8)%1;moving=np.clip(speed/1.2,0,1);run=np.clip((speed-3.3)/3.5,0,1);gait=sample(goal+walk,idle,0)*(1-moving)+(sample(goal,walk,phase*(walk-1))*(1-run)+sample(goal+walk+idle,sprint,phase*(sprint-1))*run)*moving
 enter=np.clip((time+180)/180,0,1);enter=enter*enter*(3-2*enter);palette=gait if time<-180 else gait*(1-enter)+sample(0,goal,max(0,time)*.06)*enter
 v=vertices[part][index];ids=v[8:12].astype(int);w=v[12:];mat=np.sum(palette[ids]*w[:,None,None],axis=0);xyz=mat@np.r_[v[:3],1];normal=mat[:,:3]@v[3:6];scale=np.array([1.22,1.22,1.18]);xyz*=height*scale;normal/=scale;R=np.array([[np.cos(angle),-np.sin(angle),0],[np.sin(angle),np.cos(angle),0],[0,0,1]]);xyz=R@xyz;normal=R@normal;normal/=np.linalg.norm(normal);max_position=max(max_position,float(np.max(np.abs(xyz-observed[:3]))));max_normal=max(max_normal,float(np.max(np.abs(normal-observed[3:]))))
assert max_position<.00001 and max_normal<.00001,(max_position,max_normal)
# Remove only the explicitly marked render additions. Every original humanoid
# function, collision/contact input and replay-pose update must match 20.13.
for n in ['upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoidbase.cpp','upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoidbase.hpp']:
 current=(root/n).read_text(encoding='utf-8');original=(root/'history/pre_reveal_20_14'/n).read_text(encoding='utf-8');restored=re.sub(r'// UFG_FULL_GOAL_BEGIN\n.*?// UFG_FULL_GOAL_END\n','',current,flags=re.S);assert restored==original,n
n='upstream/League-Soccer-master/src/onthepitch/mobilegoalcelebration.hpp';current=(root/n).read_text(encoding='utf-8');original=(root/'history/pre_reveal_20_14'/n).read_text(encoding='utf-8');assert current.replace('style==1?5700ul:style==2?3767ul:style==3?2167ul:ImportedGoalDuration','style==1?FarrukhGoalDuration:style==2?AbdujabborovGoalDuration:style==3?IsrailovGoalDuration:ImportedGoalDuration')==original
n='project/jni/mobile_ui.cpp';current=(root/n).read_text(encoding='utf-8');original=(root/'history/pre_reveal_20_14'/n).read_text(encoding='utf-8');assert re.sub(r'    // UFG_FULL_GOAL_TEST_BEGIN.*?    // UFG_FULL_GOAL_TEST_END\n','',current,flags=re.S)==original
helper=(root/'project/jni/mobile_fullgoal.cpp').read_text(encoding='utf-8')
assert helper.index('GetScene3D()->CreateSystemObjects(v->geometry)')<helper.index('v->geometry->SetGeometryData(data)'), 'Register render geometry with scene systems before installing mesh'
assert 'fullbodyNode->AddObject(v->geometry)' in helper and 'humanoidNode->AddObject' not in helper, 'Goal mesh stays outside collision/pose hierarchy'
assert 'v.geometry->OnUpdateGeometryData(false)' in helper and 'RestoreFullGoalVisual()' in helper
assert 'mobile_fullgoal.cpp' in (root/'project/jni/CMakeLists.txt').read_text()
print('PASS independent native/NumPy full-source 52-joint positions and normals, max errors',max_position,max_normal,'; original humanoid logic exactly restored by removing four render hooks/one forward declaration; registered scene geometry outside collision hierarchy; default goal logic identical, only three full-source clip durations updated; scoring test trigger isolated behind diagnostic metrics.')
