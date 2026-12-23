// Copyright 2019 Google LLC & Bastiaan Konings
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//     http://www.apache.org/licenses/LICENSE-2.0
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.


#ifndef _HPP_TEAM_AICONTROLLER
#define _HPP_TEAM_AICONTROLLER

#include "../data/setpiececonfig.hpp"
#include "../gamedefines.hpp"
#include "base/properties.hpp"
#include "pressingsystem.hpp"

class Match;
class Team;

struct TacticalOpponentInfo {
  Player* player;
  float dangerFactor;
};

bool SortTacticalOpponentInfo(const TacticalOpponentInfo& a, const TacticalOpponentInfo& b);

class TeamAIController {
public:
  TeamAIController(Team* team);
  virtual ~TeamAIController();

  void Process();

  Vector3 GetAdaptedFormationPosition(Player* player, bool useDynamicFormationPosition = true);
  void CalculateDynamicRoles();
  float CalculateMarkingQuality(Player* player, Player* opp);
  void CalculateManMarking();
  void ApplyOffsideTrap(Vector3& position) const;
  float GetOffsideTrapX() const { return offsideTrapX; }
  void PrepareSetPiece(e_SetPiece setPiece, int takerTeamID = -1);
  SetPieceParams GetSetPieceParams(e_SetPiece setPiece);
  Player* GetPieceTaker() { return taker; }
  e_SetPiece GetSetPieceType() { return setPieceType; }
  void ApplyAttackingRun(Player* manualPlayer = 0);
  void ApplyTeamPressure();
  // 2027.60 pressing (pressingsystem.hpp). What the defending team sees, worked out twenty times a
  // second: the most dangerous line of the man with the ball, the team-mate who closes him down
  // while the user's man is far away, and the man the Switch button gives next.
  struct PressPicture {
    ufg::PressSquad own, theirs;
    ufg::PressDanger danger;
    int carrier = -1;        // id of the opponent with the ball, -1: they do not have it
    bool atFeet = false;     // the ball is at his feet, not on its way
    int container = -1;      // id of the team-mate who closes him down
    int next = -1;           // id of the next man for the Switch button
    unsigned long at = 0;    // ms of match time of the picture
  };
  const PressPicture& GetPressPicture() const { return picture; }
  // The user's team-mates leave the tackle to him; a footballer's career plays only one man, so
  // there the others defend on their own.
  bool LeavesTackleToUser() const;
  // The zone a pressing man has left open behind him.
  bool OpenedZone(Vector3& where) const {
    where = openedZone;
    return zoneOpen;
  }
  void ApplyZonePressure();
  void ApplyKeeperRush();
  void RequestPass(Player* target);
  void ForgetPlayer(Player* gone);  // 2027.57: he has left the pitch
  Player* ConsumePassRequest(Player* passer);
  void CalculateSituation();

  void UpdateTactics();

  unsigned long GetEndApplyAttackingRun_ms() { return endApplyAttackingRun_ms; }
  Player* GetAttackingRunPlayer() { return attackingRunPlayer; }
  // 2027.55: how long the team has been attacking without losing the ball.
  unsigned long GetAttackTime_ms() const { return attackTime_ms; }

  unsigned long GetEndApplyTeamPressure_ms() { return endApplyTeamPressure_ms; }
  Player* GetTeamPressurePlayer() { return teamPressurePlayer; }

  bool IsZonePressureActive() const { return zonePressureActive; }
  unsigned long GetZonePressureEndTime_ms() const { return zonePressureEndTime_ms; }

  Player* GetForwardSupportPlayer() { return forwardSupportPlayer; }

  unsigned long GetEndApplyKeeperRush_ms() { return endApplyKeeperRush_ms; }

  const std::vector<TacticalOpponentInfo>& GetTacticalOpponentInfo() {
    return tacticalOpponentInfo;
  }

  void Reset();

protected:
  Match* match;
  Team* team;
  Player* taker;
  e_SetPiece setPieceType;

  Properties baseTeamTactics;
  Properties teamTacticsModMultipliers;
  Properties liveTeamTactics;

  float offensivenessBias;

  bool teamHasPossession;
  bool teamHasUniquePossession;
  bool oppTeamHasPossession;
  bool oppTeamHasUniquePossession;
  bool teamHasBestPossession;
  float teamPossessionAmount;
  float fadingTeamPossessionAmount;
  int timeNeededToGetToBall;
  int oppTimeNeededToGetToBall;

  float depth;
  float width;

  float offsideTrapX;

  unsigned long endApplyAttackingRun_ms;
  Player* attackingRunPlayer;
  unsigned long attackTime_ms = 0;
  unsigned long endApplyTeamPressure_ms;
  Player* teamPressurePlayer;
  unsigned long endApplyKeeperRush_ms;

  Player* passRequestTarget;
  unsigned long passRequestExpires_ms;
  void ClearPassRequest();

  void UpdatePressing();
  void AttackOpenedZone();
  PressPicture picture;
  unsigned long nextSecondMan_ms = 0;
  bool zoneOpen = false;
  Vector3 openedZone;

  bool zonePressureActive;
  unsigned long zonePressureEndTime_ms;
  unsigned long nextZonePressureRefresh_ms;
  bool prevTeamHasPossession;

  Player* forwardSupportPlayer;  // sort of like the attacking run player, but more for a forward
                                 // offset for a player close to the action, to support the player
                                 // in possession

  std::vector<TacticalOpponentInfo> tacticalOpponentInfo;
};

#endif
