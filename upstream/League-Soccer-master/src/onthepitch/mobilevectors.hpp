// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "base/math/vector3.hpp"
#include "ballphysics.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace ufg {
using blunted::Vector3;
inline float Saturate(float v) {
  return std::clamp(v, 0.f, 1.f);
}
inline Vector3 LimitVector(Vector3 v, float length) {
  const float n = v.GetLength();
  return n > length && n > 1e-5f ? v * (length / n) : v;
}
inline bool MobileOwnHalf(float x, int side) {
  return x * side >= 0.f;
}
inline Vector3 GoalRight(int side) {
  return Vector3(0, float(side), 0);
}
inline float MobileGoalAim(const Vector3& rawStick, int side) {
  return std::clamp(rawStick.GetDotProduct(GoalRight(side)), -1.f, 1.f);
}
inline float StrikePenalty(const Vector3& body, const Vector3& toGoal, float speed) {
  const float dot = body.Get2D().GetNormalized(toGoal).GetDotProduct(
      toGoal.Get2D().GetNormalized(Vector3(1, 0, 0)));
  const float angle = Saturate((.94f - dot) / 1.94f), dash = Saturate((speed - 4.2f) / 3.6f);
  return 1.f - (1.f - angle) * (1.f - .72f * dash);
}
inline float KickNoise(uint32_t seed) {
  seed ^= seed >> 16;
  seed *= 0x7feb352du;
  seed ^= seed >> 15;
  seed *= 0x846ca68bu;
  seed ^= seed >> 16;
  return float(seed & 0xffffffu) / 8388607.5f - 1.f;
}
struct MobileShotPlan {
  Vector3 target;
  float aim, penalty, powerScale;
};
inline MobileShotPlan PlanMobileShot(const Vector3& ball, const Vector3& stick, const Vector3& body,
                                     float speed, int side, float goalX, float halfWidth,
                                     float charge, uint32_t seed) {
  const Vector3 goal(goalX, 0, ball.coords[2]);
  const float penalty = StrikePenalty(body, goal - ball, speed);
  const float aim = MobileGoalAim(stick, side);
  const float across =
      aim * std::max(.1f, halfWidth - .40f) + KickNoise(seed) * halfWidth * 2.25f * penalty;
  return {Vector3(goalX, GoalRight(side).coords[1] * across, .40f + Saturate(charge) * 1.15f), aim,
          penalty, 1.f - .48f * penalty};
}
// Read-only trajectory calculation. Reuses existing gravity/drag/wind/friction;
// never changes the ball integrator, collision rules, animations or touch frame.
inline Vector3 ProjectedKickSpin(const blunted::Quaternion& current, const Vector3& requested,
                                 float bias) {
  blunted::Quaternion x, y, z;
  x.SetAngleAxis(std::clamp(requested.coords[0] * .001f, -1.53938f, 1.53938f), Vector3(-1, 0, 0));
  y.SetAngleAxis(std::clamp(requested.coords[1] * .001f, -1.53938f, 1.53938f), Vector3(0, -1, 0));
  z.SetAngleAxis(std::clamp(requested.coords[2] * .001f, -1.53938f, 1.53938f), Vector3(0, 0, 1));
  auto planned = current.GetSlerped(bias, x * y * z);
  Vector3 angles;
  planned.GetAngles(angles.coords[0], angles.coords[1], angles.coords[2]);
  return angles * 10.f;
}
inline Vector3 MobileFlightPoint(Vector3 origin, Vector3 velocity, float duration,
                                 const BallPhysicsConfig& config,
                                 const Vector3& spin = Vector3(0)) {
  BallPhysicsState s{origin, velocity};
  int steps = std::clamp(int(std::ceil(duration / .01f)), 1, 400);
  const float dt = duration / steps;
  for (int i = 0; i < steps; i++) {
    ApplyBallMotionForces(s, config, dt);
    // Same airborne Magnus formula as Ball::CalculatePrediction; read-only.
    float amount =
        std::pow(std::sin(Saturate(s.momentum.GetLength() / 70.f) * 3.14159265f * .94f), 2.6f);
    s.momentum +=
        (s.momentum.GetNormalized(Vector3(0)) * (amount * 30.f)).GetCrossProduct(-spin) * dt;
    s.position += s.momentum * dt;
  }
  return s.position;
}
inline Vector3 MobileFlightVelocity(const Vector3& origin, const Vector3& target, float duration,
                                    const BallPhysicsConfig& config,
                                    const Vector3& spin = Vector3(0)) {
  duration = std::clamp(duration, .15f, 3.5f);
  Vector3 v = (target - origin) / duration;
  v.coords[2] -= .5f * config.gravity * duration;
  for (int i = 0; i < 9; i++) {
    const Vector3 error = target - MobileFlightPoint(origin, v, duration, config, spin);
    v += error * (1.15f / duration);
    v = LimitVector(v, 58.f);
  }
  return v;
}
inline Vector3 MobileShotVelocity(const Vector3& origin, const MobileShotPlan& plan,
                                  float originalSpeed, const BallPhysicsConfig& config,
                                  const Vector3& spin = Vector3(0)) {
  const float speed = std::clamp(originalSpeed, 10.f, 50.f) * plan.powerScale;
  const float distance = (plan.target - origin).Get2D().GetLength();
  const float duration = std::clamp(
      std::expm1(std::min(config.drag * distance, 2.f)) / std::max(.01f, config.drag * speed), .12f,
      3.5f);
  Vector3 v = MobileFlightVelocity(origin, plan.target, duration, config, spin);
  // A difficult back-to-goal kick must not gain power from the solver.
  return LimitVector(v, speed * 1.08f);
}
inline Vector3 MobileClearanceVelocity(const Vector3& facing, const Vector3& rawStick, int side,
                                       float charge) {
  const Vector3 forward(float(-side), 0, 0);
  Vector3 heading = (facing.Get2D().GetNormalized(forward) * .82f + forward * .18f +
                     LimitVector(rawStick.Get2D(), 1.f) * .04f)
                        .GetNormalized(forward);
  if (heading.GetDotProduct(forward) < .20f)
    heading = (heading - forward * heading.GetDotProduct(forward) + forward * .65f)
                  .GetNormalized(forward);
  return heading * (32.f + Saturate(charge) * 7.f) + Vector3(0, 0, 12.f + Saturate(charge) * 3.f);
}
inline float MobileCrossScore(const Vector3& origin, const Vector3& receiver, int side,
                              float halfLength, bool attacker) {
  const float depth = halfLength - receiver.coords[0] * -side;
  if (depth < 0 || depth > 24 || std::fabs(receiver.coords[1]) > 23)
    return 10000.f;
  const float farSide = origin.coords[1] * receiver.coords[1] < 0
                            ? std::min(std::fabs(receiver.coords[1] - origin.coords[1]), 35.f)
                            : 0.f;
  return std::fabs(depth - 6.f) * .30f + std::fabs(receiver.coords[1]) * .12f - farSide * .11f -
         (attacker ? 2.5f : 0.f);
}
inline Vector3 MobileCrossTarget(const Vector3& receiver, const Vector3& movement, int side,
                                 float halfLength) {
  Vector3 point = receiver + LimitVector(movement.Get2D(), 7.f) * .65f;
  const float depth = std::clamp(halfLength - point.coords[0] * -side, 3.5f, 7.5f);
  point.coords[0] = (halfLength - depth) * -side;
  point.coords[1] = std::clamp(point.coords[1], -8.5f, 8.5f);
  point.coords[2] = 1.45f;
  return point;
}
struct ContainmentInput {
  Vector3 player, velocity, carrier, carrierVelocity, ownGoal, laneDirection, stick, previous;
  float dt = .01f, maxSpeed = 8.f, approachSpeed = 5.8f, standOff = 1.75f;
};
inline Vector3 MobileContainmentVelocity(const ContainmentInput& i) {
  const Vector3 radial = (i.player - i.carrier).Get2D();
  const float distance = radial.GetLength();
  const Vector3 away =
      radial.GetNormalized((i.ownGoal - i.carrier).Get2D().GetNormalized(Vector3(1, 0, 0)));
  const Vector3 goalSide = (i.ownGoal - i.carrier).Get2D().GetNormalized(away);
  Vector3 lane = (goalSide * .78f + i.laneDirection.Get2D().GetNormalized(goalSide) * .22f)
                     .GetNormalized(goalSide);
  Vector3 tangent(-lane.coords[1], lane.coords[0], 0);
  lane = (lane + tangent * std::clamp(i.stick.GetDotProduct(tangent), -.8f, .8f) * .22f)
             .GetNormalized(goalSide);
  const Vector3 target = i.carrier + lane * i.standOff;
  Vector3 desired = i.carrierVelocity.Get2D() + (target - i.player).Get2D() * 2.2f;
  // Orbit around, never through, a carrier when approaching from behind.
  if (distance < 3.8f && away.GetDotProduct(lane) < -.25f) {
    Vector3 orbit(-away.coords[1], away.coords[0], 0);
    float turn = orbit.GetDotProduct(lane);
    if (std::fabs(turn) < .05f)
      turn = i.stick.GetDotProduct(orbit) >= 0 ? 1.f : -1.f;
    desired += orbit * (turn >= 0 ? 2.5f : -2.5f);
  }
  const float near = Saturate((distance - 2.f) / 5.f), blend = near * near * (3.f - 2.f * near);
  const float opponentSpeed = i.carrierVelocity.Get2D().GetLength();
  // 2027.45 (owner: "match-up walks strangely slowly"): close in at a sprint from far away
  // (the approach was capped at jogging pace up to 7 m), and near him keep up to 2.2 m/s in hand
  // over the dribbler (was 1.7) with a quicker reaction (accelerate 8 -> 11 m/s^2).
  const float closeCap =
      opponentSpeed + std::clamp((target - i.player).Get2D().GetLength() * 1.4f, 0.f, 2.2f);
  const float farSpeed =
      i.approachSpeed + (i.maxSpeed - i.approachSpeed) * Saturate((distance - 6.f) / 6.f);
  desired = LimitVector(desired, std::min(i.maxSpeed, closeCap * (1 - blend) + farSpeed * blend));
  const float dt = std::clamp(i.dt, 0.f, .04f);
  Vector3 result =
      i.previous + LimitVector(desired - i.previous,
                               dt * (desired.GetLength() < i.previous.GetLength() ? 15.f : 11.f));
  // Hard radial safety only inside the close-control band: match the carrier's
  // speed, then brake toward 1.75m instead of overshooting into a tackle.
  if (distance < 3.f) {
    Vector3 relative = result - i.carrierVelocity.Get2D();
    const float radialSpeed = relative.GetDotProduct(away);
    const float minimum = (i.standOff - distance) * 2.5f;
    if (radialSpeed < minimum)
      result += away * (minimum - radialSpeed);
  }
  return LimitVector(result, i.maxSpeed);
}
}
