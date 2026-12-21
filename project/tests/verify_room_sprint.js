// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Reuse the production dribble fixture, adding the exact pre-room function for comparisons.
const fs=require('fs'),path=require('path'),cp=require('child_process');
const runner=fs.readFileSync(path.join(__dirname,'verify_dribble_press_behavior.js'),'utf8');
let next=runner.replace("const fixture=fs.readFileSync",`parts.push(method(fs.readFileSync(path.join(root,'history/pre_room_20_7/upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoid_utils.cpp'),'utf8'),'Vector3 GetBallControlVector(').replace('GetBallControlVector(','PreviousBallControlVector('));
const fixture=fs.readFileSync`);
const extra=String.raw`
 // Sprint cases use the actual outgoing sprint speed, not the walking fixture's fixed 3.5m/s.
 int guarded=0,sprintCases=0;float beforeSum=0,afterSum=0;
 for(bool owned:{false,true})for(bool ai:{false,true})for(float pace:{3.5f,5.f,6.5f,7.8f})for(float gap:{.25f,.5f,.85f,1.2f})for(int frame:{3,35,55}){
  player.external=ai?nullptr:&human;player.possession=owned;player.opponentDistance=4;human.direction=Vector3(0,-1,0);human.speed=pace;clip.outgoing=pace;animation.frameNum=frame;animation.originatingCommand.desiredVelocityFloat=pace;match.ball.position=Vector3(0,-gap,.11f);
  Vector3 outgoing(0,-pace,0);float ax=0,ay=0,bx=0,by=0;
  auto a=PreviousBallControlVector(&match.ball,&player,Vector3(0),0,0,outgoing,&animation,frame,spatial,Vector3(0),ax,ay,0);
  auto b=GetBallControlVector(&match.ball,&player,Vector3(0),0,0,outgoing,&animation,frame,spatial,Vector3(0),bx,by,0);
  assert(finite(a)&&finite(b));
  if(ai||!owned||pace<=walkSprintSwitch){assert(near(a,b)&&std::fabs(ax-bx)<.00001f&&std::fabs(ay-by)<.00001f);guarded++;}
  else{beforeSum+=a.GetLength();afterSum+=b.GetLength();sprintCases++;}
 }
 assert(sprintCases>0&&afterSum<beforeSum*.96f);
 std::printf("PASS sprint contact sample: %d protected AI/reception/walking cases; %d own sprint cases, mean velocity before %.5f, after %.5f m/s (fixture only).\n",guarded,sprintCases,beforeSum/sprintCases,afterSum/sprintCases);
 player.external=&human;player.possession=true;human.speed=3.5f;clip.outgoing=3.5f;animation.frameNum=3;animation.originatingCommand.desiredVelocityFloat=3.5f;
`;
next=next.replace("const cases=fs.readFileSync(path.join(__dirname,'UFGDribblePressCases.cpp'),'utf8');","const cases=fs.readFileSync(path.join(__dirname,'UFGDribblePressCases.cpp'),'utf8').replace(' player.possession=false;match.carrier=&carrier;human.defence=1;',"+JSON.stringify(extra)+"+' player.possession=false;match.carrier=&carrier;human.defence=1;');");
next=next.replace("'dribble_press.cpp'","'room_sprint.cpp'").replace("'dribble_press.exe'","'room_sprint.exe'");
const vm=require('vm');vm.runInNewContext(next,{require,process,__dirname,console,Buffer},{filename:__filename});
