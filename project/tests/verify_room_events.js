// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Compile the actual game-thread event dispatcher, not a reimplementation.
const fs=require('fs'),path=require('path'),cp=require('child_process');
const root=path.resolve(__dirname,'../..'),src=fs.readFileSync(path.join(root,'project/jni/mobile_ui.cpp'),'utf8');
const start=src.indexOf('void RoomEvents(Gui2Page* page)'),open=src.indexOf('{',start);let depth=0,end=-1;
for(let i=open;i<src.length;i++){if(src[i]==='{')depth++;else if(src[i]==='}'&&!--depth){end=i+1;break;}}
if(start<0||end<0)throw Error('Production RoomEvents missing');
const fixture=`#include "mobile_room.hpp"
#include <cassert>
#include <cstdio>
namespace room=ufg::room;
namespace ufg::room {bool NormalizeRoster(Roster& r){return r.valid();}}
struct Gui2Page{};bool roomOpen=true;int epoch=0,starts=0,actions=0;
bool ReadRoomStart(const room::Bytes& b){return b==room::Bytes{42};}
void StartRoom(Gui2Page*){starts++;room::inMatch=true;}
void Command(int,const std::string&,const std::string&){actions++;}
void LeaveRoom(){room::Close();roomOpen=false;}
${src.slice(start,end)}
int main(){
 room::Close();room::Post(room::Status,{},"searching");room::Post(room::Addresses,{},"192.168.43.1");RoomEvents(nullptr);
 assert(room::role==0&&room::statusText=="searching"&&room::addressText=="192.168.43.1"&&epoch==2);
 roomOpen=false;room::Post(room::Status,{},"stale");RoomEvents(nullptr);assert(room::statusText=="searching");roomOpen=true;
 room::Roster roster;roster.team=3;for(int i=1;i<=18;i++)roster.ids.push_back(i);
 // JNI publishes the role before the queued reset; fast TCP callbacks remain in order.
 room::role=2;room::Post(room::BeginEvent,{2});room::Post(room::Status,{},"connecting");room::Post(room::Addresses,{},"10.0.0.1");room::Post(room::Peer,room::EncodeRoster(roster));RoomEvents(nullptr);
 assert(room::Guest()&&room::connected&&!room::lost&&room::peerRoster.ids.size()==18&&room::addressText=="10.0.0.1");
 room::Post(room::Start,{42});RoomEvents(nullptr);assert(starts==1&&room::inMatch);
 room::Post(room::Lost,{},"Wi-Fi disconnected");RoomEvents(nullptr);assert(room::lost&&!room::connected&&room::statusText=="Wi-Fi disconnected");
 room::role=2;room::Post(room::BeginEvent,{2});room::Post(room::Peer,{0,1,2});RoomEvents(nullptr);assert(room::lost&&!room::connected&&!room::statusText.empty());
 room::role=1;room::Post(room::BeginEvent,{1});room::Post(room::Peer,room::EncodeRoster(roster));room::Post(room::Action,{'p','a','u','s','e'});room::Post(room::Action,{'t','r','a','n','s','f','e','r'});RoomEvents(nullptr);assert(room::Host()&&room::connected&&actions==1);
 room::Post(room::Leave);RoomEvents(nullptr);assert(room::role==0&&!roomOpen&&!room::connected);
 std::puts("PASS actual native RoomEvents: idle search/address feedback, rapid Begin/Peer order, 18-player roster, guest start, visible loss/invalid roster, host action allowlist and clean leave.");
}
`;
const out=path.join(root,'project/verification/host');fs.mkdirSync(out,{recursive:true});const file=path.join(out,'room_events.cpp'),exe=path.join(out,'room_events.exe');fs.writeFileSync(file,fixture);
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-I'+path.join(root,'project/jni'),file,'-o',exe],{stdio:'inherit'});cp.execFileSync(exe,[],{stdio:'inherit'});
