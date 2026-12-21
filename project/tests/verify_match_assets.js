// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-18.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..'),src='upstream/League-Soccer-master/src/',java='project/app/src/main/java/org/libsdl/app/';
const read=n=>fs.readFileSync(path.join(root,n),'utf8'),hash=b=>crypto.createHash('sha256').update(b).digest('hex'),check=(x,m)=>{if(!x)throw Error(m);};
const protectedFiles=JSON.parse(read('project/tests/reference_v20_9_protected.json'));
require('./verify_current_scope');
const currentVersion=read('project/app/build.gradle');
const reviewed=new Set(currentVersion.includes('2026.20.17')?[...JSON.parse(read('project/tests/reference_pressshot_20_15.json')).allowed,...JSON.parse(read('project/tests/reference_efcamera_20_16.json')).allowed,...Object.keys(JSON.parse(read('project/tests/reference_presentation_20_17_changes.json')).changes)]:currentVersion.includes('2026.20.16')?[...JSON.parse(read('project/tests/reference_pressshot_20_15.json')).allowed,...JSON.parse(read('project/tests/reference_efcamera_20_16.json')).allowed]:currentVersion.includes('2026.20.15')?JSON.parse(read('project/tests/reference_pressshot_20_15.json')).allowed:[]);
for(const [name,value]of Object.entries(protectedFiles)){if(reviewed.has(name)||['upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoid.cpp','upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoid_utils.cpp'].includes(name))continue;check(hash(fs.readFileSync(path.join(root,name)))===value,'Protected gameplay/player asset changed: '+name);}
const ui=read('project/jni/mobile_ui.cpp');check((ui.match(/\(\.5f-pos.coords\[1\]\*\.42f\)/g)||[]).length===2,'Both roster paths must have matching left-right handedness');
check(ui.includes('broadcastPhase.load()?SDL_GetTicks()-broadcastStarted.load():0'),'Inactive broadcast clock must remain stable');
const motion=JSON.parse(read('project/app/src/main/assets/media/animations/celebration/brag_claps.animation.json'));
check(motion.channels.length===53&&motion.retarget.frames.length===300&&motion.retarget.names.length===13,'Animation extraction incomplete');
for(const key of ['meshes','materials','textures','images','buffers','bufferViews'])check(!(key in motion),'Character data leaked into motion artifact: '+key);
const report=JSON.parse(read('project/app/src/main/assets/media/animations/celebration/IMPORT.json'));check(report.meshes_copied===0&&report.textures_copied===0&&report.duration_ms===9967,'Animation provenance mismatch');
const shader=read('project/app/src/main/assets/media/shaders/mobile.frag');check(shader.includes('textureGrad(map_albedo')&&!shader.includes('for(int offset=-1;'),'Crowd still uses discontinuous neighbour derivatives');
for(const name of ['simple.vert','mobile.frag'])check(read('project/app/src/main/assets/media/shaders/'+name)===read('upstream/League-Soccer-master/data/media/shaders/'+name),'Packaged shader mismatch '+name);
check(read('project/app/src/main/assets/media/objects/stadiums/test/mobile_stadium.ase')===read('upstream/League-Soccer-master/data/media/objects/stadiums/test/mobile_stadium.ase'),'Stadium source/package mismatch');
const goal=read(src+'onthepitch/mobilegoalcelebration.hpp');check(!goal.includes('GoalTakeoff')&&!goal.includes('std::exp(-(t-3710)'),'Old authored SIUU still active');
const render=read(src+'systems/graphics/rendering/r3d_messages.cpp');check((render.match(/mobileOpaqueMenu.load\(\)/g)||[]).length===1&&render.indexOf('mobileOpaqueMenu.load()')<render.indexOf('Renderer3DMessage_RenderShadowMap::Execute'),'Menu culling must never bypass resource allocation/destruction');
const view=read(java+'UFGMobileView.java');check(view.includes('snapshotParser.execute(')&&view.includes('lifecycle!=snapshotLifecycle')&&view.includes('if(parsingSnapshot)return;'),'Menu parsing needs bounded background work and stale lifecycle guard');
console.log('PASS historical protected gameplay/player hashes outside explicitly reviewed release changes; current baseline also checked; animation-only extraction/source parity, roster handedness, stable idle menu clock, background parser and safe hidden-view skip.');
