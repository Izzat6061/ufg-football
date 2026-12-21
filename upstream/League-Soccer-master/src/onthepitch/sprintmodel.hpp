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
  const float tau = .47f - .22f * std::clamp(accelerationStat, 0.f, 1.f);
  return tau / std::max(.25f, .5f + accelerationFactor);
}
inline float SprintAccelerationLimit(float speed, float maxSpeed, float accelerationStat,
                                     float accelerationFactor = .5f) {
  return std::max(.4f, (maxSpeed - speed) / SprintTau(accelerationStat, accelerationFactor));
}
}  // namespace ufg
