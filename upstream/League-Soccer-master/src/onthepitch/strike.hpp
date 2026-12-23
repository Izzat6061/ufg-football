// UFG_MODIFIED_NOTICE: Shots placed on the goal for UFG Football Android, 2026-12-22.
#pragma once
#include <algorithm>
#include <cmath>
#include "base/math/vector3.hpp"
namespace ufg {
// 2027.60: where a goalkeeper thinks a bending ball will be. He sees it leave the foot and reads its
// line; how far it will still turn he learns only on the way. `now` and `soon` are the ball now and
// 10 ms later, `later` is where it really comes. He knew the whole curve the moment it was struck,
// so a curled shot, slower than a driven one, was the easier one to save.
inline blunted::Vector3 KeeperReadsBend(const blunted::Vector3& now, const blunted::Vector3& soon,
                                        const blunted::Vector3& later, float reaction) {
  const blunted::Vector3 line = (soon - now).Get2D();
  if (line.GetLength() < .13f)  // below 13 m/s he has time to look
    return later;
  const blunted::Vector3 way = line.GetNormalized(blunted::Vector3(1, 0, 0));
  const blunted::Vector3 travel = (later - now).Get2D();
  const blunted::Vector3 bend = travel - way * travel.GetDotProduct(way);
  return later - bend * (.74f - .42f * std::clamp(reaction, 0.f, 1.f));
}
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
  // 2027.60: the foot and the bend. The inside of the right foot bends the ball to his left, of the
  // left foot to his right; asked for the other side he takes the outside of the foot, which only
  // few can do well. `bend`: -1 to his left, 1 to his right, 0 as it comes off this foot.
  bool rightFoot = true;
  bool ownFoot = true;    // not his weaker one
  float bend = 0.f;
  float curl = .6f;       // 0 .. 1 how much of it he is asked for
  float aimY = 0.f;       // where the direction asked for crosses the goal line
  float errorY = 0.f, errorZ = 0.f;  // about -1 .. 1, bell-shaped
  float pace = 0.f, swerve = 0.f;    // 2027.62: the same; no two kicks of a man are alike
};
struct Strike {
  float speed = 0.f;  // m/s
  float y = 0.f, z = 0.f;
  float topspin = 0.f, curl = 0.f;  // rad/s; a positive curl bends the ball to his left
};
inline bool OutsideOfTheFoot(const StrikeInput& in) {
  return in.bend != 0.f && (in.bend < 0.f) != in.rightFoot;
}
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
// 2027.62 Where on the goal line (y, m) a shot goes. A thumb that points at the goal used to mean the
// one corner away from the keeper, always at the same height of the same post: every shot went the
// same way. Now he looks at both: the room beside the keeper as the ball sees it, the far post a
// little rather than the near one, and the way he is running; sometimes he takes the other one. A
// thumb to a side decides itself, the further it is pushed the nearer to the post.
struct CornerInput {
  float ballY = 0.f, distance = 18.f;  // m, along the pitch to the goal line
  bool keeper = false;
  float keeperY = 0.f, keeperOut = 0.f;  // how far he has come off his line
  float stick = 0.f;  // -1 .. 1, to the right end (+y) positive; 0 straight at the goal
  float runY = 0.f;   // his run across, m/s
  float finishing = .7f;
  float half = 3.66f;
  unsigned seed = 0;
  int settled = 0;    // the side he has chosen when he began to swing: he keeps to it
};
inline float SeedShare(unsigned seed, unsigned what) {  // 0 .. 1, the same for the same kick
  unsigned h = seed * 2654435761u + what * 40503u + 0x9e3779b9u;
  h ^= h >> 15;
  h *= 2246822519u;
  h ^= h >> 13;
  h *= 3266489917u;
  h ^= h >> 16;
  return float(h & 0xffffffu) / 16777216.f;
}
inline float AimOnGoalLine(const CornerInput& in) {
  const float shy = .16f * (1.f - std::clamp(in.finishing, 0.f, 1.f));  // he stays off the post
  const float aside = std::fabs(in.stick);
  if (aside >= .22f) {
    const float far = std::clamp((aside - .22f) / .58f, 0.f, 1.f);
    const float share = .50f + (.40f - shy) * far + .05f * (SeedShare(in.seed, 3) * 2.f - 1.f);
    return std::copysign(in.half * share, in.stick);
  }
  int side = in.settled;
  if (!side) {
    // The keeper as the ball sees him, thrown onto the goal line.
    float shade = 0.f;
    if (in.keeper) {
      const float left = std::max(1.f, in.distance - std::clamp(in.keeperOut, 0.f, in.distance - 1.f));
      shade = in.ballY + (in.keeperY - in.ballY) * in.distance / left;
    }
    float room[2];
    for (int i = 0; i < 2; i++) {
      const float way = i ? 1.f : -1.f;
      const float gap = std::max(.25f, in.half - way * std::clamp(shade, -in.half, in.half));
      const bool farPost = std::fabs(in.ballY) > 2.f && way * in.ballY < 0.f;
      room[i] = gap * gap * (farPost ? 1.35f : 1.f) * (1.f + .10f * std::clamp(way * in.runY, -4.f, 4.f));
    }
    if (aside > .06f)
      room[in.stick > 0.f] *= 2.2f;
    side = SeedShare(in.seed, 1) * (room[0] + room[1]) < room[0] ? -1 : 1;
  }
  const float share = .64f + (.26f - shy) * SeedShare(in.seed, 2);
  return float(side) * in.half * share;
}
inline float StrikeSpread(const StrikeInput& in) {
  const float skill = std::clamp(in.cannon ? .4f * in.finishing + .6f * in.shotPower : in.finishing, 0.f, 1.f);
  return (.44f + 1.15f * (1.f - skill)) * std::pow(std::max(in.distance, 6.f) / 18.f, .9f) *
         (1.f + .55f * in.pressure) * (1.6f - .6f * in.clean) * (in.finesse ? .6f : 1.f) *
         (in.ownFoot ? 1.f : 1.3f) * (in.finesse && OutsideOfTheFoot(in) ? 1.35f : 1.f);
}
inline Strike PlanStrike(const StrikeInput& in) {
  Strike out;
  const float hold = std::clamp(in.hold, 0.f, 1.f);
  // 2027.62 (owner: "all shots fly the same, like cannons"): everything between a tap and the whole
  // gauge left the foot at 100 to 120 km/h. A tap is now a ball placed with the inside of the foot,
  // 63 km/h from ten metres and 87 from twenty-six, half the gauge a firm shot of about 100, the
  // whole gauge the hardest he has.
  const float top = 30.f + 6.5f * std::clamp(in.shotPower, 0.f, 1.f);
  const float low = 17.5f + .42f * std::clamp(in.distance - 10.f, 0.f, 16.f);
  out.speed = (low + (top - low) * std::pow(hold, .9f)) * (.84f + .16f * in.clean) *
              (1.f + .05f * std::clamp(in.pace, -1.4f, 1.4f));
  if (in.finesse)
    out.speed = std::min(out.speed * .9f, 28.5f);
  if (!in.ownFoot)
    out.speed *= .95f;
  const float left = in.rightFoot ? 1.f : -1.f;  // the way the inside of this foot turns the ball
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
    out.curl = 6.f * left;
    return out;
  }
  float aimY = in.aimY;
  // A curled ball is played for the inside of the post, further from the keeper than a driven one.
  if (in.finesse && std::fabs(aimY) > 1.2f && std::fabs(aimY) < 3.45f)
    aimY = std::copysign(std::min(3.45f, std::fabs(aimY) + .35f * std::clamp(in.finishing, 0.f, 1.f)), aimY);
  // The softer the kick, the surer the foot; everything he has costs him the corner.
  out.y = aimY + in.errorY * spread * (.78f + .62f * hold * hold);
  const float height = in.finesse ? .9f + .9f * hold : .32f + 1.78f * std::pow(hold, 1.35f);
  out.z = std::max(.13f, height + in.errorZ * spread * (.30f + .75f * hold * hold));
  out.topspin = -5.f + 27.f * hold * hold;
  // The inside of the foot turns the ball, the laces do not: a hard ball swerves a little to either
  // side instead, as it leaves the foot.
  const float laces = std::clamp((hold - .25f) / .45f, 0.f, 1.f);
  out.curl = (30.f - 25.f * laces) * left + 13.f * laces * std::clamp(in.swerve, -1.4f, 1.4f);
  if (in.finesse) {
    // Six to ten turns a second: from twenty metres the ball starts a metre or two outside the post.
    const bool outside = OutsideOfTheFoot(in);
    out.curl = (34.f + 16.f * std::clamp(in.finishing, 0.f, 1.f) + 14.f * std::clamp(in.curl, 0.f, 1.f)) *
               (outside ? -.72f : 1.f) * left;
  }
  return out;
}
}  // namespace ufg
