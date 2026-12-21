// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),cp=require('child_process');
const root=path.resolve(__dirname,'../..'),src='upstream/League-Soccer-master/src/';
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replaceAll('\r\n','\n');
const check=(v,m)=>{if(!v)throw Error(m);};
const match=read(src+'onthepitch/match.cpp');
const gesture=read(src+'onthepitch/player/controller/humancontroller.cpp');check(gesture.includes('touch?3:2')&&gesture.includes('knockStick.GetLength()>=.65f')&&gesture.includes('GetDotProduct(player->GetDirectionVec())>=.65f')&&gesture.includes('CastPlayer()->HasPossession()&&knockForward'),'Triple sprint forward/possession gate missing');
const knock=read(src+'onthepitch/player/controller/humancontroller.cpp').match(/const bool knockOn = ([^;]+);/)[1];
const block=match.match(/  \/\/ UFG_ROOM_PROCESS_BEGIN[^\n]*\n([\s\S]*?)  \/\/ UFG_ROOM_PROCESS_END/)[1].replace('#ifdef __ANDROID__','').replace('#endif','');
const fixture=`#include "mobile_room.hpp"
#include "onthepitch/sprinttap.hpp"
#include <cassert>
#include <cstdio>
enum DeviceType{e_HIDeviceType_Touch,e_HIDeviceType_Gamepad};struct Device{DeviceType type;DeviceType GetDeviceType(){return type;}};
bool Knock(SprintTap& sprintTap,Device* hid){return ${knock};}
struct Goals{int h=0,a=0;void SetGoalCount(int side,int n){(side?a:h)=n;}};
struct Iterations{int data=0;void Lock(){}void Unlock(){}};
struct Match{Goals goals;Goals* matchData=&goals;unsigned long actualTime_ms=0,matchTime_ms=0;Iterations iterations;int nativeTicks=0;void Process(){${block}++nativeTicks;}};
int main(){using namespace ufg::room;Match offline;Close();offline.Process();assert(offline.nativeTicks==1);
Begin(1);inMatch=true;Match host;host.Process();assert(host.nativeTicks==0);connected=true;host.Process();assert(host.nativeTicks==0);peerReady=true;host.Process();assert(host.nativeTicks==1);lost=true;host.Process();assert(host.nativeTicks==1);
Begin(2);inMatch=true;connected=true;guestActual=22000;guestClock=5400000;guestHome=2;guestAway=1;Match guest;for(int i=0;i<100;i++)guest.Process();assert(guest.nativeTicks==0&&guest.iterations.data==100&&guest.actualTime_ms==22000&&guest.matchTime_ms==5400000&&guest.goals.h==2&&guest.goals.a==1);
std::puts("PASS exact production Match::Process room gate: offline original tick, host waits for peer load, lost connection freezes, guest copies clock/score and never executes native physics/referee/AI/gameover signals.");}
`;
const verified=fixture;
const out=path.join(root,'project/verification/host'),file=path.join(out,'room_match.cpp'),exe=path.join(out,'room_match.exe');fs.writeFileSync(file,verified);
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-I'+path.join(root,'project/jni'),'-I'+path.join(root,src),file,'-o',exe],{stdio:'inherit'});cp.execFileSync(exe,[],{stdio:'inherit'});
const game=read(src+'gametask.cpp'),ui=read('project/jni/mobile_ui.cpp'),bridge=read('project/jni/mobile_bridge.cpp'),render=read('project/jni/mobile_room.cpp');
check(game.indexOf('ufg::room::Render(match)')>game.indexOf('if(!ufg::room::Guest()'),'Pose renderer must follow host Put and bypass guest Put');
check(game.includes('ufg::room::MarkLoaded()'),'Guest READY missing after match creation');
check(match.includes('room::ApplyRosters(matchData->GetTeamData(0),matchData->GetTeamData(1))'),'Both personal rosters must load before team players initialize');
check(ui.includes('if(a.team!=room::localRoster.team||a.ids!=room::localRoster.ids)return false'),'Guest XI identity check missing');
check(ui.includes('room::homeRoster=room::localRoster;room::awayRoster=room::peerRoster'),'Independent clubs/XI mapping missing');
check(render.includes('r.ids[i]=card->databaseID')&&render.includes('a.id=slot'),'Cross-phone donor IDs must resolve via stable sources; poses use XI slots');
check(ui.includes('GetControllers()[i]==TouchGamepad::GetRemote()')&&ui.includes('gamer->GetHIDevice()==TouchGamepad::GetInstance()'),'Peer controller/HUD isolation missing');
check(bridge.includes('ufg::room::QueueLocalInput')&&bridge.includes('ufg::room::ApplyRemoteInput()'),'Input transport is not connected to native snapshots');
check(ui.includes('personalStore.Buy(personalTeam')&&ui.includes('team->ReplaceCareerRoster(profile.roster)'),'Personal purchase and match roster disconnected');
console.log('PASS native/Java room wiring contract: two controller sides, both XI/bench rosters, stable donor keys, load barrier, replica render order, snapshot routing and personal market-to-match linkage.');
