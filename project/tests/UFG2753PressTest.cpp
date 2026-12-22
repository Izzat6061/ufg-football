// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-21; see MODIFICATIONS.md and NOTICE-UFG.md.
// 2027.53 pressing: the stick always decides (onthepitch/mobilepowerplay.hpp).
#undef NDEBUG
#include "onthepitch/mobilepowerplay.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
using blunted::Vector3;
namespace {
constexpr float kDeg = 3.14159265f / 180.f, kWalk = 3.5f, kTop = 8.f;
const Vector3 kSelf(0, 0, 0), kFacing(0, 1, 0), kGoal(-55, 0, 0);
Vector3 Dir(float degrees, float length = 1.f) {
  return Vector3(std::cos(degrees * kDeg) * length, std::sin(degrees * kDeg) * length, 0);
}
float Off(const Vector3& a, const Vector3& b) {
  return std::fabs(ufg::PressStickAngle(a, b)) / kDeg;
}
ufg::MobilePressMove Press(const Vector3& stick, bool sprint,
                           const std::vector<ufg::MobilePressOpponent>& men) {
  return ufg::ResolveMobilePressMovement(kSelf, kFacing, stick, sprint, kGoal, men.data(),
                                         men.size(), kWalk, kTop);
}
}  // namespace
int main() {
  // The carrier stands 8 m away in +x, standing still; his goal side is -x, so aim = +x exactly.
  const ufg::MobilePressOpponent carrier{Vector3(8, 0, 0), Vector3(0), true};

  // Stick released: the classic automatic press.
  for (float dead : {0.f, .03f, .05f}) {
    const auto move = Press(Dir(120, dead), false, {carrier});
    assert(move.target == 0 && move.magnet == 1.f && Off(move.direction, Dir(0)) < .1f);
    assert(move.velocity > kWalk && move.velocity <= kTop);
  }
  assert(Off(ufg::DirectPressDirection(Vector3(3, 0, 0), Vector3(0)), Dir(0)) < .1f);

  // Pointing within 20 degrees: he is guided onto the man.
  for (float a : {-20.f, -12.f, -5.f, 0.f, 5.f, 12.f, 20.f}) {
    const auto move = Press(Dir(a), false, {carrier});
    assert(move.target == 0 && move.magnet > .97f && Off(move.direction, Dir(0)) < .6f);
    assert(Off(ufg::DirectPressDirection(Vector3(3, 0, 0), Dir(a)), Dir(0)) < .6f);
  }
  // From 45 degrees on: the stick alone, not one hundredth of a degree of pull.
  for (float a : {45.f, 60.f, 90.f, 135.f, 180.f, -60.f, -90.f, -135.f}) {
    const auto move = Press(Dir(a), false, {carrier});
    const Vector3 stick = Dir(a).GetNormalized(kFacing);
    assert(move.target == -1 && move.magnet == 0.f);
    assert(move.direction.coords[0] == stick.coords[0] && move.direction.coords[1] == stick.coords[1]);
    const Vector3 close = ufg::DirectPressDirection(Vector3(3, 0, 0), Dir(a));
    assert(close.coords[0] == stick.coords[0] && close.coords[1] == stick.coords[1]);
  }
  // Another man in the cone is preferred to the carrier outside it.
  {
    const ufg::MobilePressOpponent other{Dir(90, 7), Vector3(0), false};
    const auto move = Press(Dir(84), false, {carrier, other});
    assert(move.target == 1 && Off(move.direction, Dir(90)) < 1.f);
    // Both in the cone: the carrier, unless the stick clearly means the other one.
    const ufg::MobilePressOpponent beside{Dir(30, 8), Vector3(0), false};
    assert(Press(Dir(13), false, {carrier, beside}).target == 0);
    assert(Press(Dir(30), false, {carrier, beside}).target == 1);
  }
  // No jump anywhere while the stick turns through the edge of the cone (steps of 0.1 degree).
  for (float gap : {2.f, 3.f, 8.f, 30.f}) {
    const ufg::MobilePressOpponent man{Vector3(gap, 0, 0), Vector3(0), true};
    auto before = Press(Dir(-60), false, {man});
    float largest = 0.f, speedStep = 0.f;
    for (float a = -59.9f; a < 60.f; a += .1f) {
      const auto now = Press(Dir(a), false, {man});
      largest = std::max(largest, Off(before.direction, now.direction));
      speedStep = std::max(speedStep, std::fabs(before.velocity - now.velocity));
      before = now;
    }
    assert(largest < .5f && speedStep < .06f);
    std::printf("%.0f m: largest step for 0.1 deg of stick: %.3f deg, %.3f m/s\n", gap, largest,
                speedStep);
  }
  // Speed: follows the push, Sprint gives the top speed, no two-state flicker near a full push.
  assert(Press(Dir(90, .1f), false, {carrier}).velocity < Press(Dir(90, .4f), false, {carrier}).velocity);
  assert(Press(Dir(90), true, {carrier}).velocity == kTop);
  assert(Press(Dir(90), false, {carrier}).velocity < kTop);
  for (float l = .05f; l < 1.f; l += .01f)
    assert(std::fabs(ufg::PressStickVelocity(l + .01f, false, kWalk, kTop) -
                     ufg::PressStickVelocity(l, false, kWalk, kTop)) < .15f);
  // No opponent at all: still exactly the stick.
  assert(Press(Dir(33), false, {}).direction.GetDotProduct(Dir(33)) > .99999f);

  // The stab at the ball.
  assert(ufg::PressMayTackle(Vector3(0), Vector3(5, 0, 0)));       // stick free
  assert(ufg::PressMayTackle(Dir(80), Vector3(5, 0, 0)));          // not away from the ball
  assert(!ufg::PressMayTackle(Dir(120), Vector3(2, 0, 0)));        // pushed away
  assert(ufg::PressMayTackle(Dir(180), Vector3(.8f, 0, 0)));       // the ball is at his feet

  // The first press does not undo a man chosen a moment ago.
  assert(!ufg::FirstPressSwitch(20, 3, true, 0) && !ufg::FirstPressSwitch(20, 3, true, 2500));
  assert(ufg::FirstPressSwitch(20, 3, true, 2501) && ufg::FirstPressSwitch(20, 3, true));
  assert(!ufg::FirstPressSwitch(20, 3, false, 9000));
  std::puts("PASS pressing: the stick decides, assist only inside the cone, smooth at its edge");
}
