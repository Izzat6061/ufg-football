if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.17')){require('./verify_presentation17_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.16')){require('./verify_efcamera_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.15')){require('./verify_pressshot_scope.js');process.exit(0);}
// UFG_MODIFIED_NOTICE: 20.14 isolated reveal delta from delivered 20.13.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..'),read=n=>fs.readFileSync(path.join(root,n)),hash=b=>crypto.createHash('sha256').update(b).digest('hex');
const ref=JSON.parse(read('project/tests/reference_reveal_20_14.json')),allowed=new Set(ref.allowed);let same=0,changed=0;
for(const [n,h] of Object.entries(ref.files)){
 if(hash(read(n))===h){same++;continue;}
 if(!allowed.has(n))throw Error('Unrelated production change: '+n);
 if(hash(read('history/pre_reveal_20_14/'+n))!==h)throw Error('Incorrect 20.13 backup: '+n);changed++;
}
for(const abi of ['arm64-v8a','armeabi-v7a']){
 const proof=JSON.parse(read('history/pre_reveal_20_14/native/'+abi+'_build.json'));
 for(const [n,h] of Object.entries(proof.current_source_hashes))if(hash(read(n))!==h&&!(ref.nativeVisualAllowed||[]).includes(n))throw Error('Unreviewed native change: '+n);
}
console.log(`PASS presentation/practice scope: ${same} production files bit-identical to delivered 20.13; ${changed} reviewed UI/hair-clearance changes backed up; native physics/AI/inputs/game camera outside reviewed goal-visual hooks, 19 player meshes/all kits/portraits/catalogue and complete personal goal clips unchanged.`);
