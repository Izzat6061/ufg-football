// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "base/math/vector3.hpp"
#include <algorithm>
#include <cmath>
namespace ufg {
inline float MobileDribbleSpeed(float amount, float directionDot, float slow, float run) {
  const float travel = std::clamp((amount - .05f) / .95f, 0.f, 1.f);
  const float minimum = std::min(slow, 2.0f);
  const float analog = minimum + (run - minimum) * std::pow(travel, .85f);
  // A sharp thumb cut requests a planted dribble, not a wide running arc.
  // This is desired speed only; original animation/acceleration limits apply.
  const float turn = std::clamp((.65f - directionDot) / 1.35f, 0.f, 1.f);
  return std::min(analog, run + (std::min(run, 3.10f) - run) * turn);
}
inline blunted::Vector3 MobileDribbleHeading(const blunted::Vector3& stick,
                                             const blunted::Vector3& assisted, float ballDistance) {
  using blunted::Vector3;
  const auto intent = stick.Get2D().GetNormalized(Vector3(1, 0, 0));
  // At the feet the thumb owns direction. As a genuine loose ball gets farther
  // away, blend back to the existing ball-collection assistance.
  const float loose = std::clamp((ballDistance - .65f) / .80f, 0.f, 1.f);
  const float angle = assisted.Get2D().GetNormalized(intent).GetAngle2D(intent);
  return intent.GetRotated2D(angle * loose * loose);
}
// Own ground-ball turn pickup; native analog speed/heading helpers above stay intact.
inline bool MobileDribbleNeedsPickup(float distance, float stickToBallDot) {
  return distance > .28f || (distance > .12f && stickToBallDot < .955f);
}
}
