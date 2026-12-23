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


#include <array>
#include "mobiletraining.hpp"
#include "player/humanoid/humanoid_utils.hpp"
#include "teamAIcontroller.hpp"

#include <cmath>

#include "../main.hpp"
#include "../misc/hungarian.h"
#include "AIsupport/AIfunctions.hpp"
#include "aitactics.hpp"
#include "match.hpp"
#include "playercontrolsettings.hpp"
#include "team.hpp"

bool ReverseSortTacticalOpponentInfo(const TacticalOpponentInfo& a, const TacticalOpponentInfo& b) {
  return a.dangerFactor > b.dangerFactor;
}

TeamAIController::TeamAIController(Team* team) : team(team) {
  match = team->GetMatch();
  taker = 0;

  depth = 0.45f;
  width = 0.95f;

  setPieceType = e_SetPiece_None;

  offsideTrapX = 0;

  endApplyAttackingRun_ms = 0;
  attackingRunPlayer = 0;
  endApplyTeamPressure_ms = 0;
  teamPressurePlayer = 0;
  endApplyKeeperRush_ms = 0;
  passRequestTarget = 0;
  passRequestExpires_ms = 0;
  forwardSupportPlayer = 0;

  zonePressureActive = false;
  zonePressureEndTime_ms = 0;
  nextZonePressureRefresh_ms = 0;
  prevTeamHasPossession = false;

  // PES 5/6 base tactics: disciplined mid-block, tight central midfield,
  // attackers pushed high with deep defensive anchor.
  baseTeamTactics.Set("position_offense_depth_factor", 0.92f);
  baseTeamTactics.Set("position_defense_depth_factor", 0.80f);  // deeper block vs 0.75
  baseTeamTactics.Set("position_offense_width_factor", 0.90f);
  baseTeamTactics.Set("position_defense_width_factor", 0.74f);  // narrower, compact shape
  baseTeamTactics.Set("position_offense_ownhalf_factor", 0.52f);
  baseTeamTactics.Set("position_defense_ownhalf_factor", 0.58f);  // defenders stay back
  baseTeamTactics.Set("position_offense_midfieldfocus", 0.65f);   // higher midfield press
  baseTeamTactics.Set("position_defense_midfieldfocus", 0.55f);   // more midfield cover
  baseTeamTactics.Set("position_offense_midfieldfocus_strength", 0.40f);
  baseTeamTactics.Set("position_defense_midfieldfocus_strength", 0.42f);
  baseTeamTactics.Set("position_offense_sidefocus_strength", 0.10f);
  baseTeamTactics.Set("position_defense_sidefocus_strength", 0.45f);
  baseTeamTactics.Set("position_offense_microfocus_strength", 0.72f);
  baseTeamTactics.Set("position_defense_microfocus_strength", 0.82f);

  // how much [-1 * this value .. +1 * this value] offset we can add to the above tactics.
  teamTacticsModMultipliers.Set("position_offense_depth_factor", 0.10f);
  teamTacticsModMultipliers.Set("position_defense_depth_factor", 0.10f);
  teamTacticsModMultipliers.Set("position_offense_width_factor", 0.10f);
  teamTacticsModMultipliers.Set("position_defense_width_factor", 0.10f);
  teamTacticsModMultipliers.Set("position_offense_midfieldfocus", 0.28f);
  teamTacticsModMultipliers.Set("position_defense_midfieldfocus", 0.28f);
  teamTacticsModMultipliers.Set("position_offense_sidefocus_strength", 0.10f);
  teamTacticsModMultipliers.Set("position_defense_sidefocus_strength", 0.10f);
  teamTacticsModMultipliers.Set("position_offense_microfocus_strength", 0.15f);
  teamTacticsModMultipliers.Set("position_defense_microfocus_strength", 0.15f);

  offensivenessBias = 0.5f;

  UpdateTactics();
}

TeamAIController::~TeamAIController() {
  if (Verbose())
    printf("exiting teamcontroller.. ");
  if (Verbose())
    printf("done\n");
}

Player* SelectAttackingRunPlayer(Team* team) {
  Player* possessionPlayer = team->GetDesignatedTeamPossessionPlayer();
  if (!possessionPlayer)
    return nullptr;

  Vector3 offenseFocusPos = possessionPlayer->GetPosition();
  offenseFocusPos.coords[0] = AITactics::GetAttackingProbeX(
      offenseFocusPos.coords[0], team->GetSide(), 26.0f);
  Player* runner = nullptr;
  float closestDistance = 10000.0f;
  for (const auto& candidate : team->GetAllPlayers()) {
    if (!AITactics::IsAutomaticRunnerEligible(
            candidate->IsActive(), team->IsHumanControlled(candidate->GetID()),
            candidate->GetDynamicFormationEntry().role == e_PlayerRole_GK,
            candidate.get() == possessionPlayer))
      continue;
    const float distance = (candidate->GetPosition() - offenseFocusPos).GetLength();
    if (distance < closestDistance) {
      closestDistance = distance;
      runner = candidate.get();
    }
  }
  return runner;
}
void TeamAIController::Process() {
  if (match->GetActualTime_ms() % 1000 == 0)
    UpdateTactics();

  CalculateSituation();
  if (!teamHasPossession)
    ClearPassRequest();
  // 2027.55: how long this attack has lasted; a loose ball does not end it, the opponent's does.
  if (!match->IsInPlay() || match->IsInSetPiece() || oppTeamHasUniquePossession)
    attackTime_ms = 0;
  else
    attackTime_ms += 10;

  float startDistance =
      30.0f + 20.0f * offensivenessBias;  // distance from goal where we start holding the opponents
                                          // (but are likely to fallback somewhat)
  float forceDistance = 6.0f;  // minimum distance from goal - try to 'hold' the opp there

  float deepestDanger = (pitchHalfW - startDistance) * team->GetSide();

  // ball as max
  float adaptedBallX = match->GetBall()->Predict(0).coords[0];
  // when far away from our goal (startDistance), drop back more easily. closer to forceDistance,
  // don't buckle.
  adaptedBallX *= team->GetSide();  // > 0 == on our half (easier to work with)
  float offsetX =
      20.0f +
      10.0f * (1.0f - offensivenessBias);  // when ball is this distance away from startDistance, we
                                           // start falling back more towards forceDistance.
  float startToForcedBias = NormalizedClamp(
      adaptedBallX, pitchHalfW - startDistance - offsetX,
      pitchHalfW -
          forceDistance);  // where, between startDistance and forceDistance, is the ball? 0 .. 1
  adaptedBallX +=
      offsetX * (1.0f - startToForcedBias);  // the fall back intensity gradually diminishes when
                                             // getting closer to forceDistance
  adaptedBallX *= team->GetSide();           // back to absolute space
  if (adaptedBallX * team->GetSide() > deepestDanger * team->GetSide())
    deepestDanger = adaptedBallX;

  // ballfuture as max
  if (match->GetBall()->Predict(700).coords[0] * team->GetSide() > deepestDanger * team->GetSide())
    deepestDanger = match->GetBall()->Predict(700).coords[0];

  // opp as max
  Player* opp = match->GetTeam(abs(team->GetID() - 1))->GetDesignatedTeamPossessionPlayer();
  float cautionDistance = 4.0f * team->GetSide();
  if ((opp->GetPosition().coords[0] + opp->GetMovement().coords[0] * 0.15f + cautionDistance) *
          team->GetSide() >
      deepestDanger * team->GetSide())
    deepestDanger =
        opp->GetPosition().coords[0] + opp->GetMovement().coords[0] * 0.1f + cautionDistance;

  // slacking teammate as max
  float lineX = AI_GetOffsideLine(match, match->GetMentalImage(0), abs(team->GetID()));
  float allowSlackDistance =
      4.0f;  // despite teammates slacking behind line this much, just hold the line
  if (lineX * team->GetSide() - allowSlackDistance > deepestDanger * team->GetSide()) {
    // printf("previous: %f\n", deepestDanger);
    deepestDanger = lineX - allowSlackDistance * team->GetSide();
    // printf("now:      %f\n", deepestDanger);
  }

  /*
  if (team->GetID() == 0) SetRedDebugPilon(Vector3(deepestDanger, 0, 0));
  if (team->GetID() == 1) SetYellowDebugPilon(Vector3(deepestDanger, 0, 0));
  */

  offsideTrapX = deepestDanger;
  // disable
  // offsideTrapX = pitchHalfW * team->GetSide();

  // calculate who's dangerous

  std::vector<Player*> players;
  match->GetActiveTeamPlayers(abs(team->GetID() - 1), players);

  Vector3 mostDangerousPos = Vector3((pitchHalfW - 2.0) * team->GetSide(), 0, 0);
  mostDangerousPos = mostDangerousPos * 0.8f + match->GetBall()->Predict(100).Get2D() * 0.2f;

  tacticalOpponentInfo.clear();

  for (auto* player : players) {
    TacticalOpponentInfo info;
    info.player = player;

    info.dangerFactor =
        1.0 -
        NormalizedClamp((player->GetPosition() - mostDangerousPos).GetLength(), 0, pitchHalfW * 2);

    // player on ball is most dangerous
    info.dangerFactor *= 0.95f;
    if (player == match->GetTeam(abs(team->GetID() - 1))->GetDesignatedTeamPossessionPlayer())
      info.dangerFactor += 0.05f;

    tacticalOpponentInfo.push_back(info);
  }

  // sort list
  std::sort(tacticalOpponentInfo.begin(), tacticalOpponentInfo.end(),
            ReverseSortTacticalOpponentInfo);

  // team pressure

  /* DISABLED, interferes with other defense AI code for now
    if (team->GetHumanGamerCount() == 0) {
      if (match->GetBestPossessionTeamID() != team->GetID()) {

        bool opponentFreeRun = false;
        Player *opp = match->GetTeam(abs(team->GetID() - 1))->GetDesignatedTeamPossessionPlayer();
        Vector3 dangerPos = Vector3(pitchHalfW * team->GetSide(), opp->GetPosition().coords[1] *
    0.5, 0); float oppDangerDistance = (opp->GetPosition() - dangerPos).GetLength(); Vector3
    adaptedGoalPos = Vector3(pitchHalfW * team->GetSide(), 0, 0) * 0.5 + opp->GetPosition() * 0.5;
        float oppGoalDistance = (opp->GetPosition() - adaptedGoalPos).GetLength();
        Player *p = AI_GetClosestPlayer(team, adaptedGoalPos, false);
        float usGoalDistance = (p->GetPosition() - adaptedGoalPos).GetLength();
        if (usGoalDistance > oppGoalDistance - 3.2) opponentFreeRun = true;

        bool closeEnemy = false;
        if (oppDangerDistance < 20) closeEnemy = true;

        if (opponentFreeRun || closeEnemy) {
          ApplyTeamPressure();
        }
      }
    }
  */

  // PES-style zone pressure: after a suitable turnover, the nearest defender
  // engages normally and one additional defender closes down for a short,
  // tactic-dependent period. 2027: also for a footballer-career team, whose AI team-mates
  // must defend on their own.
  if (team->GetHumanGamerCount() == 0 || team->GetLockedPlayerID() >= 0) {
    if (prevTeamHasPossession && !teamHasPossession) {
      Player* primaryDefender = team->GetDesignatedTeamPossessionPlayer();
      const Vector3 ballPos = match->GetBall()->Predict(0).Get2D();
      const float primaryDistance =
          primaryDefender ? (primaryDefender->GetPosition() - ballPos).GetLength() : 1000.0f;
      const float pressureSetting =
          team->GetTeamData()->GetTactics().userProperties.GetReal("team_pressure", 0.5f);
      const float territory =
          AITactics::GetAttackingTerritory(ballPos.coords[0], team->GetSide(), pitchHalfW);
      if (AITactics::ShouldStartZonePressure(pressureSetting, territory, primaryDistance))
        ApplyZonePressure();
    }

    if (!zonePressureActive && !teamHasPossession && match->IsInPlay() && !match->IsInSetPiece() &&
        match->GetActualTime_ms() >= nextZonePressureRefresh_ms) {
      nextZonePressureRefresh_ms = match->GetActualTime_ms() + 250;
      Player* carrier = match->GetTeam(abs(team->GetID() - 1))->GetDesignatedTeamPossessionPlayer();
      Player* primaryDefender = team->GetDesignatedTeamPossessionPlayer();
      if (carrier && carrier->HasPossession() && primaryDefender) {
        const Vector3 ballPos = match->GetBall()->Predict(0).Get2D();
        const float pressureSetting =
            team->GetTeamData()->GetTactics().userProperties.GetReal("team_pressure", 0.5f);
        // The carrier's own goal is on the side opposite ours.
        const Vector3 toOwnGoal =
            (Vector3(pitchHalfW * -team->GetSide(), 0, 0) - carrier->GetPosition()).Get2D().GetNormalized(0);
        const bool facingOwnGoal = carrier->GetDirectionVec().GetDotProduct(toOwnGoal) > 0.35f;
        const bool touchline = std::fabs(ballPos.coords[1]) > pitchHalfH - 6.0f;
        const bool fresh = match->GetActualTime_ms() - carrier->GetLastTouchTime_ms() < 600 &&
                           match->GetLastTouchTeamID() != team->GetID();
        if (AITactics::ShouldPressCarrier(
                pressureSetting,
                AITactics::GetAttackingTerritory(ballPos.coords[0], team->GetSide(), pitchHalfW),
                (primaryDefender->GetPosition() - ballPos).GetLength(), facingOwnGoal, touchline,
                fresh))
          ApplyZonePressure();
      }
    }

    if (zonePressureActive) {
      if (teamHasPossession || match->GetActualTime_ms() > zonePressureEndTime_ms) {
        zonePressureActive = false;
        endApplyTeamPressure_ms = match->GetActualTime_ms();
        teamPressurePlayer = 0;
      } else if (match->GetActualTime_ms() >= nextZonePressureRefresh_ms) {
        ApplyTeamPressure();
        nextZonePressureRefresh_ms = match->GetActualTime_ms() + 250;
      }
    }
  }
  prevTeamHasPossession = teamHasPossession;

  UpdatePressing();
  AttackOpenedZone();

  // trigger attacking runs

  if (match->GetActualTime_ms() % 500 == 0 &&
      endApplyAttackingRun_ms <= match->GetActualTime_ms()) {
    if (team->GetHumanGamerCount() <
        2) {  // with >= 2 human players, one can do the running manually
      if (match->GetBestPossessionTeamID() == team->GetID()) {
        const float counterAttack =
            team->GetTeamData()->GetTactics().userProperties.GetReal("counter_attack", 0.5f);
        float neededRating = AITactics::GetAttackingRunThreshold(counterAttack);
        // 2026.21.9: team-mates attack the space more readily once the ball is in midfield or
        // further up (eFootball-style runs in behind), and a little more when a human has the
        // ball and needs options. The old threshold made runs rare, so the carrier had few
        // passes forward.
        if (Player* carrier = team->GetDesignatedTeamPossessionPlayer()) {
          const float territory = AITactics::GetAttackingTerritory(carrier->GetPosition().coords[0],
                                                                   team->GetSide(), pitchHalfW);
          if (territory > -.15f)
            neededRating -= .10f;
          if (team->GetHumanGamerCount() > 0)
            neededRating -= .05f;
          else
            neededRating -= .14f * match->GetCpuProfile(team->GetID()).drive;
        }

        // from a certain distance, running is not very useful (can't pass that far)
        Player* runner = SelectAttackingRunPlayer(team);
        Player* possPlayer = team->GetDesignatedTeamPossessionPlayer();
        if (runner && possPlayer) {
          float distance =
              (runner->GetPosition() - possPlayer->GetPosition())
                  .GetLength();
          float distanceRating = std::pow(1.0f - NormalizedClamp(distance, 0, 40), 0.5f);

          // more likely to run when there's less defenders in front
          std::vector<Player*> opponents;
          Vector3 spot = runner->GetPosition() * Vector3(1.0f, 0.8f, 0.0f) +
                         Vector3(AITactics::GetAttackingProbeX(0.0f, team->GetSide(), 10.0f), 0, 0);
          AI_GetClosestPlayers(team->GetMatch()->GetTeam(abs(team->GetID() - 1)), spot, false,
                               opponents, 4);
          float oppDensityRating = 1.0f;
          for (unsigned int i = 0; i < opponents.size(); i++) {
            float oppDistance = (opponents.at(i)->GetPosition() - spot).GetLength();
            float oppDistanceRatingInv =
                std::pow(curve(1.0f - NormalizedClamp(oppDistance, 0, 15), 1.0f), 0.5f);
            oppDensityRating -= oppDistanceRatingInv * 0.3f;  // subtractive!
          }

          float runConditionsRating = distanceRating * oppDensityRating;

          if (runConditionsRating >= neededRating) {
            ApplyAttackingRun(runner);
            if (ufg::shotstats::Enabled())
              ufg::shotstats::runs++;
            if (Verbose())
              printf("!!! tactics induced run !!!\n");
          }
        }
      }
    }
  }

  if (match->GetActualTime_ms() % 1500 == 0) {
    const float counterAttack =
        team->GetTeamData()->GetTactics().userProperties.GetReal("counter_attack", 0.5f);
    const float supportLead = 0.5f + AITactics::ClampSetting(counterAttack) * 2.0f;
    Player* possPlayer = team->GetDesignatedTeamPossessionPlayer();
    if (possPlayer) {
      forwardSupportPlayer = AI_GetClosestPlayer(
          team,
          possPlayer->GetPosition() * Vector3(1.0f, 1.0f, 0.0f) +
              Vector3(-team->GetSide() * supportLead, 0, 0),
          false, possPlayer);
    }
  }
}

float mixup(float base, const std::string& varname, e_PlayerRole role, float counterAttack) {
  float value = -100.0f;

  if (role == e_PlayerRole_CB) {
    if (varname == "position_offense_width_factor")
      value = 0.2f;  // wider defense
  }

  if (role == e_PlayerRole_LB || role == e_PlayerRole_RB) {
    if (varname == "position_defense_ownhalf_factor")
      value = -0.075f;  // go forward
    if (varname == "position_offense_width_factor")
      value = 0.2f;  // wider defense
    if (varname == "position_offense_ownhalf_factor")
      value = -0.1f;  // go forward
  }

  if (role == e_PlayerRole_LM || role == e_PlayerRole_RM) {
    // wingers stay high up to offer counter-attack support
    if (varname == "position_defense_ownhalf_factor")
      value = -(0.02f + 0.06f * counterAttack);
    if (varname == "position_offense_ownhalf_factor")
      value = -0.1f;  // go forward
  }

  if (role == e_PlayerRole_AM) {
    // attackers stay high up to offer counter-attack support
    if (varname == "position_defense_depth_factor")
      value = 0.05f + 0.15f * counterAttack;
  }

  if (role == e_PlayerRole_CF) {
    // strikers stay high up to offer counter-attack support
    if (varname == "position_defense_depth_factor")
      value = 0.05f + 0.15f * counterAttack;
  }

  if (value > -100.0f) {
    // bias version
    // float rolebias = 0.5f;
    // return clamp(value * rolebias + base * (1.0f - rolebias), 0.0f, 1.0f);

    // offset version
    return clamp(base + value, 0.0f, 1.0f);

  } else {
    return base;
  }
}

Vector3 TeamAIController::GetAdaptedFormationPosition(Player* player,
                                                      bool useDynamicFormationPosition) {
  bool toggle_yFocus = true;
  bool toggle_microFocus = true;
  bool toggle_midfieldFocus = true;

  e_PlayerRole role;
  if (useDynamicFormationPosition)
    role = player->GetDynamicFormationEntry().role;
  else
    role = player->GetFormationEntry().role;

  const float counterAttack = AITactics::ClampSetting(
      team->GetTeamData()->GetTactics().userProperties.GetReal("counter_attack", 0.5f));
  Vector3 focalPoint = match->GetDesignatedPossessionPlayer()->GetPosition();
  float urgencyBias =
      1.0f - NormalizedClamp((focalPoint - player->GetPosition()).GetLength(), 2.0f, 30.0f);
  float ballX = match->GetBall()->GetAveragePosition(3500 * (1.0f - urgencyBias * 0.7f)).coords[0];
  float ballY = match->GetBall()->GetAveragePosition(4000 * (1.0f - urgencyBias * 0.5f)).coords[1];

  float offense_depthFactor = mixup(liveTeamTactics.GetReal("position_offense_depth_factor"),
                                    "position_offense_depth_factor", role, counterAttack);
  float defense_depthFactor = mixup(liveTeamTactics.GetReal("position_defense_depth_factor"),
                                    "position_defense_depth_factor", role, counterAttack);
  float offense_widthFactor = mixup(liveTeamTactics.GetReal("position_offense_width_factor"),
                                    "position_offense_width_factor", role, counterAttack);
  float defense_widthFactor = mixup(liveTeamTactics.GetReal("position_defense_width_factor"),
                                    "position_defense_width_factor", role, counterAttack);
  float offense_ownHalfFactor = mixup(liveTeamTactics.GetReal("position_offense_ownhalf_factor"),
                                      "position_offense_ownhalf_factor", role, counterAttack);
  float defense_ownHalfFactor = mixup(liveTeamTactics.GetReal("position_defense_ownhalf_factor"),
                                      "position_defense_ownhalf_factor", role, counterAttack);
  float offense_midfieldFocus = mixup(liveTeamTactics.GetReal("position_offense_midfieldfocus"),
                                      "position_offense_midfieldfocus", role, counterAttack);
  float defense_midfieldFocus = mixup(liveTeamTactics.GetReal("position_defense_midfieldfocus"),
                                      "position_defense_midfieldfocus", role, counterAttack);
  float offense_midfieldFocusStrength =
      mixup(liveTeamTactics.GetReal("position_offense_midfieldfocus_strength"),
            "position_offense_midfieldfocus_strength", role, counterAttack);
  float defense_midfieldFocusStrength =
      mixup(liveTeamTactics.GetReal("position_defense_midfieldfocus_strength"),
            "position_defense_midfieldfocus_strength", role, counterAttack);
  float offense_sideFocusStrength =
      mixup(liveTeamTactics.GetReal("position_offense_sidefocus_strength"),
            "position_offense_sidefocus_strength", role, counterAttack);
  float defense_sideFocusStrength =
      mixup(liveTeamTactics.GetReal("position_defense_sidefocus_strength"),
            "position_defense_sidefocus_strength", role, counterAttack);
  float offense_microFocusStrength =
      mixup(liveTeamTactics.GetReal("position_offense_microfocus_strength"),
            "position_offense_microfocus_strength", role, counterAttack);
  float defense_microFocusStrength =
      mixup(liveTeamTactics.GetReal("position_defense_microfocus_strength"),
            "position_defense_microfocus_strength", role, counterAttack);

  offense_sideFocusStrength += (-0.5 + AI_GetMindSet(role)) * 0.2f;
  defense_sideFocusStrength += (0.5 - AI_GetMindSet(role)) * 0.2f;
  offense_sideFocusStrength =
      clamp(offense_sideFocusStrength + -0.3f + (offensivenessBias)*0.3f, 0.0f, 1.0f);
  defense_sideFocusStrength =
      clamp(defense_sideFocusStrength + -0.3f + (1.0f - offensivenessBias) * 0.3f, 0.0f, 1.0f);
  if (player->GetDebug())
    printf("offense: %f, defense: %f\n", offense_sideFocusStrength, defense_sideFocusStrength);

  float possessionAmountBias = NormalizedClamp(fadingTeamPossessionAmount - 0.5f, 0.3f, 0.7f);
  // also take the ball's position as part of the possessionBias equation
  float ballBias = NormalizedClamp(((ballX / pitchHalfW) * -team->GetSide()), -0.7f,
                                   0.7f);  // 0 == own half, 1 == opponent half
  // if possessionBias is unclear (near 0.5), take ballBias more seriously as indicator of
  // possession.
  float ballBiasBias = 1.0f - fabs(possessionAmountBias * 2.0f - 1.0f);  // biasception
  ballBiasBias *= 0.6f;  // don't take ballBias too serious - we need defenders to somewhat keep
                         // watch when possession team is unclear, even when the ball is forward
  float possessionBias = possessionAmountBias * (1.0f - ballBiasBias) + ballBias * ballBiasBias;

  possessionBias = clamp(possessionBias + (offensivenessBias - 0.5f) * 0.3f, 0.0f, 1.0f);

  // offense can be a bit more relaxed
  focalPoint = (match->GetBall()->GetAveragePosition(3000).Get2D() * 1.0f + focalPoint * 0.0f) *
                   possessionBias +
               (match->GetBall()->GetAveragePosition(2000).Get2D() * 0.5f + focalPoint * 0.5f) *
                   (1.0f - possessionBias);

  float adaptedDepth = depth * (offense_depthFactor * possessionBias +
                                defense_depthFactor * (1.0f - possessionBias));
  float adaptedWidth = width * (offense_widthFactor * possessionBias +
                                defense_widthFactor * (1.0f - possessionBias));

  float offsetX = pitchHalfW * team->GetSide() *
                  ((offense_ownHalfFactor * 2.0f - 1.0f) * possessionBias +
                   (defense_ownHalfFactor * 2.0f - 1.0f) * (1.0f - possessionBias));

  float sideFocusStrength = (offense_sideFocusStrength * possessionBias +
                             defense_sideFocusStrength * (1.0f - possessionBias));

  float sideFocus = possessionBias * 2.0f - 1.0f;  // -1 == own side, 1 == opp side

  float sideX = 0.2f * sideFocus * -team->GetSide() * pitchHalfW +
                0.8f * -match->GetAveragePossessionSide(6000) * pitchHalfW;
  // exaggerate: sideX = clamp(sideX * 2.0f, -pitchHalfW, pitchHalfW);
  // if (player->GetDebug()) printf("sideX: %f\n", sideX);
  float centerX = clamp((ballX * (1.0f - sideFocusStrength) + sideX * sideFocusStrength) + offsetX,
                        -pitchHalfW, pitchHalfW);

  // center of width
  float centerY = clamp(ballY, -pitchHalfH, pitchHalfH);

  // leave space for actual depth (50% depth on both sides of center)
  float adaptCenterToFitDepthBias = 0.95f;  // the lower this value, the more players will move with
                                            // the centerX, and be clamped to the edges of the pitch
  float adaptCenterToFitWidthBias = 0.9f;   // the lower this value, the more players will move with
                                            // the centerY, and be clamped to the edges of the pitch
  centerX *= ((1.0f - adaptedDepth) / 1.0f) * adaptCenterToFitDepthBias +
             (1.0f - adaptCenterToFitDepthBias);
  centerY *= ((1.0f - adaptedWidth) / 1.0f) * adaptCenterToFitWidthBias +
             (1.0f - adaptCenterToFitWidthBias);

  float backXBound = centerX - adaptedDepth * pitchHalfW * -team->GetSide();
  float frontXBound = centerX + adaptedDepth * pitchHalfW * -team->GetSide();
  float lowYBound = centerY - adaptedWidth * pitchHalfH;
  float highYBound = centerY + adaptedWidth * pitchHalfH;

  // if (player->GetTeam()->GetID() == 0) {
  //   SetGreenDebugPilon(Vector3(backXBound, 0, 0));
  //   SetBlueDebugPilon(Vector3(frontXBound, 0, 0));
  // }

  // maybe setting offside trap this way doesn't work too well: after all, defensive positioning
  // stuff is done after this, thereby diminishing trap sometimes. on the other hand, maybe this is
  // a good basic trap setup, and we could apply the trap with the applyoffsidetrap function after
  // the defensive positioning as well. (done from the def/mid strategies code)
  if (backXBound * team->GetSide() > GetOffsideTrapX() * team->GetSide())
    backXBound = GetOffsideTrapX();

  float xFocus = 0.0f;
  float xFocusStrength = 0.0f;
  float yFocus = ballY * 1.0f;
  float yFocusStrength =
      0.5f * possessionBias + 0.2f * (1.0f - possessionBias);  // todo: make dynamic/configurable

  float defendFactor = (1.0f - AI_GetMindSet(role)) * (1.0f - possessionBias);
  Vector3 microFocus = focalPoint;  // * Vector3(1.0f, 0.8f + (1.0f - defendFactor) * 0.2f, 0.0f);
                                    // // defenders stay in the middle more
  Vector3 defensiveFocusPos = Vector3(clamp(microFocus.coords[0] + team->GetSide() * 2.0f,
                                            -pitchHalfW, backXBound * team->GetSide()),
                                      microFocus.coords[1] * 0.9f, 0);
  microFocus =
      (Vector3(clamp(microFocus.coords[0] - team->GetSide() * 1.0f, -pitchHalfW, pitchHalfW),
               microFocus.coords[1] * 0.9f, 0)) *
          possessionBias +
      (defensiveFocusPos) * (1.0f - possessionBias);
  float microFocusStrength = (offense_microFocusStrength * possessionBias +
                              defense_microFocusStrength * (1.0f - possessionBias));

  // on own half in possession: little microfocus strength. on own half not in possession: lots of
  // microfocus. other half: the other way around.
  float microFocusSideBias = NormalizedClamp((ballX / pitchHalfW) * -team->GetSide(), -0.7f,
                                             0.7f);  // ball on own half == lower values
  microFocusSideBias = microFocusSideBias * 0.7f + 0.3f;
  float autoMicroFocusStrength =
      (std::pow(microFocusSideBias, 0.8f) * possessionBias +
       (std::pow(1.0f - microFocusSideBias, 0.6f)) * (1.0f - possessionBias));
  microFocusStrength = microFocusStrength * (0.2f + 0.8f * autoMicroFocusStrength);
  // if (team->GetID() == 0) printf("microfocusstrength: %f\n", microFocusStrength);

  // midfield focus. higher == more on opponent's half
  float manualMidfieldFocus =
      (offense_midfieldFocus * possessionBias + defense_midfieldFocus * (1.0f - possessionBias));
  float autoMidfieldFocus = NormalizedClamp((ballX / pitchHalfW) * -team->GetSide(), -0.8f,
                                            0.8f);  // midfield follows ball
  // autoMidfieldFocus *= 0.5f + 0.5f * possessionBias; // auto defensive stance on no possession
  // (deemed too defensive)
  float midfieldFocus = manualMidfieldFocus * 0.7f + autoMidfieldFocus * 0.3f;
  // if (player->GetDebug()) printf("midfieldfocus: %f\n", midfieldFocus);
  float midfieldFocusStrength = (offense_midfieldFocusStrength * possessionBias +
                                 defense_midfieldFocusStrength * (1.0f - possessionBias));
  if (!toggle_yFocus)
    yFocusStrength = 0.0f;
  if (!toggle_microFocus)
    microFocusStrength = 0.0f;
  if (!toggle_midfieldFocus)
    midfieldFocusStrength = 0.0f;

  Vector3 desiredPos = AI_GetAdaptedFormationPosition(
      team->GetMatch(), player, backXBound, frontXBound, lowYBound, highYBound, xFocus,
      xFocusStrength, yFocus, yFocusStrength, microFocus, microFocusStrength, midfieldFocus,
      midfieldFocusStrength, useDynamicFormationPosition);

  desiredPos.coords[0] = clamp(desiredPos.coords[0], -pitchHalfW, pitchHalfW);
  desiredPos.coords[1] = clamp(desiredPos.coords[1], -pitchHalfH, pitchHalfH);

  return desiredPos;
}

void TeamAIController::CalculateDynamicRoles() {
  std::vector<Player*> players;
  team->GetActivePlayers(players);

  // 2027.60: nobody slides into the place of the second man while he presses: it stays open, and
  // he comes back to it.
  const Player* away =
      endApplyTeamPressure_ms > match->GetActualTime_ms() ? teamPressurePlayer : nullptr;
  players.erase(std::remove_if(players.begin(), players.end(),
                               [away](Player* p) {
                                 return p == away ||
                                        p->GetFormationEntry().role == e_PlayerRole_GK;
                               }),
                players.end());

  unsigned int playerNum = players.size();

  // collect adapted formation positions
  std::vector<Vector3> adaptedFormationPositions;
  for (auto* player : players) {
    adaptedFormationPositions.push_back(GetAdaptedFormationPosition(player, false));
  }

  // first make a sorted list on all possible distances between players and formation targets
  std::vector<int> distances;
  for (unsigned int x = 0; x < playerNum; x++) {
    for (unsigned int y = 0; y < playerNum; y++) {
      const Vector3& playerPos = players.at(x)->GetPosition() + players.at(x)->GetMovement() * 0.5;
      const Vector3& formationPos = adaptedFormationPositions.at(y);
      float distance = (playerPos - formationPos).GetLength();
      distances.push_back(int(std::round(distance * 10)));
    }
  }

  std::sort(distances.begin(), distances.end());

  for (unsigned int i = playerNum; i < distances.size(); i += 5) {
    // libhungarian by Cyrill Stachniss, 2004

    hungarian_problem_t p;

    std::vector<int> r(playerNum * playerNum);

    for (unsigned int x = 0; x < playerNum; x++) {
      for (unsigned int y = 0; y < playerNum; y++) {
        const Vector3& playerPos =
            players.at(x)->GetPosition() + players.at(x)->GetMovement() * 0.5;
        const Vector3& formationPos = adaptedFormationPositions.at(y);
        float cost = (playerPos - formationPos).GetLength();
        int intCost = int(std::round(cost * 10));
        if (intCost >= distances.at(i))
          intCost = 50000;
        r[x + y * playerNum] = intCost;
      }
    }

    int** m = array_to_matrix(r.data(), playerNum, playerNum);

    /* initialize the hungarian_problem using the cost matrix*/
    int matrix_size = hungarian_init(&p, m, playerNum, playerNum, HUNGARIAN_MODE_MINIMIZE_COST);

    // fprintf(stderr, "assignment matrix has %d rows and %d columns.\n\n", matrix_size,
    // matrix_size);

    /* some output */
    // fprintf(stderr, "cost-matrix:");
    // hungarian_print_costmatrix(&p);

    /* solve the assignement problem */
    int totalCost = hungarian_solve(&p);

    /* some output */
    // fprintf(stderr, "assignment:");
    // hungarian_print_assignment(&p);

    bool ready = false;
    if (totalCost != -1 && (totalCost < 50000 || i >= distances.size() - 5)) {
      // printf("total cost: %i\n", totalCost);
      //  assign dynamic role with best cost
      for (unsigned int x = 0; x < playerNum; x++) {
        for (unsigned int y = 0; y < playerNum; y++) {
          if ((&p)->assignment[y][x] == 1) {
            FormationEntry formationEntry = players.at(y)->GetFormationEntry();
            players.at(x)->SetDynamicFormationEntry(formationEntry);
          }
        }
      }

      ready = true;
    }

    /* free used memory */
    hungarian_free(&p);
    for (unsigned int row = 0; row < playerNum; row++) {
      free(m[row]);
    }
    free(m);

    if (ready)
      break;
  }
}

float TeamAIController::CalculateMarkingQuality(Player* player, Player* opp) {
  // todo?: a better method than a virtual line would be a virtual circle, originating from the
  // goalpos with playerpos - goalpos distance as radius. not sure how to calculate 'u' then though

  Vector3 oppPosition = opp->GetPosition() + opp->GetMovement() * 0.1f;
  Vector3 playerPosition = player->GetPosition() + player->GetMovement() * 0.1f;

  // draw virtual line from 'left' to 'right' of player, perpendicular to the goal. anything 'above'
  // this line he can catch up with. well, not if it's too much to the side of this line / closer to
  // goal; there just isn't enough time then to catch up.

  Vector3 goalPos = Vector3(pitchHalfW * team->GetSide(), 0, 0);
  Vector3 toGoal = goalPos - playerPosition;
  float lineLength = clamp((toGoal).GetLength(), 4.0f, 14.0f);
  Line line;
  Vector3 toGoalNorm = toGoal.GetNormalized(Vector3(team->GetSide(), 0, 0));
  Vector3 safetyVec = -toGoalNorm * 0.5f;
  line.SetVertex(
      0, playerPosition + safetyVec +
             toGoalNorm.GetRotated2D(-0.5 * pi) * lineLength);  // left of player (seen from goal)
  line.SetVertex(
      1, playerPosition + safetyVec +
             toGoalNorm.GetRotated2D(0.5 * pi) * lineLength);  // right of player (seen from goal)

  bool oppIsOnRightSideOfLine = line.WhatSide(oppPosition);  // notice the descriptive variable name
  float u;  // 'position' on line, v0 == 0 .. v1 == 1
  float oppFromLineDistance = line.GetDistanceToPoint(oppPosition, u);

  float adaptedOppFromLineDistance = oppFromLineDistance;
  if (oppIsOnRightSideOfLine)
    adaptedOppFromLineDistance = fabs(
        oppFromLineDistance - 2.0f);  // we put the 'best spot' a bit further away from the line

  volatile float oppFromLineDistanceFactor =
      pow(NormalizedClamp(adaptedOppFromLineDistance, 0.0f, 60.0f), 0.5f);
  float oppOnLineDistanceFactor = pow(clamp(fabs(u * 2.0f - 1.0f), 0.0f, 1.0f), 0.5f);

  float result = 1.0f;

  // opponent further away from the line == bad (well.. not bad.. but not very useful either.
  // probably, another team mate is there, if not, can always catch up when opp gets closer)
  result -= oppFromLineDistanceFactor * 0.5f;
  // opponent further away on the line == bad
  result -= oppOnLineDistanceFactor * 0.5f;

  result = clamp(result, 0.0f, 1.0f);

  // argh, he's passed us already!
  if (!oppIsOnRightSideOfLine)
    result *= 0.6f;

  // now add a bit of good old fashioned distancerating so that there'll still be some definition if
  // result is now 0.0f
  float oppDistance =
      1.0 - NormalizedClamp((playerPosition - oppPosition).GetLength(), 0.0, pitchHalfW * 2.0f);
  result = result * 0.8f + oppDistance * 0.2f;

  /*
  if (player == match->GetDesignatedPossessionPlayer() && opp->GetTimeNeededToGetToBall_ms() < 2000)
  { printf("u: %f\n", u); SetRedDebugPilon(line.GetVertex(0));
    SetGreenDebugPilon(line.GetVertex(1));
    //if (line.WhatSide(opp->GetPosition()) == true) SetYellowDebugPilon(opp->GetPosition() +
  opp->GetMovement() * 0.1);
    //SetYellowDebugPilon(line.GetVertex(0) + (line.GetVertex(1) - line.GetVertex(0)) * u);
  }
  */

  return result;
}

void TeamAIController::CalculateManMarking() {
  // new method

  int numMarkedOpponents = 3;  // std::min(match->GetTeam(0)->GetActivePlayerCount(),
                               // match->GetTeam(1)->GetActivePlayerCount());

  const std::vector<TacticalOpponentInfo>& oppInfo = GetTacticalOpponentInfo();

  std::vector<Player*> players;
  team->GetActivePlayers(players);

  // reset previous man marking
  for (unsigned int i = 0; i < players.size(); i++) {
    players.at(i)->SetManMarkingID(-1);
  }

  // most dangerous opponent gets closest player to cover him, and so on
  // (oppInfo is already sorted, most dangerous first. this is done in this->process() which is
  // called earlier from team->process())
  for (unsigned int opp = 0; opp < static_cast<unsigned int>(std::min(
                                       static_cast<int>(oppInfo.size()), numMarkedOpponents));
       opp++) {
    Player* closestPlayer = nullptr;
    float bestMarkingQuality = -1.0f;
    std::vector<Player*>::iterator closestPlayerIter;
    auto iter = players.begin();

    Player* oppPlayer = oppInfo.at(opp).player;

    // find closest player for this opponent
    while (iter != players.end()) {
      if ((*iter)->GetFormationEntry().role != e_PlayerRole_GK) {
        float markingQuality = CalculateMarkingQuality((*iter), oppPlayer);

        if (markingQuality > bestMarkingQuality) {
          closestPlayer = *iter;
          bestMarkingQuality = markingQuality;
          closestPlayerIter = iter;
        }
      }

      iter++;
    }

    if (closestPlayer) {
      // printf("oppID: %i\n", oppPlayer->GetID());
      closestPlayer->SetManMarkingID(oppPlayer->GetID());
      players.erase(closestPlayerIter);
    }

    if (players.empty())
      break;
  }
  // printf("\n");
}

void TeamAIController::ApplyOffsideTrap(Vector3& position) const {
  // binary 'hard clamp' method
  // if (position.coords[0] * team->GetSide() > offsideTrapX * team->GetSide()) position.coords[0] =
  // offsideTrapX;

  // smooth version

  // area, centered around offsideTrapX, that will be compressed.
  // so the area from [offsideTrapX - areaLength .. offsideTrapX + areaLength] will be compressed
  // into [offsideTrapX .. offsideTrapX + areaLength]
  float areaHalfLength = 2.0f;  // 4.0f;
  float absPosX = position.coords[0] * team->GetSide();
  float absOffsideTrapX = offsideTrapX * team->GetSide();

  if (absPosX > absOffsideTrapX - areaHalfLength) {
    float areaFront = absOffsideTrapX - areaHalfLength;
    float posFromAreaFront = absPosX - areaFront;
    float posFactor = posFromAreaFront / (areaHalfLength * 2.0f);
    posFactor = clamp(posFactor, 0.0f, 1.0f);  // 0.0f == most forward, 1.0f == deepest players
    // posFactor = pow(posFactor, 0.5f); // don't impact players on the non-offside side of the
    // offsideline as much as the other way around

    float absResultPosX =
        areaFront +
        areaHalfLength *
            posFactor;  // this compresses the 2 * areaHalfLength into 1 * areaHalfLength

    position.coords[0] = absResultPosX * team->GetSide();
  }
}

void TeamAIController::PrepareSetPiece(e_SetPiece setPiece, int takerTeamID) {
  setPieceType = setPiece;

  if (takerTeamID == -1)
    assert(setPieceType == e_SetPiece_None);
  if (setPieceType == e_SetPiece_None)
    return;

  std::vector<Player*> players;
  team->GetActivePlayers(players);
  auto iter = players.begin();
  while (iter != players.end()) {
    if ((*iter)->GetFormationEntry().role == e_PlayerRole_GK) {
      // 2027.60: at a penalty he stands on his line until it is taken.
      const bool onLine = setPiece == e_SetPiece_Penalty && takerTeamID != team->GetID();
      (*iter)->ResetPosition(Vector3(onLine ? (pitchHalfW - .15f) * team->GetSide()
                                            : pitchHalfW * team->GetSide() * 0.98f, 0, 0),
                             match->GetBall()->Predict(0).Get2D());
      iter = players.erase(iter);
    } else {
      iter++;
    }
  }

  Match* match = team->GetMatch();

  bool isTakerTeam = takerTeamID == team->GetID() ? true : false;
  Team* takerTeam = isTakerTeam ? team : match->GetTeam(abs(team->GetID() - 1));

  if (isTakerTeam)
    team->SetFadingTeamPossessionAmount(1.5);
  else
    team->SetFadingTeamPossessionAmount(0.5);

  // Load custom set-piece formation parameters
  SetPieceParams spParams = SetPieceConfig::Load(team->GetTeamData()->GetDatabaseID(), setPiece);
  float depth = spParams.formation_depth;
  float width = spParams.formation_width;

  switch (setPiece) {
    case e_SetPiece_KickOff:
      for (auto* player : players) {
        Vector3 basePos =
            player->GetFormationEntry().position *
            Vector3(-team->GetSide() * pitchHalfW * 0.6, -team->GetSide() * pitchHalfH * 0.6, 0);
        // To stop people from bumping into each other: a fixed per-player
        // offset (was random), so preparing the kickoff twice (match creation
        // and the end of the mobile intro) yields the same spots - no teleport.
        {
          unsigned int h = static_cast<unsigned int>(player->GetID()) * 2654435761u;
          h ^= h >> 15;
          basePos.coords[1] += (float(h & 1023u) / 1023.0f) * 4.0f - 2.0f;
        }
        basePos.coords[0] *= 0.5;
        basePos.coords[0] += (pitchHalfW * 0.2) * team->GetSide();
        if (basePos.coords[0] * team->GetSide() < 0.5)
          basePos.coords[0] = 0.5 * team->GetSide();  // not allowed to stand on opp side
        if (basePos.GetLength() < 9.4) {              // not allowed to stand in center spot
          basePos.Normalize(Vector3(team->GetSide(), 0, 0));
          basePos *= 9.4;
        }
        player->ResetPosition(basePos, match->GetBall()->Predict(0).Get2D());

        // supporting players
        if (isTakerTeam) {
          std::vector<Player*> result;
          AI_GetClosestPlayers(team, Vector3(0), false, result, 2);
          for (unsigned int i = 0; i < result.size(); i++) {
            result.at(i)->ResetPosition(Vector3(0, i * 1.4 * team->GetSide(), 0),
                                        match->GetBall()->Predict(0).Get2D());
          }
        }
      }
      // 2027.16: the depth is halved and the centre circle pushes players onto its edge, so
      // two players could start on (nearly) one spot. Spread them to >= 1.8 m; the two at the
      // ball (<= 1.6 m from the spot) stay where they are.
      for (int pass = 0; pass < 6; pass++)
        for (size_t a = 0; a < players.size(); a++)
          for (size_t b = a + 1; b < players.size(); b++) {
            const Vector3 pa = players[a]->GetPosition().Get2D(),
                          pb = players[b]->GetPosition().Get2D();
            const Vector3 d = pb - pa;
            const float len = d.GetLength();
            const bool aAtBall = pa.GetLength() < 1.6f, bAtBall = pb.GetLength() < 1.6f;
            if (len >= 1.8f || (aAtBall && bAtBall))
              continue;
            const Vector3 dir = len > .01f ? d / len : Vector3(0, team->GetSide(), 0);
            Player* mover = bAtBall ? players[a] : players[b];
            Vector3 pos = bAtBall ? pa - dir * (1.8f - len) : pb + dir * (1.8f - len);
            if (pos.coords[0] * team->GetSide() < 0.5f)
              pos.coords[0] = 0.5f * team->GetSide();
            if (pos.GetLength() < 9.4f)
              pos = pos.GetNormalized(Vector3(team->GetSide(), 0, 0)) * 9.4f;
            mover->ResetPosition(pos, match->GetBall()->Predict(0).Get2D());
          }
      break;

    case e_SetPiece_GoalKick:
      for (auto* player : players) {
        float backXBound, frontXBound, lowYBound, highYBound;
        if (isTakerTeam) {
          backXBound = team->GetSide() * pitchHalfW * 0.5;
          frontXBound = -team->GetSide() * pitchHalfW * 0.2;
        } else {
          backXBound = team->GetSide() * pitchHalfW * 0.4;
          frontXBound = -team->GetSide() * pitchHalfW * 0.1;
        }
        lowYBound = -pitchHalfH * 0.7;
        highYBound = pitchHalfH * 0.7;
        Vector3 basePos =
            AI_GetAdaptedFormationPosition(match, player, backXBound, frontXBound, lowYBound,
                                           highYBound, 0, 0, 0, 0, 0, 0, 0, 0, false);
        player->ResetPosition(basePos, match->GetBall()->Predict(0).Get2D());
      }
      break;

    case e_SetPiece_Corner:
      for (unsigned int i = 0; i < players.size(); i++) {
        float backXBound, frontXBound, lowYBound, highYBound, xFocus, xFocusStrength, yFocus,
            yFocusStrength, midfieldFocus, midfieldFocusStrength;
        Vector3 ballPos = match->GetBall()->Predict(0).Get2D();
        if (isTakerTeam) {
          backXBound = -team->GetSide() * pitchHalfW * 0.2;
          frontXBound = -team->GetSide() * pitchHalfW * 0.96;
          xFocus = frontXBound * 0.85;
          xFocusStrength = 0.7f;
          yFocus = ballPos.coords[1] * 0.1f;
          yFocusStrength = 0.7f;
          midfieldFocus = 0.9f;
          midfieldFocusStrength = 0.5f;
        } else {
          backXBound = team->GetSide() * pitchHalfW * 0.98;
          frontXBound = team->GetSide() * pitchHalfW * 0.5;
          xFocus = backXBound * 0.94;
          xFocusStrength = 0.8f;
          yFocus = ballPos.coords[1] * 0.1f;
          yFocusStrength = 0.9f;
          midfieldFocus = 0.1f;
          midfieldFocusStrength = 0.7f;
        }
        lowYBound = -pitchHalfH * 0.6 * width;
        highYBound = pitchHalfH * 0.6 * width;
        Vector3 basePos = AI_GetAdaptedFormationPosition(
            match, players.at(i), backXBound, frontXBound, lowYBound, highYBound, xFocus,
            xFocusStrength, yFocus, yFocusStrength,
            Vector3(ballPos.coords[0] * 0.95f, ballPos.coords[1] * 0.1f, 0), 0.9, midfieldFocus,
            midfieldFocusStrength, false);
        players.at(i)->ResetPosition(basePos, match->GetBall()->Predict(0).Get2D());
      }
      break;

    case e_SetPiece_ThrowIn:
      for (unsigned int i = 0; i < players.size(); i++) {
        float backXBound, frontXBound, lowYBound, highYBound, xFocus, xFocusStrength, yFocus,
            yFocusStrength;
        Vector3 ballPos = match->GetBall()->Predict(0).Get2D();
        if (isTakerTeam) {
          backXBound = clamp(ballPos.coords[0] + 30 * team->GetSide(), -pitchHalfW, pitchHalfW);
          frontXBound = clamp(ballPos.coords[0] + 20 * -team->GetSide(), -pitchHalfW, pitchHalfW);
          xFocus = clamp(ballPos.coords[0] + 4 * -team->GetSide(), -pitchHalfW, pitchHalfW);
          xFocusStrength = 0.4;
          yFocus = ballPos.coords[1] * 0.996;
          yFocusStrength = 0.6;
        } else {
          backXBound = clamp(ballPos.coords[0] + 30 * team->GetSide(), -pitchHalfW, pitchHalfW);
          frontXBound = clamp(ballPos.coords[0] + 15 * -team->GetSide(), -pitchHalfW, pitchHalfW);
          xFocus = clamp(ballPos.coords[0] + 16 * team->GetSide(), -pitchHalfW, pitchHalfW);
          xFocusStrength = 0.2;
          yFocus = ballPos.coords[1] * 0.95;
          yFocusStrength = 0.5;
        }
        lowYBound = -pitchHalfH * 0.75f + ballPos.coords[1] * 0.25f;
        highYBound = pitchHalfH * 0.75f + ballPos.coords[1] * 0.25f;
        Vector3 basePos = AI_GetAdaptedFormationPosition(
            match, players.at(i), backXBound, frontXBound, lowYBound, highYBound, xFocus,
            xFocusStrength, yFocus, yFocusStrength, ballPos, 0.7, 0, 0, false);
        players.at(i)->ResetPosition(basePos, match->GetBall()->Predict(0).Get2D());
      }
      break;

    case e_SetPiece_FreeKick:
      for (unsigned int i = 0; i < players.size(); i++) {
        float backXBound, frontXBound, lowYBound, highYBound, xFocus, xFocusStrength, yFocus,
            yFocusStrength;
        Vector3 ballPos = match->GetBall()->Predict(0).Get2D();
        if (isTakerTeam) {
          float xOffset =
              clamp((ballPos.coords[0] * -team->GetSide()) / pitchHalfW, -1.0, 1.0) * 0.5 +
              0.5;  // 0 == close to our goal, 1 == far from our goal
          backXBound = clamp(team->GetSide() * pitchHalfW * (depth - xOffset * depth), -pitchHalfW,
                             pitchHalfW);
          frontXBound = clamp(team->GetSide() * pitchHalfW * (-0.43f * depth - xOffset * depth),
                              -pitchHalfW, pitchHalfW);
          // -0.43 pushes attackers forward past centre into the opponent half for deep free kicks
          // printf("fb: %f %f\n", backXBound, frontXBound);
          xFocus = clamp(ballPos.coords[0] + 10 * -team->GetSide(), -pitchHalfW, pitchHalfW);
          xFocusStrength = 0.5 + xOffset * 0.2;
          yFocus = ballPos.coords[1] * 0.4;
          yFocusStrength = 0.6 + xOffset * 0.2;
        } else {
          float xOffset =
              clamp((ballPos.coords[0] * -team->GetSide()) / pitchHalfW, -1.0, 1.0) * 0.5 +
              0.5;  // 0 == close to our goal, 1 == far from our goal
          // xOffset *= 40.0;
          backXBound =
              clamp(team->GetSide() * pitchHalfW * (1.0 - xOffset * 0.6), -pitchHalfW, pitchHalfW);
          frontXBound =
              clamp(team->GetSide() * pitchHalfW * (0.5 - xOffset * 0.8), -pitchHalfW, pitchHalfW);
          xFocus = clamp(ballPos.coords[0] + 20 * team->GetSide(), -pitchHalfW, pitchHalfW);
          xFocusStrength = 0.6 - xOffset * 0.4;
          yFocus = ballPos.coords[1] * 0.2;
          yFocusStrength = 0.8 - xOffset * 0.4;
        }
        lowYBound = -pitchHalfH * 0.7 * width;
        highYBound = pitchHalfH * 0.7 * width;
        Vector3 basePos = AI_GetAdaptedFormationPosition(
            match, players.at(i), backXBound, frontXBound, lowYBound, highYBound, xFocus,
            xFocusStrength, yFocus, yFocusStrength, ballPos, 0.4, 0, 0, false);

        // keep distance
        if (!isTakerTeam) {
          if ((basePos - match->GetBall()->Predict(0).Get2D()).GetLength() < 9.15) {
            basePos = match->GetBall()->Predict(0).Get2D() +
                      (basePos - match->GetBall()->Predict(0).Get2D()).GetNormalized() * 9.15;
          }
        }

        players.at(i)->ResetPosition(basePos, match->GetBall()->Predict(0).Get2D());
      }

      // wall
#ifdef __ANDROID__
      // 2027.47 training free kick: a real wall - 2..5 defenders shoulder to shoulder 9.15 m
      // away, across the line to the near-post side of the goal (was three men on one spot).
      if (!isTakerTeam && ufg::training::GetMode() == ufg::training::Mode::FreeKick) {
        const Vector3 ball2 = match->GetBall()->Predict(0).Get2D();
        const float ownGoalX = team->GetSide() * pitchHalfW;
        const int size = ufg::training::WallSize(ball2.coords[0], ball2.coords[1], ownGoalX);
        std::vector<Player*> result;
        AI_GetClosestPlayers(team, ball2, false, result, size);
        std::array<float, 10> wall{};
        const int n = ufg::training::WallPositions(ball2.coords[0], ball2.coords[1], ownGoalX,
                                                   goalHalfWidth, int(result.size()), wall);
        for (int i = 0; i < n && i < int(result.size()); i++)
          result.at(i)->ResetPosition(Vector3(wall[i * 2], wall[i * 2 + 1], 0), ball2);
      } else
#endif
      if (!isTakerTeam &&
          (match->GetBall()->Predict(0).Get2D() - Vector3(team->GetSide() * pitchHalfW, 0, 0))
                  .GetLength() < 40.0) {
        std::vector<Player*> result;
#ifdef __ANDROID__
        // 2027.60: the wall of the training ground in the match as well: two to five men by distance
        // and angle, shoulder to shoulder, before the near post.
        const Vector3 ball2 = match->GetBall()->Predict(0).Get2D();
        const float ownGoalX = team->GetSide() * pitchHalfW;
        AI_GetClosestPlayers(team, ball2, false, result,
                             ufg::training::WallSize(ball2.coords[0], ball2.coords[1], ownGoalX));
        std::array<float, 10> wall{};
        const int n = ufg::training::WallPositions(ball2.coords[0], ball2.coords[1], ownGoalX,
                                                   goalHalfWidth, int(result.size()), wall);
        for (int i = 0; i < n && i < int(result.size()); i++)
          result.at(i)->ResetPosition(Vector3(wall[i * 2], wall[i * 2 + 1], 0), ball2);
        result.clear();
#else
        AI_GetClosestPlayers(team, match->GetBall()->Predict(0).Get2D(), false, result, 3);
#endif
        for (unsigned int i = 0; i < result.size(); i++) {
          Vector3 toGoal =
              (Vector3(team->GetSide() * pitchHalfW, 0, 0) - match->GetBall()->Predict(0).Get2D())
                  .GetNormalized(0);
          toGoal += Vector3(0, 1.0 - i, 0) * 0.07;
          toGoal.Normalize();
          result.at(i)->ResetPosition(match->GetBall()->Predict(0).Get2D() + toGoal * 9.15f,
                                      match->GetBall()->Predict(0).Get2D());
        }
      }

      break;

    case e_SetPiece_Penalty:
      for (unsigned int i = 0; i < players.size(); i++) {
        float backXBound, frontXBound, lowYBound, highYBound, xFocus, xFocusStrength, yFocus,
            yFocusStrength;
        Vector3 ballPos = match->GetBall()->Predict(0).Get2D();
        if (isTakerTeam) {
          backXBound = clamp(ballPos.coords[0] + 50 * team->GetSide(), -pitchHalfW, pitchHalfW);
          frontXBound = clamp(ballPos.coords[0] + 10 * -team->GetSide(), -pitchHalfW, pitchHalfW);
          xFocus = ballPos.coords[0];
          xFocusStrength = 0.6;
          yFocus = 0.0;
          yFocusStrength = 0.8;
        } else {
          backXBound = clamp(ballPos.coords[0] + 11 * team->GetSide(), -pitchHalfW, pitchHalfW);
          frontXBound = clamp(ballPos.coords[0] + 20 * -team->GetSide(), -pitchHalfW, pitchHalfW);
          xFocus = ballPos.coords[0];
          xFocusStrength = 1.0;
          yFocus = 0.0;
          yFocusStrength = 1.0;
        }
        lowYBound = -pitchHalfH * 0.8;
        highYBound = pitchHalfH * 0.8;
        Vector3 basePos = AI_GetAdaptedFormationPosition(
            match, players.at(i), backXBound, frontXBound, lowYBound, highYBound, xFocus,
            xFocusStrength, yFocus, yFocusStrength, 0, 0, 0, 0, false);

        // outside the box
        signed int penaltySide = (match->GetBall()->Predict(0).coords[0] < 0) ? -1 : 1;
        if (basePos.coords[0] * penaltySide > pitchHalfW - 16.5 - 0.5)
          basePos.coords[0] = (pitchHalfW - 16.5 - 0.5) * penaltySide;

        // outside penalty arc as well
        if ((basePos - match->GetBall()->Predict(0).Get2D()).GetLength() < 9.15 + 0.5) {
          basePos = match->GetBall()->Predict(0).Get2D() +
                    (basePos - match->GetBall()->Predict(0).Get2D()).GetNormalized() * (9.15 + 0.5);
        }

        players.at(i)->ResetPosition(basePos, match->GetBall()->Predict(0).Get2D());
      }
      break;

    default:
      for (unsigned int i = 0; i < players.size(); i++) {
        Vector3 basePos =
            players.at(i)->GetFormationEntry().position *
            Vector3(-team->GetSide() * pitchHalfW * 0.7, -team->GetSide() * pitchHalfH * 0.7, 0);

        players.at(i)->ResetPosition(basePos, match->GetBall()->Predict(0).Get2D());
      }
      break;
  }

  if (isTakerTeam) {
    taker = AI_GetClosestPlayer(team, match->GetBall()->Predict(0).Get2D(), false);
#ifdef __ANDROID__
    // 2027.47 training: the taker picked in "Исполнитель" (any outfield player; the keeper too
    // for penalties).
    if (ufg::training::UsesSwipeShooting()) {
      const int wanted = ufg::training::gTakerId.load();
      Player* chosen = nullptr;
      std::vector<Player*> all;
      team->GetActivePlayers(all);
      for (auto* p : all)
        if (p->GetID() == wanted &&
            (p->GetFormationEntry().role != e_PlayerRole_GK || setPiece == e_SetPiece_Penalty))
          chosen = p;
      if (!chosen) {  // default: the best striker of the ball among the outfield players
        float best = -1.f;
        for (auto* p : all) {
          if (p->GetFormationEntry().role == e_PlayerRole_GK)
            continue;
          const float rating = p->GetStat("technical_shot") + 0.5f * p->GetStat("physical_shotpower");
          if (rating > best) {
            best = rating;
            chosen = p;
          }
        }
      }
      if (chosen)
        taker = chosen;
    }
#endif

    if (setPiece == e_SetPiece_ThrowIn || setPiece == e_SetPiece_KickOff) {
      taker->ResetPosition(
          match->GetBall()->Predict(0).Get2D() +
              match->GetBall()->Predict(0).Get2D().GetNormalized(Vector3(0, -team->GetSide(), 0)) *
                  0.3f,
          match->GetBall()->Predict(0).Get2D());
    } else if (setPiece == e_SetPiece_FreeKick) {
      taker->ResetPosition(
          match->GetBall()->Predict(0).Get2D() + Vector3(team->GetSide(), 0, 0) * 2.3f,
          match->GetBall()->Predict(0).Get2D());
    } else {
      taker->ResetPosition(
          match->GetBall()->Predict(0).Get2D() +
              match->GetBall()->Predict(0).Get2D().GetNormalized(Vector3(0, -team->GetSide(), 0)) *
                  2.3f,
          match->GetBall()->Predict(0).Get2D());
    }
    if (setPiece == e_SetPiece_ThrowIn) {
      taker->SelectRetainAnim();
    }
    if (setPiece == e_SetPiece_Penalty) {
      taker->ResetPosition(
          match->GetBall()->Predict(0).Get2D() + Vector3(team->GetSide(), 0, 0) * 3.0,
          match->GetBall()->Predict(0).Get2D());
    }
#ifdef __ANDROID__
    // 2027.48 free-kick / penalty drills: the taker a few steps back and to the left of the ball
    // (a right-footer's angle), facing it, so his run-up and kick are seen from the camera.
    if (ufg::training::UsesSwipeShooting() &&
        (setPiece == e_SetPiece_FreeKick || setPiece == e_SetPiece_Penalty)) {
      const Vector3 ball2 = match->GetBall()->Predict(0).Get2D();
      const Vector3 forward(-team->GetSide(), 0, 0);
      const Vector3 toGoal = (forward * pitchHalfW - ball2).GetNormalized(forward);
      const Vector3 left(-toGoal.coords[1], toGoal.coords[0], 0);
      const bool penalty = setPiece == e_SetPiece_Penalty;
      taker->ResetPosition(ball2 - toGoal * (penalty ? 3.2f : 3.4f) + left * (penalty ? .9f : 1.3f),
                           ball2);
    }
#endif

  } else
    taker = 0;

  // keep distance from ball
  float minDistance = 2.0;
  if (!isTakerTeam)
    minDistance = setPiece == e_SetPiece_Corner ? 9.15f : 5.0f;  // 2027.60: 9.15 m from a corner too
#ifdef __ANDROID__
  // 2027.47 training: nobody but the taker near the ball, so the touch player always has the
  // taker and the run-up is free.
  if (ufg::training::UsesSwipeShooting() && isTakerTeam)
    minDistance = 4.5f;
  if (ufg::training::GetMode() == ufg::training::Mode::FreeKick && !isTakerTeam) {
    // The keeper covers the far side (the wall covers the near post), on his line.
    if (Player* keeper = team->GetGoalie()) {
      const Vector3 ball2 = match->GetBall()->Predict(0).Get2D();
      const float keeperY = std::fabs(ball2.coords[1]) < 1.f
                                ? 0.f
                                : -std::copysign(std::min(1.2f, std::fabs(ball2.coords[1]) * 0.08f),
                                                 ball2.coords[1]);
      keeper->ResetPosition(Vector3(team->GetSide() * (pitchHalfW - 0.6f), keeperY, 0), ball2);
    }
  }
#endif
  for (auto* player : players) {
    if (player != taker) {
      Vector3 toBall = player->GetPosition() - match->GetBall()->Predict(0).Get2D();
      float ballDistance = (toBall).GetLength();
      if (ballDistance < minDistance)
        player->ResetPosition(player->GetPosition() + toBall.GetNormalized(0) * minDistance,
                              match->GetBall()->Predict(0).Get2D());
    }
  }
}

void TeamAIController::ApplyAttackingRun(Player* manualPlayer) {
  const float counterAttack =
      team->GetTeamData()->GetTactics().userProperties.GetReal("counter_attack", 0.5f);
  endApplyAttackingRun_ms =
      match->GetActualTime_ms() + AITactics::GetAttackingRunDuration_ms(counterAttack);

  attackingRunPlayer = manualPlayer ? manualPlayer : SelectAttackingRunPlayer(team);
}

bool TeamAIController::LeavesTackleToUser() const {
  return team->GetHumanGamerCount() > 0 && team->GetLockedPlayerID() < 0;
}

void TeamAIController::UpdatePressing() {
  const unsigned long now = match->GetActualTime_ms();
  const ufg::PressingConfig& c = ufg::Pressing;
  Team* other = match->GetTeam(1 - team->GetID());

  Player* dribbler = AI_BallAtOpponentsFeet(match, team->GetID());
  for (const auto& p : team->GetAllPlayers()) {
    if (!p->IsActive())
      continue;
    // The clock of the second man: three to four seconds, then he goes back to his place.
    ufg::PressClock& clock = p->GetPressClock();
    if (p.get() != teamPressurePlayer || endApplyTeamPressure_ms <= now)
      clock.Rest(.01f);
    clock.near = dribbler && (p->GetPosition() - dribbler->GetPosition()).Get2D().GetLength() < c.cpuReach
                     ? clock.near + .01f
                     : 0.f;
  }
  zoneOpen = false;
  if (teamPressurePlayer && endApplyTeamPressure_ms > now) {
    if (!teamPressurePlayer->GetPressClock().Press(.01f, teamPressurePlayer->GetStaminaStat(), now)) {
      teamPressurePlayer = nullptr;
      endApplyTeamPressure_ms = now;
      const float pause = LeavesTackleToUser()
                              ? 0.f
                              : c.cpuPause * (1.f - match->GetCpuProfile(team->GetID()).hunt);
      nextSecondMan_ms = now + (unsigned long)((c.nextSecond + pause) * 1000.f);
    } else {
      openedZone = GetAdaptedFormationPosition(teamPressurePlayer);
      zoneOpen = (openedZone - teamPressurePlayer->GetPosition()).Get2D().GetLength() > c.openedZone;
    }
  }

  Player* carrier = match->GetDesignatedPossessionPlayer();
  if (!carrier || carrier->GetTeamID() == team->GetID() || !carrier->IsActive()) {
    picture.carrier = picture.container = picture.next = -1;
    picture.danger = ufg::PressDanger();
    picture.at = 0;
    return;
  }
  if (picture.at && now - picture.at < (unsigned long)c.switchEvery_ms && picture.carrier == carrier->GetID())
    return;
  picture.at = now;
  picture.carrier = carrier->GetID();

  const auto fill = [&](Team* from, ufg::PressSquad& squad) {
    squad.Clear();
    for (const auto& p : from->GetAllPlayers()) {
      if (!p->IsActive())
        continue;
      ufg::PressMan man;
      man.position = p->GetPosition().Get2D();
      man.velocity = p->GetMovement().Get2D();
      man.topSpeed = p->GetMaxVelocity();
      man.id = p->GetID();
      const e_PlayerRole role = p->GetFormationEntry().role;
      man.keeper = role == e_PlayerRole_GK;
      man.back = role == e_PlayerRole_CB || role == e_PlayerRole_LB || role == e_PlayerRole_RB;
      man.user = from->IsHumanControlled(man.id);
      man.rests = p->GetPressClock().Resting(now);
      squad.Add(man);
    }
  };
  fill(team, picture.own);
  fill(other, picture.theirs);

  ufg::SwitchView view;
  view.ball = match->GetBall()->Predict(0);
  view.ballVelocity = match->GetBall()->GetMovement();
  view.carrier = carrier->GetPosition().Get2D();
  view.carrierVelocity = carrier->GetMovement().Get2D();
  view.carrierId = carrier->GetID();
  view.ourGoal = Vector3(pitchHalfW * team->GetSide(), 0, 0);
  view.wetness = match->GetBall()->GetWeatherWetness();
  view.atFeet = (view.ball.Get2D() - view.carrier).GetLength() < 1.6f && view.ball.coords[2] < 1.2f;
  picture.atFeet = view.atFeet;
  picture.danger = ufg::MostDangerousLine(view.carrier, view.carrierId, picture.theirs, picture.own,
                                          view.ourGoal);
  const int next = ufg::NextDefender(picture.own, view, picture.danger, picture.next);
  picture.next = next >= 0 ? picture.own.man[next].id : -1;

  // Somebody has to be on the man with the ball. While the user's own man is far away - or behind
  // the ball - a team-mate closes him down, and leaves it to the user when he is there.
  if (!LeavesTackleToUser()) {
    picture.container = -1;
    return;
  }
  const Vector3 goalWay = (view.ourGoal - view.carrier).GetNormalized(Vector3(team->GetSide(), 0, 0));
  float user = 1000.f;
  for (int i = 0; i < picture.own.count; i++)
    if (picture.own.man[i].user) {
      const Vector3 off = picture.own.man[i].position - view.carrier;
      user = std::min(user, off.GetLength() + (off.GetDotProduct(goalWay) < -1.f ? 3.f : 0.f));
    }
  if (user < (picture.container >= 0 ? c.mateLetsGo : c.mateTakesOver)) {
    picture.container = -1;
    return;
  }
  int best = -1, held = -1;
  float bestCost = 1e9f, heldCost = 1e9f;
  for (int i = 0; i < picture.own.count; i++) {
    const ufg::PressMan& man = picture.own.man[i];
    if (man.keeper || man.user || man.rests)
      continue;
    const float cost = ufg::SwitchCost(man, view, picture.danger, false);
    if (man.id == picture.container) {
      held = i;
      heldCost = cost;
    }
    if (cost < bestCost) {
      bestCost = cost;
      best = i;
    }
  }
  if (held >= 0 && heldCost < bestCost + 1000.f * c.keepSecond)
    best = held;
  picture.container = best >= 0 ? picture.own.man[best].id : -1;
}

// A man who leaves his line opens a zone behind him; the other team runs into it.
void TeamAIController::AttackOpenedZone() {
  const unsigned long now = match->GetActualTime_ms();
  Vector3 zone;
  if (now % 100 != 0 || endApplyAttackingRun_ms > now || !teamHasPossession ||
      !match->GetTeam(1 - team->GetID())->GetController()->OpenedZone(zone))
    return;
  Player* carrier = team->GetDesignatedTeamPossessionPlayer();
  const float forward = float(-team->GetSide());
  // Only a zone ahead of the ball is worth a run.
  if (!carrier || (zone.coords[0] - carrier->GetPosition().coords[0]) * forward < 2.f)
    return;
  const float line = AI_GetOffsideLine(match, match->GetMentalImage(0), 1 - team->GetID());
  Player* runner = nullptr;
  float best = 2.2f;  // s
  for (const auto& p : team->GetAllPlayers()) {
    if (!p->IsActive() || p.get() == carrier || team->IsHumanControlled(p->GetID()) ||
        p->GetFormationEntry().role == e_PlayerRole_GK ||
        (p->GetPosition().coords[0] - line) * forward > -.3f)
      continue;
    const float time =
        ufg::RunnerTime(p->GetPosition(), p->GetMovement(), p->GetMaxVelocity(), zone);
    if (time < best) {
      best = time;
      runner = p.get();
    }
  }
  if (runner)
    ApplyAttackingRun(runner);
}

void TeamAIController::ApplyTeamPressure() {
  const unsigned long now = match->GetActualTime_ms();
  Player* previous = endApplyTeamPressure_ms > now ? teamPressurePlayer : nullptr;
  teamPressurePlayer = nullptr;
  endApplyTeamPressure_ms = now;
  Player* carrier = match->GetTeam(1 - team->GetID())->GetBestPossessionPlayer();
  if (!carrier || picture.carrier < 0 || (!previous && now < nextSecondMan_ms))
    return;
  // The first man: the user's own one, or whoever is on the ball for the computer.
  int first = picture.container;
  if (LeavesTackleToUser()) {
    for (int i = 0; first < 0 && i < picture.own.count; i++)
      if (picture.own.man[i].user)
        first = picture.own.man[i].id;
  } else if (Player* primary = team->GetDesignatedTeamPossessionPlayer())
    first = primary->GetID();
  const int second = ufg::SecondMan(
      picture.own, carrier->GetPosition().Get2D(), carrier->GetMovement().Get2D(), first,
      previous ? previous->GetID() : -1, picture.danger, Vector3(pitchHalfW * team->GetSide(), 0, 0));
  if (second < 0)
    return;
  // His man-marking stays as it is; the pressing is temporary (ElizaController looks at it).
  teamPressurePlayer = team->GetPlayer(picture.own.man[second].id);
  endApplyTeamPressure_ms = now + 500;
}

void TeamAIController::ApplyZonePressure() {
  const float pressureSetting =
      team->GetTeamData()->GetTactics().userProperties.GetReal("team_pressure", 0.5f);
  zonePressureActive = true;
  zonePressureEndTime_ms =
      match->GetActualTime_ms() + AITactics::GetZonePressureDuration_ms(pressureSetting);
  ApplyTeamPressure();
  nextZonePressureRefresh_ms = match->GetActualTime_ms() + 250;
}

void TeamAIController::ApplyKeeperRush() {
  endApplyKeeperRush_ms = match->GetActualTime_ms() + 300;
}

void TeamAIController::RequestPass(Player* target) {
  if (!target || target->GetTeam() != team || !target->IsActive() ||
      !team->IsHumanControlled(target->GetID()) || !team->HasPossession())
    return;

  passRequestTarget = target;
  passRequestExpires_ms = PassRequestExpiresAt(match->GetActualTime_ms());
}

Player* TeamAIController::ConsumePassRequest(Player* passer) {
  if (!passRequestTarget)
    return 0;

  if (IsPassRequestExpired(match->GetActualTime_ms(), passRequestExpires_ms) ||
      !passRequestTarget->IsActive() || !team->IsHumanControlled(passRequestTarget->GetID()) ||
      passRequestTarget == match->GetDesignatedPossessionPlayer()) {
    ClearPassRequest();
    return 0;
  }

  if (!passer || match->GetDesignatedPossessionPlayer() != passer)
    return nullptr;

  Player* target = passRequestTarget;
  ClearPassRequest();
  return target;
}

void TeamAIController::ClearPassRequest() {
  passRequestTarget = 0;
  passRequestExpires_ms = 0;
}

void TeamAIController::CalculateSituation() {
  teamHasPossession = team->HasPossession();
  teamHasUniquePossession = team->HasUniquePossession();
  oppTeamHasPossession = match->GetTeam(abs(team->GetID() - 1))->HasPossession();
  oppTeamHasUniquePossession = match->GetTeam(abs(team->GetID() - 1))->HasUniquePossession();
  teamHasBestPossession = match->GetBestPossessionTeamID() == team->GetID();
  teamPossessionAmount = team->GetTeamPossessionAmount();
  fadingTeamPossessionAmount = team->GetFadingTeamPossessionAmount();
  timeNeededToGetToBall = team->GetTimeNeededToGetToBall_ms();
  oppTimeNeededToGetToBall = match->GetTeam(abs(team->GetID() - 1))->GetTimeNeededToGetToBall_ms();
}

void TeamAIController::UpdateTactics() {
  const TeamTactics& teamTactics = team->GetTeamData()->GetTactics();
  TeamTactics& teamTacticsWritable = team->GetTeamData()->GetTacticsWritable();

  const Properties& userTacticsModifiers = teamTactics.userProperties;

  int goals = match->GetMatchData()->GetGoalCount(team->GetID());
  int oppGoals = match->GetMatchData()->GetGoalCount(abs(team->GetID() - 1));

  liveTeamTactics = baseTeamTactics;

  // when trailing, we need goals. when leading, defend lead
  // Weight 0.17 means a 3-goal deficit pushes AI to full aggression (was 0.25 = 2 goals).
  // This keeps the AI from panicking too early and produces more believable tactics when trailing.
  float goalFactor = clamp(0.5 + (oppGoals - goals) * 0.17f, 0.0f, 1.0f);
  // time still to play matters - get more desperate towards the end
  float timeFactor = 0.5f + 0.5f * clamp(match->GetMatchTime_ms() / 6300000.0f, 0.0f, 1.0f);
  // printf("timefactor: %f\n", timeFactor);

  float offenseBias = clamp(0.5f + (goalFactor - 0.5f) * (timeFactor * 1.0f), 0.0f, 1.0f);
  if (team->GetHumanGamerCount() == 0) {
    const float aiDiff = match->GetTeamDifficulty(team->GetID());
    // Scale CPU team aggressiveness and defensive compactness with difficulty:
    // Beginner leaves real passing lanes open and collapses slower; Expert holds a tight block.
    offenseBias = clamp(offenseBias + 0.22f * match->GetCpuProfile(team->GetID()).drive, 0.0f, 1.0f);
    const float defWidth = liveTeamTactics.GetReal("position_defense_width_factor", 0.5f);
    const float defMicro = liveTeamTactics.GetReal("position_defense_microfocus_strength", 0.5f);
    const float offDepth = liveTeamTactics.GetReal("position_offense_depth_factor", 0.5f);
    liveTeamTactics.Set("position_defense_width_factor",
                        clamp(defWidth + (1.0f - aiDiff) * 0.22f, 0.0f, 1.0f));
    liveTeamTactics.Set("position_defense_microfocus_strength",
                        clamp(defMicro * (0.45f + 0.55f * aiDiff), 0.0f, 1.0f));
    liveTeamTactics.Set("position_offense_depth_factor",
                        clamp(offDepth * (0.90f + 0.10f * aiDiff), 0.0f, 1.0f));
  }
  // todo: add off/def slider/tactics
  // if (team->GetHumanGamerCount() == 0) offenseBias = offenseBias * 0.8f + 0.2f; // let's assume
  // human gamers want more offensive play
  //                                     offenseBias = offenseBias * 0.8f + 0.2f; // let's assume AI
  //                                     gamers want more defensive play

  float possessionFactor = match->GetMatchData()->GetPossessionFactor_60seconds();
  float recentPossessionBias = 1.0f - fabs(possessionFactor - team->GetID());
  // if (team->GetID() == 0) printf("team 0 recentPossessionBias: %f (possessionFactor: %f)\n",
  // recentPossessionBias, possessionFactor); if (team->GetID() == 1) printf("team 1
  // recentPossessionBias: %f (possessionFactor: %f)\n", recentPossessionBias, possessionFactor);

  offensivenessBias = offenseBias * 0.5f + recentPossessionBias * 0.5f;
  // if (team->GetID() == 0) printf("T1 offensivenessBias: %f\n", offensivenessBias);
  // if (team->GetID() == 1) printf("T2 offensivenessBias: %f\n", offensivenessBias);

  // autoBias = clamp(fabs(offenseBias - 0.5f) * 2.0f, 0.0f, 1.0f); // don't use too much autobias
  // when things are calm (= offenseBias being around 0.5)

  const map_Properties* userMods = userTacticsModifiers.GetProperties();
  map_Properties::const_iterator iter = userMods->begin();
  while (iter != userMods->end()) {
    float multiplier = teamTacticsModMultipliers.GetReal(iter->first.c_str(), 0.0f);

    float userOffset = atof(iter->second.c_str());
    float offset = userOffset;

    // feed back to teamdata (todo: hasn't this system been effectively disabled? if so, delete it
    // to avoid confusion)
    // teamTacticsWritable.liveProperties.Set(iter->first.c_str(), offset);

    offset = (offset - 0.5f) * 2.0f * multiplier;

    float baseValue = baseTeamTactics.GetReal(iter->first.c_str(), -1.0f);
    // printf("value: %s\n", iter->first.c_str());
    if (baseValue >= 0.0f) {  // not all user mods from teamdata are used in this class (for
                              // example, individual settings like dribble stuff), ignore them
      liveTeamTactics.Set(iter->first.c_str(), clamp(baseValue + offset, 0.0f, 1.0f));
    }
    iter++;
  }
}

void TeamAIController::ForgetPlayer(Player* gone) {
  if (taker == gone)
    taker = nullptr;
  if (attackingRunPlayer == gone)
    attackingRunPlayer = nullptr;
  if (teamPressurePlayer == gone)
    teamPressurePlayer = nullptr;
  picture = PressPicture();
  if (forwardSupportPlayer == gone)
    forwardSupportPlayer = nullptr;
  if (passRequestTarget == gone)
    ClearPassRequest();
}

SetPieceParams TeamAIController::GetSetPieceParams(e_SetPiece setPiece) {
  return SetPieceConfig::Load(team->GetTeamData()->GetDatabaseID(), setPiece);
}

void TeamAIController::Reset() {
  taker = 0;

  setPieceType = e_SetPiece_None;

  offsideTrapX = 0;

  endApplyAttackingRun_ms = 0;
  attackingRunPlayer = 0;
  endApplyTeamPressure_ms = 0;
  teamPressurePlayer = 0;
  endApplyKeeperRush_ms = 0;

  ClearPassRequest();

  zonePressureActive = false;
  zonePressureEndTime_ms = 0;
  nextZonePressureRefresh_ms = 0;
  prevTeamHasPossession = false;
  picture = PressPicture();
  nextSecondMan_ms = 0;
  zoneOpen = false;

  teamHasPossession = false;
  teamHasUniquePossession = false;
  oppTeamHasPossession = false;
  oppTeamHasUniquePossession = false;
  teamHasBestPossession = false;
  teamPossessionAmount = 1.0f;
  fadingTeamPossessionAmount = 1.0f;
  timeNeededToGetToBall = 100;
  oppTimeNeededToGetToBall = 100;
}
