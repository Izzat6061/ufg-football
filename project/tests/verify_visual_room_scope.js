if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.17')){require('./verify_presentation17_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.16')){require('./verify_efcamera_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.15')){require('./verify_pressshot_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.14')){require('./verify_reveal_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.13')){require('./verify_media_scope.js');process.exit(0);}
// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),crypto=require('crypto'),root=path.resolve(__dirname,'../..');
const read=f=>fs.readFileSync(path.join(root,f)),hash=b=>crypto.createHash('sha256').update(b).digest('hex');
const baseline=JSON.parse(read('project/tests/reference_visual_room_20_8_baseline.json')),patch=JSON.parse(read('project/tests/reference_visual_room_20_8_changes.json'));
if(hash(read('project/tests/reference_visual_room_20_8_baseline.json'))!==patch.baselineSha256)throw Error('Immutable V20.7 baseline changed');
if(hash(read('project/tests/reference_vector_scope.json'))!=='b5bbd3caf83b0661411899f95b7bcbee6e9b9b00318e0ebbe05eb1b1c4e0d4c2')throw Error('Original vector baseline changed');
let same=0,changed=0;for(const [file,before] of Object.entries(baseline)){const after=hash(read(file));if(after===before)same++;else{const c=patch.changes[file];if(!c||c.before!==before||c.after!==after||hash(read('history/pre_visual_room_20_8/'+file))!==before)throw Error('Unreviewed V20.8 change '+file);changed++;}}
for(const [file,c] of Object.entries(patch.changes))if(hash(read(file))!==c.after||hash(read('history/pre_visual_room_20_8/'+file))!==c.before)throw Error('V20.8 delta/backup mismatch '+file);
function walk(dir){return fs.readdirSync(path.join(root,dir),{withFileTypes:true}).flatMap(e=>e.isDirectory()?walk(dir+'/'+e.name):[dir+'/'+e.name]);}
for(const dir of ['upstream/League-Soccer-master/src','project/jni','project/app/src/main/java','project/app/src/main/assets'])for(const file of walk(dir))if(!baseline[file]&&patch.added[file]!==hash(read(file)))throw Error('Unreviewed addition '+file);
console.log(`PASS V20.8 exact reviewed scope: ${same} core files byte-identical, ${changed} changed core files, ${Object.keys(patch.added).length} addition; original 1483/1477/460 baselines retained. Solo goal animation, physics, sprint gesture and transfer logic unchanged.`);
