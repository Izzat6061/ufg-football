// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Native goal-only exclusion and actual normal/replay mesh restoration.
const fs=require('fs'),path=require('path'),cp=require('child_process'),root=path.resolve(__dirname,'../..'),src=path.join(root,'upstream/League-Soccer-master/src');
const read=f=>fs.readFileSync(path.join(src,f),'utf8');
function method(s,sig){let a=s.indexOf(sig),b=s.indexOf('{',a),d=0;if(a<0)throw Error(sig);for(let i=b;i<s.length;i++){if(s[i]==='{')d++;if(s[i]==='}'&&!--d)return s.slice(a,i+1);}throw Error(sig);}
const match=read('onthepitch/match.cpp'),humanoid=read('onthepitch/player/humanoid/humanoidbase.cpp');
const begin=match.indexOf('      // UFG_SOLO_BACKGROUND_BEGIN'),end=match.indexOf('      // UFG_SOLO_BACKGROUND_END',begin);
if(begin<match.indexOf('CaptureReplayFrame(fetchedbuf_actualTime_ms')||end<begin)throw Error('Exclusion must follow native replay capture');
const hide=method(read('onthepitch/player/humanoid/humanoidbase.hpp'),'  void Hide()'),restore=method(humanoid,'void HumanoidBase::UpdateFullbodyNodes()');
const block=match.slice(begin,end),hero=match.slice(match.indexOf('      for(int actor=0;actor<ufg::GoalActorCount;',end),match.indexOf('    // UFG_GOAL_AFTER_REPLAY_END',end));
const code=`#include <memory>
#include <cstdio>
#include "onthepitch/mobilegoalcelebration.hpp"
using namespace ufg;using namespace blunted;
#include "base/log.hpp"
namespace blunted{void Log(e_LogType,const std::string&,const std::string&,const std::string&){std::exit(1);}}
constexpr int e_SpatialDataType_Both=0;
struct Node{Vector3 position=Vector3(0);Quaternion rotation;Vector3 GetPosition(){return position;}Vector3 GetDerivedPosition(){return position;}Quaternion GetDerivedRotation(){return rotation;}void SetPosition(Vector3 p,bool=false){position=p;}void SetRotation(Quaternion q,bool=false){rotation=q;}void RecursiveUpdateSpatialData(int){}};
struct Joint{std::shared_ptr<Node> node=std::make_shared<Node>();Quaternion orientation;Vector3 position;};
struct HumanoidBase{std::shared_ptr<Node> humanoidNode=std::make_shared<Node>(),fullbodyNode=std::make_shared<Node>(),hairStyle=std::make_shared<Node>();Vector3 fullbodyOffset;std::vector<Joint> joints=std::vector<Joint>(3);float zMultiplier=1;bool donorBody=false;${hide}void UpdateFullbodyNodes();};
${restore}
struct PlayerBase{int id=0,shown=0;HumanoidBase h;int GetID(){return id;}bool IsActive(){return true;}void PutMobileGoalPresentation(const GoalScene&,int actor,unsigned long){if(actor<0)h.Hide();else{shown++;h.UpdateFullbodyNodes();}}};
using Player=PlayerBase;
struct Match{GoalScene fetchedbuf_mobileGoalScene;std::vector<Player*> players;std::vector<PlayerBase*> refs;void GetActiveTeamPlayers(int team,std::vector<Player*>& out){for(auto* p:players)if(p->id/11==team)out.push_back(p);}void GetOfficialPlayers(std::vector<PlayerBase*>& out){out=refs;}Player* GetPlayer(int id){for(auto* p:players)if(p->id==id)return p;return nullptr;}void Put(){const unsigned long goalTime=1000;
${block}
${hero}
};
void check(bool ok){if(!ok){std::puts("FAIL solo cast/restore");std::exit(1);}}
int main(){for(int scorer=0;scorer<22;scorer++)for(bool donor:{false,true}){Match m;std::array<Player,22> players;std::array<PlayerBase,3> refs;for(int i=0;i<22;i++){players[i].id=i;m.players.push_back(&players[i]);players[i].h.humanoidNode->position=Vector3(i,i*.5f,0);players[i].h.joints[2].node->position=Vector3(i,i*.5f,1.7f);players[i].h.donorBody=donor;}for(auto& p:refs)m.refs.push_back(&p);m.fetchedbuf_mobileGoalScene.actors[0].id=scorer;m.Put();for(auto& p:players){check(p.shown==(p.id==scorer));check((p.h.humanoidNode->position-Vector3(p.id,p.id*.5f,0)).GetLength()<.001f);if(p.id!=scorer)check(p.h.fullbodyNode->position.coords[2]==-1000);p.h.UpdateFullbodyNodes();check((p.h.fullbodyNode->position-Vector3(p.id,p.id*.5f,0)).GetLength()<.001f);check(donor?p.h.hairStyle->position.coords[2]==-1000:std::fabs(p.h.hairStyle->position.coords[2]-1.7f)<.001f);}for(auto& p:refs)check(p.h.fullbodyNode->position.coords[2]==-1000);}
std::puts("PASS exact solo cast: all 22 scorer IDs, 21 background players and 3 officials excluded after replay capture; actual native Hide/UpdateFullbodyNodes restore body and hair on normal/replay render, both donor modes, simulation roots unchanged.");}
`;
const out=path.join(root,'project/verification/host'),file=path.join(out,'solo_cast.cpp'),exe=path.join(out,'solo_cast.exe');fs.writeFileSync(file,code);
const math=fs.readdirSync(path.join(src,'base/math')).filter(f=>f.endsWith('.cpp')).map(f=>path.join(src,'base/math',f));cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-Wno-ignored-attributes','-include',path.join(__dirname,'UFGHostCompat.hpp'),'-I'+src,'-I'+path.join(root,'deps/boost'),'-I'+path.join(root,'deps/include'),'-I'+path.join(root,'deps/SDL2/include'),file,...math,'-o',exe],{stdio:'inherit'});cp.execFileSync(exe,[],{stdio:'inherit'});
