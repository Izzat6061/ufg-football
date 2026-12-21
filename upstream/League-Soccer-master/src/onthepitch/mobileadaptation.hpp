// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "mobilevectors.hpp"
namespace ufg {
// Rates are seconds / simulation milliseconds, never display-frame counts.
inline Vector3 MobileSteerToward(const Vector3& previous, const Vector3& target, float dt) {
  const auto heading = previous.Get2D().GetNormalized(target);
  const float limit = 260.f * 3.14159265359f / 180.f * std::clamp(dt, 0.f, .04f);
  return heading.GetRotated2D(
      std::clamp(target.Get2D().GetNormalized(heading).GetAngle2D(heading), -limit, limit));
}
inline float MobileArrivalSpeed(float distance, float desired, float ballApproachSpeed) {
  // A soft speed envelope begins 2.5 m before contact. Do not run into a
  // fast incoming pass; retain a small forward step for the native trap.
  const float t = Saturate((distance - .65f) / 1.85f), ease = t * t * (3.f - 2.f * t);
  const float contact = .55f + .35f * Saturate((3.f - ballApproachSpeed) / 3.f);
  return std::min(desired, contact + (desired - contact) * ease);
}
struct MobileTacticCache {
  Vector3 target, filtered;
  unsigned long updated = 0, lastStep = 0;
  bool valid = false;
  void Clear() {
    valid = false;
    updated = lastStep = 0;
    target = Vector3(0);
    filtered = Vector3(0);
  }
  bool Due(unsigned long now, unsigned ordinal) const {
    return !valid || now < updated ||
           now - updated >= 60 && ((now / 10) % 6 == ordinal % 6 || now - updated >= 110);
  }
  void Store(unsigned long now, const Vector3& value) {
    target = value;
    if (!valid)
      filtered = value;
    valid = true;
    updated = now;
  }
  Vector3 Step(unsigned long now) {
    if (!valid)
      return Vector3(0);
    const float dt = lastStep && now >= lastStep ? std::min(.04f, (now - lastStep) * .001f) : .01f;
    lastStep = now;
    filtered += (target - filtered) * (1.f - std::exp(-dt / .035f));
    return filtered;
  }
};
}
