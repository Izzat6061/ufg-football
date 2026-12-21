if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.17')){require('./verify_presentation17_scope.js');process.exit(0);}
// UFG_MODIFIED_NOTICE: 20.16 camera delta from immutable delivered 20.15.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..'),read=n=>fs.readFileSync(path.join(root,n)),hash=b=>crypto.createHash('sha256').update(b).digest('hex');
const ref=JSON.parse(read('project/tests/reference_efcamera_20_16.json')),allowed=new Set(ref.allowed);let same=0,changed=0;
for(const [name,expected] of Object.entries(ref.files)){
 if(hash(read(name))===expected){same++;continue;}
 if(!allowed.has(name))throw Error('Unrelated production change: '+name);
 if(hash(read('history/pre_efcamera_20_16/'+name))!==expected)throw Error('Invalid 20.15 backup: '+name);changed++;
}
for(const abi of ['arm64-v8a','armeabi-v7a']){
 const prior=JSON.parse(read('history/pre_efcamera_20_16/native/'+abi+'_build.json'));
 for(const [name,expected] of Object.entries(prior.current_source_hashes))if(hash(read(name))!==expected&&!allowed.has(name))throw Error('Unreviewed native delta: '+name);
}
const sourceRoot='upstream/League-Soccer-master/src/';
function nativeFiles(folder){return fs.readdirSync(path.join(root,folder),{withFileTypes:true}).flatMap(e=>e.isDirectory()?nativeFiles(folder+e.name+'/'):[folder+e.name]);}
for(const name of nativeFiles(sourceRoot).filter(n=>/\.(?:cpp|c|hpp|h|txt)$/.test(n)))if(!(name in ref.files)&&!(ref.allowedNew||[]).includes(name))throw Error('Unreviewed new native source: '+name);
console.log(`PASS 20.16 camera-only scope: ${same} production files identical to delivered 20.15, ${changed} reviewed camera/version/notice changes with exact backups; all gameplay physics, press/shoot code, player assets and UI preserved.`);
