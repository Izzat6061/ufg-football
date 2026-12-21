// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
// Compile exact production methods against deterministic engine fixtures.
// No duplicate implementation of input mapping, containment routing or retargeting.
const fs=require('fs'),path=require('path'),cp=require('child_process');
const root=path.resolve(__dirname,'../..'),src=path.join(root,'upstream/League-Soccer-master/src');
const human=fs.readFileSync(path.join(src,'onthepitch/player/controller/humancontroller.cpp'),'utf8');
const humanoid=fs.readFileSync(path.join(src,'onthepitch/player/humanoid/humanoid.cpp'),'utf8');
function method(source,signature){const a=source.indexOf(signature);if(a<0)throw Error(signature);let depth=0,start=source.indexOf('{',a);for(let p=start;p<source.length;p++){if(source[p]==='{')depth++;if(source[p]==='}'&&!--depth)return source.slice(a,p+1);}throw Error('Unclosed method');}
const methods=[method(human,'void HumanController::_GetHidInput('),method(human,'Player* HumanController::_MobileContainmentTarget() const'),method(human,'bool HumanController::IsSuperCancelling() const'),method(human,'int HumanController::GetMobileDefenceMode() const'),method(humanoid,'bool Humanoid::MobileMovementRetarget() const')].join('\n');
const shotPower=human.match(/if \(mobileAction\) command\.touchInfo\.desiredPower = ([^;]+);/)[1];
const requestStart=human.indexOf('  if (match->IsInPlay() && !match->IsInSetPiece() && !IsSuperCancelling()) {');
const requestEnd=human.indexOf('  if (commandQueue.size() > 0)',requestStart);
if(requestStart<0||requestEnd<0)throw Error('Reception/movement block missing');
const requestBlock='void HumanController::AppendCommands(PlayerCommandQueue& commandQueue){Player* containmentTarget=_MobileContainmentTarget();\n'+human.slice(requestStart,requestEnd)+'\n}';
const resetStart=human.indexOf('  e_FunctionType functionType = CastPlayer()->GetCurrentFunctionType();');
const resetEnd=human.indexOf('  if (actionMode == 1 &&',resetStart);
const resetBlock='void HumanController::ClearCompletedAction(){\n'+human.slice(resetStart,resetEnd)+'\n}';
const fixtures=String.raw`
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <limits>
#include <map>
#include <vector>
#include "base/math/vector3.hpp"
#include "base/log.hpp"
#include "mobile_match_settings.hpp"
#include "onthepitch/mobilecontrol.hpp"
#include "utils/difficulty.hpp"
using namespace blunted;
namespace blunted {void Log(e_LogType,const std::string&,const std::string&,const std::string& message){std::fprintf(stderr,"%s\n",message.c_str());}}
enum Device {e_HIDeviceType_Touch,e_HIDeviceType_Keyboard,e_HIDeviceType_Gamepad};
enum Button {e_ButtonFunction_Sprint,e_ButtonFunction_Dribble,e_ButtonFunction_Switch,e_ButtonFunction_Pressure};
enum Function {e_FunctionType_Movement,e_FunctionType_Shot,e_FunctionType_Trap,e_FunctionType_BallControl,e_FunctionType_Interfere,e_FunctionType_ShortPass,e_FunctionType_LongPass,e_FunctionType_HighPass};
using e_FunctionType=Function;using PlayerCommandQueue=std::vector<Function>;constexpr int e_Velocity_Idle=0;
enum class HumanSpeedType {Sprint,Run,SlowDribble};
constexpr float analogStickDeadzone=.12f,idleVelocity=0;
struct Config{};Config config;Config* GetConfiguration(){return &config;}
float ReadConfiguredHumanSpeed(const Config&,HumanSpeedType type){return type==HumanSpeedType::Sprint?7.8f:type==HumanSpeedType::Run?4.8f:3.f;}
bool UsesFullyManualPlayerSwitching(const Config&){return false;}
struct IHIDevice {Device type=e_HIDeviceType_Touch;Vector3 direction=Vector3(1,0,0);bool buttons[4]={};Device GetDeviceType()const{return type;}Vector3 GetDirection()const{return direction;}bool GetButton(Button b)const{return buttons[b];}};
struct ExternalController {virtual ~ExternalController()=default;};
struct PlayerBase {virtual ~PlayerBase()=default;};
struct Player:PlayerBase {int id=0;bool active=true,possession=true,touchPending=false;Function function=e_FunctionType_Movement;Vector3 position=Vector3(0),direction=Vector3(1,0,0);ExternalController* controller=nullptr;
 Function GetCurrentFunctionType()const{return function;}bool TouchPending()const{return touchPending;}int GetEnumVelocity()const{return 1;}
 bool IsActive(){return active;}int GetTeamID()const{return id;}bool HasPossession()const{return possession;}Vector3 GetPosition()const{return position;}Vector3 GetDirectionVec()const{return direction;}float GetFloatVelocity()const{return 4.8f;}ExternalController* GetExternalController(){return controller;}};
struct Team {int GetID()const{return 0;}};
struct Ball {Vector3 position=Vector3(.8f,0,.11f);Vector3 Predict(int)const{return position;}};
struct Match {bool play=true,setPiece=false,pause=false;Player* carrier=nullptr;Ball ball;bool IsInPlay()const{return play;}bool IsInSetPiece()const{return setPiece;}bool GetPause()const{return pause;}Player* GetDesignatedPossessionPlayer()const{return carrier;}Player* GetBallRetainer()const{return nullptr;}Ball* GetBall(){return &ball;}};
struct HumanController:ExternalController {IHIDevice* hid;Player* player;Team* team;Match* match;int actionMode=0;
 int gauge_ms=100,actionBufferTime_ms=100,mobileContainmentCarrier=-1;Vector3 inputDirection=Vector3(1,0,0);float inputVelocityFloat=4.8f;
 struct {bool Consume(){return false;}}sprintTap;struct{bool armed=true;void Clear(){armed=false;}}mobileOneTouch;
 bool nativeMagnet=false,nativeHaste=false,nativeTackle=false,containmentUsed=false;
 void _BallControlCommand(PlayerCommandQueue& q,bool,bool,bool,bool){q.push_back(e_FunctionType_BallControl);}
 void _TrapCommand(PlayerCommandQueue& q,bool,bool){q.push_back(e_FunctionType_Trap);}
 void _InterfereCommand(PlayerCommandQueue& q,bool any){nativeTackle=any;q.push_back(e_FunctionType_Interfere);}
 void _MovementCommand(PlayerCommandQueue& q,bool magnet,bool haste){nativeMagnet=magnet;nativeHaste=haste;q.push_back(e_FunctionType_Movement);}
 void _MobileContainmentCommand(PlayerCommandQueue& q,Player*){containmentUsed=true;q.push_back(e_FunctionType_Movement);}
 void AppendCommands(PlayerCommandQueue&);void ClearCompletedAction();
 Player* CastPlayer()const{return player;}float GetLastSwitchBias()const{return 0;}IHIDevice* GetHIDevice(){return hid;}int GetActionMode(){return actionMode;}
 void _GetHidInput(Vector3&,float&);Player* _MobileContainmentTarget()const;bool IsSuperCancelling()const;int GetMobileDefenceMode()const;};
struct Clip {std::map<std::string,std::string> variables;std::string GetVariable(const std::string& key){return variables[key];}};
struct Animation {Function functionType=e_FunctionType_Movement;int frameNum=3,touchFrame=-1;Clip* anim;struct{Vector3 desiredDirection=Vector3(1,0,0);}originatingCommand;};
struct Humanoid {PlayerBase* player;Match* match;Animation* currentAnim;bool MobileMovementRetarget()const;};
`;
const cases=String.raw`
int main(){
 IHIDevice device;Player player,enemy;enemy.id=1;Team team;Match match;match.carrier=&enemy;
 HumanController human;human.hid=&device;human.player=&player;human.team=&team;human.match=&match;player.controller=&human;
 Vector3 direction;float speed;
 for(int mode:{0,2})for(int angle=0;angle<360;angle+=15){human.actionMode=mode;device.direction=Vector3(1,0,0).GetRotated2D(angle*3.14159265f/180.f)*.5f;
  human._GetHidInput(direction,speed);assert((direction-device.direction.GetNormalized(0)).GetLength()<.001f);assert(std::fabs(speed-4.8f)<.001f);}
 human.actionMode=0;float last=0;
 for(float amount:{0.f,.05f,.051f,.1f,.25f,.499f,.5f,1.f}){device.direction=Vector3(amount,0,0);human._GetHidInput(direction,speed);assert(speed>=last-.001f);if(amount<=.05f)assert(speed==0);last=speed;}
 device.type=e_HIDeviceType_Gamepad;device.direction=Vector3(.5f,0,0);human._GetHidInput(direction,speed);assert(speed<4.8f);
 device.direction=Vector3(.75f,0,0);human._GetHidInput(direction,speed);assert(std::fabs(speed-4.8f)<.001f);
 device.type=e_HIDeviceType_Touch;device.direction=Vector3(-1,0,0);device.buttons[e_ButtonFunction_Sprint]=true;human._GetHidInput(direction,speed);assert(std::fabs(speed-7.8f)<.001f&&direction.coords[0]<-.99f);
 device.buttons[e_ButtonFunction_Sprint]=false;device.buttons[e_ButtonFunction_Dribble]=true;assert(human._MobileContainmentTarget()==&enemy&&human.GetMobileDefenceMode()==2);
 device.buttons[e_ButtonFunction_Pressure]=true;assert(human._MobileContainmentTarget()==nullptr&&human.GetMobileDefenceMode()==1);
 device.buttons[e_ButtonFunction_Sprint]=true;assert(!human.IsSuperCancelling());
 human.team=nullptr;assert(human.IsSuperCancelling());human.team=&team;
 human.player=nullptr;assert(human.IsSuperCancelling());human.player=&player;
 device.buttons[e_ButtonFunction_Pressure]=false;assert(!human.IsSuperCancelling());
 match.carrier=&player;assert(human.IsSuperCancelling());match.carrier=&enemy;
 device.buttons[e_ButtonFunction_Sprint]=false;match.pause=true;assert(human._MobileContainmentTarget()==nullptr);match.pause=false;
 match.setPiece=true;assert(human._MobileContainmentTarget()==nullptr);match.setPiece=false;
 human.actionMode=2;assert(human._MobileContainmentTarget()==nullptr);human.actionMode=0;
 device.buttons[e_ButtonFunction_Dribble]=false;
 Clip clip;Animation animation;animation.anim=&clip;Humanoid humanoid{&player,&match,&animation};
 device.direction=Vector3(1,0,0).GetRotated2D(.09f);assert(humanoid.MobileMovementRetarget());
 animation.frameNum=2;assert(!humanoid.MobileMovementRetarget());animation.frameNum=3;
 device.direction=Vector3(1,0,0).GetRotated2D(.07f);assert(!humanoid.MobileMovementRetarget());
 device.direction=Vector3(-1,0,0);assert(humanoid.MobileMovementRetarget());
 for(Function type:{e_FunctionType_Shot,e_FunctionType_Trap,e_FunctionType_BallControl}){animation.functionType=type;assert(!humanoid.MobileMovementRetarget());}animation.functionType=e_FunctionType_Movement;
 animation.touchFrame=7;assert(!humanoid.MobileMovementRetarget());animation.touchFrame=-1;
 clip.variables["incoming_special_state"]="trip";assert(!humanoid.MobileMovementRetarget());clip.variables.clear();
 human.actionMode=2;assert(!humanoid.MobileMovementRetarget());human.actionMode=0;
 device.type=e_HIDeviceType_Gamepad;assert(!humanoid.MobileMovementRetarget());device.type=e_HIDeviceType_Touch;
 // Run the exact production queue block with a buffered kick and both armed states.
 for(bool armed:{false,true})for(Function kick:{e_FunctionType_ShortPass,e_FunctionType_LongPass,e_FunctionType_HighPass,e_FunctionType_Shot}){
  human.actionMode=2;human.mobileOneTouch.armed=armed;human.inputDirection=Vector3(0,1,0);human.inputVelocityFloat=4.8f;
  PlayerCommandQueue queue{kick};human.AppendCommands(queue);
  assert(queue[0]==kick&&queue[1]==e_FunctionType_BallControl&&queue[2]==e_FunctionType_Trap&&queue.back()==e_FunctionType_Movement);
  assert(human.inputDirection==Vector3(0,1,0)&&human.inputVelocityFloat==4.8f&&human.nativeMagnet&&human.nativeHaste);
 }
 human.actionMode=0;device.buttons[e_ButtonFunction_Pressure]=true;
 for(bool matchUp:{false,true}){device.buttons[e_ButtonFunction_Dribble]=matchUp;human.containmentUsed=false;PlayerCommandQueue queue;human.AppendCommands(queue);assert(human.nativeTackle&&human.nativeMagnet&&human.nativeHaste&&!human.containmentUsed);}
 device.buttons[e_ButtonFunction_Pressure]=false;device.buttons[e_ButtonFunction_Dribble]=true;human.containmentUsed=false;{PlayerCommandQueue queue;human.AppendCommands(queue);assert(human.containmentUsed&&queue[0]==e_FunctionType_BallControl&&queue[1]==e_FunctionType_Trap);}
 device.buttons[e_ButtonFunction_Dribble]=false;
 for(Function action:{e_FunctionType_ShortPass,e_FunctionType_LongPass,e_FunctionType_HighPass,e_FunctionType_Shot}){
  human.actionMode=2;human.mobileOneTouch.armed=true;player.function=action;player.touchPending=true;human.ClearCompletedAction();assert(human.actionMode==2);
  player.touchPending=false;player.function=e_FunctionType_Trap;human.ClearCompletedAction();assert(human.actionMode==2);
  player.function=action;human.ClearCompletedAction();assert(human.actionMode==0&&!human.mobileOneTouch.armed&&human.gauge_ms==0&&human.actionBufferTime_ms==0);
 }
 using namespace ufg::ui;MobileMatchSettings settings;
 for(int level=0;level<5;level++){
  float difficulty=level*.25f;std::string value=std::to_string(difficulty);
  assert(ParseMobileDifficulty(value)==difficulty);
  assert(ParseMobileMatchSettings("3 8 10 "+value,settings)&&settings.home==3&&settings.away==8&&settings.minutes==10&&settings.difficulty==difficulty);
  assert(DifficultyFromStep(level)==difficulty&&DifficultyToStep(difficulty)==level);
 }
 for(std::string invalid:{"","x","nan","inf","0.5 junk"})assert(ParseMobileDifficulty(invalid,.75f)==.75f);
 assert(ParseMobileDifficulty("",std::numeric_limits<float>::quiet_NaN())==.25f);
 for(std::string invalid:{"","1 1 10 .5","-1 3 10 .5","1 2 10 nan","1 2 10 inf","1 2 10 .5 garbage","1 2 10"})assert(!ParseMobileMatchSettings(invalid,settings));
 assert(ParseMobileMatchSettings("1 2 1 -1",settings)&&settings.minutes==5&&settings.difficulty==0);
 assert(ParseMobileMatchSettings("1 2 99 2",settings)&&settings.minutes==20&&settings.difficulty==1);
 assert(kDefaultDifficulty==.25f);
 float previousPower=0;for(int hold=0;hold<=100;hold++){float power=TouchShotPower(hold*.01f);assert(power>=.56f&&power<=.98001f&&power>=previousPower);previousPower=power;}
 puts("PASS exact production methods: 48 directional/run cases; eight buffered kick/fallback queues; native pressure/magnet priority; completed-action reset; safe retarget; 101 shot charges; all five difficulty launch values and malformed input.");
}
`;
const out=path.join(root,'project/verification/host');fs.mkdirSync(out,{recursive:true});const file=path.join(out,'repair_production_methods.cpp'),exe=path.join(out,'repair_production_methods.exe');fs.writeFileSync(file,fixtures+'\n'+methods+'\n'+requestBlock+'\n'+resetBlock+'\nfloat TouchShotPower(float gaugeFactor){return '+shotPower+';}\n'+cases);
const math=fs.readdirSync(path.join(src,'base/math')).filter(n=>n.endsWith('.cpp')).map(n=>path.join(src,'base/math',n));
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-include',path.join(__dirname,'UFGHostCompat.hpp'),'-I'+src,'-I'+path.join(root,'project/jni'),'-I'+path.join(root,'deps/boost'),'-I'+path.join(root,'deps/include'),'-I'+path.join(root,'deps/SDL2/include'),file,...math,'-o',exe],{stdio:'inherit'});
cp.execFileSync(exe,[],{stdio:'inherit'});
