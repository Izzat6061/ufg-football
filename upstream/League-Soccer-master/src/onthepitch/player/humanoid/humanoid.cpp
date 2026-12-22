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


#include "mobile_runtime.hpp"
#if defined(__ANDROID__) && !defined(__aarch64__)
#include <SDL2/SDL_log.h>
#endif
#include "humanoid.hpp"
#include "../../mobilecameraimpact.hpp"
#include "../../crashnote.hpp"
#include "../../shotsolver.hpp"
#include "../../strike.hpp"
#include "onthepitch/mobiledribble.hpp"

#include <algorithm>
#include <cmath>

#include "../../../main.hpp"
#include "../../AIsupport/AIfunctions.hpp"
#include "../../match.hpp"
#include "../../shotaim.hpp"
#include "../../keeperthrow.hpp"
#include "../../mobilevectors.hpp"
#include "../../mobilestates.hpp"
#include "../../mobilepassassist.hpp"
#include "../controller/humancontroller.hpp"
#include "../../team.hpp"
#include "../player.hpp"
#include "humanoid_utils.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "systems/graphics/graphics_scene.hpp"
#include "systems/graphics/graphics_system.hpp"
#include "systems/graphics/objects/graphics_geometry.hpp"
#include "utils/animationextensions/footballanimationextension.hpp"

// How far from its own direction of the ball a kick clip is used (see AnimCollection).
static float AllowedBallDirectionDeviation(const Animation* anim) {
  const float own = std::fabs(
      float(atof(anim->GetVariable("outgoingballdirection_maxdeviation").c_str())) * float(pi));
  return own > 0.0f ? own : .25f * float(pi);  // AnimCollection::maxOutgoingBallDirectionDeviation
}

const bool spatialDebugPilons = false;
const bool movementSmuggleDebugPilons = false;
const bool animSmoothing = true;
const float cheatFactor = 0.5f;
const bool useContinuousBallCheck = true;
const bool enableMovementSmuggle = true;
const float cheatDiscardDistance =
    0.02f;  // don't 'display' this distance of cheat (looks better for small distances, but will
            // look funny when too large, players 'missing' the ball and all. also has big influence
            // on gameplay, since this influences player collisions etc)
const float cheatDistanceBonus =
    0.02f;  // add extra allowed cheat distance (in meters). don't 'display' this distance of cheat
            // (looks better for small distances, but will look funny when too large, players
            // 'missing' the ball and all. also has big influence on gameplay, since this influences
            // player collisions etc)
const float cheatDiscardDistanceMultiplier = 0.4f;  // lower == more snappy
const float maxSmuggleDiscardDistance = 0.2f;
const bool enableActionSmuggleDiscard = true;
const bool forceFullActionSmuggleDiscard = false;
const bool discardForwardSmuggle = true;
const bool discardSidewaysSmuggle = false;
const float bodyRotationSmoothingFactor = 1.0f;
const float bodyRotationSmoothingMaxAngle = animSmoothing ? 0.25f * pi : 0.0f;
const int initialReQueueDelayFrames = 22;
const int minRemainingMovementReQueueFrames =
    6;  // after this # of frames remaining, just let anim finish; we're almost there anyway
const int minRemainingTrapReQueueFrames = 6;  // after this # of frames remaining to touchframe,
                                              // just let anim finish; we're almost there anyway
const int maxBallControlReQueueFrame = 8;
const bool allowReQueue = true;
const bool allowMovementReQueue = true;
const bool allowBallControlReQueue = true;
const bool allowTrapReQueue = true;
const bool allowPreTouchRotationSmuggle = false;
const bool enableControlledBallCollisions = true;

Humanoid::Humanoid(Player* player, boost::intrusive_ptr<Node> humanoidSourceNode,
                   boost::intrusive_ptr<Node> fullbodySourceNode,
                   std::map<Vector3, Vector3>& colorCoords,
                   std::shared_ptr<AnimCollection> animCollection,
                   boost::intrusive_ptr<Node> fullbodyTargetNode,
                   boost::intrusive_ptr<Resource<Surface>> kit, int bodyUpdatePhaseOffset)
    : HumanoidBase(player, player->GetTeam()->GetMatch(), humanoidSourceNode, fullbodySourceNode,
                   colorCoords, animCollection, fullbodyTargetNode, kit, bodyUpdatePhaseOffset) {
  team = CastPlayer()->GetTeam();

  stat_GetBodyBallDistanceAdvantage_RadiusDeny = 0;
  stat_GetBodyBallDistanceAdvantage_DistanceDeny = 0;
}

Humanoid::~Humanoid() {
  if (Verbose()) {
    printf("exiting humanoid.. ");
    printf("humanoid stats:\n");
    printf("radius denials:   %i\n", stat_GetBodyBallDistanceAdvantage_RadiusDeny);
    printf("distance denials: %i\n", stat_GetBodyBallDistanceAdvantage_DistanceDeny);
    printf("done\n");
  }
}

Player* Humanoid::CastPlayer() const {
  return static_cast<Player*>(player);
}

bool _PassFiddlingEnabled() {
  return true;
}

void Humanoid::Process() {
  _cache_AgilityFactor =
      GetConfiguration()->GetReal("gameplay_agilityfactor", _default_AgilityFactor);
  _cache_AccelerationFactor =
      GetConfiguration()->GetReal("gameplay_accelerationfactor", _default_AccelerationFactor);

  // this might be the solution to long-term inbalance
  decayingPositionOffset *= 0.95f;
  if (decayingPositionOffset.GetLength() < 0.005)
    decayingPositionOffset.Set(0);
  // if (CastPlayer()->GetDebug()) if (decayingPositionOffset.GetLength() > 0.0f) printf("large
  // positionoffset: %f\n", decayingPositionOffset.GetLength());
  decayingDifficultyFactor = clamp(decayingDifficultyFactor - 0.002f, 0.0f, 1.0f);

  if (CastPlayer()->GetDebug() && spatialDebugPilons)
    SetGreenDebugPilon(spatialState.position + spatialState.directionVec * 0.5f +
                       spatialState.movement * 0.5f);

  if (Verbose() && CastPlayer()->GetDebug() && match->GetActualTime_ms() % 250 == 0) {
    printf("velo: %f (max: %f)\n", spatialState.movement.GetLength(),
           player->GetMaxVelocity());  // todo: second frame seems to be half speed? (update: not
                                       // sure if stil the case)
    // printf("angle: %f, rel body angle: %f, anim outgoing angle: %f, anim rel outgoing body angle:
    // %f\n", spatialState.angle, spatialState.relBodyAngle, currentAnim->anim->GetOutgoingAngle(),
    // currentAnim->anim->GetOutgoingBodyAngle());
  }

  assert(match);

  if (!currentMentalImage) {
    currentMentalImage =
        match->GetMentalImage(0);  // first-time run (todo: ehh, why this specific branch?)
  } else {
    bool instaDoorheb = false;
    if (match->GetLastTouchTeamID() == team->GetID())
      instaDoorheb = true;
    currentMentalImage = match->GetMentalImage(
        instaDoorheb ? 0 : CastPlayer()->GetController()->GetReactionTime_ms());
  }

  CalculateSpatialState();
  spatialState.positionOffsetMovement = Vector3(0);

  currentAnim->frameNum++;
  previousAnim->frameNum++;
  playedFrames = 1;
  // 2027.55: turns are played at a match tempo (the recorded ones take 0.5 s and more): every
  // second or third frame of the clip is skipped, the way and the pose together, so the feet stay
  // on the grass. Never over the contact with the ball.
  if (const float tempo = TurnTempo(); tempo > 0.0f) {
    turnCarry += tempo;
    if (turnCarry >= 1.0f) {
      turnCarry -= 1.0f;
      currentAnim->frameNum++;
      playedFrames = 2;
    }
  }

  assert(team);
  int teamID = team->GetID();

  /*
    // todo: work in progress. still need to change 'desired' direction based on bump
    if (currentAnim->positionOffset.GetLength() > 0.1f && interruptAnim == e_InterruptAnim_None) {
      interruptAnim = e_InterruptAnim_Bump;
    }
  */

  if (currentAnim->frameNum == currentAnim->anim->GetFrameCount() - 1 &&
      interruptAnim == e_InterruptAnim_None) {
    interruptAnim = e_InterruptAnim_Switch;
  }

  bool mayReQueue = allowReQueue;

  // already some anim interrupt waiting?

  if (mayReQueue) {
    if (interruptAnim != e_InterruptAnim_None) {
      mayReQueue = false;
    }
  }

  // may requeue on this frame?

  /* can't do this: requeued movement anims should be requeueable into touch anims
    if (mayReQueue) { // never requeue a requeued anim
      if (currentAnim->originatingInterrupt != e_Interrupt_None &&
          currentAnim->originatingInterrupt != e_Interrupt_Switch) {
      mayRequeue = false;
    }*/

  if (mayReQueue) {
    bool frameNumPredicate = false;
    float actionDistance =
        ((spatialState.position + spatialState.movement * 0.1f) -
         match->GetBall()->Predict(100).Get2D())
            .GetLength();  //(spatialState.position -
                           // match->GetDesignatedPossessionPlayer()->GetPosition()).GetLength();

    if (match->GetDesignatedPossessionPlayer() == player && actionDistance < 3.0f) {
      frameNumPredicate =
          ((match->GetActualTime_ms() + team->GetID() * 10) % 20) == 0;  // .. 1 .. 2 .. 1 .. 2 ..

    } else if (match->GetDesignatedPossessionPlayer() == player) {
      frameNumPredicate = ((match->GetActualTime_ms() + team->GetID() * 10) % 30) ==
                          0;  // .. 1 .. 2 .. x .. 1 .. 2 .. x ..

    } else if (team->GetDesignatedTeamPossessionPlayer() == player) {
      frameNumPredicate = ((match->GetActualTime_ms() + team->GetID() * 20) % 40) ==
                          0;  // .. 1 .. x .. 2 .. x .. 1 .. x .. 2 ..

    } else if (actionDistance < 5.0f) {
      frameNumPredicate = ((match->GetActualTime_ms() + team->GetID() * 20) % 50) ==
                          0;  // .. 1 .. x .. 2 .. x .. x ..

    } else if (actionDistance < 10.0f) {
      frameNumPredicate = ((match->GetActualTime_ms() + team->GetID() * 40) % 80) ==
                          0;  // .. 1 .. x .. x .. x .. 2 .. x .. x .. x ..
    }

    if (!frameNumPredicate)
      mayReQueue = false;
    // if (CastPlayer()->GetDebug()) printf("frameNumPredicate: %s\n", frameNumPredicate ? "true" :
    // "false");
  }

  // right anim to requeue?

  if (mayReQueue) {
    float ballDistance =
        (currentMentalImage->GetBallPrediction(500).Get2D() - spatialState.position).GetLength();
    if (((currentAnim->functionType == e_FunctionType_Movement && !CastPlayer()->HasPossession() &&
          ballDistance < 16.0f) ||
         (currentAnim->functionType == e_FunctionType_Movement &&
          CastPlayer()->HasPossession()) ||  // passes / shot
         (currentAnim->functionType == e_FunctionType_Trap && TouchPending()) ||
         (currentAnim->functionType == e_FunctionType_BallControl && TouchPending())) &&
        /* now done later on, else we can't requeue to pass/shot during trap/ballcontrol
        (currentAnim->functionType == e_FunctionType_Trap && TouchPending() && allowTrapReQueue &&
        currentAnim->frameNum <= maxTrapReQueueFrame) || (currentAnim->functionType ==
        e_FunctionType_BallControl && TouchPending() && allowBallControlReQueue &&
        currentAnim->frameNum <= maxBallControlReQueueFrame) ) &&
        */
        currentAnim->anim->GetVariable("incoming_special_state").compare("") == 0 &&
        currentAnim->anim->GetVariable("outgoing_special_state").compare("") == 0) {
      mayReQueue = true;
    } else {
      mayReQueue = false;
    }
  }

  // UFG_MOBILE_RETARGET_BEGIN: native movement re-selection, never rotate a
  // visual model away from its collision body / rewrite a root-motion curve.
  if(interruptAnim==e_InterruptAnim_None&&currentAnim->frameNum>=4&&
      match->GetActualTime_ms()%20==0&&MobileMovementRetarget())mayReQueue=true;
  // UFG_MOBILE_RETARGET_END
  if(interruptAnim==e_InterruptAnim_None&&match->GetActualTime_ms()%20==0&&MobileTouchRetarget())mayReQueue=true;
  // A queued kick may use the recovery tail, never its contact frame.
  if(interruptAnim==e_InterruptAnim_None&&MobileRecoveryKickReady())mayReQueue=true;
  // okay, see if we need to requeue

  if (mayReQueue) {
    interruptAnim = e_InterruptAnim_ReQueue;
  }

  // 2027.58: after a feint he plays on as soon as his foot is off the ball
  if (interruptAnim == e_InterruptAnim_None && feint.away && currentAnim->anim == feint.clip &&
      currentAnim->frameNum >= feint.track.release + 9 && match->GetActualTime_ms() % 20 == 0)
    interruptAnim = e_InterruptAnim_ReQueue;
  const bool feintNow = FeintMayStart();
  if (feintNow && interruptAnim == e_InterruptAnim_None)
    interruptAnim = e_InterruptAnim_ReQueue;
  const bool fooled = !feintNow && FooledNow();
  if (fooled && interruptAnim == e_InterruptAnim_None &&
      currentAnim->functionType == e_FunctionType_Movement &&
      match->GetActualTime_ms() - fooledFrom_ms < 10)
    interruptAnim = e_InterruptAnim_ReQueue;

  if (interruptAnim != e_InterruptAnim_None) {
    // if (CastPlayer()->GetDebug()) SetGreenDebugPilon(GetPosition() + GetMovement());

    PlayerCommandQueue commandQueue;

    if (interruptAnim == e_InterruptAnim_Trip && tripType != 0) {
      AddTripCommandToQueue(commandQueue, tripDirection, tripType);
      tripType = 0;
      commandQueue.push_back(GetBasicMovementCommand(
          tripDirection,
          spatialState.floatVelocity));  // backup, if there's no applicable trip anim
    } else if (!feintNow) {
      CastPlayer()->RequestCommand(commandQueue);
      if (fooled) {  // he has bought it: the wrong way, his eyes on the ball
        PlayerCommand wrong;
        wrong.desiredFunctionType = e_FunctionType_Movement;
        wrong.useDesiredMovement = true;
        wrong.desiredDirection = fooledWay.GetNormalized(spatialState.directionVec);
        wrong.desiredVelocityFloat = fooledWay.GetLength();
        wrong.useDesiredLookAt = true;
        wrong.desiredLookAt = match->GetBall()->Predict(0).Get2D();
        commandQueue.assign(1, wrong);
      }
    }

    // iterate through the command queue and pick the first that is applicable

    bool found = feintNow && StartFeint();
    if (feintNow && !found)
      CastPlayer()->RequestCommand(commandQueue);
    bool preferPassAndShot = false;  // pass/shot and such; in that case we want trap/ballcontrol
                                     // anims to be less prefered
    for (unsigned int i = 0; i < commandQueue.size(); i++) {
      const PlayerCommand& command = commandQueue.at(i);

      if (command.desiredFunctionType == e_FunctionType_ShortPass ||
          command.desiredFunctionType == e_FunctionType_LongPass ||
          command.desiredFunctionType == e_FunctionType_HighPass ||
          command.desiredFunctionType == e_FunctionType_Shot) {
        preferPassAndShot = true;
      }
      // if (CastPlayer()->GetTeam()->GetAllPlayers().at(0) == player &&
      // CastPlayer()->GetTeam()->GetID() == 1) printf("queue at %i has type %i\n", i,
      // command.desiredFunctionType);

      found = SelectAnim(command, interruptAnim, preferPassAndShot);
      if (found)
        break;
    }

    if (interruptAnim == e_InterruptAnim_Switch && !found) {
      Log(e_Warning, "Humanoid", "Process", "RED ALERT! NO APPLICABLE ANIM FOUND! NOOOO!");
      Log(e_Warning, "Humanoid", "Process",
          "currentanimtype: " + currentAnim->anim->GetVariable("type"));
      for (unsigned int i = 0; i < commandQueue.size(); i++) {
        Log(e_Warning, "Humanoid", "Process",
            "desiredanimtype:" + int_to_str(commandQueue.at(i).desiredFunctionType));
        Log(e_Warning, "Humanoid", "Process",
            "desired velo: " + real_to_str(commandQueue.at(i).desiredVelocityFloat));
        Log(e_Warning, "Humanoid", "Process",
            "desired direction: " + real_to_str(commandQueue.at(i).desiredDirection.coords[0]) +
                ", " + real_to_str(commandQueue.at(i).desiredDirection.coords[1]) + ", " +
                real_to_str(commandQueue.at(i).desiredDirection.coords[2]));
      }
      Log(e_Warning, "Humanoid", "Process",
          "current velo: " + real_to_str(spatialState.floatVelocity));
      Log(e_Warning, "Humanoid", "Process",
          "current body angle: abs: " + real_to_str(spatialState.bodyAngle) +
              ", rel: " + real_to_str(spatialState.relBodyAngle));
      Log(e_Warning, "Humanoid", "Process",
          "current position: " + real_to_str(spatialState.position.coords[0]) + ", " +
              real_to_str(spatialState.position.coords[1]) + ", " +
              real_to_str(spatialState.position.coords[2]));
      Log(e_Warning, "Humanoid", "Process",
          "special state: " + currentAnim->anim->GetVariable("outgoing_special_state"));

#ifndef __ANDROID__
      if (!IsReleaseVersion()) {
        exit(1);
      } else
#endif
      {  // 2026.21.14: never quit the app on the phone; recover the player instead.
        ResetPosition(spatialState.position,
                      match->GetBall()->Predict(0).Get2D());  // NOT supposed to happen!
      }
    }

    if (found) {
      startPos = spatialState.position;
      startAngle = spatialState.angle;

      CalculatePredictedSituation(nextStartPos, nextStartAngle);

      animApplyBuffer.anim = currentAnim->anim;
      animApplyBuffer.smooth = animSmoothing;
      animApplyBuffer.smoothFactor = (interruptAnim == e_InterruptAnim_Switch &&
                                      previousAnim->functionType == e_FunctionType_Movement &&
                                      currentAnim->functionType == e_FunctionType_Movement)
                                         ? 0.0f
                                         : 1.0f;  // more smoothing for mid-anim requeues
      if (currentAnim->functionType == e_FunctionType_Shot)
        animApplyBuffer.smoothFactor = 0.8f;
      animApplyBuffer.kickForce = currentAnim->functionType == e_FunctionType_Shot &&
                                          (currentAnim->originatingCommand.modifier &
                                           e_PlayerCommandModifier_PowerShot)
                                      ? 1.65f
                                      : 1.f;
      if (currentAnim->functionType == e_FunctionType_ShortPass ||
          currentAnim->functionType == e_FunctionType_HighPass)
        animApplyBuffer.smoothFactor = 0.8f;
      if (currentAnim->functionType == e_FunctionType_Deflect ||
          currentAnim->functionType == e_FunctionType_Sliding)
        animApplyBuffer.smoothFactor = 0.8f;
      if (currentAnim->functionType == e_FunctionType_BallControl ||
          currentAnim->functionType == e_FunctionType_Trap)
        animApplyBuffer.smoothFactor = 0.8f;
      // printf("smoothfac: %f, interrupt: %i\n", animApplyBuffer.smoothFactor, interruptAnim);
      // animApplyBuffer.offsets.clear();

      if (player->GetDebug() && Verbose() && fabs(currentAnim->rotationSmuggle.end) > 0.05f * pi) {
        printf("bodyrotationsmuggle: %f to %f * pi radians\n",
               currentAnim->rotationSmuggle.begin / pi, currentAnim->rotationSmuggle.end / pi);
      }

      // if (player->GetDebug()) {
      //   SetRedDebugPilon(spatialState.position + currentAnim->originatingCommand.desiredDirection
      //   * 3.0f); SetYellowDebugPilon(currentAnim->originatingCommand.desiredLookAt);
      // }

      if (CastPlayer()->GetDebug() && Verbose()) {
        printf("|__");
        if (interruptAnim == e_InterruptAnim_ReQueue) {
          printf("[R]");
        } else if (interruptAnim == e_InterruptAnim_Bump) {
          printf("[B]");
        } else if (interruptAnim != e_InterruptAnim_None &&
                   interruptAnim != e_InterruptAnim_Switch) {
          printf("[I]");
        } else {
          printf("___");
        }
        printf("__ ");
        printf("%s\n", currentAnim->anim->GetName().c_str());
      }

      // decaying difficulty
      float animDiff = atof(currentAnim->anim->GetVariable("animdifficultyfactor").c_str());
      if (animDiff > decayingDifficultyFactor)
        decayingDifficultyFactor = animDiff;
      // if (player->GetDebug()) printf("difficulty: %f\n", decayingDifficultyFactor);

      // if we just requeued, for example, from movement to ballcontrol, there's no reason we can
      // not immediately requeue to another ballcontrol again (next time). only apply the initial
      // requeue delay on subsequent anims of the same type (so we can have a fast ballcontrol ->
      // ballcontrol requeue, but after that, use the initial delay)
      if (interruptAnim == e_InterruptAnim_ReQueue &&
          previousAnim->functionType == currentAnim->functionType) {
        reQueueDelayFrames = initialReQueueDelayFrames;  // don't try requeueing (some types of
                                                         // anims, see selectanim()) too often
      }
    }
  }
  reQueueDelayFrames = std::max(reQueueDelayFrames - 1, 0);

  if (CastPlayer()->GetDebug()) {
    // SetYellowDebugPilon(spatialState.position + spatialState.directionVec *
    // spatialState.floatVelocity * 0.5);//Vector3(0, -2, 0).GetRotated2D(startAngle +
    // spatialState.relBodyAngle)); SetGreenDebugPilon(spatialState.position +
    // spatialState.directionVec * 2.0);//Vector3(0, -2, 0).GetRotated2D(startAngle +
    // spatialState.relBodyAngle)); SetRedDebugPilon(spatialState.position + spatialState.movement);
    // SetBlueDebugPilon(spatialState.position + Vector3(0, -2,
    // 0).GetRotated2D(spatialState.bodyAngle)); printf("%f\n", spatialState.floatVelocity);
  }

  interruptAnim = e_InterruptAnim_None;

  if (startPos.coords[2] != 0.f) {
    Log(e_FatalError, "Humanoid", "Process",
        "BWAAAAAH FLYING PLAYERS!! height: " + real_to_str(startPos.coords[2]));
  }

  float ballDistanceNow =
      (match->GetBall()->Predict(0).Get2D() - spatialState.position).GetLength();
  float ballDistanceFuture = (match->GetBall()->Predict(200).Get2D() -
                              (spatialState.position + spatialState.movement * 0.2f))
                                 .GetLength();
  float lastTouchBias = CastPlayer()->GetLastTouchBias(1500);
  float oppLastTouchBias = match->GetTeam(abs(team->GetID() - 1))->GetLastTouchBias(240);

  // Narrow recovery of our own recent low dribble. Reception/opponent/airborne
  // balls retain the original collision gate and all contacts use native Touch.
  const bool mobilePickup=AI_UseCloseTouchControl(CastPlayer()) &&
      match->GetLastTouchPlayer()==CastPlayer() &&
      match->GetActualTime_ms()>=CastPlayer()->GetLastTouchTime_ms() &&
      match->GetActualTime_ms()-CastPlayer()->GetLastTouchTime_ms()<=450 &&
      currentAnim->functionType==e_FunctionType_Movement && ballDistanceNow<.92f &&
      ballDistanceFuture>ballDistanceNow+.02f && oppLastTouchBias<=.01f &&
      match->GetActualTime_ms()-CastPlayer()->GetLastTouchTime_ms()>=160;
  if (mobilePickup || (CastPlayer() == match->GetDesignatedPossessionPlayer() &&
      ((lastTouchBias <= 0.01f && oppLastTouchBias <= 0.01f &&
        currentAnim->functionType == e_FunctionType_Movement && ballDistanceNow < 0.6f &&
        ballDistanceFuture > 0.65f && ballDistanceFuture > ballDistanceNow)  // 0.5 / 0.6

       ||

       (lastTouchBias <= 0.7f && CastPlayer()->HasPossession() &&
        currentAnim->functionType == e_FunctionType_Trip &&
        ballDistanceNow < 0.4f)  // todo: only when triptype is 1 ?

       ) &&
      match->GetBall()->Predict(0).coords[2] < 1.6f)) {
    CastPlayer()->TriggerControlledBallCollision();
    // SetGreenDebugPilon(spatialState.position);
  }

  LeadFeintBall();

  // ------------------------ EXPERIMENTAL ------------------------------------------------
  bool controlledBallCollision = CastPlayer()->IsControlledBallCollisionTriggered();
  if (controlledBallCollision)
    CastPlayer()->ResetControlledBallCollisionTrigger();
  if (enableControlledBallCollisions && controlledBallCollision && currentAnim->touchFrame == -1 &&
      !CarrierShieldsBall()) {
    if (player->GetDebug())
      printf("HIT: controlledcollision\n");
    Vector3 currentBallVec = match->GetBall()->GetMovement();
    radian nextBodyAngle = startAngle + currentAnim->anim->GetOutgoingAngle() +
                           currentAnim->anim->GetOutgoingBodyAngle() +
                           currentAnim->rotationSmuggle.end;

    radian xRot = 0;
    radian yRot = 0;
    Vector3 touchVec =
        GetTrapVector(match, CastPlayer(), nextStartPos, nextStartAngle, nextBodyAngle,
                      CalculateOutgoingMovement(currentAnim->positions), currentAnim,
                      currentAnim->frameNum, spatialState, decayingPositionOffset, xRot, yRot);
    if (currentAnim->originatingCommand.modifier & e_PlayerCommandModifier_KnockOn) {
      touchVec *= 1.35f;  // 1.2f;
    }

    float bumpyRideBias = 0.0f;
    touchVec = touchVec * (1.0f - bumpyRideBias) + currentBallVec * bumpyRideBias;
    if (player->GetDebug() && bumpyRideBias > 0.01f)
      printf("bumpyridebias (controlledcollision): %f\n", bumpyRideBias);

    match->GetBall()->Touch(touchVec);
    match->GetBall()->SetRotation(xRot, yRot, 0, 0.2f * (1.0f - bumpyRideBias));  // 0.9
    match->GetBall()->TriggerBallTouchSound(
        pow(NormalizedClamp(touchVec.GetLength(), 4.0f, 40.0f), 0.7f));

    team->SetLastTouchPlayer(CastPlayer(), GetTouchTypeForBodyPart(currentAnim->anim->GetVariable(
                                               "touch_bodypart")));  //, e_TouchType_Accidental);
    CastPlayer()->UpdatePossessionStats(false);
  }
  // ---------------------- / EXPERIMENTAL ------------------------------------------------

  if (currentAnim->touchFrame == currentAnim->frameNum) {
    Vector3 desiredBallPosition;
    std::static_pointer_cast<FootballAnimationExtension>(
        currentAnim->anim->GetExtension("football"))
        ->GetTouchPos(currentAnim->touchFrame, desiredBallPosition);
    float desiredBallHeight = desiredBallPosition.coords[2];

    const bool closeGroundTouch=AI_UseCloseTouchControl(CastPlayer()) &&
        match->GetLastTouchPlayer()==CastPlayer() &&
        currentAnim->functionType==e_FunctionType_BallControl;
    float touchableDistance = closeGroundTouch ? .78f : .4f;

    float fullBallDistance =
        (match->GetBall()->Predict(0) - (currentAnim->touchPos + currentAnim->positionOffset))
            .GetLength();

    if (Verbose()) {
      // may not be 0 anymore because of variable ball timestep *update: no more var ball timestep
      if (fullBallDistance > 0.01f)
        printf("ballDistance: %f, touchableDistance: %f\n", fullBallDistance, touchableDistance);
      // match->GetBall()->Predict(1).Print();
      // match->GetBall()->Predict(10).Print();
      // currentAnim->touchPos.Print();
      //  SetYellowDebugPilon((currentAnim->touchPos).Get2D());
      //  SetGreenDebugPilon((currentAnim->touchPos + currentAnim->positionOffset).Get2D());
      //  SetRedDebugPilon(match->GetBall()->Predict(0).Get2D());
    }

    if (currentAnim->anim->GetVariable("incoming_retain_state") != "") {
      fullBallDistance = 0.0f;
      touchableDistance = 1.0f;
    }

    float bumpyRideBias = fullBallDistance / touchableDistance;
    bumpyRideBias = clamp(bumpyRideBias - 0.001f, 0.0f, 1.0f);
    bumpyRideBias = curve(bumpyRideBias, 1.0f);
    bumpyRideBias = curve(bumpyRideBias, 0.5f);
    Vector3 currentBallVec = match->GetBall()->GetMovement();

    // 2027.55: a save needs the glove on the ball. touchPos is where the ball was expected to be,
    // so the test above says nothing about the hands: a dive at a shot nobody could reach
    // (missDiveReach) still turned the ball back a metre or more away from him. The clip knows
    // where its hands meet the ball; the arms are drawn up to ufg::kGloveReach further
    // (ApplyKeeperHandIK), beyond that the ball goes past him.
    if (currentAnim->functionType == e_FunctionType_Deflect && match->GetBallRetainer() != player &&
        currentAnim->positions.size() > (unsigned int)currentAnim->frameNum) {
      const Vector3 body = startPos + currentAnim->positions.at(currentAnim->frameNum) +
                           currentAnim->actionSmuggleOffset + currentAnim->actionSmuggleSustainOffset +
                           currentAnim->movementSmuggleOffset;
      Quaternion ignored;
      Vector3 travelled;  // the clip's ball includes the way he has travelled in it, body too
      currentAnim->anim->GetKeyFrame("player", currentAnim->frameNum, ignored, travelled);
      const Vector3 glove =
          body.Get2D() + (desiredBallPosition - travelled.Get2D())
                             .GetRotated2D(startAngle + currentAnim->rotationSmuggleOffset);
      const Vector3 gap = match->GetBall()->Predict(0) - glove;
      const bool reached = ufg::GloveReaches(gap.Get2D().GetLength(), gap.coords[2]) &&
                           std::fabs(match->GetBall()->Predict(0).coords[0]) < pitchHalfW + .11f;
      if (ufg::shotstats::Enabled())
        printf("[glove] t=%lu team=%d gap=%.2f z=%.2f %s %s\n", match->GetActualTime_ms(),
               team->GetID(), gap.Get2D().GetLength(), gap.coords[2], reached ? "saved" : "PAST",
               currentAnim->anim->GetName().c_str());
      if (!reached)
        fullBallDistance = touchableDistance + 1.0f;
    }

    if (fullBallDistance < touchableDistance && CarrierShieldsBall())
      fullBallDistance = touchableDistance + 1.0f;  // he reaches in and does not get it

    if (fullBallDistance < touchableDistance &&
        fabs(desiredBallHeight - match->GetBall()->Predict(0).coords[2]) < 1.0f) {
      radian nextBodyAngle = startAngle + currentAnim->anim->GetOutgoingAngle() +
                             currentAnim->anim->GetOutgoingBodyAngle() +
                             currentAnim->rotationSmuggle.end;

      if (currentAnim->functionType == e_FunctionType_Trap ||
          (currentAnim->functionType == e_FunctionType_BallControl &&
           CastPlayer()->HasPossession() == false)) {
        // printf("trap!\n");
        radian xRot = 0;
        radian yRot = 0;
        Vector3 touchVec =
            GetTrapVector(match, CastPlayer(), nextStartPos, nextStartAngle, nextBodyAngle,
                          CalculateOutgoingMovement(currentAnim->positions), currentAnim,
                          currentAnim->frameNum, spatialState, decayingPositionOffset, xRot, yRot);
        if (currentAnim->originatingCommand.modifier & e_PlayerCommandModifier_KnockOn) {
          touchVec *= 1.35f;
        }

        touchVec = touchVec * (1.0f - bumpyRideBias) + currentBallVec * bumpyRideBias;
        if (player->GetDebug() && bumpyRideBias > 0.01f)
          printf("bumpyridebias (trap): %f\n", bumpyRideBias);

        match->GetBall()->Touch(touchVec);
        match->GetBall()->SetRotation(xRot, yRot, 0, 0.5f * (1.0f - bumpyRideBias));

        team->SetLastTouchPlayer(
            CastPlayer(),
            GetTouchTypeForBodyPart(currentAnim->anim->GetVariable("touch_bodypart")));
        match->GetMatchData()->RecordBallTouch(team->GetID());
        CastPlayer()->UpdatePossessionStats(false);
      }

      else if (currentAnim->functionType == e_FunctionType_BallControl) {
        radian xRot = 0;
        radian yRot = 0;
        Vector3 touchVec = GetBallControlVector(
            match->GetBall(), CastPlayer(), nextStartPos, nextStartAngle, nextBodyAngle,
            CalculateOutgoingMovement(currentAnim->positions), currentAnim, currentAnim->frameNum,
            spatialState, decayingPositionOffset, xRot, yRot);
        if (currentAnim->originatingCommand.modifier & e_PlayerCommandModifier_KnockOn) {
          touchVec *= 1.35f;
        }

        touchVec = touchVec * (1.0f - bumpyRideBias) + currentBallVec * bumpyRideBias;
        if (player->GetDebug() && bumpyRideBias > 0.01f)
          printf("bumpyridebias (ballcontrol): %f\n", bumpyRideBias);

        match->GetBall()->Touch(touchVec);
        match->GetBall()->SetRotation(xRot, yRot, 0, 0.6f * (1.0f - bumpyRideBias));  // 1.0

        team->SetLastTouchPlayer(
            CastPlayer(),
            GetTouchTypeForBodyPart(currentAnim->anim->GetVariable("touch_bodypart")));
        match->GetMatchData()->RecordBallTouch(team->GetID());
        CastPlayer()->UpdatePossessionStats(false);
      }

      else if (currentAnim->functionType == e_FunctionType_ShortPass ||
               currentAnim->functionType == e_FunctionType_LongPass ||
               currentAnim->functionType == e_FunctionType_HighPass) {
        Vector3 ballDirection = currentAnim->originatingCommand.touchInfo.desiredDirection;
        float ballPower = currentAnim->originatingCommand.touchInfo.desiredPower;
        Player* targetPlayer = currentAnim->originatingCommand.touchInfo.targetPlayer;
        Vector3 inputDirection = currentAnim->originatingCommand.touchInfo.inputDirection;
        if (CastPlayer()->GetExternalController())
          inputDirection = CastPlayer()->GetExternalController()->GetDirection();

        // refine/change target, if new target is close enough to old target

        // targetPlayer = 0;//currentAnim->originatingCommand.touchInfo.targetPlayer;
        Vector3 tmpBallDirection = ballDirection;
        float tmpBallPower = ballPower;
        Player* tmpTargetPlayer = nullptr;
        Player* forcedTargetPlayer = currentAnim->originatingCommand.touchInfo.forcedTargetPlayer;
        if (forcedTargetPlayer && (!forcedTargetPlayer->IsActive() || forcedTargetPlayer == CastPlayer() ||
                                   forcedTargetPlayer->GetTeamID() != team->GetID())) {
          forcedTargetPlayer = nullptr;
        }
        AI_GetPass(CastPlayer(), currentAnim->originatingCommand.desiredFunctionType,
                   inputDirection, currentAnim->originatingCommand.touchInfo.inputPower,
                   currentAnim->originatingCommand.touchInfo.autoDirectionBias,
                   currentAnim->originatingCommand.touchInfo.autoPowerBias, tmpBallDirection,
                   tmpBallPower, tmpTargetPlayer,
                   forcedTargetPlayer);
        float maxDeviationAngle = 0.15f * pi;
        radian angleDiff = tmpBallDirection.Get2D().GetAngle2D(ballDirection.Get2D());
        if (fabs(angleDiff) <= maxDeviationAngle) {
          ballDirection = tmpBallDirection;
          ballPower = tmpBallPower;
          targetPlayer = tmpTargetPlayer;
        } else if (fabs(angleDiff) < 2.0f * maxDeviationAngle) {
          // get as close as possible
          float clampedAngleDiff = clamp(angleDiff, -maxDeviationAngle, maxDeviationAngle);
          // SetYellowDebugPilon(GetTouchPos() + ballDirection * 3);
          ballDirection = ballDirection.GetRotated2D(clampedAngleDiff);
          // SetGreenDebugPilon(GetTouchPos() + ballDirection * 3);

          if (tmpTargetPlayer != targetPlayer) {
            // if we can't make it to our refined target at all, just stick with original ballpower
            // (think about refined target at ~180 deg, would be weird to pass forward with the
            // power of that (unreachable) target)
            float refinedBias = NormalizedClamp(fabs(clampedAngleDiff), 0.0f, fabs(angleDiff));
            ballPower = ballPower * (1.0f - refinedBias) + tmpBallPower * refinedBias;
            targetPlayer = tmpTargetPlayer;  // new, and removed line below
          } else {
            ballPower = tmpBallPower;
          }

        }  // else: just stick to original

        if (targetPlayer&&!(currentAnim->originatingCommand.modifier&e_PlayerCommandModifier_MobileLoftVector))
          team->SelectPlayer(targetPlayer);
        // if (targetPlayer) SetGreenDebugPilon(targetPlayer->GetPosition());

        float zcurve = 0.0f;
        Vector3 touchVec = ballDirection * 36 * (ballPower + 0.3f);

        if (_PassFiddlingEnabled()) {
          // SetGreenDebugPilon(match->GetBall()->Predict(0).Get2D() + touchVec.Get2D() * 0.4f);

          touchVec = GetBestPossibleTouch(touchVec, currentAnim->functionType);

          // add a little curve for aesthetics & realism
          radian bodyTouchAngle = spatialState.bodyDirectionVec.GetAngle2D(touchVec) / pi;
          if (fabs(bodyTouchAngle) > 0.5f)
            bodyTouchAngle = (1.0f - fabs(bodyTouchAngle)) * signSide(bodyTouchAngle);
          bodyTouchAngle *= 2.0f;
          // printf("bodyTouchAngle: %f\n", bodyTouchAngle);
          radian amount = bodyTouchAngle * 0.25f;
          if (currentAnim->functionType == e_FunctionType_HighPass)
            amount *= 0.2f;
          touchVec.Rotate2D(amount *
                            (0.4f + 0.6f * NormalizedClamp(touchVec.GetLength(), 0.0f, 70.0f)));
          zcurve = amount * -340;  //-600;

          // SetRedDebugPilon(match->GetBall()->Predict(0).Get2D() + touchVec.Get2D() * 0.4f);
        }

        touchVec = touchVec * (1.0f - bumpyRideBias) + currentBallVec * bumpyRideBias;
        if (player->GetDebug() && bumpyRideBias > 0.01f)
          printf("bumpyridebias (pass): %f\n", bumpyRideBias);

        float mobileWhip=0.f;  // sidespin planned for a mobile cross (applied below)
        if(currentAnim->originatingCommand.modifier&e_PlayerCommandModifier_MobileLoftVector){
          const auto& intent=currentAnim->originatingCommand.touchInfo;
          if(ufg::MobileOwnHalf(player->GetPosition().coords[0],team->GetSide())){
            // Outgoing velocity only; the current kick clip/touch frame is retained.
            touchVec=ufg::MobileClearanceVelocity(spatialState.bodyDirectionVec,intent.mobileInputVector,team->GetSide(),intent.mobileInputCharge);
            targetPlayer=nullptr;
          }else{
            Player* receiver=intent.forcedTargetPlayer;
            if(!receiver||!receiver->IsActive()||receiver==CastPlayer()||receiver->GetTeamID()!=team->GetID())receiver=nullptr;
            const Vector3 target=receiver?ufg::MobileCrossTarget(receiver->GetPosition(),receiver->GetMovement(),team->GetSide(),pitchHalfW):Vector3((pitchHalfW-5.5f)*-team->GetSide(),0,1.45f);
            const Vector3 origin=match->GetBall()->Predict(0);BallPhysicsConfig physics;physics.wind=match->GetBall()->GetWeatherWind();physics.wetness=match->GetBall()->GetWeatherWetness();
            const float duration=std::clamp(.85f+(target-origin).Get2D().GetLength()*.025f,1.f,2.15f);
            // 2026.21.3: crosses from wide whip in towards goal (in-swinger).
            // Sidespin 80 bends a 30 m-wide cross ~4 m; the solver still lands it
            // on target (< 2 cm, checked offline with the game's ball physics).
            const float attackX=float(-team->GetSide());
            const float whip=std::fabs(origin.coords[1])>8.f?(origin.coords[1]*attackX>0.f?-80.f:80.f):0.f;
            mobileWhip=whip;
            touchVec=ufg::MobileFlightVelocity(origin,target,duration,physics);
            for(int refine=0;refine<3;refine++){
              const Vector3 unit=touchVec.GetNormalized(Vector3(0));const float rate=std::min(touchVec.GetLength(),15.f)*-1.3f;
              const Vector3 spin=ufg::ProjectedKickSpin(match->GetBall()->GetSpinForKickProjection(),Vector3(unit.coords[1]*rate,unit.coords[0]*rate,zcurve+whip),.9f*(1.f-bumpyRideBias));
              touchVec=ufg::MobileFlightVelocity(origin,target,duration,physics,spin);
            }targetPlayer=receiver;
          }
          if(targetPlayer)team->SelectPlayer(targetPlayer);
        }

        // UFG_MOBILE_PASS_BEGIN: preserve the original kick/animation contact.
        const auto& mobileIntent=currentAnim->originatingCommand.touchInfo;
        Vector3 passGuideTarget=targetPlayer?targetPlayer->GetPosition()+targetPlayer->GetMovement()*.5f:Vector3(0);
        if((currentAnim->originatingCommand.modifier&e_PlayerCommandModifier_MobileGesturePass)&&targetPlayer){
          const Vector3 origin=match->GetBall()->Predict(0);
          const bool driven=(mobileIntent.mobileInputFlags&ufg::MobileDrivenFlag)!=0;
          const bool through=(mobileIntent.mobileInputFlags&ufg::MobileThroughFlag)!=0||currentAnim->functionType==e_FunctionType_LongPass;
          Vector3 target=targetPlayer->GetPosition()+targetPlayer->GetMovement()*.5f;
          if(mobileIntent.mobileTargetValid)target=mobileIntent.mobileTarget;  // aimed set piece
          else if(through){std::vector<Player*> opponents;match->GetTeam(1-team->GetID())->GetActivePlayers(opponents);
            target=ufg::MobileThroughTarget(origin,targetPlayer,team->GetSide(),opponents,mobileIntent.mobileInputCharge);}
          BallPhysicsConfig physics;physics.wind=match->GetBall()->GetWeatherWind();physics.wetness=match->GetBall()->GetWeatherWetness();
          passGuideTarget=target;
          touchVec=ufg::MobileGesturePassVelocity(origin,target,driven,physics);
          for(int refine=0;refine<2;refine++){
            const Vector3 unit=touchVec.GetNormalized(Vector3(0));const float rate=std::min(touchVec.GetLength(),15.f)*(driven?3.5f:-1.3f);
            const Vector3 spin=ufg::ProjectedKickSpin(match->GetBall()->GetSpinForKickProjection(),Vector3(unit.coords[1]*rate,unit.coords[0]*rate,zcurve),.9f*(1.f-bumpyRideBias));
            touchVec=ufg::MobileGesturePassVelocity(origin,target,driven,physics,spin);
          }
        }
        // UFG_MOBILE_PASS_END
        if (!std::isfinite(touchVec.coords[0]) || !std::isfinite(touchVec.coords[1]) ||
            !std::isfinite(touchVec.coords[2])) {
          touchVec = Vector3(0);
        }
        match->GetBall()->Touch(touchVec);
        match->GetBall()->TriggerBallTouchSound(
            std::pow(NormalizedClamp(touchVec.GetLength(), 4.0f, 40.0f), 0.7f));

        float forwardness = 3.5f;
        if (currentAnim->functionType == e_FunctionType_HighPass)
          forwardness = -1.3f;
        radian xRot = touchVec.GetNormalized(0).coords[1] *
                      (clamp(touchVec.GetLength(), 0.0, 15.0) * forwardness);
        radian yRot = touchVec.GetNormalized(0).coords[0] *
                      (clamp(touchVec.GetLength(), 0.0, 15.0) * forwardness);
        match->GetBall()->SetRotation(xRot, yRot, zcurve + mobileWhip, 0.9f * (1.0f - bumpyRideBias));

        team->SetLastTouchPlayer(
            CastPlayer(),
            GetTouchTypeForBodyPart(currentAnim->anim->GetVariable("touch_bodypart")));
        match->GetMatchData()->AddPassAttempt(team->GetID());
        {
          // 2027.33: a cross - a high ball from a wide position in the attacking final third.
          const Vector3 from = player->GetPosition();
          if (currentAnim->functionType == e_FunctionType_HighPass &&
              std::fabs(from.coords[1]) > pitchHalfH - 16.0f &&
              from.coords[0] * -team->GetSide() > pitchHalfW - 30.0f)
            match->GetMatchData()->RecordCross(team->GetID());
        }
        team->NotifyMobilePass(CastPlayer(),targetPlayer);
        if (targetPlayer && team->GetHumanGamerCount() > 0) {
          const Vector3 from = match->GetBall()->Predict(0);
          ufg::passLineFromX.store(from.coords[0]);
          ufg::passLineFromY.store(from.coords[1]);
          ufg::passLineToX.store(passGuideTarget.coords[0]);
          ufg::passLineToY.store(passGuideTarget.coords[1]);
          ufg::passLineStart.store(ufg::crowdTimeSeconds.load());
        }
        if (currentAnim->functionType == e_FunctionType_ShortPass &&
            (currentAnim->originatingCommand.modifier & e_PlayerCommandModifier_OneTwo)) {
          team->GetController()->ApplyAttackingRun(CastPlayer());
        }
        CastPlayer()->UpdatePossessionStats(false);
        if (targetPlayer)
          targetPlayer->UpdatePossessionStats(false);
      }

      else if (currentAnim->functionType == e_FunctionType_Shot) {
        // alter direction, if neeeded
        Vector3 ballDirection = currentAnim->originatingCommand.touchInfo.desiredDirection;
        Vector3 inputDirection = currentAnim->originatingCommand.touchInfo.inputDirection;
        // 2027.55: a stick let go during the wind-up keeps the corner chosen with the button.
        if (CastPlayer()->GetExternalController() &&
            (CastPlayer()->GetExternalController()->GetDirection().GetLength() > .3f ||
             !AI_IsTouchPlayer(CastPlayer())))
          inputDirection = CastPlayer()->GetExternalController()->GetDirection();
        // CPU shots carry their aim in desiredDirection and no stick input. With a zero
        // input AI_GetShotDirection aims at the centre of the goal, which pulled every
        // CPU shot (within 18 deg) back towards the keeper. Keep the CPU's chosen corner.
        const bool cpuAim = !CastPlayer()->GetExternalController() &&
                            inputDirection.GetLength() < 0.01f && ballDirection.GetLength() > 0.01f;
        Vector3 ballDirectionAltered =
            cpuAim ? ballDirection
                   : AI_GetShotDirection(CastPlayer(), inputDirection,
                                         currentAnim->originatingCommand.touchInfo.autoDirectionBias);

        // GetShotVector reads the command, so commit the bounded aim correction
        // before calculating trajectory, difficulty and spin.
        currentAnim->originatingCommand.touchInfo.desiredDirection =
            RefineShotDirection(ballDirection, ballDirectionAltered, 0.1f * pi);
        radian xRot = 0;
        radian yRot = 0;
        radian zRot = 0;
        Vector3 touchVec =
            GetShotVector(match, CastPlayer(), nextStartPos, nextStartAngle, nextBodyAngle,
                          CalculateOutgoingMovement(currentAnim->positions), currentAnim,
                          currentAnim->frameNum, spatialState, decayingPositionOffset, xRot, yRot,
                          zRot, currentAnim->originatingCommand.touchInfo.autoDirectionBias);

        touchVec = touchVec * (1.0f - bumpyRideBias) + currentBallVec * bumpyRideBias;
        if (player->GetDebug() && bumpyRideBias > 0.01f)
          printf("bumpyridebias (shot): %f\n", bumpyRideBias);

        if (!std::isfinite(touchVec.coords[0]) || !std::isfinite(touchVec.coords[1]) ||
            !std::isfinite(touchVec.coords[2])) {
          touchVec = Vector3(0);
        }
#ifdef __ANDROID__
        // 2027.47 swipe shot (penalty / free kick): the kick animation is the taker's own, the
        // flight is the one drawn on the screen (aim on the goal, power, curl).
        bool swipeShot = false;
        float swipeSpin = 0.f;
        {
          const auto& intent = currentAnim->originatingCommand.touchInfo;
          if ((intent.mobileInputFlags & ufg::MobileSwipeShotFlag) && intent.mobileTargetValid) {
            const Vector3 origin = match->GetBall()->Predict(0);
            const auto shot = ufg::training::SwipeShotVelocity(
                origin.coords[0], origin.coords[1], origin.coords[2], intent.mobileTarget.coords[0],
                intent.mobileKickSpeed > .5f, intent.mobileInputVector.coords[0],
                intent.mobileInputVector.coords[1], intent.mobileInputVector.coords[2],
                intent.mobileInputCharge, goalHalfWidth, goalHeight);
            const Vector3 swiped(shot.vx, shot.vy, shot.vz);
            if (std::isfinite(swiped.coords[0]) && std::isfinite(swiped.coords[1]) &&
                std::isfinite(swiped.coords[2])) {
              touchVec = swiped;
              swipeSpin = shot.spin;
              swipeShot = true;
            }
          }
        }
#endif
        ufg::crash::Notef("shot t=%lu team=%d spd=%.1f", match->GetActualTime_ms(), team->GetID(),
                          touchVec.GetLength() * 3.6f);
#ifdef __ANDROID__
        {
          const float shotSpdMs = touchVec.GetLength();
          if (shotSpdMs > 26.0f) {
            ufg::cameraimpact::Trigger(match->GetActualTime_ms(),
                                       clamp((shotSpdMs - 24.0f) * 0.055f, 0.22f, 0.62f), 180);
            match->AddExcitementBoost(clamp((shotSpdMs - 24.0f) * 0.045f, 0.18f, 0.55f), 1600);
          }
        }
#endif
        const bool cannon =
            currentAnim->originatingCommand.modifier & e_PlayerCommandModifier_PowerShot;
        if (cannon) {
          ufg::cannonAimStamp.store(-10.f);
#ifdef __ANDROID__
          ufg::cameraimpact::Trigger(match->GetActualTime_ms(), .85f, 240);
#endif
          match->AddExcitementBoost(.6f, 2200);
        }
        match->GetBall()->Touch(touchVec);
        bool placed = false;
#ifdef __ANDROID__
        if (swipeShot)
          match->GetBall()->SetRotation(Vector3(0.f, 0.f, swipeSpin), 1.f);
        else
#endif
          placed = bumpyRideBias < .2f &&
                   PlaceShot(touchVec, decayingPositionOffset.GetLength(), cpuAim);
#ifdef __ANDROID__
        if (!swipeShot && !placed)
#else
        if (!placed)
#endif
        match->GetBall()->SetRotation(xRot, yRot, zRot, 0.7f * (1.0f - bumpyRideBias));
        if (ufg::shotstats::Enabled())
          ufg::shotstats::Add(touchVec.GetLength());
        match->GetBall()->TriggerBallTouchSound(
            cannon ? 1.5f : pow(NormalizedClamp(touchVec.GetLength(), 4.0f, 40.0f), 0.7f));

        team->SetLastTouchPlayer(
            CastPlayer(),
            GetTouchTypeForBodyPart(currentAnim->anim->GetVariable("touch_bodypart")));
        match->GetMatchData()->AddShot(team->GetID());
        const bool normalTouchShot=AI_IsTouchPlayer(CastPlayer())&&match->IsInPlay()&&
            !match->IsInSetPiece()&&match->GetBall()->Predict(0).coords[2]<=.5f&&bumpyRideBias<.05f&&
            ResolveShotStyle((currentAnim->originatingCommand.modifier&e_PlayerCommandModifier_Chip)!=0,
                (currentAnim->originatingCommand.modifier&e_PlayerCommandModifier_Finesse)!=0)==ShotStyle::Normal;
        match->SetMobilePowerShot(ufg::RecordPowerShot(normalTouchShot,
            currentAnim->originatingCommand.touchInfo.desiredPower,touchVec.GetLength(),
            (Vector3(pitchHalfW*-team->GetSide(),0,0)-player->GetPosition().Get2D()).GetLength(),
            match->GetActualTime_ms(),team->GetID(),player->GetID()));
        match->AddExcitementBoost(0.35f, 2000);

        // Shot on target: walk the ball's own physics prediction (gravity, drag, bounce and
        // the spin just applied) to the goal line. 2026.21.14: the old straight-line projection
        // ignored gravity and spin, so dipping long shots counted as "over the bar".
        {
          const float goalX = pitchHalfW * -team->GetSide();
          const float side = goalX > 0 ? 1.f : -1.f;
          Vector3 previous = match->GetBall()->Predict(0);
          for (int t = 10; t < 2990; t += 10) {
            const Vector3 p = match->GetBall()->Predict(t);
            if ((p.coords[0] - goalX) * side >= 0.f && (previous.coords[0] - goalX) * side < 0.f) {
              const float dx = p.coords[0] - previous.coords[0];
              const float k = std::fabs(dx) > 1e-5f ? (goalX - previous.coords[0]) / dx : 0.f;
              const float y_at_goal = previous.coords[1] + (p.coords[1] - previous.coords[1]) * k;
              const float z_at_goal = previous.coords[2] + (p.coords[2] - previous.coords[2]) * k;
              if (ufg::shotstats::Enabled())
                printf("[shot] t=%lu team=%d dist=%.1f speed=%.1f y=%.2f z=%.2f cpuAim=%d\n",
                       match->GetActualTime_ms(), team->GetID(),
                       std::fabs(goalX - match->GetBall()->Predict(0).coords[0]), touchVec.GetLength(),
                       y_at_goal * -team->GetSide(), z_at_goal, (int)cpuAim);
              const float shotDist = std::fabs(goalX - match->GetBall()->Predict(0).coords[0]);
              const float launchKmh = touchVec.GetLength() * 3.6f;
              if (shotDist >= 18.0f && launchKmh >= 100.0f) {
                match->AddExcitementBoost(0.78f, 3200);
              }
              if (fabs(y_at_goal) < goalHalfWidth && z_at_goal > 0.0f && z_at_goal < goalHeight) {
                match->GetMatchData()->AddShotOnTarget(team->GetID());
                match->AddExcitementBoost(0.65f, 2800);
                float keeperY = 0.0f;
                for (const auto& opp : match->GetTeam(1 - team->GetID())->GetAllPlayers())
                  if (opp->IsActive() && opp->GetFormationEntry().role == e_PlayerRole_GK)
                    keeperY = opp->GetPosition().coords[1];
                const float diff = match->GetMatchDifficulty();
                const ufg::ShotTelemetry tel = ufg::EvaluateShotTelemetry(
                    match->GetBall()->Predict(0), touchVec, goalX, goalHalfWidth, goalHeight,
                    keeperY, 0.28f - diff * 0.10f, 7.2f + diff * 2.0f, 2.05f);
                ufg::crash::Notef("shot-tel kmh=%.0f cross=%.0f t=%.2f reach=%d margin=%.2f",
                                  tel.launchSpeedKmh, tel.crossingSpeedKmh, tel.flightTimeSec,
                                  int(tel.keeperReachable), tel.keeperMarginM);
              }
              break;
            }
            previous = p;
          }
        }
      }

      else if (currentAnim->functionType == e_FunctionType_Interfere) {
        radian xRot = 0;
        radian yRot = 0;
        Vector3 touchVec =
            GetTrapVector(match, CastPlayer(), nextStartPos, nextStartAngle, nextBodyAngle,
                          CalculateOutgoingMovement(currentAnim->positions), currentAnim,
                          currentAnim->frameNum, spatialState, decayingPositionOffset, xRot, yRot);
        // UFG_CONTROLLED_TACKLE_BEGIN
        const bool controlled = AI_IsActivePressure(CastPlayer()) &&
            match->GetBall()->Predict(0).coords[2] <= .5f &&
            (match->GetBall()->Predict(0).Get2D() - spatialState.position).GetLength() <= 1.45f;
        if (controlled) {
          const Vector3 controlDirection = currentAnim->originatingCommand.desiredDirection
              .GetNormalized(spatialState.directionVec);
          const float skill = clamp(CastPlayer()->GetStat("technical_standingtackle"), 0.f, 1.f);
          const float speed = clamp(player->GetFloatVelocity() * .65f + 1.6f, 2.f, 3.8f);
          touchVec = touchVec * (.35f + .25f * skill) + controlDirection * speed * (.65f - .25f * skill);
          touchVec.coords[2] = random(.04f, .22f);
        } else {
          touchVec = touchVec * .5f +
              (match->GetBall()->Predict(0).Get2D() - spatialState.position).GetNormalized(spatialState.directionVec) * 4.f +
              Vector3(0, 0, random(.5f, 1.5f));
        }
        // UFG_CONTROLLED_TACKLE_END

        touchVec = touchVec * (1.0f - bumpyRideBias) + currentBallVec * bumpyRideBias;
        if (player->GetDebug() && bumpyRideBias > 0.01f)
          printf("bumpyridebias (interfere): %f\n", bumpyRideBias);

        if (!std::isfinite(touchVec.coords[0]) || !std::isfinite(touchVec.coords[1]) ||
            !std::isfinite(touchVec.coords[2])) {
          touchVec = Vector3(0);
        }
        match->GetBall()->Touch(touchVec);
        match->GetBall()->SetRotation(xRot, yRot, 0.3f * (1.0f - bumpyRideBias));
        team->SetLastTouchPlayer(CastPlayer(), controlled ? e_TouchType_Intentional_Nonkicked : e_TouchType_Accidental);
        if (controlled) match->GetMatchData()->RecordBallTouch(team->GetID());
        if (controlled && CastPlayer()->GetExternalController())
          CastPlayer()->SetTackleWinTime_ms(match->GetActualTime_ms());
      }

      else if (currentAnim->functionType == e_FunctionType_Deflect) {
        bool canRetain = true;  // can we grab hold of the ball?
        if (currentAnim->anim->GetVariable("outgoing_retain_state").compare("") == 0)
          canRetain = false;  // not the right anim, hopeless!
        if (match->GetBallRetainer() != 0)
          canRetain = false;  // somebody is already holding the ball :( (dafuq, this should not
                              // happen, right?)

        float veloDifficulty = NormalizedClamp(
            (match->GetBall()->GetMovement() - player->GetMovement()).GetLength(), 0.0f, 40.0f);
        const float shotSpdNow = match->GetBall()->GetMovement().GetLength();
        if (shotSpdNow > 24.f)
          veloDifficulty = std::min(1.f, veloDifficulty * 1.28f);
        float reactionDifficulty = 0.0f;
        Player* lastTouchPlayer = match->GetTeam(abs(team->GetID() - 1))->GetLastTouchPlayer();
        if (lastTouchPlayer) {
          reactionDifficulty = std::pow(
              lastTouchPlayer->GetLastTouchBias(1200 - player->GetStat("physical_reaction") * 400),
              0.6f);
        }
        // UFG 2027: a ball arriving at the keeper's body is held far more often than a stretch
        // save (CPU logs: about one shot in seven was caught). Better handling lowers the bar.
        const float atBody = (match->GetBall()->Predict(0).Get2D() - spatialState.position).GetLength();
        const float handling = clamp(CastPlayer()->GetStat("technical_ballcontrol"), 0.0f, 1.0f);
        const float closeBlast = (shotSpdNow > 22.0f && atBody < 0.85f) ? 0.14f : 0.0f;
        const float holdBar = (atBody < 0.65f ? 0.25f - 0.05f * handling : 0.44f) + closeBlast;
        if ((1.0f - veloDifficulty) * (1.0f - reactionDifficulty) < holdBar)
          canRetain = false;  // too hard!
        if (Verbose())
          printf("deflect: velodiff: %f, reactiondiff: %f, total diff inv: %f\n", veloDifficulty,
                 reactionDifficulty, (1.0f - veloDifficulty) * (1.0f - reactionDifficulty));

        match->GetMatchData()->RecordSave(team->GetID());  // 2027.33 (only after a shot)
        if (ufg::shotstats::Enabled())
          printf("[save] t=%lu team=%d speed=%.1f retain=%d ball=(%.1f,%.1f,%.1f) gk=(%.1f,%.1f)\n",
                 match->GetActualTime_ms(), team->GetID(), match->GetBall()->GetMovement().GetLength(),
                 (int)canRetain, match->GetBall()->Predict(0).coords[0], match->GetBall()->Predict(0).coords[1],
                 match->GetBall()->Predict(0).coords[2], player->GetPosition().coords[0], player->GetPosition().coords[1]);
        if (canRetain) {
          match->SetBallRetainer(CastPlayer());
        } else {
          Vector3 currentBallMovement = match->GetBall()->GetMovement().Get2D();
          Vector3 playerMovement = spatialState.movement;
          // UFG 2027: parry wide, towards the near flank / out for a corner, instead of back into
          // the middle of the box where every rebound became a tap-in.
          const float ballY = match->GetBall()->Predict(0).coords[1];
          const float wide = std::fabs(ballY) > 0.3f ? (ballY > 0 ? 1.0f : -1.0f)
                                                    : (random(0, 1) < .5f ? -1.0f : 1.0f);
          Vector3 touchVec =
              (-currentBallMovement * 0.1f + playerMovement * 1.2f +
               Vector3(-team->GetSide(), 0, 0) * 2.2f + Vector3(0, wide * 3.6f, 0))
                  .GetNormalized(0) *
              (currentBallMovement.GetLength() * 0.3f + playerMovement.GetLength() * 2.5f);
          touchVec.coords[2] += 1.2f;

          touchVec = touchVec * (1.0f - bumpyRideBias) + currentBallVec * bumpyRideBias;
          if (Verbose() && bumpyRideBias > 0.01f)
            printf("bumpyridebias (deflect): %f\n", bumpyRideBias);

          match->GetBall()->Touch(touchVec);
          match->GetBall()->SetRotation(0, 0, 0, 0.2f * (1.0f - bumpyRideBias));
        }
        team->SetLastTouchPlayer(CastPlayer(), e_TouchType_Accidental);
      }

      else if (currentAnim->functionType == e_FunctionType_Sliding) {
        Vector3 touchVec = GetVectorFromString(currentAnim->anim->GetVariable("balldirection"))
                               .GetRotated2D(spatialState.angle);
        touchVec = touchVec * 6.0f + match->GetBall()->GetMovement() * -0.28f;
        touchVec += Vector3(0, 0, 6);

        touchVec = touchVec * (1.0f - bumpyRideBias) + currentBallVec * bumpyRideBias;
        if (player->GetDebug() && bumpyRideBias > 0.01f)
          printf("bumpyridebias (sliding): %f\n", bumpyRideBias);

        match->GetBall()->Touch(touchVec);

        team->SetLastTouchPlayer(CastPlayer(), e_TouchType_Accidental);
      }
    }
  }

  if (match->GetBallRetainer() == player) {
    if ((currentAnim->touchFrame <= currentAnim->frameNum &&
         currentAnim->anim->GetVariable("outgoing_retain_state") != "") ||
        (currentAnim->touchFrame > currentAnim->frameNum &&
         currentAnim->anim->GetVariable("incoming_retain_state") != "") ||
        (currentAnim->anim->GetVariable("incoming_retain_state") != "" &&
         currentAnim->anim->GetVariable("outgoing_retain_state") != "")) {
      // find body part the ball is stuck to (superglue powers)
      NodeMap::iterator iter =
          nodeMap.find(currentAnim->anim->GetVariable("outgoing_retain_state"));
      if (iter == nodeMap.end())
        iter = nodeMap.find(currentAnim->anim->GetVariable("incoming_retain_state"));
      assert(iter != nodeMap.end());
      boost::intrusive_ptr<Node> bodyPart = iter->second;
      match->GetBall()->Touch(Vector3(0));
      match->GetBall()->SetRotation(0, 0, 0, 1.0);
      Vector3 held = bodyPart->GetDerivedPosition() +
                     bodyPart->GetDerivedRotation() * Vector3(0, 0, -0.36f);
      // UFG 2026.21.2: with both hands together (catch/hold poses) the ball
      // sits between the palms instead of hanging off one forearm.
      const auto leftArm = nodeMap.find("left_elbow"), rightArm = nodeMap.find("right_elbow");
      if (leftArm != nodeMap.end() && rightArm != nodeMap.end()) {
        const Vector3 leftHand = leftArm->second->GetDerivedPosition() +
                                 leftArm->second->GetDerivedRotation() * Vector3(0, 0, -0.30f);
        const Vector3 rightHand = rightArm->second->GetDerivedPosition() +
                                  rightArm->second->GetDerivedRotation() * Vector3(0, 0, -0.30f);
        if ((leftHand - rightHand).GetLength() < 0.6f) {
          const float blend = 1.0f - NormalizedClamp((leftHand - rightHand).GetLength(), 0.4f, 0.6f);
          held = held * (1.0f - blend) + (leftHand + rightHand) * 0.5f * blend;
        }
      }
      match->GetBall()->SetPosition(held);
      team->SetLastTouchPlayer(CastPlayer(), e_TouchType_Intentional_Nonkicked);
    } else {
      // no longer retaining
      match->SetBallRetainer(0);
    }
  }

  // action smuggle

  // start with +1, because we want to influence the first frame as well
  // as for finishing, finish with frameBias = 1.0, even if the last frame is 'spiritually' the
  // one-to-last, since the first frame of the next anim is actually 'same-tempered' as the current
  // anim's last frame. however, it works best to have all values 'done' at this one-to-last frame,
  // so the next anim can read out these correct (new starting) values.
  float frameBias =
      (currentAnim->frameNum + 1) / (float)(currentAnim->anim->GetEffectiveFrameCount() + 1);

  if (currentAnim->touchFrame != -1 && currentAnim->frameNum <= currentAnim->touchFrame) {
    // linear version *outdated*
    // spatialState.actionSmuggleMovement = currentAnim->actionSmuggle /
    // (float)(currentAnim->touchFrame - 1.0f); currentAnim->actionSmuggleOffset +=
    // spatialState.actionSmuggleMovement;

    // smooth version
    assert(currentAnim->touchFrame > 0.0f);
    const int entry = currentAnim->entryFrame;  // the frames that are really played
    const float played = float(currentAnim->touchFrame - entry + 1);
    float value = std::cos(((currentAnim->frameNum - entry) / played - 0.5f) * pi * 2.0f) + 1.0f;
    // if (player->GetDebug()) printf("cos: %f\n", value);
    //  add some linearity
    value = value * 0.1f + 0.9f;
    spatialState.actionSmuggleMovement =
        (currentAnim->actionSmuggle / played) * value * 100.0f;
    currentAnim->actionSmuggleOffset += spatialState.actionSmuggleMovement / 100.0f;

  } else {
    spatialState.actionSmuggleMovement = Vector3(0);
  }

  // movement smuggle

  if (currentAnim->touchFrame == -1 &&
      currentAnim->frameNum <=
          currentAnim->anim->GetEffectiveFrameCount()) {  // omit one frame, or balltouch will be
                                                          // influenced because of velo
    // linear version *outdated*
    // spatialState.movementSmuggleMovement = currentAnim->movementSmuggle /
    // (float)(currentAnim->anim->GetEffectiveFrameCount()); currentAnim->movementSmuggleOffset +=
    // spatialState.movementSmuggleMovement;

    // smooth version
    float value =
        std::cos((currentAnim->frameNum / (float)(currentAnim->anim->GetEffectiveFrameCount() + 1) -
                  0.5f) *
                 pi * 2.0f) +
        1.0f;
    // if (player->GetDebug()) printf("cos: %f\n", value);
    //  add some linearity
    value = value * 0.1f + 0.9f;
    spatialState.movementSmuggleMovement =
        (currentAnim->movementSmuggle / (float)(currentAnim->anim->GetEffectiveFrameCount() + 1)) *
        value * 100.0f;
    currentAnim->movementSmuggleOffset +=
        spatialState.movementSmuggleMovement * float(playedFrames) / 100.0f;
  } else {
    spatialState.movementSmuggleMovement = Vector3(0);
  }

  // rotation smuggle

  int beginRotationFrameCount =
      16;  // after this amount of frames, be ready with 'ease-in' rotation smuggle
  float cappedFrameBias =
      std::min(1.0f, (currentAnim->frameNum + 1) /
                         (float)std::min(beginRotationFrameCount,
                                         currentAnim->anim->GetEffectiveFrameCount() + 1));
  float beginFrameBias = cappedFrameBias;
  float endFrameBias = cappedFrameBias;
  if (currentAnim->touchFrame != -1) {
    // beginFrameBias ranges from 0 to 1 during frame 0 to (touchframe OR beginRotationFrameCount)
    // (depending on which comes first)
    beginFrameBias =
        std::min(1.0f, (currentAnim->frameNum - currentAnim->entryFrame + 1) /
                           (float)std::min(beginRotationFrameCount,
                                           currentAnim->touchFrame - currentAnim->entryFrame + 1));
    if (!allowPreTouchRotationSmuggle) {
      if (currentAnim->frameNum > currentAnim->touchFrame) {
        // end rotation smuggle starts after touch
        endFrameBias =
            (currentAnim->frameNum - currentAnim->touchFrame) /
            (float)(currentAnim->anim->GetEffectiveFrameCount() - currentAnim->touchFrame);
      } else {
        // no smuggle before touch
        endFrameBias = 0.0f;
      }
    }
  }
  currentAnim->rotationSmuggleOffset =
      currentAnim->rotationSmuggle.begin * (1.0f - beginFrameBias) +
      currentAnim->rotationSmuggle.end * endFrameBias;

  // ballretainer should not get out of 16 meter box

  if (match->GetBallRetainer() == player &&
      CastPlayer()->GetFormationEntry().role == e_PlayerRole_GK &&
      (match->IsInSetPiece() == false && match->IsInPlay() == true)) {
    if (match->GetBall()->Predict(0).coords[1] > 20.05f) {
      OffsetPosition(
          Vector3(0, clamp(20.05f - match->GetBall()->Predict(0).coords[1], -0.5f, 0.5f), 0) *
          0.3f);
    }
    if (match->GetBall()->Predict(0).coords[1] < -20.05f) {
      OffsetPosition(
          Vector3(0, clamp(-20.05f - match->GetBall()->Predict(0).coords[1], -0.5f, 0.5f), 0) *
          0.3f);
    }
    if (match->GetBall()->Predict(0).coords[0] * -team->GetSide() > -pitchHalfW + 16.4f) {
      OffsetPosition(Vector3(clamp((-pitchHalfW + 16.4f) -
                                       match->GetBall()->Predict(0).coords[0] * -team->GetSide(),
                                   -0.5f, 0.5f),
                             0, 0) *
                     -team->GetSide() * 0.3f);
    }
    // 2027.26: 0.1 m -> 0.6 m in front of the line and the whole overshoot corrected at once.
    // The soft 0.4 correction lagged a keeper walking backwards with the ball (5 m/s after the
    // 2027.26 run speed) by ~0.15 m, enough for the ball in his hands to cross his own line.
    if (match->GetBall()->Predict(0).coords[0] * -team->GetSide() < -pitchHalfW + 0.6f) {
      OffsetPosition(Vector3(clamp((-pitchHalfW + 0.6f) -
                                       match->GetBall()->Predict(0).coords[0] * -team->GetSide(),
                                   -0.5f, 0.5f),
                             0, 0) *
                     -team->GetSide());
    }
  }

  // next frame

  animApplyBuffer.frameNum = currentAnim->frameNum;
  ShowCannonAim();
  animApplyBuffer.entryFrame = currentAnim->entryFrame;

  if (currentAnim->positions.size() > (unsigned int)currentAnim->frameNum) {
    // printf("size: %i\n", currentAnim->positions.size());
    animApplyBuffer.position = startPos + currentAnim->positions.at(currentAnim->frameNum) +
                               currentAnim->actionSmuggleOffset +
                               currentAnim->actionSmuggleSustainOffset +
                               currentAnim->movementSmuggleOffset;
    animApplyBuffer.orientation = startAngle + currentAnim->rotationSmuggleOffset;
    // if (player->GetDebug()) printf("orient: %f, forced: %f, previousOrient: %f, timeDiff: %i\n",
    // desiredOrientation, enforcedOrientation, previousAnimApplyBuffer.orientation,
    // match->GetTimeSincePreviousProcess_ms());
    animApplyBuffer.noPos = true;
  } else {
    if (CastPlayer()->GetDebug())
      printf("ERROR: %u, %u (%s)\n", (unsigned int)currentAnim->positions.size(),
             (unsigned int)currentAnim->frameNum, currentAnim->anim->GetName().c_str());
    animApplyBuffer.position = startPos + currentAnim->actionSmuggleOffset +
                               currentAnim->actionSmuggleSustainOffset +
                               currentAnim->movementSmuggleOffset;
    animApplyBuffer.orientation = startAngle;
    animApplyBuffer.noPos = false;
  }

  animApplyBuffer.offsets = offsets;
}

float Humanoid::TurnTempo() const {
  const Animation* anim = currentAnim->anim;
  const auto type = currentAnim->functionType;
  if (!match->IsInPlay() || match->IsInSetPiece() || match->GetBallRetainer() == player ||
      currentAnim->frameNum + 3 >= anim->GetFrameCount() ||
      !(type == e_FunctionType_Movement ||
        ((type == e_FunctionType_BallControl || type == e_FunctionType_Trap) &&
         currentAnim->touchFrame >= 0 && currentAnim->frameNum > currentAnim->touchFrame)) ||
      !anim->GetVariable("incoming_special_state").empty() ||
      !anim->GetVariable("outgoing_special_state").empty())
    return 0.0f;
  return ufg::TurnTempo(anim->GetOutgoingAngle(), MobileDirectTouch(),
                        match->GetCpuProfile(team->GetID()).drive);
}
// 2027.56: from the first frame of the back-swing to the kick the line of a cannon is on the screen
// (mobile_shadows.cpp); the stick still moves it.
void Humanoid::ShowCannonAim() const {
  const auto& command = currentAnim->originatingCommand;
  if (currentAnim->functionType != e_FunctionType_Shot ||
      !(command.modifier & e_PlayerCommandModifier_PowerShot) || currentAnim->touchFrame < 0 ||
      currentAnim->frameNum >= currentAnim->touchFrame || !AI_IsTouchPlayer(CastPlayer()))
    return;
  Vector3 stick = CastPlayer()->GetExternalController()->GetDirection();
  if (stick.GetLength() < .3f)
    stick = command.touchInfo.inputDirection;
  const Vector3 aim = AI_GetShotDirection(CastPlayer(), stick, command.touchInfo.autoDirectionBias);
  const Vector3 ball = match->GetBall()->Predict(0);
  const float goalX = pitchHalfW * -team->GetSide(), forward = aim.coords[0] * -team->GetSide();
  const float along = std::fabs(goalX - ball.coords[0]);
  if (forward < .2f || along < 2.f || along > ufg::CannonRange)
    return;
  const float now = match->GetActualTime_ms() * .001f;
  if (now - ufg::cannonAimStamp.load() > .1f)
    ufg::cannonAimStart.store(now);
  ufg::cannonToX.store(goalX);
  ufg::cannonToY.store(ball.coords[1] + aim.coords[1] * along / forward);
  ufg::cannonToZ.store((.95f + .95f * ufg::ChargeFromCannon(command.touchInfo.desiredPower)) *
                       clamp(along / 16.f, .55f, 1.f));
  ufg::cannonAimStamp.store(now);
}
// 2027.55: whether the human with the ball at his feet keeps it when this opponent plays at it.
// Every touch asks, whatever clip it comes with: the chance used to protect him only from the
// "interfere" clip, but most balls were taken by a plain dribble touch or after a bump.
bool Humanoid::PlaceShot(Vector3& velocity, float offset, bool computer) {
  const auto& command = currentAnim->originatingCommand;
  const ShotStyle style =
      ResolveShotStyle((command.modifier & e_PlayerCommandModifier_Chip) != 0,
                       (command.modifier & e_PlayerCommandModifier_Finesse) != 0);
  Ball* ball = match->GetBall();
  const Vector3 origin = ball->Predict(0);
  const float goalX = pitchHalfW * -team->GetSide();
  const float along = std::fabs(goalX - origin.coords[0]);
  const Vector3 aim = command.touchInfo.desiredDirection.Get2D().GetNormalized(Vector3(0));
  const float forward = aim.coords[0] * -team->GetSide();
  // A free kick keeps the flight solved over the wall (GetShotVector).
  const bool cannon = command.modifier & e_PlayerCommandModifier_PowerShot;
  if (style == ShotStyle::Chip || forward < .2f || along < 2.f ||
      along > (cannon ? ufg::CannonRange : 42.f) ||
      (match->IsInSetPiece() && along > 14.f))
    return false;
  ufg::StrikeInput in;
  in.aimY = origin.coords[1] + aim.coords[1] * along / forward;
  if (std::fabs(in.aimY) > 14.f)
    return false;
  const auto bell = [] { return (random(-1.f, 1.f) + random(-1.f, 1.f)) * .7f; };
  const float power = command.touchInfo.desiredPower;
  in.cannon = cannon;
  in.hold = cannon     ? ufg::ChargeFromCannon(power)
            : computer ? clamp((power - .45f) / .6f, 0.f, 1.f)
                       : ufg::HoldFromPower(power);
  in.distance = (Vector3(goalX, 0, 0) - origin.Get2D()).GetLength();
  in.finishing = player->GetStat("technical_shot");
  in.shotPower = player->GetStat("physical_shotpower");
  in.finesse = style == ShotStyle::Finesse;
  in.pressure = 1.f - NormalizedClamp(CastPlayer()->GetClosestOpponentDistance(), .7f, 2.2f);
  // Off balance: the ball is not where the clip meets it, or he runs away from the goal.
  const Vector3 run = spatialState.movement.Get2D();
  const float away = run.GetLength() > 2.f
                         ? clamp(.35f - run.GetNormalized(aim).GetDotProduct(aim), 0.f, 1.f)
                         : 0.f;
  in.clean = clamp(1.f - .5f * NormalizedClamp(offset, .04f, .16f) - .45f * away -
                       .25f * NormalizedClamp(origin.coords[2], .5f, 1.4f),
                   0.f, 1.f);
  in.errorY = bell() * (computer ? 1.45f : 1.f);
  in.errorZ = bell();
  const ufg::Strike strike = ufg::PlanStrike(in);
  // The curl leaves the ball the way the clip strikes it: across the body.
  const float body = spatialState.bodyDirectionVec.GetAngle2D(aim);
  const float curl = strike.curl * (body < 0.f ? 1.f : -1.f);
  const Vector3 spin(aim.coords[1] * strike.topspin, aim.coords[0] * strike.topspin, curl);

  float y = strike.y, z = strike.z;  // aimed at, corrected by where the ball really comes
  Vector3 best = velocity;
  bool good = false;
  for (int i = 0; i < 6 && !good; i++) {
    const float t = along / std::max(8.f, strike.speed * .9f);
    const Vector3 flat(goalX - origin.coords[0], y - origin.coords[1], 0);
    best = (flat.GetNormalized(aim) +
            Vector3(0, 0, (z - origin.coords[2] + 4.905f * t * t) / flat.GetLength()))
               .GetNormalized(aim) *
           strike.speed;
    ball->SetMomentum(best);
    ball->SetRotation(spin, 1.f);
    Vector3 before = origin;
    for (int ms = 10; ms < 2900; ms += 10) {
      const Vector3 at = ball->Predict(ms);
      const float left = (goalX - at.coords[0]) * -team->GetSide();
      if (left <= 0.f) {
        const float whole = (goalX - before.coords[0]) * -team->GetSide();
        const float k = whole / std::max(1e-4f, whole - left);
        const float gapY = strike.y - (before.coords[1] + (at.coords[1] - before.coords[1]) * k);
        const float gapZ = strike.z - (before.coords[2] + (at.coords[2] - before.coords[2]) * k);
        good = std::fabs(gapY) < .04f && std::fabs(gapZ) < .04f;
        y += clamp(gapY, -3.f, 3.f);
        z += clamp(gapZ, -2.f, 2.f);
        break;
      }
      before = at;
    }
  }
  velocity = best;
  return true;
}

// 2027.58 feints (feint.hpp).
namespace {
bool FeintDebug() {  // UFG_FEINT_DEBUG=1 on the PC preview: a line for every one
  static const bool on = std::getenv("UFG_FEINT_DEBUG") != nullptr;
  return on;
}
}  // namespace

void Humanoid::AskFeint(ufg::Feint kind, int side) {
  if (feint.kind != ufg::Feint::None && !feint.away)
    return;  // one at a time
  static const char* test = std::getenv("UFG_FEINT_TEST");  // 41..44 on the PC preview: only that one
  if (test && ufg::IsFeint(atoi(test)))
    kind = ufg::Feint(atoi(test));
  feintAsked = kind;
  feintSide = side >= 0 ? 1 : -1;
  feintAskedUntil_ms = match->GetActualTime_ms() + ufg::kFeintAsk_ms;
  if (FeintDebug())
    std::printf("[feint] t=%lu asked by %s kind=%d side=%d\n", match->GetActualTime_ms(),
                player->GetPlayerData()->GetLastName().c_str(), int(kind), feintSide);
}

void Humanoid::Fool(const Vector3& way, unsigned long from_ms, unsigned long until_ms) {
  fooledWay = way.Get2D();
  fooledFrom_ms = from_ms;
  fooledUntil_ms = until_ms;
}

bool Humanoid::FooledNow() const {
  const unsigned long now = match->GetActualTime_ms();
  return now >= fooledFrom_ms && now < fooledUntil_ms && match->IsInPlay() &&
         !match->IsInSetPiece() && match->GetLastTouchTeamID() != team->GetID();
}

bool Humanoid::FeintMayStart() {
  if (feintAsked == ufg::Feint::None)
    return false;
  if (match->GetActualTime_ms() > feintAskedUntil_ms || !match->IsInPlay() || match->IsInSetPiece() ||
      match->GetBallRetainer()) {
    feintAsked = ufg::Feint::None;
    if (FeintDebug())
      std::printf("[feint] t=%lu %s could not: anim=%s frame %d/%d ball %.2f m\n",
                  match->GetActualTime_ms(), player->GetPlayerData()->GetLastName().c_str(),
                  currentAnim->anim->GetName().c_str(), currentAnim->frameNum, currentAnim->touchFrame,
                  (match->GetBall()->Predict(0) - spatialState.position).GetLength());
    return false;
  }
  if (interruptAnim != e_InterruptAnim_None && interruptAnim != e_InterruptAnim_Switch)
    return false;
  const auto type = currentAnim->functionType;
  if ((type != e_FunctionType_Movement && type != e_FunctionType_BallControl &&
       type != e_FunctionType_Trap) ||
      !currentAnim->anim->GetVariable("incoming_special_state").empty() ||
      !currentAnim->anim->GetVariable("outgoing_special_state").empty() ||
      match->GetDesignatedPossessionPlayer() != player ||
      match->GetLastTouchTeamID() != team->GetID())
    return false;
  if (currentAnim->touchFrame >= 0 && std::abs(currentAnim->frameNum - currentAnim->touchFrame) <= 1)
    return false;  // his foot is on it
  const Vector3 ball = match->GetBall()->Predict(0);
  const Vector3 rel = (ball.Get2D() - spatialState.position).GetRotated2D(-spatialState.angle);
  const Vector3 pace =
      (match->GetBall()->GetMovement().Get2D() - spatialState.movement).GetRotated2D(-spatialState.angle);
  return ufg::FeintBallReady(feintAsked, -rel.coords[1], rel.coords[0], ball.coords[2],
                             -pace.coords[1]);
}

// The clip is chosen and laid from where he is. Everything the engine knows of a clip stays: bumps,
// trips and tackles end it like any other.
bool Humanoid::StartFeint() {
  const int wanted = int(feintAsked), side = feintSide;
  feintAsked = ufg::Feint::None;
  int best = -1;
  float nearest = 1e9f;
  const std::vector<Animation*>& all = anims->GetAnimations();
  for (std::size_t i = 0; i < all.size(); i++) {
    if (all[i]->GetAnimType() != "special" ||
        atoi(all[i]->GetVariable("specialvar1").c_str()) != wanted)
      continue;
    // made to his right; the mirrored one goes to his left
    const std::string& name = all[i]->GetName();
    const bool mirrored = name.size() > 7 && name.compare(name.size() - 7, 7, "_mirror") == 0;
    if (mirrored != (side > 0))
      continue;
    const float off = std::fabs(float(atof(all[i]->GetVariable("ufg_speed").c_str())) -
                                spatialState.floatVelocity);
    if (off < nearest) {
      nearest = off;
      best = int(i);
    }
  }
  if (best < 0) {
    if (FeintDebug())
      std::printf("[feint] no clip for %d\n", wanted);
    return false;
  }
  Animation* clip = anims->GetAnim(best);
  FeintPlay play;
  play.kind = ufg::Feint(wanted);
  play.side = side;
  play.clip = clip;
  play.track = ufg::ReadFeintTrack(clip->GetVariable("ufg_ball"), clip->GetVariable("ufg_release"),
                                   clip->GetVariable("ufg_speed"), side > 0);
  play.root = match->GetAnimPositionCache(clip);
  play.angle = spatialState.angle;
  if (!play.track.Good() || int(play.root.size()) <= play.track.release) {
    if (FeintDebug())
      std::printf("[feint] %s cannot be played: %d places, %d frames, away at %d\n",
                  clip->GetName().c_str(), int(play.track.places.size()), int(play.root.size()),
                  play.track.release);
    return false;
  }
  CalculateFactualSpatialState();
  const ufg::FeintPace pace = ufg::PaceOfFeint(spatialState.floatVelocity, play.track.speed);
  const Vector3 heading = Vector3(0, -1, 0).GetRotated2D(play.angle);
  std::vector<Vector3> places(play.root.size());
  for (std::size_t i = 0; i < places.size(); i++)
    places[i] = play.root[i].Get2D().GetRotated2D(play.angle) * pace.scale +
                heading * pace.Rest(int(i));
  *previousAnim = *currentAnim;
  currentAnim->anim = clip;
  currentAnim->id = best;
  CountAnimUsage(clip);
  currentAnim->functionType = e_FunctionType_Special;
  currentAnim->entryFrame = 0;
  currentAnim->frameNum = 0;
  currentAnim->touchFrame = -1;
  currentAnim->originatingInterrupt = e_InterruptAnim_ReQueue;
  currentAnim->radiusOffset = 0;
  currentAnim->touchPos = Vector3(0);
  currentAnim->rotationSmuggle.begin =
      clamp(ModulateIntoRange(-pi, pi, spatialState.relBodyAngleNonquantized -
                                           clip->GetIncomingBodyAngle()) *
                bodyRotationSmoothingFactor,
            -bodyRotationSmoothingMaxAngle, bodyRotationSmoothingMaxAngle);
  currentAnim->rotationSmuggle.end = 0;
  currentAnim->rotationSmuggleOffset = 0;
  for (Vector3* shift : {&currentAnim->fullActionSmuggle, &currentAnim->actionSmuggle,
                         &currentAnim->actionSmuggleOffset, &currentAnim->actionSmuggleSustain,
                         &currentAnim->actionSmuggleSustainOffset, &currentAnim->movementSmuggle,
                         &currentAnim->movementSmuggleOffset})
    *shift = Vector3(0);
  currentAnim->incomingMovement = spatialState.movement;
  currentAnim->outgoingMovement = CalculateOutgoingMovement(places);
  currentAnim->positions = places;
  currentAnim->positionOffset = Vector3(0);
  PlayerCommand command;
  command.desiredFunctionType = e_FunctionType_Special;
  command.useDesiredMovement = true;
  command.desiredDirection = currentAnim->outgoingMovement.GetNormalized(heading);
  command.desiredVelocityFloat = currentAnim->outgoingMovement.GetLength();
  currentAnim->originatingCommand = command;

  feint = play;
  startPos = spatialState.position;  // (the caller sets the same)
  feint.gap = match->GetBall()->Predict(0) - FeintBallPlace(0);
  team->SetLastTouchPlayer(CastPlayer());
  if (FeintDebug())
    std::printf("[feint] t=%lu team=%d %s kind=%d side=%d speed=%.1f clip=%.1f gap=%.2f dribble=%.2f %s\n",
                match->GetActualTime_ms(), team->GetID(), player->GetPlayerData()->GetLastName().c_str(),
                wanted, side, spatialState.floatVelocity, play.track.speed, feint.gap.GetLength(),
                CastPlayer()->GetStat("technical_dribble"), clip->GetName().c_str());
  if (FeintDebug())
    feintLook_ms = match->GetActualTime_ms() + play.track.release * 10 + 1200;
  if (FeintDebug())  // UFG_FEINT_SLOW=.04: from here on slowly, to look at every frame of it
    if (const char* slow = std::getenv("UFG_FEINT_SLOW"))
      EnvironmentManager::GetInstance().SetGameTimeScale(float(atof(slow)));
  FoolRivals();
  return true;
}

Vector3 Humanoid::FeintBallPlace(int frame) const {
  const int i = std::clamp(frame, 0, int(currentAnim->positions.size()) - 1);
  const Vector3 rel = feint.track.At(i) - feint.root.at(i).Get2D();
  Vector3 place = startPos + currentAnim->positions.at(i) + rel.Get2D().GetRotated2D(feint.angle) +
                  feint.gap * ufg::FeintGap(i);
  place.coords[2] = std::max(.11f, float(rel.coords[2] + feint.gap.coords[2] * ufg::FeintGap(i)));
  return place;
}

void Humanoid::LeadFeintBall() {
  if (feintLook_ms && match->GetActualTime_ms() >= feintLook_ms) {
    feintLook_ms = 0;
    const Player* last = match->GetLastTouchPlayer();
    std::printf("[feint] t=%lu came of it: %s, ball %.1f m from him%s\n", match->GetActualTime_ms(),
                match->GetLastTouchTeamID() != team->GetID() ? "LOST"
                : last == player                             ? "KEPT"
                                                             : "PASSED",
                (match->GetBall()->Predict(0) - spatialState.position).Get2D().GetLength(),
                match->IsInPlay() && !match->IsInSetPiece() ? "" : " (play stopped)");
  }
  if (feint.kind == ufg::Feint::None)
    return;
  if (currentAnim->anim != feint.clip || currentAnim->functionType != e_FunctionType_Special) {
    if (!feint.away && FeintDebug())
      std::printf("[feint] t=%lu broken off by %s\n", match->GetActualTime_ms(),
                  currentAnim->anim->GetName().c_str());
    feint = FeintPlay();  // a bump, a trip or the next thing he does
    return;
  }
  if (feint.away)
    return;
  Ball* ball = match->GetBall();
  const int frame = currentAnim->frameNum;
  const Vector3 now = ball->Predict(0);
  if (match->GetLastTouchPlayer() != player || !match->IsInPlay() || match->GetBallRetainer() ||
      (now - FeintBallPlace(frame)).GetLength() > ufg::kFeintLost) {
    if (FeintDebug())
      std::printf("[feint] t=%lu frame %d: the ball is gone, %.2f m, touched by %s\n", match->GetActualTime_ms(),
                  frame, (now - FeintBallPlace(frame)).GetLength(),
                  match->GetLastTouchPlayer() == player ? "him" : "another");
    feint.away = true;  // somebody has it: he only ends his step
    return;
  }
  if (frame >= feint.track.release) {
    ReleaseFeintBall();
    return;
  }
  ball->SetMomentum(ufg::LimitVector((FeintBallPlace(frame + 1) - now) * 100.0f, 17.0f));
  match->UpdateLatestMentalImageBallPredictions();
}

void Humanoid::ReleaseFeintBall() {
  feint.away = true;
  Ball* ball = match->GetBall();
  const Vector3 now = ball->Predict(0);
  const float dribble = clamp(CastPlayer()->GetStat("technical_dribble"), 0.0f, 1.0f);
  const Vector3 exit = currentAnim->outgoingMovement.Get2D();
  const Vector3 way = exit.GetNormalized(spatialState.directionVec);
  Vector3 stick;
  if (IController* human = CastPlayer()->GetExternalController())
    stick = human->GetDirection().Get2D();
  // the thumb may bend it, not send it somewhere the boot does not point
  const float bend = stick.GetLength() > ufg::kFeintStick
                         ? clamp(float(stick.GetAngle2D(way)), -.42f, .42f)
                         : 0.0f;
  if (feint.kind == ufg::Feint::Rainbow) {
    const ufg::FeintFlick flick =
        ufg::FlickOf(spatialState.floatVelocity, dribble, random(0.0f, 1.0f), random(-1.0f, 1.0f));
    // aimed at a place in the air on the way down: on the turf it would have bounced
    constexpr float down = .75f;
    Vector3 target = now.Get2D() + way.GetRotated2D(bend * .7f + flick.aside) * flick.metres * down;
    target.coords[2] = ufg::FlickHeight(flick, now.coords[2], flick.seconds * down);
    ball->Touch(ufg::MobileFlightVelocity(now, target, flick.seconds * down, BallPhysicsConfig()));
    ball->SetRotation(Vector3(way.coords[1], -way.coords[0], 0) * -900.0f, .8f);
    if (FeintDebug())
      std::printf("[feint] flick from %.2f m behind, %.2f m high; his %.2f m/s, ball %.2f and %.2f up, %.2f s\n",
                  -(now - spatialState.position).Get2D().GetDotProduct(way), now.coords[2],
                  spatialState.floatVelocity, ball->GetMovement().Get2D().GetLength(),
                  ball->GetMovement().coords[2], flick.seconds);
  } else {
    const float speed = clamp(exit.GetLength() * 1.18f + .75f + (1.0f - dribble) * .5f, 2.6f, 9.5f);
    ball->Touch(way.GetRotated2D(bend) * speed);
  }
  ball->TriggerBallTouchSound(.32f);
  team->SetLastTouchPlayer(CastPlayer());
  match->GetMatchData()->RecordBallTouch(team->GetID());
  CastPlayer()->UpdatePossessionStats(false);
}

// Those in front of him look at his hips and go the wrong way; how many do depends on both men.
void Humanoid::FoolRivals() {
  Team* other = match->GetTeam(1 - team->GetID());
  const float dribble = clamp(CastPlayer()->GetStat("technical_dribble"), 0.0f, 1.0f);
  const Vector3 heading = Vector3(0, -1, 0).GetRotated2D(feint.angle);
  const Vector3 left(-heading.coords[1], heading.coords[0], 0);
  const unsigned long now = match->GetActualTime_ms();
  const unsigned long away = now + (unsigned long)(feint.track.release * 10);
  const float level =
      other->GetHumanGamerCount() == 0 ? match->GetCpuProfile(other->GetID()).tackle : 0.0f;
  bool any = false;
  for (const auto& rival : other->GetAllPlayers()) {
    if (!rival->IsActive() || rival->GetFormationEntry().role == e_PlayerRole_GK ||
        rival->GetExternalController())
      continue;  // nobody takes the thumb out of a person's hand
    const Vector3 rel = rival->GetPosition().Get2D() - spatialState.position;
    const float distance = rel.GetLength();
    if (distance > 4.4f || rel.GetDotProduct(heading) < -.4f * distance)
      continue;
    const float eye = clamp(rival->GetStat("technical_standingtackle") * .55f +
                                rival->GetStat("physical_reaction") * .45f, 0.0f, 1.0f);
    const bool falls =
        ufg::FeintFools(feint.kind, dribble, eye, level, distance, random(0.0f, 1.0f));
    if (FeintDebug())
      std::printf("[feint] t=%lu rival %s at %.1f m eye=%.2f %s\n", now,
                  rival->GetPlayerData()->GetLastName().c_str(), distance, eye,
                  falls ? "FOOLED" : "stays");
    if (!falls)
      continue;
    any = true;
    // a rainbow: he stands and looks up; else to the side the ball does not go, giving ground
    const Vector3 wrong = feint.kind == ufg::Feint::Rainbow
                              ? heading * .7f
                              : left * (-2.7f * feint.side) + heading * 1.3f;
    rival->CastHumanoid()->Fool(wrong, now + (unsigned long)ufg::FeintFallsAfter_ms(eye),
                                away + (unsigned long)ufg::FeintStaysFooled_ms(dribble, eye));
  }
  if (any && CastPlayer()->GetExternalController())
    CastPlayer()->SetShieldUntil_ms(away + 260);
}

bool Humanoid::CarrierShieldsBall() {
  switch (currentAnim->functionType) {
    case e_FunctionType_Shot:
    case e_FunctionType_Deflect:
    case e_FunctionType_Catch:
    case e_FunctionType_Sliding:
    case e_FunctionType_Header:
      return false;
    default:
      break;
  }
  if (CastPlayer()->GetFormationEntry().role == e_PlayerRole_GK || !match->IsInPlay() ||
      match->IsInSetPiece())
    return false;
  Player* carrier = match->GetTeam(1 - team->GetID())->GetDesignatedTeamPossessionPlayer();
  if (!carrier || !carrier->GetExternalController())
    return false;
  const Vector3 ball = match->GetBall()->Predict(0);
  const Vector3 toBall = ball.Get2D() - carrier->GetPosition().Get2D();
  const Vector3 toRival = spatialState.position.Get2D() - carrier->GetPosition().Get2D();
  const unsigned long now = match->GetActualTime_ms(), won = carrier->GetTackleWinTime_ms();
  // 2027.26: for 0.9 s after a human won the ball he is protected (the poked ball may still be a
  // step away), so the CPU cannot win it straight back.
  const bool freshWin = won > 0 && now >= won && now - won < 900;
  const bool his = carrier->HasPossession() || freshWin ||
                   (match->GetLastTouchPlayer() == carrier &&
                    now - carrier->GetLastTouchTime_ms() < 700);
  if (!his || ball.coords[2] > 0.5f || toBall.GetLength() > (freshWin ? 1.5f : 0.95f))
    return false;
  if (now < carrier->GetShieldUntil_ms() || currentAnim->functionType == e_FunctionType_Trip)
    return true;  // just beaten, or stumbling after a bump: he does not come away with the ball
  ufg::BallDuel duel;
  duel.dribble = carrier->GetStat("technical_dribble");
  duel.control = carrier->GetStat("technical_ballcontrol");
  duel.tackle = CastPlayer()->GetStat("technical_standingtackle");
  duel.level = team->GetHumanGamerCount() == 0 ? match->GetCpuProfile(team->GetID()).tackle : 0.0f;
  duel.sprinting = carrier->GetFloatVelocity() > sprintVelocity * 0.85f;
  duel.freshWin = freshWin;
  duel.bodyBetween = toRival.GetNormalized(Vector3(0)).GetDotProduct(
                         toBall.GetNormalized(Vector3(0))) < 0.1f;
  const Vector3 stick = carrier->GetExternalController()->GetDirection().Get2D();
  duel.cutting = stick.GetLength() > 0.3f && carrier->GetMovement().GetLength() > 1.0f &&
                 std::fabs(stick.GetAngle2D(carrier->GetMovement().Get2D())) > 0.6f;
  if (random(0.0f, 1.0f) >= ufg::KeepsBall(duel))
    return false;
  carrier->SetShieldUntil_ms(now + ufg::BeatenMs(duel.level));
  return true;
}
// UFG_MOBILE_RETARGET_METHOD_BEGIN
bool Humanoid::MobileMovementRetarget() const {
  auto* footballer=dynamic_cast<Player*>(player);
  if(!footballer||!match->IsInPlay()||match->IsInSetPiece()||match->GetPause()||
      currentAnim->functionType!=e_FunctionType_Movement||
      currentAnim->touchFrame!=-1||currentAnim->anim->GetVariable("incoming_special_state")!=""||
      currentAnim->anim->GetVariable("outgoing_special_state")!="")return false;
  auto* human=dynamic_cast<HumanController*>(footballer->GetExternalController());
  if(!human||!human->GetHIDevice()||human->GetHIDevice()->GetDeviceType()!=e_HIDeviceType_Touch||human->GetActionMode()==2)return false;
  if(AI_IsActivePressure(footballer)){
    if(currentAnim->frameNum<1)return false;
    const auto target=human->GetDirection().Get2D().GetNormalized(currentAnim->originatingCommand.desiredDirection);
    const bool slowIntent=currentAnim->anim->GetOutgoingVelocity()<walkSprintSwitch&&
        currentAnim->originatingCommand.desiredVelocityFloat<walkSprintSwitch;
    return slowIntent||std::fabs(target.GetAngle2D(currentAnim->originatingCommand.desiredDirection))>.06f;
  }
  if(currentAnim->frameNum<3||human->GetHIDevice()->GetDirection().GetLength()<=.05f)return false;
  if(AI_UseCloseTouchControl(footballer)){
    const auto toBall=match->GetBall()->Predict(120).Get2D()-spatialState.position;
    const auto stick=human->GetHIDevice()->GetDirection().GetNormalized();
    if(ufg::MobileDribbleNeedsPickup(toBall.GetLength(),stick.GetDotProduct(toBall.GetNormalized(stick))))return false;
  }
  const float angle=std::fabs(human->GetHIDevice()->GetDirection().Get2D().GetAngle2D(currentAnim->originatingCommand.desiredDirection));
  return angle>.08f; // Retarget pure movement after the third frame.
}
// UFG_MOBILE_RETARGET_METHOD_END
// 2027.54: he plays the ball under the thumb (touch controls, open play).
bool Humanoid::MobileDirectTouch() const {
  auto* footballer=dynamic_cast<Player*>(player);
  auto* human=footballer?dynamic_cast<HumanController*>(footballer->GetExternalController()):nullptr;
  return human&&human->GetHIDevice()&&human->GetHIDevice()->GetDeviceType()==e_HIDeviceType_Touch&&
      match->IsInPlay()&&!match->IsInSetPiece()&&!match->GetPause()&&!match->GetBallRetainer();
}
// 2027.54: the clips of a kick start with a step and a long back-swing (contact after 270-350 ms).
// Under the thumb the clip is entered later in the back-swing, at most 120 ms, and never past a
// turn of the body; the pose blends in from the run (Animation::Apply, entryFrame).
int Humanoid::MobileKickEntry(Animation* anim, e_FunctionType type, int touchFrame) const {
  if((type!=e_FunctionType_ShortPass&&type!=e_FunctionType_LongPass&&type!=e_FunctionType_HighPass&&
      type!=e_FunctionType_Shot)||fullSwing||!MobileDirectTouch())return 0;
  int entry=ufg::MobileKickEntryFrame(touchFrame);
  if(entry<=0||anim->GetVariable("touch_bodypart").find("foot")==std::string::npos)return 0;
  Quaternion rotation;Vector3 position;radian x,y,first,z;
  anim->GetKeyFrame("player",0,rotation,position);rotation.GetAngles(x,y,first);
  for(;entry>0;--entry){
    anim->GetKeyFrame("player",entry,rotation,position);rotation.GetAngles(x,y,z);
    if(std::fabs(ModulateIntoRange(-pi,pi,z-first))<.22f)break;
  }
  return entry;
}
// 2027.54: may the stick replace the trap / dribble touch being played? (mobiledribble.hpp)
bool Humanoid::MobileTouchRetarget() const {
  const auto type=currentAnim->functionType;
  if((type!=e_FunctionType_Trap&&type!=e_FunctionType_BallControl)||currentAnim->touchFrame<0||
      !MobileDirectTouch()||!currentAnim->anim->GetVariable("incoming_special_state").empty()||
      !currentAnim->anim->GetVariable("outgoing_special_state").empty())return false;
  auto* human=static_cast<HumanController*>(player->GetExternalController());
  const Vector3 stick=human->GetHIDevice()->GetDirection().Get2D();
  if(human->GetActionMode()==2||stick.GetLength()<=.15f)return false;
  const auto& asked=currentAnim->originatingCommand;
  const float angle=stick.GetAngle2D(asked.desiredDirection);
  if(currentAnim->frameNum<currentAnim->touchFrame)
    return ufg::MobileTouchMayBeRechosen(currentAnim->frameNum,currentAnim->touchFrame,angle);
  return match->GetLastTouchPlayer()==player&&
      (match->GetBall()->Predict(0).Get2D()-spatialState.position).GetLength()<3.5f&&
      ufg::MobileTailLeaves(currentAnim->frameNum-currentAnim->touchFrame,angle,
                            human->GetFloatVelocity()-asked.desiredVelocityFloat);
}
bool Humanoid::MobileRecoveryKickReady() const {
  auto* footballer=dynamic_cast<Player*>(player);
  auto* human=footballer?dynamic_cast<HumanController*>(footballer->GetExternalController()):nullptr;
  return human && human->GetActionMode()==2 && AI_HasRecentRecoveryContact(footballer) &&
      currentAnim->touchFrame>=0 && currentAnim->frameNum>=currentAnim->touchFrame+2 &&
      currentAnim->anim->GetVariable("incoming_special_state").empty() &&
      currentAnim->anim->GetVariable("outgoing_special_state").empty();
}

void Humanoid::CalculateGeomOffsets() {
  SetOffset("middle", 0.0, QUATERNION_IDENTITY);
  SetOffset("neck", 0.0, QUATERNION_IDENTITY);
  SetOffset("left_thigh", 0.0, QUATERNION_IDENTITY);
  SetOffset("right_thigh", 0.0, QUATERNION_IDENTITY);
  SetOffset("left_knee", 0.0, QUATERNION_IDENTITY);
  SetOffset("right_knee", 0.0, QUATERNION_IDENTITY);
  SetOffset("left_ankle", 0.0, QUATERNION_IDENTITY);
  SetOffset("right_ankle", 0.0, QUATERNION_IDENTITY);
  SetOffset("left_shoulder", 0.0, QUATERNION_IDENTITY);
  SetOffset("right_shoulder", 0.0, QUATERNION_IDENTITY);
  SetOffset("left_elbow", 0.0, QUATERNION_IDENTITY);
  SetOffset("right_elbow", 0.0, QUATERNION_IDENTITY);
  SetOffset("body", 0.0, QUATERNION_IDENTITY);

  bool adaptLegsToTrueVelocity = true;
  float adaptLegsToTrueVelocity_influence = 0.7f;
  bool adaptBodyToBallPosition = true;
  float adaptBodyToBallPosition_influence = 0.5f;
  bool adaptLegToTouchPos = false;
  float adaptLegToTouchPos_influence = 0.5f;
  bool adaptArmsToOpp = true;
  float adaptArmsToOpp_influence = 0.9f;

  if (match->IsInPlay() && match->GetBallRetainer() != player) {
    if (currentAnim->functionType == e_FunctionType_Movement) {
      // slow down legs when we're going slower than the anim (or speed up if we're going faster)

      if (adaptLegsToTrueVelocity) {
        float actualVelo = spatialState.actualMovement.GetLength();
        float animVelo = spatialState.animMovement.GetLength();
        float veloFactor = (actualVelo + 0.2f) / (animVelo + 0.2f);  // avoid div by zero

        float allowFasterFactor = 0.0f;
        if (spatialState.actualMovement.GetLength() > 7.0f)
          allowFasterFactor += 0.1;
        veloFactor = clamp(veloFactor, 0.1f, 1.0f + allowFasterFactor);

        /*
                if (player->GetDebug()) {
                  printf("vf: %f\n", veloFactor);
                  SetBlueDebugPilon(spatialState.position + spatialState.actualMovement * 0.5f);
                  SetYellowDebugPilon(spatialState.position + spatialState.animMovement * 0.5f);
                }
        */

        float bendFactor = 0.8f;

        Quaternion defaultLeftHipOrientation = Quaternion(QUATERNION_IDENTITY);
        defaultLeftHipOrientation.SetAngleAxis(-0.15f * pi * bendFactor,
                                               Vector3(1, 0.06, -0.12).GetNormalized());
        Quaternion defaultRightHipOrientation = Quaternion(QUATERNION_IDENTITY);
        defaultRightHipOrientation.SetAngleAxis(-0.15f * pi * bendFactor,
                                                Vector3(1, -0.06, 0.12).GetNormalized());
        Quaternion defaultKneeOrientation = Quaternion(QUATERNION_IDENTITY);
        defaultKneeOrientation.SetAngleAxis(0.3f * pi * bendFactor, Vector3(1, 0, 0));
        Quaternion defaultAnkleOrientation = Quaternion(QUATERNION_IDENTITY);
        defaultAnkleOrientation.SetAngleAxis(-0.1f * pi * bendFactor, Vector3(1, 0, 0));

        SetOffset("left_thigh", (1.0f - veloFactor) * adaptLegsToTrueVelocity_influence,
                  defaultLeftHipOrientation);
        SetOffset("right_thigh", (1.0f - veloFactor) * adaptLegsToTrueVelocity_influence,
                  defaultRightHipOrientation);
        SetOffset("left_knee", (1.0f - veloFactor) * adaptLegsToTrueVelocity_influence,
                  defaultKneeOrientation);
        SetOffset("right_knee", (1.0f - veloFactor) * adaptLegsToTrueVelocity_influence,
                  defaultKneeOrientation);
        SetOffset("left_ankle", (1.0f - veloFactor) * adaptLegsToTrueVelocity_influence,
                  defaultAnkleOrientation);
        SetOffset("right_ankle", (1.0f - veloFactor) * adaptLegsToTrueVelocity_influence,
                  defaultAnkleOrientation);
      }

      // aim a bit towards ball

      if (adaptBodyToBallPosition && !CastPlayer()->HasPossession()) {
        Vector3 toBall = (currentMentalImage->GetBallPrediction(10).Get2D() - spatialState.position)
                             .GetNormalized(spatialState.directionVec);

        radian angle = toBall.GetAngle2D(spatialState.relBodyDirectionVecNonquantized.GetRotated2D(
            spatialState.angle));  // FixAngle(toBall.GetAngle2D() - spatialState.bodyAngle);
        angle = clamp(fabs(angle) - 0.05f * pi, 0.0f, pi) * signSide(angle);  // less influence
        float lookAtBallBias = std::pow(1.0f - fabs(angle / pi), 0.3f);
        lookAtBallBias = clamp(lookAtBallBias * adaptBodyToBallPosition_influence, 0.0f, 1.0f);
        float ballDistance =
            match->GetBall()->Predict(100).Get2D().GetDistance(spatialState.position);
        float ballProximityFalloff = 1.6f;
        if (ballDistance < ballProximityFalloff) {  // close ball can be a problem
          lookAtBallBias *=
              NormalizedClamp(ballDistance, ballProximityFalloff * 0.4f, ballProximityFalloff);
        }
        // if (player->GetDebug()) SetYellowDebugPilon(spatialState.position + Vector3(0, -1,
        // 0).GetRotated2D(spatialState.angle + spatialState.relBodyAngleNonquantized) * 5.0f);
        lookAtBallBias *= 1.0f - std::pow(NormalizedClamp(spatialState.floatVelocity, idleVelocity,
                                                          sprintVelocity - 0.5f),
                                          2.0f) *
                                     0.3f;  // less effect on high velo

        // Quaternion middleOrientation;
        // middleOrientation.SetAngleAxis(FixAngle(toBall.GetAngle2D()), Vector3(0, 0, 1));
        Quaternion middleOrientation;
        middleOrientation.SetAngleAxis(angle, Vector3(0, 0, 1));

        /*        // look up (does not work since the changes in amount of (main) effect breaks it)
                float heightFactor = clamp(toBall3D.coords[2] * 1.1f - 0.1f, 0.0f, 1.0f);
                Quaternion rotX; rotX.SetAngleAxis(heightFactor * 3.5f * pi, Vector3(1, 0, 0));
                middleOrientation = middleOrientation * rotX;
        */

        middleOrientation.Normalize();

        // correct for body orientation
        SetOffset("middle", lookAtBallBias * 0.3f, middleOrientation, true);

        // this is an incorrect guesstimation
        Quaternion headOrientation;
        headOrientation.SetAngleAxis(angle, Vector3(0, 0, 1));
        // correct for body orientation
        headOrientation.Normalize();
        SetOffset("neck", lookAtBallBias * 0.7f, headOrientation, true);
      }

      // use arms to keep opponents away

      if (adaptArmsToOpp) {
        Player* opp =
            match->GetPlayer(match->GetTeam(abs(team->GetID() - 1))->GetBestPossessionPlayerID());
        if ((opp->GetPosition() - spatialState.position).GetLength() < 1.4 &&
            opp->GetDirectionVec().GetDotProduct(spatialState.directionVec) > 0.0) {
          Vector3 baseRotVec = Vector3(0, -1, 0)
                                   .GetRotated2D(spatialState.angle)
                                   .GetRotated2D(spatialState.relBodyAngle);
          Vector3 oppVec = opp->GetPosition() - spatialState.position;
          radian angle = baseRotVec.GetAngle2D(oppVec.GetNormalized(baseRotVec));

          Quaternion shoulder;
          Quaternion elbow;

          // player is behind us, somewhat to the left or right. hold up arm to keep him back
          if (fabs(angle) > 0.6 * pi && fabs(angle) < 0.85 * pi) {
            if (angle > 0) {
              shoulder.SetAngleAxis(0.4 * pi, Vector3(0, 1, 0));
              elbow.SetAngleAxis(0, Vector3(0, 1, 0));
              SetOffset("right_shoulder", 0.8f * adaptArmsToOpp_influence,
                        shoulder.GetNormalized());
              SetOffset("right_elbow", 0.7f * adaptArmsToOpp_influence, elbow.GetNormalized());

            } else {
              shoulder.SetAngleAxis(-0.4 * pi, Vector3(0, 1, 0));
              elbow.SetAngleAxis(0, Vector3(0, 1, 0));
              SetOffset("left_shoulder", 0.8f * adaptArmsToOpp_influence, shoulder.GetNormalized());
              SetOffset("left_elbow", 0.7f * adaptArmsToOpp_influence, elbow.GetNormalized());
            }

            // bend forwards
            Quaternion middle;
            middle.SetAngleAxis(0.2f * pi, Vector3(1, 0, 0));
            SetOffset("middle", 0.3f * adaptArmsToOpp_influence, middle.GetNormalized());
          }

          // player is next to us, use arm to protect our position
          if (fabs(angle) > 0.2 * pi && fabs(angle) <= 0.6 * pi) {
            if (angle > 0) {
              shoulder.SetAngleAxis(0.4 * pi, Vector3(0, 1, 0));
              elbow.SetAngleAxis(-0.5 * pi, Vector3(1, 0, 0));
              SetOffset("right_shoulder", 0.7f * adaptArmsToOpp_influence,
                        shoulder.GetNormalized());
              SetOffset("right_elbow", 0.8f * adaptArmsToOpp_influence, elbow.GetNormalized());

              /* todo: fix relative body rotation
              Quaternion body; body.SetAngleAxis(-0.3 * pi, Vector3(0, 1, 0));
              Quaternion middle; middle.SetAngleAxis(0.3 * pi, Vector3(0, 1, 0));
              SetOffset("body", 0.8, body);
              SetOffset("middle", 0.8, middle);
              */

            } else {
              shoulder.SetAngleAxis(-0.4 * pi, Vector3(0, 1, 0));
              elbow.SetAngleAxis(-0.5 * pi, Vector3(1, 0, 0));
              SetOffset("left_shoulder", 0.7f * adaptArmsToOpp_influence, shoulder.GetNormalized());
              SetOffset("left_elbow", 0.8f * adaptArmsToOpp_influence, elbow.GetNormalized());

              /*
              Quaternion body; body.SetAngleAxis(0.3 * pi, Vector3(0, 1, 0));
              Quaternion middle; middle.SetAngleAxis(-0.3 * pi, Vector3(0, 1, 0));
              SetOffset("body", 0.8, body);
              SetOffset("middle", 0.8, middle);
              */
            }
          }

          // player is in front of us, pull shirt :p
          if (fabs(angle) < 0.2) {
            if (angle > 0) {
              shoulder.SetAngleAxis(-0.4 * pi, Vector3(1, 0, 0));
              elbow.SetAngleAxis(-0.2 * pi, Vector3(1, 0, 0));
              SetOffset("right_shoulder", 0.6f * adaptArmsToOpp_influence,
                        shoulder.GetNormalized());
              SetOffset("right_elbow", 0.8f * adaptArmsToOpp_influence, elbow.GetNormalized());

            } else {
              shoulder.SetAngleAxis(-0.4 * pi, Vector3(1, 0, 0));
              elbow.SetAngleAxis(-0.2 * pi, Vector3(1, 0, 0));
              SetOffset("left_shoulder", 0.6f * adaptArmsToOpp_influence, shoulder.GetNormalized());
              SetOffset("left_elbow", 0.8f * adaptArmsToOpp_influence, elbow.GetNormalized());
            }
          }
        }
      }

    }

    else if (currentAnim->touchFrame != -1) {
      if (adaptLegToTouchPos) {
        // dynamic legs so we can reach the ball

        int smoothFrames = 0;

        std::string bodypart = currentAnim->anim->GetVariable("touch_bodypart");
        int leftOrRightLeg = 0;  // -1 == left, 1 == right
        if (bodypart.find("left_foot") != std::string::npos ||
            bodypart.find("left_leg") != std::string::npos)
          leftOrRightLeg = -1;
        if (bodypart.find("right_foot") != std::string::npos ||
            bodypart.find("right_leg") != std::string::npos)
          leftOrRightLeg = 1;

        if (leftOrRightLeg != 0) {  // wrong bodypart? don't do anything

          int influenceFrames = 8;
          float frameFactor = curve(
              NormalizedClamp(influenceFrames - fabs(currentAnim->frameNum -
                                                     (currentAnim->touchFrame - smoothFrames)),
                              0.0f, (float)influenceFrames),
              0.5f);
          float ignoreDistance = 0.0f;  // only start using this effect after this amount of
                                        // desired- vs. actual ball pos offset
          float neededFactor = 1.0f;

          Vector3 hipJointPos;
          if (leftOrRightLeg == -1)
            hipJointPos = nodeMap.find("left_thigh")->second->GetDerivedPosition();
          else
            hipJointPos = nodeMap.find("right_thigh")->second->GetDerivedPosition();

          Quaternion bodyOrientationRel = nodeMap.find("body")->second->GetRotation();

          // SetRedDebugPilon(currentAnim->touchPos);
          // SetBlueDebugPilon(hipJointPos);

          Vector3 autoTouchOffsetRel = currentAnim->touchPos - hipJointPos;
          autoTouchOffsetRel.Rotate2D(-spatialState.angle - spatialState.relBodyAngleNonquantized);

          // make this position shift dynamically, making it relative to the body instead of it
          // being a static world position
          Vector3 bodyPosTouch = currentAnim->positions.at(currentAnim->touchFrame - smoothFrames);
          Vector3 bodyPosNow = currentAnim->positions.at(currentAnim->frameNum);
          autoTouchOffsetRel -=
              (bodyPosTouch - bodyPosNow)
                  .GetRotated2D(-spatialState.angle - spatialState.relBodyAngleNonquantized);

          // if ball is further away, stretch more. if close, bend knee and such
          radian bendAngle =
              (1.0f - NormalizedClamp(autoTouchOffsetRel.GetLength(), 0.5f, 1.0f)) * 0.34f * pi;

          float insideFactor = 0.4f;  // todo: make var in anim? or autodetect, maybe?
          Quaternion hipTwist;
          hipTwist.SetAngleAxis(0.5f * pi, Vector3(0, 0, -leftOrRightLeg * insideFactor));
          Quaternion defaultHipOrientation;
          defaultHipOrientation.SetAngleAxis(-0.03f * pi - bendAngle, Vector3(1, 0, 0));
          defaultHipOrientation = hipTwist * defaultHipOrientation;
          Quaternion defaultKneeOrientation;
          defaultKneeOrientation.SetAngleAxis(0.1f * pi + bendAngle * 2.2f, Vector3(1, 0, 0));
          Quaternion defaultAnkleOrientation;
          defaultAnkleOrientation.SetAngleAxis(0.4f * pi - bendAngle * 1.2f, Vector3(1, 0, 0));

          // calculate the desired forward/backward swing angle of the leg
          // first, convert z, y into y, x coords, so we can use Vector3's 2D functions
          Vector3 zy = Vector3(autoTouchOffsetRel.coords[2], autoTouchOffsetRel.coords[1], 0.0f);
          radian angle_X = zy.GetAngle2D(Vector3(-1, 0, 0));

          // now decide on the sideways sway angle
          Vector3 zx = Vector3(autoTouchOffsetRel.coords[2], autoTouchOffsetRel.coords[0], 0.0f);
          radian angle_Y = zx.GetAngle2D(Vector3(-1, 0, 0));

          // create rotation quaternions
          Quaternion sway_X;
          sway_X.SetAngleAxis(angle_X, Vector3(-1, 0, 0));
          Quaternion sway_Y;
          sway_Y.SetAngleAxis(angle_Y, Vector3(0, 1, 0));

          // use em!
          defaultHipOrientation = sway_X * defaultHipOrientation;
          defaultHipOrientation.Normalize();
          defaultHipOrientation = sway_Y * defaultHipOrientation;
          defaultHipOrientation.Normalize();

          // overcorrect Z so we can rotate with the inverse of the body quaternion afterwards
          Quaternion quatZ;
          quatZ.SetAngleAxis(-spatialState.angle - spatialState.relBodyAngleNonquantized,
                             Vector3(0, 0, -1));
          defaultHipOrientation = quatZ * defaultHipOrientation;
          defaultHipOrientation.Normalize();

          // finally, correct for body movements
          defaultHipOrientation = bodyOrientationRel.GetInverse() * defaultHipOrientation;
          defaultHipOrientation.Normalize();

          // todo: if too far out of range, don't use (for 180 degree bugs and such)

          if (leftOrRightLeg == -1) {
            SetOffset("left_thigh", frameFactor * neededFactor * adaptLegToTouchPos_influence,
                      defaultHipOrientation);
            SetOffset("left_knee", frameFactor * neededFactor * adaptLegToTouchPos_influence,
                      defaultKneeOrientation);
            SetOffset("left_ankle", frameFactor * neededFactor * adaptLegToTouchPos_influence,
                      defaultAnkleOrientation);
          } else {
            SetOffset("right_thigh", frameFactor * neededFactor * adaptLegToTouchPos_influence,
                      defaultHipOrientation);
            SetOffset("right_knee", frameFactor * neededFactor * adaptLegToTouchPos_influence,
                      defaultKneeOrientation);
            SetOffset("right_ankle", frameFactor * neededFactor * adaptLegToTouchPos_influence,
                      defaultAnkleOrientation);
          }
        }
      }
    }
  }
}

void Humanoid::SelectRetainAnim() {
  CrudeSelectionQuery query;
  query.byFunctionType = true;
  query.functionType = e_FunctionType_Movement;
  query.byIncomingVelocity = true;
  query.incomingVelocity = e_Velocity_Idle;
  query.byOutgoingVelocity = true;
  query.outgoingVelocity = e_Velocity_Idle;
  query.properties.Set("incoming_retain_state", "right_elbow");
  query.properties.Set("outgoing_retain_state", "right_elbow");
  query.properties.Set("specialvar1", real(ufg::kThrowInClip));  // only a throw-in asks for it

  DataSet dataSet;
  anims->CrudeSelection(dataSet, query);
  if (dataSet.empty()) {  // no such clip (an incomplete asset folder): the keeper's hold
    query.properties.Set("specialvar1", "0");
    anims->CrudeSelection(dataSet, query);
  }

  assert(dataSet.size() != 0);

#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareMovementSimilarity(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareMovementSimilarity(a, b); });
#endif

  startAngle = FixAngle((Vector3(0) - startPos).GetAngle2D());  // 0.5 * pi; (facing right)

  currentAnim->positions.clear();
  currentAnim->anim = anims->GetAnim(*dataSet.begin());
  currentAnim->id = *dataSet.begin();
  currentAnim->frameNum = currentAnim->entryFrame = 0;
  currentAnim->touchFrame = -1;
  currentAnim->fullActionSmuggle = Vector3(0);
  currentAnim->actionSmuggle = Vector3(0);
  currentAnim->actionSmuggleOffset = Vector3(0);
  currentAnim->actionSmuggleSustain = Vector3(0);
  currentAnim->actionSmuggleSustainOffset = Vector3(0);
  currentAnim->movementSmuggle = Vector3(0);
  currentAnim->movementSmuggleOffset = Vector3(0);
  currentAnim->rotationSmuggle.begin = 0;
  currentAnim->rotationSmuggle.end = 0;
  currentAnim->rotationSmuggleOffset = 0;
  currentAnim->functionType = e_FunctionType_Movement;

  animApplyBuffer.anim = currentAnim->anim;
  animApplyBuffer.smooth = false;
  animApplyBuffer.position = startPos;
  animApplyBuffer.orientation = startAngle;
  animApplyBuffer.offsets.clear();
  buf_animApplyBuffer = animApplyBuffer;

  match->SetBallRetainer(CastPlayer());
}

void Humanoid::ResetSituation(const Vector3& focusPos) {
  HumanoidBase::ResetSituation(focusPos);
  feint = FeintPlay();
  feintAsked = ufg::Feint::None;
  fooledUntil_ms = 0;
  // printf("humanoid reset\n");
}

float Humanoid::GetHasteFactor(bool considerOpponentProximity) const {
  float haste = 0.0f;

  float playerMovementInfluence =
      0.5f;  // because a player is quite moveable, take it less seriously
  float playerBallDistanceNow =
      (currentMentalImage->GetBallPrediction(50).Get2D() -
       (spatialState.position + spatialState.movement * 0.05f * playerMovementInfluence))
          .GetLength();
  float playerBallDistanceFuture =
      (currentMentalImage->GetBallPrediction(500).Get2D() -
       (spatialState.position + spatialState.movement * 0.5f * playerMovementInfluence))
          .GetLength();

  haste = NormalizedClamp((playerBallDistanceFuture - playerBallDistanceNow), 0.0f, 1.0f);

  if (haste <= 1.0 && considerOpponentProximity) {
    if (team->GetTeamPossessionAmount() < 2.0f)
      haste += 1.0f - team->GetTeamPossessionAmount() * 0.5f;
  }

  return clamp(haste, 0.0f, 1.0f);
}

bool Humanoid::SelectAnim(const PlayerCommand& command, e_InterruptAnim localInterruptAnim,
                          bool preferPassAndShot) {  // returns false on no applicable anim found
  assert(command.desiredDirection.coords[2] == 0.0f);

  // optimizations

  if (command.desiredFunctionType != e_FunctionType_Movement &&
      command.desiredFunctionType != e_FunctionType_Trip &&
      command.desiredFunctionType != e_FunctionType_Special &&
      command.desiredFunctionType != e_FunctionType_Sliding) {
    if ((currentMentalImage->GetBallPrediction(200).Get2D() - spatialState.position).GetLength() >
        ballDistanceOptimizeThreshold) {
      return false;
    }
    if ((currentMentalImage->GetBallPrediction(defaultTouchOffset_ms).Get2D() -
         spatialState.position)
                .GetLength() > 2.0f &&
        //    match->GetBall()->GetMovement().GetNormalized(0).GetDotProduct(player->GetMovement().GetNormalizedMax(1.0f))
        //    < 0) { // ball and player going the other way
        (currentMentalImage->GetBallPrediction(defaultTouchOffset_ms).Get2D() -
         (player->GetPosition() + player->GetMovement() * defaultTouchOffset_ms * 0.001))
                .GetLength() >
            (currentMentalImage->GetBallPrediction(0).Get2D() - (player->GetPosition()))
                .GetLength()) {  // ball moving away from player
      return false;
    }
  }

  // this stops these anims from happening when opp has touched the ball, deflecting the ball too
  // far away
  if (command.desiredFunctionType != e_FunctionType_Movement &&
      command.desiredFunctionType != e_FunctionType_Trip &&
      command.desiredFunctionType != e_FunctionType_Special &&
      command.desiredFunctionType != e_FunctionType_Sliding &&
      command.desiredFunctionType != e_FunctionType_Deflect && match->GetBallRetainer() != player) {
    if ((currentMentalImage->GetBallPrediction(1000) - match->GetBall()->Predict(1000))
            .GetLength() > 2.0f)
      return false;
  }

  // /optimizations

  // UFG_CLOSE_DRIBBLE_REQUEUE_BEGIN
  const bool directControl = AI_UseCloseTouchControl(CastPlayer()) && currentAnim->frameNum >= 3 &&
      (currentAnim->touchFrame < 0 || currentAnim->frameNum > currentAnim->touchFrame);
  if(directControl && localInterruptAnim==e_InterruptAnim_ReQueue && command.desiredFunctionType==e_FunctionType_Movement){
    const auto toBall=match->GetBall()->Predict(120).Get2D()-spatialState.position;
    const auto stick=command.desiredDirection.GetNormalized();
    if(ufg::MobileDribbleNeedsPickup(toBall.GetLength(),stick.GetDotProduct(toBall.GetNormalized(stick))))return false;
  }
  const bool touchRetarget = localInterruptAnim == e_InterruptAnim_ReQueue &&
      (command.desiredFunctionType == e_FunctionType_BallControl ||
       command.desiredFunctionType == e_FunctionType_Trap ||
       command.desiredFunctionType == e_FunctionType_Movement) && MobileTouchRetarget();
  // Before the contact only another touch may replace the touch, never a plain run.
  if (touchRetarget && TouchPending() && command.desiredFunctionType == e_FunctionType_Movement)
    return false;
  if (localInterruptAnim == e_InterruptAnim_ReQueue && !touchRetarget && !(command.desiredFunctionType==e_FunctionType_Movement&&MobileMovementRetarget())) { // UFG_MOBILE_RETARGET_GATE
    float focusDistance =
        (match->GetDesignatedPossessionPlayer()->GetPosition() - spatialState.position).GetLength();

    if (currentAnim->functionType != e_FunctionType_Movement &&
        command.desiredFunctionType == e_FunctionType_Movement)
      return false;
    if (currentAnim->functionType == e_FunctionType_Movement &&
        command.desiredFunctionType == e_FunctionType_Movement &&
        ((CastPlayer()->HasPossession() && !directControl) ||
         focusDistance > 12.0f))
      return false;
    if (currentAnim->functionType == e_FunctionType_Movement &&
        command.desiredFunctionType == e_FunctionType_Movement &&
        currentAnim->frameNum + minRemainingMovementReQueueFrames >
            currentAnim->anim->GetEffectiveFrameCount())
      return false;
    if (currentAnim->functionType == e_FunctionType_Movement &&
        command.desiredFunctionType == e_FunctionType_Movement &&
        (!allowMovementReQueue || reQueueDelayFrames > 0))
      return false;
    if (currentAnim->functionType == e_FunctionType_BallControl &&
        command.desiredFunctionType == e_FunctionType_BallControl &&
        (!allowBallControlReQueue || currentAnim->frameNum > maxBallControlReQueueFrame ||
         reQueueDelayFrames > 0))
      return false;
    if (currentAnim->functionType == e_FunctionType_BallControl &&
        command.desiredFunctionType == e_FunctionType_Trap)
      return false;
    if (currentAnim->functionType == e_FunctionType_Trap &&
        command.desiredFunctionType == e_FunctionType_Trap &&
        (!allowTrapReQueue ||
         currentAnim->frameNum + minRemainingTrapReQueueFrames > currentAnim->touchFrame ||
         reQueueDelayFrames > 0))
      return false;
    if (currentAnim->functionType == e_FunctionType_Trap &&
        command.desiredFunctionType == e_FunctionType_BallControl &&
        (!allowTrapReQueue ||
         currentAnim->frameNum + minRemainingTrapReQueueFrames > currentAnim->touchFrame ||
         reQueueDelayFrames > 0))
      return false;

    // too similar to what we are already trying to accomplish
    if (currentAnim->originatingCommand.desiredFunctionType == command.desiredFunctionType &&
        ((currentAnim->originatingCommand.desiredDirection *
          currentAnim->originatingCommand.desiredVelocityFloat) -
         (command.desiredDirection * command.desiredVelocityFloat))
                .GetLength() < (directControl ? .60f : 1.5f)) {
      return false;
    }

    // requeue not needed?
    if ((currentAnim->functionType == e_FunctionType_Movement &&
         command.desiredFunctionType == e_FunctionType_Movement) ||
        (currentAnim->functionType == e_FunctionType_BallControl &&
         command.desiredFunctionType == e_FunctionType_BallControl) ||
        (currentAnim->functionType == e_FunctionType_Trap &&
         command.desiredFunctionType == e_FunctionType_BallControl) ||
        (currentAnim->functionType == e_FunctionType_Trap &&
         command.desiredFunctionType == e_FunctionType_Trap)) {
      // current change in momentum
      Vector3 plannedMomentumChange = currentAnim->outgoingMovement - currentAnim->incomingMovement;
      Vector3 desiredMomentumChange =
          (command.desiredDirection * command.desiredVelocityFloat) - spatialState.movement;

      if ((desiredMomentumChange.GetDotProduct(plannedMomentumChange) > 0.0f &&
           desiredMomentumChange.GetDistance(plannedMomentumChange) < (directControl ? 1.6f : 4.0f)) ||
          desiredMomentumChange.GetDotProduct(plannedMomentumChange) > 0.8f ||
          desiredMomentumChange.GetDistance(plannedMomentumChange) < (directControl ? .85f : 2.0f)) {
        return false;
      }
    }

    // don't requeue movement to ballcontrol halfway movement anims, unless there's a serious change
    // of movement desired
    if ((currentAnim->functionType == e_FunctionType_Movement) &&
        command.desiredFunctionType == e_FunctionType_BallControl &&
        (match->GetActualTime_ms() - CastPlayer()->GetLastTouchTime_ms() < (directControl ? 160 : 600) &&
         CastPlayer()->GetLastTouchType() == e_TouchType_Intentional_Kicked) &&
        CastPlayer()->HasPossession()) {  // && !CastPlayer()->AllowLastDitch()) {
      float desiredMovementChange =
          (spatialState.movement - (command.desiredDirection * command.desiredVelocityFloat))
              .GetLength();
      if (desiredMovementChange < (directControl ? .30f : 1.0f))
        return false;
    }
  }
  // UFG_CLOSE_DRIBBLE_REQUEUE_END

  if (localInterruptAnim != e_InterruptAnim_ReQueue || currentAnim->frameNum > 12)
    CalculateFactualSpatialState();
  // if (player->GetDebug()) printf("time: %lu\n", match->GetActualTime_ms());

  assert(command.desiredLookAt.coords[2] == 0.0f);

  fullSwing = command.desiredFunctionType == e_FunctionType_Shot &&
              (command.modifier & e_PlayerCommandModifier_PowerShot);

  // CREATE A CRUDE SET OF POTENTIAL ANIMATIONS

  CrudeSelectionQuery query;

  query.byFunctionType = true;
  query.functionType = command.desiredFunctionType;

  query.byFoot = false;
  query.foot = spatialState.foot == e_Foot_Left ? e_Foot_Right : e_Foot_Left;

  // query.heedForcedFoot = true;
  // query.strongFoot = e_Foot_Right; // todo: take from player data

  // hax: long pass uses same anims as short pass
  if (query.functionType == e_FunctionType_LongPass)
    query.functionType = e_FunctionType_ShortPass;

  if (command.touchInfo.desiredPower != 0.0f) {
    query.byOutgoingBallDirection = true;
    query.outgoingBallDirection =
        command.touchInfo.desiredDirection.GetRotated2D(-spatialState.angle);
    if (match->GetBallRetainer() != player) {
      const bool pass = query.functionType == e_FunctionType_ShortPass ||
                        query.functionType == e_FunctionType_HighPass;
      if (pass || query.functionType == e_FunctionType_Shot) {
        query.ownFoot = player->GetPlayerData()->IsLeftFooted() ? "left_foot" : "right_foot";
        query.ownFootDeviation = (pass ? .17f : .12f) * pi;
      }
    }
  }

  query.byIncomingVelocity = true;
  query.incomingVelocity = spatialState.enumVelocity;

  if (query.functionType != e_FunctionType_Movement && query.incomingVelocity == e_Velocity_Dribble)
    query.incomingVelocity = e_Velocity_Walk;

  query.incomingVelocity_Strict = false;
  if (query.functionType != e_FunctionType_Movement &&
      query.functionType != e_FunctionType_BallControl) {
    query.incomingVelocity_ForceLinearity = false;
    if (query.functionType != e_FunctionType_Deflect) {
      query.incomingVelocity_NoDribbleToSprint = true;
      if (query.functionType != e_FunctionType_ShortPass &&
          query.functionType != e_FunctionType_LongPass &&
          query.functionType != e_FunctionType_HighPass &&
          query.functionType != e_FunctionType_Shot) {
        query.incomingVelocity_ForceLinearity = true;
        query.incomingVelocity_NoDribbleToIdle = true;
      } else {  // passes and such
        query.incomingVelocity_ForceLinearity = false;
        query.incomingVelocity_NoDribbleToIdle = false;
      }
    } else {  // deflect
      query.incomingVelocity_NoDribbleToSprint = false;
      query.incomingVelocity_NoDribbleToIdle = false;
    }
  } else {
    query.incomingVelocity_Strict = true;
  }

  query.byIncomingBodyDirection = true;

  query.incomingBodyDirection = spatialState.relBodyDirectionVec;
  if (query.functionType != e_FunctionType_Movement) {
    query.incomingBodyDirection_Strict = false;
    if (query.functionType != e_FunctionType_Deflect) {
      if (query.functionType != e_FunctionType_BallControl) {
        query.incomingBodyDirection_ForceLinearity = true;
      } else {
        query.incomingBodyDirection_ForceLinearity =
            false;  // new, we want to be able to use ballcontrol anims as trap more often to stop
                    // ball from rolling past us
      }
    } else {  // deflect
      query.incomingBodyDirection_ForceLinearity = false;
    }
  } else {
    query.incomingBodyDirection_Strict = true;
  }

  query.bySide = false;
  if (command.useDesiredLookAt &&
      currentAnim->anim->GetVariable("outgoing_special_state").compare("") == 0 &&
      match->GetBallRetainer() != CastPlayer()) {
    Vector3 playerLookAtVec =
        (command.desiredLookAt - spatialState.position).GetNormalized(spatialState.directionVec);
    query.lookAtVecRel = playerLookAtVec.GetRotated2D(-spatialState.angle);
    query.bySide = true;
  }

  if (command.onlyDeflectAnimsThatPickupBall == true) {
    query.byPickupBall = true;
    query.pickupBall = true;
  }

  if (command.desiredFunctionType == e_FunctionType_Trap ||
      command.desiredFunctionType == e_FunctionType_Interfere ||
      command.desiredFunctionType == e_FunctionType_Deflect) {
    query.byIncomingBallDirection = true;
    query.incomingBallDirection =
        (currentMentalImage->GetBallPrediction(180) - currentMentalImage->GetBallPrediction(120))
            .GetRotated2D(-spatialState.angle)
            .GetNormalized(Vector3(0));  // todo: proper prediction time
  }

  /*
  if (player->GetDebug()) {
    SetYellowDebugPilon(match->GetBall()->Predict(CastPlayer()->GetTimeNeededToGetToBall_ms()).Get2D());
    if (CastPlayer()->AllowLastDitch()) {
      SetGreenDebugPilon(match->GetBall()->Predict(CastPlayer()->GetTimeNeededToGetToBall_optimistic_ms()).Get2D());
      SetRedDebugPilon(Vector3(0, 0, -1));
    } else {
      SetRedDebugPilon(match->GetBall()->Predict(CastPlayer()->GetTimeNeededToGetToBall_optimistic_ms()).Get2D());
      SetGreenDebugPilon(Vector3(0, 0, -1));
    }
  }
  */

  if (CastPlayer()->AllowLastDitch()) {
    query.allowLastDitchAnims = true;
  } else {
    query.allowLastDitchAnims = false;
  }

  if (command.desiredFunctionType == e_FunctionType_Trip) {
    query.byTripType = true;
    query.tripType = command.tripType;
  }

  query.properties.Set("incoming_special_state",
                       currentAnim->anim->GetVariable("outgoing_special_state"));
  if (match->GetBallRetainer() == player)
    query.properties.Set("incoming_retain_state",
                         currentAnim->anim->GetVariable("outgoing_retain_state"));
  if (command.useSpecialVar1)
    query.properties.Set("specialvar1", command.specialVar1);
  if (command.useSpecialVar2)
    query.properties.Set("specialvar2", command.specialVar2);
  // 2027.26: a keeper's throw from the hands - two-handed over the head for a short throw,
  // one-handed overarm (CMU mocap, specialvar1 1) for a long one (keeperthrow.hpp).
  const bool throwIn = match->GetBallRetainer() == player &&
                       team->GetController()->GetPieceTaker() == player &&
                       team->GetController()->GetSetPieceType() == e_SetPiece_ThrowIn &&
                       CastPlayer()->GetFormationEntry().role != e_PlayerRole_GK;
  if (throwIn && !command.useSpecialVar1) {
    query.properties.Set("specialvar1", real(ufg::kThrowInClip));
  } else if (match->GetBallRetainer() == player && !command.useSpecialVar1 &&
      (command.desiredFunctionType == e_FunctionType_ShortPass ||
       command.desiredFunctionType == e_FunctionType_LongPass ||
       command.desiredFunctionType == e_FunctionType_HighPass)) {
    Player* target = command.touchInfo.targetPlayer ? command.touchInfo.targetPlayer
                                                    : command.touchInfo.forcedTargetPlayer;
    const float distance = target ? (target->GetPosition() - player->GetPosition()).GetLength() : 0.0f;
    query.properties.Set("specialvar1",
                         real(ufg::KeeperThrowStyle(
                             command.desiredFunctionType != e_FunctionType_ShortPass, distance)));
  }

  if (currentAnim->anim->GetVariable("outgoing_special_state").compare("") != 0)
    query.incomingVelocity = e_Velocity_Idle;  // standing up anims always start out idle

  DataSet dataSet;
  anims->CrudeSelection(dataSet, query);
  // 2027.55: a keeper caught in a slow step may still dive from the spot. Only the dives along his
  // step were offered, so a step the wrong way before the shot meant no dive to the side at all.
  if (command.desiredFunctionType == e_FunctionType_Deflect && match->GetBallRetainer() != player &&
      query.incomingVelocity == e_Velocity_Walk && spatialState.floatVelocity < 4.2f) {
    CrudeSelectionQuery still = query;
    still.incomingVelocity = e_Velocity_Idle;
    DataSet more;
    anims->CrudeSelection(more, still);
    for (const int id : more)
      if (std::find(dataSet.begin(), dataSet.end(), id) == dataSet.end())
        dataSet.push_back(id);
  }
  // if (command.desiredFunctionType == e_FunctionType_Special) printf("size: %i\n",
  // dataSet.size());
  if (dataSet.size() == 0) {
    if (command.desiredFunctionType == e_FunctionType_Movement) {
      // if (player->GetDebug()) printf("selected player: ");
      if (Verbose())
        printf("no movement animations to begin with (humanoid)\n");
      dataSet.push_back(
          GetIdleMovementAnimID());  // do with idle anim (should not happen too often, only after
                                     // weird bumps when there's for example a need for a sprint
                                     // anim at an impossible body angle, after a trip of whatever)
    } else
      return false;
  }

  // printf("dataset size after crude selection: %i\n", dataSet.size());

  if (command.useDesiredMovement) {
    Vector3 relDesiredDirection = command.desiredDirection.GetRotated2D(-spatialState.angle);
    float desiredAnimationVelocityFloat = command.desiredVelocityFloat;

    // // special case: 90 degrees cornering is tough with weak foot [hax version]
    // radian angle = command.desiredDirection.GetAngle2D(spatialState.directionVec);
    // if (command.desiredFunctionType == e_FunctionType_BallControl && adaptedDesiredVelocityFloat
    // > dribbleVelocity && spatialState.floatVelocity > dribbleVelocity &&
    //     fabs(angle) > 0.3 * pi && fabs(angle) < 0.8 * pi && angle > 0)
    //     adaptedDesiredVelocityFloat = idleVelocity;

    SetMovementSimilarityPredicate(relDesiredDirection,
                                   FloatToEnumVelocity(desiredAnimationVelocityFloat));
    SetBodyDirectionSimilarityPredicate(command.desiredLookAt);
    // if (player->GetDebug()) printf("%f\n", command.desiredVelocityFloat);

    /*
    // see what anims are missing for optimum play (for debug)
    if (1 == 2) {// && player->GetDebug()) {
      if (command.desiredFunctionType == e_FunctionType_Movement && command.useDesiredLookAt) {

        DataSet lenientDataSet = dataSet;
        _KeepBestMovementAnims(lenientDataSet, command);
        _KeepBestBodyDirectionAnims(lenientDataSet, command);

        DataSet strictDataSet = dataSet;
        _KeepBestBodyDirectionAnims(strictDataSet, command, false); // removes anims with too much
    deviation _KeepBestMovementAnims(strictDataSet, command); // now can only select best movement
    anim from this stricter selection _KeepBestBodyDirectionAnims(strictDataSet, command);

        SetFootSimilarityPredicate(spatialState.foot);
        std::stable_sort(lenientDataSet.begin(), lenientDataSet.end(), [this](int a, int b){ return
    CompareFootSimilarity(a, b); }); std::stable_sort(strictDataSet.begin(), strictDataSet.end(),
    [this](int a, int b){ return CompareFootSimilarity(a, b); });
        SetIncomingVelocitySimilarityPredicate(spatialState.enumVelocity);
        std::stable_sort(lenientDataSet.begin(), lenientDataSet.end(), [this](int a, int b){ return
    CompareIncomingVelocitySimilarity(a, b); }); std::stable_sort(strictDataSet.begin(),
    strictDataSet.end(), [this](int a, int b){ return CompareIncomingVelocitySimilarity(a, b); });
        SetIncomingBodyDirectionSimilarityPredicate(spatialState.relBodyDirectionVec);
        std::stable_sort(lenientDataSet.begin(), lenientDataSet.end(), [this](int a, int b){ return
    CompareIncomingBodyDirectionSimilarity(a, b); }); std::stable_sort(strictDataSet.begin(),
    strictDataSet.end(), [this](int a, int b){ return CompareIncomingBodyDirectionSimilarity(a, b);
    });

        // this would mean there's a missing anim: the movement from the strict set with the body
    dir of the lenient one. check it out if (lenientDataSet.at(0) != strictDataSet.at(0)) {
          MissingAnim missingAnim;
          missingAnim.outgoingDirection =
    ForceIntoPreferredDirectionVec(anims->GetAnim(*lenientDataSet.begin())->GetOutgoingDirection());
          missingAnim.outgoingVelocity =
    FloatToEnumVelocity(anims->GetAnim(*lenientDataSet.begin())->GetOutgoingVelocity());
          // missingAnim.outgoingBodyDirection =
    ForceIntoAllowedBodyDirectionVec(anims->GetAnim(*strictDataSet.begin())->GetOutgoingBodyDirection()).
    // relative to strict
          //
    GetRotated2D(ForceIntoPreferredDirectionAngle(anims->GetAnim(*strictDataSet.begin())->GetOutgoingAngle())).
    // make absolute to strict
          //
    GetRotated2D(-ForceIntoPreferredDirectionAngle(anims->GetAnim(*lenientDataSet.begin())->GetOutgoingAngle()));
    // make relative to lenient outgoing missingAnim.outgoingBodyDirection =
    ForceIntoAllowedBodyDirectionVec(anims->GetAnim(*strictDataSet.begin())->GetOutgoingBodyDirection().
    // relative to strict
                                                                               GetRotated2D(ForceIntoPreferredDirectionAngle(anims->GetAnim(*strictDataSet.begin())->GetOutgoingAngle())).
    // make absolute to strict
                                                                               GetRotated2D(-ForceIntoPreferredDirectionAngle(anims->GetAnim(*lenientDataSet.begin())->GetOutgoingAngle())));
    // make relative to lenient outgoing

          missingAnim.angleDifference =
    fabs(missingAnim.outgoingBodyDirection.GetAngle2D(anims->GetAnim(*lenientDataSet.begin())->GetOutgoingBodyDirection()));

          if (missingAnim.outgoingVelocity == e_Velocity_Dribble &&
    missingAnim.outgoingBodyDirection.GetDotProduct(Vector3(0, -1, 0)) > 0.96f) { printf("***
    missing anim detected ***\n"); printf("* set sizes: lenient: %i, strict %i\n",
    lenientDataSet.size(), strictDataSet.size()); printf("* best lenient anim: %s\n",
    anims->GetAnim(*lenientDataSet.begin())->GetName().c_str()); printf("* best strict  anim: %s\n",
    anims->GetAnim(*strictDataSet.begin())->GetName().c_str()); printf("desired anim: dir %f, %f,
    %f; velo %i; bodydir(abs) %f, %f, %f\n", missingAnim.outgoingDirection.coords[0],
    missingAnim.outgoingDirection.coords[1], missingAnim.outgoingDirection.coords[2],
    missingAnim.outgoingVelocity, missingAnim.outgoingBodyDirection.coords[0],
    missingAnim.outgoingBodyDirection.coords[1], missingAnim.outgoingBodyDirection.coords[2]);
            printf("*****************************\n");
          }

          match->AddMissingAnim(missingAnim);
        }

      }
    }
    */

    if (player->GetDebug() && spatialDebugPilons &&
        command.desiredFunctionType != e_FunctionType_Movement) {
      SetRedDebugPilon(spatialState.position +
                       command.desiredDirection * (0.55f + command.desiredVelocityFloat * 0.5f));
    }

    if (command.desiredFunctionType == e_FunctionType_Movement) {
      // this makes body dirs lots better, at the cost of less correct movement anims. todo: maybe
      // it's an idea to actually use this, and then allow more deviation in the physics code to fix
      // the incorrect movement.
      // if (command.useDesiredLookAt) _KeepBestBodyDirectionAnims(dataSet, command, false, 0.5f *
      // pi);

      // now strict-select from the remainder
      _KeepBestDirectionAnims(dataSet, command, true);
      if (command.useDesiredLookAt)
        _KeepBestBodyDirectionAnims(dataSet, command, true);

      if (player->GetDebug() && spatialDebugPilons) {
        if (command.useDesiredLookAt)
          SetYellowDebugPilon(command.desiredLookAt);
        else
          SetYellowDebugPilon(Vector3(0, 0, -10));
        SetBlueDebugPilon(spatialState.position +
                          command.desiredDirection * (0.6f + command.desiredVelocityFloat * 0.5f));
        // printf("%i anims left\n", dataSet.size());
      }

    }

    else if (command.desiredFunctionType == e_FunctionType_BallControl) {
      bool strict = true;
      if (CastPlayer()->AllowLastDitch()) {
        strict = false;
      }
      float allowedBaseAngle = 0.0f * pi;
      int allowedVelocitySteps =
          0;  // last ditch anims are always allowed > 0 velocity steps, as long as strict is false
      if (command.useDesiredLookAt)
        _KeepBestBodyDirectionAnims(dataSet, command, strict,
                                    allowedBaseAngle);  // needed for idle outgoing velo, probably
      _KeepBestDirectionAnims(dataSet, command, strict, allowedBaseAngle, allowedVelocitySteps);

      /*
      if (player->GetDebug()) {
      //  if (command.useDesiredLookAt) SetYellowDebugPilon(command.desiredLookAt);
        SetYellowDebugPilon(spatialState.position + command.desiredDirection * (0.25f +
      command.desiredVelocityFloat * 0.5f));
      }
      */
    }

    else if (command.desiredFunctionType == e_FunctionType_Trap) {
      /*
      bool haste = false;
      // doesn't work well for long anims: they may be disregarded early on as panicky, yet then
      missed when we are starting to panic because they have a long 'fadein' if
      (currentAnim->functionType != e_FunctionType_Trap) { float hasteFactor =
      GetHasteFactor(false); if (hasteFactor > 0.5f) hasteFactor = true; std::string hasteString =
      hasteFactor ? "YES! PANIC!" : "nah relax bro"; if (player->GetDebug()) printf("haste: %s:
      %f\n", hasteString.c_str(), hasteFactor);
      }*/

      // if (player->GetDebug()) relDesiredDirection.Print();

      bool strict = true;
      if (CastPlayer()->AllowLastDitch(false) || _HighOrBouncyBall())
        strict = false;
      float allowedBaseAngle = 0.3f * pi;
      int allowedVelocitySteps = 2;
      int bestBallControlQuadrantID = -1;
      _KeepBestDirectionAnims(dataSet, command, strict, allowedBaseAngle, allowedVelocitySteps,
                              bestBallControlQuadrantID);
      if (command.useDesiredLookAt)
        _KeepBestBodyDirectionAnims(dataSet, command, strict, allowedBaseAngle);
      /*
      if (player->GetDebug()) {
        if (CastPlayer()->AllowLastDitch()) printf("  * lastditch allowed\n");
        if (!strict) printf("  * nonstrict!\n");
        DataSet::iterator iter = dataSet.begin();
        while (iter != dataSet.end()) {
          printf("  candidate: %s\n", anims->GetAnim(*iter)->GetName().c_str());
          iter++;
        }
      }
      */

      if (Verbose())
        if (query.allowLastDitchAnims)
          printf("trap: last ditch allowed\n");

      // when too unlike command's desired movement, just don't go for it (and hope for another
      // ballcontrol/trap anim to save us later on)
      if (!_HighOrBouncyBall() && query.allowLastDitchAnims == false) {
        assert(!dataSet.empty());
        Vector3 desiredMovement = command.desiredDirection * command.desiredVelocityFloat;
        Animation* bestWeGot = anims->GetAnim(*dataSet.begin());
        Vector3 bestWeGotMovement =
            bestWeGot->GetOutgoingMovement().GetRotated2D(spatialState.angle);
        float currentDesiredDot = command.desiredDirection.GetDotProduct(spatialState.directionVec);

        bool allowAnim = true;

        radian angleDiff = fabs(bestWeGot->GetOutgoingDirection()
                                    .GetRotated2D(spatialState.angle)
                                    .GetAngle2D(command.desiredDirection));
        if (angleDiff > 0.375f * pi) {  // so we accept at least either 000 or 135 deg anims, which
                                        // are two common anim types that are often available
          allowAnim = false;
          if (player->GetDebug())
            printf(" _1_ ");
        }

        Vector3 desiredBestDiff = bestWeGotMovement - desiredMovement;
        if ((desiredBestDiff.GetLength() > walkVelocity + 0.5f && currentDesiredDot > 0.0f) ||
            (desiredBestDiff.GetLength() > sprintVelocity + 0.5f &&
             currentDesiredDot <= 0.0f)) {  // + margin
          allowAnim = false;
          if (player->GetDebug())
            printf(" _2_ ");
        }

        if (!allowAnim) {
          if (player->GetDebug())
            printf(
                "nope, too wrong! (%s) (%f to %f)\n", bestWeGot->GetName().c_str(),
                FixAngle(bestWeGot->GetOutgoingDirection().GetAngle2D()),
                FixAngle(command.desiredDirection.GetRotated2D(-spatialState.angle).GetAngle2D()));
          return false;
        }
      }

    }

    else if (command.desiredFunctionType == e_FunctionType_Interfere) {
      bool strict = false;
      float allowedAngle = 0.3f * pi;
      int allowedVelocitySteps = 1;
      if (command.strictMovement == e_StrictMovement_True)
        strict = true;

      _KeepBestDirectionAnims(dataSet, command, strict, allowedAngle, allowedVelocitySteps);
      if (command.useDesiredLookAt)
        _KeepBestBodyDirectionAnims(dataSet, command, strict, allowedAngle);
    }
  }
  // if (CastPlayer()->GetDebug()) printf("dataset size: %i\n", dataSet.size());

  // 2027.14: motion-captured clips (tools/mocap, variable ufg_mocap = 1) first, as the weakest
  // key: they only win among candidates every later sort rates equal. Without it the load
  // (alphabetical) order decided those ties, always for the old hand-made clips.
  static const bool preferMocap = GetConfiguration()->GetBool("prefer_mocap", true);
  if (preferMocap) {
    SetNumericVariableSimilarityPredicate("ufg_mocap", 1);
    std::stable_sort(dataSet.begin(), dataSet.end(),
                     [this](int a, int b) { return CompareNumericVariable(a, b); });
  }

  SetNumericVariableSimilarityPredicate("priority", 0);
#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareNumericVariable(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareNumericVariable(a, b); });
#endif

  int desiredIdleLevel = 0;
  if (!match->IsInPlay())
    desiredIdleLevel = 2;
  if (match->IsInSetPiece())
    desiredIdleLevel = 1;
  else if ((match->GetBall()->Predict(200) - spatialState.position).GetLength() > 16.0f)
    desiredIdleLevel = 1;
  SetNumericVariableSimilarityPredicate("idlelevel", desiredIdleLevel);
#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareNumericVariable(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareNumericVariable(a, b); });
#endif

  SetFootSimilarityPredicate(spatialState.foot);
#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareFootSimilarity(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareFootSimilarity(a, b); });
#endif

  if (command.desiredFunctionType != e_FunctionType_BallControl) {
    SetIncomingBodyDirectionSimilarityPredicate(spatialState.relBodyDirectionVec);
#ifdef dataSetSortable
    dataSet.sort([this](int a, int b) { return CompareIncomingBodyDirectionSimilarity(a, b); });
#else
    std::stable_sort(dataSet.begin(), dataSet.end(),
                     [this](int a, int b) { return CompareIncomingBodyDirectionSimilarity(a, b); });
#endif
  }

  // moved down
  SetIncomingVelocitySimilarityPredicate(spatialState.enumVelocity);
#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareIncomingVelocitySimilarity(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareIncomingVelocitySimilarity(a, b); });
#endif

  // disabled, are deleted earlier on anyways (not for all types yet! todo!)
  /*
    if (command.useDesiredLookAt) {
      SetBodyDirectionSimilarityPredicate(command.desiredLookAt, command.desiredDirection);
      #ifdef dataSetSortable
      dataSet.sort([this](int a, int b){ return CompareBodyDirectionSimilarity(a, b); });
      #else
      std::stable_sort(dataSet.begin(), dataSet.end(), [this](int a, int b){ return
    CompareBodyDirectionSimilarity(a, b); }); #endif
    }
  */

  // OLD METHOD
  if (command.useDesiredTripDirection) {
    Vector3 relDesiredTripDirection =
        command.desiredTripDirection.GetRotated2D(-spatialState.angle);
    SetTripDirectionSimilarityPredicate(relDesiredTripDirection);
#ifdef dataSetSortable
    dataSet.sort([this](int a, int b) { return CompareTripDirectionSimilarity(a, b); });
#else
    std::stable_sort(dataSet.begin(), dataSet.end(),
                     [this](int a, int b) { return CompareTripDirectionSimilarity(a, b); });
#endif
    // if (player->GetDebug() && command.desiredFunctionType == e_FunctionType_Trip)
    // SetRedDebugPilon(player->GetPosition() + command.desiredTripDirection * 5);
  }

  // OLD METHOD
  if (command.desiredFunctionType != e_FunctionType_Movement) {
#ifdef dataSetSortable
    dataSet.sort([this](int a, int b) { return CompareBaseanimSimilarity(a, b); });
#else
    std::stable_sort(dataSet.begin(), dataSet.end(),
                     [this](int a, int b) { return CompareBaseanimSimilarity(a, b); });
#endif
  }

  if (command.desiredFunctionType == e_FunctionType_Deflect) {
#ifdef dataSetSortable
    dataSet.sort([this](int a, int b) { return CompareCatchOrDeflect(a, b); });
#else
    std::stable_sort(dataSet.begin(), dataSet.end(),
                     [this](int a, int b) { return CompareCatchOrDeflect(a, b); });
#endif
  }

  // 2027.54: he kicks with his own foot when one of its clips reaches the ball, with the other
  // one when it does not (GetBestCheatableAnimID takes the first clip that reaches it). The
  // foot used to be decided by the alphabet: every pass was right-footed, every shot left-footed.
  if (match->GetBallRetainer() != player &&
      (command.desiredFunctionType == e_FunctionType_ShortPass ||
       command.desiredFunctionType == e_FunctionType_LongPass ||
       command.desiredFunctionType == e_FunctionType_HighPass ||
       command.desiredFunctionType == e_FunctionType_Shot)) {
    const std::string other = player->GetPlayerData()->IsLeftFooted() ? "right_" : "left_";
    const auto weak = std::stable_partition(dataSet.begin(), dataSet.end(), [this, &other](int id) {
      return anims->GetAnim(id)->GetVariable("touch_bodypart").compare(0, other.size(), other) != 0;
    });
    if (command.touchInfo.desiredPower != 0.0f) {
      // his own foot: the clips made for this direction first, then the nearest ones
      const Vector3 out = command.touchInfo.desiredDirection.GetRotated2D(-spatialState.angle)
                              .Get2D()
                              .GetNormalized(Vector3(0, -1, 0));
      const auto beyond = [this, &out](int id) {
        const Animation* anim = anims->GetAnim(id);
        const Vector3 made =
            GetVectorFromString(anim->GetVariable("balldirection")).Get2D().GetNormalized(out);
        return std::max(0.0f,
                        float(std::fabs(out.GetAngle2D(made))) - AllowedBallDirectionDeviation(anim));
      };
      std::stable_sort(dataSet.begin(), weak,
                       [&beyond](int a, int b) { return beyond(a) < beyond(b); });
    }
    // 2027.56 a cannon wants the whole swing: the clips with the long back-swing first.
    if (fullSwing)
      std::stable_partition(dataSet.begin(), weak, [this](int id) {
        return atoi(anims->GetAnim(id)->GetVariable("touchframe").c_str()) >= 22;
      });
  }

  /*
  DataSet::iterator iter = dataSet.begin();
  while (iter != dataSet.end()) {
    Animation *anim = anims->GetAnim(*iter);
    if (player->GetDebug()) printf("animname: %s\n", anim->GetName().c_str());
    iter++;
  }
  */

  int selectedAnimID = -1;
  std::vector<Vector3> positions_tmp;
  int touchFrame_tmp = -1;
  float radiusOffset_tmp = 0.0f;
  Vector3 touchPos_tmp;
  Vector3 fullActionSmuggle_tmp;
  Vector3 actionSmuggle_tmp;
  radian rotationSmuggle_tmp = 0;

  if (dataSet.size() == 0 && command.desiredFunctionType == e_FunctionType_Movement) {
    if (Verbose())
      printf("no movement animations left (humanoid)\n");
    dataSet.push_back(
        GetIdleMovementAnimID());  // do with idle anim (should not happen too often, only after
                                   // weird bumps when there's for example a need for a sprint anim
                                   // at an impossible body angle, after a trip of whatever)
  }

  // if (player->GetDebug()) printf("chosen: %s\n",
  // anims->GetAnim(*dataSet.begin())->GetName().c_str());

  Vector3 desiredBodyDirectionRel = Vector3(0, -1, 0);
  if (command.useDesiredLookAt)
    desiredBodyDirectionRel =
        (command.desiredLookAt - (spatialState.position + spatialState.movement * 0.1f))
            .GetNormalized(Vector3(0, -1, 0))
            .GetRotated2D(-spatialState.angle);  // todo: this is a hax, fix that

  if (command.desiredFunctionType == e_FunctionType_Movement ||
      command.desiredFunctionType == e_FunctionType_Trip ||
      command.desiredFunctionType == e_FunctionType_Special) {
    selectedAnimID = *dataSet.begin();
    Animation* nextAnim = anims->GetAnim(selectedAnimID);
    Vector3 desiredMovement = command.desiredDirection * command.desiredVelocityFloat;
    if (command.desiredDirection.coords[2] != 0.0f) {
      command.desiredDirection.Print();
      printf("functiontype %i\n", command.desiredFunctionType);
    }
    assert(desiredMovement.coords[2] == 0.0f);
    Vector3 physicsVector = CalculatePhysicsVector(
        nextAnim, command.useDesiredMovement, desiredMovement, command.useDesiredLookAt,
        desiredBodyDirectionRel, positions_tmp, rotationSmuggle_tmp);
  } else if (command.desiredFunctionType == e_FunctionType_BallControl) {
    if (NeedTouch(*dataSet.begin(), command)) {
      float hasteFactor = GetHasteFactor(false);
      selectedAnimID = GetBestCheatableAnimID(
          dataSet, command.useDesiredMovement, command.desiredDirection,
          command.desiredVelocityFloat, command.useDesiredLookAt, desiredBodyDirectionRel,
          positions_tmp, touchFrame_tmp, radiusOffset_tmp, touchPos_tmp, fullActionSmuggle_tmp,
          actionSmuggle_tmp, rotationSmuggle_tmp, hasteFactor, localInterruptAnim,
          preferPassAndShot);
    }
  } else if (command.desiredFunctionType == e_FunctionType_Trap ||
             command.desiredFunctionType == e_FunctionType_Interfere ||
             command.desiredFunctionType == e_FunctionType_Deflect) {
    float hasteFactor = GetHasteFactor(false);
    selectedAnimID = GetBestCheatableAnimID(
        dataSet, command.useDesiredMovement, command.desiredDirection, command.desiredVelocityFloat,
        command.useDesiredLookAt, desiredBodyDirectionRel, positions_tmp, touchFrame_tmp,
        radiusOffset_tmp, touchPos_tmp, fullActionSmuggle_tmp, actionSmuggle_tmp,
        rotationSmuggle_tmp, hasteFactor, localInterruptAnim, preferPassAndShot);
    // 2027.26: no save clip reaches a shot into the corner (the hard-shot reach is reduced on
    // purpose) - the keeper used to stand still. He now dives at it anyway: the dive is picked
    // with a wide reach.
    Player* shooter = match->GetTeam(1 - team->GetID())->GetLastTouchPlayer();
    const Vector3 ballNow = match->GetBall()->Predict(0), ballVel = match->GetBall()->GetMovement();
    // 2027.55: also when some clip was found: the first one "in reach" often left the hands half
    // a metre from the ball although another dive meets it.
    if (command.desiredFunctionType == e_FunctionType_Deflect && shooter &&
        match->GetLastTouchTeamID() != team->GetID() &&
        ufg::ShotThreatensGoalMouth(ballNow.coords[0], ballNow.coords[1], ballNow.coords[2],
                                    ballVel.coords[0], ballVel.coords[1], ballVel.coords[2],
                                    pitchHalfW * team->GetSide(), 1.6f)) {
      // 2027.55: the keeper plans the save. For every clip and every moment to start it: how far
      // would the glove be from the ball when the two should meet (ufg::DiveMiss), the push-off of
      // that time included? He waits for the moment of the best one and steps across until then; a
      // ball nobody can reach gets the dive that comes closest. Before, the first clip "in reach"
      // was taken - hands up for a low ball, a long dive for one that came straight at him.
      // He knows the flight only when his reaction time after the strike is over.
      const float reaction = clamp(CastPlayer()->GetStat("physical_reaction"), 0.0f, 1.0f);
      const unsigned long seen_ms = match->GetActualTime_ms() - shooter->GetLastTouchTime_ms();
      const float toLine_s =
          (pitchHalfW * team->GetSide() - ballNow.coords[0]) / ballVel.coords[0];
      struct Dive {
        int id;
        float miss;
        int wait;
      };
      std::vector<Dive> dives;
      if (seen_ms >= ufg::KeeperReaction_ms(reaction, shooter->GetLastTouchTime_ms()))
        for (const int candidate : dataSet) {
          Animation* clip = anims->GetAnim(candidate);
          const int frame = atoi(clip->GetVariable("touchframe").c_str());
          Vector3 hands;  // from where the clip starts, his way in it included
          if (!std::static_pointer_cast<FootballAnimationExtension>(clip->GetExtension("football"))
                   ->GetTouchPos(frame, hands))
            continue;
          const float push = ufg::DivePush(frame * 0.01f, reaction);
          Dive best{candidate, 1000.0f, 0};
          for (int wait = 0; wait <= 90; wait += wait < 10 ? 1 : 3) {
            const Vector3 at = match->GetBall()->Predict((wait + frame) * 10);
            if (std::fabs(at.coords[0]) > pitchHalfW + 3.0f)
              break;  // (too late is a dive as well: he never watches a goal standing)
            const Vector3 gap = (at - spatialState.position).GetRotated2D(-spatialState.angle) - hands;
            const float aside = gap.Get2D().GetLength();
            const float late = std::max(0.0f, std::fabs(at.coords[0]) - (pitchHalfW - .05f));
            const float miss = ufg::DiveMiss(aside - push, at.coords[2] - hands.coords[2]) +
                               aside * .1f + (late > 0.0f ? 1.0f + late : 0.0f);
            if (miss < best.miss)
              best = {candidate, miss, wait};
          }
          if (best.miss < 1000.0f)
            dives.push_back(best);
        }
      std::sort(dives.begin(), dives.end(), [](const Dive& a, const Dive& b) { return a.miss < b.miss; });
      selectedAnimID = -1;
      const MentalImage* before = currentMentalImage;
      currentMentalImage = match->GetMentalImage(0);
      missDiveReach = true;
      const float bestMiss = dives.empty() ? 0.0f : dives.front().miss;
      // now, or a little later and better? With the ball almost there he goes in any case.
      const int latest = toLine_s < .24f ? 90 : 1;
      if (!dives.empty() && dives.front().wait <= latest)
        for (const Dive& dive : dives) {
          if (dive.wait > latest)
            continue;
          DataSet one;
          one.push_back(dive.id);
          selectedAnimID = GetBestCheatableAnimID(
              one, command.useDesiredMovement, command.desiredDirection, command.desiredVelocityFloat,
              command.useDesiredLookAt, desiredBodyDirectionRel, positions_tmp, touchFrame_tmp,
              radiusOffset_tmp, touchPos_tmp, fullActionSmuggle_tmp, actionSmuggle_tmp,
              rotationSmuggle_tmp, hasteFactor, localInterruptAnim, preferPassAndShot);
          if (selectedAnimID == -1)
            continue;
          const float push = ufg::DivePush(touchFrame_tmp * 0.01f, reaction);
          const float wanted = fullActionSmuggle_tmp.Get2D().GetLength();
          fullActionSmuggle_tmp = wanted > push ? fullActionSmuggle_tmp.Get2D() * (push / wanted)
                                                : fullActionSmuggle_tmp.Get2D();
          actionSmuggle_tmp = fullActionSmuggle_tmp;
          break;
        }
      missDiveReach = false;
      currentMentalImage = before;
      if (selectedAnimID != -1 && std::getenv("UFG_KEEPER_DEBUG"))
        std::printf("[keeper] t=%lu team=%d dive, gap %.2f, %.2f s to the line, touch in %.2f s at "
                    "z %.2f, move %.2f, of %d clips, speed %.1f (%s)\n",
                    match->GetActualTime_ms(), team->GetID(), bestMiss, toLine_s, touchFrame_tmp * .01f,
                    touchPos_tmp.coords[2], fullActionSmuggle_tmp.GetLength(), int(dataSet.size()),
                    spatialState.floatVelocity, anims->GetAnim(selectedAnimID)->GetName().c_str());
    }
  } else if (command.desiredFunctionType == e_FunctionType_ShortPass ||
             command.desiredFunctionType == e_FunctionType_LongPass ||
             command.desiredFunctionType == e_FunctionType_HighPass ||
             command.desiredFunctionType == e_FunctionType_Shot) {
    float hasteFactor = GetHasteFactor(false);
    selectedAnimID = GetBestCheatableAnimID(
        dataSet, command.useDesiredMovement, command.desiredDirection, command.desiredVelocityFloat,
        command.useDesiredLookAt, desiredBodyDirectionRel, positions_tmp, touchFrame_tmp,
        radiusOffset_tmp, touchPos_tmp, fullActionSmuggle_tmp, actionSmuggle_tmp,
        rotationSmuggle_tmp, hasteFactor, localInterruptAnim);
    /*
        if (player->GetDebug()) {
          if (CastPlayer()->AllowLastDitch()) printf("  * lastditch allowed\n");
          DataSet::iterator iter = dataSet.begin();
          while (iter != dataSet.end()) {
            printf("  candidate: %s\n", anims->GetAnim(*iter)->GetName().c_str());
            iter++;
          }
        }
    */
  } else if (command.desiredFunctionType == e_FunctionType_Sliding) {
    float hasteFactor = GetHasteFactor(false);
    selectedAnimID = GetBestCheatableAnimID(
        dataSet, command.useDesiredMovement, command.desiredDirection, command.desiredVelocityFloat,
        command.useDesiredLookAt, desiredBodyDirectionRel, positions_tmp, touchFrame_tmp,
        radiusOffset_tmp, touchPos_tmp, fullActionSmuggle_tmp, actionSmuggle_tmp,
        rotationSmuggle_tmp, hasteFactor, localInterruptAnim);
    if (selectedAnimID == -1) {
      if (dataSet.size() > 0) {
        selectedAnimID = *dataSet.begin();
        Animation* nextAnim = anims->GetAnim(selectedAnimID);
        Vector3 desiredMovement = command.desiredDirection * command.desiredVelocityFloat;
        assert(desiredMovement.coords[2] == 0.0f);
        Vector3 physicsVector = CalculatePhysicsVector(
            nextAnim, command.useDesiredMovement, desiredMovement, command.useDesiredLookAt,
            desiredBodyDirectionRel, positions_tmp, rotationSmuggle_tmp);
      }
    }
  }

  // check if we really want to requeue; if the anim we dug up is actually better than the current

  if (localInterruptAnim == e_InterruptAnim_ReQueue && selectedAnimID != -1 &&
      currentAnim->positions.size() > 1 && positions_tmp.size() > 1) {
    // don't requeue to same quadrant
    if (currentAnim->functionType == command.desiredFunctionType &&

        ((FloatToEnumVelocity(currentAnim->anim->GetOutgoingVelocity()) != e_Velocity_Idle &&
          currentAnim->anim->GetVariable("quadrant_id")
                  .compare(anims->GetAnim(selectedAnimID)->GetVariable("quadrant_id")) == 0) ||
         ((FloatToEnumVelocity(currentAnim->anim->GetOutgoingVelocity()) == e_Velocity_Idle &&
           FloatToEnumVelocity(anims->GetAnim(selectedAnimID)->GetOutgoingVelocity()) ==
               e_Velocity_Idle) &&
          fabs((ForceIntoPreferredDirectionAngle(currentAnim->anim->GetOutgoingAngle()) -
                ForceIntoPreferredDirectionAngle(
                    anims->GetAnim(selectedAnimID)->GetOutgoingAngle()))) < 0.06f * pi))) {
      selectedAnimID = -1;
      if (player->GetDebug() && !IsReleaseVersion())
        printf("rejecting requeue anim for leading into the same quadrant (type: %i)\n",
               command.desiredFunctionType);
    }
  }

  // make it so

  if (selectedAnimID != -1) {
    /*
    if (command.desiredFunctionType != e_FunctionType_Movement) {
      if (player->GetDebug()) {
        SetGreenDebugPilon(Vector3(0, 0, -1));
        SetYellowDebugPilon(Vector3(0, 0, -1));
        SetRedDebugPilon(Vector3(0, 0, -1));
      }
    }
    */

    *previousAnim = *currentAnim;

    currentAnim->anim = anims->GetAnim(selectedAnimID);
    currentAnim->id = selectedAnimID;
    CountAnimUsage(currentAnim->anim);
#if defined(__ANDROID__) && !defined(__aarch64__)
    static const bool footDebug = std::getenv("UFG_FOOT_DEBUG") != nullptr;
    if (footDebug && match->GetBallRetainer() != player &&
        command.desiredFunctionType >= e_FunctionType_ShortPass &&
        command.desiredFunctionType <= e_FunctionType_Shot)
      SDL_Log("[foot] type=%d prefers=%s kicks=%s clip=%s player=%s", int(command.desiredFunctionType),
              player->GetPlayerData()->IsLeftFooted() ? "left" : "right",
              anims->GetAnim(selectedAnimID)->GetVariable("touch_bodypart").c_str(),
              (anims->GetAnim(selectedAnimID)->GetName() + " touch=" +
               std::to_string(touchFrame_tmp - currentAnim->entryFrame)).c_str(),
              player->GetPlayerData()->GetLastName().c_str());
#endif
    // 2027.26 diagnostics: UFG_KEEPER_DEBUG=1 prints which throw a keeper uses from the hands.
    static const bool keeperDebug = std::getenv("UFG_KEEPER_DEBUG") != nullptr;
    if (keeperDebug && match->GetBallRetainer() == player &&
        currentAnim->anim->GetVariable("incoming_retain_state") != "" &&
        atoi(currentAnim->anim->GetVariable("touchframe").c_str()) > 0)
      std::printf("[keeper] t=%lu team=%d throw %s human=%d\n", match->GetActualTime_ms(),
                  team->GetID(), currentAnim->anim->GetName().c_str(),
                  player->GetExternalController() ? 1 : 0);
    currentAnim->functionType =
        command
            .desiredFunctionType;  // StringToFunctionType(currentAnim->anim->GetVariable("type"));
    currentAnim->entryFrame =
        touchFrame_tmp > 0
            ? MobileKickEntry(currentAnim->anim, command.desiredFunctionType, touchFrame_tmp)
            : 0;
    currentAnim->frameNum = currentAnim->entryFrame;
    if (currentAnim->entryFrame > 0 && int(positions_tmp.size()) > currentAnim->entryFrame) {
      const Vector3 skipped = positions_tmp.at(currentAnim->entryFrame).Get2D();
      for (auto& position : positions_tmp)
        position -= skipped;
    }
    currentAnim->touchFrame = touchFrame_tmp;
    currentAnim->originatingInterrupt = localInterruptAnim;
    currentAnim->radiusOffset = radiusOffset_tmp;
    currentAnim->touchPos = touchPos_tmp;
    currentAnim->rotationSmuggle.begin =
        clamp(ModulateIntoRange(-pi, pi,
                                spatialState.relBodyAngleNonquantized -
                                    currentAnim->anim->GetIncomingBodyAngle()) *
                  bodyRotationSmoothingFactor,
              -bodyRotationSmoothingMaxAngle *
                  (currentAnim->functionType == e_FunctionType_Movement ? 1.0f : 0.5f),
              bodyRotationSmoothingMaxAngle *
                  (currentAnim->functionType == e_FunctionType_Movement ? 1.0f : 0.5f));
    currentAnim->rotationSmuggle.end = rotationSmuggle_tmp;
    currentAnim->rotationSmuggleOffset = 0;
    currentAnim->fullActionSmuggle = fullActionSmuggle_tmp;
    currentAnim->actionSmuggle = actionSmuggle_tmp;
    currentAnim->actionSmuggleOffset = Vector3(0);
    currentAnim->actionSmuggleSustain = Vector3(0);  // calculated below
    currentAnim->actionSmuggleSustainOffset = Vector3(0);
    currentAnim->movementSmuggle = Vector3(0);  // needs to be reset here, else the previous calc is
                                                // used in upcoming 'calculatemovementsmuggle'
    currentAnim->movementSmuggleOffset = Vector3(0);
    currentAnim->incomingMovement = spatialState.movement;
    currentAnim->outgoingMovement = CalculateOutgoingMovement(positions_tmp);
    currentAnim->positions.clear();
    currentAnim->positions.assign(positions_tmp.begin(), positions_tmp.end());
    currentAnim->positionOffset = Vector3(0);
    currentAnim->originatingCommand = command;
    currentAnim->movementSmuggle =
        CalculateMovementSmuggle(command.desiredDirection, command.desiredVelocityFloat);
    currentAnim->movementSmuggleOffset = Vector3(0);

    /*
        // visualise difference between what we wanted and what we got
        if (player->GetDebug()) {
          if (command.desiredFunctionType == e_FunctionType_Movement) {
            SetBlueDebugPilon(spatialState.position + currentAnim->outgoingMovement);
            SetRedDebugPilon(spatialState.position +
       currentAnim->originatingCommand.desiredDirection *
       currentAnim->originatingCommand.desiredVelocityFloat);
            SetYellowDebugPilon(spatialState.position +
       currentAnim->originatingCommand.desiredDirection * command.desiredVelocityFloat);
          }
        }
    */

    /*
        // calculate actionsmugglesustain ** todo: broken!
        if (currentAnim->touchFrame != -1) {
          //int sustainFrames = currentAnim->anim->GetEffectiveFrameCount() -
       currentAnim->touchFrame - 1; currentAnim->actionSmuggleSustain = currentAnim->actionSmuggle *
       actionSmuggleSustainFactor;

          // only have a sustain when it makes the player brake
          // todo: make more precise, based on mps
          if (spatialState.movement.GetLength() < (spatialState.movement +
       currentAnim->actionSmuggleSustain).GetLength()) currentAnim->actionSmuggleSustain =
       Vector3(0);

          //if (currentAnim->functionType == e_FunctionType_Deflect || currentAnim->functionType ==
       e_FunctionType_Sliding) {
          //  currentAnim->actionSmuggleSustain *= 0.2f;
          //}
          assert(currentAnim->actionSmuggleSustain.coords[2] == 0.0f);
        }
    */

    return true;
  }

  return false;
}

bool Humanoid::NeedTouch(int animID, const PlayerCommand& command) {
  // when idle (and desiredvelo is idle as well), don't want to touch the ball every frame

  Animation* anim = anims->GetAnim(animID);

  if (FloatToEnumVelocity(anim->GetOutgoingVelocity() != e_Velocity_Idle))
    return true;
  if (command.desiredVelocityFloat > idleDribbleSwitch)
    return true;
  if (fabs(match->GetBall()->GetMovement().GetLength()) > 2.0f)
    return true;

  Vector3 animMovement = anim->GetOutgoingMovement().GetRotated2D(spatialState.angle) * 0.3f +
                         spatialState.movement * 0.7f;
  // todo: fix this ugly and averagely functioning code :p
  // if (FloatToEnumVelocity(anim->GetOutgoingVelocity()) == e_Velocity_Idle) {
  //  animMovement += anim->GetOutgoingBodyDirection().GetRotated2D(spatialState.angle) * 0.2;
  //}
  float animVelo = animMovement.GetLength();
  animMovement.Normalize(spatialState.directionVec);
  animMovement *= spatialState.movement.GetLength() * 0.8f + animVelo * 0.2f;

  Vector3 ballMovement = (currentMentalImage->GetBallPrediction(250).Get2D() -
                          currentMentalImage->GetBallPrediction(240).Get2D()) *
                         100;

  if (fabs(anim->GetOutgoingAngle()) > 0.125f * pi)
    return true;

  float distanceDeviation = (animMovement - ballMovement).GetLength();
  if (distanceDeviation >= 2.0)
    return true;

  float velocityDeviation =
      animMovement.GetLength() - ballMovement.GetLength();  // negative == ball is faster
  if (velocityDeviation < -1.4 || velocityDeviation >= 0.7)
    return true;

  if (FloatToEnumVelocity(anim->GetOutgoingVelocity()) != e_Velocity_Idle) {
    float angleDeviation =
        animMovement.GetNormalized(spatialState.directionVec)
            .GetDotProduct(ballMovement.GetNormalized(spatialState.directionVec));
    if (angleDeviation < 0.975)
      return true;
  }

  return false;
}

float Humanoid::GetBodyBallDistanceAdvantage(
    const Animation* anim, e_FunctionType functionType, const Vector3& animTouchMovement,
    const Vector3& touchMovement, const Vector3& incomingMovement, const Vector3& outgoingMovement,
    radian outgoingAngle, /*const Vector3 &animBallToBall2D, */ const Vector3& bodyPos,
    const Vector3& FFO, const Vector3& animBallPos2D, const Vector3& actualBallPos2D,
    const Vector3& ballMovement2D, float radiusFactor, float radiusCheatDistance, float decayPow,
    bool debug) const {
  assert(touchMovement.coords[2] == 0.0f);
  assert(bodyPos.coords[2] == 0.0f);

  // super simplistic debug version
  // if (animBallPos2D.GetDistance(actualBallPos2D) < radiusFactor * 1.0) return 1.0f; else return
  // 0.0f;

  float touchVelocity = touchMovement.GetLength();
  float animTouchVelocity = animTouchMovement.GetLength();
  float highestTouchVelocity =
      (animTouchVelocity > touchVelocity) ? animTouchVelocity : touchVelocity;

  float incomingVelocity = incomingMovement.GetLength();
  float outgoingVelocity = outgoingMovement.GetLength();
  float averageInOutVelocity = (incomingMovement + outgoingMovement).GetLength() * 0.5f;
  float highestInOutVelocity =
      (incomingVelocity > outgoingVelocity) ? incomingVelocity : outgoingVelocity;

  float highestVelocity =
      (highestTouchVelocity > highestInOutVelocity) ? highestTouchVelocity : highestInOutVelocity;

  float velocityChange = outgoingVelocity - incomingVelocity;
  float velocityChange_mps = velocityChange / (anim->GetFrameCount() * 0.01f);

  float bodyAnimBallBonus =
      1.0f -
      curve(NormalizedClamp(((bodyPos + FFO.GetNormalized(0) * 0.1f) - animBallPos2D).GetLength(),
                            0.0f, 0.7f),
            0.7f);  // less FFO feels better
  float bodyActualBallBonus =
      1.0f -
      curve(NormalizedClamp(((bodyPos + FFO.GetNormalized(0) * 0.1f) - actualBallPos2D).GetLength(),
                            0.0f, 0.7f),
            0.4f);
  float velocityBonus = 1.0f - NormalizedClamp(averageInOutVelocity, idleVelocity, sprintVelocity);
  float velocityChangeBonus = 1.0f - NormalizedClamp(velocityChange_mps / 20.0f, -1.0f, 1.0f);

  float radius = radiusFactor;
  radius *= 1.0f + 1.0f * bodyAnimBallBonus + 0.6f * bodyActualBallBonus +
            0.8f * bodyAnimBallBonus * bodyActualBallBonus + 0.0f * velocityChangeBonus +
            1.0f * velocityBonus;

  // more cheat for faster balls. rationale: with the current system, points in time are used as
  // 'check if legal ball touch', while in reality, this is a continuum. in other words, faster
  // balls have an unrealistic disadvantage in this system. this tries to restore this balance.
  // however; this widens the ball touch area, while a better solution would be to actually somehow
  // increase the number of checked points (or rather, to just check against the continuum instead
  // of against points)
  // radius *= 0.5f + clamp((ballMovement2D - touchMovement).GetLength() * 0.1f, 0.0f, 1.5f);

  float effectiveRadiusCheatDistance = radiusCheatDistance;

  Vector3 outgoingDirection;
  if (FloatToEnumVelocity(outgoingMovement.GetLength()) == e_Velocity_Idle) {
    outgoingDirection = Vector3(0, -1, 0).GetRotated2D(outgoingAngle);
  } else {
    outgoingDirection = outgoingMovement.GetNormalized();
  }

  Vector3 behindVectorUnscaled =
      -(incomingMovement * 0.1f + touchMovement * 0.2f + outgoingMovement * 0.7f);
  Vector3 behindVector =
      behindVectorUnscaled.GetNormalized(0) *
      std::pow(NormalizedClamp(behindVectorUnscaled.GetLength(), 0, sprintVelocity), 0.5f);

  // cornering with a more centered behindvector for 'richer' range
  float dot = Vector3(0, -1, 0).GetDotProduct(outgoingDirection);
  dot = 0.5f + clamp(dot * 0.5f + 0.5f, 0.0f, 1.0f) * 0.5f;
  behindVector *= dot;

  Vector3 animToActualBall = actualBallPos2D - animBallPos2D;

  bool deformArea = true;
  if (deformArea) {
    Vector3 straightAngleVectorUnscaled = incomingMovement;
    Vector3 straightAngleVector = straightAngleVectorUnscaled.GetNormalized(outgoingDirection);
    radian toStraightAngle = Vector3(0, -1, 0).GetAngle2D(straightAngleVector);

    // rotate animball to actualball vec into outgoing direction so we can do funky stuff with it
    animToActualBall.Rotate2D(toStraightAngle);

    // cheating to the side (lateral) (as seen from the outgoing direction vector) is harder at high
    // velos (effectively changes cheat circle into ellipse)
    float lateralRadiusFactor =
        0.6f - 0.3f * std::pow(NormalizedClamp(straightAngleVectorUnscaled.GetLength(),
                                               idleVelocity, sprintVelocity),
                               0.7f);
    animToActualBall.coords[0] /= lateralRadiusFactor;  // coords[0] is now the lateral component
    radius *= std::pow(1.0f / lateralRadiusFactor,
                       0.5f);  // make sure we stick with the same surface area (= pi * r ^ 2,
                               // so just take the sqrt of lateralradiusfactor, which is
                               // effectively a surface area multiplier)
    /*
    // brick wall: if balls are beyond animtouchpos in outgoingDirection territory, cut off at
    higher speeds and such if (animToActualBall.coords[1] < 0.0f) {
      //float brickWallDistanceFactor = 1.0f - NormalizedClamp(averageInOutVelocity, 0.0f,
    sprintVelocity);
      //float brickWallDistance = radiusFactor * brickWallDistanceFactor * 2.0f;
      //animToActualBall.coords[1] *= 1.0f + pow(averageInOutVelocity, 1.5f)
    * radiusFactor * 5.0f; animToActualBall.coords[1] *= 1.0f +
    pow(averageInOutVelocity, 1.5f) * radiusFactor * 0.4f;
    }
    */
    // rotate back and act like nothing happened
    animToActualBall.Rotate2D(-toStraightAngle);
  }

  // do some magic

  Vector3 adaptedActualBallPos2D = animBallPos2D + animToActualBall;

  float radiusCheatBehindBias = 0.6f;  // how much the radiuscheat heeds behindvec
  Vector3 behindCenter =
      animBallPos2D + behindVector *
                          (radius + (effectiveRadiusCheatDistance * radiusCheatBehindBias)) *
                          cheatFactor;

  float result = 1.0f;
  float allowedRadius = (radius + effectiveRadiusCheatDistance) * cheatFactor + cheatDistanceBonus;
  if (adaptedActualBallPos2D.GetDistance(behindCenter) > allowedRadius) {
    result = 0.0f;
    stat_GetBodyBallDistanceAdvantage_RadiusDeny++;
  }

  if (debug && player->GetDebug() && anim->GetName().find("180_decel.anim") != std::string::npos) {
    // SetRedDebugPilon(spatialState.position +
    // adaptedAnimBallPos2D.GetRotated2D(spatialState.angle));
    //  printf("spatialstate.position, animball, behindcenter, behindvec, test\n");
    //  spatialState.position.Print();
    //  adaptedAnimBallPos2D.Print();
    //  behindCenter.Print();
    //  behindVector.Print();
    //(spatialState.position + (behindCenter - behindVector * radius * cheatFactor *
    // 0.5f).GetRotated2D(spatialState.angle)).Print();

    // SetRedDebugPilon(spatialState.position + (behindCenter - behindVector * (radius +
    // (effectiveRadiusCheatDistance * radiusCheatBehindBias)) *
    // cheatFactor).GetRotated2D(spatialState.angle)); SetYellowDebugPilon(spatialState.position +
    // (behindCenter + behindVector * (radius + (effectiveRadiusCheatDistance *
    // radiusCheatBehindBias)) * cheatFactor).GetRotated2D(spatialState.angle));
    SetRedDebugPilon(spatialState.position +
                     (behindCenter - (incomingMovement.GetNormalized(outgoingDirection) *
                                      ((radius + effectiveRadiusCheatDistance) * cheatFactor +
                                       cheatDistanceBonus)))
                         .GetRotated2D(spatialState.angle));
    SetYellowDebugPilon(spatialState.position +
                        (behindCenter + (incomingMovement.GetNormalized(outgoingDirection) *
                                         ((radius + effectiveRadiusCheatDistance) * cheatFactor +
                                          cheatDistanceBonus)))
                            .GetRotated2D(spatialState.angle));
    SetGreenDebugPilon(spatialState.position +
                       adaptedActualBallPos2D.GetRotated2D(spatialState.angle));
    // SetGreenDebugPilon(spatialState.position + behindVector.GetRotated2D(spatialState.angle));

    // SetRedDebugPilon(spatialState.position + ((bodyPos + FFO.GetNormalized(0) * 0.15f + test) -
    // actualBallPos2D).GetRotated2D(spatialState.angle)); SetGreenDebugPilon(spatialState.position
    // + (center + Vector3(0, -allowedRadius, 0)).GetRotated2D(spatialState.angle));
    // SetYellowDebugPilon(spatialState.position + (center + Vector3(0, allowedRadius,
    // 0)).GetRotated2D(spatialState.angle)); SetYellowDebugPilon(spatialState.position +
    // adaptedAnimBallPos2D.GetRotated2D(spatialState.angle) +
    // behindVector.GetRotated2D(spatialState.angle) * 4.0f);
  }

  // if (behindVector.GetDotProduct((actualBallPos2D - adaptedAnimBallPos2D).GetNormalized(0)) < 0)
  // result = 0.0f;

  return result;
}

signed int Humanoid::GetBestCheatableAnimID(
    const DataSet& sortedDataSet, bool useDesiredMovement, const Vector3& desiredDirection,
    float desiredVelocityFloat, bool useDesiredBodyDirection,
    const Vector3& desiredBodyDirectionRel, std::vector<Vector3>& positions_ret,
    int& animTouchFrame_ret, float& radiusOffset_ret, Vector3& touchPos_ret,
    Vector3& fullActionSmuggle_ret, Vector3& actionSmuggle_ret, radian& rotationSmuggle_ret,
    float hasteFactor, e_InterruptAnim localInterruptAnim, bool preferPassAndShot,
    bool quicker) const {
  // never allow touchanims when someone else is holding the ball in his/her hands
  if (match->GetBallRetainer() != 0 && match->GetBallRetainer() != player)
    return -1;

  Vector3 incomingMovement = spatialState.movement.GetRotated2D(-spatialState.angle);

  signed int bestAnimID = -1;
  Vector3 bestActionSmuggleVec2D;
  Vector3 bestTouchMovementAbs;

  DataSet::const_iterator iter = sortedDataSet.begin();

  Vector3 desiredMovement = desiredDirection * desiredVelocityFloat;

  float playerHeight = player->GetPlayerData()->GetHeight();

  e_FunctionType functionType = StringToFunctionType(anims->GetAnim(*iter)->GetAnimType());
  const bool rocketBlock=(functionType==e_FunctionType_Interfere||functionType==e_FunctionType_Trap)&&
      AI_IsFreshMobilePowerShot(match,team->GetID());
  // 2027.55: with shots of 90 to 125 km/h (they were 160 to 190) the keeper needs no handicap
  // for "rockets": the flight time and his real reach decide. Only the pace costs him a little.
  const bool rocketSave=false;
  // Any hard shot from the opponent (CPU shots too, not only the mobile power shot): a keeper
  // only reaches the corners of a 24+ m/s strike with good reactions. Before this the full
  // deflect reach (x1.8 radius, +0.4 m) applied to every CPU shot, so nearly all were saved.
  const bool hardShot=functionType==e_FunctionType_Deflect&&!rocketSave&&
      match->GetLastTouchTeamID()!=team->GetID()&&match->GetBall()->GetMovement().GetLength()>33.f;
  const float keeperReaction=clamp(player->GetStat("physical_reaction"),0.f,1.f);

  radian rotationSmuggle_ret_tmp = 0;
  radian predictedAngle = 0;
  Vector3 adaptedOutgoingMovement;

  Vector3 dud;

  // 2027.54: the thumb may ask for a second touch (or a pass) right after the first one.
  const bool directTouch = MobileDirectTouch() && match->GetLastTouchPlayer() == player;
  bool found = false;
  int entryFrame = 0;
  while (iter != sortedDataSet.end() && found == false) {
    Animation* anim = anims->GetAnim(*iter);
    bool isBase = (anim->GetVariable("baseanim").compare("true") == 0);

    const std::vector<Vector3>& origPositionCache = match->GetAnimPositionCache(anim);

    assert(desiredMovement.coords[2] == 0.0f);

    Vector3 physicsVector =
        CalculatePhysicsVector(anim, useDesiredMovement, desiredMovement, useDesiredBodyDirection,
                               desiredBodyDirectionRel, positions_ret, rotationSmuggle_ret_tmp);

    // anim space!
    predictedAngle = anim->GetOutgoingAngle() + rotationSmuggle_ret_tmp;
    predictedAngle = ModulateIntoRange(-pi, pi, predictedAngle);

    // iterate all possible touches of this anim
    int touchNum = 0;
    Vector3 animBallPos;
    int animTouchFrame;

    Quaternion animBodyRot;
    Vector3 animBodyPos;
    Vector3 bodyPos;
    Vector3 prevBodyPos;

    Vector3 outgoingMovement =
        CalculateOutgoingMovement(positions_ret).GetRotated2D(-spatialState.angle);
    adaptedOutgoingMovement =
        outgoingMovement;  // may be changed into touchMovement later on, when an anim is found

    int frameCount = anim->GetEffectiveFrameCount();

    std::shared_ptr<FootballAnimationExtension> footballExtension =
        std::static_pointer_cast<FootballAnimationExtension>(anim->GetExtension("football"));

    int totalTouches = footballExtension->GetTouchCount();
    std::vector<int> touchIDs(totalTouches);
    int count = 0;

    int defaultTouchFrame = atoi(anim->GetVariable("touchframe").c_str());
    assert(defaultTouchFrame >= 0 && defaultTouchFrame < frameCount);

    // first the middle one down to the first
    for (int i = totalTouches / 2; i > -1; i--) {
      touchIDs[count] = i;
      count++;
    }
    // then the 1-after-middle one and upwards
    for (int i = totalTouches / 2 + 1; i < totalTouches; i++) {
      touchIDs[count] = i;
      count++;
    }

    while (touchNum < totalTouches && found == false) {
      bool exists = footballExtension->GetTouch(touchIDs[touchNum], animBallPos, animTouchFrame);
      assert(exists);

      // if (player->GetDebug()) printf("anim: %s, animTouchFrame: %i, touchIDs[touchNum]: %i,
      // touchNum: %i, totalTouches: %i, defaultTouchFrame: %i\n", anim->GetName().c_str(),
      // animTouchFrame, touchIDs[touchNum], touchNum, totalTouches, defaultTouchFrame);

      const int entry = MobileKickEntry(anim, functionType, animTouchFrame);
      const Vector3 skipped =
          entry > 0 ? positions_ret.at(entry).Get2D().GetRotated2D(-spatialState.angle) : Vector3(0);
      const int touchTime_ms = (animTouchFrame - entry) * 10;

      // out of bounds?
      if (match->GetBallRetainer() != player && !missDiveReach) {
        Vector3 absBallPos = match->GetBall()->Predict(touchTime_ms);
        if (fabs(absBallPos.coords[0]) > pitchHalfW + lineHalfW + 0.11f ||
            fabs(absBallPos.coords[1]) > pitchHalfH + lineHalfW + 0.11f) {
          touchNum++;
          continue;
        }
      }

      // if (player->GetDebug()) printf("touchNum: %i, touchID: %i, animTouchFrame: %i,
      // defaultTouchFrame: %i, touchFrameAwkwardness: %f\n", touchNum, touchIDs[touchNum],
      // animTouchFrame, defaultTouchFrame, touchFrameAwkwardness);

      Vector3 touchMovement =
          CalculateMovementAtFrame(positions_ret, animTouchFrame).GetRotated2D(-spatialState.angle);
      Vector3 animTouchMovement = CalculateMovementAtFrame(
          origPositionCache,
          animTouchFrame);  // already anim space so no: .GetRotated2D(-spatialState.angle);

      Vector3 ballPos, ballMovement;
      ballPos = currentMentalImage->GetBallPrediction(touchTime_ms);
      ballMovement = (currentMentalImage->GetBallPrediction(touchTime_ms + 10) -
                      currentMentalImage->GetBallPrediction(touchTime_ms)) *
                     100.0f;
      ballPos = (ballPos - spatialState.position).GetRotated2D(-spatialState.angle);
      ballMovement = ballMovement.GetRotated2D(-spatialState.angle);

      bodyPos = positions_ret.at(animTouchFrame).GetRotated2D(-spatialState.angle) - skipped;
      bodyPos.coords[2] = 0;

      anim->GetKeyFrame("player", animTouchFrame, animBodyRot, animBodyPos);

      radian x, y, z;
      animBodyRot.GetAngles(x, y, z);

      float animBallHeight = animBallPos.coords[2];
      if (allowPreTouchRotationSmuggle) {
        animBallPos = (animBallPos - animBodyPos)
                          .GetRotated2D(rotationSmuggle_ret_tmp *
                                        ((float)animTouchFrame / (float)frameCount)) +
                      positions_ret.at(animTouchFrame).GetRotated2D(-spatialState.angle);
      } else {
        animBallPos = (animBallPos - animBodyPos) +
                      positions_ret.at(animTouchFrame).GetRotated2D(-spatialState.angle);
      }
      animBallPos -= skipped;
      animBallPos.coords[2] = animBallHeight * (playerHeight / defaultPlayerHeight);

      // now pick the ballPos from the previous 9ms that is closest to animBallPos. this is to
      // emulate a continuous 'close enough?'-check instead of a 'single moment' check.
      if (useContinuousBallCheck) {
        Line ballLine(ballPos - ballMovement * 0.006f, ballPos + ballMovement * 0.003f);
        float u = clamp(ballLine.GetClosestToPoint(animBallPos), 0.0f, 1.0f);
        ballPos = ballLine.GetVertex(0) + (ballLine.GetVertex(1) - ballLine.GetVertex(0)) * u;
      }

      // if (CastPlayer()->GetDebug()) printf("ball height / anim ball height: %f / %f\n",
      // ballPos.coords[2], animBallPos.coords[2]);
      Vector3 actionSmuggleVec3D = ballPos - animBallPos;
      Vector3 actionSmuggleVec2D = actionSmuggleVec3D.Get2D();

      // ball height

      float ballDistanceZ = fabs(actionSmuggleVec3D.coords[2]);
      // if (CastPlayer()->GetDebug()) printf("%f\n", actionSmuggleVec3D.coords[2]);
      // if (CastPlayer()->GetDebug() && anim->GetName().find("jump_180") != std::string::npos)
      // printf("ballDistanceZ: %f\n", actionSmuggleVec3D.coords[2]);

      if (!(functionType == e_FunctionType_Deflect && (hardShot || rocketSave))) {
        ballDistanceZ *= 1.0f - clamp((animBallPos.coords[2] - 0.11) * 0.3f, 0.0f, 0.2f);
        ballDistanceZ *= 1.0f - clamp((ballPos.coords[2] - 0.11) * 0.4f, 0.0f, 0.3f);
      }
      // enforce maximum height though
      if (ballPos.coords[2] > 1.8f && ballPos.coords[2] > animBallPos.coords[2] + 0.12f)
        ballDistanceZ *= 2.0f;
      if (ballPos.coords[2] > 2.6f && ballPos.coords[2] > animBallPos.coords[2] + 0.08f)
        ballDistanceZ *= 20.0f;
      if (functionType == e_FunctionType_Deflect)
        ballDistanceZ *= (hardShot || rocketSave) ? 1.05f : 0.94f;
      if (match->GetBallRetainer() == player)
        ballDistanceZ = 0.0f;

      if (ballPos.coords[2] < 0.5f && isBase &&
          !(functionType == e_FunctionType_Deflect && (hardShot || rocketSave)))
        ballDistanceZ = std::max(ballDistanceZ - 0.15f, 0.0f);

      if (ballDistanceZ < (missDiveReach ? 1.6f : 0.22f)) {
        // default touch can be 'cheated' towards best, has biggest 'radius'
        float touchFrameAwkwardness =
            NormalizedClamp(abs(defaultTouchFrame - animTouchFrame), 0.0f, 4.0f);
        touchFrameAwkwardness = std::pow(touchFrameAwkwardness, 2.0f) * 0.5f;

        /* todo: check if this is a possibility in some form
              // add this to desired cheatvec to get more of a flowing feeling to it
              Vector3 flowVector = spatialState.movement -
           match->GetBall()->GetMovement().Get2D();// -
           anims->GetAnim(*iter)->GetOutgoingMovement().GetRotated2D(spatialState.angle) * 2.0;
              flowVector.Rotate2D(-spatialState.angle);
              actionSmuggleVec2D += (flowVector).GetNormalized(0) * 0.3f;
        */

        float touchFrameFactor =
            animTouchFrame /
            24.0f;  // makes it 0.5 around the 'average touchframe' (educated guess average)
        touchFrameFactor =
            std::pow(touchFrameFactor,
                     0.7f);  // advantage for anims that touch the ball earlier.
                             // rationale: more cheating, sure, but for a shorter period
        // even steeper falloff after 1.0
        if (touchFrameFactor > 1.0f)
          touchFrameFactor = 1.0f + ((touchFrameFactor - 1.0f) * 0.5f);

        float decayPow = 1.0f;
        float radiusCheatOffset = 0.0f;
        float radiusFactor = 0.3f * (1.0f - touchFrameAwkwardness);

        if (functionType == e_FunctionType_Deflect && missDiveReach) {
          radiusFactor *= 3.0f;  // 2027.26: a dive toward an unreachable shot
          radiusCheatOffset += 2.2f;
        } else if (functionType == e_FunctionType_Deflect) {
          // Realistic keeper reach: fast corner shots & rockets genuinely beat the keeper.
          const float touchSeconds = std::clamp(animTouchFrame * .01f, 0.f, .55f);
          const float shotPenalty =
              rocketSave ? 0.35f
                         : 1.f - .35f * NormalizedClamp(match->GetBall()->GetMovement().GetLength(),
                                                        22.f, 35.f);
          radiusFactor *= (0.85f + .22f * keeperReaction) * shotPenalty;
          const float rawCheat = (.03f + touchSeconds * (.28f + .26f * keeperReaction)) * shotPenalty;
          radiusCheatOffset += rocketSave ? std::min(rawCheat, 0.06f)
                                          : (hardShot ? std::min(rawCheat, 0.14f) : rawCheat);
        }

        if (functionType == e_FunctionType_Sliding) {
          radiusFactor *= 0.2f;
          radiusCheatOffset = 0.0f;
        }  // prefer sliding without ball touch
        if (functionType == e_FunctionType_Interfere) {
          radiusFactor *= 1.4f;
          radiusCheatOffset += 0.2f;
        }
        if(rocketBlock){radiusFactor*=.55f;radiusCheatOffset=0.f;}

        if (functionType == e_FunctionType_ShortPass) {
          radiusFactor *= 1.3f;
          radiusCheatOffset += 0.15f;
        }
        if (functionType == e_FunctionType_LongPass) {
          radiusFactor *= 1.3f;
          radiusCheatOffset += 0.15f;
        }
        if (functionType == e_FunctionType_HighPass) {
          radiusFactor *= 1.3f;
          radiusCheatOffset += 0.15f;
        }
        if (functionType == e_FunctionType_Shot) {
          radiusFactor *= 1.3f;
          radiusCheatOffset += 0.15f;
        }

        if ((functionType == e_FunctionType_Trap || functionType == e_FunctionType_BallControl) &&
            preferPassAndShot == true) {
          radiusFactor *= 0.3f;
        }

        radiusCheatOffset *= (1.0f - touchFrameAwkwardness);

        float touchVelo = touchMovement.GetLength();

        Vector3 FFO = GetFrontOfFootOffsetRel(touchVelo, z, ballPos.coords[2]);
        if (FloatToEnumVelocity(touchVelo) == e_Velocity_Idle) {
          // FFO.Rotate2D(z); // always towards y = -1, right? (hmmm not really)
        } else {
          FFO.Rotate2D(FixAngle(touchMovement.GetNormalized(Vector3(0, -1, 0)).GetAngle2D()));
        }
        // if (player->GetDebug() && animType == "ballcontrol") {
        //   SetGreenDebugPilon(spatialState.position);
        //   SetYellowDebugPilon(spatialState.position + FFO.GetRotated2D(spatialState.angle)
        //   * 10.0f);
        // }

        // just touched ball
        float lastTouchBias = curve(
            player->GetLastTouchBias(directTouch ? ufg::MobileSecondTouchDecay : 600,
                                     match->GetActualTime_ms() + touchTime_ms),
            1.0f);
        if (lastTouchBias > 0.0f) {
          float factor = 1.0f - lastTouchBias * 0.97f *
                                    (1.0f - player->GetStat("technical_ballcontrol") * 0.1f);
          radiusFactor *= factor;
          radiusCheatOffset *= factor;
        }

        // 2027.54: he adjusts his last step to have the ball on his own foot; with time on the
        // ball (a long pass, a shot) more than for a quick short one.
        if (functionType == e_FunctionType_ShortPass || functionType == e_FunctionType_LongPass ||
            functionType == e_FunctionType_HighPass || functionType == e_FunctionType_Shot) {
          const std::string& part = anim->GetVariable("touch_bodypart");
          const char* own = player->GetPlayerData()->IsLeftFooted() ? "left_foot" : "right_foot";
          if (part == own)
            radiusCheatOffset += (functionType == e_FunctionType_ShortPass ? .38f : .42f) *
                                 (1.0f - .5f * std::max(lastTouchBias, 0.0f));
        }

        bool debug = false;

        float touchFramedRadiusFactor = radiusFactor * touchFrameFactor;
        float bodyBallDistanceAdvantage = GetBodyBallDistanceAdvantage(
            anim, functionType, animTouchMovement, touchMovement, incomingMovement,
            adaptedOutgoingMovement, predictedAngle, bodyPos, FFO, animBallPos.Get2D(),
            ballPos.Get2D(), ballMovement.Get2D(), touchFramedRadiusFactor, radiusCheatOffset, 1.0f,
            debug);

        if (bodyBallDistanceAdvantage >= 1.0f || match->GetBallRetainer() == player) {
          // SetGreenDebugPilon(spatialState.position +
          // animBallPos.GetRotated2D(spatialState.angle));

          found = true;

          bestAnimID = (signed int)*iter;
          bestActionSmuggleVec2D = actionSmuggleVec2D;
          bestTouchMovementAbs = touchMovement.GetRotated2D(spatialState.angle);
          animTouchFrame_ret = animTouchFrame;
          entryFrame = entry;
          radiusOffset_ret = 1000.0f;  // radiusOffset; todo? is this still in use?
        }
      }
      touchNum++;
    }
    iter++;
  }

  // 2027.54: several clips often do the same job and only differ in the length of the wind-up
  // (contact after 100 to 330 ms); the first of the list won. Under the thumb the one that meets
  // the ball first wins: the same foot for a kick, the same way out for a touch.
  if (found && !quicker && animTouchFrame_ret > ufg::MobileQuickContactFrames &&
      MobileDirectTouch() &&
      (functionType == e_FunctionType_ShortPass || functionType == e_FunctionType_HighPass ||
       functionType == e_FunctionType_Shot || functionType == e_FunctionType_BallControl)) {
    const bool kick = functionType != e_FunctionType_BallControl;
    const Animation* chosen = anims->GetAnim(bestAnimID);
    const std::string key = kick ? "touch_bodypart" : "quadrant_id";
    const std::string same = chosen->GetVariable(key.c_str());
    DataSet quick;
    for (DataSet::const_iterator other = sortedDataSet.begin(); other != sortedDataSet.end();
         ++other) {
      const Animation* anim = anims->GetAnim(*other);
      const int touch = atoi(anim->GetVariable("touchframe").c_str());
      if (touch + 3 <= animTouchFrame_ret && touch >= ufg::MobileShortestContactFrames &&
          anim->GetVariable(key.c_str()) == same)
        quick.push_back(*other);
    }
    std::stable_sort(quick.begin(), quick.end(), [this](int a, int b) {
      return atoi(anims->GetAnim(a)->GetVariable("touchframe").c_str()) <
             atoi(anims->GetAnim(b)->GetVariable("touchframe").c_str());
    });
    if (!quick.empty()) {
      std::vector<Vector3> positions;
      int touchFrame = -1;
      float radius = 0.f;
      Vector3 touchPos, fullSmuggle, smuggle;
      radian rotation = 0;
      const int id = GetBestCheatableAnimID(
          quick, useDesiredMovement, desiredDirection, desiredVelocityFloat,
          useDesiredBodyDirection, desiredBodyDirectionRel, positions, touchFrame, radius, touchPos,
          fullSmuggle, smuggle, rotation, hasteFactor, localInterruptAnim, preferPassAndShot, true);
      if (id != -1) {
        positions_ret = positions;
        animTouchFrame_ret = touchFrame;
        radiusOffset_ret = radius;
        touchPos_ret = touchPos;
        fullActionSmuggle_ret = fullSmuggle;
        actionSmuggle_ret = smuggle;
        rotationSmuggle_ret = rotation;
        return id;
      }
    }
  }

  if (found) {
    touchPos_ret = currentMentalImage->GetBallPrediction((animTouchFrame_ret - entryFrame) * 10);

    fullActionSmuggle_ret = bestActionSmuggleVec2D.GetRotated2D(spatialState.angle);
    actionSmuggle_ret = fullActionSmuggle_ret;

    if (forceFullActionSmuggleDiscard) {
      actionSmuggle_ret = 0;

    } else if (enableActionSmuggleDiscard && functionType != e_FunctionType_Deflect) {
      // 2027.30: not for keeper saves. At least 20 cm of the move towards the ball was always
      // discarded (plus a third of the rest), so the glove stopped short of the ball and the
      // ball turned back in mid-air; the reach itself is already limited by what the keeper can
      // push off to in time (radiusCheatOffset above), so a save shows the whole of it.
      // cheat discard distance (don't show some amount of cheat, like, a cheat-cheat :D
      // CHEATCEPTION)
      float smuggleDistance = actionSmuggle_ret.GetLength();
      float adaptedCheatDiscardDistanceMultiplier = cheatDiscardDistanceMultiplier;
      if (functionType != e_FunctionType_BallControl)
        adaptedCheatDiscardDistanceMultiplier *= 0.8f;
      if (touchPos_ret.coords[2] > 0.5f)
        adaptedCheatDiscardDistanceMultiplier *= 0.7f;
      if (touchPos_ret.coords[2] > 1.0f)
        adaptedCheatDiscardDistanceMultiplier *= 0.7f;
      float cheatDiscardDistanceBonus = 0.0f;
      if (functionType == e_FunctionType_Interfere)
        cheatDiscardDistanceBonus += 0.1f;  // don't break flow

      // smuggle, in this context, is how much we will move to the ball after the physics have been
      // accounted for. this is so it seems like we actually touch the ball. we can discard this
      // smuggle somewhat though to make the physics look better. it always is a trade-off between
      // visually touching the ball and visually moving 'correctly', physics-wise.

      // method 1: always discard a part of the smuggle distance
      smuggleDistance =
          clamp(smuggleDistance - (cheatDiscardDistance + cheatDiscardDistanceBonus), 0.0f, 100.0);
      smuggleDistance *= 1.0f - adaptedCheatDiscardDistanceMultiplier;

      smuggleDistance =
          std::min(smuggleDistance, actionSmuggle_ret.GetLength() - maxSmuggleDiscardDistance);

      /* deprecated
            // method 2: force maximum smuggle - discard the rest
            float smuggleDistanceMPS = smuggleDistance / (animTouchFrame_ret / 100.0f);
            float maximumSmuggleMPSFactor = 1.0;
            if (functionType == e_FunctionType_Sliding) maximumSmuggleMPSFactor *= 4.0f;
            if (functionType == e_FunctionType_Deflect) maximumSmuggleMPSFactor *= 3.0f;
            //smuggleDistanceMPS = clamp(smuggleDistanceMPS, 0.0f, maximumSmuggleMPS * (1.0f /
         adaptedCheatDiscardDistanceMultiplier) * maximumSmuggleMPSFactor); smuggleDistanceMPS =
         clamp(smuggleDistanceMPS, 0.0f, maximumSmuggleMPS * maximumSmuggleMPSFactor);
            smuggleDistance = smuggleDistanceMPS * (animTouchFrame_ret / 100.0f);
      */

      if (match->GetBallRetainer() == player)
        smuggleDistance = 0.0f;
      actionSmuggle_ret = actionSmuggle_ret.GetNormalized(0) * smuggleDistance;

      // lose forward-facing part of smuggle

      if (discardForwardSmuggle || discardSidewaysSmuggle) {
        radian toStraightAngle = spatialState.angle + predictedAngle;
        actionSmuggle_ret.Rotate2D(-toStraightAngle);

        if (discardForwardSmuggle) {
          // if (player->GetDebug()) SetGreenDebugPilon(spatialState.position + actionSmuggle_ret
          // * 1.0f);
          float shortenForwardDistance = 0.02f;
          float allowForwardDistance =
              0.25f *
              (1.0f - std::pow(NormalizedClamp(adaptedOutgoingMovement.GetLength(), idleVelocity,
                                               sprintVelocity - 2.0f),
                               0.6f)) *
              (animTouchFrame_ret * 0.1f);
          if (functionType != e_FunctionType_BallControl && functionType != e_FunctionType_Trap)
            allowForwardDistance +=
                0.1f;  // allow pass/shot/intefere anims and such to smuggle forwards more, since
                       // their follow-up-movement doesn't matter that much
          if (actionSmuggle_ret.coords[1] < 0.0f)
            actionSmuggle_ret.coords[1] = clamp(
                actionSmuggle_ret.coords[1] + shortenForwardDistance, -allowForwardDistance, 0.0f);
        }
        if (discardSidewaysSmuggle) {
          actionSmuggle_ret.coords[0] *= 0.7f;
        }

        actionSmuggle_ret.Rotate2D(toStraightAngle);

        // if (player->GetDebug()) SetBlueDebugPilon(spatialState.position + actionSmuggle_ret
        // * 1.0f);
      }

      // less chaos in micro battles
      actionSmuggle_ret *=
          0.7f + 0.3f * NormalizedClamp(CastPlayer()->GetClosestOpponentDistance(), 0.6f, 1.2f);
    }

    if(rocketBlock)actionSmuggle_ret=ufg::LimitPowerShotSmuggle(actionSmuggle_ret,match->GetBall()->GetMovement());
    assert(actionSmuggle_ret.coords[2] == 0.0f);
  }

  rotationSmuggle_ret = rotationSmuggle_ret_tmp;

  return bestAnimID;
}

Vector3 Humanoid::CalculateMovementSmuggle(const Vector3& desiredDirection,
                                           float desiredVelocityFloat) {
  if (!enableMovementSmuggle)
    return Vector3(0);

  if (team->GetDesignatedTeamPossessionPlayer() != player ||
      match->GetDesignatedPossessionPlayer() != player || currentAnim->touchFrame != -1 ||
      (currentAnim->functionType == e_FunctionType_Trip &&
       currentAnim->anim->GetVariable("triptype").compare("1") != 0) ||
      currentAnim->anim->GetVariable("incoming_special_state").compare("") != 0 ||
      currentAnim->anim->GetVariable("outgoing_special_state").compare("") != 0 ||
      !match->IsInPlay() || match->IsInSetPiece() || match->GetBallRetainer() != 0)
    return Vector3(0);

  Vector3 toDesired;

  // various stuff needed by all

  unsigned int timeToBall_ms = CastPlayer()->GetTimeNeededToGetToBall_ms();
  if (CastPlayer()->GetDesiredTimeToBall_ms() > (signed int)timeToBall_ms) {
    timeToBall_ms = CastPlayer()->GetDesiredTimeToBall_ms();
  }
  unsigned int animTime_ms = currentAnim->anim->GetFrameCount() * 10;
  unsigned int futureTime_ms = std::max(animTime_ms + defaultTouchOffset_ms, timeToBall_ms);

  Vector3 predictedOutgoingMovement = CalculateOutgoingMovement(currentAnim->positions);
  Vector3 predictedPos;
  radian predictedAngle;
  CalculatePredictedSituation(predictedPos, predictedAngle);
  Vector3 ballPos = currentMentalImage->GetBallPrediction(futureTime_ms);
  float ballHeight = ballPos.coords[2];
  Vector3 ffo = GetFrontOfFootOffsetRel(predictedOutgoingMovement.GetLength(),
                                        currentAnim->anim->GetOutgoingBodyAngle(), ballHeight)
                    .GetRotated2D(predictedAngle);
  Vector3 desiredBallPos = predictedPos + ffo;

  if (!CastPlayer()->HasPossession()) {
    // macro effect: consider a line going in the ball movement direction. consider the spot we want
    // the ball at (in front of us) after this movement anim. now calculate the shortest line
    // between that line and that point. now move over that line from the point towards the line
    // somewhat

    Line ballMovementLine;
    ballMovementLine.SetVertex(0, currentMentalImage->GetBallPrediction(0).Get2D());
    ballMovementLine.SetVertex(1, currentMentalImage->GetBallPrediction(futureTime_ms).Get2D());
    if (ballMovementLine.GetLength() < 0.5f)
      return Vector3(0);  // ball is slow or very close

    float u = ballMovementLine.GetClosestToPoint(desiredBallPos);
    Vector3 closestBallPos = ballMovementLine.GetVertex(0) +
                             (ballMovementLine.GetVertex(1) - ballMovementLine.GetVertex(0)) * u;

    toDesired = closestBallPos - desiredBallPos;

  } else {  // if HasPossession

    toDesired = ballPos.Get2D() - desiredBallPos;
  }

  unsigned int maxEffectTimeTreshold_ms =
      250 + defaultTouchOffset_ms;  // if the ball is this much longer 'farther away' than feasible,
                                    // rather postpone effect until next anim (else we may overrun)
  if (FloatToEnumVelocity(currentAnim->anim->GetOutgoingVelocity()) == e_Velocity_Idle)
    maxEffectTimeTreshold_ms = 2000;  // no danger of overrunning
  float maxEffectVelocity = dribbleWalkSwitch;
  float maxSmuggleMPS = 1.6f;

  if (futureTime_ms - (animTime_ms + defaultTouchOffset_ms) > maxEffectTimeTreshold_ms)
    return Vector3(0);

  Vector3 toDesiredMovement = toDesired / (animTime_ms * 0.001f);
  Vector3 resultingMovement = predictedOutgoingMovement + toDesiredMovement;
  float predictedVelocity = predictedOutgoingMovement.GetLength();
  float resultingVelocity = resultingMovement.GetLength();
  if (resultingVelocity > predictedVelocity && resultingVelocity > maxEffectVelocity)
    return Vector3(0);

  toDesired.NormalizeMax(maxSmuggleMPS * (currentAnim->anim->GetEffectiveFrameCount() * 0.01f));

  // SetGreenDebugPilon(predictedPos);

  float removeDistance =
      0.06f;  // remove part of the smuggle (allow staying this far away from ideal spot)
  toDesired = toDesired.GetNormalized(0) * std::max(0.0f, toDesired.GetLength() - removeDistance);

  if (movementSmuggleDebugPilons && CastPlayer()->GetDebug()) {
    if (CastPlayer()->GetDebug()) {
      SetYellowDebugPilon(desiredBallPos);
      SetRedDebugPilon(ballPos.Get2D());
    }
  }
  return toDesired;
}

Vector3 Humanoid::GetBestPossibleTouch(const Vector3& desiredTouch, e_FunctionType functionType) {
  float maxPowerShortPass = 30.0f;
  float maxPowerHighPass = 42.0f;
  float maxPowerBase = maxPowerShortPass;
  if (functionType == e_FunctionType_HighPass)
    maxPowerBase = maxPowerHighPass;

  Vector3 resultTouch = desiredTouch;

  if (Verbose())
    printf("powers: %f\n", desiredTouch.GetLength());

  // fetch vars

  float maxPowerFactor = atof(currentAnim->anim->GetVariable("touch_maxpowerfactor").c_str());
  if (maxPowerFactor == 0.0f)
    maxPowerFactor = 1.0f;
  maxPowerFactor = maxPowerFactor * 0.7f + 0.3f;

  // clamp to maximum possible power (from anim vars)

  float maxPower = maxPowerBase * maxPowerFactor *
                   (1.0f - clamp(decayingPositionOffset.GetLength() * 2.5f, 0.0f, 0.25f));
  maxPower +=
      match->GetBall()->GetMovement().GetLength() * 0.5f;  // can use some of current ballmomentum
  if (resultTouch.GetLength() > maxPower) {
    float missingPower = resultTouch.GetLength() - maxPower;
    resultTouch = resultTouch.GetNormalized(0) * maxPower;
    resultTouch.coords[2] += clamp(missingPower, 0.0f, 10.0f) * 0.25f;
  }

  // difficulty

  float difficultyFactor = atof(currentAnim->anim->GetVariable("touch_difficultyfactor").c_str());

  // apply stats
  if (functionType == e_FunctionType_ShortPass || functionType == e_FunctionType_LongPass)
    difficultyFactor *= (1.0f - CastPlayer()->GetStat("technical_shortpass") * 0.5f);
  if (functionType == e_FunctionType_HighPass)
    difficultyFactor *= (1.0f - CastPlayer()->GetStat("technical_highpass") * 0.5f);
  if (Verbose())
    printf("short pass stat: %f\n", CastPlayer()->GetStat("technical_shortpass"));

  float distanceFactor = 0.0f;
  float heightFactor = 0.0f;
  float ballMovementFactor = 0.0f;
  GetDifficultyFactors(match, CastPlayer(), decayingPositionOffset, distanceFactor, heightFactor,
                       ballMovementFactor);

  // difficult balls may go into a more random orientation, or, if the anim has a default outgoing
  // direction, it may converge towards that (since it is the easiest direction for that anim)
  radian randomRotation = 0.0f;
  randomRotation = distanceFactor * 0.15f + heightFactor * 0.15f + ballMovementFactor * 0.3f +
                   difficultyFactor * 0.5f;
  if (Verbose())
    printf("randomrotation base: %f\n", randomRotation);
  Vector3 animBallDirection = GetVectorFromString(currentAnim->anim->GetVariable("balldirection"))
                                  .GetRotated2D(startAngle + currentAnim->rotationSmuggleOffset);
  if (animBallDirection.GetLength() > 0.01f) {
    float bias = clamp(randomRotation * 1.5f, 0.0f, 1.0f);
    // 2027.54: a clip of his own foot may serve a wider angle than it was made for; the error of
    // a hurried kick must not grow with it.
    const radian off = resultTouch.Get2D()
                           .GetNormalized(animBallDirection)
                           .GetAngle2D(animBallDirection.Get2D().GetNormalized(Vector3(0, -1, 0)));
    const float allowed = AllowedBallDirectionDeviation(currentAnim->anim);
    if (std::fabs(off) > allowed)
      animBallDirection.Rotate2D(off > 0 ? off - allowed : off + allowed);
    Vector3 nativeTouch =
        animBallDirection.GetNormalized(resultTouch).Get2D() * resultTouch.GetLength() +
        resultTouch * Vector3(0, 0, 1);
    resultTouch = resultTouch * (1.0f - bias) + nativeTouch * bias;
  } else {
    radian rotation = random(-0.5f * pi, 0.5f * pi) * std::min(randomRotation, 0.5f);
    if (Verbose())
      printf("randomrotation: %f\n", rotation);
    resultTouch.Rotate2D(rotation);
  }

  // ball far away == less power
  resultTouch *= 1.0f - distanceFactor * 0.3f;
  resultTouch.coords[2] +=
      distanceFactor *
      1.5f;  // try to correct (add power) by playing higher ball (== less ground friction)

  resultTouch.coords[2] +=
      match->GetBall()->GetMovement().coords[2] * heightFactor * 0.5f + heightFactor * 1.0f;

  resultTouch = resultTouch * (1.0f - ballMovementFactor) +
                match->GetBall()->GetMovement() * ballMovementFactor;

  resultTouch.coords[2] += difficultyFactor * 5.0f * random(0.2f, 1.0f);

  // printf("difficulty: %f\n", difficultyFactor);
  if (Verbose())
    printf("resultpowers: %f\n", resultTouch.GetLength());

  return resultTouch;
}
