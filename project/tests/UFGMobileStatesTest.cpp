// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "onthepitch/mobilestates.hpp"
#include "base/log.hpp"
#include <cstdio>
#include <cstdlib>
#include <chrono>
using namespace ufg;
#undef main
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& message) {
  std::fprintf(stderr, "%s\n", message.c_str());
}
}
static void check(bool ok, const char* label) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", label);
    std::exit(1);
  }
}
static bool near(float a, float b, float tolerance = .002f) {
  return std::fabs(a - b) < tolerance;
}
static Vector3 flightEnd(Vector3 origin, Vector3 velocity, bool driven,
                         const BallPhysicsConfig& config, const Vector3& spin, float distance) {
  BallPhysicsState state{origin, velocity};
  bool air = false;
  for (int i = 0; i < 500; i++) {
    ApplyBallMotionForces(state, config, .01f);
    const float amount =
        std::pow(std::sin(Saturate(state.momentum.GetLength() / 70.f) * 3.14159265f * .94f), 2.6f);
    state.momentum +=
        (state.momentum.GetNormalized(Vector3(0)) * (amount * 30.f)).GetCrossProduct(-spin) * .01f;
    state.position += state.momentum * .01f;
    air |= state.position.coords[2] > .25f;
    if (driven ? state.momentum.Get2D().GetLength() < MobileDrivenArrival(distance)
               : air && state.position.coords[2] <= .14f && state.momentum.coords[2] <= 0)
      break;
  }
  return state.position;
}
int main() {
  MobileOneTouchBuffer buffer;
  check(!buffer.Arm(7, 100, 200, 3.01f, true), "one-touch cannot arm beyond3m");
  check(!buffer.Arm(7, 100, 200, 1.f, false), "a nearby opponent ball is not an incoming own pass");
  for (float distance : {.7f, 1.f, 3.f}) {
    check(buffer.Arm(7, 100, 200, distance, true),
          "pass, through and shot share bounded pre-order");
    check(buffer.Valid(7, 100, 201, true), "a released tap remains buffered");
    check(!buffer.Valid(8, 100, 201, true), "player switch invalidates one-touch");
    check(!buffer.Valid(7, 101, 201, true), "a different actual pass invalidates one-touch");
    check(!buffer.Valid(7, 100, 201, false),
          "opponent touch/pause/set-piece invalidates one-touch");
    check(!buffer.Valid(7, 100, 1101, true), "unconsumed pre-order expires");
    check(buffer.Valid(7, 101, 500, false, true),
          "native first touch may update contact stamp without discarding a queued kick");
    check(!buffer.Valid(7, 101, 1101, false, true),
          "a controlled ball cannot extend buffer expiry");
    buffer.Clear();
    check(!buffer.armed, "contact/reset consumes pre-order, no repeated pass");
  }
  for (float speed : {5.f, 11.99f, 15.f})
    for (float defender : {2.f, 8.f}) {
      const auto meet = MobileMeetBallVelocity(Vector3(10, 0, 0), Vector3(0, 0, .11f),
                                               Vector3(speed, 0, 0), 8, defender);
      if (speed < 12 || defender < 5) {
        check(meet.coords[0] < 0, "receiver moves toward actual incoming velocity");
        check(meet.GetLength() >= 8 * .65f - .001f && meet.GetLength() <= 8 * .80f + .001f,
              "receiver uses65-80percent of own maximum");
      } else
        check(meet.GetLength() == 0, "do not needlessly shorten a fast uncontested pass");
    }
  check(MobileMeetBallVelocity(Vector3(10, 0, 0), Vector3(0, 0, .11f), Vector3(-5, 0, 0), 8, 1)
                .GetLength() == 0,
        "do not chase a ball travelling away");
  check(MobileMeetBallVelocity(Vector3(10, 0, 0), Vector3(0, 0, 3), Vector3(5, 0, 0), 8, 1)
                .GetLength() == 0,
        "retain native aerial receiving while ball is high");
  const auto face = MobileCloseTurnIntent(Vector3(1, 0, 0), Vector3(1, 0, 0).GetRotated2D(.2f), 0);
  check(near(face.GetAngle2D(), .27f), "low-speed facing intent has35percent gain");
  check(near(MobileCloseTurnIntent(Vector3(1, 0, 0), Vector3(1, 0, 0).GetRotated2D(.2f), 5)
                 .GetAngle2D(),
             .2f),
        "normal running facing remains unchanged");
  MobileSprintCut cut;
  cut.Update(1000, true, true, .5f);
  check(cut.Active(1001) && !cut.Active(1250), "sharp sprint turn softens one250ms window");
  cut.Update(1200, true, true, .5f);
  check(!cut.Active(1250), "held sharp direction cannot renew the timer every tick");
  cut.Update(1240, true, true, .66f);
  cut.Update(1241, true, true, .63f);
  check(!cut.Active(1250), "50degree threshold chatter cannot renew soft touch");
  cut.Update(1300, true, true, 1);
  cut.Update(1310, true, true, 0);
  check(cut.Active(1400), "a new turn re-arms after straight running");
  cut.Update(1400, false, true, 0);
  check(!cut.Active(1401), "sprint release clears sprint-cut state");
  const auto softened = MobileCutTouch(Vector3(12, 6, 1), Vector3(6, 2, 0));
  check(near(softened.coords[0], 9.6f) && near(softened.coords[1], 4.4f) && softened.coords[2] == 1,
        "soft cut reduces relative touch impulse40percent, not player speed");
  BallPhysicsConfig physics;
  for (float speed : {0.f, 2.f, 4.8f})
    for (float angle : {0.f, 1.57f, 3.14f}) {
      const Vector3 player(0), movement(speed, 0, 0), origin(.5f, 0, .11f),
          heading = Vector3(1, 0, 0).GetRotated2D(angle);
      const Vector3 velocity =
          MobileCloseTouch(origin, player, movement, heading, Vector3(10, 0, 0), physics);
      const float offset =
          (MobileFlightPoint(origin, velocity, .16f, physics) - (player + movement * .16f))
              .Get2D()
              .GetLength();
      check(offset >= .45f && offset <= .6f,
            "planned close-control touch meets0.45-0.6m band using unchanged forces");
    }
  const Vector3 normal(20, 0, 2);
  check((MobileOneTouchError(normal, Vector3(1, 0, 0), 99) - normal).GetLength() == 0,
        "front-facing one-touch has no extra error");
  const auto error = MobileOneTouchError(normal, Vector3(-1, 0, 0), 99);
  check(
      std::fabs(error.GetAngle2D(normal)) <= .0451f && near(error.GetLength(), normal.GetLength()),
      "back-facing penalty is small and preserves energy");
  const auto started = std::chrono::steady_clock::now();
  int solves = 0;
  for (bool driven : {false, true})
    for (float distance : {10.f, 20.f, 35.f, 50.f}) {
      const Vector3 origin(0, 0, .11f), target(distance, 0, .11f);
      const auto kick = MobileGesturePassVelocity(origin, target, driven, physics);
      const float elevation =
          std::atan2(kick.coords[2], kick.Get2D().GetLength()) * 180 / 3.14159265f;
      check(elevation >= (driven ? 6.f : 24.f) && elevation <= (driven ? 10.f : 32.f),
            "gesture elevation is driven6-10deg or loft24-32deg");
      check(kick.GetLength() <= 46.f && kick.GetLength() > 5.f,
            "distance-sized power remains bounded, not PC maximum on every pass");
      const float endpoint = flightEnd(origin, kick, driven, physics, Vector3(0), distance).coords[0];
      std::printf("trajectory=%s requested=%.1f actual=%.3f\n", driven ? "driven" : "loft",
                  distance, endpoint);
      check(std::fabs(endpoint - distance) < .18f,
            "native-force trajectory reaches selected distance");
      Vector3 refined = kick, spin;
      for (int n = 0; n < 2; n++) {
        const Vector3 unit = refined.GetNormalized(Vector3(0));
        const float rate = std::min(refined.GetLength(), 15.f) * (driven ? 3.5f : -1.3f);
        spin = ProjectedKickSpin(blunted::Quaternion(),
                                 Vector3(unit.coords[1] * rate, unit.coords[0] * rate, 0), .9f);
        refined = MobileGesturePassVelocity(origin, target, driven, physics, spin);
        solves++;
      }
      const Vector3 unit = refined.GetNormalized(Vector3(0));
      const float rate = std::min(refined.GetLength(), 15.f) * (driven ? 3.5f : -1.3f);
      const auto actualSpin = ProjectedKickSpin(
          blunted::Quaternion(), Vector3(unit.coords[1] * rate, unit.coords[0] * rate, 0), .9f);
      // Native SetRotation uses the negative Y axis, so projected angular
      // velocity has the opposite sign from the requested yRot coefficient.
      check(driven ? actualSpin.coords[1] < 0 : actualSpin.coords[1] > 0,
            "up flick retains native backspin; driven is distinct");
      check(std::fabs(flightEnd(origin, refined, driven, physics, actualSpin, distance).coords[0] -
                      distance) < .6f,
            "actual contact spin still reaches distance-sized target");
      std::printf("gesture=%s distance=%.1f speed=%.3f elevation=%.3f\n",
                  driven ? "driven" : "loft", distance, kick.GetLength(), elevation);
    }
  std::printf("Host trajectory benchmark: %.3fms/solve (not Android frame-time measurement)\n",
              std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started)
                      .count() /
                  (solves + 8));
  const auto press =
      MobilePressVelocity(Vector3(0), Vector3(8, 0, 0), Vector3(0, 2, 0), Vector3(0), 7, .01f);
  check(press.coords[0] > 0 && press.coords[1] > 0,
        "press aims at the ball plus0.2second carrier lead");
  check(near(press.GetLength(), 18.f * 1.08f * .01f),
        "press response promptly accelerates toward full configured speed per fixed tick");
  check(
      MobilePressVelocity(Vector3(0), Vector3(8, 0, 0), Vector3(0), Vector3(0), 7, 0).GetLength() ==
          0,
      "no elapsed time means no acceleration");
  ContainmentInput i;
  i.player = Vector3(1.45f, 0, 0);
  i.carrier = Vector3(0);
  i.ownGoal = Vector3(50, 0, 0);
  i.laneDirection = Vector3(1, 0, 0);
  i.standOff = 1.45f;
  check(MobileContainmentVelocity(i).GetLength() < .001f,
        "matchup settles1.45m goal-side, no blind tackle run");
  i.player = Vector3(1.1f, 0, 0);
  check(MobileContainmentVelocity(i).coords[0] > 0,
        "matchup backs away if closer than containment distance");
  i.standOff = .85f;
  i.player = Vector3(.85f, 0, 0);
  check(MobileContainmentVelocity(i).GetLength() < .001f,
        "repaired matchup settles within native 1.45m tackle reach");
  i.player = Vector3(1.4f, 0, 0);
  check(MobileContainmentVelocity(i).coords[0] < 0, "repaired matchup closes the old 1.4m gap");
  std::puts(
      "PASS: V16 receiver, one-touch lifecycle, facing intent, close touches, sprint cut, swipe trajectories, press and matchup");
}
