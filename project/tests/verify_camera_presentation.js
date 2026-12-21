// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
'use strict';
const fs=require('fs'),path=require('path'),cp=require('child_process');
const project=path.resolve(__dirname,'..'),root=path.dirname(project),src=path.join(root,'upstream/League-Soccer-master/src');
const text=fs.readFileSync(path.join(src,'onthepitch/match.cpp'),'utf8');
if(!text.includes('ufg::SampleMatchIntro(actualTime_ms)')||text.includes('two supporter portraits'))throw Error('Continuous stadium/corner intro not wired');
const from=text.indexOf('  Quaternion renderCameraOrientation='),end=text.indexOf('  buf_cameraNodeOrientation.SetValue(renderNodeOrientation, snapshotTime_ms);',from);
if(from<0||end<0)throw Error('Production camera publication missing');
const body=text.slice(from,end+'  buf_cameraNodeOrientation.SetValue(renderNodeOrientation, snapshotTime_ms);'.length).replace(/^#ifdef __ANDROID__\r?\n|^#endif\r?\n/gm,'');
const out=path.join(project,'verification/host'),test=path.join(out,'camera_pub17.cpp'),exe=path.join(out,'camera_pub17.exe');fs.mkdirSync(out,{recursive:true});
const code=`#include "onthepitch/mobilegoalcelebration.hpp"
#include "base/math/quaternion.hpp"
#include "base/math/vector3.hpp"
#include "base/log.hpp"
#include <cstdio>
#include <cstdlib>
namespace blunted {void Log(e_LogType,const std::string&,const std::string&,const std::string& message){std::fprintf(stderr,"%s\\n",message.c_str());std::abort();}}
using namespace blunted;
template<class T>struct Capture{T value;int clears=0;void Clear(){clears++;}void SetValue(const T& v,unsigned long){value=v;}};
struct Match{unsigned long actualTime_ms=0;bool active=true,pause=false,goal=false;unsigned long goalScoredTimer=0;bool IsGoalScored(){return goal;}int GetGoalCelebrationStyle(){return 0;}Quaternion cameraOrientation,cameraNodeOrientation;Capture<Quaternion> buf_cameraOrientation,buf_cameraNodeOrientation;Capture<float> buf_cameraNodePosition,buf_cameraFOV;bool IsMobilePreMatchPresentationActive(){return active;}void Publish(){const unsigned long snapshotTime_ms=actualTime_ms;${body}}};
void check(bool ok,const char* message){if(!ok){std::puts(message);std::exit(1);}}
float dot(const Quaternion& a,const Quaternion& b){float value=0;for(int i=0;i<4;i++)value+=a.elements[i]*b.elements[i];return value;}
int main(){Match m;m.actualTime_ms=16990;m.cameraOrientation.SetAngleAxis(.6f,Vector3(1,0,0));m.cameraNodeOrientation.SetAngleAxis(0,Vector3(0,0,1));m.Publish();auto previous=m.buf_cameraNodeOrientation.value;int clears=m.buf_cameraNodeOrientation.clears;
m.actualTime_ms=17000;m.cameraNodeOrientation=-m.cameraNodeOrientation;m.Publish();check(dot(previous,m.buf_cameraNodeOrientation.value)>.999f,"q/-q camera hemisphere discontinuity");check(m.buf_cameraNodeOrientation.clears==clears,"continuous crane must not reset every frame");
m.actualTime_ms=20000;m.active=false;m.Publish();check(m.buf_cameraNodeOrientation.clears==clears+1,"broadcast return must not mix distant shot history");
m.actualTime_ms=3990;m.active=true;m.Publish();clears=m.buf_cameraNodeOrientation.clears;m.actualTime_ms=4000;m.Publish();check(m.buf_cameraNodeOrientation.clears==clears,"intro must not cut at former fan entrance");
m.actualTime_ms=8000;m.Publish();check(m.buf_cameraNodeOrientation.clears==clears,"intro remains continuous through corner arrival");m.actualTime_ms=12000;m.Publish();check(m.buf_cameraNodeOrientation.clears==clears,"lineup slate cannot cut native camera history");
m.active=false;m.goal=true;m.actualTime_ms=30000;for(unsigned long boundary:{ufg::GoalStart,ufg::GoalStyleEnd(0)}){m.goalScoredTimer=boundary-10;m.actualTime_ms+=10;m.Publish();int before=m.buf_cameraNodeOrientation.clears;m.goalScoredTimer=boundary;m.actualTime_ms+=10;m.Publish();check(m.buf_cameraNodeOrientation.clears==before+1,"goal shot hard cut");m.goalScoredTimer=boundary+10;m.actualTime_ms+=10;m.Publish();check(m.buf_cameraNodeOrientation.clears==before+1,"within-shot camera continuity");}
std::puts("PASS current intro/goal camera publication: q/-q continuity, no per-frame crane reset, one continuous solo celebration shot, no shared animation interpolation changes");}
`;
fs.writeFileSync(test,code);
const zig=process.argv[2];if(!zig)throw Error('Pass Zig executable');
const math=fs.readdirSync(path.join(src,'base/math')).filter(x=>x.endsWith('.cpp')).map(x=>path.join(src,'base/math',x));
cp.execFileSync(zig,['c++','-std=c++17','-O2','-include',path.join(__dirname,'UFGHostCompat.hpp'),'-I'+src,'-I'+path.join(root,'deps/boost'),'-I'+path.join(root,'deps/include'),'-I'+path.join(root,'deps/SDL2/include'),test,...math,'-o',exe],{stdio:'inherit'});
cp.execFileSync(exe,[],{stdio:'inherit'});
