if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.17')){require('./verify_presentation17_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.16')){require('./verify_efcamera_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.15')){require('./verify_pressshot_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.14')){require('./verify_reveal_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.13')){require('./verify_media_scope.js');process.exit(0);}
// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),crypto=require('crypto');const root=path.resolve(__dirname,'../..');
// V20.7 scope is checked through the independently hash-verified V20.8 inverse.
const visualScope=require('./visual_room_scope_view');
const read=f=>visualScope.readFileSync(path.join(root,f)),hash=b=>crypto.createHash('sha256').update(b).digest('hex');
const baseline=JSON.parse(read('project/tests/reference_room_baseline.json')),manifest=JSON.parse(read('project/tests/reference_room_changes.json'));
if(hash(read('project/tests/reference_room_baseline.json'))!==manifest.baselineSha256)throw Error('Room baseline changed');
if(hash(read('project/tests/reference_vector_scope.json'))!=='b5bbd3caf83b0661411899f95b7bcbee6e9b9b00318e0ebbe05eb1b1c4e0d4c2')throw Error('Original 460-entry vector baseline replaced');
let same=0,changed=0;for(const [file,digest]of Object.entries(baseline)){const current=hash(read(file));if(current===digest)same++;else{const c=manifest.changes[file];if(!c||c.before!==digest||c.after!==current||hash(read('history/pre_room_20_7/'+file))!==digest)throw Error('Unreviewed room change '+file);changed++;}}
for(const [file,c]of Object.entries(manifest.changes))if(hash(read(file))!==c.after||hash(read('history/pre_room_20_7/'+file))!==c.before)throw Error('Patch mismatch '+file);
function walk(dir){return visualScope.readdirSync(path.join(root,dir),{withFileTypes:true}).flatMap(e=>e.isDirectory()?walk(dir+'/'+e.name):[dir+'/'+e.name]);}
for(const dir of ['upstream/League-Soccer-master/src','project/jni','project/app/src/main/java','project/app/src/main/assets'])for(const file of walk(dir))if(!baseline[file]&&manifest.added[file]!==hash(read(file)))throw Error('Unreviewed addition '+file);
const src='upstream/League-Soccer-master/src/',text=f=>read(f).toString().replaceAll('\r\n','\n'),prior=f=>text('history/pre_room_20_7/'+f);
let f=src+'onthepitch/player/controller/humancontroller.cpp';const oldUpdate=prior(f).match(/  sprintTap.Update\(match->GetActualTime_ms\(\),[\s\S]*?;\n/)[0];if(text(f).replace(/  \/\/ UFG_ROOM_SPRINT_GESTURE_BEGIN[^\n]*\n[\s\S]*?  \/\/ UFG_ROOM_SPRINT_GESTURE_END\n/,oldUpdate)!==prior(f))throw Error('Unrelated human controller changed');
f=src+'onthepitch/player/humanoid/humanoid_utils.cpp';if(text(f).replace(/  \/\/ UFG_ROOM_SPRINT_BEGIN[^\n]*\n[\s\S]*?  \/\/ UFG_ROOM_SPRINT_END\n/,'  const float delayScale = tightPace ? .26f : closeTouch ? .44f : .60f;\n  const float delayBase = tightPace ? .14f : closeTouch ? .19f : .25f;\n')!==prior(f))throw Error('Unrelated touch/pass/shot vector code changed');
f=src+'onthepitch/player/humanoid/humanoidbase.cpp';if(text(f).replace('PrepareMobileSkin();if(!updateSrc){UpdateMobileSkin();return;} // UFG_ROOM: same affine CPU palette for officials','if(donorBody){PrepareMobileSkin();if(!updateSrc){UpdateMobileSkin();return;}}')!==prior(f))throw Error('Humanoid animation/goal renderer changed');
function method(s,sig){let a=s.indexOf(sig),b=s.indexOf('{',a),d=0;for(let i=b;i<s.length;i++){if(s[i]==='{')d++;if(s[i]==='}'&&!--d)return s.slice(a,i+1);}throw Error(sig);}
f=src+'onthepitch/match.cpp';let process=method(text(f),'void Match::Process()').replace(/  \/\/ UFG_ROOM_PROCESS_BEGIN[^\n]*\n[\s\S]*?  \/\/ UFG_ROOM_PROCESS_END\n/,'');if(process!==method(prior(f),'void Match::Process()'))throw Error('Native host/offline simulation changed outside room gate');
console.log(`PASS V20.7 exact reviewed scope: ${same} core files byte-identical, ${changed} changed core files, ${Object.keys(manifest.added).length} additions; original 1477-file baseline and 460-entry vector baseline immutable. Host/offline physics, pass/shot and animation logic preserved outside explicit room/sprint/cache hooks.`);
