// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#undef NDEBUG
#include "onthepitch/mobileadaptation.hpp"
#include "onthepitch/mobilestates.hpp"
#include "onthepitch/mobiledribble.hpp"
#include "base/log.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <array>
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& m) {
  std::fprintf(stderr, "%s\n", m.c_str());
  std::abort();
}
}
using namespace ufg;
int main() {
  for (float distance : {.65f, .8f, 1.f, 1.5f, 2.f, 2.5f, 3.f}) {
    const auto speed = MobileArrivalSpeed(distance, 6.f, 8.f);
    assert(speed >= .549f && speed <= 6.f);
    if (distance < 2.5f)
      assert(speed < 6.f);
    std::printf("arrival distance=%.2f speed=%.3f\n", distance, speed);
  }
  for (float distance : {.7f, 1.f, 2.f, 2.5f, 5.f}) {
    const auto meet = MobileMeetBallVelocity(Vector3(distance, 0, 0), Vector3(0, 0, .11f),
                                             Vector3(8, 0, 0), 8.f, 2.f);
    assert(meet.coords[0] < 0);
    if (distance < 1.f)
      assert(meet.GetLength() < 1.f);
  }
  MobileOneTouchBuffer input;
  assert(input.Arm(7, 100, 200, 3.f, true));
  assert(input.Valid(7, 0, 210, false, true));      // receiving control clears incoming-pass stamp
  assert(!input.Valid(7, 101, 210, false, false));  // opponent / lost ball
  assert(!input.Valid(8, 100, 210, true, true));
  assert(!input.Valid(7, 0, 1101, false, true));
  for (float dt : {.01f, .02f, .04f}) {
    Vector3 direction(1, 0, 0);
    float angle = 0;
    for (int n = 0; n < 20; n++) {
      auto next = MobileSteerToward(direction, Vector3(0, 1, 0), dt);
      assert(std::fabs(next.GetAngle2D(direction)) <= 260.f * 3.14159265f / 180.f * dt + .00001f);
      assert(next.GetAngle2D() >= angle - .0001f && next.GetAngle2D() <= 1.5709f);
      angle = next.GetAngle2D();
      direction = next;
    }
  }
  assert(std::fabs(MobileDribbleSpeed(1, .5f, 3, 4.8f) - 4.8f) < .001f);
  assert(MobileDribbleSpeed(1, -1, 3, 4.8f) <= 3.35f);
  auto forward = Vector3(0);
  for (int n = 0; n < 100; n++)
    forward = MobilePressVelocity(Vector3(0), Vector3(4, 0, 0), Vector3(0), forward, 8.f, .01f);
  assert(forward.coords[0] > 7.99f && forward.GetLength() <= 8.001f);
  auto turn =
      MobilePressVelocity(Vector3(0), Vector3(4, 0, 0), Vector3(0), Vector3(-6, 0, 0), 8.f, .01f);
  assert(turn.coords[0] >= 0);
  ContainmentInput c;
  c.carrier = Vector3(0);
  c.player = Vector3(1.4f, 0, 0);
  c.ownGoal = Vector3(52.5f, 0, 0);
  c.laneDirection = Vector3(1, 0, 0);
  c.standOff = 1.4f;
  assert(MobileContainmentVelocity(c).GetLength() < .001f);
  for (unsigned nativePeriod : {20u, 40u, 80u, 300u}) {
    std::array<MobileTacticCache, 22> caches;
    std::array<bool, 22> ready{};
    int original = 0, updated = 0;
    for (unsigned t = 10; t <= 6000; t += 10)
      for (unsigned id = 0; id < 22; id++) {
        auto& cache = caches[id];
        ready[id] = ready[id] || cache.Due(t, id);
        cache.Step(t);
        if (t % nativePeriod == 0) {
          original++;
          if (ready[id] || !cache.valid) {
            cache.Store(t, Vector3(float(id % 3), float(id % 2), 0));
            ready[id] = false;
            updated++;
          }
        }
      }
    assert(updated <= original);
    if (nativePeriod == 20)
      assert(updated < original * .45f);
    std::printf("tactics requestPeriod=%u ms native=%d cached=%d\n", nativePeriod, original,
                updated);
  }
  MobileTacticCache smooth;
  smooth.Store(10, Vector3(2, 0, 0));
  smooth.Step(10);
  smooth.Store(70, Vector3(0, 2, 0));
  auto v = smooth.Step(80);
  assert(v.coords[0] > 0 && v.coords[1] > 0);
  smooth.Clear();
  assert(!smooth.valid);
  std::puts(
      "PASS V19 arrival braking, 3m own/incoming buffer lifecycle, 260deg/s bounded steering, <=60deg no artificial brake, full-speed forward press, 1.4m matchup, phased demand-driven tactical cache");
}
