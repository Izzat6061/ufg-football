// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
// Legacy helper regression for pass/cross/clearance and archived shot planning.
// Live Android shots use GetShotVector; verify_finish_behavior.js exercises that exact path.
#include "onthepitch/mobilevectors.hpp"
#include "base/log.hpp"
#include "onthepitch/mobiledribble.hpp"
#include "onthepitch/mobilepassinput.hpp"
#include <cstdio>
#include <cstdlib>
#undef main
using blunted::Vector3;
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& text) {
  std::fprintf(stderr, "%s\n", text.c_str());
}
}
static void check(bool ok, const char* why) {
  if (!ok) {
    std::fprintf(stderr, "FAIL %s\n", why);
    std::exit(1);
  }
}
static bool finite(const Vector3& v) {
  return std::isfinite(v.coords[0]) && std::isfinite(v.coords[1]) && std::isfinite(v.coords[2]);
}
static Vector3 goalPoint(Vector3 p, Vector3 v, float x, Vector3 spin = Vector3(0)) {
  BallPhysicsConfig config;
  for (int i = 0; i < 500; i++) {
    const Vector3 prev = p;
    BallPhysicsState s{p, v};
    ApplyBallMotionForces(s, config, .01f);
    float amount =
        std::pow(std::sin(ufg::Saturate(s.momentum.GetLength() / 70.f) * 3.14159265f * .94f), 2.6f);
    v = s.momentum +
        (s.momentum.GetNormalized(Vector3(0)) * (amount * 30.f)).GetCrossProduct(-spin) * .01f;
    p = s.position + v * .01f;
    if ((prev.coords[0] - x) * (p.coords[0] - x) <= 0) {
      float t = (x - prev.coords[0]) / (p.coords[0] - prev.coords[0]);
      return prev + (p - prev) * t;
    }
  }
  return Vector3(999);
}
int main() {
  BallPhysicsConfig passPhysics;
  for (bool loft : {false, true})
    for (float distance : {10.f, 20.f, 30.f, 40.f, 50.f}) {
      const float power = std::pow(distance / 60.f, 1.4f) * (loft ? 1.15f : 1.8f);
      Vector3 direction = Vector3(1, 0, loft ? .45f - distance / 60.f * .15f : .11f)
                              .GetNormalized(Vector3(1, 0, 0));
      const float adjusted = ufg::MobilePassInputPower(distance, direction, power, passPhysics);
      const float oldReach = ufg::MobilePassReach(36 * (power + .3f), direction, passPhysics);
      const float reach = ufg::MobilePassReach(36 * (adjusted + .3f), direction, passPhysics);
      check(adjusted <= power && adjusted >= 0,
            "mobile pass calibration never amplifies native PC power");
      std::printf("mobile %s %.0fm: input %.3f -> %.3f, reach %.1f -> %.1fm\n",
                  loft ? "loft" : "ground", distance, power, adjusted, oldReach, reach);
      if (oldReach > distance + 1 && adjusted > .0101f)
        check(std::fabs(reach - distance) < .6f,
              "calibrated pass fits intended receiver range with existing forces");
      // Keep the original contact's 36*(power+.3) minimum; do not rewrite the
      // engine merely to force an unreachable very-short loft prediction.
    }
  for (int degrees = -180; degrees <= 180; degrees += 5) {
    const Vector3 stick = Vector3(1, 0, 0).GetRotated2D(degrees * 3.14159265f / 180.f);
    const auto direction = ufg::MobileDribbleHeading(stick, Vector3(1, 0, 0), .6f);
    check(direction.GetDotProduct(stick) > .99999f,
          "close-control heading follows every thumb angle, including reversals");
    const auto collect = ufg::MobileDribbleHeading(stick, Vector3(1, 0, 0), 1.65f);
    check(collect.coords[0] > .9999f, "genuine loose ball retains collection assistance");
  }
  check(ufg::MobileDribbleSpeed(.3f, 1, 3, 4.8f) < ufg::MobileDribbleSpeed(.6f, 1, 3, 4.8f),
        "small thumb travel retains fine dribble speed");
  check(std::fabs(ufg::MobileDribbleSpeed(1, 1, 3, 4.8f) - 4.8f) < .001f,
        "straight running speed not reduced");
  check(ufg::MobileDribbleSpeed(1, -1, 3, 4.8f) <= 3.35f,
        "sharp cut requests tighter dribble instead of wide running arc");
  for (int side : {-1, 1}) {
    Vector3 origin(30.f * -side, 8, .11f), goal(55.f * -side, 0, .11f),
        face = (goal - origin).GetNormalized(Vector3(-side, 0, 0));
    for (int degree = 0; degree < 360; degree += 10) {
      float a = degree * 3.14159265f / 180;
      auto plan = ufg::PlanMobileShot(origin, Vector3(std::cos(a), std::sin(a), 0), face, 2, side,
                                      goal.coords[0], 3.7f, .5f, 1234);
      check(plan.penalty == 0 && std::fabs(plan.target.coords[1]) <= 3.31f,
            "all stick directions project between posts when balanced");
      check(plan.aim >= -1 && plan.aim <= 1, "aim bounded -1..1");
    }
    auto centre = ufg::PlanMobileShot(origin, Vector3(-side, 0, 0), face, 0, side, goal.coords[0],
                                      3.7f, .5f, 12);
    check(std::fabs(centre.target.coords[1]) < .001f, "forward/back stick does not aim out");
    check(ufg::MobileGoalAim(ufg::GoalRight(side) * .2f, side) <
              ufg::MobileGoalAim(ufg::GoalRight(side) * .8f, side),
          "analog aim preserved");
    BallPhysicsConfig physics;
    Vector3 velocity = ufg::MobileShotVelocity(origin, centre, 38, physics),
            cross = goalPoint(origin, velocity, goal.coords[0]);
    std::printf("shot side %d goal %.2f %.2f %.2f speed %.2f\n", side, cross.coords[0],
                cross.coords[1], cross.coords[2], velocity.GetLength());
    check(finite(velocity) && velocity.coords[0] * -side > 0, "shot moves toward opponent");
    check(std::fabs(cross.coords[1]) < 3.7f && cross.coords[2] > .11f && cross.coords[2] < 2.5f,
          "balanced free-flight shot reaches goal mouth with unchanged forces");
    blunted::Quaternion initial;
    initial.Set(0, 0, 0, 1);
    const Vector3 spin = ufg::ProjectedKickSpin(initial, Vector3(20, -20, 14), .7f);
    velocity = ufg::MobileShotVelocity(origin, centre, 38, physics, spin);
    cross = goalPoint(origin, velocity, goal.coords[0], spin);
    std::printf("spin compensated goal %.2f %.2f %.2f\n", cross.coords[0], cross.coords[1],
                cross.coords[2]);
    check(std::fabs(cross.coords[1]) < 3.7f && cross.coords[2] > .11f && cross.coords[2] < 2.5f,
          "existing spin compensated in velocity, no spin/physics changes");
    int wide = 0;
    for (unsigned seed = 1; seed < 300; seed++) {
      auto bad =
          ufg::PlanMobileShot(origin, Vector3(0), -face, 8, side, goal.coords[0], 3.7f, .5f, seed);
      if (std::fabs(bad.target.coords[1]) > 3.7f)
        wide++;
      check(bad.powerScale < centre.powerScale && bad.penalty > .9f,
            "back-to-goal/sprint cuts power");
    }
    check(wide > 80, "bad body angle can miss outside posts");
    check(ufg::StrikePenalty(face, goal - origin, 8) > .5f,
          "sprint penalty even while facing goal");
    const auto c1 = ufg::MobileClearanceVelocity(face, Vector3(0, 1, 0), side, .5f),
               c2 = ufg::MobileClearanceVelocity(face, Vector3(0, -1, 0), side, .5f);
    check(c1.coords[0] * -side > 0 && c1.coords[2] >= 12 && c1.Get2D().GetLength() >= 32,
          "powerful upward clearance");
    check((c1 - c2).GetLength() < 4, "clearance weakly depends on stick");
    check(ufg::MobileOwnHalf(10.f * side, side) && !ufg::MobileOwnHalf(-10.f * side, side),
          "half classification mirrored after side change");
    Vector3 target =
        ufg::MobileCrossTarget(Vector3(48.f * -side, -7, 0), Vector3(0, 2, 0), side, 55);
    Vector3 from(28.f * -side, 26, .11f);
    float duration = 1.8f;
    auto lob = ufg::MobileFlightVelocity(from, target, duration, physics),
         land = ufg::MobileFlightPoint(from, lob, duration, physics);
    check((land - target).GetLength() < .5f && lob.coords[2] > 3,
          "soft cross reaches moving receiver's box area");
    check(55 - target.coords[0] * -side >= 3.5f && 55 - target.coords[0] * -side <= 7.5f &&
              std::fabs(target.coords[1]) <= 8.5f,
          "cross bounded to keeper area");
    check(ufg::MobileCrossScore(from, Vector3(48.f * -side, -7, 0), side, 55, true) <
              ufg::MobileCrossScore(from, Vector3(48.f * -side, 22, 0), side, 55, false),
          "prefer central/far-post forward over nearby wide teammate");
  }
  ufg::ContainmentInput c;
  c.carrier = Vector3(0);
  c.player = Vector3(-9, 0, 0);
  c.ownGoal = Vector3(-55, 0, 0);
  c.laneDirection = Vector3(-1, 0, 0);
  c.previous = Vector3(8, 0, 0);
  c.velocity = c.previous;
  float closest = 100;
  for (int tick = 0; tick < 1400; tick++) {
    c.carrierVelocity = tick < 700 ? Vector3(0, 2, 0) : Vector3(0);
    if (tick == 700)
      c.carrierVelocity = Vector3(0);
    auto v = ufg::MobileContainmentVelocity(c);
    check(finite(v) && v.GetLength() <= 8.01f, "bounded containment velocity");
    c.carrier += c.carrierVelocity * .01f;
    c.player += v * .01f;
    c.previous = v;
    c.velocity = v;
    closest = std::min(closest, (c.player - c.carrier).GetLength());
  }
  float gap = (c.player - c.carrier).GetLength();
  std::printf("contain gap %.3f closest %.3f speed %.3f\n", gap, closest, c.previous.GetLength());
  check(gap >= 1.5f && gap <= 2.f && closest > 1.45f,
        "containment settles at 1.5..2m without overshooting");
  check(c.previous.GetLength() < .2f, "stopped carrier is not sprinted through");
  c.player = Vector3(1.75f, 0, 0);
  c.carrier = Vector3(0);
  c.previous = Vector3(0);
  c.velocity = Vector3(0);
  for (int t = 0; t < 1000; t++) {
    auto v = ufg::MobileContainmentVelocity(c);
    c.player += v * .01f;
    c.previous = v;
    c.velocity = v;
    check(c.player.GetLength() > 1.45f, "orbit does not run through carrier");
  }
  check(c.player.coords[0] < -1.4f, "defender recovers goal side from wrong side");
  {
    // 2027.45: a dribbler running at our goal at 6.5 m/s with the match-up defender 12 m behind
    // him: the defender closes in at a sprint (maxSpeed 8.3) instead of jogging (5.5).
    ufg::ContainmentInput r;
    r.ownGoal = Vector3(-55, 0, 0);
    r.laneDirection = Vector3(-1, 0, 0);
    r.carrier = Vector3(0, 0, 0);
    r.carrierVelocity = Vector3(-6.5f, 0, 0);
    r.player = Vector3(12, 3, 0);
    r.maxSpeed = 8.3f;
    r.approachSpeed = 5.5f;
    for (int tick = 0; tick < 400; tick++) {
      auto v = ufg::MobileContainmentVelocity(r);
      r.carrier += r.carrierVelocity * .01f;
      r.player += v * .01f;
      r.previous = v;
      r.velocity = v;
    }
    const float chase = (r.player - r.carrier).GetLength();
    std::printf("match-up chase: gap after 4 s %.2f m (start 12.4)\n", chase);
    check(chase < 10.5f, "match-up defender gains on a 6.5 m/s dribbler (was: fell 18 m behind)");
  }
  check(ufg::KickNoise(123) == ufg::KickNoise(123) && ufg::KickNoise(123) != ufg::KickNoise(124),
        "procedural spread stable per kick, not per frame");
  std::puts(
      "PASS goal projection, body/sprint spread/power, existing-force trajectories, mirrored zone clearance/cross and 1.75m containment");
}
