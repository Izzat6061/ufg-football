// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <array>
#include <map>
namespace ufg {
// Event bookkeeping only. Never changes a ball, player or referee decision.
struct MatchCounters {
  std::array<int,2> shots{},onTarget{},attempts{},completed{},fouls{};
  // 2027.33 full-time table: offsides (caught), corners/free kicks (awarded), crosses,
  // interceptions (a pass cut out), tackles (the ball won off a carrier), saves, cards.
  std::array<int,2> offsides{},corners{},freeKicks{},crosses{},interceptions{},tackles{},saves{},
      yellows{},reds{};
  int lastTeam=-1,lastPlayer=-1,passTeam=-1,passer=-1,shotTeam=-1;
  bool lastIntentional=false;
  // The side whose shot can still be saved: kept until the other side touches the ball (the
  // shot projection above is resolved on the next tick, before the keeper reaches the ball).
  int savable=-1,shotBy=-1;  // shotBy: the last shooting side, until the other side touches
  bool provisionalOnTarget=false;
  // Per-player (match player ID) counts for career ratings; never read by gameplay.
  std::map<int,int> touchesBy,passesBy,completedBy,shotsBy;
  std::array<int,2> assistFrom{{-1,-1}},assistTo{{-1,-1}};
  static int Count(const std::map<int,int>& m,int player){auto i=m.find(player);return i==m.end()?0:i->second;}
  std::array<unsigned long,2> foulStamp{};std::array<int,2> foulPlayer{{-1,-1}};
  static bool Valid(int t){return t==0||t==1;}
  void Touch(int team,int player,bool intentional){
    if(!Valid(team))return;
    if(intentional)++touchesBy[player];
    // A tackle: the ball won off an opponent's intentional touch (not a shot being stopped).
    if(passTeam<0&&intentional&&lastTeam>=0&&team!=lastTeam&&lastIntentional&&shotBy<0)
      ++tackles[team];
    if(savable>=0&&team!=savable)savable=-1;
    if(shotBy>=0&&team!=shotBy)shotBy=-1;
    if(passTeam>=0){
      if(team!=passTeam){++interceptions[team];CancelPass();}
      else if(intentional&&player!=passer){
        ++completed[team];
        if(passer>=0){++completedBy[passer];assistFrom[team]=passer;assistTo[team]=player;}
        CancelPass();
      }
    }
    lastTeam=team;lastPlayer=player;lastIntentional=intentional;
  }
  void Pass(int team){if(!Valid(team))return;++attempts[team];passTeam=team;passer=lastTeam==team?lastPlayer:-1;if(passer>=0)++passesBy[passer];}
  void CancelPass(){passTeam=passer=-1;}
  void Shot(int team){if(!Valid(team))return;CancelPass();++shots[team];shotTeam=team;savable=shotBy=team;provisionalOnTarget=false;if(lastTeam==team&&lastPlayer>=0)++shotsBy[lastPlayer];}
  void LegacyShotProjection(int team){if(team==shotTeam&&!provisionalOnTarget){++onTarget[team];provisionalOnTarget=true;}}
  void FinalizeShotProjection(bool hitsGoal){
    if(shotTeam<0)return;
    if(provisionalOnTarget)--onTarget[shotTeam];
    if(hitsGoal)++onTarget[shotTeam];
    shotTeam=-1;provisionalOnTarget=false;
  }
  // A save: the keeper of `team` touches the ball while the other side's shot is pending.
  void Save(int team){if(Valid(team)&&Valid(savable)&&savable!=team){++saves[team];savable=-1;}}
  void Bump(std::array<int,2>& counter,int team){if(Valid(team))++counter[team];}
  void RefereeFoul(int team,int player,unsigned long stamp){
    if(!Valid(team)||(foulPlayer[team]==player&&foulStamp[team]==stamp))return;
    ++fouls[team];foulPlayer[team]=player;foulStamp[team]=stamp;
  }
};
}
