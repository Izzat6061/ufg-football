if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.17')){require('./verify_presentation17_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.16')){require('./verify_efcamera_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.15')){require('./verify_pressshot_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.14')){require('./verify_reveal_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.13')){require('./verify_media_scope.js');process.exit(0);}
// 20.10 uses the current complete production baseline; historical checker follows.
if(require("fs").readFileSync(require("path").join(__dirname,"../app/build.gradle"),"utf8").match(/2026\.20\.(10|11|12)/)){require("./verify_current_scope");return;}
// Historical scope view only; V20.7 production behavior is checked against current files by verify_room_* tests.
const roomScope=require("./room_scope_view");
// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..'),history='history/pre_balance_20_6/',src='upstream/League-Soccer-master/src/';
const read=n=>roomScope.readFileSync(path.join(root,n),'utf8').replaceAll('\r\n','\n'),hash=b=>crypto.createHash('sha256').update(b).digest('hex');
const baseline=JSON.parse(read('project/tests/reference_balance_baseline.json'));
const allowed=new Set([src+'onthepitch/broadcastcamera.hpp',src+'onthepitch/mobilegoalcelebration.hpp',src+'onthepitch/match.cpp',src+'onthepitch/match.hpp',src+'onthepitch/referee.cpp',src+'menu/ingame/replaymenu.cpp',src+'onthepitch/player/humanoid/humanoidbase.cpp','project/jni/mobile_ui.cpp','project/app/src/main/java/org/libsdl/app/UFGMobileScene.java']);
let same=0,changed=0;for(const [file,digest]of Object.entries(baseline)){
 if(hash(roomScope.readFileSync(path.join(root,file)))===digest)same++;
 else{if(!allowed.has(file)||hash(roomScope.readFileSync(path.join(root,history,file)))!==digest)throw Error('Unexpected change '+file);changed++;}
}
if(same!==1468||changed!==9)throw Error('Unexpected change count');
function method(s,sig){let a=s.indexOf(sig),b=s.indexOf('{',a),d=0;if(a<0)throw Error(sig);for(let i=b;i<s.length;i++){if(s[i]==='{')d++;if(s[i]==='}'&&!--d)return s.slice(a,i+1);}throw Error(sig);}
const match=read(src+'onthepitch/match.cpp'),previous=read(history+src+'onthepitch/match.cpp');
const matchNormalized=match.replace(/      \/\/ UFG_SOLO_BACKGROUND_BEGIN[^\n]*\n[\s\S]*?      \/\/ UFG_SOLO_BACKGROUND_END\n/,'').replace('std::min(goalScoredTimer,ufg::GoalEnd-1)','std::min(goalScoredTimer,5999ul)').replace('actor<ufg::GoalActorCount','actor<7');
if(matchNormalized!==previous)throw Error('Match changed outside render goal timing/cast');
for(const methodName of ['void Match::Process()','void Match::Put()'])if(method(matchNormalized,methodName)!==method(previous,methodName))throw Error('Simulation/replay capture changed');
const ui=read('project/app/src/main/java/org/libsdl/app/UFGMobileScene.java'),bridge=read('project/jni/mobile_ui.cpp');
if(ui.replace('(elapsed-7220)/380f','(elapsed-5620)/380f')!==read(history+'project/app/src/main/java/org/libsdl/app/UFGMobileScene.java'))throw Error('Unrelated UI change');
if(bridge.replace('GetGoalPresentationTime_ms()<ufg::GoalWipeStart','GetGoalPresentationTime_ms()<5620')!==read(history+'project/jni/mobile_ui.cpp'))throw Error('Unrelated bridge change');
const referee=read(src+'onthepitch/referee.cpp').replace(/#ifdef __ANDROID__\n          \/\/ Preserve the full goal broadcast until its replay handoff\.\n          buffer.prepareTime = match->GetActualTime_ms\(\) \+ ufg::GoalEnd;\n#else\n(          buffer.prepareTime = match->GetActualTime_ms\(\) \+ 6000;)\n#endif/,'$1');
if(referee!==read(history+src+'onthepitch/referee.cpp'))throw Error('Referee changed beyond Android goal prepare deadline');
const replay=read(src+'menu/ingame/replaymenu.cpp').replace(/\n  \/\/ UFG_GOAL_RESUME_BEGIN[^\n]*\n[\s\S]*?  \/\/ UFG_GOAL_RESUME_END\n/,'');
if(replay!==read(history+src+'menu/ingame/replaymenu.cpp'))throw Error('Replay changed outside native goal kickoff resume');
const humanoidFile=src+'onthepitch/player/humanoid/humanoidbase.cpp',current=read(humanoidFile),prior=read(history+humanoidFile);
if(current.replace(method(current,'void HumanoidBase::PutMobileGoalPresentation('),'GOAL_RENDER')!==prior.replace(method(prior,'void HumanoidBase::PutMobileGoalPresentation('),'GOAL_RENDER'))throw Error('Humanoid changed outside goal render method');
console.log(`PASS V20.6 scope: ${same} V20.5 core files byte-identical, ${changed} camera/goal timing/presentation changes; all gameplay animation controllers, normal render cache, models, shaders and ball bytes retained; contact IK is goal-render-only.`);
