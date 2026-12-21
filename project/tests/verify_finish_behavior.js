// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Compile production methods against real engine vector math; classes supply deterministic match/animation fixtures.
const fs=require('fs'),path=require('path'),cp=require('child_process');
const root=path.resolve(__dirname,'../..'),src=path.join(root,'upstream/League-Soccer-master/src');
const read=n=>fs.readFileSync(path.join(src,n),'utf8').replaceAll('\r\n','\n');
const old=n=>fs.readFileSync(path.join(root,'history/pre_finish_20_4/upstream/League-Soccer-master/src',n),'utf8').replaceAll('\r\n','\n');
function method(s,signature){const a=s.indexOf(signature);if(a<0)throw Error(signature);let d=0,start=s.indexOf('{',a);for(let p=start;p<s.length;p++){if(s[p]==='{')d++;if(s[p]==='}'&&!--d)return s.slice(a,p+1);}throw Error(signature);}
const ai=read('onthepitch/AIsupport/AIfunctions.cpp'),human=read('onthepitch/player/controller/humancontroller.cpp');
const parts=[];
for(const sig of ['bool AI_IsTouchPlayer(','bool AI_HasRecentRecoveryContact(','Vector3 AI_GetShotDirection(','TimeNeeded AI_GetTimeNeededForDistance_ms('])parts.push(method(ai,sig));
parts.push(method(old('onthepitch/AIsupport/AIfunctions.cpp'),'Vector3 AI_GetShotDirection(').replace('AI_GetShotDirection(','OldShotDirection('));
for(const prior of [false,true])parts.push(method((prior?old:read)('onthepitch/player/humanoid/humanoid_utils.cpp'),'Vector3 GetShotVector(').replace('GetShotVector(',prior?'OldShotVector(':'GetShotVector('));
parts.push(method(read('onthepitch/player/humanoid/humanoid.cpp'),'bool Humanoid::MobileRecoveryKickReady() const'));
const selection=ai.slice(ai.indexOf('Player* AI_GetBestSwitchTargetPlayer('),ai.indexOf('  // find most interesting position on pitch',ai.indexOf('Player* AI_GetBestSwitchTargetPlayer(')));
parts.push(selection+'return nullptr;}');
const cancel=human.slice(human.indexOf('  const bool recoveryContact='),human.indexOf('  // cancel pressure and such'));
parts.push('bool CancelBuffer(Player* p,Match* match,int age,bool armed=false){int actionMode=2,gauge_ms=100,actionBufferTime_ms=age;struct{bool armed;}mobileOneTouch{armed};auto CastPlayer=[&](){return p;};'+cancel+'return actionMode==0;}');
const defs=read('gamedefines.hpp');for(const name of ['pitchHalfW','goalHalfWidth'])parts.unshift(defs.match(new RegExp('const [^\\n;]+ '+name+'\\s*=[\\s\\S]*?;'))[0]);
const out=path.join(root,'project/verification/host');fs.mkdirSync(out,{recursive:true});const file=path.join(out,'finish.cpp'),exe=path.join(out,'finish.exe');
fs.writeFileSync(file,fs.readFileSync(path.join(__dirname,'UFGFinishFixture.hpp'),'utf8')+'\n'+parts.join('\n')+'\n'+fs.readFileSync(path.join(__dirname,'UFGFinishCases.cpp'),'utf8'));
const math=fs.readdirSync(path.join(src,'base/math')).filter(n=>n.endsWith('.cpp')).map(n=>path.join(src,'base/math',n));
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-Wno-ignored-attributes','-include',path.join(__dirname,'UFGHostCompat.hpp'),'-I'+src,'-I'+path.join(root,'deps/boost'),'-I'+path.join(root,'deps/include'),'-I'+path.join(root,'deps/SDL2/include'),file,...math,'-o',exe],{stdio:'inherit'});
cp.execFileSync(exe,[],{stdio:'inherit'});
