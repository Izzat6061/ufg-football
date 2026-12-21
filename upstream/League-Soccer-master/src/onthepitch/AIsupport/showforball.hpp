// UFG_MODIFIED_NOTICE: 2027 "show for the ball" support play, 2026-12-03.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "base/math/vector3.hpp"
namespace ufg {
using blunted::Vector3;
// eFootball/FIFA-like support: the two team-mates nearest to the ball carrier look for a spot
// where a pass can reach them - an open lane from the carrier, space from opponents, ideally
// forward - instead of only holding a formation slot. Pure geometry, unit-testable.
struct ShowForBallInput {
  Vector3 carrier, self, forward;          // forward: unit vector towards the opponent goal
  std::vector<Vector3> opponents;          // positions (already a few hundred ms ahead)
  float pitchHalfW = 52.5f, pitchHalfH = 34.f;
};
inline float LaneClearance(const Vector3& from, const Vector3& to, const Vector3& p) {
  const Vector3 d = (to - from).Get2D();
  const float len2 = std::max(.01f, d.GetDotProduct(d));
  const float t = std::clamp((p - from).Get2D().GetDotProduct(d) / len2, 0.f, 1.f);
  return ((from + d * t) - p).Get2D().GetLength();
}
// Returns the best support spot (or self when nothing beats staying put).
inline Vector3 ShowForBallSpot(const ShowForBallInput& in) {
  const Vector3 side(-in.forward.coords[1], in.forward.coords[0], 0);
  const Vector3 rel = (in.self - in.carrier).Get2D();
  const float lateralSign = rel.GetDotProduct(side) >= 0 ? 1.f : -1.f;
  Vector3 best = in.self;
  float bestScore = -1e9f;
  for (float radius : {6.f, 9.f, 13.f, 17.f})
    for (float angleDeg : {0.f, 25.f, 50.f, 75.f, 100.f}) {
      const float a = angleDeg * 0.0174533f;
      // Stay on our own side of the carrier (no crossing paths with the other supporter).
      const Vector3 dir = in.forward * std::cos(a) + side * (std::sin(a) * lateralSign);
      Vector3 spot = in.carrier + dir * radius;
      spot.coords[0] = std::clamp(spot.coords[0], -in.pitchHalfW + 3.f, in.pitchHalfW - 3.f);
      spot.coords[1] = std::clamp(spot.coords[1], -in.pitchHalfH + 2.f, in.pitchHalfH - 2.f);
      spot.coords[2] = 0;
      float space = 8.f, lane = 6.f;
      for (const auto& o : in.opponents) {
        space = std::min(space, (o - spot).Get2D().GetLength());
        lane = std::min(lane, LaneClearance(in.carrier, spot, o));
      }
      const float travel = (spot - in.self).Get2D().GetLength();
      const float progress = (spot - in.carrier).Get2D().GetDotProduct(in.forward);
      const float score = std::min(space, 6.f) * 1.0f + std::min(lane, 4.f) * 1.4f +
                          progress * 0.08f - travel * 0.10f - radius * 0.06f;
      if (score > bestScore) {
        bestScore = score;
        best = spot;
      }
    }
  return best;
}
}  // namespace ufg
