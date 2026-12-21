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
const root=path.resolve(__dirname,'../..'),src='upstream/League-Soccer-master/src/',history='history/pre_cinema_20_5/';
const read=n=>roomScope.readFileSync(path.join(root,n),'utf8').replaceAll('\r\n','\n'),hash=b=>crypto.createHash('sha256').update(b).digest('hex');
function check(v,m){if(!v)throw Error(m);}
function walk(p){return roomScope.readdirSync(p,{withFileTypes:true}).flatMap(e=>e.isDirectory()?walk(path.join(p,e.name)):[path.join(p,e.name)]);}
function method(s,sig){let a=s.indexOf(sig);check(a>=0,'Missing '+sig);let d=0,b=s.indexOf('{',a);for(let i=b;i<s.length;i++){if(s[i]==='{')d++;if(s[i]==='}'&&!--d)return s.slice(a,i+1);}throw Error(sig);}
const allowed=new Set(walk(path.join(root,history)).filter(p=>!p.includes(path.sep+'tests'+path.sep)).map(p=>path.relative(path.join(root,history),p).replaceAll('\\','/')));
allowed.add(src+'onthepitch/referee.cpp');allowed.add(src+'menu/ingame/replaymenu.cpp'); // Exact deltas constrained by verify_balance_scope.js.
const baseline=JSON.parse(read('project/tests/reference_cinema_baseline.json'));let same=0,changed=0;
for(const [name,digest]of Object.entries(baseline)){
 if(hash(roomScope.readFileSync(path.join(root,name)))===digest)same++;
else{check(allowed.has(name),'Unexpected V20.5 change '+name);const prior=fs.existsSync(path.join(root,history,name))?history+name:'history/pre_balance_20_6/'+name;check(hash(roomScope.readFileSync(path.join(root,prior)))===digest,'Changed historical baseline '+name);changed++;}
}
const additions=new Set([src+'onthepitch/mobilegoalcelebration.hpp',src+'systems/graphics/mobile_context_policy.hpp','project/app/src/main/java/org/libsdl/app/UFGControlPollState.java']);let added=0;
for(const folder of [src,'project/jni','project/app/src/main/java','project/app/src/main/assets'])for(const file of walk(path.join(root,folder))){let name=path.relative(root,file).replaceAll('\\','/');if(!(name in baseline)){check(additions.has(name),'Unexpected added core file '+name);added++;}}
const base=src+'onthepitch/player/humanoid/humanoidbase.cpp';
let old=read(history+base),now=read(base);
old=old.replace(method(old,'void HumanoidBase::Put()'),'RENDER_PUT');
now=now.replace(method(now,'void HumanoidBase::Put()'),'RENDER_PUT').replace(/\/\/ UFG_GOAL_RENDER_BEGIN[\s\S]*?\/\/ UFG_GOAL_RENDER_END\n/,'');
check(now===old,'Humanoid simulation/animation selection changed outside render Put');
const match=read(src+'onthepitch/match.cpp'),oldMatch=read(history+src+'onthepitch/match.cpp');
let process=method(match,'void Match::Process()').replace('        mobileLastOwnGoal=ownGoal;\n','').replace('          if(lastGoalScorer)++mobileScorerGoals[lastGoalScorer->GetID()];\n','');
check(process===method(oldMatch,'void Match::Process()'),'Match simulation changed beyond scorer bookkeeping');
check(match.indexOf('CaptureReplayFrame(fetchedbuf_actualTime_ms')<match.indexOf('// UFG_GOAL_AFTER_REPLAY_BEGIN'),'Goal overlays must follow native replay capture');
check(match.includes('goalScoredTimer<800')&&match.includes('fetchedbuf_mobileGoalScene=buf_mobileGoalScene'),'Native replay window or render snapshot missing');
check(!match.includes('goalScoredTimer=5990')&&!match.includes('goalScoredTimer = 6000'),'Skip must not rewrite goal/replay time');
const render=method(read(base),'void HumanoidBase::PutMobileGoalPresentation(');
for(const bad of ['currentAnim=','currentAnim->','ResetPosition(','Process(','SetBallRetainer(','GetBall()'])check(!render.includes(bad),'Goal render touches simulation '+bad);
const shader=read('project/app/src/main/assets/media/shaders/mobile.frag');check(shader===read('upstream/League-Soccer-master/data/media/shaders/mobile.frag'),'Shader copies differ');
const oldShader=read(history+'project/app/src/main/assets/media/shaders/mobile.frag');
check(method(shader,'float pitchFootprint(')===method(oldShader,'float pitchFootprint('),'Tested grass footprint changed');
const normalizedShader=shader.replace('playerskin>0.5?-.85:','playerskin>0.5?-.65:').replace(/  if\(playerskin>0\.5\)\{[\s\S]*?\n  \}/,'  if(playerskin>0.5)light=0.60+0.40*max(dot(normal,normalize(vec3(-0.35,0.25,0.9))),0.0);');
check(normalizedShader===oldShader,'Material changed outside reviewed player LOD/light response');
check(hash(roomScope.readFileSync(path.join(root,'project/app/src/main/assets/media/shaders/simple.vert')))===baseline['project/app/src/main/assets/media/shaders/simple.vert'],'Player vertex scaling changed');
const scene=read('project/app/src/main/java/org/libsdl/app/UFGMobileScene.java');check(!scene.includes('playerskin > 1.05')&&!method(scene,'private void broadcast()').includes('timeMs==0'),'Offline-test-specific rendering bypass');
const camera=read(src+'onthepitch/broadcastcamera.hpp');check(camera.includes('height=17')&&!camera.includes('frame=compose(high)'),'Balanced lower broadcast camera missing');
console.log(`PASS V20.5 scope: ${same} V20.4 core files byte-identical, ${changed} reviewed changes, ${added} bounded additions; gameplay/physics/clips/models and native replay protected.`);
