// UFG_MODIFIED_NOTICE: Long-shot trajectory solver, 2026-12-02.
#pragma once
#include <algorithm>
#include <cmath>
#include "ballphysics.hpp"
#include "base/math/vector3.hpp"
namespace ufg {
using blunted::Vector3;
// Chooses the elevation (the z component h of the un-normalised shot vector dir + (0,0,h)) for a
// shot of `speed` m/s so the ball passes OVER defenders standing in the shot lane (>= 2.05 m
// above them) and still drops under the bar (crosses the goal line at about targetZ, never
// above 2.35 m). Integrates the game's own ball physics (gravity + quadratic drag). Returns
// `fallback` when no elevation satisfies both (blocker too close: the lane window then has to
// go around him) or when nobody is in the lane. `topspin` is the forward spin the shot will
// carry (Ball::SetRotation units along the heading, applied with the shot's 0.7 bias); its
// Magnus dip is integrated exactly like Ball::Process does, which is what makes a dipping
// shot over a close defender possible at all.
inline float SolveShotElevation(const Vector3& origin, const Vector3& direction2D, float speed,
                                float goalDistance, float targetZ, const Vector3* blockers,
                                std::size_t count, float fallback,
                                const BallPhysicsConfig& physics = BallPhysicsConfig(),
                                float topspin = 0.f) {
  const Vector3 dir = direction2D.Get2D().GetNormalized(Vector3(1, 0, 0));
  const Vector3 side(-dir.coords[1], dir.coords[0], 0);
  float along[16];
  std::size_t lane = 0;
  for (std::size_t i = 0; i < count && lane < 16; i++) {
    const Vector3 delta = (blockers[i] - origin).Get2D();
    const float a = delta.GetDotProduct(dir);
    if (a > 1.0f && a < std::min(14.f, goalDistance - 2.f) && std::fabs(delta.GetDotProduct(side)) < .9f)
      along[lane++] = a;
  }
  if (!lane)
    return fallback;
  float best = fallback, bestScore = 1e9f;
  for (float h = .03f; h <= .46f; h += .01f) {
    BallPhysicsState state{Vector3(origin.coords[0], origin.coords[1], .11f),
                           (dir + Vector3(0, 0, h)).GetNormalized() * speed};
    float minClear = 1e9f, goalZ = -1.f, previousAlong = 0.f, previousZ = .11f;
    for (int n = 0; n < 400; n++) {
      ApplyBallMotionForces(state, physics, .01f);
      if (topspin != 0.f) {
        // Ball::Process: swerve = (v^ * s * 30) x (-rotVec), rotVec = (-xRot, yRot, zRot)*0.01.
        const Vector3 spin(-dir.coords[1] * topspin * .007f, dir.coords[0] * topspin * .007f, 0);
        const float x = std::min(1.f, state.momentum.GetLength() / 70.f);
        const float amount = std::pow(std::sin(x * 3.14159265f * .94f), 2.6f);
        state.momentum += (state.momentum.GetNormalized(Vector3(0)) * (amount * 30.f))
                              .GetCrossProduct(-spin) * .01f;
      }
      state.position += state.momentum * .01f;
      const float a = (state.position - origin).Get2D().GetDotProduct(dir);
      const float z = state.position.coords[2];
      for (std::size_t k = 0; k < lane; k++)
        if (previousAlong < along[k] && a >= along[k]) {
          const float t = (along[k] - previousAlong) / std::max(1e-4f, a - previousAlong);
          minClear = std::min(minClear, previousZ + (z - previousZ) * t - 2.05f);
        }
      if (a >= goalDistance) {
        const float t = (goalDistance - previousAlong) / std::max(1e-4f, a - previousAlong);
        goalZ = previousZ + (z - previousZ) * t;
        break;
      }
      previousAlong = a;
      previousZ = z;
    }
    if (goalZ < .2f || goalZ > 2.35f || minClear < 0.f)
      continue;
    const float score = std::fabs(goalZ - targetZ);
    if (score < bestScore) {
      bestScore = score;
      best = h;
    }
  }
  return best;
}

struct ShotTelemetry {
  float launchSpeedMs = 0.f;
  float launchSpeedKmh = 0.f;
  float crossingSpeedKmh = 0.f;
  float flightTimeSec = 0.f;
  float goalLineY = 0.f;
  float goalLineZ = 0.f;
  float keeperMarginM = 0.f;   // > 0 means past keeper fingertips (likely goal)
  bool onTarget = false;
  bool keeperReachable = true;
};

// Integrates the game's gravity + quadratic drag + Magnus topspin dip from the
// strike point to the goal line, then estimates whether the keeper can dive
// across in time after reaction delay.
inline ShotTelemetry EvaluateShotTelemetry(const Vector3& origin, const Vector3& velocity,
                                           float goalX, float goalHalfWidth, float goalHeight,
                                           float keeperY, float keeperReactionSec,
                                           float keeperDiveSpeedMs, float keeperReachM = 2.05f,
                                           const BallPhysicsConfig& physics = BallPhysicsConfig(),
                                           float topspin = 0.f) {
  ShotTelemetry out;
  out.launchSpeedMs = velocity.GetLength();
  out.launchSpeedKmh = out.launchSpeedMs * 3.6f;
  if (out.launchSpeedMs < 1.f)
    return out;
  const Vector3 dir = velocity.Get2D().GetNormalized(Vector3(goalX >= origin.coords[0] ? 1.f : -1.f, 0.f, 0.f));
  const float side = goalX >= origin.coords[0] ? 1.f : -1.f;
  BallPhysicsState state{origin, velocity};
  Vector3 prevPos = origin;
  const float dt = 0.01f;
  for (int n = 1; n <= 350; ++n) {
    ApplyBallMotionForces(state, physics, dt);
    if (topspin != 0.f) {
      const Vector3 spin(-dir.coords[1] * topspin * .007f, dir.coords[0] * topspin * .007f, 0.f);
      const float x = std::min(1.f, state.momentum.GetLength() / 70.f);
      const float amount = std::pow(std::sin(x * 3.14159265f * .94f), 2.6f);
      state.momentum += (state.momentum.GetNormalized(Vector3(0)) * (amount * 30.f))
                            .GetCrossProduct(-spin) * dt;
    }
    state.position += state.momentum * dt;
    if ((state.position.coords[0] - goalX) * side >= 0.f &&
        (prevPos.coords[0] - goalX) * side < 0.f) {
      const float dx = state.position.coords[0] - prevPos.coords[0];
      const float k = std::fabs(dx) > 1e-5f ? (goalX - prevPos.coords[0]) / dx : 0.f;
      out.flightTimeSec = (n - 1 + k) * dt;
      out.goalLineY = prevPos.coords[1] + (state.position.coords[1] - prevPos.coords[1]) * k;
      out.goalLineZ = prevPos.coords[2] + (state.position.coords[2] - prevPos.coords[2]) * k;
      out.crossingSpeedKmh = state.momentum.GetLength() * 3.6f;
      out.onTarget = std::fabs(out.goalLineY) <= goalHalfWidth && out.goalLineZ > 0.f &&
                     out.goalLineZ <= goalHeight;
      if (out.onTarget) {
        const float diveTime = std::max(0.f, out.flightTimeSec - std::max(0.12f, keeperReactionSec));
        const float dy = std::fabs(out.goalLineY - keeperY);
        const float dz = std::max(0.f, out.goalLineZ - 1.15f);
        const float distFromKeeper = std::sqrt(dy * dy + dz * dz);
        const float maxReach = keeperReachM + diveTime * keeperDiveSpeedMs;
        out.keeperMarginM = distFromKeeper - maxReach;
        out.keeperReachable = out.keeperMarginM <= 0.f;
      }
      break;
    }
    prevPos = state.position;
  }
  return out;
}
}  // namespace ufg
