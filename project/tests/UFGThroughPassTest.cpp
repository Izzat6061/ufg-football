// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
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
  std::vector<MobilePassRunner> opponents;
  std::vector<MobilePassRunner> team = {runner(12, 2, 1), runner(32, 0, 2), runner(-8, 0, 3),
                                        runner(3, 0, 4, 0, 0, true)};
  auto choose = [&](float charge, float stick = 1.f) {
    return ufg::SelectMobileThroughReceiver(origin, forward, stick, charge, -1, team, opponents);
  };
  check(choose(.15f) == 0, "tap chooses nearby intended runner despite thumb angle error");
  check(choose(1.f) == 1, "hold chooses farther runner in same cone");
  check(std::fabs(7.5f + 25.5f * ufg::MobileThroughRange(.15f, 1.f) - 9.54f) < .001f,
        "full running stick tap still targets 9.54m");
  team = {runner(9, 1, 1, 7, 0), runner(25, 0, 2, 7, 0)};
  check(choose(.15f) == 0 && choose(1.f) == 1,
        "near 9m runner for tap, farther 25m runner for hold");
  auto closeLead = ufg::PlanMobileThroughPass(origin, team[0], -1, .15f, opponents);
  check((closeLead.target - team[0].position).GetLength() <=
            team[0].position.GetLength() * .36f + .001f,
        "near runner lead respects distance-based cap");
  team = {runner(12, 2, 1), runner(32, 0, 2), runner(-8, 0, 3), runner(3, 0, 4, 0, 0, true)};
  check(ufg::MobileThroughRange(.15f, .2f) < ufg::MobileThroughRange(.15f, 1.f),
        "stick magnitude controls range without replacing hold");
  for (int degrees = -6; degrees <= 6; ++degrees) {
    float a = degrees * .01745329252f;
    check(ufg::SelectMobileThroughReceiver(origin, Vector3(std::cos(a), std::sin(a), 0), 1, .15f,
                                           -1, team, opponents) == 0,
          "small thumb error does not change receiver");
  }
  team = {runner(10, 0, 7), runner(11, 2, 8)};
  opponents = {runner(10, .3f, 9)};
  check(choose(.15f) == 1, "marked receiver within one metre loses to open nearby runner");
  team = {runner(15, 0, 1), runner(15, 9, 2)};
  opponents = {runner(7, 0, 3)};
  if (choose(.15f) != 1)
    for (const auto& r : team) {
      const auto p = ufg::PlanMobileThroughPass(origin, r, -1, .15f, opponents);
      float d = r.position.GetLength();
      std::fprintf(stderr, "receiver %d distance %.3f lane risk %.3f score %.3f\n", r.id, d,
                   p.laneRisk,
                   ufg::MobileThroughScore(r.position.coords[0] / d, d, .15f, 1, p.spaceSafety,
                                           p.laneRisk, 6));
    }
  check(choose(.15f) == 1, "clear lane beats defender directly on route");
  team = {runner(-10, 0, 1), runner(10, 20, 2)};
  opponents.clear();
  check(choose(.15f) == -1,
        "no receiver in cone retains ball; never snaps backwards or across pitch");
  team = {runner(12, 0, 9), runner(12, 0, 8)};
  check(choose(.15f) == 1, "equal candidates resolve by stable player ID");
  auto moving = runner(20, 3, 1, 5, 1);
  auto plan = ufg::PlanMobileThroughPass(origin, moving, -1, .15f, opponents);
  check(plan.target.coords[0] > moving.position.coords[0] + 2 &&
            plan.target.coords[1] > moving.position.coords[1],
        "lead follows actual receiver velocity, not feet");
  auto reverse = ufg::PlanMobileThroughPass(origin, runner(-20, -3, 1, -5, -1), 1, .15f, opponents);
  check((plan.target + reverse.target).GetLength() < .001f, "both attack directions are symmetric");
  auto stationary = runner(16, 0, 1);
  auto open = ufg::PlanMobileThroughPass(origin, stationary, -1, .15f, opponents);
  // 2027.45: a standing receiver gets the ball into space in front of him (towards goal), not
  // at his feet.
  check(open.target.coords[0] > stationary.position.coords[0] + 2.f &&
            open.target.coords[0] <= stationary.position.coords[0] + 16.f * .36f + .001f,
        "through ball to a standing receiver goes 2+ m into space ahead, within the cap");
  opponents = {runner(8, 0, 9)};
  auto blocked = ufg::PlanMobileThroughPass(origin, stationary, -1, .15f, opponents);
  check(std::fabs(blocked.target.coords[1]) > .5f && std::fabs(blocked.target.coords[1]) <= 1.8f,
        "blocked route adjusts bounded lateral lead, not teleporting receiver");
  check(
      blocked.laneRisk < ufg::MobileThroughLaneRisk(origin, open.target, open.duration, opponents),
      "lateral adjustment actually lowers interception risk");
  opponents = {runner(6, 5, 1, 0, -8.3333f)};
  check(ufg::MobileThroughLaneRisk(origin, Vector3(12, 0, 0), 1.2f, opponents) > 0,
        "moving defender future position affects route");
  opponents.clear();
  plan = ufg::PlanMobileThroughPass(Vector3(45, 30, 0), runner(51, 32, 1, 8, 8), -1, 1, opponents);
  check(plan.target.coords[0] <= 51.5f && plan.target.coords[1] <= 33,
        "lead remains within touchlines");
  std::puts(
      "PASS mobile through selection: 35..45-degree cone, tap/hold and analog range, stable aim, marking, predicted interception, bounded lead and both halves");
}
