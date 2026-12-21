// Execute actual shooting/aim/keeper gates, actual spin conversion and native air forces.
const fs=require('fs'),path=require('path'),cp=require('child_process');
const root=path.resolve(__dirname,'../..'),src=path.join(root,'upstream/League-Soccer-master/src');
const read=n=>fs.readFileSync(path.join(src,n),'utf8').replaceAll('\r\n','\n');
function method(s,sig){let a=s.indexOf(sig),start=s.indexOf('{',a),depth=0;if(a<0)throw Error(sig);for(let i=start;i<s.length;i++){if(s[i]==='{')depth++;if(s[i]==='}'&&!--depth)return s.slice(a,i+1);}throw Error(sig);}
const ai=read('onthepitch/AIsupport/AIfunctions.cpp'),utils=read('onthepitch/player/humanoid/humanoid_utils.cpp'),body=read('onthepitch/player/humanoid/humanoid.cpp'),goalie=read('onthepitch/player/controller/strategies/offtheball/goalie_default.cpp'),ball=read('onthepitch/ball.cpp');
const prior=fs.readFileSync(path.join(root,'history/pre_pressshot_20_15/upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoid_utils.cpp'),'utf8');
let parts=[fs.readFileSync(path.join(__dirname,'UFGFinishFixture.hpp'),'utf8')];
for(const name of ['pitchHalfW','goalHalfWidth'])parts.push(read('gamedefines.hpp').match(new RegExp('const [^\\n;]+ '+name+'\\s*=[\\s\\S]*?;'))[0]);
for(const sig of ['bool AI_IsTouchPlayer(','bool AI_IsFreshMobilePowerShot(','Vector3 AI_GetShotDirection('])parts.push(method(ai,sig));
parts.push(method(utils,'Vector3 GetShotVector('),method(prior,'Vector3 GetShotVector(').replace('GetShotVector(','Prior20_14ShotVector('));
parts.push(method(ball,'void Ball::SetRotation(radian x,'));
const magnus=method(ball,'if (swerve_enabled)');
parts.push('void NativeAirStep(BallPhysicsState& state,const BallPhysicsConfig& config,const Quaternion& rotationPredict_ms){float timeStep=.01f;ApplyBallMotionForces(state,config,timeStep);Vector3& momentumPredict=state.momentum;bool swerve_enabled=true;'+magnus+'state.position+=state.momentum*timeStep;}');
const reaction=method(goalie,'if(AI_IsFreshMobilePowerShot(match,team->GetID(),190))');
parts.push('void NativeKeeperReaction(Match* match,Team* team,Player* player,Vector3& targetPos,float& maxVelocity){'+reaction+'}');
const a=body.indexOf('        float radiusCheatOffset = 0.0f;'),b=body.indexOf('        if (functionType == e_FunctionType_ShortPass)',a);
parts.push('std::pair<float,float> NativeReach(Match* match,Team* team,Function functionType,Vector3 ballPos,float touchFrameAwkwardness){const bool rocketBlock=(functionType==e_FunctionType_Interfere||functionType==e_FunctionType_Trap)&&AI_IsFreshMobilePowerShot(match,team->GetID(),320);const bool rocketSave=functionType==e_FunctionType_Deflect&&AI_IsFreshMobilePowerShot(match,team->GetID(),1200);'+body.slice(a,b)+'return {radiusFactor,radiusCheatOffset};}');
parts.push(fs.readFileSync(path.join(__dirname,'UFGPowerPlayCases.cpp'),'utf8'));
const out=path.join(root,'project/verification/powerplay');fs.mkdirSync(out,{recursive:true});const file=path.join(out,'powerplay.cpp'),exe=path.join(out,'powerplay.exe');fs.writeFileSync(file,parts.join('\n'));
const math=fs.readdirSync(path.join(src,'base/math')).filter(n=>n.endsWith('.cpp')).map(n=>path.join(src,'base/math',n));
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-Wno-ignored-attributes','-include',path.join(__dirname,'UFGHostCompat.hpp'),'-I'+src,'-I'+path.join(root,'deps/boost'),'-I'+path.join(root,'deps/include'),'-I'+path.join(root,'deps/SDL2/include'),file,path.join(src,'onthepitch/ballphysics.cpp'),...math,'-o',exe],{stdio:'inherit'});
cp.execFileSync(exe,[path.join(out,'flights.csv')],{stdio:'inherit'});
