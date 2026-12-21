// UFG_MODIFIED_NOTICE: 20.15 touch pressing and bounded long-shot assistance.
#pragma once
#include "base/math/vector3.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
namespace ufg {
using blunted::Vector3;
inline float PowerPlayEase(float a, float b, float v) {
  float t = std::clamp((v - a) / (b - a), 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}
inline float LongShotBand(float distance) {
  // 2027.19: long-range power up to ~40 m (was 32): a charged drive from distance, as in
  // eFootball, reaches the goal with pace.
  return PowerPlayEase(12.f, 15.f, distance) * (1.f - PowerPlayEase(36.f, 42.f, distance));
}
inline Vector3 DirectPressDirection(const Vector3& target, const Vector3& rawStick) {
  const auto direct = target.Get2D().GetNormalized(Vector3(0, -1, 0));
  if (rawStick.Get2D().GetLength() <= .05f)
    return direct;
  const auto stick = rawStick.Get2D().GetNormalized(direct);
  const float weight = stick.GetDotProduct(direct) > -.15f ? .38f : .55f;
  return (direct * (1.f - weight) + stick * weight).GetNormalized(stick);
}
inline bool FirstPressSwitch(float current, float candidate, bool firstPress) {
  return firstPress && current > 12.5f && candidate < 5.f && candidate + 6.5f < current;
}
inline float LongShotElevation(float distance, float speed, float charge) {
  // Analytic starting estimate for unchanged quadratic drag/gravity, with the
  // modest additional downward acceleration of the requested forward spin.
  const float v = std::max(12.f, speed), t = std::expm1(.015f * distance) / (.015f * v);
  const float damping = .015f * v * .85f;
  const float fall = 12.6f / damping * (t - (1.f - std::exp(-damping * t)) / damping);
  // 2027.39: the gauge's red end (the last ~8 %, a requested power above .965) over-hits the
  // drive: it is aimed up to 2.6 m at the goal line - at or over the crossbar (2.44 m), as a
  // real strike that is leaned back on. Below it the height follows the gauge as before.
  const float target = 1.25f + .65f * PowerPlayEase(.5f, 1.f, charge) +
                       .70f * PowerPlayEase(.965f, .98f, charge);
  return std::clamp((target - .11f + fall) / std::max(1.f, distance), .12f, .34f);
}
inline float ShotLaneClearance(const Vector3& origin, const Vector3& goal, const Vector3* blockers,
                               std::size_t count) {
  const auto ray = (goal - origin).Get2D();
  const float length = ray.GetLength();
  const auto direction = ray.GetNormalized(Vector3(1, 0, 0));
  float nearest = 3.f;
  for (std::size_t i = 0; i < count; i++) {
    const auto delta = (blockers[i] - origin).Get2D();
    const float along = delta.GetDotProduct(direction);
    if (along < 1.2f || along > 8.5f || along >= length)
      continue;
    nearest = std::min(nearest, (delta - direction * along).GetLength());
  }
  return nearest;
}
inline float LongShotWindow(const Vector3& origin, float goalX, float halfWidth, float intendedY,
                            float band, float sideFactor, bool keeper, float keeperY,
                            const Vector3* blockers, std::size_t count) {
  const float limit = halfWidth * (.84f + .06f * band);
  float base = std::clamp(intendedY, -limit, limit);
  if (keeper && std::fabs(sideFactor) < .25f) {
    const float away = keeperY > 0.f ? -1.f : 1.f;
    const float bias = band * (1.f - std::fabs(sideFactor) / .25f);
    base = base * (1.f - bias) + away * halfWidth * .53f * bias;
  }
  const float current = ShotLaneClearance(origin, Vector3(goalX, base, 0), blockers, count);
  if (current >= .85f)
    return base;
  float best = base, score = current;
  for (float offset : {-.85f, -.55f, .55f, .85f}) {
    const float candidate = std::clamp(base + offset * band, -limit, limit);
    const float value = ShotLaneClearance(origin, Vector3(goalX, candidate, 0), blockers, count) -
                        std::fabs(candidate - base) * .12f;
    if (value > score + .0001f) {
      score = value;
      best = candidate;
    }
  }
  return best;
}
struct MobilePowerShot {
  bool valid = false;
  unsigned long time_ms = 0;
  int teamID = -1, playerID = -1;
  float goalDistance = 0;
};
inline MobilePowerShot RecordPowerShot(bool touchNormal, float charge, float speed,
                                       float goalDistance, unsigned long now, int teamID,
                                       int playerID) {
  return {
      touchNormal && charge > .62f && speed > 27.5f && goalDistance >= 14.f && goalDistance <= 28.f,
      now, teamID, playerID, goalDistance};
}
inline bool PowerShotAgainst(const MobilePowerShot& shot, unsigned long now, int defender,
                             int lastTeam, int lastPlayer, unsigned long lastTime, float speed,
                             unsigned long window) {
  return shot.valid && now >= shot.time_ms && now - shot.time_ms <= window &&
         shot.teamID != defender && lastTeam == shot.teamID && lastPlayer == shot.playerID &&
         lastTime == shot.time_ms && speed > 25.5f;
}
inline float PowerShotReaction(const MobilePowerShot& shot, unsigned long now) {
  return .4f + .6f * PowerPlayEase(0.f, 190.f, float(now >= shot.time_ms ? now - shot.time_ms : 0));
}
inline Vector3 LimitPowerShotSmuggle(const Vector3& original, const Vector3& flight) {
  const auto forward = flight.Get2D().GetNormalized(Vector3(1, 0, 0));
  const auto along = forward * original.GetDotProduct(forward);
  const auto lateral = original - along;
  const float n = lateral.GetLength();
  return along + (n > .06f ? lateral * (.06f / n) : lateral);
}
}
