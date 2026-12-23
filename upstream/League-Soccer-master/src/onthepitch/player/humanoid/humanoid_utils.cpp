// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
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


#include <cstdio>
#include <cstdlib>
#include "../../shotsolver.hpp"
#include "humanoid_utils.hpp"

#include <cmath>

#include "../../../main.hpp"
#include "../../AIsupport/AIfunctions.hpp"
#include "../../gameplaytuning.hpp"
#include "../../match.hpp"
#include "../../mobiledribble.hpp"
#include "../../shotaim.hpp"
#include "../playerbase.hpp"
#include "animcollection.hpp"
#include "humanoid.hpp"
#include "utils/animationextensions/footballanimationextension.hpp"

e_TouchType GetTouchTypeForBodyPart(const std::string& bodypartname) {
  if (bodypartname.find("foot") != std::string::npos ||
      bodypartname.find("lowerleg") != std::string::npos)
    return e_TouchType_Intentional_Kicked;
  else
    return e_TouchType_Intentional_Nonkicked;
}

unsigned int CalculateTimeNeededToChangeMovement_ms(const Vector3& currentMovement,
                                                    const Vector3& desiredMovement) {
  // this function is quick 'n dirty, just how i like it
  // just don't expect exact results

  int time_ms = NormalizedClamp((desiredMovement - currentMovement).GetLength(), idleVelocity,
                                sprintVelocity * 2.0f) *
                1000;

  float currentVeloFactor =
      1.0f - NormalizedClamp(currentMovement.GetLength(), idleVelocity, sprintVelocity);
  time_ms *= 1.0f + currentVeloFactor;

  return time_ms;
}

float CalculateBiasForFastCornering(const Vector3& currentMovement, const Vector3& desiredMovement,
                                    float veloPow, float bias) {
  radian angle = desiredMovement.GetNormalized(currentMovement).GetAngle2D(currentMovement);
  // wolfram alpha: sin(x - 0.5 * pi) * 0.5 + 0.5 | from x = 0.0 to pi
  float currentMovementBias =
      sin(fabs(angle) - 0.5f * pi) * 0.5f +
      0.5f;  // this one is better for anim selection, else 135 anim is never used (since 135 @ idle
             // is worse than 90 @ dribble then - with this one, 90 @ idle will be preferred (which
             // will allow 135 @ idle as well))
  // float currentMovementBias = sin(2.0f * fabs(angle) - 0.5f * pi) * 0.5f + 0.5f; // this one
  // seems more correct puristically though.. hmm. maybe make a 135 anim that ends in dribble? or
  // would that effectively disable the 180 @ idle?

  // effect is less pronounced at low velocities
  float velocityBias =
      pow(clamp(currentMovement.GetLength() / (sprintVelocity - 0.5f), 0.0f, 1.0f), veloPow);

  float totalBrakeBias = velocityBias * currentMovementBias * bias;

  return totalBrakeBias;
}

Vector3 CalculateMovementAtFrame(const std::vector<Vector3>& positions, unsigned int frameNum,
                                 unsigned int smoothFrames) {
  /*
    // simple version for debugging purposes
    unsigned int adaptedFrameNum = std::min(std::max(frameNum, (unsigned int)1), (unsigned
    int)positions.size() - 1); return (positions.at(adaptedFrameNum) - positions.at(adaptedFrameNum
    - 1)).Get2D() * 100.0f;
  */

  assert(frameNum < positions.size());

  // special case: want the exit movement to be unsmoothed, for we don't want the wrong quantized
  // velocity and such
  if (frameNum == positions.size() - 1) {
    return (positions.at(positions.size() - 1) - positions.at(positions.size() - 2)).Get2D() *
           100.0f;
  }
  // special case: if we want the movement at frame 0, we can't get -1 to 0, we need to get 0 to 1
  // instead
  if (frameNum == 0) {
    return (positions.at(1) - positions.at(0)).Get2D() * 100.0f;
  }

  Vector3 totalMovement;
  unsigned int count = 0;
  for (int frame = (signed int)(frameNum - smoothFrames);
       frame <= (signed int)(frameNum + smoothFrames); frame++) {
    if (frame > 0 &&
        frame < (signed int)positions.size()) {  // was: frame > 1 (i think that was a bug)
      totalMovement += (positions.at(frame) - positions.at(frame - 1)).Get2D() * 100.0f;
      count++;
    }
  }
  if (count > 0) {
    totalMovement /= (float)count;
  }

  return totalMovement;
}

// offset where ball should usually be touched
Vector3 GetFrontOfFootOffsetRel(float velocity, radian bodyAngleRel, float height) {
  float fullDistanceFactor = 1.0f;
  float distance = 0.34f + velocity * defaultTouchOffset_ms * 0.001f *
                               fullDistanceFactor;  // must be > 0 (for upcoming dotproduct)

  Vector3 ffo = Vector3(0, -distance * 0.8f, 0);

  radian bodyAngle = bodyAngleRel;
  if (velocity < idleDribbleSwitch)
    bodyAngle = 0;
  Vector3 angled = Vector3(0, -distance * 0.2f, 0).GetRotated2D(bodyAngle);

  return (ffo + angled) * (1.0f - clamp((height - 0.11f) / 4.0f, 0.0f, 0.5f));
}

bool NeedDefendingMovement(int mySide, const Vector3& position, const Vector3& target) {
  // only move if absolutely necessary
  float howDeepIsTarget = std::max((target.coords[0] - position.coords[0]) * -mySide, 0.0f);
  float howWideIsTarget = fabs(target.coords[1] - position.coords[1]);
  howDeepIsTarget -= 0.5f;  // some buffer to account for reaction time
  if (howWideIsTarget > howDeepIsTarget * 0.8f) {
    return true;
  } else {
    return false;
  }
}

float StretchSprintTo(const float& inputVelocity, float inputSpaceMaxVelocity,
                      float targetMaxVelocity) {
  if (inputVelocity < walkSprintSwitch)
    return inputVelocity;

  if (inputSpaceMaxVelocity <= walkSprintSwitch)
    return targetMaxVelocity;

  const float sprintFraction = clamp(
      (inputVelocity - walkSprintSwitch) / (inputSpaceMaxVelocity - walkSprintSwitch), 0.0f, 1.0f);
  return walkSprintSwitch + (targetMaxVelocity - walkSprintSwitch) * sprintFraction;
}

void GetDifficultyFactors(Match* match, Player* player, const Vector3& positionOffset,
                          float& distanceFactor, float& heightFactor, float& ballMovementFactor) {
  Ball* ball = match->GetBall();

  distanceFactor = 0.0f;      // how far ball bounces off feet
  heightFactor = 0.0f;        // how high ball bounces off feet
  ballMovementFactor = 0.0f;  // how much of the current ball movement is maintained
  // being pushed is tough
  float positionOffsetPenalty =
      NormalizedClamp(positionOffset.GetLength(), 0.0f, 0.1f) * 2.0f;  // was: 7.0f
  // fast balls are harder
  float ballBodyVeloPenalty =
      std::pow(
          NormalizedClamp((player->GetMovement() - ball->GetMovement()).GetLength(), 10.0f, 50.0f),
          1.5f) *
      5.0f;
  // balls farther away from body are harder
  float fartherAwayPenalty =
      std::pow(NormalizedClamp(((player->GetPosition() + player->GetDirectionVec() * 0.2f) -
                                ball->Predict(0).Get2D())
                                   .GetLength(),
                               0.7f, 1.3f),
               2.0f) *
      2.0f;

  if (Verbose())
    printf("distanceFactor: positionoffset: %f, ballbodyvelodiff: %f, fartheraway: %f, ",
           positionOffsetPenalty, ballBodyVeloPenalty, fartherAwayPenalty);
  distanceFactor += positionOffsetPenalty * 2.0f;
  distanceFactor += ballBodyVeloPenalty;
  distanceFactor += fartherAwayPenalty * 4.0f;

  heightFactor += positionOffsetPenalty * 0.5f;
  heightFactor += ballBodyVeloPenalty * 2.0f;
  heightFactor += fartherAwayPenalty;

  float incomingFacingAlignment = 1.0f;
  const Vector3 incomingBallMovement = ball->GetMovement().Get2D();
  if (incomingBallMovement.GetLength() > 0.1f) {
    incomingFacingAlignment =
        player->GetBodyDirectionVec().GetDotProduct(incomingBallMovement.GetNormalized(0) * -1.0f);
  }
  const float contextPenalty = GameplayTuning::GetFirstTouchContextPenalty(
      player->GetClosestOpponentDistance(), player->GetStat("mental_calmness"),
      player->GetStat("physical_balance"), incomingBallMovement.GetLength(),
      incomingFacingAlignment, player->GetPlayerData()->GetCondition());
  distanceFactor += contextPenalty;
  heightFactor += contextPenalty * 0.25f;
  ballMovementFactor += contextPenalty * 0.35f;

  // make intercepting passes harder
  if (match->GetLastTouchTeamID() != player->GetTeam()->GetID()) {
    Player* lastTouchPlayer =
        match->GetTeam(abs(player->GetTeam()->GetID() - 1))->GetLastTouchPlayer();
    if (lastTouchPlayer) {
      float lastTouchBiasPenalty =
          std::pow(
              lastTouchPlayer->GetLastTouchBias(1000 - player->GetStat("physical_reaction") * 500),
              0.6f) *
          5.0f;
      if (Verbose())
        printf("lastTouchBiasPenalty: %f, ", lastTouchBiasPenalty);
      distanceFactor += lastTouchBiasPenalty;
      heightFactor += lastTouchBiasPenalty;
      ballMovementFactor += lastTouchBiasPenalty * 0.1f;
    }
  }
  ballMovementFactor = clamp(ballMovementFactor, 0.0f, 0.9f);

  // 2026.21.3: ball control separates players more: elite first touches are
  // clean (0.9 -> x0.36 penalty, was x0.55), average ones barely change.
  float skillPenaltyMultiplier =
      (1.0f - std::pow(player->GetStat("technical_ballcontrol"), 1.5f) * 0.75f) *
      random(0.5f, 1.0f);
  distanceFactor *= skillPenaltyMultiplier;
  heightFactor *= skillPenaltyMultiplier;
  ballMovementFactor *= skillPenaltyMultiplier;
  distanceFactor = clamp(distanceFactor, 0.0f, 1.0f);
  heightFactor = clamp(heightFactor, 0.0f, 1.0f);
  ballMovementFactor = clamp(ballMovementFactor, 0.0f, 1.0f);
  if (Verbose())
    printf(
        "skill multiplier: %f.. makes for result: distancefactor: %f; heightfactor: %f; "
        "ballmovementfactor: %f\n",
        skillPenaltyMultiplier, distanceFactor, heightFactor, ballMovementFactor);
}

namespace ufg {
// 2027.39 UFG_MATCH_STATS: vertical speed of dribbling touches, native vs. used (printed at exit).
inline void RecordDribbleLift(float native, float used) {
  static struct Stats {
    int n = 0;
    double native = 0, used = 0;
    float nativeMax = 0, usedMax = 0;
    ~Stats() {
      if (n)
        std::printf("[match-stats] dribble touches %d: lift native mean %.2f max %.2f m/s (hop %.1f cm), "
                    "used mean %.2f max %.2f m/s (hop %.2f cm)\n", n, native / n, nativeMax,
                    nativeMax * nativeMax / 19.62f * 100, used / n, usedMax,
                    usedMax * usedMax / 19.62f * 100);
    }
  } stats;
  stats.n++;
  stats.native += native;
  stats.used += used;
  stats.nativeMax = std::max(stats.nativeMax, native);
  stats.usedMax = std::max(stats.usedMax, used);
}
}  // namespace ufg

Vector3 GetBallControlVector(Ball* ball, Player* player, const Vector3& nextStartPos,
                             radian nextStartAngle, radian nextBodyAngle,
                             const Vector3& outgoingMovement, const Anim* currentAnim, int frameNum,
                             const SpatialState& spatialState, const Vector3& positionOffset,
                             radian& xRot, radian& yRot, float ffoOffset) {
  const bool closeTouch = AI_UseCloseTouchControl(player);
  // part of the resulting direction is physics, the other part is anim/controller. so
  // originatingBias is only applied on the (1.0 - physicsBias) part of the result
  float physicsBias = 0.7f;
  if (Verbose())
    printf("ballctrl: ");
  if (!player->HasPossession()) {
    if (Verbose())
      printf("noposs");
    physicsBias = 0.9f;
  }

  if (Verbose())
    printf("\n");
  if (FloatToEnumVelocity(currentAnim->anim->GetOutgoingVelocity()) == e_Velocity_Idle)
    physicsBias = 1.0f;
  else if (closeTouch)
    physicsBias = .42f;

  float explosivenessFactor = 0.6f;
  float maximumOverdrive_mps = 1.0f * explosivenessFactor;
  if (currentAnim->originatingCommand.desiredVelocityFloat < dribbleWalkSwitch)
    maximumOverdrive_mps = 0.0f;
  if (currentAnim->originatingCommand.desiredVelocityFloat > walkSprintSwitch)
    maximumOverdrive_mps = 2.0f * explosivenessFactor;
  float dotFactor1 =
      spatialState.directionVec.GetDotProduct(currentAnim->originatingCommand.desiredDirection) *
          0.5f +
      0.5f;  // inv deviation from the current direction
  float dotFactor2 = Vector3(0, -1, 0)
                             .GetRotated2D(nextStartAngle)
                             .GetDotProduct(currentAnim->originatingCommand.desiredDirection) *
                         0.5f +
                     0.5f;  // inv deviation from the direction we wanted
  float dotFactor = std::min(dotFactor1, dotFactor2);
  maximumOverdrive_mps *= dotFactor;

  if (FloatToEnumVelocity(currentAnim->anim->GetOutgoingVelocity()) == e_Velocity_Idle)
    maximumOverdrive_mps = 0.0f;

  float originatingBias = closeTouch ? .20f : .70f;

  // using just controller velo
  const Vector3 liveDirection = closeTouch ?
      player->GetController()->GetDirection().GetNormalized(currentAnim->originatingCommand.desiredDirection) :
      currentAnim->originatingCommand.desiredDirection;
  const float turnAlign=closeTouch?clamp((spatialState.directionVec.GetDotProduct(liveDirection)+1.f)*.5f,0.f,1.f):1.f;
  if(closeTouch)maximumOverdrive_mps*=.35f+.65f*turnAlign;
  Vector3 desiredMovement = liveDirection *
      (currentAnim->originatingCommand.desiredVelocityFloat * originatingBias +
       player->GetController()->GetFloatVelocity() * (1.0f - originatingBias));

  // range velocity, pes6 style
  // desiredMovement = desiredMovement.GetNormalized(0) *
  // RangeVelocity(desiredMovement.GetLength());

  // hold velo to max player velo - else slow players will kick the ball too far away, which is sad
  if (desiredMovement.GetLength() > walkSprintSwitch)
    desiredMovement =
        desiredMovement.GetNormalized(0) *
        StretchSprintTo(desiredMovement.GetLength(), sprintVelocity, player->GetMaxVelocity());

  // don't want to go below physics velo, else we will run over ball and stuff like that
  // don't want to go over physics velo too much either, else ball will be so far away!
  float velocity = clamp(desiredMovement.GetLength(), outgoingMovement.GetLength(),
                         outgoingMovement.GetLength() + maximumOverdrive_mps);
  desiredMovement =
      desiredMovement.GetNormalized(Vector3(0, -1, 0).GetRotated2D(nextStartAngle)) * velocity;
  Vector3 physicsMovement = Vector3(0, -1, 0).GetRotated2D(nextStartAngle) * velocity;

  float desiredVelocity = desiredMovement.GetLength();
  float physicsVelocity = physicsMovement.GetLength();

  Vector3 FFOsrc = GetFrontOfFootOffsetRel(physicsVelocity, nextBodyAngle - spatialState.angle,
                                           ball->Predict(0).coords[2]);
  float annoyanceVeloFactor =
      curve(NormalizedClamp(currentAnim->anim->GetOutgoingVelocity(), idleVelocity, sprintVelocity),
            0.7f);  // do not apply effect to low velo's; makes it too chaotic
  float opponentAnnoyanceFactor =
      (1.0f - NormalizedClamp(player->GetClosestOpponentDistance(), 0.5f, 1.5f)) *
      (1.0f -
       (player->GetStat("mental_calmness") * 0.5f + player->GetStat("physical_balance") * 0.3f)) *
      annoyanceVeloFactor;
  Vector3 FFO = Vector3(0, -1, 0).GetRotated2D(nextBodyAngle) *
                (FFOsrc.GetLength() + ffoOffset +
                 opponentAnnoyanceFactor *
                     (closeTouch ? .40f : 3.0f));  // retain native pressure response for AI/reception
  float heightFFOOffset = NormalizedClamp(ball->Predict(0).coords[2], 0.5f, 1.0f) *
                          0.5f;  // bounce high balls off body - else they keep colliding inside
                                 // body and stuff like that
  FFO += FFOsrc * heightFFOOffset * 0.5f + player->GetBodyDirectionVec() * heightFFOOffset * 0.5f;

  Vector3 desiredPlannedBallPos = nextStartPos;
  Vector3 physicsPlannedBallPos = nextStartPos;

  // we actually want the ball to be further away than our next position - after all, we want to hit
  // it again a few steps later
  const bool tightPace = closeTouch && desiredVelocity <= walkSprintSwitch;
  // UFG_ROOM_SPRINT_BEGIN: shorter own ground-ball sprint touches; AI/reception unchanged.
  const float delayScale = (tightPace ? .26f : closeTouch ? .30f : .60f)*(closeTouch?.45f+.55f*turnAlign:1.f);
  const float delayBase = (tightPace ? .14f : closeTouch ? .15f : .25f)*(closeTouch?.70f+.30f*turnAlign:1.f);
  // UFG_ROOM_SPRINT_END
  float desiredDelayTime =
      std::pow(NormalizedClamp(desiredVelocity, 0.0f, sprintVelocity), 2.0f) * delayScale +
      delayBase;  // how many seconds later do we want to be able to hit it again?
              // (remember: this is minus ffo time and current anim time)
  float physicsDelayTime =
      std::pow(NormalizedClamp(physicsVelocity, 0.0f, sprintVelocity), 2.0f) * delayScale +
      delayBase;  // how many seconds later do we want to be able to hit it again?
              // (remember: this is minus ffo time and current anim time)
  // printf("PHYSICS VELO: %f (desiredDelayTime: %f, physicsDelayTime: %f)\n",
  // physicsVelocity, desiredDelayTime, physicsDelayTime);
  desiredPlannedBallPos += desiredMovement * desiredDelayTime + FFO;
  physicsPlannedBallPos += physicsMovement * physicsDelayTime + FFO;

  /*
  if (player->GetDebug()) {
     SetGreenDebugPilon(nextStartPos);
     SetRedDebugPilon(nextStartPos + FFO);
     //SetGreenDebugPilon(desiredPlannedBallPos);
     SetYellowDebugPilon(physicsPlannedBallPos);
  }*/

  Vector3 plannedBallPos =
      physicsPlannedBallPos * physicsBias + desiredPlannedBallPos * (1.0f - physicsBias);
  Vector3 toPlannedBall = plannedBallPos - ball->Predict(0).Get2D();

  float timeToGo = ((currentAnim->anim->GetEffectiveFrameCount() - frameNum) * 10) * 0.001f;
  timeToGo += physicsDelayTime * physicsBias + desiredDelayTime * (1.0f - physicsBias);
  timeToGo += defaultTouchOffset_ms *
              0.001f;  // 0.08f; // time into next anim where we want to hit the ball

  float divisor =
      timeToGo * (0.38f + 0.02f * player->GetStat("technical_dribble"));  // higher == closer
  divisor *= (tightPace ? 1.28f : 1.1f)*(closeTouch?1.f+.25f*(1.f-turnAlign):1.f);

  // to get the ball to the planned position in timeToGo seconds, we need to do some pow() magic,
  // since the ball also slows down faster at higher ball velos
  float power = std::pow((toPlannedBall.GetLength() / divisor), 0.7f);
  // 2027.59: the ball brakes less on its way to the next touch (ballphysics.hpp): the same half
  // second takes it as far with 5 % less.
  if (ball->Predict(0).coords[2] < .25f)
    power *= .95f;
  Vector3 direction = toPlannedBall.GetNormalized(Vector3(0, -1, 0).GetRotated2D(nextBodyAngle));
  float push = 0.0f;
  if (closeTouch && ball->Predict(0).coords[2] < .25f) {  // 2027.60 (mobiledribble.hpp)
    ufg::DribbleTouch touch;
    touch.pace = std::min(outgoingMovement.GetLength(), spatialState.movement.GetLength() + 1.2f);
    touch.wants = std::min(player->GetController()->GetFloatVelocity(), player->GetMaxVelocity());
    touch.ahead = (ball->Predict(0).Get2D() - player->GetPosition()).GetDotProduct(direction);
    touch.opponent = player->GetClosestOpponentDistance();
    touch.skill = player->GetStat("technical_dribble") * .5f + player->GetStat("technical_ballcontrol") * .5f;
    touch.wetness = ball->GetWeatherWetness();
    push = ufg::DribblePush(touch);
    power = clamp(power, push * .92f, push);
  }

  // SetYellowDebugPilon(nextStartPos);
  // SetGreenDebugPilon(nextStartPos + FFO);

  // if (player->GetDebug()) printf("power: %f\n", power);
  float height = clamp(0.1f + 1.5f * std::pow(power / 10.0f, 1.6f), 0.0f,
                       1.5f);  // power ~= 0 to 10
  // 2027.39: a dribbling touch on a ball that is on the turf rolls it. The native lift (0.1 m/s
  // plus up to 1.5 m/s at sprint pace) made every touch hop 1-13 cm and bounce again on landing
  // (restitution 0.62), so the ball "jumped off the boot" while dribbling, sprinting and turning.
  // A push with the instep or the outside of the boot keeps the ball on the grass; only a hard
  // sprint push lifts it a few millimetres. Balls arriving in the air keep the native lift.
  const float nativeHeight = height;
  if (ball->Predict(0).coords[2] < .25f)
    height = clamp(.03f + .32f * std::pow(power / 10.0f, 1.6f), 0.0f, .35f);
  if (std::getenv("UFG_MATCH_STATS")) ufg::RecordDribbleLift(nativeHeight, height);

  // if (player->GetDebug()) printf("tech ballctrl: %f\n",
  // player->GetStat("technical_ballcontrol"));
  float powerMultiplier =
      1.2f - (player->GetStat("technical_ballcontrol") * 0.03f);  // 1.24 .. * 0.1
  float veloBias =
      NormalizedClamp(velocity, walkVelocity,
                      sprintVelocity - 0.8f);  // this multiplier only applies to high velocities
  powerMultiplier = 1.0f * (1.0f - veloBias) + powerMultiplier * veloBias;
  if (push > 0.0f)
    powerMultiplier = 1.0f;  // the push is the speed the ball gets

  Vector3 touchVec = direction * power * powerMultiplier + Vector3(0, 0, height);
  /*
    if (player->GetDebug()) {
      SetRedDebugPilon(ball->Predict(0).Get2D());
      SetGreenDebugPilon(plannedBallPos);
    }
  */

  float backspinFactor = 30.0f;
  float velo = touchVec.GetLength();
  float veloFactor = std::pow(NormalizedClamp(touchVec.GetLength(), 0.0f, 10.0f),
                              0.7f);  // extra around walk velocity
  xRot =
      (FFO.GetNormalized(0) * 0.6f + touchVec.GetNormalized(0) * 0.4f).GetNormalized(0).coords[1] *
      ((2 * pi * velo) - (backspinFactor * veloFactor));
  yRot =
      (FFO.GetNormalized(0) * 0.6f + touchVec.GetNormalized(0) * 0.4f).GetNormalized(0).coords[0] *
      ((2 * pi * velo) - (backspinFactor * veloFactor));

  // if (player->GetDebug()) printf("x: %f, y: %f\n", xRot, yRot);

  return touchVec;
}

Vector3 GetTrapVector(Match* match, Player* player, const Vector3& nextStartPos,
                      radian nextStartAngle, radian nextBodyAngle, const Vector3& outgoingMovement,
                      const Anim* currentAnim, int frameNum, const SpatialState& spatialState,
                      const Vector3& positionOffset, radian& xRot, radian& yRot) {
  Ball* ball = match->GetBall();

  float distanceFactor = 0.0f;      // how far ball bounces off feet
  float heightFactor = 0.0f;        // how high ball bounces off feet
  float ballMovementFactor = 0.0f;  // how much of the current ball movement is maintained
  GetDifficultyFactors(match, player, positionOffset, distanceFactor, heightFactor,
                       ballMovementFactor);

  // base vector to start with
  Vector3 ballControl = GetBallControlVector(
      ball, player, nextStartPos, nextStartAngle, nextBodyAngle, outgoingMovement, currentAnim,
      frameNum, spatialState, positionOffset, xRot, yRot, distanceFactor);

  ballControl.coords[2] +=
      ball->GetMovement().coords[2] * heightFactor * 1.0f + heightFactor * 4.0f;

  return ballControl * (1.0f - ballMovementFactor) + ball->GetMovement() * ballMovementFactor;
}

Vector3 GetShotVector(Match* match, Player* player, const Vector3& nextStartPos,
                      radian nextStartAngle, radian nextBodyAngle, const Vector3& outgoingMovement,
                      const Anim* currentAnim, int frameNum, const SpatialState& spatialState,
                      const Vector3& positionOffset, radian& xRot, radian& yRot, radian& zRot,
                      float autoDirectionBias) {
  const ShotStyle shotStyle = ResolveShotStyle(
      (currentAnim->originatingCommand.modifier & e_PlayerCommandModifier_Chip) != 0,
      (currentAnim->originatingCommand.modifier & e_PlayerCommandModifier_Finesse) != 0);
  const bool touch=AI_IsTouchPlayer(player);
  Ball* ball = match->GetBall();

  const float requestedPower=currentAnim->originatingCommand.touchInfo.desiredPower;
  const float goalX=pitchHalfW*-player->GetTeam()->GetSide();
  const float goalDistance=(Vector3(goalX,0,0)-player->GetPosition().Get2D()).GetLength();
  const float longRangeFactor=touch&&shotStyle==ShotStyle::Normal&&match->IsInPlay()&&
      !match->IsInSetPiece()&&!match->GetPause()&&ball->Predict(0).coords[2]<=.5f?
      ufg::LongShotBand(goalDistance)*ufg::PowerPlayEase(.50f,.70f,requestedPower):0.f;

  const std::vector<Vector3>& origPositionCache = match->GetAnimPositionCache(currentAnim->anim);
  Vector3 touchMovement =
      CalculateMovementAtFrame(origPositionCache, currentAnim->frameNum)
          .GetRotated2D(
              spatialState
                  .angle);  // spatialState.movement isn't reliable because of smuggles and such
  // SetRedDebugPilon(player->GetPosition() + touchMovement);
  Vector3 touchDirection = touchMovement.GetNormalized(spatialState.directionVec);
  float touchVelocity = touchMovement.GetLength();
  if (FloatToEnumVelocity(touchVelocity) == e_Velocity_Idle)
    touchDirection = spatialState.directionVec;
  // SetBlueDebugPilon(player->GetPosition() + touchDirection * 8.0f);

  float expressionModifierFactor = NormalizedClamp(
      currentAnim->originatingCommand.desiredVelocityFloat, idleVelocity, sprintVelocity);

  // previous: float directionFactor =
  // touchDirection.GetDotProduct(currentAnim->originatingCommand.touchInfo.desiredDirection) * 0.5f
  // + 0.5f; ideal angle is ~36 degrees == 0.2 * pi
  radian idealAngle = 0.2f * pi;
  radian angle1 = fabs(touchDirection.GetAngle2D(
      currentAnim->originatingCommand.touchInfo.desiredDirection.GetRotated2D(-idealAngle)));
  radian angle2 = fabs(touchDirection.GetAngle2D(
      currentAnim->originatingCommand.touchInfo.desiredDirection.GetRotated2D(idealAngle)));
  radian angle = std::min(angle1, angle2);
  float directionFactor = clamp(angle / pi, 0.0f, 1.0f);
  directionFactor = curve(1.0f - directionFactor, 0.8f);
  // printf("directionfactor: %f\n", directionFactor);

  // calculate power. take desired power as maximum, and subtract based on player/ball movement and
  // such

  float playerDirDesiredDirPowerFactor =
      std::pow(directionFactor,
               0.8f);  // shooting sideways is still pretty easy to power up
  if (Verbose())
    printf("(power) playerDirDesiredDirPowerFactor: %f\n", playerDirDesiredDirPowerFactor);

  float playerVelocityPowerFactor = std::pow(NormalizedClamp(touchVelocity, 0.0f, sprintVelocity),
                                             0.3f);  // >= walk velo is optimum
  if (Verbose())
    printf("(power) playerVelocityPowerFactor: %f\n", playerVelocityPowerFactor);

  float positionOffsetPowerFactor = 1.0f - NormalizedClamp(positionOffset.GetLength(), 0.0f, 0.1f);
  if (Verbose())
    printf("(power) positionOffsetPowerFactor: %f\n", positionOffsetPowerFactor);

  float powerFactor = 1.0f * (0.7f + playerDirDesiredDirPowerFactor * 0.3f) *
                      (0.7f + playerVelocityPowerFactor * 0.3f) *
                      (touch ? (.74f + positionOffsetPowerFactor * .26f) : (.4f + positionOffsetPowerFactor * .6f));
  powerFactor = clamp(powerFactor, 0.0f, 1.0f);
  if (Verbose())
    printf("(power) RESULTING powerFactor: %f\n", powerFactor);

  float adaptedDesiredPower =
      45.0f *
      (0.7f + std::pow(currentAnim->originatingCommand.touchInfo.desiredPower, 0.5f) * 0.3f);
  if(touch&&shotStyle==ShotStyle::Normal&&requestedPower>.65f)
    adaptedDesiredPower=47.5f*(.72f+std::pow(requestedPower,.45f)*.28f);
  if(longRangeFactor>0.f){
    const float clean=ufg::PowerPlayEase(.1f,.8f,playerDirDesiredDirPowerFactor)*
        (1.f-ufg::PowerPlayEase(.04f,.14f,positionOffset.GetLength()));
    powerFactor=powerFactor+(std::max(powerFactor,.84f+.16f*playerDirDesiredDirPowerFactor)-powerFactor)*longRangeFactor*clean;
    adaptedDesiredPower=adaptedDesiredPower+(53.5f*(.78f+std::pow(requestedPower,.40f)*.22f)-adaptedDesiredPower)*longRangeFactor;
  }
  if (Verbose())
    printf("(power) adaptedDesiredPower: %f\n", adaptedDesiredPower);

  float animMaxPowerFactor = atof(currentAnim->anim->GetVariable("touch_maxpowerfactor").c_str());
  if (animMaxPowerFactor == 0.0f)
    animMaxPowerFactor = 1.0f;
  if (Verbose())
    printf("(power) animMaxPowerFactor: %f\n", animMaxPowerFactor);

  float power = clamp(
      powerFactor * adaptedDesiredPower, 0.0f,
      (34.5f + player->GetStat("physical_shotpower") * 14.5f + longRangeFactor * 3.0f) * (0.2f + animMaxPowerFactor * 0.8f));

  // add this after previous stat-clamp, because using the current ball movement is like an added
  // (power) bonus that everybody profits from, even sucky players
  float playerMovBallMovPowerFactor = (touchMovement - ball->GetMovement()).GetLength();
  playerMovBallMovPowerFactor = NormalizedClamp(playerMovBallMovPowerFactor, 0.0f, 10.0f);

  if (Verbose())
    printf("(power) playerMovBallMovPowerFactor: %f\n", playerMovBallMovPowerFactor);
  power *= 1.0f + playerMovBallMovPowerFactor * 0.2f;

  // 2027.55: 45 to 53 m/s is not a shot of this world; the strongest free kicks fly at 32 to 35.
  power = std::min(power, 25.f + 9.f * player->GetStat("physical_shotpower"));
  if (Verbose())
    printf("(power) RESULTING power: %f (stat: %f)\n", power,
           player->GetStat("physical_shotpower"));

  // calculate difficulty, based on factors like desired power, player/ball movement, skill,
  // positionoffset etcetera

  float playerDirDesiredDirEasinessFactor =
      std::pow(directionFactor, 0.8f);  // shooting sideways is still pretty easy to aim
  if (Verbose())
    printf("(ease) playerDirDesiredDirEasinessFactor: %f\n", playerDirDesiredDirEasinessFactor);

  float playerVelocityEasinessFactor =
      1.0f - NormalizedClamp(fabs(touchVelocity - dribbleVelocity), 0.0f,
                             4.0f);  // dribble velo is optimum
  if (Verbose())
    printf("(ease) playerVelocityEasinessFactor: %f\n", playerVelocityEasinessFactor);

  float positionOffsetEasinessFactor =
      1.0f - NormalizedClamp(positionOffset.GetLength(), 0.0f, 0.1f);
  if (Verbose())
    printf("(ease) positionOffsetEasinessFactor: %f\n", positionOffsetEasinessFactor);

  float playerMovBallMovEasinessFactor = (touchMovement - ball->GetMovement()).GetLength();
  playerMovBallMovEasinessFactor =
      1.0f - playerMovBallMovPowerFactor * (0.5f - player->GetStat("technical_volley") * 0.3f);
  if (Verbose())
    printf("(ease) playerMovBallMovEasinessFactor: %f\n", playerMovBallMovEasinessFactor);

  float powerEasinessFactor = 1.0f - NormalizedClamp(power, 30.0f, 100.0f);
  powerEasinessFactor = curve(powerEasinessFactor, 1.0f);
  if (Verbose())
    printf("(ease) powerEasinessFactor: %f\n", powerEasinessFactor);

  float easinessFactor =
      1.0f * (0.4f + playerDirDesiredDirEasinessFactor * 0.6f) *
      (0.7f + playerVelocityEasinessFactor * 0.3f) * (0.3f + positionOffsetEasinessFactor * 0.7f) *
      (0.6f + playerMovBallMovEasinessFactor * 0.4f) * (0.6f + powerEasinessFactor * 0.4f);
  float difficultyFactor = clamp(1.0f - easinessFactor, 0.0f, 1.0f);
  difficultyFactor*=1.f-.46f*longRangeFactor;

  if (Verbose())
    printf("(ease) RESULTING difficultyFactor: %f\n", difficultyFactor);

  // best case result

  float desiredHeight = 0.05f;
  if(touch&&shotStyle==ShotStyle::Normal&&requestedPower>.65f)
    desiredHeight=.055f+.055f*requestedPower;
  if(longRangeFactor>0.f)desiredHeight+=(std::max(desiredHeight,
      ufg::LongShotElevation(goalDistance,power,requestedPower))-desiredHeight)*longRangeFactor;
  if (shotStyle == ShotStyle::Chip) {
    desiredHeight = 0.42f;  // PES 5/6 scoop chip trajectory
    power = clamp(power * 0.62f, 10.0f, 26.0f);
  } else if (shotStyle == ShotStyle::Finesse) {
    desiredHeight = 0.08f;
    power = power * 0.88f;
  }

  // 2026.21.14 long shots that reach the goal: from 14-36 m, when defenders stand in the shot
  // lane, solve the elevation with the real ball physics so the ball clears them (>= 2.05 m)
  // and dips under the bar. Before, long shots were struck almost flat (3-6 deg) and mostly
  // hit the first defender.
  const float kDipTopspin = 24.f + 14.f * longRangeFactor * std::clamp(requestedPower, 0.f, 1.f);
  bool dippingShot = false;
  if (shotStyle != ShotStyle::Chip && goalDistance >= 14.f && goalDistance <= 36.f) {
    Vector3 blockers[16];
    std::size_t count = 0;
    for (const auto& opponent : match->GetTeam(1 - player->GetTeamID())->GetAllPlayers())
      if (opponent->IsActive() && opponent->GetFormationEntry().role != e_PlayerRole_GK && count < 16)
        blockers[count++] = opponent->GetPosition() + opponent->GetMovement() * .3f;
    const Vector3 origin = ball->Predict(0);
    const float lineDistance =
        std::fabs(goalX - origin.coords[0]) /
        std::max(.2f, std::fabs(currentAnim->originatingCommand.touchInfo.desiredDirection.Get2D()
                                    .GetNormalized(Vector3(1, 0, 0)).coords[0]));
    BallPhysicsConfig physics;
    physics.wind = ball->GetWeatherWind();
    physics.wetness = ball->GetWeatherWetness();
    const float solved = ufg::SolveShotElevation(
        origin, currentAnim->originatingCommand.touchInfo.desiredDirection, power, lineDistance,
        1.15f + .55f * std::clamp(requestedPower, 0.f, 1.f), blockers, count, desiredHeight, physics,
        kDipTopspin);
    dippingShot = solved != desiredHeight;
    desiredHeight = solved;
  }

  Vector3 desiredShot = (currentAnim->originatingCommand.touchInfo.desiredDirection.Get2D() +
                         Vector3(0, 0, desiredHeight))
                            .GetNormalized() *
                        power;
  if (Verbose()) {
    desiredShot.Print();
    printf("^ shot: desired\n");
  }

  // worst case result

  Vector3 worstCaseDirection = currentAnim->originatingCommand.touchInfo.desiredDirection.Get2D();

  // direction lag
  float laggyDirectionBias = difficultyFactor * 0.8f;
  worstCaseDirection =
      (touchDirection * laggyDirectionBias + worstCaseDirection * (1.0f - laggyDirectionBias))
          .GetNormalized(0);

  // random dir
  // UFG 2026.21.3: 0.5 -> 0.4 (match logs: CPU shots landed up to 14 m wide).
  worstCaseDirection = worstCaseDirection + (Vector3(random(-1, 1), random(-1, 1), random(-1, 1)) *
                                             0.4f * difficultyFactor);
  worstCaseDirection.Normalize();

  // UFG 2026.21.3: max mishit elevation 0.7 -> 0.5 (~27 deg): half of all CPU shots
  // went over the bar from 20 m.
  float worstCaseHeight = curve(std::pow(difficultyFactor, 0.7f), 0.7f) * 0.5f;
  if (shotStyle == ShotStyle::Chip) {
    worstCaseHeight = std::max(worstCaseHeight, 0.35f);
  }

  // UFG 2026.21.2: a mishit loses up to 25% pace (was 50%) - shots felt weak.
  float worstCasePower = power * (1.0f - std::pow(difficultyFactor, 0.7f) * 0.25f);

  Vector3 worstCaseShot =
      (worstCaseDirection + Vector3(0, 0, worstCaseHeight)).GetNormalized() * worstCasePower;
  if (Verbose()) {
    worstCaseShot.Print();
    printf("^ shot: worstcase\n");
  }

  // actual result

  float worstCaseFactor = random(0.0f, 1.0f);
  // UFG 2026.21.3: exponent shot*0.7 -> 0.4+shot. With the old exponent (<1) every player sat
  // near the worst case (shot 0.7: median 0.71); now a 0.9 finisher is clearly more accurate
  // (median worst-case share 0.41) than a 0.5 defender (0.54).
  worstCaseFactor = std::pow(worstCaseFactor, 0.4f + player->GetStat("technical_shot"));
  if (shotStyle == ShotStyle::Finesse) {
    worstCaseFactor *= 0.5f;  // PES controlled shot has higher placement precision
  }

  Vector3 shot = desiredShot * (1.0f - worstCaseFactor) + worstCaseShot * worstCaseFactor;
  // Blend the pace as a magnitude: averaging two different directions also
  // shrank the vector, silently taking extra speed off every inaccurate shot.
  shot = shot.GetNormalized(desiredShot.GetNormalized(Vector3(1, 0, 0))) *
         (power * (1.0f - worstCaseFactor) + worstCasePower * worstCaseFactor);

  // add a little curve

  float randomCurveFactor = 0.3f + worstCaseFactor * 0.7f;
  float plannedCurveFactor = 0.7f;  // todo: use curve as actual planned thing, not random :p

  // forward/backward 'curve' (chips get heavy backspin)
  float backspinMult = (shotStyle == ShotStyle::Chip) ? 2.5f : 1.0f;
  xRot = (-currentAnim->originatingCommand.touchInfo.desiredDirection.coords[1] * 20.0f * backspinMult) +
         (random(-20, 20) * randomCurveFactor);
  yRot = (-currentAnim->originatingCommand.touchInfo.desiredDirection.coords[0] * 20.0f * backspinMult) +
         (random(-20, 20) * randomCurveFactor);
  if(longRangeFactor>0.f&&requestedPower>.62f){
    const float blend=longRangeFactor*ufg::PowerPlayEase(.62f,.80f,requestedPower);
    const auto& heading=currentAnim->originatingCommand.touchInfo.desiredDirection;
    xRot+=(heading.coords[1]*18.f-xRot)*blend;
    yRot+=(heading.coords[0]*18.f-yRot)*blend;
  }

  // A solved dipping shot carries exactly the topspin its trajectory was solved with.
  if (dippingShot) {
    const auto& heading = currentAnim->originatingCommand.touchInfo.desiredDirection;
    xRot = heading.coords[1] * kDipTopspin;
    yRot = heading.coords[0] * kDipTopspin;
  }

  // lateral curve
  radian bodyTouchAngle = spatialState.bodyDirectionVec.GetAngle2D(shot) / pi;
  if (fabs(bodyTouchAngle) > 0.5f)
    bodyTouchAngle = (1.0f - fabs(bodyTouchAngle)) * signSide(bodyTouchAngle);
  bodyTouchAngle *= 2.0f;
  // printf("bodyTouchAngle: %f\n", bodyTouchAngle);
  radian amount = bodyTouchAngle * 0.25f;
  if (shotStyle == ShotStyle::Finesse) {
    amount = (fabs(amount) < 0.05f) ? (0.12f * (signSide(bodyTouchAngle) == 0 ? 1 : signSide(bodyTouchAngle))) : (amount * 1.7f);
  }
  shot.Rotate2D(amount * (0.4f + 0.6f * NormalizedClamp(shot.GetLength(), 0.0f, 70.0f)));
  float finesseCurveGain = (shotStyle == ShotStyle::Finesse) ? 1.6f : 1.0f;
  zRot = (amount * -420 * finesseCurveGain) + (random(-20, 20) * plannedCurveFactor);

  // SetRedDebugPilon(match->GetBall()->Predict(0).Get2D() + touchVec.Get2D() * 0.4f);

  return shot;
}
