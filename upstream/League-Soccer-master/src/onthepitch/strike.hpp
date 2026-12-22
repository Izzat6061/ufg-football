// UFG_MODIFIED_NOTICE: Shots placed on the goal for UFG Football Android, 2026-12-22.
#pragma once
#include <algorithm>
#include <cmath>
namespace ufg {
// 2027.55 How a shot is struck. Before, a shot was a direction and a power of 160 to 190 km/h
// whatever the button did. Now the hold of the button is what it is on a pad: a tap places the
// ball low, a longer hold drives it hard and rising, the whole gauge may go over the bar. The
// point in the goal is chosen first (y, z in metres on the goal line) and the launch is solved with
// the ball's own physics (Humanoid::PlaceShot), so the ball goes where the thumb has aimed - plus
// the error of this player, from this distance, in this position.
struct StrikeInput {
  float hold = .5f;       // 0 a tap .. 1 the whole gauge
  float distance = 18.f;  // to the goal, m
  float finishing = .7f, shotPower = .7f;
  float clean = 1.f;      // 0 off balance, sideways .. 1 a clean strike
  float pressure = 0.f;   // 0 free .. 1 an opponent in his back
  bool finesse = false;
  bool cannon = false;    // 2027.56: hold is then the charge of the cannon
  float aimY = 0.f;       // where the direction asked for crosses the goal line
  float errorY = 0.f, errorZ = 0.f;  // about -1 .. 1, bell-shaped
};
struct Strike {
  float speed = 0.f;  // m/s
  float y = 0.f, z = 0.f;
  float topspin = 0.f, curl = 0.f;  // Ball::SetRotation units; the curl has no sign yet
};
// MobileShotPower (mobilecontrol.hpp) the other way round.
inline float HoldFromPower(float desiredPower) {
  return std::pow(std::clamp((desiredPower - .62f) / .36f, 0.f, 1.f), 1.f / .52f);
}
// 2027.56 the cannon: the button pulled to the side. A full swing and everything he has: 112 to 140
// km/h, on a flat line that dips late. It is not a safer shot - it needs time (the whole back-swing
// is played), and it goes where he aims only from the feet of somebody who can strike a ball.
constexpr float CannonRange = 48.f;  // m; further out it is a clearance
inline float CannonPower(float charge) { return .90f + .10f * std::clamp(charge, 0.f, 1.f); }
inline float ChargeFromCannon(float power) { return std::clamp((power - .90f) / .10f, 0.f, 1.f); }
inline float StrikeSpread(const StrikeInput& in) {
  const float skill = std::clamp(in.cannon ? .4f * in.finishing + .6f * in.shotPower : in.finishing, 0.f, 1.f);
  return (.44f + 1.15f * (1.f - skill)) * std::pow(std::max(in.distance, 6.f) / 18.f, .9f) *
         (1.f + .55f * in.pressure) * (1.6f - .6f * in.clean) * (in.finesse ? .7f : 1.f);
}
inline Strike PlanStrike(const StrikeInput& in) {
  Strike out;
  const float hold = std::clamp(in.hold, 0.f, 1.f);
  const float top = 31.f + 5.5f * std::clamp(in.shotPower, 0.f, 1.f);
  out.speed = (23.5f + (top - 23.5f) * std::pow(hold, .75f)) * (.84f + .16f * in.clean);
  // From far out even a placed ball needs pace; from close range nobody needs a rocket.
  out.speed += 2.f * std::clamp((in.distance - 18.f) / 10.f, 0.f, 1.f) * (1.f - hold);
  if (in.finesse)
    out.speed = std::min(out.speed * .86f, 27.f);
  const float spread = StrikeSpread(in);
  if (in.cannon) {
    out.speed = (28.f + 5.f * hold + 6.f * std::clamp(in.shotPower, 0.f, 1.f)) * (.82f + .18f * in.clean);
    // Every metre further out costs more than with a placed ball.
    const float far = 1.f + .035f * std::max(0.f, in.distance - 18.f);
    out.y = in.aimY + in.errorY * spread * 1.12f * far;
    // Under the bar when he is charged, chest high when he is not; a low one from close by.
    const float height = (.95f + .95f * hold) * std::clamp(in.distance / 16.f, .55f, 1.f);
    out.z = std::max(.2f, height + in.errorZ * spread * .85f * far);
    out.topspin = 16.f + 14.f * hold;
    out.curl = 6.f;
    return out;
  }
  out.y = in.aimY + in.errorY * spread * (1.f + .35f * hold * hold);
  const float height = in.finesse ? .9f + .9f * hold : .32f + 1.78f * std::pow(hold, 1.35f);
  out.z = std::max(.13f, height + in.errorZ * spread * (.30f + .75f * hold * hold));
  out.topspin = -5.f + 27.f * hold * hold;
  out.curl = in.finesse ? 42.f : 16.f - 9.f * hold;
  return out;
}
}  // namespace ufg
