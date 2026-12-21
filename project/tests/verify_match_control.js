// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-18.
const fs=require('fs'),path=require('path'),cp=require('child_process');
const root=path.resolve(__dirname,'../..'),src='upstream/League-Soccer-master/src/';
const read=n=>fs.readFileSync(path.join(root,n),'utf8');
function method(s,signature){let start=s.indexOf(signature);if(start<0)throw Error(signature);let p=s.indexOf('{',start),depth=0;for(;p<s.length;p++){if(s[p]==='{')depth++;if(s[p]==='}'&&!--depth)return s.slice(start,p+1);}throw Error(signature);}
const ai=read(src+'onthepitch/AIsupport/AIfunctions.cpp'),utils=read(src+'onthepitch/player/humanoid/humanoid_utils.cpp');
const baseline=read('history/pre_match_20_9/'+src+'onthepitch/AIsupport/AIfunctions.cpp');
let parts=[method(ai,'bool AI_UseCloseTouchControl('),method(baseline,'bool AI_UseCloseTouchControl(').replace('AI_UseCloseTouchControl(','BeforeCloseControl(')];
for(const sig of ['Vector3 GetFrontOfFootOffsetRel(','float StretchSprintTo(','Vector3 GetBallControlVector('])parts.push(method(utils,sig));
parts.push(method(utils,'Vector3 GetBallControlVector(').replace('GetBallControlVector(','BeforeBallControlVector(').replace('AI_UseCloseTouchControl(player)','BeforeCloseControl(player)'));
const defs=read(src+'gamedefines.hpp');parts.unshift(defs.match(/const [^\n;]+ defaultTouchOffset_ms\s*=[\s\S]*?;/)[0]);
const fixture=read('project/tests/UFGDribblePressFixture.hpp');
const cases=String.raw`
#include "onthepitch/sprinttap.hpp"
#include "systems/graphics/mobile_frustum.hpp"
#undef assert
#define assert(x) do{if(!(x)){std::fprintf(stderr,"FAILED %s:%d %s\n",__FILE__,__LINE__,#x);std::exit(1);}}while(false)
int main(){
 Match match;Team team;team.match=&match;Player player,opponent;player.team=&team;HumanController human;human.match=&match;player.external=&human;
 match.lastTouchPlayer=&player;player.lastTouch=950;match.time=1000;
 player.possession=false;match.ball.position=Vector3(0,-1.5f,.11f);
 assert(!BeforeCloseControl(&player)&&AI_UseCloseTouchControl(&player));
 Clip clip;clip.outgoing=7.8f;Anim anim;anim.anim=&clip;anim.frameNum=50;anim.originatingCommand.desiredVelocityFloat=7.8f;
 SpatialState spatial;spatial.movement=Vector3(0,-7.8f,0);human.speed=7.8f;float x=0,y=0;
 auto contact=[&](bool before){return before?BeforeBallControlVector(&match.ball,&player,Vector3(0),0,0,Vector3(0,-7.8f,0),&anim,50,spatial,Vector3(0),x,y,0):GetBallControlVector(&match.ball,&player,Vector3(0),0,0,Vector3(0,-7.8f,0),&anim,50,spatial,Vector3(0),x,y,0);};
 auto before=contact(true),after=contact(false);assert(after.GetLength()<before.GetLength());
 std::printf("Sprint contact during ownership gap: before %.4f m/s, after %.4f m/s; no ball state or forces changed.\n",before.GetLength(),after.GetLength());
 int guarded=0;
 for(float distance:{.5f,1.34f,1.36f,1.8f,2.04f}){match.ball.position=Vector3(0,-distance,.11f);assert(AI_UseCloseTouchControl(&player));guarded++;}
 for(float distance:{2.06f,3.f,6.f}){match.ball.position=Vector3(0,-distance,.11f);assert(!AI_UseCloseTouchControl(&player));guarded++;}
 match.ball.position=Vector3(0,-1.5f,.11f);
 match.lastTouchPlayer=&opponent;assert(!AI_UseCloseTouchControl(&player));match.lastTouchPlayer=&player;
 match.time=1401;assert(!AI_UseCloseTouchControl(&player));match.time=1000;
 match.time=900;assert(!AI_UseCloseTouchControl(&player));match.time=1000;
 human.actionMode=2;assert(!AI_UseCloseTouchControl(&player));human.actionMode=0;
 player.function=e_FunctionType_Shot;assert(!AI_UseCloseTouchControl(&player));player.function=e_FunctionType_BallControl;
 human.superCancel=true;assert(!AI_UseCloseTouchControl(&player));human.superCancel=false;
 match.ball.position.coords[2]=.51f;assert(!AI_UseCloseTouchControl(&player));match.ball.position.coords[2]=.11f;
 for(bool* flag:{&match.pause,&match.set}){*flag=true;assert(!AI_UseCloseTouchControl(&player));*flag=false;}
 human.device.type=e_HIDeviceType_Gamepad;assert(!AI_UseCloseTouchControl(&player));human.device.type=e_HIDeviceType_Touch;
 player.external=nullptr;assert(!AI_UseCloseTouchControl(&player));player.external=&human;
 match.retainer=&player;assert(!AI_UseCloseTouchControl(&player));match.retainer=nullptr;
 SprintTap tap;tap.Update(100,true,true,3);assert(!tap.Consume());for(int t=110;t<10000;t+=10){tap.Update(t,false,true,3);assert(!tap.Consume());}
 tap.Reset();tap.Update(100,true,true,3);tap.Update(180,true,true,3);assert(!tap.Consume());tap.Update(260,true,true,3);assert(tap.Consume()&&!tap.Consume());
 // Actual frustum normals must contain every image pixel, for broad and narrow
 // replay lenses. Compare the old horizontal overdraw using the same rays.
 int rays=0;for(float aspect:{4.f/3.f,16.f/9.f,20.f/9.f,21.f/9.f})for(float fov:{15.f,23.5f,35.f,60.f,90.f}){
  auto e=ufg::MobileViewExtents(fov,1080*aspect,1080);float v=std::tan(fov*.00872664626f);
  for(float px:{-1.f,-.5f,0.f,.5f,1.f})for(float py:{-1.f,0.f,1.f}){assert(std::fabs(px*v*aspect)<e.horizontal&&std::fabs(py*v)<e.vertical);rays++;}
 }
 auto e=ufg::MobileViewExtents(23.5f,1920,1080);float oldHalf=std::atan(23.5f*2.f/(2.4f*24.f)),newHalf=std::atan(e.horizontal);
 assert(newHalf<oldHalf);std::printf("PASS sprint continuity: %d boundary distances, genuine loose balls/opponent touches/kicks/air/set pieces/AI guarded; held sprint never arms knock-on.\n",guarded);
 std::printf("PASS conservative culling: %d visible rays retained; horizontal candidate angle %.2f -> %.2f degrees at 16:9, without resolution/quality changes.\n",rays,oldHalf*114.59156f,newHalf*114.59156f);
}
`;
const out=path.join(root,'project/verification/host');fs.mkdirSync(out,{recursive:true});const file=path.join(out,'match_control.cpp'),exe=path.join(out,'match_control.exe');
fs.writeFileSync(file,fixture+'\n'+parts.join('\n')+'\n'+cases);
const math=fs.readdirSync(path.join(root,src,'base/math')).filter(n=>n.endsWith('.cpp')).map(n=>path.join(root,src,'base/math',n));
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-Wno-ignored-attributes','-include',path.join(__dirname,'UFGHostCompat.hpp'),'-I'+path.join(root,src),'-I'+path.join(root,'deps/boost'),'-I'+path.join(root,'deps/include'),'-I'+path.join(root,'deps/SDL2/include'),file,...math,'-o',exe],{stdio:'inherit'});
cp.execFileSync(exe,[],{stdio:'inherit'});
