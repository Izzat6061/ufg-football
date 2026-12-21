// UFG_MODIFIED_NOTICE: Visual-only mobile proportions, 2026-10-18.
#pragma once
#include "base/math/vector3.hpp"
#include <cmath>
namespace ufg {
// 2026.21.5: players were drawn larger than life for the phone camera (1.13 wide, 1.20 tall).
// 2027.30: life size again. The simulation, the ball and everything held in a hand use the real
// skeleton, so the enlarged bodies drew the keeper's hands 20% above the ball he catches (the
// ball sat at his belly/armpit), the referee's card at his forearm and the ball off the boot.
// The on-screen size is kept mostly by zooming the camera in instead (MobileCameraFOV).
constexpr float kPlayerWidthScale = 1.f, kPlayerHeightScale = 1.f;
inline blunted::Vector3 MobilePlayerVisualScale(bool skinned) {
  return skinned ? blunted::Vector3(kPlayerWidthScale, kPlayerWidthScale, kPlayerHeightScale)
                 : blunted::Vector3(1.f);
}
constexpr float MobilePlayerShadowScale = 1.f;
// 2027.30: every phone camera is zoomed in by this much (field of view narrowed), so players
// keep most of their former on-screen size (~92%) without being drawn larger than the ball,
// goal and pitch around them.
constexpr float kMobileCameraZoom = 1.10f;
inline float MobileCameraFOV(float fovDegrees) {
  const float half = fovDegrees * 3.14159265f / 360.f;
  return std::atan(std::tan(half) / kMobileCameraZoom) * 360.f / 3.14159265f;
}
}
