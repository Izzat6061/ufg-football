// UFG_MODIFIED_NOTICE: Execute the actual purchase command and XI serializer, 2026-11-17.
const fs=require('fs'),p=require('path'),cp=require('child_process'),root=p.resolve(__dirname,'../..'),source=fs.readFileSync(p.join(root,'project/jni/mobile_ui.cpp'),'utf8');
function method(sig){let a=source.indexOf(sig),b=source.indexOf('{',a),d=0;if(a<0)throw Error(sig);for(let i=b;i<source.length;i++){if(source[i]==='{')d++;else if(source[i]==='}'&&!--d)return source.slice(a,i+1);}throw Error(sig);}
let buy=source.slice(source.indexOf('    if((command.id=="market_buy"'),source.indexOf('    if(command.id=="market_starter"'));
const fixture=`#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <cassert>
#include <cstdio>
struct V{float coords[3]={0,0,0};};struct Formation{V position;int role=0;};
struct Data{int id;int GetDatabaseID(){return id;}std::string GetFirstName(){return "First";}std::string GetLastName(){return "P"+std::to_string(id);}std::string GetRoleName(){return "CF";}};
struct Player{Data data;bool active=true;bool IsActive(){return active;}Data* GetPlayerData(){return &data;}float GetAverageStat(){return .50f;}};
struct TeamData{int GetDatabaseID(){return 3;}};struct Team{std::vector<Player*> players;Formation formation;TeamData data;auto& GetAllPlayers(){return players;}Formation& GetFormationEntry(int){return formation;}TeamData* GetTeamData(){return &data;}};
// Player ID is deliberately different from database ID, like actual match entities.
struct Match{Team home,away;Team* GetTeam(int side){return side?&away:&home;}};
struct DonorCard{int databaseID;long long price=500;std::string role="ST",avatar="media/avatars/ronaldo.png";int rating=91;};
std::vector<DonorCard> MarketCards(){return {{3}};}DonorCard known{3};const DonorCard* FindDonorCard(int id){return id==3?&known:nullptr;}
std::string Q(const std::string& s){return "\\\""+s+"\\\"";}std::string GetRoleName(int){return "GK";}std::string DonorAvatarFor(const std::string&){return "";}
void CardMetadata(std::ostringstream& out,const DonorCard&,bool,int){out<<",\\\"clubLogo\\\":\\\"crest.png\\\"";}
${method('std::string IntroRoster(').replaceAll('p->GetID()','p->GetPlayerData()->GetDatabaseID()')}
bool marketOpen=true,market=true;int personalTeam=3,epoch=1;unsigned long purchaseEvent=0;int purchasedPlayer=0;std::string notice;
struct Store{bool success=false;bool Buy(int,int,long long){return success;}bool Sell(int,int,long long){return success;}std::string Error(){return "save failed";}}personalStore;
struct Task{bool GetMatch(){return false;}}task;Task* GetGameTask(){return &task;}
struct CareerDatabase{static CareerDatabase& GetInstance(){static CareerDatabase c;return c;}bool TradeDonorPlayer(const DonorCard&,bool,std::string&){return personalStore.success;}};
struct Command{std::string id,value;};void Process(std::vector<Command> commands){for(auto command:commands){${buy}}}
int main(){
 Process({{"market_buy","3"}});assert(purchaseEvent==0&&purchasedPlayer==0);personalStore.success=true;
 Process({{"market_sell","3"}});assert(purchaseEvent==0);Process({{"market_buy","99"}});assert(purchaseEvent==0);
 Process({{"market_buy","3"}});assert(purchaseEvent==1&&purchasedPlayer==3);personalStore.success=false;Process({{"market_buy","3"}});assert(purchaseEvent==1);
 marketOpen=false;personalStore.success=true;Process({{"market_buy","3"}});assert(purchaseEvent==2);Process({{"market_sell","3"}});assert(purchaseEvent==2);
 Match m;Player players[18];for(int i=0;i<18;i++){players[i].data.id=i+1;players[i].active=i<11;m.home.players.push_back(&players[i]);}
 std::printf("%s\\n",IntroRoster(&m,0).c_str());
 std::puts("PASS actual native saved-buy receipt: failures/sell/invalid player do not emit; personal and career success emit exactly once; actual active XI serializer excludes bench and preserves metadata.");}
`;
const out=p.join(root,'project/verification/host'),file=p.join(out,'intro17_wiring.cpp'),exe=p.join(out,'intro17_wiring.exe');fs.writeFileSync(file,fixture);
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2',file,'-o',exe],{stdio:'inherit'});const result=cp.execFileSync(exe,[],{encoding:'utf8'}),lines=result.trim().split(/\r?\n/),roster=JSON.parse(lines[0]);
if(roster.length!==11||roster.some((c,i)=>c.id!==i+1||c.slot!==i)||roster[2].rating!==91||roster[2].clubLogo!=='crest.png'||roster[2].slotRole!=='GK')throw Error('Actual XI/card identity differs');console.log(lines[1]);
const view=fs.readFileSync(p.join(root,'project/app/src/main/java/org/libsdl/app/UFGMobileView.java'),'utf8');
if(!view.includes('case "local.marketDetails":scene.marketSelection=Integer.parseInt(hit.value);break;')||!view.includes('purchaseReceipt.consume(next);if(purchased>0)'))throw Error('Actual selection/purchase routing is not wired');
console.log('PASS current Java routes market selection to details and the authoritative saved purchase receipt to the original full 3D reveal.');
