if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.17')){require('./verify_presentation17_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.16')){require('./verify_efcamera_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.15')){require('./verify_pressshot_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.14')){require('./verify_reveal_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.13')){require('./verify_media_scope.js');process.exit(0);}
// 20.10 uses the current complete production baseline; historical checker follows.
if(require("fs").readFileSync(require("path").join(__dirname,"../app/build.gradle"),"utf8").match(/2026\.20\.(10|11|12)/)){require("./verify_current_scope");return;}
// Historical scope view only; V20.7 production behavior is checked against current files by verify_room_* tests.
const roomScope=require("./room_scope_view");
// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
// Baseline hashes were captured from the supplied V20 ZIP before repairing code.
// Only explicitly listed input/gameplay/settings files may differ. Historical
// V16-V20 ZIPs and donor folders on the author's desktop are not prerequisites.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..'),src='upstream/League-Soccer-master/src/',java='project/app/src/main/java/org/libsdl/app/';
const read=n=>roomScope.readFileSync(path.join(root,n),'utf8').replaceAll('\r\n','\n');
const sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const check=(ok,message)=>{if(!ok)throw Error(message);};
const allowed=new Set([
 src+'onthepitch/player/controller/humancontroller.cpp',src+'onthepitch/player/controller/elizacontroller.cpp',
 src+'onthepitch/player/humanoid/humanoid.cpp',src+'onthepitch/AIsupport/AIfunctions.cpp',src+'gamedefines.hpp',src+'utils/difficulty.hpp',
 java+'UFGGestureState.java',java+'UFGMobileScene.java',java+'UFGMobileView.java',
 'project/jni/mobile_ui.cpp','project/app/src/main/assets/football.config','project/app/src/main/assets/asset_list.txt'
]);
// V20.2 camera/performance changes are independently constrained to V20.1.
for(const name of ["upstream/League-Soccer-master/src/onthepitch/broadcastcamera.hpp","upstream/League-Soccer-master/src/onthepitch/match.cpp","upstream/League-Soccer-master/src/onthepitch/AIsupport/mentalimage.cpp","upstream/League-Soccer-master/src/systems/graphics/rendering/opengl_renderer3d.cpp","upstream/League-Soccer-master/src/systems/graphics/rendering/r3d_messages.cpp","project/jni/mobile_canvas.hpp","project/jni/mobile_canvas.cpp","project/jni/mobile_bridge.cpp","project/jni/mobile_shadows.cpp","project/app/src/main/java/org/libsdl/app/UFGControls.java","project/app/src/main/assets/media/shaders/mobile.frag"])allowed.add(name);
// V20.3 differences are constrained by verify_dribble_press_scope.js.
for(const name of ["upstream/League-Soccer-master/src/onthepitch/AIsupport/AIfunctions.cpp","upstream/League-Soccer-master/src/onthepitch/AIsupport/AIfunctions.hpp","upstream/League-Soccer-master/src/onthepitch/player/controller/playercontroller.cpp","upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoid.cpp","upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoid_utils.cpp","upstream/League-Soccer-master/src/mobile_runtime.hpp"])allowed.add(name);
// Reviewed V20.4 differences have an independent immutable baseline.
for(const name of ["project/app/src/main/assets/media/shaders/mobile.frag","project/app/src/main/java/org/libsdl/app/UFGControls.java","project/app/src/main/java/org/libsdl/app/UFGGestureState.java","project/app/src/main/java/org/libsdl/app/UFGMobileScene.java","project/app/src/main/java/org/libsdl/app/UFGMobileView.java","project/app/src/main/java/org/libsdl/app/UFGRenderBudget.java","project/jni/mobile_ui.cpp","upstream/League-Soccer-master/data/media/shaders/mobile.frag","upstream/League-Soccer-master/src/onthepitch/AIsupport/AIfunctions.cpp","upstream/League-Soccer-master/src/onthepitch/AIsupport/AIfunctions.hpp","upstream/League-Soccer-master/src/onthepitch/broadcastcamera.hpp","upstream/League-Soccer-master/src/onthepitch/mobilecontrol.hpp","upstream/League-Soccer-master/src/onthepitch/mobilethroughpass.hpp","upstream/League-Soccer-master/src/onthepitch/player/controller/humancontroller.cpp","upstream/League-Soccer-master/src/onthepitch/player/controller/playercontroller.hpp","upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoid.cpp","upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoid.hpp","upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoid_utils.cpp","upstream/League-Soccer-master/src/onthepitch/team.cpp","upstream/League-Soccer-master/src/systems/graphics/rendering/opengl_renderer3d.cpp"])allowed.add(name);
for(const name of ["project/app/src/main/assets/media/shaders/mobile.frag","project/app/src/main/java/org/libsdl/app/UFGControls.java","project/app/src/main/java/org/libsdl/app/UFGMobileModel.java","project/app/src/main/java/org/libsdl/app/UFGMobileScene.java","project/app/src/main/java/org/libsdl/app/UFGModelParser.java","project/app/src/main/java/org/libsdl/app/UFGRenderBudget.java","project/jni/mobile_ui.cpp","upstream/League-Soccer-master/data/media/shaders/mobile.frag","upstream/League-Soccer-master/src/gametask.cpp","upstream/League-Soccer-master/src/onthepitch/broadcastcamera.hpp","upstream/League-Soccer-master/src/onthepitch/donorkit.hpp","upstream/League-Soccer-master/src/onthepitch/match.cpp","upstream/League-Soccer-master/src/onthepitch/match.hpp","upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoidbase.cpp","upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoidbase.hpp","upstream/League-Soccer-master/src/onthepitch/player/playerbase.hpp","upstream/League-Soccer-master/src/systems/graphics/rendering/opengl_renderer3d.cpp"])allowed.add(name);
allowed.add(src+'onthepitch/referee.cpp');allowed.add(src+'menu/ingame/replaymenu.cpp'); // Exact deltas constrained by verify_balance_scope.js.
let retained=0,changed=0;
for(const [name,digest]of Object.entries(JSON.parse(read('project/tests/reference_repair_baseline.json')))){
 const same=sha(roomScope.readFileSync(path.join(root,name)))===digest;
 if(!same){check(allowed.has(name),'Unexpected repair scope change: '+name);changed++;}else retained++;
}
const human=read(src+'onthepitch/player/controller/humancontroller.cpp');
const request=human.slice(human.indexOf('void HumanController::RequestCommand('),human.indexOf('void HumanController::Process()'));
check(/^    _BallControlCommand\(commandQueue/m.test(request)&&/^    _TrapCommand\(commandQueue/m.test(request),'Reception fallbacks must be unconditional');
check(request.indexOf('commandQueue.push_back(command);')<request.indexOf('_BallControlCommand(')&&request.indexOf('_BallControlCommand(')<request.indexOf('_TrapCommand('),'Pass/shot must precede native control/trap fallbacks');
for(const banned of ['MobileReceptionVelocity','MobileDribbleHeading','MobileDribbleSpeed','MobileSteerToward','rawInputDirection=mobileSteering','GetLastTouchTime_ms()!=mobileActionTouchBaseline'])check(!human.includes(banned),'Removed input gate returned: '+banned);
check(human.includes('!hid->GetButton(e_ButtonFunction_Dribble)||hid->GetButton(e_ButtonFunction_Pressure)'),'Only Match-Up may intercept native pressure');
check(human.includes('_InterfereCommand(commandQueue, true)')&&human.includes('_MovementCommand(commandQueue, forceMagnet, extraHaste)'),'Native pressure tackle/magnet required');
check(human.includes('i.standOff=.85f')&&human.includes('const float reach=1.45f')&&human.includes('_InterfereCommand(commands,true)'),'Close Match-Up/native tackle missing');
check(human.includes('distance,incoming==player);')&&!human.includes('distance,incoming==player||ownContact);'),'Only incoming passes arm the one-touch buffer');
check(human.includes('ufg::MobileShotPower(gaugeFactor)'),'Touch shot charge floor missing');
const ai=read(src+'onthepitch/player/controller/elizacontroller.cpp');
check(!ai.includes('MobileReceptionVelocity')&&!ai.includes('mobileHelperVelocity='),'AI receiving/helper movement override returned');
check(ai.includes('int huntingPlayersNum = 2;')&&ai.includes('urgent|=closer<2')&&ai.includes('distance<64.f'),'Native hunt or urgent AI exemption lost');
const humanoid=read(src+'onthepitch/player/humanoid/humanoid.cpp');
for(const banned of ['MobileCloseTouch(','MobileCutTouch(','MobileShotVelocity(','MobileOneTouchError('])check(!humanoid.includes(banned),'Native contact overridden: '+banned);
check(humanoid.includes('currentAnim->frameNum<3')&&humanoid.includes('return angle>.08f;')&&humanoid.includes('currentAnim->touchFrame!=-1'),'Safe movement retarget bounds missing');
check(!read(src+'onthepitch/AIsupport/AIfunctions.cpp').includes('MobilePassInputPower('),'Native pass power overridden');
const ui=read('project/jni/mobile_ui.cpp'),scene=read(java+'UFGMobileScene.java'),view=read(java+'UFGMobileView.java');
for(const command of ['quick_match','start','competition_start'])check(ui.includes('command.id=="'+command+'"'),'Missing match command: '+command);
check(ui.includes('ParseMobileMatchSettings(command.value,settings)')&&ui.includes('ParseMobileDifficulty(command.value,GetConfiguration()->GetReal("match_difficulty",0.25f))'),'Selected difficulty not consumed by both native launch paths');
check(scene.includes('Float.toString(difficulty),"РќРђР§РђРўР¬ РњРђРўР§"')&&scene.includes('String[] labels={"РќРѕРІРёС‡РѕРє","Р›СЋР±РёС‚РµР»СЊ","РћР±С‹С‡РЅС‹Р№","РџСЂРѕС„Рё","РўРѕРї"}')&&scene.includes('i<5;i++)chip("local.difficulty"'),'Five difficulty choices missing');
check(view.includes('prefs.getFloat("difficulty",0.25f)')&&view.includes('putFloat("difficulty",scene.difficulty)'),'Difficulty preference not loaded/saved');
check(read(src+'gamedefines.hpp').includes('_default_Difficulty = 0.25f')&&read(src+'utils/difficulty.hpp').includes('kDefaultDifficulty = 0.25f')&&read('project/app/src/main/assets/football.config').includes('"match_difficulty" "0.250000"'),'Default difficulty mismatch');
for(const banned of ['SetBallRetainer(','GetBall()->SetPosition('])check(!human.includes(banned),'Controller bypasses native physics');
console.log(`PASS repair scope: ${retained} V20 files byte-identical; ${changed} approved changes; native reception/contact/pressure and both match launch paths audited.`);
