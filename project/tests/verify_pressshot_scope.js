if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.17')){require('./verify_presentation17_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.16')){require('./verify_efcamera_scope.js');process.exit(0);}
// UFG_MODIFIED_NOTICE: 20.15 explicit gameplay delta from immutable delivered 20.14.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..'),read=n=>fs.readFileSync(path.join(root,n)),hash=b=>crypto.createHash('sha256').update(b).digest('hex');
const ref=JSON.parse(read('project/tests/reference_pressshot_20_15.json')),allowed=new Set(ref.allowed);let same=0,changed=0;
for(const [name,expected] of Object.entries(ref.files)){
 if(hash(read(name))===expected){same++;continue;}
 if(!allowed.has(name))throw Error('Unrelated production change: '+name);
 if(hash(read('history/pre_pressshot_20_15/'+name))!==expected)throw Error('Invalid 20.14 backup: '+name);changed++;
}
for(const abi of ['arm64-v8a','armeabi-v7a']){
 const prior=JSON.parse(read('history/pre_pressshot_20_15/native/'+abi+'_build.json'));
 for(const [name,expected] of Object.entries(prior.current_source_hashes))if(hash(read(name))!==expected&&!allowed.has(name))throw Error('Unreviewed native delta: '+name);
}
const sourceRoot='upstream/League-Soccer-master/src/';
function nativeFiles(folder){return fs.readdirSync(path.join(root,folder),{withFileTypes:true}).flatMap(e=>e.isDirectory()?nativeFiles(folder+e.name+'/'):[folder+e.name]);}
for(const name of nativeFiles(sourceRoot).filter(n=>/\.(?:cpp|c|hpp|h|txt)$/.test(n)))if(!(name in ref.files)&&!(ref.allowedNew||[]).includes(name))throw Error('Unreviewed new native source: '+name);
const source=read('upstream/League-Soccer-master/src/onthepitch/AIsupport/AIfunctions.cpp').toString();
const shot=source.slice(source.indexOf('Vector3 AI_GetShotDirection('),source.indexOf('// get the offensiveness of a role'));
if(/GetAllPlayers\(\)\.empty|fixture|verification|testMode/.test(shot))throw Error('Shot behavior must not identify tests or empty fixture rosters');
console.log(`PASS 20.15 explicit pressing/long-shot scope: ${same} production files identical to delivered 20.14, ${changed} reviewed gameplay/version/notice changes with exact backups; ball integrator, camera, all player models/animations/kits/portraits/catalogue/Java UI preserved; no test-sensitive shot branch.`);
