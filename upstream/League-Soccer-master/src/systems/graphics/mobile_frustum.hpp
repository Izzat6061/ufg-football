// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-18.
#pragma once
#include <algorithm>
#include <cmath>
namespace ufg {
struct ViewExtents {
  float horizontal, vertical;
};
inline ViewExtents MobileViewExtents(float fov, float width, float height) {
  const float vertical = std::tan(std::clamp(fov, 1.f, 170.f) * .00872664626f);
  const float aspect = width > 0 && height > 0 ? width / height : 16.f / 9.f;
  // Include a 1m billboard rotation margin at the minimum replay distance.
  return {vertical * aspect * 1.08f + .04f, vertical * 1.08f + .04f};
}
}
