// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Compile exact production methods and unchanged V20.2 counterparts; engine math is real.
const fs=require('fs'),path=require('path'),cp=require('child_process');
const root=path.resolve(__dirname,'../..'),src=path.join(root,'upstream/League-Soccer-master/src');
const read=n=>fs.readFileSync(path.join(src,n),'utf8').replaceAll('\r\n','\n');
const old=n=>fs.readFileSync(path.join(root,'history/pre_dribble_press/upstream/League-Soccer-master/src',n),'utf8').replaceAll('\r\n','\n');
function method(s,signature){const a=s.indexOf(signature);if(a<0)throw Error(signature);let depth=0,start=s.indexOf('{',a);for(let p=start;p<s.length;p++){if(s[p]==='{')depth++;if(s[p]==='}'&&!--depth)return s.slice(a,p+1);}throw Error(signature);}
const ai=read('onthepitch/AIsupport/AIfunctions.cpp'),utils=read('onthepitch/player/humanoid/humanoid_utils.cpp'),controller=read('onthepitch/player/controller/playercontroller.cpp'),human=read('onthepitch/player/humanoid/humanoid.cpp');
const parts=[];for(const [s,signature]of [[ai,'bool AI_UseCloseTouchControl('],[ai,'bool AI_IsActivePressure('],[ai,'unsigned int AI_GetBallControlMovement('],[utils,'Vector3 GetFrontOfFootOffsetRel('],[utils,'float StretchSprintTo('],[utils,'Vector3 GetBallControlVector('],[controller,'void PlayerController::_BallControlCommand('],[controller,'void PlayerController::_InterfereCommand(']])parts.push(method(s,signature));
parts.push(method(ai,'bool AI_IsTouchPlayer('));
parts.push(method(read('onthepitch/player/controller/humancontroller.cpp'),'void HumanController::_GetHidInput('));
parts.push(method(fs.readFileSync(path.join(root,'history/pre_pressshot_20_15/upstream/League-Soccer-master/src/onthepitch/player/controller/humancontroller.cpp'),'utf8'),'void HumanController::_GetHidInput(').replace('HumanController::_GetHidInput(','HumanController::Prior20_14HidInput('));
const movement=controller.slice(controller.indexOf('  const bool directPress='),controller.indexOf('\nvoid PlayerController::_CalculateSituation()'));
parts.push('void PlayerController::DirectPressCommand(const MentalImage* _mentalImage,PlayerCommandQueue& commandQueue){PlayerCommand command;Vector3 quantizedInputDirection=inputDirection,manualDirection=inputDirection,autoDirection=Vector3(1,0,0),autoLookDirection=Vector3(0,-1,0);float manualVelocityFloat=inputVelocityFloat,autoVelocityFloat=2,autoBias=1;'+movement);
parts.push(method(old('onthepitch/AIsupport/AIfunctions.cpp'),'unsigned int AI_GetBallControlMovement(').replace('AI_GetBallControlMovement(','OldBallControlMovement('));
parts.push(method(old('onthepitch/player/humanoid/humanoid_utils.cpp'),'Vector3 GetBallControlVector(').replace('GetBallControlVector(','OldBallControlVector('));
function requeue(s,prior){const a=s.indexOf(prior?'  if (localInterruptAnim == e_InterruptAnim_ReQueue && !(command.desiredFunctionType==e_FunctionType_Movement&&MobileMovementRetarget()))':'  // UFG_CLOSE_DRIBBLE_REQUEUE_BEGIN');const b=s.indexOf('  if (localInterruptAnim != e_InterruptAnim_ReQueue || currentAnim->frameNum > 12)',a);if(a<0||b<0)throw Error('Requeue');return 'bool Humanoid::'+(prior?'OldCanRequeue':'CanRequeue')+'(const PlayerCommand& command,e_InterruptAnim localInterruptAnim){'+s.slice(a,b)+'return true;}';}
parts.push(method(human,'bool Humanoid::MobileMovementRetarget() const'));
const pickup=human.slice(human.indexOf('  const bool mobilePickup='),human.indexOf('  // ------------------------ EXPERIMENTAL'));
parts.push('void Humanoid::MaybePickup(){const float ballDistanceNow=(match->GetBall()->Predict(0).Get2D()-spatialState.position).GetLength(),ballDistanceFuture=(match->GetBall()->Predict(200).Get2D()-(spatialState.position+spatialState.movement*.2f)).GetLength(),lastTouchBias=1.f,oppLastTouchBias=pickupOpponentBias;'+pickup+'}');
parts.push(requeue(human,false),requeue(old('onthepitch/player/humanoid/humanoid.cpp'),true));
for(const prior of [false,true])parts.push(method(prior?old('onthepitch/player/humanoid/humanoid.cpp'):human,'else if (currentAnim->functionType == e_FunctionType_Interfere)').replace('else if (currentAnim->functionType == e_FunctionType_Interfere)', 'void Humanoid::'+(prior?'OldTackle':'Tackle')+'()'));
const press=ai.match(/  \/\/ UFG_ACTIVE_PRESS_MOVEMENT_BEGIN([\s\S]*?)  \/\/ UFG_ACTIVE_PRESS_MOVEMENT_END/)[1];
parts.push('void PressMovement(const MentalImage* mentalImage,Player* player,const Vector3& playerPos,float haste,float desiredVelocityFloat,float bestVelocityTimeBased,Vector3& bestDirection,float& bestVelocityFloat){'+press+'}');
const collision=read('onthepitch/match.cpp').match(/      \/\/ UFG_PRESS_SHOULDER_BEGIN([\s\S]*?)      \/\/ UFG_PRESS_SHOULDER_END/)[1].replaceAll('GetDesignatedPossessionPlayer()','match->GetDesignatedPossessionPlayer()').replaceAll('GetBall()','match->GetBall()');
parts.push('float Shoulder(Match* match,Player* p1,Player* p2){float bounceBias=0;'+collision+'return bounceBias;}');
const defs=read('gamedefines.hpp');for(const name of ['distanceToVelocityMultiplier','defaultTouchOffset_ms','ballDistanceOptimizeThreshold','quantizeDirection'])parts.unshift(defs.match(new RegExp('const [^\\n;]+ '+name+'\\s*=[\\s\\S]*?;'))[0]);
for(const name of ['minRemainingMovementReQueueFrames','minRemainingTrapReQueueFrames','maxBallControlReQueueFrame'])parts.unshift(human.match(new RegExp('const int '+name+'\\s*=[\\s\\S]*?;'))[0]);
const fixture=fs.readFileSync(path.join(__dirname,'UFGDribblePressFixture.hpp'),'utf8');
const cases=fs.readFileSync(path.join(__dirname,'UFGDribblePressCases.cpp'),'utf8');
const out=path.join(root,'project/verification/host');fs.mkdirSync(out,{recursive:true});const file=path.join(out,'dribble_press.cpp'),exe=path.join(out,'dribble_press.exe');fs.writeFileSync(file,fixture+'\n'+parts.join('\n')+'\n'+fs.readFileSync(path.join(__dirname,'UFGPowerPressCases.hpp'),'utf8')+'\n'+cases);
const math=fs.readdirSync(path.join(src,'base/math')).filter(n=>n.endsWith('.cpp')).map(n=>path.join(src,'base/math',n));
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-Wno-ignored-attributes','-include',path.join(__dirname,'UFGHostCompat.hpp'),'-I'+src,'-I'+path.join(root,'deps/boost'),'-I'+path.join(root,'deps/include'),'-I'+path.join(root,'deps/SDL2/include'),file,...math,'-o',exe],{stdio:'inherit'});
cp.execFileSync(exe,[],{stdio:'inherit'});
