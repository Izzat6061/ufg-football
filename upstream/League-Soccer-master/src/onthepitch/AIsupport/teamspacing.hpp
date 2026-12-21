// UFG_MODIFIED_NOTICE: UFG Football 2027 off-the-ball spacing, 2026-12-06.
// Off-the-ball target spots are pushed away from teammates, so the AI does not bunch up
// (the formation and support force fields alone let several players chase the same spot).
#pragma once
#include <algorithm>
#include <vector>
#include "base/math/vector3.hpp"

namespace ufg {
using blunted::Vector3;

// desired: where the player wants to go; mates: where teammates are heading (position +
// a little movement); ball: the ball. Within `radius` metres of a teammate the spot moves
// away by half the overlap; near the ball (support play) the push is weaker. Bounded.
inline Vector3 SpreadFromTeammates(const Vector3& desired, const std::vector<Vector3>& mates,
                                   const Vector3& ball, float radius = 5.f, float maxPush = 4.f) {
  Vector3 push(0);
  for (const auto& mate : mates) {
    Vector3 d = (desired - mate).Get2D();
    const float length = d.GetLength();
    if (length >= radius)
      continue;
    const Vector3 away = length > .01f ? d / length : Vector3(0, 1, 0);
    push += away * ((radius - length) * .5f);
  }
  const float nearBall =
      std::clamp(((desired - ball).Get2D().GetLength() - 4.f) / 8.f, .3f, 1.f);
  push *= nearBall;
  const float length = push.GetLength();
  if (length > maxPush)
    push *= maxPush / length;
  return desired + push;
}
}  // namespace ufg
