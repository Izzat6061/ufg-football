// UFG_MODIFIED_NOTICE: Levels and attacking intent of the computer for UFG Football 2027, 2026-12-22.
#pragma once
#include <algorithm>
#include <cmath>

namespace ufg {
// 2027.55: what a level of the computer means. The level used to scale the players' ability and
// little else, and every level attacked the same way - by passing the ball around: at "Normal" the
// computer had one shot in 14 minutes and never entered the box, at "Pro" no shot at all.
// Now every level goes forward, and a higher one does it sooner, faster and more precisely.
struct CpuProfile {
  float ability;      // of the players' ability
  int reaction_ms;    // on top of a player's own reaction
  float hunt;         // how far a defender leaves his place to win the ball
  float drive;        // 0..1: runs at the goal, passes forward, runs without the ball
  float patience_s;   // the team keeps the ball this long before it forces the attack
  float composure;    // 0..1: placement of the shot
  float tackle;       // added to the chance of a tackle on a human dribbler (negative: easier)
  int boxRunners;     // players who arrive in the box when the ball comes near it
};
inline CpuProfile CpuProfileFor(float difficulty) {
  static const CpuProfile levels[5] = {
      {.44f, 300, .40f, .45f, 9.0f, .15f, -.20f, 1},  // beginner
      {.57f, 210, .55f, .60f, 7.5f, .35f, -.12f, 2},  // amateur
      {.72f, 120, .72f, .75f, 6.0f, .55f, -.05f, 2},  // normal
      {.88f, 45, .88f, .90f, 5.0f, .80f, .04f, 3},    // professional
      {1.0f, 0, 1.0f, 1.0f, 4.0f, 1.0f, .12f, 4},     // top
  };
  const float at = std::clamp(std::isfinite(difficulty) ? difficulty : .5f, 0.f, 1.f) * 4.f;
  const int i = std::min(int(at), 3);
  const float k = at - float(i);
  const CpuProfile &a = levels[i], &b = levels[i + 1];
  const auto mix = [k](float x, float y) { return x + (y - x) * k; };
  return {mix(a.ability, b.ability),
          int(std::lround(mix(float(a.reaction_ms), float(b.reaction_ms)))),
          mix(a.hunt, b.hunt),
          mix(a.drive, b.drive),
          mix(a.patience_s, b.patience_s),
          mix(a.composure, b.composure),
          mix(a.tackle, b.tackle),
          k < .5f ? a.boxRunners : b.boxRunners};
}
// 0 while the team may still look for an opening .. 1 when it has had the ball long enough and has
// to go for goal. Close to the goal there is nothing to wait for.
inline float AttackUrgency(float possession_s, float patience_s, float goalDistance) {
  const float time = std::clamp((possession_s - patience_s * .5f) / (patience_s * .5f), 0.f, 1.f);
  const float near = std::clamp((38.f - goalDistance) / 16.f, 0.f, 1.f);
  return std::max(time, near * .7f);
}
// Worth of a pass by the ground it wins (metres towards the goal), added to its rating.
inline float ForwardPassBonus(float gain, float drive, float urgency) {
  if (gain >= 0.f)
    return std::min(gain / 22.f, 1.f) * .10f * drive;
  // Back or square: fine to keep the ball for a moment, not once the attack is due.
  return std::max(gain / 14.f, -1.f) * (.05f * drive + .16f * urgency);
}
// How far (m, either way) a shot may land from the place it was aimed at: the finisher, his
// level, the distance and a defender at his feet. 2027.55: with +-0.3 m nearly every shot of the
// computer was on target.
inline float ShotSpread(float finishing, float composure, float distance, float opponent) {
  const float hurry = std::clamp((2.2f - opponent) / 1.4f, 0.f, 1.f);
  const float base = .45f + 2.f * (1.f - finishing) + 1.6f * (1.f - composure) + .7f * hurry;
  return base * std::clamp(distance / 18.f, .35f, 1.6f);
}
// Where the n-th player arrives when the ball comes near the box (x: metres from the goal line,
// y: positive on the ball's side): near post, penalty spot, far post, edge of the box.
struct BoxSpot {
  float fromLine, y;
};
inline BoxSpot BoxRunSpot(int n) {
  static const BoxSpot spots[] = {{9.5f, 1.2f}, {6.5f, -5.5f}, {6.0f, 4.2f}, {18.5f, -2.0f}};
  return spots[std::clamp(n, 0, 3)];
}
}  // namespace ufg
