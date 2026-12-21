// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),cp=require('child_process');const root=path.resolve(__dirname,'../..'),src=path.join(root,'upstream/League-Soccer-master/src');
const read=f=>fs.readFileSync(path.join(src,f),'utf8');const ref=read('onthepitch/referee.cpp'),match=read('onthepitch/match.cpp'),header=read('onthepitch/match.hpp'),replay=read('menu/ingame/replaymenu.cpp');
function method(s,sig){let a=s.indexOf(sig),b=s.indexOf('{',a),d=0;if(a<0)throw Error(sig);for(let i=b;i<s.length;i++){if(s[i]==='{')d++;if(s[i]==='}'&&!--d)return s.slice(a,i+1);}throw Error(sig);}
const goalSchedule=ref.match(/buffer.prepareTime = match->GetActualTime_ms\(\) \+ ufg::GoalEnd;/)?.[0];
const prepareGate=ref.match(/if \(buffer.prepareTime == match->GetActualTime_ms\(\)\)/)?.[0];
const resume=replay.slice(replay.indexOf('  // UFG_GOAL_RESUME_BEGIN'),replay.indexOf('  // UFG_GOAL_RESUME_END'));
const tick=match.slice(match.indexOf('    actualTime_ms += 10;'),match.indexOf('    if (IsInPlay() && !IsInSetPiece()) {',match.indexOf('    actualTime_ms += 10;')));
if(!goalSchedule||!prepareGate||!resume.includes('AlterSetPiecePrepareTime')||!tick.includes('goalScoredTimer += 10'))throw Error('Native goal handoff extraction missing');
if(match.indexOf('referee->Process();')>match.indexOf('    actualTime_ms += 10;'))throw Error('Referee/tick ordering changed');
if(!method(ref,'void Referee::PrepareSetPiece(').includes('match->ResetSituation(buffer.restartPos)'))throw Error('Native prepare no longer resets situation');
if(replay.indexOf('// UFG_GOAL_RESUME_END')>replay.indexOf('match->Pause(false)'))throw Error('Kickoff must be scheduled before resume');
const code=`#undef NDEBUG
#include <cassert>
#include <cstdio>
#include "onthepitch/mobilegoalcelebration.hpp"
struct Match;
struct Referee{Match* match;struct{unsigned long prepareTime=0,startTime=0;}buffer;int resets=0;void Schedule();void Process();void AlterSetPiecePrepareTime(unsigned long t){buffer.prepareTime=t;buffer.startTime=t+2000;}};
struct Match{bool goalScored=true,pause=false,mobileGoalSkipRequested=false;unsigned long actualTime_ms=20000,goalScoredTimer=0;int replayEvents=0;Referee* referee=nullptr;
 bool IsGoalScored(){return goalScored;}unsigned long GetActualTime_ms(){return actualTime_ms;}Referee* GetReferee(){return referee;}
 ${method(header,'bool CanSkipMobileGoalPresentation() const')} ${method(header,'void SkipMobileGoalPresentation()')}
 void sig_OnExtendedReplayMoment(Match*){replayEvents++;}
 void Tick(){if(pause)return;referee->Process();${tick}if(goalScored){${method(match,'if(ufg::GoalReplayDue(')}}}
};
void Referee::Schedule(){${goalSchedule}buffer.startTime=buffer.prepareTime+2000;}
void Referee::Process(){${prepareGate}{resets++;match->goalScored=false;}}
struct Replay{Match* match;bool mobileBroadcast=true;void Close(){${resume}match->pause=false;}};
int main(){for(unsigned long skipAt:{0ul,600ul,1000ul,6000ul,7200ul}){Match m;Referee ref{&m};m.referee=&ref;ref.Schedule();assert(ref.buffer.prepareTime==m.actualTime_ms+7600);
 for(int i=0;i<800&&!m.pause;i++){if(skipAt&&m.goalScoredTimer>=skipAt)m.SkipMobileGoalPresentation();m.Tick();}
 assert(m.pause&&m.replayEvents==1&&m.goalScored&&ref.resets==0);auto clock=m.actualTime_ms,goalClock=m.goalScoredTimer;
 for(int i=0;i<100;i++)m.Tick();assert(m.actualTime_ms==clock&&m.goalScoredTimer==goalClock);
 Replay page{&m};page.Close();assert(m.actualTime_ms==clock&&m.goalScoredTimer==goalClock&&ref.buffer.prepareTime==clock);
 m.Tick();assert(!m.goalScored&&ref.resets==1&&m.goalScoredTimer==0);for(int i=0;i<900;i++)m.Tick();assert(m.replayEvents==1&&ref.resets==1);
 }puts("PASS native goal handoff: complete 7600ms scene before referee reset; natural and four early skips resume original kickoff once, no repeated celebration/replay and no clock rewrite.");}
`;
const out=path.join(root,'project/verification/host'),file=path.join(out,'goal_handoff.cpp'),exe=path.join(out,'goal_handoff.exe');fs.mkdirSync(out,{recursive:true});fs.writeFileSync(file,code);
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-Wno-ignored-attributes','-include',path.join(__dirname,'UFGHostCompat.hpp'),'-I'+src,'-I'+path.join(root,'deps/boost'),'-I'+path.join(root,'deps/include'),'-I'+path.join(root,'deps/SDL2/include'),file,'-o',exe],{stdio:'inherit'});cp.execFileSync(exe,[],{stdio:'inherit'});
