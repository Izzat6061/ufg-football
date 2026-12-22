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
// 2027.53 pressing: the stick always decides (owner: "joystick is priority one"). Before, a held
// Press ran at the ball carrier and ignored the stick (or gave it a 38 % say), so a defender could
// not be steered into a lane. Now the stick picks the direction, and only a man the stick points
// at - inside a narrow cone - gets a smooth assist. Outside the cone the assist is exactly zero.
constexpr float kPressStickDeadzone = .05f;
constexpr float kPressConeFull = .35f;   // ~20 deg: runs straight at him
constexpr float kPressConeEdge = .663f;  // ~38 deg: no assist from here on
inline float PressMagnet(float angle) {
  return 1.f - PowerPlayEase(kPressConeFull, kPressConeEdge, std::fabs(angle));
}
// Signed angle (radians, -pi..pi) from the stick to the target.
inline float PressStickAngle(const Vector3& stick, const Vector3& target) {
  const float cross = stick.coords[0] * target.coords[1] - stick.coords[1] * target.coords[0];
  const float dot = stick.coords[0] * target.coords[0] + stick.coords[1] * target.coords[1];
  return std::atan2(cross, dot);
}
inline Vector3 PressGuidedDirection(const Vector3& stick, const Vector3& direct, float magnet) {
  if (magnet <= 0.f)
    return stick;
  if (magnet >= 1.f)
    return direct;
  const float turn = PressStickAngle(stick, direct) * magnet, c = std::cos(turn), s = std::sin(turn);
  return Vector3(stick.coords[0] * c - stick.coords[1] * s, stick.coords[0] * s + stick.coords[1] * c,
                 0);
}
// Share of the assist for one target (the ball at close range): 1 with the stick released.
inline float DirectPressMagnet(const Vector3& target, const Vector3& rawStick) {
  if (rawStick.Get2D().GetLength() <= kPressStickDeadzone)
    return 1.f;
  return PressMagnet(PressStickAngle(rawStick, target));
}
inline Vector3 DirectPressDirection(const Vector3& target, const Vector3& rawStick) {
  const auto direct = target.Get2D().GetNormalized(Vector3(0, -1, 0));
  if (rawStick.Get2D().GetLength() <= kPressStickDeadzone)
    return direct;
  const auto stick = rawStick.Get2D().GetNormalized(direct);
  return PressGuidedDirection(stick, direct, DirectPressMagnet(target, rawStick));
}
// Pace asked for by the stick while Press is held: a full push is a hard run, Sprint adds the rest.
inline float PressStickVelocity(float stickLength, bool sprint, float walk, float top) {
  if (sprint)
    return top;
  const float push = std::clamp((stickLength - kPressStickDeadzone) / (.55f - kPressStickDeadzone),
                                0.f, 1.f);
  return walk + (std::max(walk, top * .93f) - walk) * push;
}
// May a held Press also stab at the ball? Always when hardly a metre away, otherwise only when the
// stick is free or not pushed away from the ball.
inline bool PressMayTackle(const Vector3& rawStick, const Vector3& toBall) {
  if (toBall.Get2D().GetLength() < 1.f || rawStick.Get2D().GetLength() <= kPressStickDeadzone)
    return true;
  return rawStick.Get2D().GetDotProduct(toBall.Get2D()) >= 0.f;
}
struct MobilePressOpponent {
  Vector3 position, movement;
  bool carrier = false;
};
struct MobilePressMove {
  Vector3 direction;
  float velocity = 0.f;
  int target = -1;     // index of the opponent run at, -1: the stick alone
  float magnet = 0.f;  // 0: exactly the stick, 1: straight at the target
};
// One rule for the whole press run. Stick free: the classic automatic press on the carrier (a short
// lead on his run, half a metre goal-side). Stick pushed: the opponent it points at, else the stick.
inline MobilePressMove ResolveMobilePressMovement(const Vector3& self, const Vector3& facing,
                                                  const Vector3& rawStick, bool sprint,
                                                  const Vector3& ownGoal,
                                                  const MobilePressOpponent* opponents,
                                                  std::size_t count, float walk, float top) {
  const auto aimAt = [&](const MobilePressOpponent& o) {
    const float gap = (o.position - self).Get2D().GetLength();
    Vector3 aim = o.position + o.movement * std::clamp(gap / 9.f, 0.f, .45f);
    if (o.carrier)
      aim += (ownGoal - o.position).Get2D().GetNormalized(Vector3(0)) * .55f;
    return (aim - self).Get2D();
  };
  const auto pace = [&](const MobilePressOpponent& o) {
    // MobilePressSpeed (mobilecontrol.hpp): his pace plus a margin that shrinks with the gap.
    const float gap = (o.position - self).Get2D().GetLength();
    return std::clamp(o.movement.Get2D().GetLength() + std::max(gap * 1.4f - .6f, .5f), walk, top);
  };
  MobilePressMove move;
  const float length = rawStick.Get2D().GetLength();
  if (length <= kPressStickDeadzone) {
    move.direction = facing;
    for (std::size_t i = 0; i < count; i++)
      if (opponents[i].carrier) {
        move.target = int(i);
        move.magnet = 1.f;
        move.direction = aimAt(opponents[i]).GetNormalized(facing);
        move.velocity = pace(opponents[i]);
        break;
      }
    return move;
  }
  const Vector3 stick = rawStick.Get2D().GetNormalized(facing);
  move.direction = stick;
  move.velocity = PressStickVelocity(length, sprint, walk, top);
  float best = 1e9f;
  for (std::size_t i = 0; i < count; i++) {
    const Vector3 to = aimAt(opponents[i]);
    const float gap = to.GetLength(), angle = std::fabs(PressStickAngle(stick, to));
    // A man without the ball is only meant when he is near; the carrier may be further away.
    const float reach = opponents[i].carrier ? 1.f - PowerPlayEase(26.f, 38.f, gap)
                                             : 1.f - PowerPlayEase(10.f, 18.f, gap);
    const float magnet = gap > .05f ? PressMagnet(angle) * reach : 0.f;
    if (magnet <= 0.f)
      continue;
    const float score = angle + gap * .012f - (opponents[i].carrier ? .10f : 0.f);
    if (score >= best)
      continue;
    best = score;
    move.target = int(i);
    move.magnet = magnet;
    move.direction = PressGuidedDirection(stick, to.GetNormalized(stick), magnet);
  }
  if (move.target >= 0)  // arrive under control instead of running past him
    move.velocity += (std::min(move.velocity, pace(opponents[move.target])) - move.velocity) *
                     move.magnet;
  return move;
}
// The first press of the button may hand control to a much nearer defender - but not in the first
// 2.5 s after the user chose his man himself (2027.53).
inline bool FirstPressSwitch(float current, float candidate, bool firstPress,
                             unsigned long sinceSwitch = 60000) {
  return firstPress && sinceSwitch > 2500 && current > 12.5f && candidate < 5.f && candidate + 6.5f < current;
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
