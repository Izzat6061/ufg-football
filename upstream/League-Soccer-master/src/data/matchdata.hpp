// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_MATCHDATA
#define _HPP_MATCHDATA

#include <array>
#include <memory>

#include "../gamedefines.hpp"
#include "defines.hpp"
#include "teamdata.hpp"
#include "matchcounters.hpp"

class MatchData {
public:
  MatchData(int team1DatabaseID, int team2DatabaseID);
  virtual ~MatchData() = default;

  TeamData* GetTeamData(int id) { return teamData[id].get(); }
  int GetGoalCount(int id) { return goalCount[id]; }
  void SetGoalCount(int id, int amount) { goalCount[id] = amount; }
  void AddPossessionTime_10ms(int teamID);
  unsigned long GetPossessionTime_ms(int teamID) { return possessionTime_ms[teamID]; }
  float GetPossessionFactor_60seconds() {
    return possession60seconds / 60.0f * 0.5f + 0.5f;
  }  // REMEMBER THESE ARE IRL INGAME SECONDS (because, I guess the tactics should be based on irl
     // possession time instead of gametime? not sure yet, think about this)
  void AddShot(int teamID) { counters.Shot(teamID); }
  int GetShots(int teamID) { return counters.shots[teamID]; }
  void AddShotOnTarget(int teamID) { counters.LegacyShotProjection(teamID); }
  int GetShotsOnTarget(int teamID) { return counters.onTarget[teamID]; }
  int PendingShotTeam() const { return counters.shotTeam; }
  void FinalizeShotProjection(bool onTarget) { counters.FinalizeShotProjection(onTarget); }
  void ObserveBallTouch(int team,int player,bool intentional) { counters.Touch(team,player,intentional); }
  int LastStatisticsTouchTeam() const { return counters.lastTeam; }
  const ufg::MatchCounters& GetCounters() const { return counters; }
  void CancelPendingPass() { counters.CancelPass(); }

  // pass tracking
  void AddPassAttempt(int teamID) {
    counters.Pass(teamID);
  }
  void RecordBallTouch(int receivingTeamID) {
    // Identity-bearing native touches are observed in Team::SetLastTouchPlayer.
    // A team-only legacy hint must not count the passer's own rebound as a pass.
  }
  int GetPassAttempts(int teamID) const { return counters.attempts[teamID]; }
  int GetPassesCompleted(int teamID) const { return counters.completed[teamID]; }

  // foul tracking
  void RecordRefereeFoul(int team,int player,unsigned long stamp) { counters.RefereeFoul(team,player,stamp); }
  int GetFouls(int teamID) const { return counters.fouls[teamID]; }
  // 2027.33: the rest of the full-time table (bookkeeping only).
  void RecordOffside(int team) { counters.Bump(counters.offsides, team); }
  void RecordCorner(int team) { counters.Bump(counters.corners, team); }
  void RecordFreeKick(int team) { counters.Bump(counters.freeKicks, team); }
  void RecordCross(int team) { counters.Bump(counters.crosses, team); }
  void RecordSave(int team) { counters.Save(team); }
  void RecordCard(int team, bool red) { counters.Bump(red ? counters.reds : counters.yellows, team); }

  // whether this match's result has already been written to match history
  bool IsHistorySaved() const { return historySaved; }
  void SetHistorySaved(bool value) { historySaved = value; }

protected:
  std::array<std::unique_ptr<TeamData>, 2> teamData;

  int goalCount[2];

  unsigned long possessionTime_ms[2];
  float possession60seconds;  // -600 to 600 for possession of team 1 / 2 respectively
  ufg::MatchCounters counters;

  bool historySaved;
};

#endif
