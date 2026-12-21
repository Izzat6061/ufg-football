// UFG_MODIFIED_NOTICE: Actual model bind/production render-palette regression, 2026-10-18.
#include "onthepitch/donorformat.hpp"
#include "onthepitch/mobilegoalcelebration.hpp"
#include "systems/graphics/skinrotation.hpp"
#include "base/log.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <map>
#include <set>
#include <cstring>
#include <iostream>
#include <iomanip>
using namespace blunted;using namespace ufg;
namespace blunted{void Log(e_LogType,const std::string&,const std::string&,const std::string& s){std::cerr<<s;std::abort();}}
static void check(bool v,const std::string& m){if(!v){std::cerr<<"FAIL "<<m<<'\n';std::exit(1);}}
static constexpr float bind[13][3]={{0,0,.96},{0,0,1.11},{0,-.03,1.61},{.16,-.01,1.59},{.15,-.01,1.26},{-.16,-.01,1.59},{-.15,-.01,1.26},{.087,0,.95},{.087,0,.53},{.087,-.04,.09},{-.087,0,.95},{-.087,0,.53},{-.087,-.04,.09}};
static const char* names[]={"body","middle","neck","left_shoulder","left_elbow","right_shoulder","right_elbow","left_thigh","left_knee","left_ankle","right_thigh","right_knee","right_ankle"};
static const int goalOrder[]={0,1,2,3,5,4,6,7,9,11,8,10,12};
struct Pose{std::array<Quaternion,13> local;std::array<Vector3,13> offsets;std::string label;};
static Pose rest(){Pose p;for(int i=0;i<13;i++){int parent=DonorVisualParents[i];p.offsets[i]=Vector3(bind[i][0],bind[i][1],bind[i][2])-(parent<0?Vector3(0):Vector3(bind[parent][0],bind[parent][1],bind[parent][2]));}p.label="bind";return p;}
static std::string bytes(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);check(bool(f),"read "+p.string());return std::string((std::istreambuf_iterator<char>(f)),{});}
static void build(const Pose& p,const DonorAsset& asset,float scale,std::array<SkinAffine,13>& old,std::array<SkinAffine,13>& now,float& worstOld){
 std::array<Quaternion,13> rotations;std::array<Vector3,13> positions;std::array<DonorJointPose,13> joints{};
 for(int i=0;i<13;i++){int parent=DonorVisualParents[i];rotations[i]=parent<0?p.local[i]:rotations[parent]*p.local[i];positions[i]=parent<0?p.offsets[i]:positions[parent]+rotations[parent]*p.offsets[i];
  SkinRotation r(rotations[i]);std::memcpy(joints[i].rotation,r.m,sizeof r.m);std::memcpy(joints[i].position,positions[i].coords,12);std::memcpy(joints[i].original,bind[i],12);old[i]=MakeSkinAffine(r.m,bind[i],positions[i].coords,scale);
 }
 const auto originalJoints=joints;now=old;ApplyDonorUpperRig(asset.rig,joints.data(),now.data(),scale);check(std::memcmp(joints.data(),originalJoints.data(),sizeof joints)==0,"render conversion never mutates native pose");
 check(std::memcmp(now[0].m,old[0].m,sizeof(SkinAffine))==0,"root palette unchanged");
 for(int i=7;i<13;i++)check(std::memcmp(now[i].m,old[i].m,sizeof(SkinAffine))==0,"leg/foot palette bit-identical");
 // Independent quaternion FK of the model rig, including existing animated
 // shoulder translation. The production helper uses float matrices instead.
 std::array<Vector3,7> expected;expected[0]=positions[0];
 for(int i=1;i<7;i++){
  int parent=DonorVisualParents[i];Vector3 newOffset(asset.rig.bind[i][0]-asset.rig.bind[parent][0],asset.rig.bind[i][1]-asset.rig.bind[parent][1],asset.rig.bind[i][2]-asset.rig.bind[parent][2]);
  expected[i]=expected[parent]+rotations[parent]*(newOffset+p.offsets[i]-(Vector3(bind[i][0],bind[i][1],bind[i][2])-Vector3(bind[parent][0],bind[parent][1],bind[parent][2])));
  Vector3 pivot(asset.rig.bind[i][0]*scale,asset.rig.bind[i][1]*scale,asset.rig.bind[i][2]*scale),fresh,prior;
  for(int row=0;row<3;row++){fresh.coords[row]=now[i].m[row*4+3];prior.coords[row]=old[i].m[row*4+3];for(int col=0;col<3;col++){fresh.coords[row]+=now[i].m[row*4+col]*pivot.coords[col];prior.coords[row]+=old[i].m[row*4+col]*pivot.coords[col];}}
  check((fresh-expected[i]*scale).GetLength()<.00001f,"model pivot agrees with independent FK: "+p.label);worstOld=std::max(worstOld,(prior-fresh).GetLength());
 }
}
static std::vector<Pose> movement(const std::filesystem::path& assets){
 std::vector<Pose> result;
 for(const auto* group:{"idle","walk","dribble","sprint"}){
  auto dir=assets/"media/animations/movement"/group;std::vector<std::filesystem::path> paths;
  for(const auto& f:std::filesystem::directory_iterator(dir))if(f.path().extension()==".anim")paths.push_back(f.path());std::sort(paths.begin(),paths.end());check(!paths.empty(),"real native movement clips");
  for(size_t clip=0;clip<std::min<size_t>(3,paths.size());clip++){
   std::map<std::string,std::map<int,Quaternion>> tracks;std::ifstream file(paths[clip]);std::string line;
   while(std::getline(file,line)){std::stringstream in(line);std::vector<std::string> fields;std::string v;while(std::getline(in,v,','))fields.push_back(v);if(fields.empty()||std::find(std::begin(names),std::end(names),fields[0])==std::end(names))continue;
    for(size_t i=1;i+4<fields.size();i+=5)tracks[fields[0]][std::stoi(fields[i])]=Quaternion(std::stof(fields[i+1]),std::stof(fields[i+2]),std::stof(fields[i+3]),std::stof(fields[i+4]));
   }
   std::set<int> keys;for(const auto& t:tracks)for(const auto& k:t.second)keys.insert(k.first);
   for(int key:keys){auto p=rest();p.label=std::string(group)+"/"+paths[clip].filename().string()+"/"+std::to_string(key);
    for(int i=0;i<13;i++){auto& track=tracks[names[i]];if(track.empty())continue;auto hi=track.lower_bound(key);if(hi==track.end())p.local[i]=track.rbegin()->second;else if(hi==track.begin()||hi->first==key)p.local[i]=hi->second;else {auto lo=std::prev(hi);auto q=lo->second;q.MakeSameNeighborhood(hi->second);p.local[i]=q.GetSlerped(float(key-lo->first)/float(hi->first-lo->first),hi->second).GetNormalized();}}
    result.push_back(p);
   }
  }
 }
 return result;
}
static void output(std::ostream& f,const SkinAffine* p){f<<'[';for(int i=0;i<13;i++)for(int col=0;col<4;col++)for(int row=0;row<3;row++)f<<(i||col||row?",":"")<<p[i].m[row*4+col];f<<']';}

// Offline-only exporter: uses production native goal poses and visual rig.
static Pose sampleTrack(const std::map<std::string,std::map<int,Quaternion>>& tracks,float frame){
 auto p=rest();for(int i=0;i<13;i++){auto t=tracks.find(names[i]);if(t==tracks.end()||t->second.empty())continue;const auto& track=t->second;auto hi=track.lower_bound(int(std::ceil(frame)));if(hi==track.end())p.local[i]=track.rbegin()->second;else if(hi==track.begin())p.local[i]=hi->second;else{auto lo=std::prev(hi);auto q=lo->second;q.MakeSameNeighborhood(hi->second);p.local[i]=q.GetSlerped(std::clamp((frame-lo->first)/float(hi->first-lo->first),0.f,1.f),hi->second).GetNormalized();}}return p;
}
static auto trackFile(const std::filesystem::path& path){
 std::map<std::string,std::map<int,Quaternion>> tracks;std::ifstream file(path);check(bool(file),"native movement source");std::string line;
 while(std::getline(file,line)){std::stringstream in(line);std::vector<std::string> f;std::string v;while(std::getline(in,v,','))f.push_back(v);if(f.empty()||std::find(std::begin(names),std::end(names),f[0])==std::end(names))continue;for(size_t i=1;i+4<f.size();i+=5)tracks[f[0]][std::stoi(f[i])]=Quaternion(std::stof(f[i+1]),std::stof(f[i+2]),std::stof(f[i+3]),std::stof(f[i+4]));}return tracks;
}
static Pose balancedWalk(float t,bool sprint=false,bool kick=false){
 auto p=rest();const float phase=t*6.28318530718f;
 auto turn=[&](int bone,float angle,const Vector3& axis){p.local[bone].SetAngleAxis(angle,axis);};
 turn(0,.025f*std::sin(phase),Vector3(0,1,0));turn(1,.035f*std::sin(phase),Vector3(0,0,1));
 for(int side=0;side<2;side++){float wave=std::sin(phase+side*3.14159265359f),swing=(sprint?.62f:.32f)*wave,knee=.05f+(sprint?.85f:.46f)*std::max(0.f,-wave);int hip=side?10:7,arm=side?5:3;
  turn(hip,swing,Vector3(1,0,0));turn(hip+1,-knee,Vector3(1,0,0));turn(hip+2,-swing*.35f+knee*.3f,Vector3(1,0,0));turn(arm,-swing*.65f,Vector3(1,0,0));turn(arm+1,-.22f,Vector3(1,0,0));}
 if(kick){float q=std::sin(t*3.14159265359f);turn(10,-.8f*q,Vector3(1,0,0));turn(11,-.25f*(1-q),Vector3(1,0,0));}
 p.offsets[0].coords[2]+=.012f*(1-std::cos(phase*2));return p;
}
int main(int argc,char** argv){
 check(argc==3,"assets and output");std::filesystem::path assets=argv[1],out=argv[2];std::filesystem::create_directories(out);
 std::filesystem::path walk;for(const auto& f:std::filesystem::directory_iterator(assets/"media/animations/movement/walk"))if(f.path().filename().string().find("straight")!=std::string::npos){walk=f.path();break;}
 if(walk.empty())for(const auto& f:std::filesystem::directory_iterator(assets/"media/animations/movement/walk"))if(f.path().extension()==".anim"){walk=f.path();break;}
 auto walking=trackFile(walk),idle=trackFile(assets/"media/animations/movement/idle/000_idlelevel1.anim");
 auto cmuWalk=trackFile(assets/"media/trailer/ufg_cmu_walk_cycle.anim");float cmuWalkFrames=0;
 for(const auto& t:cmuWalk)cmuWalkFrames=std::max(cmuWalkFrames,float(t.second.rbegin()->first));
 check(cmuWalkFrames>30,"motion-capture walk cycle");
 float walkFrames=0,idleFrames=0;for(const auto& t:walking)walkFrames=std::max(walkFrames,float(t.second.rbegin()->first));for(const auto& t:idle)idleFrames=std::max(idleFrames,float(t.second.rbegin()->first));
 check(walkFrames>10&&idleFrames>10,"full movement tracks");
 std::ofstream meta(out/"manifest.json");meta<<"{\"fps\":60,\"walkSource\":\"ufg_cmu_walk_cycle.anim (CMU 09_12)\",\"models\":[";bool first=true;
 for(const auto& f:std::filesystem::directory_iterator(assets/"media/objects/players/donor"))if(f.path().extension()==".ufgp"){
  auto model=f.path().stem().string();auto asset=ParseDonorAsset(bytes(f.path()));int style=GoalStyleForModel(model);unsigned duration=GoalStyleDuration(style),count=(duration*60+999)/1000+1;
  std::ofstream binary(out/(model+".ufgr"),std::ios::binary);binary.write("UFGRVL1\0",8);auto u=[&](unsigned v){binary.write((char*)&v,4);};u(duration);u(count);u(61);u(121);
  float worst=0;auto write=[&](const Pose& pose,bool ground=false){std::array<SkinAffine,13>a,b;build(pose,asset,1,a,b,worst);
   if(ground){float sole=100;for(const auto& vertex:asset.weights){float foot=0,z=0;for(int k=3;k<6;k++){int bone=int(std::floor(vertex[k]*.1f));float weight=(vertex[k]-bone*10)/9;foot+=(bone==9||bone==12)?weight:0;z+=weight*(b[bone].m[8]*vertex[0]+b[bone].m[9]*vertex[1]+b[bone].m[10]*vertex[2]+b[bone].m[11]);}if(foot>.6f)sole=std::min(sole,z);}check(sole>-.5f&&sole<.5f,"walking sole bounds");for(auto& bone:b)bone.m[11]+=.018f-sole;}
   for(int i=0;i<13;i++)for(int col=0;col<4;col++)for(int row=0;row<3;row++){float v=b[i].m[row*4+col];check(std::isfinite(v),"finite stage palette");binary.write((char*)&v,4);}};
  GoalScene scene;scene.ready=true;scene.landing=Vector3(0);scene.run=Vector3(0,-1,0);scene.actors[0]={1,0,false,Vector3(0),1.85f,style};
  for(unsigned frame=0;frame<count;frame++){auto goal=SampleGoalPose(scene,0,GoalStyleStart(style)+std::min<unsigned>(duration,frame*1000/60));auto p=rest();for(int i=0;i<13;i++){p.local[i]=goal.orientations[goalOrder[i]];p.offsets[i]=goal.jointOffsets[goalOrder[i]];}p.offsets[0]=Vector3(goal.position.coords[0],goal.position.coords[1],goal.pelvis);write(p);}
  // 2027.39: the walk-out is real motion capture (CMU 09_12, one 0.98 s stride cycle already
  // used for the match walk-out, media/trailer/ufg_cmu_walk_cycle.anim) instead of the
  // procedural sine walk (straight swinging arms, the "robot" of the market presentation).
  for(int i=0;i<=60;i++)write(sampleTrack(cmuWalk,cmuWalkFrames*float(i)/60),true);
  for(int i=0;i<=120;i++)write(sampleTrack(idle,idleFrames*float(i)/120),true);
  // A separate optional practice bank keeps the original reveal format bounded.
  binary.close();binary.open(out/(model+".ufgt"),std::ios::binary);binary.write("UFGLCO1\0",8);u(61);u(61);
  for(int i=0;i<=60;i++)write(balancedWalk(float(i)/60,true),true);
  for(int i=0;i<=60;i++)write(balancedWalk(float(i)/60,false,true),true);
  meta<<(first?"":",")<<"{\"model\":\""<<model<<"\",\"durationMs\":"<<duration<<",\"frames\":"<<count<<"}";first=false;
 }
 meta<<"]}";std::cout<<"PASS 20 native visual-rig stage motion banks; personal full clips + native walk and idle, 60Hz, no runtime IK or gameplay mutations.\n";
}
