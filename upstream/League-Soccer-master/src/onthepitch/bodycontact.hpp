// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-23.
// 2027.60: what a bump does to a man's stride. Any touch of two bodies made the one at the ball
// stumble, two men running shoulder to shoulder too: two thirds of the lost dribbles began so.
// What throws a man off is how hard they meet, so the speed between them counts now.
#pragma once
#include <algorithm>

#include "base/math/vector3.hpp"
namespace ufg {
struct BodyContactConfig {
  float soft = 1.2f;       // m/s between them: shoulder to shoulder ...
  float hard = 4.2f;       // ... and a real collision
  float softShare = .76f;  // of the old sensitivity that a soft touch keeps
};
inline constexpr BodyContactConfig BodyContact;
// Share of the sensitivity to a stumble, softShare .. 1.
inline float BumpShare(const blunted::Vector3& a, const blunted::Vector3& b) {
  const BodyContactConfig& c = BodyContact;
  const float v = std::clamp(((a - b).Get2D().GetLength() - c.soft) / (c.hard - c.soft), 0.f, 1.f);
  return c.softShare + (1.f - c.softShare) * v * v * (3.f - 2.f * v);
}
}  // namespace ufg
