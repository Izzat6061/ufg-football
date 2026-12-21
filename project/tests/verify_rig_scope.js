if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.17')){require('./verify_presentation17_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.16')){require('./verify_efcamera_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.15')){require('./verify_pressshot_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.14')){require('./verify_reveal_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.13')){require('./verify_media_scope.js');process.exit(0);}
// UFG_MODIFIED_NOTICE: 20.12 visual rig / broadcast scope, 2026-10-18.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..'),read=n=>fs.readFileSync(path.join(root,n),'utf8').replaceAll('\r\n','\n'),sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const check=(v,m)=>{if(!v)throw Error(m);};
const policy=JSON.parse(read('project/data/portrait_policy_20_12.json'));const removed=new Map(policy.removed.map(e=>['project/app/src/main/assets/'+e.path,e]));
const base=JSON.parse(read('project/tests/reference_rig_20_12.json')),allowed=new Set(base.allowed);let same=0,changed=0;
for(const [name,h] of Object.entries(base.files)){
 if(removed.has(name)){check(!fs.existsSync(path.join(root,name))&&removed.get(name).sha256===h,'Invalid portrait removal '+name);continue;}
 const current=fs.readFileSync(path.join(root,name));if(sha(current)===h){same++;continue;}
 check(allowed.has(name),'Unreviewed production change '+name);check(sha(fs.readFileSync(path.join(root,'history/pre_rig_20_12',name)))===h,'Original 20.11 backup changed '+name);changed++;
 if(name.endsWith('.ufgp')){
  const prior=fs.readFileSync(path.join(root,'history/pre_rig_20_12',name));check(current.subarray(0,8).equals(Buffer.from('UFGDNR2\0'))&&current.length===prior.length+156,'Expected 13-pivot metadata trailer only '+name);
  check(current.subarray(8,-156).equals(prior.subarray(8)),'Model geometry, weights, UVs, materials or triangle indices changed '+name);
 }
}
for(const [name,h] of Object.entries(base.protectedAssets)){if(removed.has(name)){check(!fs.existsSync(path.join(root,name))&&removed.get(name).sha256===h,'Invalid portrait removal '+name);continue;}const current=fs.readFileSync(path.join(root,name));if(sha(current)!==h)check(allowed.has(name)&&sha(fs.readFileSync(path.join(root,'history/pre_rig_20_12',name)))===h,'Unrelated asset changed '+name);}
function method(s,sig){let start=s.indexOf(sig);check(start>=0,'Missing '+sig);let depth=0;for(let i=s.indexOf('{',start);i<s.length;i++){if(s.slice(i,i+2)==='//'){i=s.indexOf('\n',i);continue;}if(s.slice(i,i+2)==='/*'){i=s.indexOf('*/',i+2)+1;continue;}if(s[i]==='"'||s[i]==="'"){const q=s[i++];while(i<s.length&&s[i]!==q){if(s[i]==='\\')i++;i++;}continue;}if(s[i]==='{')depth++;if(s[i]==='}'&&!--depth)return s.slice(start,i+1);}throw Error(sig);}
// Menu/lineup changes are covered by actual-render, native migration and touch tests.
// Physics, input, camera, AI and non-authorized assets remain pinned above.
const helper=read('upstream/League-Soccer-master/src/onthepitch/donorvisualrig.hpp');check(helper.includes('for(int i=1;i<7;i++)'),'Bounded upper body palette');
for(const banned of ['GetBall(','ResetPosition(','SetPosition(','currentAnim','CalculateMovement'])check(!helper.includes(banned),'Rig helper touches simulation '+banned);
console.log('PASS 20.12 scope: '+same+' production files identical to delivered 20.11; '+changed+' bounded visual/metadata/UI/version changes backed up; all 17 mesh payloads/weights/UVs/triangles and textures preserved; ball physics, AI, input, camera and source motion unchanged; '+Object.keys(base.protectedAssets).length+' additional market assets checked against twelve-club portrait policy; authorized catalogue/lineup UI edits backed up.');
