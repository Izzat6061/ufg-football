// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "mobilevectors.hpp"
#include "mobileactionflags.hpp"
#include "mobileadaptation.hpp"

namespace ufg {
// Snapshot flags, not live buttons: a released flick must survive kick preparation.

struct MobileOneTouchBuffer {
  int receiver = -1;
  unsigned long passStamp = 0, expires = 0;
  bool armed = false;
  void Clear() {
    armed = false;
    receiver = -1;
    passStamp = expires = 0;
  }
  bool Arm(int id, unsigned long stamp, unsigned long now, float distance, bool incoming) {
    if (!incoming || distance > 3.0f || distance < 0.f)
      return false;
    receiver = id;
    passStamp = stamp;
    expires = now + 900;
    armed = true;
    return true;
  }
  bool Valid(int id, unsigned long stamp, unsigned long now, bool incoming,
             bool controlled = false) const {
    return armed && (incoming || controlled) && receiver == id &&
           (controlled || passStamp == stamp) && now <= expires;
  }
};

inline Vector3 MobileMeetBallVelocity(const Vector3& player, const Vector3& ball,
                                      const Vector3& ballVelocity, float maxSpeed,
                                      float nearestDefender) {
  const Vector3 delta = (ball - player).Get2D();
  const float distance = delta.GetLength();
  const float speed = ballVelocity.Get2D().GetLength();
  if (ball.coords[2] > 1.5f || distance < .20f || speed < .15f ||
      (speed >= 12.f && nearestDefender >= 5.f))
    return Vector3(0);
  const Vector3 incoming = ballVelocity.Get2D().GetNormalized(Vector3(1, 0, 0));
  if (incoming.GetDotProduct(-delta.GetNormalized(incoming)) < .15f)
    return Vector3(0);
  // Meet the path, not the eventual stopping point. Correct lateral error so
  // a receiver beside the path does not run parallel to the incoming ball.
  const float along = std::max(0.f, -delta.GetDotProduct(incoming));
  const Vector3 meeting = ball + incoming * std::max(0.f, along - std::min(3.5f, along * .6f));
  const Vector3 direction = (meeting - player).Get2D().GetNormalized(-incoming);
  const float pressure = Saturate((5.f - nearestDefender) / 5.f);
  const float desired = maxSpeed * (.65f + .15f * pressure);
  return direction * MobileArrivalSpeed(distance, desired, speed);
}

// Native animation/root-motion limits still apply to this facing intent.
inline Vector3 MobileCloseTurnIntent(const Vector3& body, const Vector3& stick, float speed) {
  const Vector3 heading = body.Get2D().GetNormalized(stick);
  const float gain = 1.f + .35f * Saturate((4.8f - speed) / 3.f);
  const float angle = stick.Get2D().GetNormalized(heading).GetAngle2D(heading);
  return heading.GetRotated2D(std::clamp(angle * gain, -3.1415926f, 3.1415926f));
}
struct MobileSprintCut {
  unsigned long until = 0;
  bool sharp = false;
  void Reset() {
    until = 0;
    sharp = false;
  }
  void Update(unsigned long now, bool sprint, bool hasBall, float directionDot) {
    const bool turning = sprint && hasBall && directionDot < .64278761f;  // >50 degrees
    if (turning && !sharp)
      until = now + 250;
    if (turning)
      sharp = true;
    else if (directionDot > .81915204f)
      sharp = false;  // re-arm below35deg; no threshold chatter
    if (!sprint || !hasBall) {
      until = 0;
      sharp = false;
    }
  }
  bool Active(unsigned long now) const { return until > now; }
};

// Only used at an existing own ball-control touch. No position correction,
// collider change or restriction on a genuinely loose/collided ball.
inline Vector3 MobileCloseTouch(const Vector3& origin, const Vector3& player,
                                const Vector3& movement, const Vector3& heading,
                                Vector3 nativeTouch, const BallPhysicsConfig& physics) {
  constexpr float horizon = .16f;
  const Vector3 offset = heading.Get2D().GetNormalized(Vector3(1, 0, 0)) * .53f;
  const Vector3 target = (player + movement * horizon + offset).Get2D();
  Vector3 velocity = nativeTouch;
  for (int n = 0; n < 4; n++) {
    const Vector3 error = target - MobileFlightPoint(origin, velocity, horizon, physics).Get2D();
    velocity += error * (1.f / horizon);
    velocity.coords[2] = nativeTouch.coords[2];
  }
  return velocity;
}
inline Vector3 MobileCutTouch(Vector3 nativeTouch, const Vector3& movement) {
  const Vector3 relative = (nativeTouch - movement).Get2D();
  nativeTouch -= relative * .4f;
  return nativeTouch;
}
inline Vector3 MobilePressVelocity(const Vector3& player, const Vector3& ball,
                                   const Vector3& carrierVelocity, const Vector3& previous,
                                   float maxSpeed, float dt) {
  const Vector3 target = ball.Get2D() + LimitVector(carrierVelocity.Get2D(), 9.f) * .2f;
  const Vector3 delta = target - player.Get2D();
  const float distance = (ball - player).Get2D().GetLength();
  const Vector3 direction = delta.GetNormalized(Vector3(1, 0, 0));
  const Vector3 desired = direction * maxSpeed;
  Vector3 result = LimitVector(
      previous + LimitVector(desired - previous, std::clamp(dt, 0.f, .04f) * 18.f * 1.08f),
      maxSpeed);
  // Press is not Jockey: remove inherited retreat momentum immediately.
  const float retreat = result.GetDotProduct(direction);
  if (retreat < 0.f)
    result -= direction * retreat;
  return result;
}
inline Vector3 MobileOneTouchError(Vector3 velocity, const Vector3& body, unsigned seed) {
  const float dot = body.Get2D().GetNormalized(velocity).GetDotProduct(
      velocity.Get2D().GetNormalized(Vector3(1, 0, 0)));
  // A small, reproducible execution error, never a different target selection.
  if (dot < 0.f)
    velocity.Rotate2D(KickNoise(seed) * (-dot) * .045f);
  return velocity;
}

// Distance-based velocity using the SAME native flight forces. The percentage
// is of a distance-sized mobile kick budget, not 90% of the PC's 46.8m/s.
// This avoids restoring the overpowered ordinary long passes fixed in V15.
// 2027.59: the ball rolls more freely and has to come with some pace (5.4 m/s over 8 m, 7.2 over 40)
// to be there as soon as before; it was 4 at the target with a heavier ball.
inline float MobileDrivenArrival(float distance) {
  return 5.f + std::min(distance, 40.f) * .055f;
}
inline Vector3 MobileGesturePassVelocity(const Vector3& origin, const Vector3& target, bool driven,
                                         const BallPhysicsConfig& physics,
                                         const Vector3& spin = Vector3(0)) {
  const Vector3 delta = (target - origin).Get2D();
  const float distance = delta.GetLength();
  const Vector3 heading = delta.GetNormalized(Vector3(1, 0, 0));
  const float angle = (driven ? 8.f : 28.f) * 3.14159265359f / 180.f;
  const float arrival = MobileDrivenArrival(distance);
  const Vector3 unit = heading * std::cos(angle) + Vector3(0, 0, std::sin(angle));
  auto reach = [&](float speed) {
    BallPhysicsState state{origin, unit * speed};
    bool airborne = false;
    for (int n = 0; n < 500; n++) {
      ApplyBallMotionForces(state, physics, .01f);
      const float amount = std::pow(
          std::sin(Saturate(state.momentum.GetLength() / 70.f) * 3.14159265f * .94f), 2.6f);
      state.momentum +=
          (state.momentum.GetNormalized(Vector3(0)) * (amount * 30.f)).GetCrossProduct(-spin) *
          .01f;
      state.position += state.momentum * .01f;
      airborne |= state.position.coords[2] > .25f;
      if (driven) {
        if (state.momentum.Get2D().GetLength() < arrival)
          break;
      } else if (airborne && state.position.coords[2] <= .14f && state.momentum.coords[2] <= 0)
        break;
    }
    return (state.position - origin).Get2D().GetDotProduct(heading);
  };
  float low = 5.f, high = driven ? 42.f : 46.f, best = low, error = 1e9f;
  for (int n = 0; n < 11; n++) {
    const float mid = (low + high) * .5f, range = reach(mid),
                deviation = std::fabs(range - distance);
    // Ground bounces make range locally discontinuous at the native10ms step.
    // Keep the best measured sample instead of blindly returning the midpoint.
    if (deviation < error) {
      error = deviation;
      best = mid;
    }
    if (range < distance)
      low = mid;
    else
      high = mid;
  }
  return unit * best;
}
}
