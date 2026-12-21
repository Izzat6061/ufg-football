// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Executes the exact production goal-render method on the shipped 13-bone rig,
// with native keyframe interpolation and the existing authored gait templates.
const fs=require('fs'),path=require('path'),cp=require('child_process');const root=path.resolve(__dirname,'../..'),src=path.join(root,'upstream/League-Soccer-master/src');
function method(s,sig){let a=s.indexOf(sig),b=s.indexOf('{',a),d=0;if(a<0)throw Error(sig);for(let i=b;i<s.length;i++){if(s[i]==='{')d++;if(s[i]==='}'&&!--d)return s.slice(a,i+1);}throw Error(sig);}
const render=method(fs.readFileSync(path.join(src,'onthepitch/player/humanoid/humanoidbase.cpp'),'utf8'),'void HumanoidBase::PutMobileGoalPresentation(').replace(/^#ifdef __ANDROID__\r?\n|^#endif\r?\n/gm,'');
const interpolation=method(fs.readFileSync(path.join(src,'utils/animation.cpp'),'utf8'),'void Animation::GetInterpolatedValues(');
const xml=fs.readFileSync(path.join(root,'project/app/src/main/assets/media/objects/players/player.object'),'utf8'),nodes=[],stack=[];
for(const token of xml.matchAll(/<node>|<\/node>|<name>([^<]+)<\/name>|<position>([^<]+)<\/position>/g)){
 if(token[0]==='<node>'){let n={name:'',position:[0,0,0],parent:stack.at(-1)};nodes.push(n);stack.push(n);}else if(token[0]==='</node>')stack.pop();else if(stack.length){let n=stack.at(-1);if(token[1]&&!n.name)n.name=token[1];if(token[2])n.position=token[2].split(',').map(Number);}
}
const names=['body','middle','neck','left_shoulder','left_elbow','right_shoulder','right_elbow','left_thigh','left_knee','left_ankle','right_thigh','right_knee','right_ankle'];
const rig=names.map(name=>{const n=nodes.find(n=>n.name===name);if(!n)throw Error(name);return `h.nodeMap["${name}"]=std::make_shared<Node>();h.nodeMap["${name}"]->name="${name}";h.nodeMap["${name}"]->parent=h.nodeMap["${n.parent?.name||'player'}"];h.nodeMap["${name}"]->position=Vector3(${n.position.join(',')})*scale;h.nodeMap["${name}"]->restPosition=h.nodeMap["${name}"]->position;`;}).join('\n');
const cases=String.raw`
void check(bool ok,const char* message){if(!ok){std::fprintf(stderr,"FAIL contact: %s\n",message);std::exit(1);}}
void normalPutPositions(HumanoidBase& h){for(auto& entry:h.nodeMap)entry.second->position=entry.second->restPosition;}
void rig(HumanoidBase& h,Player* player,AnimCollection* animations,float scale){h.player=player;h.anims=animations;h.humanoidNode=std::make_shared<Node>();h.humanoidNode->name="player";h.nodeMap["player"]=h.humanoidNode;UFG_RIG_INIT}
GoalScene sceneFor(int side,float height){std::vector<GoalActor> players;for(int i=0;i<11;i++)players.push_back({i,0,i==10,Vector3(-side*(37.f-i*.5f),i*.4f,0),height});for(int i=0;i<11;i++)players.push_back({11+i,1,i==10,Vector3(-side*(50.f-i*.6f),i*.2f,0),height});return BuildGoalScene(42,0,0,side,players,55,36);}
void emit(const GoalScene& scene,std::array<HumanoidBase,GoalActorCount>& actors){std::printf("[");bool first=true;for(int t:{900,1500,2400,2900,3370,3750,3950,4350,4800,5500,6500,7350}){auto c=SampleGoalCamera(scene,t);std::printf("%s{\"t\":%d,\"camera\":[%f,%f,%f],\"focus\":[%f,%f,%f],\"fov\":%f,\"actors\":[",first?"":",",t,c.position.coords[0],c.position.coords[1],c.position.coords[2],c.focus.coords[0],c.focus.coords[1],c.focus.coords[2],c.fov);first=false;
 for(int actor=0;actor<GoalActorCount;actor++){auto& h=actors[actor];normalPutPositions(h);h.PutMobileGoalPresentation(scene,actor,t);auto p=h.humanoidNode->GetPosition();auto torso=h.nodeMap["middle"]->GetDerivedPosition();std::printf("%s{\"position\":[%f,%f,%f],\"torso\":[%f,%f,%f],\"nodes\":[",actor?",":"",p.coords[0],p.coords[1],p.coords[2],torso.coords[0],torso.coords[1],torso.coords[2]);for(int b=0;b<GoalBoneCount;b++){auto n=h.nodeMap[GoalBoneName(b)];auto v=n->GetPosition();auto q=n->GetRotation();std::printf("%s[%f,%f,%f,%f,%f,%f,%f]",b?",":"",v.coords[0],v.coords[1],v.coords[2],q.elements[0],q.elements[1],q.elements[2],q.elements[3]);}std::printf("]}");}std::printf("]}");}std::puts("]");}
int main(int argc,char** argv){
 const std::string assets="project/app/src/main/assets/media/animations/templates/";
 Animation idle(assets+"idleD000.anim",0),walk(assets+"dribbleD000.anim",3.5f),run(assets+"walkD000.anim",5);AnimCollection animations;animations.clips={&idle,&walk,&run};
 long frames=0,feet=0;float maxFootError=0,maxStoppedShift=0;
 for(int side:{-1,1})for(float height:{1.70f,1.85f,2.f}){
  auto scene=sceneFor(side,height);std::array<Player,GoalActorCount> players;std::array<HumanoidBase,GoalActorCount> actors;for(int i=0;i<GoalActorCount;i++){players[i].id=scene.actors[i].id;rig(actors[i],&players[i],&animations,height/1.85f);}
  if(argc>1&&std::string(argv[1])=="--frames"&&side==-1&&height==1.85f){emit(scene,actors);return 0;}
  const int applied=idle.applies+walk.applies+run.applies;actors[0].PutMobileGoalPresentation(scene,-1,1000);check(actors[0].hidden==1&&idle.applies+walk.applies+run.applies==applied,"background exclusion only calls existing render Hide");
  std::array<std::array<Vector3,2>,GoalActorCount> lastFeet;
  for(int t=600;t<7600;t+=10){
   for(int actor=0;actor<GoalActorCount;actor++){normalPutPositions(actors[actor]);actors[actor].PutMobileGoalPresentation(scene,actor,t);}
   for(int actor=0;actor<GoalActorCount;actor++){
    const auto p=SampleGoalPose(scene,actor,t);auto& h=actors[actor];check(h.goalRenderWalk==&walk&&h.goalRenderIdle==&idle&&h.goalRenderRun==&run,"native 0/3.5/5 clip selection");
    for(int b=0;b<GoalBoneCount;b++)check(std::fabs(h.nodeMap[GoalBoneName(b)]->GetRotation().GetMagnitude()-1)<.001f,"unit render quaternion");
    for(int foot=0;foot<2;foot++){auto n=h.nodeMap[foot==0?"left_ankle":"right_ankle"];auto point=n->GetDerivedPosition();if(p.plantLegs){float error=(point-p.footTargets[foot]).GetLength();maxFootError=std::max(maxFootError,error);if(error>.025f)std::fprintf(stderr,"foot actor%d t%d height%.2f error%.4f\n",actor,t,height,error);check(error<.025f,"planted/swing ankle follows contact target");check((n->GetDerivedRotation()*Vector3(0,0,1)).coords[2]>.999f,"flat foot sole");feet++;}
     if(t>5500){float shift=(point-lastFeet[actor][foot]).Get2D().GetLength();maxStoppedShift=std::max(maxStoppedShift,shift);check(shift<.001f,"no running or foot sliding in settled SIUU stance");}lastFeet[actor][foot]=point;
    }
    frames++;
   }
  }
 }

 for(float distance:{0.f,.1f,.5f,1.f,3.f})for(unsigned time:{0u,100u,10000u})check(GoalGaitPhase(distance,1.2f,240,time,true)==GoalGaitPhase(distance,1.2f,240,0,true),"gait is distance-driven, not wall-time driven");
 std::printf("PASS exact native solo goal render: %ld actor frames, %ld foot targets; real 13-bone rig and authored native gait templates, three heights/both sides; max foot error %.5fm, stopped foot shift %.7fm; one scorer only, distance-driven slow corner jog and planted SIUU landing.\n",frames,feet,maxFootError,maxStoppedShift);
}

`.replace('UFG_RIG_INIT',rig);
const out=path.join(root,'project/verification/host'),file=path.join(out,'goal_contact.cpp'),exe=path.join(out,'goal_contact.exe');fs.mkdirSync(out,{recursive:true});fs.writeFileSync(file,fs.readFileSync(path.join(__dirname,'UFGGoalRenderFixture.hpp'),'utf8')+'\n'+interpolation+'\n'+render+'\n'+cases);
const math=fs.readdirSync(path.join(src,'base/math')).filter(f=>f.endsWith('.cpp')).map(f=>path.join(src,'base/math',f));
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-Wno-ignored-attributes','-include',path.join(__dirname,'UFGHostCompat.hpp'),'-I'+src,'-I'+path.join(root,'deps/boost'),'-I'+path.join(root,'deps/include'),'-I'+path.join(root,'deps/SDL2/include'),file,...math,'-o',exe],{stdio:'inherit'});cp.execFileSync(exe,[],{cwd:root,stdio:'inherit'});
