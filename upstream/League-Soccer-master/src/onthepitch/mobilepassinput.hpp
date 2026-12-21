// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "ballphysics.hpp"
#include <algorithm>
#include <cmath>
namespace ufg {
// Read-only calibration of the controller's requested power. The original
// physics, skill/body error, collision, animation and contact handling stay in
// charge. Holding selects range, not a second multiplier on the PC power law.
inline float MobilePassReach(float speed, const blunted::Vector3& direction,
                             const BallPhysicsConfig& config) {
  BallPhysicsState state{blunted::Vector3(0, 0, config.ballRadius), direction * speed};
  for (int i = 0; i < 700; i++) {
    ApplyBallMotionForces(state, config, .01f);
    state.position += state.momentum * .01f;
    if (i > 10 && state.position.coords[2] < config.ballRadius + .04f &&
        state.momentum.Get2D().GetLength() < 4.f)
      break;
  }
  return state.position.Get2D().GetLength();
}
inline float MobilePassInputPower(float distance, const blunted::Vector3& direction,
                                  float nativePower, const BallPhysicsConfig& config) {
  distance = std::max(distance, 1.f);
  const float nativeSpeed = 36.f * (nativePower + .3f);
  // Never turn a short pass into a stronger kick, or modify normal CPU/PC power.
  if (MobilePassReach(nativeSpeed, direction, config) <= distance + 1.f)
    return nativePower;
  float lo = 10.8f, hi = nativeSpeed;
  for (int n = 0; n < 9; n++) {
    const float mid = (lo + hi) * .5f;
    if (MobilePassReach(mid, direction, config) < distance)
      lo = mid;
    else
      hi = mid;
  }
  return std::clamp((lo + hi) * .5f / 36.f - .3f, std::min(.01f, nativePower), nativePower);
}
}
