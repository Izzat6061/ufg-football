// Copyright 2019 Google LLC & Bastiaan Konings
// Licensed under the Apache License, Version 2.0 (the "License");

#ifndef _HPP_GAMEPLAY_TUNING
#define _HPP_GAMEPLAY_TUNING

#include <algorithm>
#include <cmath>

namespace GameplayTuning {

// 2027.16: closest two players' centres may get (Match::CheckHumanoidCollisions): torso plus
// arms standing; a sliding tackle may come closer so the leg still reaches ball and opponent.
inline float MinimumBodyDistance(bool sliding) {
  return sliding ? .38f : .52f;
}

enum class AdvantageDecision { Continue, RecallFoul, PlayedOut };

inline AdvantageDecision EvaluateAdvantage(unsigned long now_ms, unsigned long foulAt_ms,
                                            bool possessionLost) {
  // Subtract timestamps first: subtracting the allowance from an early match
  // clock would underflow and prematurely discard the foul.
  const unsigned long elapsed_ms = now_ms - foulAt_ms;
  if (elapsed_ms > 3500)
    return AdvantageDecision::PlayedOut;
  if (elapsed_ms > 600 && possessionLost)
    return AdvantageDecision::RecallFoul;
  return AdvantageDecision::Continue;
}
inline float Clamp01(float value) {
  return std::max(0.0f, std::min(value, 1.0f));
}

// 2027.43 referee: is a body contact that brought a player down a foul? Laws of the Game, Law 12
// (careless / reckless / excessive force) and UEFA's guidance for referees: weigh who initiated
// the contact, whether the ball was played, and whether it was a normal football collision.
// Before, a player in a standing-tackle animation (held "Press" on the phone does exactly that)
// was penalised for any contact with a falling carrier - even when the carrier ran into him head
// on or he had played the ball - and any hard knock counted as a charge from behind.
struct ContactFacts {
  float tripperApproach = 0;   // tripper's speed towards the victim, m/s (negative: moving away)
  float victimApproach = 0;    // victim's speed towards the tripper, m/s
  float fromBehind = 0;        // +1: tripper exactly behind the victim (victim's facing), -1: in front
  float victimBallDistance = 9;  // m
  bool tripperPlayedBall = false;  // touched it in the last ~0.5 s, or is touching it now
  bool tackling = false;       // tripper in a standing or sliding tackle
  bool hardKnock = false;      // the victim went down hard (trip type 2)
};
enum class ContactCall { PlayOn, Foul, Caution };

inline ContactCall JudgeContact(const ContactFacts& c) {
  // Only challenges for the ball: a collision away from it is not judged here.
  if (c.victimBallDistance > 1.8f)
    return ContactCall::PlayOn;
  // Who initiated: brushing an opponent while dribbling or jostling is normal football.
  // Require a clear reckless approach and speed advantage before whistling a foul.
  const float initiative = c.tripperApproach - std::max(0.0f, c.victimApproach);
  const bool behind = c.fromBehind > .48f;
  // 2027.60: a tackle, or a run into a man's back, needs less to be one.
  const bool missedBall = !c.tripperPlayedBall && c.victimBallDistance < 1.2f;
  const bool lateTackle = c.tackling && missedBall && c.tripperApproach > 2.8f && initiative > 2.2f;
  const bool inTheBack = behind && missedBall && c.tripperApproach > 3.3f && initiative > 3.f;
  if (lateTackle || inTheBack)
    return behind && c.tripperApproach > 6.2f && c.fromBehind > .65f ? ContactCall::Caution
                                                                     : ContactCall::Foul;
  if (c.tripperApproach < 3.8f || initiative < 2.2f)
    return ContactCall::PlayOn;
  const bool sideOn = c.fromBehind > -.30f;
  // Ball played cleanly: always fair unless an extreme lunge straight through the back at sprint pace.
  if (c.tripperPlayedBall && !(behind && c.fromBehind > .72f && c.tripperApproach > 6.5f))
    return ContactCall::PlayOn;
  if (behind) {
    // From behind without the ball: foul only on real impact; yellow on reckless sprint.
    return c.tripperApproach > 6.2f && c.fromBehind > .65f && !c.tripperPlayedBall ? ContactCall::Caution
                                                                                   : ContactCall::Foul;
  }
  // 2027.60: so is a run into his side at full speed (he does not come to meet it), also when he
  // only stumbles. In twelve minutes of play there had been no foul at all.
  if (sideOn && c.tripperApproach > 4.9f && initiative > 4.f)
    return ContactCall::Foul;
  // Shoulder-to-shoulder and side-on standing tackles are allowed unless it is a clear hard knockdown.
  if (sideOn && c.hardKnock && c.tripperApproach > 4.6f && initiative > 2.8f)
    return ContactCall::Foul;
  // Head-on collision: only a reckless charge into a stationary player.
  if (!sideOn && c.tripperApproach > 5.0f && c.victimApproach < 0.8f && c.hardKnock)
    return ContactCall::Foul;
  return ContactCall::PlayOn;
}

// Adds a small, explainable first-touch penalty under close pressure or when a
// fast incoming ball arrives from outside the player's field of view.
inline float GetFirstTouchContextPenalty(float opponentDistance, float calmness, float balance,
                                         float incomingBallSpeed, float incomingFacingAlignment,
                                         int playerCondition = 3) {
  const float pressure = Clamp01((1.6f - opponentDistance) / 1.2f);
  const float composure = Clamp01(calmness * 0.65f + balance * 0.35f);
  const float ballPace = Clamp01((incomingBallSpeed - 4.0f) / 10.0f);
  const float blindSide = Clamp01((0.25f - incomingFacingAlignment) / 1.25f);

  // PES 5/6: pressure penalty is sharper (0.10 vs 0.08) — being closed down
  // under a hard incoming ball is genuinely dangerous.
  const float pressurePenalty = pressure * (1.0f - composure * 0.65f) * 0.10f;
  const float orientationPenalty = ballPace * blindSide * (1.0f - composure * 0.4f) * 0.10f;
  
  // PES condition penalty (3 is neutral, 1 is terrible, 5 is excellent)
  // PES condition penalty: 3 is neutral, 1 is poor, 5 is excellent.
  // Weight 0.03 makes a 2-star condition gap produce ~0.06 extra error —
  // enough to be perceptible but not overwhelming.
  float conditionMod = (3 - playerCondition) * 0.03f;
  
  return std::min(std::max(0.0f, pressurePenalty + orientationPenalty + conditionMod), 0.25f);
}

// Distance remains the primary fatigue input. This workload factor makes
// jogging slightly cheaper and repeated sprinting slightly more expensive.
inline float GetFatigueWorkloadFactor(float movementSpeed, float maximumSpeed, bool carryingBall) {
  if (maximumSpeed <= 0.0f)
    return 1.0f;

  const float speedRatio = Clamp01(movementSpeed / maximumSpeed);
  const float sprintLoad = Clamp01((speedRatio - 0.55f) / 0.45f);
  // PES 5/6: sprinting is notably more taxing than jogging (0.36 vs 0.28)
  // and carrying the ball while at full pace costs extra (0.06 vs 0.04).
  // Late in a match, fatigued players visibly slow down.
  float workload = 0.90f + sprintLoad * sprintLoad * 0.36f;
  if (carryingBall)
    workload += sprintLoad * 0.06f;
  return workload;
}

inline bool IsGoalMouthThreat(float lateralPosition, float ballHeight, float goalHalfWidth,
                              float goalHeight, float anticipationFactor) {
  const float anticipation = std::max(anticipationFactor, 1.0f);
  const float anticipatedHalfWidth = goalHalfWidth * anticipation;
  const float anticipatedHeight = goalHeight + 0.11f + (anticipation - 1.0f) * 0.25f;
  return std::fabs(lateralPosition) <= anticipatedHalfWidth && ballHeight >= 0.0f &&
         ballHeight <= anticipatedHeight;
}

}  // namespace GameplayTuning

#endif  // _HPP_GAMEPLAY_TUNING
