// UFG_MODIFIED_NOTICE: Biomechanical sprint acceleration, 2026-12-02.
#pragma once
#include <algorithm>
namespace ufg {
// Sprint start modelled like real sprinters: v(t) = vmax * (1 - e^(-t/tau)), i.e. the allowed
// acceleration is (vmax - v) / tau. tau comes from the acceleration rating: 0.56 s at 30,
// 0.50 s at 50, 0.38 s at 90 - from 1.8 m/s to 90% of top speed in about 1.15 / 1.0 / 0.8 s
// (the match tempo needs short bursts; real sprinters are ~2x slower).
// Before, every player reached 90% in ~1.0-1.1 s whatever his rating, so chases were decided
// by top speed alone (a 4% spread) and the acceleration stat barely mattered.
inline float SprintTau(float accelerationStat, float accelerationFactor = .5f) {
  // 2027.10: ~28% quicker off the mark (eFootball-like responsiveness); stats still matter.
  // 2027.59: a third heavier again: 5 m/s from standing took 0.48 s, a real player needs 0.8 to 0.9.
  const float tau = 1.3f * (.47f - .22f * std::clamp(accelerationStat, 0.f, 1.f));
  return tau / std::max(.25f, .5f + accelerationFactor);
}
inline float SprintAccelerationLimit(float speed, float maxSpeed, float accelerationStat,
                                     float accelerationFactor = .5f) {
  return std::max(.4f, (maxSpeed - speed) / SprintTau(accelerationStat, accelerationFactor));
}
// 2027.59: what the studs hold. A player can change his own movement - faster, slower, to the side,
// all of it together - by no more than this (m/s2). Before there was no limit: one change of
// movement in twenty was above 27 m/s2, nearly three times what a body can do, and the boots slid.
// 2027.60: `hold` is what a wet pitch leaves of it (wetpitch.hpp).
inline float GripLimit(float agility, float hold = 1.f) {
  return 14.f * (.85f + .30f * std::clamp(agility, 0.f, 1.f)) * hold;
}
// 2027.59: breath for sprints. Some seven seconds at full pace use it up; he gets it back while he
// jogs. Long-distance tiredness (fatigueFactorInv) is separate. What being out of breath costs him
// is in ufg::Condition (pressingsystem.hpp). 2027.60: `work` > 1 while he presses.
struct SprintBreath {
  float left = 1.f;
  void Run(float speed, float topSpeed, float stamina, float seconds, float work = 1.f) {
    const float effort = speed / std::max(1.f, topSpeed);
    const float lungs = .75f + .5f * std::clamp(stamina, 0.f, 1.f);
    if (effort > (work > 1.f ? .55f : .86f))
      left -= seconds * work / (7.f * lungs);
    else if (effort < .72f)
      left += seconds * lungs / 9.f;
    left = std::clamp(left, 0.f, 1.f);
  }
};
}  // namespace ufg
