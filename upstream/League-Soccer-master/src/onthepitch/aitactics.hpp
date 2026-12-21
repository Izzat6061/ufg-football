// Copyright 2019 Google LLC & Bastiaan Konings
// Licensed under the Apache License, Version 2.0 (the "License");
// UFG_MODIFIED_NOTICE: Modified for UFG Football 2027; see MODIFICATIONS.md and NOTICE-UFG.md.

#ifndef _HPP_AI_TACTICS
#define _HPP_AI_TACTICS

#include <algorithm>

namespace AITactics {

// Coordinates use teamSide for the own goal, so forward is its negative.
inline float GetAttackingProbeX(float playerX, int teamSide, float lead) {
  return playerX - static_cast<float>(teamSide) * std::max(0.0f, lead);
}

inline bool IsAutomaticRunnerEligible(bool active, bool humanControlled,
                                      bool goalkeeper, bool ballCarrier) {
  return active && !humanControlled && !goalkeeper && !ballCarrier;
}

// Keep a closing defender committed unless a replacement is clearly better.
// Ratings are distance in metres plus a positional-role penalty.
inline bool ShouldKeepPressurePlayer(float currentRating, float bestRating) {
  return currentRating <= bestRating + 1.5f;
}
inline float ClampSetting(float value) {
  return std::max(0.0f, std::min(value, 1.0f));
}

// PES 5/6: CPU is more selective about runs (0.62 vs 0.60 base).
// Players pick their moment rather than running automatically.
inline float GetAttackingRunThreshold(float counterAttack) {
  return 0.62f - ClampSetting(counterAttack) * 0.24f;
}

inline unsigned int GetAttackingRunDuration_ms(float counterAttack) {
  return 2800U + static_cast<unsigned int>(ClampSetting(counterAttack) * 2200.0f);
}

// Territory is -1 at the team's own goal and +1 at the opponent's goal.
inline float GetAttackingTerritory(float ballX, int teamSide, float pitchHalfLength) {
  if (pitchHalfLength <= 0.0f)
    return 0.0f;
  return std::max(-1.0f, std::min(ballX * static_cast<float>(-teamSide) / pitchHalfLength, 1.0f));
}

// PES 5/6: CPU sits in a mid-block and only presses when the opponent
// is in a dangerous zone — not from deep in their own half.
// territoryThreshold of 0.55 means CPU needs opponent past the halfway
// line before pressing at medium settings.
inline bool ShouldStartZonePressure(float pressure, float attackingTerritory,
                                    float primaryDefenderDistance) {
  const float setting = ClampSetting(pressure);
  if (setting < 0.05f)
    return false;

  const float territoryThreshold = 0.55f - setting * 0.90f;
  const float distanceThreshold = 5.0f + setting * 8.0f;  // tighter range (was 6+10)
  return attackingTerritory >= territoryThreshold && primaryDefenderDistance <= distanceThreshold;
}

// 2026.21.6 continuous pressing triggers. Pressing used to start only in the instant
// possession was lost, so most of a match was played against a passive block. A second
// defender now also closes down while the ball is in the pressing zone, when the carrier
// faces his own goal, is trapped at the touchline, has just received the ball, or is near
// our goal - provided the first defender is already engaged.
inline bool ShouldPressCarrier(float pressure, float attackingTerritory, float primaryDistance,
                               bool carrierFacingOwnGoal, bool nearTouchline, bool freshReceive) {
  const float setting = ClampSetting(pressure);
  if (setting < 0.05f || primaryDistance > 9.0f + setting * 6.0f)
    return false;
  float score = 0.0f;
  if (attackingTerritory >= 0.55f - setting * 0.90f)
    score += 1.0f;
  if (carrierFacingOwnGoal)
    score += 0.8f;
  if (nearTouchline)
    score += 0.6f;
  if (freshReceive)
    score += 0.5f;
  if (attackingTerritory < -0.45f)
    score += 0.7f;
  return score >= 1.0f - setting * 0.4f;
}

inline unsigned int GetZonePressureDuration_ms(float pressure) {
  return 700U + static_cast<unsigned int>(ClampSetting(pressure) * 1600.0f);
}

// PES 5/6: dribblers favour combination play over soloing (0.55 base vs 0.58).
// This keeps wingers looking for a one-two rather than always charging.
inline float GetDribbleForwardDrive(float dribbleOffensiveness, float roleMindset) {
  return 0.55f + ClampSetting(dribbleOffensiveness) * 0.28f + ClampSetting(roleMindset) * 0.12f;
}

// PES 5/6: slightly wider support triangle (0.68 base vs 0.65)
// for cleaner give-and-go combinations in central areas.
inline float GetSupportWebScale(float supportDistance) {
  return 0.68f + ClampSetting(supportDistance) * 0.20f;
}

// Defenders still join possession play, but centre-backs retain more of their
// base shape than full-backs.
inline float GetDefenderSupportScale(float roleMindset) {
  return std::min(0.72f + ClampSetting(roleMindset) * 0.52f, 1.0f);
}

// Prefer a nearby midfielder or forward as the second presser when the distance
// difference is small, preserving the back line without making pressure slow.
inline float GetSecondaryPressureRolePenalty(float roleMindset) {
  return (1.0f - ClampSetting(roleMindset)) * 1.0f;
}

// Under pressure, permit a safe lateral or slightly backward pass when it
// creates clear breathing room. This complements, rather than replaces, the
// existing preference for progressive passes.
inline bool ShouldConsiderSupportPass(float currentTacticalRating, float currentSpaceRating,
                                      float teammateTacticalRating, float teammateSpaceRating,
                                      float longPossessionFactor) {
  const float retentionNeed =
      std::max(1.0f - ClampSetting(currentSpaceRating), ClampSetting(longPossessionFactor));
  return retentionNeed >= 0.55f && teammateSpaceRating >= currentSpaceRating + 0.12f &&
         teammateTacticalRating >= currentTacticalRating - 0.15f;
}

// 2027.31: what a real carrier does with space. "ahead" is the distance to the nearest opponent
// in a cone in front of him (towards the opposing goal), "nearest" the nearest opponent at all,
// "ownThird" whether he is in his own defensive third. Returns 0 (normal: look for the pass),
// 1 (carry: open grass ahead, run with the ball) or 2 (take on: one man in front, a skilful
// dribbler goes at him).
inline int CarryDecision(float ahead, float nearest, int defendersAhead, bool ownThird,
                         float mindSet, float dribble) {
  if (ownThird || mindSet < 0.2f || nearest < 2.2f)
    return 0;
  if (ahead > 7.0f)
    return 1;
  if (defendersAhead == 1 && ahead < 4.5f && dribble > 0.62f && mindSet >= 0.5f)
    return 2;
  return 0;
}

inline float GetSupportPassBonus(float currentSpaceRating, float teammateSpaceRating,
                                 float longPossessionFactor) {
  const float spaceGain = ClampSetting((teammateSpaceRating - currentSpaceRating) / 0.4f);
  const float retentionNeed =
      std::max(1.0f - ClampSetting(currentSpaceRating), ClampSetting(longPossessionFactor));
  return spaceGain * retentionNeed * 0.35f;
}

}  // namespace AITactics

#endif
