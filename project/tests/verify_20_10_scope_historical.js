if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.14')){require('./verify_reveal_scope.js');process.exit(0);}
// UFG_MODIFIED_NOTICE: Current 20.10 scope against the delivered 20.9 source, 2026-10-18.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..'),read=n=>fs.readFileSync(path.join(root,n),'utf8').replaceAll('\r\n','\n'),sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const check=(x,m)=>{if(!x)throw Error(m);},base=JSON.parse(read('project/tests/reference_20_10_base.json')),allowed=new Set(base.allowed),src='upstream/League-Soccer-master/src/';
function method(s,sig){let a=s.indexOf(sig);check(a>=0,'Missing '+sig);let b=s.indexOf('{',a),depth=0;for(let i=b;i<s.length;i++){if(s.slice(i,i+2)==='//'){i=s.indexOf('\n',i);if(i<0)break;continue;}if(s.slice(i,i+2)==='/*'){i=s.indexOf('*/',i+2)+1;continue;}if(s[i]==='"'||s[i]==="'"){const quote=s[i++];while(i<s.length&&s[i]!==quote){if(s[i]==='\\')i++;i++;}continue;}if(s[i]==='{')depth++;if(s[i]==='}'&&!--depth)return s.slice(a,i+1);}throw Error(sig);}
let identical=0;for(const [name,hash] of Object.entries(base.files)){
 const current=fs.readFileSync(path.join(root,name));if(sha(current)===hash){identical++;continue;}
 check(allowed.has(name),'Unreviewed production change '+name);check(sha(fs.readFileSync(path.join(root,'history/pre_camera_body_20_10',name)))===hash,'Original backup modified '+name);
}
for(const [file,sigs] of [[src+'onthepitch/player/humanoid/humanoid_utils.cpp',['Vector3 GetBallControlVector(']],[src+'onthepitch/AIsupport/AIfunctions.cpp',['unsigned int AI_GetBallControlMovement(']],[src+'onthepitch/player/humanoid/humanoid.cpp',['void Humanoid::Process()','bool Humanoid::MobileMovementRetarget()','bool Humanoid::SelectAnim(']]]){
 let now=read(file),prior=read('history/pre_camera_body_20_10/'+file);for(const sig of sigs){now=now.replace(method(now,sig),'BOUNDED_CHANGE');prior=prior.replace(method(prior,sig),'BOUNDED_CHANGE');}
 now=now.replace('#include "onthepitch/mobiledribble.hpp"\n','');check(now===prior,'Unrelated gameplay changed '+file);
}
const dribble=read(src+'onthepitch/mobiledribble.hpp'),oldDribble=read('history/pre_camera_body_20_10/'+src+'onthepitch/mobiledribble.hpp');
for(const name of ['inline float MobileDribbleSpeed(','inline blunted::Vector3 MobileDribbleHeading('])check(method(dribble,name)===method(oldDribble,name),'Original analog dribble helper changed');
const body=read(src+'onthepitch/player/humanoid/humanoidbase.cpp'),before=read('history/pre_camera_body_20_10/'+src+'onthepitch/player/humanoid/humanoidbase.cpp');
check(body.replace(method(body,'void HumanoidBase::PutMobileGoalPresentation('),'GOAL_RENDER')===before.replace(method(before,'void HumanoidBase::PutMobileGoalPresentation('),'GOAL_RENDER'),'Player height/native animation code changed');
const visual=read(src+'systems/graphics/mobile_player_visual.hpp');check(visual.includes('1.22f,1.22f,1.18f'),'Wrong visual proportions');
const renderer=read(src+'systems/graphics/rendering/opengl_renderer3d.cpp');check(renderer.includes('MobilePlayerVisualScale(queueEntry->mobileSkinned)'),'Shared colour/depth scale missing');
const goal=method(body,'void HumanoidBase::PutMobileGoalPresentation(');for(const banned of ['currentAnim->','GetBall()','ResetPosition(','Process('])check(!goal.includes(banned),'Celebration touches simulation '+banned);
const motion=JSON.parse(read('project/app/src/main/assets/media/animations/celebration/brag_claps.animation.json')),oldMotion=JSON.parse(read('history/pre_camera_body_20_10/project/app/src/main/assets/media/animations/celebration/brag_claps.animation.json'));
check(JSON.stringify(motion.channels)===JSON.stringify(oldMotion.channels),'Original imported motion channels changed');
const camera=read(src+'onthepitch/match.cpp'),update=method(camera,'void Match::UpdateIngameCamera()');check(update.indexOf('if (!pause && IsMobilePreMatchPresentationActive())')<update.indexOf('return; // No unused desktop'),'Pre-match camera is not on the Android camera path');check((camera.match(/Twenty-second donor-style opening/g)||[]).length===1,'Duplicated intro camera');
console.log('PASS 20.10 scope: '+identical+' production files identical to 20.9; bounded changes, native height/rig/physics and original motion channels protected.');
