// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),cp=require('child_process');const root=path.resolve(__dirname,'../..'),src=path.join(root,'upstream/League-Soccer-master/src');
const header=fs.readFileSync(path.join(src,'onthepitch/match.hpp'),'utf8'),cpp=fs.readFileSync(path.join(src,'onthepitch/match.cpp'),'utf8');
function method(s,sig){let a=s.indexOf(sig);if(a<0)throw Error(sig);let b=s.indexOf('{',a),d=0;for(let i=b;i<s.length;i++){if(s[i]==='{')d++;if(s[i]==='}'&&!--d)return s.slice(a,i+1);}throw Error(sig);}
const can=method(header,'bool CanSkipMobileGoalPresentation() const'),skip=method(header,'void SkipMobileGoalPresentation()'),trigger=method(cpp,'if(ufg::GoalReplayDue(');
const count=method(header,'int GetLastScorerGoalCount() const');
const from=cpp.indexOf('        mobileLastOwnGoal=ownGoal;'),to=cpp.indexOf('          std::string goalWord',from),credit=cpp.slice(from,to)+'}';
const code=`#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <map>
#include "onthepitch/mobilegoalcelebration.hpp"
struct Player{int id=7;int GetID(){return id;}};struct Team{Player* last=nullptr;Player* GetLastTouchPlayer(){return last;}};
struct Match{bool goalScored=true,pause=false,mobileGoalSkipRequested=false,mobileLastOwnGoal=false;unsigned long actualTime_ms=20000,goalScoredTimer=0;int replayEvents=0;Player* lastGoalScorer=nullptr;Team* teams[2];std::map<int,int> mobileScorerGoals;int GetLastGoalTeamID(){return 0;} ${count} ${can} ${skip}
void Credit(bool ownGoal){${credit}}void sig_OnExtendedReplayMoment(Match*){replayEvents++;}void MaybeReplay(){${trigger}}};
int main(){for(unsigned long t:{0ul,599ul,600ul,1000ul,6000ul,7220ul,7599ul,7600ul}){Match m;m.goalScoredTimer=t;auto stamp=m.actualTime_ms-t;m.SkipMobileGoalPresentation();assert(m.mobileGoalSkipRequested==(t>=600&&t<7600));m.MaybeReplay();assert(m.goalScoredTimer==t&&m.actualTime_ms-t==stamp);assert(m.replayEvents==(t>=600?1:0));m.MaybeReplay();assert(m.replayEvents==(t>=600?1:0));}
for(bool goal:{false,true})for(bool paused:{false,true}){Match m;m.goalScored=goal;m.pause=paused;m.goalScoredTimer=1200;m.SkipMobileGoalPresentation();assert(m.mobileGoalSkipRequested==(goal&&!paused));}
Player first,other;other.id=42;Team team;team.last=&first;Match m;m.teams[0]=&team;assert(m.GetLastScorerGoalCount()==0);m.Credit(false);assert(m.GetLastScorerGoalCount()==1);m.Credit(false);assert(m.GetLastScorerGoalCount()==2);team.last=&other;m.Credit(false);assert(m.GetLastScorerGoalCount()==1);m.Credit(true);assert(m.GetLastScorerGoalCount()==1&&m.mobileLastOwnGoal);m.lastGoalScorer=&first;assert(m.GetLastScorerGoalCount()==2);m.lastGoalScorer=nullptr;assert(m.GetLastScorerGoalCount()==0);
puts("PASS exact native goal skip/scorer bookkeeping: 600ms guard, pause/stale/no-goal, natural 7600ms replay, one event, unchanged timestamps; per-player 1/2-goal count, different scorer, own goal not credited, null metadata.");}`;
const out=path.join(root,'project/verification/host'),file=path.join(out,'goal_skip.cpp'),exe=path.join(out,'goal_skip.exe');fs.writeFileSync(file,code);
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-Wno-ignored-attributes','-include',path.join(__dirname,'UFGHostCompat.hpp'),'-I'+src,'-I'+path.join(root,'deps/boost'),'-I'+path.join(root,'deps/include'),'-I'+path.join(root,'deps/SDL2/include'),file,'-o',exe],{stdio:'inherit'});cp.execFileSync(exe,[],{stdio:'inherit'});
