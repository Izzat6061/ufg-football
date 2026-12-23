// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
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


#include "../../mobiletraining.hpp"
#include "elizacontroller.hpp"
#include <cstdio>
#include <cstdlib>
#include "../../mobilevectors.hpp"
#include "../../mobilestates.hpp"
#include "../../../mobile_metrics.hpp"

#include <cmath>

#include "../../../main.hpp"
#include "../../AIsupport/AIfunctions.hpp"
#include "../../AIsupport/mentalimage.hpp"
#include "../../aitactics.hpp"
#include "../../playercontrolsettings.hpp"
#include "../humanoid/humanoid_utils.hpp"
#include "../playerofficial.hpp"
#include "strategies/offtheball/default_def.hpp"
#include "strategies/offtheball/default_mid.hpp"
#include "strategies/offtheball/default_off.hpp"
#include "strategies/offtheball/goalie_default.hpp"
#include "strategies/strategy.hpp"

ElizaController::ElizaController(Match* match) : PlayerController(match) {
  lastDesiredDirection = Vector3(0);
  lastDesiredVelocity = 0;
}

ElizaController::~ElizaController() {
  if (Verbose())
    printf("exiting elizacontroller.. ");
  if (defenseStrategy)
    delete defenseStrategy;
  if (midfieldStrategy)
    delete midfieldStrategy;
  if (offenseStrategy)
    delete offenseStrategy;
  if (goalieStrategy)
    delete goalieStrategy;
  if (Verbose())
    printf("done\n");
}

void ElizaController::RequestCommand(PlayerCommandQueue& commandQueue) {
  lastSwitchTimeDuration_ms = 0;
  lastSwitchTime_ms = 0;

  CastPlayer()->SetDesiredTimeToBall_ms(0);

  _CalculateSituation();

  _Preprocess();  // calculate some variables

  FormationEntry entry = CastPlayer()->GetDynamicFormationEntry();
  float mindSet = AI_GetMindSet(entry.role);

  // input

  Vector3 rawInputDirection = player->GetDirectionVec();
  float rawInputVelocityFloat = idleVelocity;
  Vector3 manualMovementDirection = player->GetDirectionVec();
  float manualMovementVelocityFloat = idleVelocity;

  bool manualMovement = false;
  bool extraHaste = false;

  // celebrate good times come on!

  if (!match->IsInPlay() && match->IsGoalScored()) {
    _AddCelebration(commandQueue);
    return;
  }

  // look at referee

  else if (!match->IsInPlay() && match->GetReferee()->GetBuffer().active == true &&
           match->GetReferee()->GetCardSequence().Active() &&
           match->GetReferee()->GetBuffer().stopTime < match->GetActualTime_ms() - 1000 &&
           match->GetReferee()->GetBuffer().prepareTime > match->GetActualTime_ms()) {
    // look at referee
    PlayerCommand command;
    command.desiredFunctionType = e_FunctionType_Movement;
    command.useDesiredMovement = true;
    command.useDesiredLookAt = true;
    command.desiredDirection = CastPlayer()->GetDirectionVec();
    assert(command.desiredDirection.coords[2] == 0.0f);
    command.desiredVelocityFloat = idleVelocity;
    command.desiredLookAt = match->GetOfficials()->GetReferee()->GetPosition();
    commandQueue.push_back(command);

    return;
  }

  // stand still

  else if (!match->IsInPlay()) {  // this whole if/then/else structure is ugly and unclear

    PlayerCommand command;
    command.desiredFunctionType = e_FunctionType_Movement;
    command.useDesiredMovement = true;
    if (match->GetBallRetainer() == player) {
      command.desiredDirection =
          (Vector3(0) - player->GetPosition()).GetNormalized(player->GetDirectionVec());
    } else {
      command.desiredDirection = player->GetDirectionVec();
    }
    command.desiredVelocityFloat = idleVelocity;
    if (!match->IsInSetPiece()) {
      command.desiredDirection =
          (player->GetDirectionVec() * 0.6f +
           (Vector3(0) - player->GetPosition()).GetNormalized(player->GetDirectionVec()) * 0.4f)
              .GetNormalized(player->GetDirectionVec());
      command.desiredVelocityFloat =
          ClampVelocity(player->GetFloatVelocity() * 0.95f - random(0.0f, 3.2f));
    }
    command.useDesiredLookAt = true;
    command.desiredLookAt =
        player->GetPosition() + (match->GetBall()->Predict(0).Get2D() - player->GetPosition())
                                        .GetNormalized(command.desiredDirection) *
                                    10.0f;
    commandQueue.push_back(command);

    return;
  }

  // set piece taking

  else if ((match->IsInSetPiece() && team->GetController()->GetPieceTaker() == player) ||
           match->GetBallRetainer() == player) {
#ifdef __ANDROID__
    // 2027.47: in the free-kick / penalty drill only the swipe takes the kick - the CPU never
    // strikes for the player (the ball "flew by itself" when the CPU still held the taker).
    if (match->IsInSetPiece() && ufg::training::UsesSwipeShooting() &&
        team->GetHumanGamerCount() > 0) {
      _SetPieceCommand(commandQueue);
      return;
    }
#endif
    PlayerCommand actionCommand;

    if (team->GetController()->GetSetPieceType() == e_SetPiece_Penalty) {
      actionCommand.desiredFunctionType = e_FunctionType_Shot;
      actionCommand.useDesiredMovement = false;
      actionCommand.useDesiredLookAt = false;
      actionCommand.touchInfo.desiredDirection =
          (Vector3(-team->GetSide() * pitchHalfW, random(-5, 5), 0) - CastPlayer()->GetPosition())
              .GetNormalized(Vector3(-team->GetSide(), 0, 0));
      actionCommand.touchInfo.desiredPower = random(0.4f, 1.0f);
      commandQueue.push_back(actionCommand);

    } else {
      actionCommand.desiredFunctionType = e_FunctionType_ShortPass;
      actionCommand.useDesiredMovement = false;
      actionCommand.useDesiredLookAt = false;
      actionCommand.touchInfo.inputDirection = player->GetDirectionVec();
      actionCommand.touchInfo.inputPower = 0.5f;
      actionCommand.touchInfo.autoDirectionBias = 1.0f;
      actionCommand.touchInfo.autoPowerBias = 1.0f;

      actionCommand.touchInfo.forcedTargetPlayer = 0;

      Vector3 desiredTargetPosition;
      bool doCommand = true;

      if (team->GetController()->GetSetPieceType() == e_SetPiece_GoalKick) {
        if (random(0.0f, 1.0f) > 0.4f && team->GetHumanGamerCount() == 0) {
          actionCommand.desiredFunctionType = e_FunctionType_HighPass;
          desiredTargetPosition = Vector3((pitchHalfW * -team->GetSide()) * 0.2f,
                                          random(-pitchHalfH, pitchHalfH), 0.0f);
        } else {
          actionCommand.desiredFunctionType = e_FunctionType_ShortPass;
          desiredTargetPosition = Vector3(player->GetPosition().coords[0] * 0.9f,
                                          random(-pitchHalfH, pitchHalfH), 0.0f);
        }

      } else if (team->GetController()->GetSetPieceType() == e_SetPiece_KickOff) {
        actionCommand.desiredFunctionType = e_FunctionType_ShortPass;
        desiredTargetPosition = player->GetPosition() + player->GetDirectionVec() * 1.0f;

      } else if (team->GetController()->GetSetPieceType() == e_SetPiece_FreeKick) {
        if (random(0.0f, 1.0f) > 0.5f) {
          actionCommand.desiredFunctionType = e_FunctionType_HighPass;
          desiredTargetPosition =
              Vector3(pitchHalfW * -team->GetSide(), random(-10.0f, 10.0f), 0.0f);
        } else {
          actionCommand.desiredFunctionType = e_FunctionType_ShortPass;
          desiredTargetPosition = player->GetPosition() +
                                  Vector3(-team->GetSide() * 10.0f, random(-10.0f, 10.0f), 0.0f);
        }

      } else if (team->GetController()->GetSetPieceType() == e_SetPiece_Corner) {
        if (random(0.0f, 1.0f) > 0.3f) {
          actionCommand.desiredFunctionType = e_FunctionType_HighPass;
          desiredTargetPosition =
              Vector3((pitchHalfW * -team->GetSide()) * (0.99f - random(0.0f, 0.12f)),
                      random(-10.0f, 10.0f), 0.0f);
        } else {
          actionCommand.desiredFunctionType = e_FunctionType_ShortPass;
          desiredTargetPosition = Vector3((pitchHalfW * -team->GetSide()) * 0.8f,
                                          player->GetPosition().coords[1] * 0.8f, 0.0f);
        }

      } else if (team->GetController()->GetSetPieceType() == e_SetPiece_ThrowIn) {
        actionCommand.desiredFunctionType = e_FunctionType_ShortPass;
        desiredTargetPosition = player->GetPosition();  // closest to player

      } else if (match->GetBallRetainer() == player) {  // keeper fetched ball, probably
        actionCommand.desiredFunctionType = e_FunctionType_HighPass;
        desiredTargetPosition =
            Vector3(pitchHalfW * team->GetSide(), random(-pitchHalfH, pitchHalfH), 0.0f);
        Player* targetPlayer =
            AI_GetClosestPlayer(team, desiredTargetPosition, false, CastPlayer());

        if (targetPlayer) {
          // check if this player is away from opponents, before throwing ball to him
          Player* closestOpp = AI_GetClosestPlayer(match->GetTeam(abs(team->GetID() - 1)),
                                                   targetPlayer->GetPosition(), false, 0);
          if (closestOpp) {
            if (((closestOpp->GetPosition() + closestOpp->GetMovement() * 0.1f) -
                 targetPlayer->GetPosition())
                        .GetLength() > 10.0f ||
                CastPlayer()->GetPossessionDuration_ms() >
                    4000) {  // last touch bias is maximum so he won't hold forever
              actionCommand.touchInfo.forcedTargetPlayer = targetPlayer;
            } else {
              doCommand = false;
            }
          }
        }
      }

      if (doCommand) {
        if (actionCommand.touchInfo.forcedTargetPlayer == 0)
          actionCommand.touchInfo.forcedTargetPlayer =
              AI_GetClosestPlayer(team, desiredTargetPosition, false, CastPlayer());
        AI_GetPass(CastPlayer(), actionCommand.desiredFunctionType,
                   actionCommand.touchInfo.inputDirection, actionCommand.touchInfo.inputPower,
                   actionCommand.touchInfo.autoDirectionBias, actionCommand.touchInfo.autoPowerBias,
                   actionCommand.touchInfo.desiredDirection, actionCommand.touchInfo.desiredPower,
                   actionCommand.touchInfo.targetPlayer,
                   actionCommand.touchInfo.forcedTargetPlayer);
        commandQueue.push_back(actionCommand);
      }
    }

    // remember, we are still in the 'set piece / ballretainer' if{}

    if (match->GetBallRetainer() != player) {  // must be set piece taker, then
      PlayerCommand command;
      command.desiredFunctionType = e_FunctionType_Movement;
      command.useDesiredMovement = true;
      command.useDesiredLookAt = true;

      AI_GetBallControlMovement(_mentalImage, CastPlayer(), player->GetDirectionVec(), walkVelocity,
                                command.desiredDirection, command.desiredVelocityFloat,
                                command.desiredLookAt);
      assert(command.desiredDirection.coords[2] == 0.0f);

      commandQueue.push_back(command);
      return;
    } else {  // must be ball retainer
      PlayerCommand command;
      command.desiredFunctionType = e_FunctionType_Movement;
      command.useDesiredMovement = true;
      command.desiredDirection =
          (actionCommand.touchInfo.desiredDirection.GetLength() > 0.0f)
              ? actionCommand.touchInfo.desiredDirection.Get2D().GetNormalized(
                    player->GetDirectionVec())
              : (Vector3(0) - player->GetPosition()).GetNormalized(player->GetDirectionVec());
      command.desiredVelocityFloat = idleVelocity;
      command.useDesiredLookAt = true;
      command.desiredLookAt = player->GetPosition() + command.desiredDirection * 10.0f;
      commandQueue.push_back(command);
      if (team->GetController()->GetSetPieceType() == e_SetPiece_ThrowIn) {
        // printf("elizacontroller throw in doCommand (green pilon == target)\n");
        // SetGreenDebugPilon(command.desiredLookAt);
      }
      return;
    }

  }

  // default strategies for defensively, midfielders and offensively positioned players

  else if (match->IsInPlay() && !match->IsInSetPiece() && match->GetBallRetainer() != player &&
           match->GetDesignatedPossessionPlayer() != player &&
           CastPlayer()->GetFormationEntry().role !=
               e_PlayerRole_GK) {  //(match->GetDesignatedPossessionPlayer() != player ||
                                   //(CastPlayer()->GetFormationEntry().role == e_PlayerRole_GK &&
                                   //! CastPlayer()->HasPossession()))) {
    if (CastPlayer()->GetFormationEntry().role == e_PlayerRole_LB ||
        CastPlayer()->GetFormationEntry().role == e_PlayerRole_CB ||
        CastPlayer()->GetFormationEntry().role == e_PlayerRole_RB) {
      _RequestTacticInput(defenseStrategy,rawInputDirection,rawInputVelocityFloat);
    } else if (CastPlayer()->GetFormationEntry().role == e_PlayerRole_DM ||
               CastPlayer()->GetFormationEntry().role == e_PlayerRole_LM ||
               CastPlayer()->GetFormationEntry().role == e_PlayerRole_CM ||
               CastPlayer()->GetFormationEntry().role == e_PlayerRole_RM ||
               CastPlayer()->GetFormationEntry().role == e_PlayerRole_AM) {
      _RequestTacticInput(midfieldStrategy,rawInputDirection,rawInputVelocityFloat);
    } else if (CastPlayer()->GetFormationEntry().role == e_PlayerRole_CF) {
      _RequestTacticInput(offenseStrategy,rawInputDirection,rawInputVelocityFloat);
    }

  }

  // dribble, pass, etcetera
  else if (match->IsInPlay() && !match->IsInSetPiece() &&
           match->GetDesignatedPossessionPlayer() == player &&
           (team->GetHumanGamerCount() == 0 ||
            UsesFullyManualPlayerSwitching(*GetConfiguration()) ||
            // UFG 2027 footballer career: the human only plays his own player, so an AI
            // team-mate on the ball must pass, dribble and shoot by himself (he used to stand
            // still waiting for a human switch that never comes).
            (team->GetLockedPlayerID() >= 0 && !team->IsHumanControlled(player->GetID()))) &&
           CastPlayer()->GetFormationEntry().role != e_PlayerRole_GK) {
    if (CastPlayer()->GetTimeNeededToGetToBall_ms() < 1000) {
      Player* passRequest = team->GetController()->ConsumePassRequest(CastPlayer());
      if (passRequest) {
        _AddPass(commandQueue, passRequest, e_FunctionType_ShortPass);
      } else {
        GetOnTheBallCommands(commandQueue, rawInputDirection, rawInputVelocityFloat);
      }
    }
    extraHaste = false;  // todo: extra haste when touch anim is queued?
  }

  else if (match->IsInPlay() && !match->IsInSetPiece() &&
           CastPlayer()->GetFormationEntry().role == e_PlayerRole_GK) {
    // keeper's mental image for deflections is near-instant; let's just call it premonition ;)
    const MentalImage* keeperMentalImage = _mentalImage;
    static_cast<GoalieDefaultStrategy*>(goalieStrategy)
        ->CalculateIfBallIsBoundForGoal(keeperMentalImage);
    bool boundForGoal = static_cast<GoalieDefaultStrategy*>(goalieStrategy)->IsBallBoundForGoal();
    if (boundForGoal)
      manualMovement = true;
    if (CastPlayer() != match->GetDesignatedPossessionPlayer())
      manualMovement = true;
    goalieStrategy->RequestInput(keeperMentalImage, manualMovementDirection,
                                 manualMovementVelocityFloat);

    // if (boundForGoal && hasUniquePossession) printf("has unique possession, so no deflect anims
    // (poss: %f)\n", possessionAmount);
    // 2027.26: a shot bound for goal always gets the save. With nobody else near the ball the
    // keeper "owned" it (unique possession, amount >= 3.4) and only walked to collect it - long
    // shots flew past a keeper who never dived.
    if (std::getenv("UFG_KEEPER_DEBUG") && boundForGoal) {
      static unsigned long lastTouch = ~0ul;
      Player* shooter = match->GetLastTouchPlayer();
      if (shooter && shooter->GetLastTouchTime_ms() != lastTouch) {
        lastTouch = shooter->GetLastTouchTime_ms();
        printf("[keeper] shot bound for goal: unique %d amount %.1f -> %s, ball %.1f m/s\n",
               hasUniquePossession ? 1 : 0, possessionAmount,
               hasUniquePossession && possessionAmount >= 3.4f ? "OLD RULE SKIPPED THE SAVE" : "save",
               match->GetBall()->GetMovement().GetLength());
      }
    }
    if (boundForGoal || !hasUniquePossession || possessionAmount < 3.4f) {
      bool onlyPickupAnims = false;
      if (!boundForGoal && possessionAmount > 1.3f)
        onlyPickupAnims = true;
      _KeeperDeflectCommand(commandQueue, onlyPickupAnims);
    }

    if (CastPlayer()->GetTimeNeededToGetToBall_ms() < 1000 &&
        match->GetDesignatedPossessionPlayer() == player) {
      Player* passRequest = team->GetController()->ConsumePassRequest(CastPlayer());
      if (passRequest) {
        _AddPass(commandQueue, passRequest, e_FunctionType_ShortPass);
      } else {
        GetOnTheBallCommands(commandQueue, rawInputDirection, rawInputVelocityFloat);
      }
    }
  }

  bool forceMagnet = false;

  // team pressure
  float ballDistance =
      _mentalImage->GetBallPrediction(0).Get2D().GetDistance(player->GetPosition());
  if (match->IsInPlay() && !match->IsInSetPiece() &&
      ((team->GetController()->GetEndApplyTeamPressure_ms() > match->GetActualTime_ms() && team->GetController()
                                                                                                   ->GetTeamPressurePlayer() ==
                                                                                               player) /*|| (player == team->GetDesignatedTeamPossessionPlayer() && ballDistance < 8.0f && CastPlayer()->GetManMarkingID() == -1) */) &&
      !teamHasBestPossession && match->GetDesignatedPossessionPlayer() != player &&
      CastPlayer()->GetFormationEntry().role != e_PlayerRole_GK) {
    forceMagnet = true;
  }

  _SetInput(rawInputDirection, rawInputVelocityFloat);
  if (rawInputDirection.GetLength() != 0)
    lastDesiredDirection = rawInputDirection;
  else
    lastDesiredDirection = player->GetDirectionVec();
  lastDesiredVelocity = rawInputVelocityFloat;

  // 2027.60: the user's team-mates do not play at a ball that lies at an opponent's feet.
  const bool leavesTackle = team->GetController()->LeavesTackleToUser();
  if (match->IsInPlay() && !match->IsInSetPiece() &&
      !(leavesTackle && AI_BallAtOpponentsFeet(match, team->GetID()))) {
    // ball control?
    _BallControlCommand(commandQueue, false, false,
                        false);  // last param true == enable sticky run direction.

    // trap?
    _TrapCommand(commandQueue);

    // interfere?
    bool byAnyMeans = false;
    _InterfereCommand(commandQueue, byAnyMeans);

    // sliding?
    _SlidingCommand(commandQueue);
  }

  // movement
  if (!manualMovement && match->IsInPlay() && !match->IsInSetPiece() && _PressCommand(commandQueue))
    return;
  if (!manualMovement && match->IsInPlay() && !match->IsInSetPiece()) {
    // After his turn as the second man he goes back to his place, and not at a trot.
    const bool goesBack = CastPlayer()->GetPressClock().Resting(match->GetActualTime_ms());
    if (goesBack && inputVelocityFloat > dribbleVelocity)
      inputVelocityFloat = std::max(inputVelocityFloat, sprintVelocity * .8f);
    Player* opp = match->GetTeam(abs(team->GetID() - 1))->GetDesignatedTeamPossessionPlayer();

    if (CastPlayer() != match->GetDesignatedPossessionPlayer()) {
      float mindSet = AI_GetMindSet(CastPlayer()->GetDynamicFormationEntry().role);
      float huntDistanceThreshold = 10.0f + (1.0f - mindSet) * 10.0f;  // 10 + .. * 10
      huntDistanceThreshold *= 0.5f * CastPlayer()->GetFatigueFactorInv() +
                               0.5f * (1.0f - NormalizedClamp(CastPlayer()->GetAverageVelocity(10),
                                                              idleVelocity, sprintVelocity));
      // 2027.55: the level is the opponent's; a human's own team-mates always defend at their best.
      if (team->GetHumanGamerCount() == 0)
        huntDistanceThreshold *= GetMatch()->GetCpuProfile(team->GetID()).hunt;

      if (forceMagnet) {
        // make sure the movement command magnets get the best input (which is then used as 'hint'
        // for the 'toball' functions)

        inputDirection = Vector3(team->GetSide() * pitchHalfW, 0, 0) - CastPlayer()->GetPosition();
        inputVelocityFloat = idleVelocity;
        inputDirection.Normalize(CastPlayer()->GetDirectionVec());

      } else if (!teamHasBestPossession && !goesBack && !leavesTackle &&
                 CastPlayer()->GetManMarkingID() == -1 &&
                 ((opp->GetPosition() + opp->GetMovement() * 0.12f) -
                  (CastPlayer()->GetPosition() + CastPlayer()->GetMovement() * 0.04f))
                         .GetLength() < huntDistanceThreshold) {  // defend player

        if (player == team->GetDesignatedTeamPossessionPlayer() && possessionAmount > 0.8f) {
          forceMagnet = true;  // don't give up battles too easily
          extraHaste = true;
        }

        // or, defend an opponent, if we don't have anything better to do anyway

        Player* opp = match->GetTeam(abs(team->GetID() - 1))->GetDesignatedTeamPossessionPlayer();

        // Restore the native two-player hunt; no extra mobile bot dogpile.
        int huntingPlayersNum = 2;  // includes players with man marking id
        std::vector<Player*> closestPlayers;
        AI_GetClosestPlayers(team, opp->GetPosition() + opp->GetMovement() * 0.1f, false,
                             closestPlayers, huntingPlayersNum);
        bool close = false;
        for (unsigned int i = 0; i < closestPlayers.size(); i++) {
          if (closestPlayers.at(i) == player) {
            close = true;
            break;
          }
        }

        if (close) {
          /*
          // 'easy off' method
          Vector3 defendPosition_easy = CastPlayer()->GetPosition();
          AddDefensiveComponent(defendPosition_easy, 1.0f, opp->GetID());
          inputDirection = (defendPosition -
          CastPlayer()->GetPosition()).GetNormalized(inputDirection); inputVelocityFloat =
          clamp((defendPosition - CastPlayer()->GetPosition()).GetLength() *
          distanceToVelocityMultiplier, 0.0f, sprintVelocity);
          //forceMagnet = true; // more aggressive!
          */

          // more 'hunting' method
          Vector3 defendPosition = GetDefendPosition(opp);
          if (NeedDefendingMovement(team->GetSide(), player->GetPosition(), defendPosition)) {
            inputDirection =
                (defendPosition - CastPlayer()->GetPosition()).GetNormalized(inputDirection);
            inputVelocityFloat = clamp((defendPosition - CastPlayer()->GetPosition()).GetLength() *
                                           distanceToVelocityMultiplier,
                                       0.0f, sprintVelocity);
            forceMagnet = true;  // more aggressive!
          }

        }  // close

      }  // else (!forceMagnet)

    }  // !designated

    inputVelocityFloat = RangeVelocity(inputVelocityFloat);  // emulate controller quantization

    _MovementCommand(commandQueue, forceMagnet, extraHaste);

  } else {  // keeper?

    PlayerCommand command;
    command.desiredFunctionType = e_FunctionType_Movement;
    command.useDesiredMovement = true;
    command.desiredDirection = manualMovementDirection;
    assert(command.desiredDirection.coords[2] == 0.0f);
    command.desiredVelocityFloat = manualMovementVelocityFloat;
    command.useDesiredLookAt = true;
    command.desiredLookAt =
        player->GetPosition() +
        (_mentalImage->GetBallPrediction(40).Get2D() - player->GetPosition()).GetNormalized(0) *
            10.0f;
    commandQueue.push_back(command);
  }
}

void ElizaController::Process() {
  PlayerController::Process();
  _UpdateMobileTactics();
}

bool ElizaController::_PressCommand(PlayerCommandQueue& commandQueue) {
  auto* controller = team->GetController();
  const auto& picture = controller->GetPressPicture();
  if (picture.carrier < 0 || CastPlayer()->GetFormationEntry().role == e_PlayerRole_GK)
    return false;
  const bool second = controller->GetTeamPressurePlayer() == player &&
                      controller->GetEndApplyTeamPressure_ms() > match->GetActualTime_ms();
  const bool first = !second && picture.container == player->GetID();
  Player* carrier = AI_BallAtOpponentsFeet(match, team->GetID());
  if ((!first && !second) || !carrier || carrier->GetID() != picture.carrier)
    return false;
  const Vector3 ball = carrier->GetPosition().Get2D(), run = carrier->GetMovement().Get2D();
  const Vector3 self = player->GetPosition().Get2D();
  const Vector3 goal(pitchHalfW * team->GetSide(), 0, 0);
  Vector3 spot;
  if (second) {
    Player* other = team->GetPlayer(picture.container);
    for (int i = 0; !other && i < picture.own.count; i++)
      if (picture.own.man[i].user)
        other = team->GetPlayer(picture.own.man[i].id);
    if (!other)
      other = team->GetDesignatedTeamPossessionPlayer();
    // The computer's second man covers; he goes in himself when the first one has been beaten.
    if (!controller->LeavesTackleToUser() && other && other != player &&
        (ball - self).GetLength() + 1.f < (ball - other->GetPosition().Get2D()).GetLength())
      return false;
    spot = ufg::CoverSpot(ball, self, other && other != player ? other->GetPosition() : goal,
                          picture.danger, goal);
  } else
    spot = ufg::ContainSpot(ball, run, picture.danger, goal);
  const ufg::PressMove move =
      ufg::MoveToSpot(self, spot, run, player->GetDirectionVec(), CastPlayer()->GetMaxVelocity());
  PlayerCommand command;
  command.desiredFunctionType = e_FunctionType_Movement;
  command.useDesiredMovement = true;
  command.desiredDirection = move.direction;
  command.desiredVelocityFloat = move.velocity;
  command.useDesiredLookAt = true;
  // Far away he looks where he runs, near him he watches the ball.
  command.desiredLookAt = move.distance > 7.f ? self + move.direction * 10.f
                                              : match->GetBall()->Predict(40).Get2D();
  commandQueue.push_back(command);
  lastDesiredDirection = move.direction;
  lastDesiredVelocity = move.velocity;
  return true;
}

Player* ElizaController::_MobileHelperCarrier(){
  if(!match->IsInPlay()||match->IsInSetPiece()||match->GetPause()||
      team->GetController()->GetTeamPressurePlayer()!=player||
      team->GetController()->GetEndApplyTeamPressure_ms()<=match->GetActualTime_ms())return nullptr;
  bool touch=false;for(auto* gamer:team->GetHumanGamers())if(gamer->GetHIDevice()->GetDeviceType()==e_HIDeviceType_Touch)touch=true;
  if(!touch)return nullptr;
  Player* carrier=match->GetDesignatedPossessionPlayer();
  return carrier&&carrier->IsActive()&&carrier->GetTeamID()!=team->GetID()&&carrier->HasPossession()&&
      match->GetBall()->Predict(0).coords[2]<2.2f?carrier:nullptr;
}

void ElizaController::_RequestTacticInput(Strategy* strategy,Vector3& direction,float& velocity){
  if(mobileTacticsEnabled&&mobileTactics.valid&&!mobileTacticRefresh){
    velocity=mobileTactics.filtered.GetLength();direction=mobileTactics.filtered.GetNormalized(player->GetDirectionVec());return;
  }
  ufg::metrics::Scope timing(ufg::metrics::Tactics);
  strategy->RequestInput(_mentalImage,direction,velocity);
  if(mobileTacticsEnabled){mobileTactics.Store(match->GetActualTime_ms(),direction*velocity);mobileTacticRefresh=false;}
}

void ElizaController::_UpdateMobileTactics(){
  mobileTacticsEnabled=false;
#ifdef __ANDROID__
  if(!player||!match->IsInPlay()||match->IsInSetPiece()||match->GetPause()||
      player->GetExternalController()||CastPlayer()->GetFormationEntry().role==e_PlayerRole_GK){mobileTactics.Clear();return;}
  Player* carrier=match->GetDesignatedPossessionPlayer();
  if(!carrier){mobileTactics.Clear();return;}
  const auto ball=match->GetBall()->Predict(0);const float distance=(player->GetPosition()-ball).Get2D().GetSquaredLength();
  bool urgent=player==carrier||CastPlayer()->HasPossession()||team->GetMobileIncomingPlayer()==player||
      team->GetDesignatedTeamPossessionPlayer()==player||_MobileHelperCarrier()||distance<64.f||
      team->GetController()->GetPressPicture().container==player->GetID();
  if(carrier->GetTeamID()!=team->GetID()){
    unsigned closer=0;for(const auto& p:team->GetAllPlayers())if(p->IsActive()&&p.get()!=player&&
        (p->GetPosition()-ball).Get2D().GetSquaredLength()<distance)++closer;
    urgent|=closer<2;
  }
  if(urgent){mobileTactics.Clear();return;}
  const auto role=CastPlayer()->GetFormationEntry().role;
  const int context=carrier->GetTeamID();
  if(context!=mobileTacticPossession||int(role)!=mobileTacticRole){mobileTactics.Clear();mobileTacticPossession=context;mobileTacticRole=int(role);}
  const auto now=match->GetActualTime_ms();mobileTacticsEnabled=true;
  // Only authorize work here. Actual strategy runs remain demand-driven by
  // the native command requester: never increase 2 Hz far-player work to 17 Hz.
  mobileTacticRefresh|=mobileTactics.Due(now,unsigned(player->GetID()));
  mobileTactics.Step(now);
#endif
}

Vector3 ElizaController::GetDirection() {
  return lastDesiredDirection;
}

float ElizaController::GetFloatVelocity() {
  return lastDesiredVelocity;
}

void ElizaController::LoadStrategies() {
  defenseStrategy = new DefaultDefenseStrategy(this);
  midfieldStrategy = new DefaultMidfieldStrategy(this);
  offenseStrategy = new DefaultOffenseStrategy(this);
  goalieStrategy = new GoalieDefaultStrategy(this);
}

bool PreRatingSortFunc(const PreRating& a, const PreRating& b) {
  return a.totalRating > b.totalRating;
}

bool SortPlayersDeepestFirst(Player* a, Player* b) {
  return a->GetPosition().coords[0] * a->GetTeam()->GetSide() <
         b->GetPosition().coords[0] * b->GetTeam()->GetSide();
}

float ElizaController::GetLazyVelocity(float desiredVelocityFloat) {
  // input is unclamped! use large values (less lazy, apparently we are more off-position)
  float adaptedDesiredVelocityFloat = desiredVelocityFloat;
  // don't use full overflow though
  if (adaptedDesiredVelocityFloat > sprintVelocity)
    adaptedDesiredVelocityFloat =
        sprintVelocity + (adaptedDesiredVelocityFloat - sprintVelocity) * 0.1f;

  // PES 5/6: players hold position more when far from the ball — no frantic running everywhere.
  // Tighter start distance (18→20) so midfield shape is maintained more naturally.
  float startLazinessDistance = 18.0f * (CastPlayer()->GetFatigueFactorInv() * 0.8f + 0.2f);
  float endLazinessDistance = 55.0f * (CastPlayer()->GetFatigueFactorInv() * 0.5f + 0.5f);

  Player* oppPossPlayer =
      match->GetTeam(abs(team->GetID() - 1))->GetDesignatedTeamPossessionPlayer();
  Vector3 oppPos = oppPossPlayer ? oppPossPlayer->GetPosition()
                                 : match->GetBall()->Predict(100);
  float actionDistance = (player->GetPosition() - oppPos).GetLength();
  float teamPossession = clamp(GetFadingTeamPossessionAmount() - 0.5f, 0.0f, 1.0f);
  float mindSet = AI_GetMindSet(CastPlayer()->GetDynamicFormationEntry().role);

  // if mindSet is high (offensive), be lazy when teamPossession is low. and the other way round for
  // defenders. (midfielders are always half-lazy by role this way; pow() them a bit if this is
  // undesired; this will of course wear them out more than backs and strikers)
  float lazinessByRole = mindSet + teamPossession * (1.0f - mindSet * 2.0f);
  float lazinessByPosition =
      NormalizedClamp(actionDistance, startLazinessDistance, endLazinessDistance);

  float lazyFactor = lazinessByPosition * (0.5f + lazinessByRole * 0.5f);
  float resultingVelocityFloat = adaptedDesiredVelocityFloat * (1.0f - lazyFactor);

  bool clampToDribble = false;
  if (desiredVelocityFloat >= dribbleVelocity)
    clampToDribble =
        true;  // no standing still when initially undesired; it would get us further and further
               // away from our desired position *edit: no longer true with the unclamped input
  if (clampToDribble && resultingVelocityFloat < dribbleVelocity)
    resultingVelocityFloat = dribbleVelocity;

  // short term fatigue/work rate shortage ;)
  // does not heed dribble clamp above, as to simulate players having to stop to catch their breath
  float breathLeftFactor =
      1.0f - NormalizedClamp(CastPlayer()->GetAverageVelocity(10), idleVelocity, sprintVelocity);
  float workRate = CastPlayer()->GetStat("mental_workrate");
  breathLeftFactor = std::pow(breathLeftFactor, 0.8f - workRate * 0.2f);
  breathLeftFactor =
      clamp(breathLeftFactor * 1.2f, 0.0f, 1.0f);  // make sure beginning of sprint is full speed
  breathLeftFactor = breathLeftFactor * lazyFactor +
                     1.0f * (1.0f - lazyFactor);  // sometimes, we really need to force it
  resultingVelocityFloat = std::min(resultingVelocityFloat, sprintVelocity * breathLeftFactor);

  return resultingVelocityFloat;
}

Vector3 ElizaController::GetSupportPosition(const MentalImage* mentalImage,
                                            const Vector3& basePosition) {
  float offenseWeight =
      0.8f + (AI_GetMindSet(CastPlayer()->GetDynamicFormationEntry().role)) *
                 clamp((GetFadingTeamPossessionAmount() - 0.5f) * 2.0f, 0.0f, 1.0f);
  float distanceWeight = 1.0f;
  float passWeight = 0.8f;
  float movementWeight = 1.5f;
  // PES 5/6: formation discipline — players further from the ball weight their
  // formation position more heavily, maintaining team shape under possession.
  float formationWeight =
      1.8f +
      clamp(
          (CastPlayer()->GetPosition() - mentalImage->GetBallPrediction(100).Get2D()).GetLength() /
              28.0f,
          0.0, 1.2f);
  float offsideWeight = 10.0f;

  Vector3 playerPos = player->GetPosition() + player->GetMovement() * 0.1f;  // + physics slowness

  // get closest opponents

  std::vector<Player*> opponents;
  std::vector<PlayerImage> opponentImages;
  AI_GetClosestPlayers(match->GetTeam(abs(team->GetID() - 1)), playerPos, false, opponents, 4);
  for (unsigned int i = 0; i < opponents.size(); i++) {
    PlayerImage oppImage = mentalImage->GetPlayerImage(opponents.at(i)->GetID());
    oppImage.position += oppImage.movement * 0.15f;
    opponentImages.push_back(oppImage);
  }

  // add candidate positions

  std::vector<Vector3> candidatePositions;
  candidatePositions.push_back(playerPos);
  float step = (2 * pi) / 12.0f;
  Vector3 pos;
  for (float rad = 0; rad < 2 * pi; rad += step) {
    pos.coords[0] = cos(rad);
    pos.coords[1] = sin(rad);
    candidatePositions.push_back(playerPos + pos * dribbleVelocity);
    candidatePositions.push_back(playerPos + pos * walkVelocity);
    candidatePositions.push_back(playerPos + pos * sprintVelocity);
  }

  // rate candidates

  Vector3 goalPos = Vector3(-team->GetSide() * pitchHalfW, playerPos.coords[1] * 0.8f,
                            0);  // y element is because goal is wider than 0
  float goalDistance = fabs((goalPos - playerPos).GetLength() - 5.0f);  // and not all too close
  float ballDistance = (playerPos - mentalImage->GetBallPrediction(100).Get2D()).GetLength();
  float formationDistance = (basePosition - playerPos).GetLength();
  float offside = AI_GetOffsideLine(match, mentalImage, abs(team->GetID() - 1));

  float passRating;  // are opponents blocking pass space to this position?

  float bestRating = 0;
  int bestCandidate = 0;

  std::vector<PreRating> preRatings;

  for (unsigned int i = 0; i < candidatePositions.size(); i++) {
    if (fabs(candidatePositions.at(i).coords[0]) < pitchHalfW &&
        fabs(candidatePositions.at(i).coords[1]) < pitchHalfH) {
      PreRating preRating;
      preRating.candidateID = i;

      // offense rating
      preRating.offenseRating =
          clamp((goalDistance - fabs((goalPos - candidatePositions.at(i)).GetLength() - 5.0)) /
                        sprintVelocity * 0.5 +
                    0.5,
                0.0, 1.0);

      // distance rating
      float candidateBallDistance =
          (candidatePositions.at(i) - mentalImage->GetBallPrediction(100).Get2D()).GetLength();
      float desiredBallDistance = 10.0f;
      // too close is bad as well..
      if (candidateBallDistance < desiredBallDistance)
        candidateBallDistance =
            desiredBallDistance + fabs(candidateBallDistance - desiredBallDistance);
      float candidateBallVsBallDistance = (ballDistance - candidateBallDistance);

      preRating.distanceRating =
          clamp((candidateBallVsBallDistance / sprintVelocity) * 0.5f + 0.5f, 0.0f, 1.0f);

      // movement rating
      preRating.movementRating =
          1.0 - clamp((player->GetMovement() - (candidatePositions.at(i) - playerPos)).GetLength() /
                          (2 * sprintVelocity),
                      0.0, 1.0);

      // formation rating
      preRating.formationRating =
          clamp(((formationDistance - (basePosition - candidatePositions.at(i)).GetLength()) /
                 sprintVelocity) *
                        0.5 +
                    0.5,
                0.0, 1.0);

      // offside rating
      bool isOffside = false;
      if (candidatePositions.at(i).coords[0] * -team->GetSide() >= offside * -team->GetSide())
        isOffside = true;
      preRating.offsideRating = isOffside ? 0.0 : 1.0;

      preRating.totalRating =
          preRating.offenseRating * offenseWeight + preRating.distanceRating * distanceWeight +
          preRating.movementRating * movementWeight + preRating.formationRating * formationWeight +
          preRating.offsideRating * offsideWeight;

      // small bonus for 'current position'
      if (i == 0)
        preRating.totalRating += 0.1f;

      preRatings.push_back(preRating);
    }
  }

  std::sort(preRatings.begin(), preRatings.end(), PreRatingSortFunc);

  for (unsigned int i = 0; i < preRatings.size() / 3; i++) {
    const PreRating& preRating = preRatings.at(i);
    int candidateID = preRating.candidateID;

    // pass rating
    passRating = 1.0;
    Vector3 checkPosition =
        candidatePositions.at(candidateID) +
        (mentalImage->GetBallPrediction(240).Get2D() - candidatePositions.at(candidateID))
                .GetNormalized(0) *
            2.0f;
    for (unsigned int o = 0; o < opponentImages.size(); o++) {
      float oppDist =
          pow(clamp((opponentImages.at(o).position - checkPosition).GetLength() / 8.0f, 0.0f, 1.0f),
              1.2f);  // 0 .. 1 == worst, best
      if (oppDist < passRating)
        passRating = oppDist;
    }

    // total rating
    float totalRating = preRating.totalRating + passRating * passWeight;
    if (totalRating > bestRating) {
      bestRating = totalRating;
      bestCandidate = candidateID;
    }
  }

  Vector3 result = candidatePositions.at(bestCandidate);

  return result;
}

Vector3 ElizaController::GetSupportPosition_ForceField(const MentalImage* mentalImage,
                                                       const Vector3& basePosition, bool makeRun) {
  Player* designatedPlayer = team->GetDesignatedTeamPossessionPlayer();
  if (!designatedPlayer)
    return basePosition;

  Vector3 currentPos = player->GetPosition() + CastPlayer()->GetMovement() * 0.1f;  // basePosition;
  Vector3 mainManPos = designatedPlayer->GetPosition() + designatedPlayer->GetMovement() * 0.1f;

  std::vector<ForceSpot> forceField;

  // support position

  float dynamicMindSet = AI_GetMindSet(CastPlayer()->GetDynamicFormationEntry().role);
  float ballDistance = (match->GetBall()->Predict(250).Get2D() - player->GetPosition()).GetLength();
  float ballDistanceX =
      fabs(match->GetBall()->Predict(250).coords[0] - player->GetPosition().coords[0]);

  bool forceNoOffside = true;

  float basePositionWeight = 0.7f;
  float overallWeight = 1.0f;
  float opponentRepelWeight = 0.3f * overallWeight;
  float teammateRepelWeight = 0.4f * overallWeight;
  float ballRepelWeight = 1.0f * overallWeight;
  float runWeight = 1.0f * overallWeight;
  float flockToPossessionPlayerWeight = 0.45f * overallWeight;

  const float webScale = AITactics::GetSupportWebScale(
      team->GetTeamData()->GetTactics().userProperties.GetReal("support_distance", 0.5f));

  switch (CastPlayer()->GetDynamicFormationEntry().role) {
    case e_PlayerRole_CB:
    case e_PlayerRole_LB:
    case e_PlayerRole_RB:
      opponentRepelWeight *= 2.2f;
      break;
    case e_PlayerRole_DM:
      opponentRepelWeight *= 2.0f;
      break;
    case e_PlayerRole_CM:
    case e_PlayerRole_LM:
    case e_PlayerRole_RM:
      opponentRepelWeight *= 1.6f;
      break;
    case e_PlayerRole_AM:
      opponentRepelWeight *= 1.2f;
      break;
    case e_PlayerRole_CF:
      opponentRepelWeight *= 1.0f;
      break;
    default:
      break;
  }

  float offsideX = AI_GetOffsideLine(match, _mentalImage, abs(team->GetID() - 1), 240);
  float adaptedMakeRun = makeRun;

  // actual base position
  {
    ForceSpot spot;
    spot.origin = basePosition;

    // let left and right flank flow forwards and backwards every period_sec seconds, for some
    // dynamics except for one close player, who should always run forward for support
    Player* forwardSupportPlayer = team->GetController()->GetForwardSupportPlayer();
    if (player == forwardSupportPlayer) {
      spot.origin.coords[0] += -team->GetSide() * (0.3f + 0.7f * dynamicMindSet) * 12.0f;
    } else {
      /* sine version
      float amount = 8.0f;//14.0f;//8.0f;
      float period_sec = 7.0f;
      float phase_offset = NormalizedClamp(currentPos.coords[1], -pitchHalfH, pitchHalfH);
      amount *= sin(match->GetActualTime_ms() * 0.001f * ((1.0f / period_sec) * 2.0f * pi) +
      (phase_offset * 2.0f * pi)) * 0.5f + 0.5f; float delta = -team->GetSide() *
      curve(dynamicMindSet, 0.5f) * (1.0f - pow(NormalizedClamp(ballDistanceX, 1.0f, 30.0f), 1.5f))
      * amount; // offensive crew spot.origin.coords[0] += delta;
      */
      // lane version
      float amount = 22.0f;
      float laneY = -signSide(mainManPos.coords[1]) * 8.0f;
      amount *=
          curve(1.0f - NormalizedClamp(fabs(laneY - currentPos.coords[1]), 0.0f, 30.0f), 1.0f);
      float delta = -team->GetSide() * std::pow(dynamicMindSet, 1.5f) * amount;
      spot.origin.coords[0] += delta;
    }

    spot.magnetType = e_MagnetType_Attract;
    spot.decayType = e_DecayType_Constant;
    spot.power = 1.0f * basePositionWeight;
    // the farther away from this position, the more we are attracted to it
    spot.power *=
        0.3f + 0.7f * NormalizedClamp((spot.origin - currentPos).GetLength(), 0.0f, 20.0f);
    forceField.push_back(spot);
  }

  if (adaptedMakeRun) {
    ForceSpot spot;
    spot.origin =
        Vector3(-team->GetSide() * pitchHalfW, currentPos.coords[1] * 0.5f,
                0.0f);  // player->GetDirectionVec() * 100.0f;// / distanceToVelocityMultiplier;
    spot.magnetType = e_MagnetType_Attract;
    spot.decayType = e_DecayType_Constant;
    spot.power = 2.0f * runWeight;
    forceField.push_back(spot);
  }

  // stay away from opponents
  std::vector<Player*> opponents;
  AI_GetClosestPlayers(match->GetTeam(abs(team->GetID() - 1)),
                       mainManPos * 0.3f + currentPos * 0.7f, false, opponents, 3);
  for (unsigned int i = 0; i < opponents.size(); i++) {
    const PlayerImage& oppImg = mentalImage->GetPlayerImage(opponents.at(i)->GetID());
    ForceSpot spot;
    Vector3 oppPos = oppImg.position + oppImg.movement * 0.1f;
    spot.origin =
        oppPos + (oppPos - mainManPos).GetNormalized(0) *
                     2.0f;  // anti-magnet behind opponent, because the pass-way must be cleared
    spot.magnetType = e_MagnetType_Repel;
    spot.decayType = e_DecayType_Variable;
    spot.power = 1.0f * opponentRepelWeight;
    spot.scale = 5.0f;
    if (adaptedMakeRun) {
      spot.scale = 2.0f;
      spot.power *= 0.5f;
    }
    spot.exp = 0.7f;
    forceField.push_back(spot);
  }

  // stay away from teammates
  if (team->GetFadingTeamPossessionAmount() >= 1.02f) {
    std::vector<Player*> players;
    AI_GetClosestPlayers(team, currentPos, false, players, 6);
    for (unsigned int i = 0; i < players.size(); i++) {
      if (players.at(i) != CastPlayer()) {
        const PlayerImage& mateImg = mentalImage->GetPlayerImage(players.at(i)->GetID());
        ForceSpot spot;
        spot.origin = mateImg.position + mateImg.movement * 0.1f;
        spot.magnetType = e_MagnetType_Repel;
        spot.decayType = e_DecayType_Variable;
        spot.power = 1.0f * teammateRepelWeight;
        spot.scale = 14.0f * webScale;
        spot.exp = 1.0f;
        forceField.push_back(spot);
      }
    }
  }

  // stay away from ball (to not get in the way of passes and possessionplayer)
  if (CastPlayer() != designatedPlayer && team->GetFadingTeamPossessionAmount() >= 1.06f) {
    ForceSpot spot;
    spot.magnetType = e_MagnetType_Repel;
    spot.decayType = e_DecayType_Variable;
    spot.power = 1.0f * ballRepelWeight;
    spot.scale = 2.0f;
    spot.exp = 0.5f;
    spot.origin = mentalImage->GetBallPrediction(200).Get2D();
    forceField.push_back(spot);
    spot.origin = mentalImage->GetBallPrediction(350).Get2D();
    forceField.push_back(spot);
    spot.origin = mentalImage->GetBallPrediction(500).Get2D();
    forceField.push_back(spot);
    spot.origin = mentalImage->GetBallPrediction(650).Get2D();
    forceField.push_back(spot);
  }

  if (CastPlayer() != designatedPlayer) {
    // attract to teammate in possession
    {
      ForceSpot spot;
      spot.origin = mainManPos;
      spot.magnetType = e_MagnetType_Attract;
      spot.decayType = e_DecayType_Variable;
      spot.power = 1.0f * flockToPossessionPlayerWeight;
      spot.scale = 28.0f * webScale;
      spot.exp = 1.0f;
      forceField.push_back(spot);
    }

    // ..yet not too close
    {
      ForceSpot spot;
      spot.origin = mainManPos;
      spot.magnetType = e_MagnetType_Repel;
      spot.decayType = e_DecayType_Variable;
      spot.power = 1.0f * flockToPossessionPlayerWeight;
      spot.scale = 16.0f * webScale;
      spot.exp = 1.0f;
      forceField.push_back(spot);
    }
  }

  Vector3 forceFieldPosition =
      currentPos + AI_GetForceFieldMovement(forceField, currentPos, 7);  // 8);

  float margin = 0.08f;
  if (forceNoOffside)
    if (forceFieldPosition.coords[0] * -team->GetSide() > (offsideX * -team->GetSide()) - margin)
      forceFieldPosition.coords[0] = offsideX - (margin * -team->GetSide());

  forceFieldPosition.coords[0] = clamp(forceFieldPosition.coords[0], -pitchHalfW, pitchHalfW);
  forceFieldPosition.coords[1] = clamp(forceFieldPosition.coords[1], -pitchHalfH, pitchHalfH);

  return forceFieldPosition;
}

void ElizaController::Reset() {
  mobileTactics.Clear();mobileTacticsEnabled=false;mobileTacticPossession=mobileTacticRole=-1;
  lastDesiredDirection = Vector3(0);
  lastDesiredVelocity = 0;
}

void ElizaController::GetOnTheBallCommands(std::vector<PlayerCommand>& commandQueue,
                                           Vector3& rawInputDirection,
                                           float& rawInputVelocityFloat) {
  float oneTouchIsHard = 0.0f;
  float movementDiff = NormalizedClamp(
      (match->GetBall()->GetMovement() - CastPlayer()->GetMovement()).GetLength(), 0.0f, 10.0f);
  oneTouchIsHard =
      movementDiff - CastPlayer()->GetStat("technical_shortpass") * movementDiff * 0.8f;

  std::vector<PlayerImage> opponentPlayerImages;
  _mentalImage->GetTeamPlayerImages(abs(team->GetID() - 1), -1, opponentPlayerImages);

  // DECIDE WHAT TO DO

  // 2027.19 smart passing (football.config "ai_smart_passing", default on): the carrier looks
  // for the pass sooner, avoids marked team-mates and prefers a free man with space ahead.
  static const bool smartPassing = GetConfiguration()->GetBool("ai_smart_passing", true);
  float longPossessionFactor = std::pow(
      NormalizedClamp(CastPlayer()->GetPossessionDuration_ms(), 0, smartPassing ? 3500 : 5000),
      2.0f);

  // first selection
  float forwardSpaceWeight = 0.4f;
  float spaceWeight = 0.3f;
  // PES 5/6: attackers still push forward, but less recklessly than 6.0 multiplier allows.
  // 5.0 keeps them dangerous without ignoring passing options.
  float forwardWeight = 2.0f + AI_GetMindSet(CastPlayer()->GetDynamicFormationEntry().role) * 5.0f;

  float totalWeight1 = forwardSpaceWeight + spaceWeight + forwardWeight;
  float tacticalImprovementThreshold =
      0.06f *
      (1.0f - AI_GetMindSet(CastPlayer()
                                ->GetDynamicFormationEntry()
                                .role));  // only go on with pass selection if recipient has this
                                          // much tactical advantage over current player

  // second selection
  float tacticalDiffWeight =
      1.0f + std::pow(AI_GetMindSet(CastPlayer()->GetDynamicFormationEntry().role), 2.0f) * 10.0f;
  float passWeight = 1.0f;
  float passMinimum = 0.2f * (1.0f - AI_GetMindSet(CastPlayer()->GetDynamicFormationEntry().role)) -
                      longPossessionFactor * 0.1f;

  float totalWeight2 = tacticalDiffWeight + passWeight;

  // name says it all
  // PES 5/6: CPU holds the ball slightly more before forcing a pass,
  // preventing an endless chain of aimless one-touch passing.
  const float aiDiff = clamp(GetMatch()->GetTeamDifficulty(team->GetID()), 0.0f, 1.0f);
  // 2027.55 (cpuprofile.hpp): the team goes forward, and once it has had the ball for its
  // patience it goes for goal instead of playing it square again.
  const bool computer = team->GetHumanGamerCount() == 0;
  const ufg::CpuProfile level = GetMatch()->GetCpuProfile(team->GetID());
  const float drive = computer ? level.drive : 0.6f;
  const float goalDistanceNow =
      (Vector3(pitchHalfW * -team->GetSide(), 0, 0) - player->GetPosition()).Get2D().GetLength();
  const float urgency = ufg::AttackUrgency(team->GetController()->GetAttackTime_ms() * .001f,
                                           level.patience_s, goalDistanceNow);
  float passThreshold = (smartPassing ? 0.10f : 0.12f) - longPossessionFactor * 0.06f + (1.0f - aiDiff) * 0.09f;
  // UFG 2027: under pressure (an opponent within 2.5 m) the carrier releases the ball earlier
  // and accepts a simpler pass, instead of dribbling into the tackle.
  {
    float pressure = 100.0f;
    int pressers = 0;
    for (const auto& opponent : match->GetTeam(1 - team->GetID())->GetAllPlayers()) {
      if (!opponent->IsActive()) continue;
      const float d = (opponent->GetPosition() - player->GetPosition()).Get2D().GetLength();
      pressure = std::min(pressure, d);
      if (d < 3.5f) pressers++;
    }
    // Not near goal: there a pressed forward should shoot, not lay it off.
    const float toGoal =
        (Vector3(pitchHalfW * -team->GetSide(), 0, 0) - player->GetPosition()).Get2D().GetLength();
    if (pressers >= 2 && toGoal > 18.0f && aiDiff >= 0.40f) {
      // Double-teamed: stronger AI releases quickly; Beginner panics or holds too long
      const float dScale = clamp((aiDiff - 0.30f) / 0.70f, 0.25f, 1.0f);
      passThreshold -= 0.11f * dScale;
      passMinimum *= 1.0f - 0.45f * dScale;
    } else if (pressure < 2.8f && toGoal > 24.0f) {
      const float k = (1.0f - pressure / 2.8f) * (0.30f + 0.70f * aiDiff);
      passThreshold -= 0.08f * k;
      passMinimum *= 1.0f - 0.38f * k;
    }
  }

  // 2027.31: real carriers run into open grass and take on a lone defender instead of passing
  // at once (CPU teams made 90-120 passes and 0-4 shots a match, "the AI only passes"). With room
  // ahead outside his own third the bar for a pass rises and sideways/backward "keep the ball"
  // passes are off; a progressive ball that is clearly better is still played.
  bool carrying = false;
  {
    const Vector3 me = player->GetPosition().Get2D();
    const Vector3 forward(-team->GetSide(), 0, 0);
    float ahead = 100.0f, nearest = 100.0f;
    int defendersAhead = 0;
    for (const auto& opponent : match->GetTeam(1 - team->GetID())->GetAllPlayers()) {
      if (!opponent->IsActive())
        continue;
      const Vector3 rel = (opponent->GetPosition() + opponent->GetMovement() * .25f).Get2D() - me;
      const float d = rel.GetLength();
      nearest = std::min(nearest, d);
      const float along = rel.GetDotProduct(forward);
      const float lateral = std::fabs(rel.coords[1]);
      if (along > 0.f && lateral < along * .75f + 1.0f) {
        ahead = std::min(ahead, d);
        if (d < 10.0f && opponent->GetFormationEntry().role != e_PlayerRole_GK)
          defendersAhead++;
      }
    }
    const bool ownThird = me.coords[0] * team->GetSide() > pitchHalfW / 3.0f;
    const int decision = AITactics::CarryDecision(
        ahead, nearest, defendersAhead, ownThird,
        AI_GetMindSet(CastPlayer()->GetDynamicFormationEntry().role),
        CastPlayer()->GetStat("technical_dribble"));
    if (ufg::shotstats::Enabled()) {
      ufg::shotstats::carrierDecisions++;
      if (decision == 1) ufg::shotstats::carryDecisions++;
      if (decision == 2) ufg::shotstats::takeOns++;
    }
    if (decision != 0) {
      carrying = true;
      passThreshold += decision == 1 ? 0.10f : 0.07f;
      longPossessionFactor *= 0.35f;
    }
  }

  // self rating
  const TacticalPlayerSituation& sit = CastPlayer()->GetTacticalSituation();
  float tacticalRating = sit.forwardSpaceRating * forwardSpaceWeight +
                         sit.spaceRating * spaceWeight + sit.forwardRating * forwardWeight;

  tacticalRating /= totalWeight1;

  // collect pass target candidates
  std::vector<Player*> mates;
  team->GetActivePlayers(mates);

  struct MateRating {
    Player* player;
    float tacticalRating;
    float tacticalDiffRating;
    float passRating;
    float supportRating;
    float proximityRating;
    e_FunctionType passType;
  };

  float bestTotalRating = 0.0f;
  MateRating bestMateRating;
  TacticalPlayerSituation bestMateSit;
  bestMateRating.player = 0;
  bestMateRating.passRating = 0.0f;
  bestMateRating.passType = e_FunctionType_ShortPass;
  for (unsigned int i = 0; i < mates.size(); i++) {
    if (mates.at(i) != CastPlayer()) {
      const TacticalPlayerSituation& mateSit = mates.at(i)->GetTacticalSituation();

      float mateTacticalRating = mateSit.forwardSpaceRating * forwardSpaceWeight +
                                 mateSit.spaceRating * spaceWeight +
                                 mateSit.forwardRating * forwardWeight;

      mateTacticalRating /= totalWeight1;
      if (mates.at(i)->GetFormationEntry().role == e_PlayerRole_GK)
        mateTacticalRating *= 0.7f;  // don't like playing back to goalie

      MateRating mateRating;
      mateRating.player = mates.at(i);
      mateRating.tacticalRating = mateTacticalRating;

      const bool progressiveCandidate =
          mateTacticalRating > tacticalRating + tacticalImprovementThreshold;
      const bool supportCandidate =
          !carrying && (!computer || urgency < 0.75f) &&
          AITactics::ShouldConsiderSupportPass(tacticalRating, sit.spaceRating, mateTacticalRating,
                                               mateSit.spaceRating, longPossessionFactor);

      if (progressiveCandidate || supportCandidate) {
        float tacticalDiffRating = mateRating.tacticalRating - tacticalRating;

        mateRating.tacticalDiffRating = std::max(tacticalDiffRating, 0.0f);
        mateRating.supportRating =
            supportCandidate ? AITactics::GetSupportPassBonus(sit.spaceRating, mateSit.spaceRating,
                                                              longPossessionFactor)
                             : 0.0f;
        float passingOddsShort =
            _GetPassingOdds(mates.at(i), e_FunctionType_ShortPass, opponentPlayerImages);
        float passingOddsLong =
            _GetPassingOdds(mates.at(i), e_FunctionType_LongPass, opponentPlayerImages);
        float passingOddsHigh =
            _GetPassingOdds(mates.at(i), e_FunctionType_HighPass, opponentPlayerImages);
        if (passingOddsShort >= passingOddsLong && passingOddsShort >= passingOddsHigh) {
          mateRating.passRating = passingOddsShort;
          mateRating.passType = e_FunctionType_ShortPass;
        } else if (passingOddsLong >= passingOddsHigh) {
          mateRating.passRating = passingOddsLong;
          mateRating.passType = e_FunctionType_LongPass;
        } else {
          mateRating.passRating = passingOddsHigh;
          mateRating.passType = e_FunctionType_HighPass;
        }

        float totalRating = mateRating.tacticalDiffRating * tacticalDiffWeight +
                            mateRating.passRating * passWeight + mateRating.supportRating -
                            oneTouchIsHard;

        totalRating /= totalWeight2;
        totalRating += ufg::ForwardPassBonus(
            (mates.at(i)->GetPosition().coords[0] - player->GetPosition().coords[0]) *
                -team->GetSide(),
            drive, computer ? urgency : 0.0f);
        // 2027.61: the career footballer is given the ball more or less often, as the team likes him.
        if (mates.at(i) == match->GetCareerFocus())
          totalRating += .07f * ufg::CareerPassTrust().load(std::memory_order_relaxed);
        if (smartPassing) {
          // A team-mate with an opponent at his shoulder is a risky ball; a free one with room
          // ahead of him is the ball a good player plays.
          float marked = 100.0f;
          const Vector3 arrival = mates.at(i)->GetPosition() + mates.at(i)->GetMovement() * .3f;
          for (const auto& opponent : match->GetTeam(1 - team->GetID())->GetAllPlayers())
            if (opponent->IsActive())
              marked = std::min(marked, (opponent->GetPosition() - arrival).Get2D().GetLength());
          if (marked < 3.0f)
            totalRating -= 0.07f * (1.0f - marked / 3.0f);
          else if (marked > 6.0f && mateSit.forwardSpaceRating > 0.5f)
            totalRating += 0.03f;
        }
        // UFG 2027 footballer career: team-mates look for the human's player when he is open.
        if (mates.at(i)->GetID() == team->GetLockedPlayerID() && mateRating.passRating > 0.40f)
          totalRating += 0.10f + 0.10f * mateRating.passRating;
        // UFG 2027 attacking intent (CPU created 3-6 shots per match and kept passing across):
        // a forward already sprinting in behind earns a ball over/through the line, and a wide
        // player near the byline crosses to a mate in the box.
        {
          const Vector3 goal(pitchHalfW * -team->GetSide(), 0, 0);
          const Vector3 matePos = mates.at(i)->GetPosition();
          const float mateGoalDistance = (goal - matePos).Get2D().GetLength();
          const float runForward = mates.at(i)->GetMovement().coords[0] * -team->GetSide();
          if (runForward > 4.0f && mateGoalDistance < 32.0f &&
              mateRating.passType != e_FunctionType_ShortPass)
            totalRating += 0.10f * mateRating.passRating;
          const Vector3 myPos = CastPlayer()->GetPosition();
          const float myLineDistance = std::fabs(goal.coords[0] - myPos.coords[0]);
          if (std::fabs(myPos.coords[1]) > 19.0f && myLineDistance < 24.0f && mateGoalDistance < 14.0f &&
              passingOddsHigh > 0.25f) {
            mateRating.passType = e_FunctionType_HighPass;
            mateRating.passRating = passingOddsHigh;
            totalRating += 0.12f;
          }
        }

        if (totalRating > bestTotalRating && totalRating > passThreshold &&
            mateRating.passRating > passMinimum) {
          bestTotalRating = totalRating;
          bestMateRating = mateRating;
          bestMateSit = mateSit;
        }
      }

    }  // !self
  }

  // panic
  float mindSet = AI_GetMindSet(CastPlayer()->GetDynamicFormationEntry().role);
  if (mindSet < 0.25f) {
    float panicProneness = 1.0f - mindSet * 2.0f;
    float goalCloseness =
        1.0f - NormalizedClamp((CastPlayer()->GetPosition() -
                                Vector3(pitchHalfW * CastPlayer()->GetTeam()->GetSide(), 0, 0))
                                   .GetLength(),
                               2.0f, 16.0f);  // 8.0f, 32.0f);
    if (CastPlayer()->GetDynamicFormationEntry().role != e_PlayerRole_GK) {
      if ((bestMateRating.player == 0 ||
           bestMateRating.passRating < panicProneness * goalCloseness) &&
          possessionAmount < 0.9f + panicProneness * goalCloseness * 0.8f) {
        _AddPanicPass(commandQueue);
        if (Verbose())
          printf("panic! %f, %f, %f\n", possessionAmount, panicProneness, goalCloseness);
      }
    } else {  // keeper
      if (possessionAmount < 3.0f) {
        _AddPanicPass(commandQueue);
      }
    }
  }

  if (bestMateRating.player != 0) {
    _AddPass(commandQueue, bestMateRating.player, bestMateRating.passType);
  }

  // shoot?
  float goalDist = NormalizedClamp(
      (Vector3(pitchHalfW * -team->GetSide(), 0, 0) - player->GetPosition()).GetLength(), 0.0f,
      32.0f);
  float idealShotPosFactor =
      1.0f - NormalizedClamp(
                 (Vector3((pitchHalfW - 7.0f) * -team->GetSide(), 0, 0) - player->GetPosition())
                     .GetLength(),
                 0.0f, 22.0f);  // UFG 2026.21: edge-of-box shots too (was 16 m)
  idealShotPosFactor = curve(idealShotPosFactor, 1.0f);
  if (idealShotPosFactor > 0.1f) {
    float odds1 = _GetPassingOdds(Vector3((pitchHalfW + 1.0f) * -team->GetSide(), -3.6f, 0),
                                  e_FunctionType_Shot, opponentPlayerImages, 3.0f);
    float odds2 = _GetPassingOdds(Vector3((pitchHalfW + 1.0f) * -team->GetSide(), 0.0f, 0),
                                  e_FunctionType_Shot, opponentPlayerImages, 3.0f);
    float odds3 = _GetPassingOdds(Vector3((pitchHalfW + 1.0f) * -team->GetSide(), 3.6f, 0),
                                  e_FunctionType_Shot, opponentPlayerImages, 3.0f);
    float odds = odds2;
    float y = 0.0f;
    if (odds1 > odds) {
      odds = odds1;
      y = -2.9f;
    }
    if (odds3 > odds) {
      odds = odds3;
      y = 2.9f;
    }
    // UFG 2027: finishers pick a corner, away from the keeper. CPU-vs-CPU logs showed most
    // shots aimed within 2 m of the goal centre - straight at the keeper (0 goals from 16 shots
    // on target). The open lane's odds still decide whether to shoot; the target is now the
    // corner the keeper leaves free, deeper into it for better finishers.
    {
      const float finishing = clamp(player->GetStat("technical_shot"), 0.0f, 1.0f);
      const float aiDiff = computer ? level.composure : 1.0f;
      const float goalDistance =
          (Vector3(pitchHalfW * -team->GetSide(), 0, 0) - player->GetPosition()).GetLength();
      float keeperY = 0.0f;
      for (const auto& opp : match->GetTeam(1 - team->GetID())->GetAllPlayers())
        if (opp->IsActive() && opp->GetFormationEntry().role == e_PlayerRole_GK)
          keeperY = opp->GetPosition().coords[1];
      const float side = std::fabs(keeperY) > 0.35f ? (keeperY > 0 ? -1.0f : 1.0f)
                         : odds1 >= odds3              ? -1.0f
                                                       : 1.0f;
      // Real-life placement scaled by difficulty: Beginner shoots nearer center; Expert hits corners.
      if (goalDistance > 6.5f) {
        const float cornerSpread = (0.45f + 0.55f * aiDiff);
        y = side * (2.55f + 0.65f * finishing) * cornerSpread;
      }
      odds = std::max(odds, side < 0 ? odds1 : odds3);
    }

    odds = std::pow(odds, 0.5f);
    odds += (0.06f + 0.08f * aiDiff) * idealShotPosFactor;
    if (Verbose())
      printf("ODDS: %f\n", odds);

    // Difficulty-aware shot discipline: lower tiers take rushed shots, higher tiers wait for clean lanes.
    const float shotThreshold = 0.42f + (1.0f - idealShotPosFactor) * 0.08f;
    const float shotNoise = 0.14f + (1.0f - aiDiff) * 0.22f;
    const bool wideByline = std::fabs(player->GetPosition().coords[1]) > 10.5f &&
                            (Vector3(pitchHalfW * -team->GetSide(), 0, 0) - player->GetPosition()).Get2D().GetLength() < 12.0f;
    if (!wideByline && odds + random(0.0f, shotNoise) > shotThreshold) {
      PlayerCommand command;
      const float miss = ufg::ShotSpread(
          clamp(player->GetStat("technical_shot"), 0.0f, 1.0f), aiDiff,
          (Vector3(pitchHalfW * -team->GetSide(), 0, 0) - player->GetPosition()).GetLength(),
          CastPlayer()->GetClosestOpponentDistance());
      command.desiredFunctionType = e_FunctionType_Shot;
      command.useDesiredMovement = false;
      command.useDesiredLookAt = false;
      command.desiredVelocityFloat =
          rawInputVelocityFloat;  // this is so we can use sprint/dribble buttons as shot modifiers
      command.touchInfo.desiredDirection =
          (Vector3((pitchHalfW + 1.0f) * -team->GetSide(),
                   y + random(-miss, miss),
                   0) -
           (CastPlayer()->GetPosition() + CastPlayer()->GetMovement() * 0.2f))
              .GetNormalized(Vector3(-team->GetSide(), 0, 0));
      // Body direction still bends the shot a little (running across the ball), but much less:
      // 30% dragged most corner shots back to the keeper.
      command.touchInfo.desiredDirection =
          (command.touchInfo.desiredDirection * 0.85f +
           -CastPlayer()->GetDirectionVec() * (CastPlayer()->GetFloatVelocity() / sprintVelocity) *
               0.15f)
              .GetNormalized();
      command.touchInfo.autoDirectionBias = 1.0f;
      // Controlled placement close in, firm drive from outside the box.
      const float minPwr = 0.58f + goalDist * 0.22f;
      const float maxPwr = 0.78f + goalDist * 0.20f;
      command.touchInfo.desiredPower = clamp(random(minPwr, maxPwr), 0.55f, 0.98f);
      // 2027.60: a good finisher with a little time curls it round the keeper.
      const float finishing = player->GetStat("technical_shot");
      const float away = (Vector3(pitchHalfW * -team->GetSide(), 0, 0) - player->GetPosition()).Get2D().GetLength();
      if (away > 12.f && away < 25.f && finishing > .6f && CastPlayer()->GetClosestOpponentDistance() > 1.3f &&
          random(0.f, 1.f) < (finishing - .5f) * aiDiff) {
        command.modifier |= e_PlayerCommandModifier_Finesse;
        command.touchInfo.shotCurl = random(.3f, 1.f);
      }
      // A clear shooting chance outranks the pass queued above: the queue is
      // executed first-applicable, so appending made the CPU almost always pass.
      // 2027.6: inside the box (17 m) a decided shot always goes first - with more team-mates
      // showing for the ball the CPU otherwise laid the chance off (3-5 shots per match).
      const float shotDistance =
          (Vector3(pitchHalfW * -team->GetSide(), 0, 0) - player->GetPosition()).Get2D().GetLength();
      if (odds > .56f || shotDistance < 17.0f)
        commandQueue.insert(commandQueue.begin(), command);
      else
        commandQueue.push_back(command);
    }
  }

  e_Velocity enumVelocity = e_Velocity_Idle;
  AI_GetBestDribbleMovement(match, player->GetID(), _mentalImage, rawInputDirection,
                            rawInputVelocityFloat, team->GetTeamData()->GetTactics(),
                            computer ? drive * (0.65f + 0.35f * urgency) : 0.0f);
}

void ElizaController::_AddPass(std::vector<PlayerCommand>& commandQueue, Player* target,
                               e_FunctionType passType) {
  PlayerCommand command;
  command.desiredFunctionType = passType;
  command.useDesiredMovement = false;
  command.useDesiredLookAt = false;
  command.touchInfo.targetPlayer = 0;
  command.touchInfo.forcedTargetPlayer = target;
  command.touchInfo.inputDirection = Vector3(0);
  command.touchInfo.inputPower = 0;
  command.touchInfo.autoDirectionBias = 1.0f;
  command.touchInfo.autoPowerBias = 1.0f;
  AI_GetPass(CastPlayer(), passType, command.touchInfo.inputDirection, command.touchInfo.inputPower,
             command.touchInfo.autoDirectionBias, command.touchInfo.autoPowerBias,
             command.touchInfo.desiredDirection, command.touchInfo.desiredPower,
             command.touchInfo.targetPlayer, command.touchInfo.forcedTargetPlayer);
  commandQueue.push_back(command);
}

void ElizaController::_AddPanicPass(std::vector<PlayerCommand>& commandQueue) {
  int yside = signSide(player->GetDirectionVec().coords[1]);  // > 0 ? 1 : -1;
  // PES 5/6: panic clearances bias more strongly away from our goal (forward bias 0.9 vs 0.7)
  // and less laterally — defenders clear the danger area instead of hoofing sideways.
  Vector3 sensibleAwayDir =
      ((player->GetDirectionVec() * Vector3(0.8f, 1.0f, 0.0f)).GetNormalized() +
       Vector3(-team->GetSide() * 0.9f, yside * 0.35f, 0))
          .GetNormalized(0) +
      Vector3(0, 0, 0.25f);
  sensibleAwayDir.Normalize(player->GetDirectionVec());

  PlayerCommand command;
  command.useDesiredMovement = false;
  command.useDesiredLookAt = false;

  command.touchInfo.inputDirection = sensibleAwayDir;
  command.touchInfo.desiredDirection = sensibleAwayDir;
  command.touchInfo.autoDirectionBias = 0.0f;
  command.touchInfo.autoPowerBias = 0.0f;

  command.desiredFunctionType = e_FunctionType_HighPass;
  command.touchInfo.inputPower = 0.7f;
  command.touchInfo.desiredPower = 0.7f;
  commandQueue.push_back(command);

  command.desiredFunctionType = e_FunctionType_Shot;
  command.touchInfo.inputPower = 0.6f;
  command.touchInfo.desiredPower = 0.6f;
  commandQueue.push_back(command);

  command.desiredFunctionType = e_FunctionType_LongPass;
  command.touchInfo.inputPower = 0.8f;
  command.touchInfo.desiredPower = 0.8f;
  commandQueue.push_back(command);
}

float ElizaController::_GetPassingOdds(Player* targetPlayer, e_FunctionType passType,
                                       const std::vector<PlayerImage>& opponentPlayerImages,
                                       float ballVelocityMultiplier) {
  float initialTargetDistance = (targetPlayer->GetPosition() - player->GetPosition()).GetLength();
  if (passType == e_FunctionType_HighPass && initialTargetDistance < 10.0f)
    return 0.0f;
  float estimatedTime_sec = 0.7f + initialTargetDistance * 0.03f;

  Vector3 target =
      targetPlayer->GetPosition() +
      targetPlayer->GetMovement() * clamp(estimatedTime_sec, 0.0f, 0.5f);  // time needed to brake
  if (passType == e_FunctionType_LongPass)
    target += Vector3(-team->GetSide() * initialTargetDistance * 0.2f, 0, 0);

  return _GetPassingOdds(target, passType, opponentPlayerImages, ballVelocityMultiplier);
}

float ElizaController::_GetPassingOdds(const Vector3& target, e_FunctionType passType,
                                       const std::vector<PlayerImage>& opponentPlayerImages,
                                       float ballVelocityMultiplier) {
  float secondScale = 1.0f;  // how many seconds of range to measure danger in

  Vector3 origin = player->GetPosition() + player->GetMovement() * 0.12f;

  // draw imaginary line between this and target player
  Line line(origin, target);

  float danger = 0.0f;
  for (unsigned int opp = 0; opp < opponentPlayerImages.size(); opp++) {
    Vector3 oppPos = opponentPlayerImages.at(opp).position +
                     opponentPlayerImages.at(opp).movement * 0.2f;  // + time needed to brake
    float u;  // % of line opp is closest to (0 .. 1)
    float oppDistance;
    oppDistance = line.GetDistanceToPoint(oppPos, u);

    if (u >= 0.0f && u <= 1.0f + 0.2f) {  // opp is dangerous in the first place
      if ((passType == e_FunctionType_HighPass && (u < 0.2f || u > 0.65f)) ||
          passType != e_FunctionType_HighPass) {
        float clampedU = clamp(u, 0.0f, 1.0f);
        Vector3 intersect = origin * (1.0f - clampedU) +
                            target * clampedU;  // where opp is most likely to intercept ball

        float oppToIntersect_sec =
            (oppDistance + 1.0f) / sprintVelocity;  // add some distance to correct for acceleration

        Vector3 originToBallPos = (intersect - origin);
        float penaltyTime = (passType == e_FunctionType_HighPass && u > 0.5f)
                                ? 2.5f
                                : 0.0f;  // trapping high balls takes time
        float ballToIntersect_sec = 0.7f + originToBallPos.GetLength() * u * 0.03f + penaltyTime;
        ballToIntersect_sec *= 1.0f / ballVelocityMultiplier;

        danger += clamp(ballToIntersect_sec - oppToIntersect_sec + (secondScale * 0.5f), 0.0f,
                        secondScale);  // add some seconds because 0 seconds doesn't mean 0 danger
      }
    }
  }

  if (passType == e_FunctionType_HighPass)
    danger += 0.4f;  // just don't prefer high passing when low passing is applicable as well

  danger = NormalizedClamp(
      danger, 0.0f, secondScale);  // 1 super dangerous dude is basically the same as 100% danger
  float odds = 1.0f - danger;

  return odds;
}

void ElizaController::_AddCelebration(std::vector<PlayerCommand>& commandQueue) {
  signed int xSide = (match->GetBall()->Predict(0).Get2D().coords[0] > 0) ? 1 : -1;
  signed int ySide = team->GetSide();
  if (team->GetLastTouchPlayer())
    ySide = (team->GetLastTouchPlayer()->GetPosition().coords[1] > 0) ? 1 : -1;
  Vector3 celebrationPosition = Vector3(pitchHalfW * xSide, pitchHalfH * ySide, 0);

  Vector3 desiredDirection = (celebrationPosition - player->GetPosition()).GetNormalized();
  float desiredVelocityFloat =
      ClampVelocity((celebrationPosition - player->GetPosition()).GetLength() / 4.0f);
  Vector3 desiredLookAt = player->GetPosition() + player->GetDirectionVec() * 1000;

  int celebrationType = 1;
  if (match->GetLastGoalTeamID() != team->GetID()) {
    celebrationType = 2;
    desiredVelocityFloat = idleVelocity;
  } else {
    celebrationType = 1;
  }

  int madeGoal = 1;
  if (celebrationType == 1) {
    if (team->GetLastTouchPlayer() == player) {
      madeGoal = 2;
      desiredVelocityFloat = sprintVelocity;
    } else {
      madeGoal = 1;
      if (team->GetLastTouchPlayer() != 0) {
        if ((team->GetLastTouchPlayer()->GetPosition() - player->GetPosition()).GetLength() < 20) {
          celebrationPosition = team->GetLastTouchPlayer()->GetPosition();
          desiredDirection =
              ((team->GetLastTouchPlayer()->GetPosition() * 0.5 + celebrationPosition * 0.5) -
               player->GetPosition())
                  .GetNormalized();
          desiredVelocityFloat = ClampVelocity(
              (team->GetLastTouchPlayer()->GetPosition() - player->GetPosition()).GetLength() /
              2.0);
        } else {
          desiredVelocityFloat = idleVelocity;
        }
        desiredLookAt = player->GetPosition() + team->GetLastTouchPlayer()->GetDirectionVec() * 100;
      }
    }
  }

  // Donor GoalCelebrationDirector's short sideline run and two trailing
  // teammates, expressed as movement vectors only. Special clips below,
  // animation selection, timing and Root Motion remain the native originals.
#ifdef __ANDROID__
  if(celebrationType==1&&team->GetLastTouchPlayer()){
    struct GoalRun {Match* match=nullptr;unsigned long stamp=0;int lead=-1;Vector3 target;std::vector<int> helpers;};
    static GoalRun run;
    Player* lead=team->GetLastTouchPlayer();const unsigned long stamp=match->GetGoalReplayTime_ms();
    if(run.match!=match||run.stamp!=stamp||run.lead!=lead->GetID()){
      run.match=match;run.stamp=stamp;run.lead=lead->GetID();
      const Vector3 start=lead->GetPosition();run.target=start+Vector3(team->GetSide()*.8f,-8.2f,0);
      run.target.coords[0]=clamp(run.target.coords[0],-pitchHalfW+2.6f,pitchHalfW-2.6f);
      run.target.coords[1]=clamp(run.target.coords[1],-pitchHalfH+2.6f,pitchHalfH-2.6f);
      std::vector<Player*> helpers;for(const auto& entry:team->GetAllPlayers()){auto* candidate=entry.get();if(candidate!=lead&&candidate->IsActive()&&candidate->GetFormationEntry().role!=e_PlayerRole_GK)helpers.push_back(candidate);}
      std::sort(helpers.begin(),helpers.end(),[&](Player* a,Player* b){return (a->GetPosition()-start).GetLength()<(b->GetPosition()-start).GetLength();});
      run.helpers.clear();for(size_t i=0;i<std::min(size_t(2),helpers.size());i++)run.helpers.push_back(helpers[i]->GetID());
    }
    Vector3 target=player->GetPosition();bool moving=false;
    if(player==lead){target=run.target;moving=true;}
    else{auto helper=std::find(run.helpers.begin(),run.helpers.end(),player->GetID());if(helper!=run.helpers.end()){
      const int index=int(helper-run.helpers.begin());const Vector3 direction=(run.target-lead->GetPosition()).Get2D().GetNormalized(lead->GetDirectionVec());
      target=lead->GetPosition()-direction*(2.7f+index*.95f)+direction.GetRotated2D(pi*.5f)*(index==0?-.72f:.72f);moving=true;
    }}
    const Vector3 delta=(target-player->GetPosition()).Get2D();
    desiredDirection=delta.GetNormalized(player->GetDirectionVec());
    desiredVelocityFloat=moving?clamp(delta.GetLength()*2.2f,0.f,4.3f):idleVelocity;
    desiredLookAt=lead->GetPosition()+lead->GetDirectionVec()*4.f;
  }
#endif

  // celebration

  if (match->GetActualTime_ms() - match->GetReferee()->GetBuffer().stopTime > 2000 &&
      match->GetActualTime_ms() - match->GetReferee()->GetBuffer().stopTime < 4000) {
    PlayerCommand command;
    command.desiredFunctionType = e_FunctionType_Special;
    command.useSpecialVar1 = true;
    command.specialVar1 = celebrationType;
    command.useSpecialVar2 = true;
    command.specialVar2 = madeGoal;
    command.useDesiredMovement = false;
    command.useDesiredLookAt = false;
    commandQueue.push_back(command);
  }

  // movement

  {
    PlayerCommand command;
    command.desiredFunctionType = e_FunctionType_Movement;
    command.useDesiredMovement = true;
    command.desiredDirection = desiredDirection;
    command.desiredVelocityFloat = desiredVelocityFloat;
    command.useDesiredLookAt = true;
    command.desiredLookAt = desiredLookAt;
    commandQueue.push_back(command);
  }
}
