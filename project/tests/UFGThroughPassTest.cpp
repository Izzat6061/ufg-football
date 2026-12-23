// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-12-23; see MODIFICATIONS.md and NOTICE-UFG.md.
// 2027.60 the through ball: into the space in front of the runner, both there at the same time.
#include "onthepitch/ballphysics.hpp"
#include "onthepitch/mobilethroughpass.hpp"
#include "base/log.hpp"
#include <cstdio>
#include <cstdlib>
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& message) {
  std::fprintf(stderr, "%s\n", message.c_str());
  std::abort();
}
}
using blunted::Vector3;
using ufg::MobilePassRunner;
void check(bool ok, const char* message) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}
MobilePassRunner runner(float x, float y, int id, float vx = 0, float vy = 0, bool keeper = false) {
  return {Vector3(x, y, 0), Vector3(vx, vy, 0), id, keeper};
}
int main() {
  const Vector3 origin(0), forward(1, 0, 0);
  std::vector<MobilePassRunner> opponents, team;
  const auto choose = [&](const Vector3& thumb, float charge = .15f, float stick = 1.f) {
    return ufg::SelectMobileThroughReceiver(origin, thumb, stick, charge, -1, team, opponents);
  };

  // The closed form is the ball of the game rolling on the grass.
  for (float wet : {0.f, 1.f})
    for (float speed : {9.f, 15.f, 22.f}) {
      BallPhysicsConfig physics;
      physics.wetness = wet;
      BallPhysicsState real{Vector3(0, 0, physics.ballRadius), Vector3(speed, 0, 0)};
      const ufg::RollingBall ball(speed, wet);
      for (int i = 0; i < 180; i++) {
        ApplyBallMotionForces(real, physics, .01f);
        real.position += real.momentum * .01f;
      }
      check(std::fabs(real.position.coords[0] - ball.Way(1.8f)) < .06f * ball.Way(1.8f),
            "RollingBall follows the ball physics within 6 %");
      check(std::fabs(ufg::RollingSpeedFor(ball.Way(1.8f), 1.8f, wet) - speed) < .05f,
            "the kick is found again from distance and time");
    }

  // A sprinting man and a standing one: both get it well in front, both arrive with it.
  for (float pace : {0.f, 3.f, 6.5f}) {
    const auto man = runner(16, 4, 1, pace, 0);
    const auto plan = ufg::PlanMobileThroughPass(origin, man, -1, .15f, opponents);
    const Vector3 lead = plan.target - man.position;
    check(lead.coords[0] > 3.f && lead.GetLength() < 11.f, "a tap: three to eleven metres on his way");
    const float his = ufg::RunnerTime(man.position, man.velocity, man.topSpeed, plan.target);
    check(his <= plan.duration + .02f && plan.duration - his < .8f, "he is there with the ball or a moment before it");
    check(ufg::RollingBall(plan.speed, 0).Speed(plan.duration) < 9.5f, "and he can take it");
    const auto held = ufg::PlanMobileThroughPass(origin, man, -1, 1.f, opponents);
    check((held.target - man.position).GetLength() > lead.GetLength() + 2.f, "the whole gauge sends him further");
  }
  // The other half of the pitch is the mirror image.
  const auto there = ufg::PlanMobileThroughPass(origin, runner(20, 3, 1, 5, 1), -1, .15f, opponents);
  const auto back = ufg::PlanMobileThroughPass(origin, runner(-20, -3, 1, -5, -1), 1, .15f, opponents);
  check((there.target + back.target).GetLength() < .01f, "both attack directions are symmetric");

  // A last line of four and a keeper: the ball goes in behind it, and the keeper does not get it.
  opponents = {runner(22, -14, 11), runner(22, -7, 12), runner(22, 7, 13), runner(22, 14, 14),
               runner(49, 0, 15, 0, 0, true)};
  const auto forwardMan = runner(20, 0, 1, 5, 0);
  const auto behind = ufg::PlanMobileThroughPass(origin, forwardMan, -1, .15f, opponents);
  check(behind.behindLine && behind.target.coords[0] > 22.5f, "between two defenders in behind the line");
  check(behind.laneRisk < .3f, "through the gap");
  check(ufg::MobileThroughMargin(behind.target, behind.duration, opponents, true) > .3f, "short of the keeper");

  // A defender in the way: around him, not into him.
  opponents = {runner(8, 0, 9)};
  const auto man = runner(16, 0, 1);
  const auto blocked = ufg::PlanMobileThroughPass(origin, man, -1, .15f, opponents);
  check(std::fabs(blocked.target.coords[1]) > .8f, "a blocked way bends the run");
  check(blocked.laneRisk < ufg::MobileThroughLaneRisk(origin, Vector3(23, 0, 0), 1.4f, opponents), "and is safer");
  opponents.clear();

  // Who gets it. A small error of the thumb changes nothing; one may point at the man or at the space.
  team = {runner(14, 2, 1), runner(12, 14, 2), runner(-8, 0, 3), runner(3, 0, 4, 0, 0, true)};
  for (int degrees = -6; degrees <= 6; ++degrees) {
    const float a = degrees * .01745329252f;
    check(choose(Vector3(std::cos(a), std::sin(a), 0)) == 0, "a small thumb error does not change the man");
  }
  check(choose(Vector3(12, 14, 0)) == 1 && choose(Vector3(20, 14, 0)) == 1, "at his feet or in front of him");
  team = {runner(12, 1, 1, 5, 0), runner(34, 0, 2, 5, 0)};
  check(choose(forward) == 0 && choose(forward, 1.f) == 1, "a tap: the near man, a held button: the far one");
  // The free man before the marked one, onside before offside.
  team = {runner(15, 0, 1), runner(15, 7, 2)};
  opponents = {runner(7, 0, 3)};
  check(choose(Vector3(1, .2f, 0)) == 1, "a clear way beats a defender on the route");
  team = {runner(28, 0, 1), runner(18, 6, 2)};
  opponents = {runner(22, -8, 5), runner(22, 12, 6), runner(50, 0, 7, 0, 0, true)};
  check(ufg::MobileThroughOffside(origin, team[0], -1, opponents) &&
            !ufg::MobileThroughOffside(origin, team[1], -1, opponents),
        "the offside line is the second-last opponent");
  check(choose(Vector3(1, .1f, 0)) == 1, "nobody is sent from an offside position when another is on");
  // Nobody in the cone: a wider one; only when everybody is behind him there is no through ball.
  opponents.clear();
  team = {runner(4, 14, 1)};
  check(choose(forward) == 0, "a wider look instead of a dead button");
  team = {runner(-10, 0, 1), runner(-6, 8, 2)};
  check(choose(forward) == -1, "everybody behind: the ordinary pass");
  team = {runner(12, 0, 9), runner(12, 0, 8)};
  check(choose(forward) == 1, "equal candidates resolve by stable player ID");

  const auto corner = ufg::PlanMobileThroughPass(Vector3(40, 28, 0), runner(47, 31, 1, 6, 5), -1, 1, opponents);
  check(corner.target.coords[0] <= ufg::ThroughPitchX && corner.target.coords[1] <= ufg::ThroughPitchY,
        "the ball stays on the pitch");

  // The run: a man level with the ball sprints on along its way instead of coming back to it.
  const ufg::RollingBall rolling(20.f, 0.f);
  const Vector3 meeting(23, 0, 0);
  const auto ballAt = [&](int ms) { return Vector3(rolling.Way(ms * .001f), 0, .11f); };
  const auto run = ufg::RunOntoTheBall(Vector3(12, 2, 0), Vector3(4, 0, 0), 7.6f, ballAt, meeting);
  check(run.active && run.direction.coords[0] > .7f && run.velocity > 7.f, "he runs on with the ball");
  Vector3 at(12, 2, 0), v(4, 0, 0);
  float met = 9.f, pace = 0.f;
  for (int ms = 0; ms < 2600; ms += 20) {
    const auto step = ufg::RunOntoTheBall(at, v, 7.6f, [&](int t) { return ballAt(ms + t); }, meeting);
    const Vector3 wish = step.active ? step.direction * step.velocity : v;
    v += (wish - v) * std::min(1.f, .02f / ufg::ThroughTau);
    at += v * .02f;
    const float d = (ballAt(ms + 20).Get2D() - at).GetLength();
    if (d < met) {
      met = d;
      pace = v.GetLength();
    }
    if (d < .7f)
      break;
  }
  check(met < .9f && pace > 6.f, "and meets it at a sprint");
  std::puts("PASS through ball: rolling ball, meeting in the space, last line, keeper, lane, choice of the man, run");
}
