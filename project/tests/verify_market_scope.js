if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.17')){require('./verify_presentation17_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.16')){require('./verify_efcamera_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.15')){require('./verify_pressshot_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.14')){require('./verify_reveal_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.13')){require('./verify_media_scope.js');process.exit(0);}
// UFG_MODIFIED_NOTICE: 20.11 transfer-market scope against delivered 20.10, 2026-10-18.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..'),read=n=>fs.readFileSync(path.join(root,n),'utf8'),sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const check=(v,m)=>{if(!v)throw Error(m);};
const base=JSON.parse(read('project/tests/reference_market_20_11.json')),allowed=new Set(base.allowed);
let unchanged=0,changed=0;
for(const [name,hash] of Object.entries(base.files)){
 const data=fs.readFileSync(path.join(root,name));if(sha(data)===hash){unchanged++;continue;}
 check(allowed.has(name),'Unreviewed production change: '+name);
 check(sha(fs.readFileSync(path.join(root,'history/pre_market_20_11',name)))===hash,'Original 20.10 source backup changed: '+name);changed++;
}
for(const name of ['UFGPositions.java','UFGMarketQuery.java'])check(fs.existsSync(path.join(root,'project/app/src/main/java/org/libsdl/app',name)),'Missing new market helper '+name);
const canvas=read('project/app/src/main/java/org/libsdl/app/UFGCanvasSurface.java');check(canvas.includes('pending.size()>=24')&&canvas.includes('MAX_BYTES=12*1024*1024'),'Portrait cache or pending decode queue unbounded');
const ui=read('project/jni/mobile_ui.cpp');check(ui.includes('cachedEpoch!=epoch')&&ui.includes('CardMetadata(out,c,owned'),'Market ownership metadata or snapshot cache missing');
check(read('project/app/build.gradle').includes('2026.20.11'),'Wrong APK version');
console.log('PASS 20.11 scope: '+unchanged+' production files identical to delivered 20.10; '+changed+' authorized market/data/UI/version changes backed up. Camera, native input, physics, AI, animations, renderer and original database binary unchanged.');
