// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#undef NDEBUG
#include "onthepitch/broadcastcamera.hpp"
#define ufg ufg_old
#include "../../history/pre_camera_body_20_10/upstream/League-Soccer-master/src/onthepitch/broadcastcamera.hpp"
#undef ufg
#include "mobile_live_snapshot.hpp"
#include "base/math/matrix4.hpp"
#include "base/log.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
// CI failures must exit immediately instead of leaving Windows' native crash
// dialog holding the verifier executable open after a failed assertion.
#undef assert
#define assert(condition)                                                                    \
  do {                                                                                       \
    if (!(condition)) {                                                                      \
      std::fprintf(stderr, "Assertion failed: %s, file %s, line %d\n", #condition, __FILE__, \
                   __LINE__);                                                                \
      std::exit(1);                                                                          \
    }                                                                                        \
  } while (false)
using namespace ufg;
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& message) {
  std::fprintf(stderr, "%s\n", message.c_str());
  std::abort();
}
}
static BroadcastFrame settled(CameraPoint p, const BroadcastLens& lens = {},
                              float aspect = 16.f / 9.f) {
  DynamicWideCamera camera;
  BroadcastFrame f;
  for (int i = 0; i <= 400; i++)
    f = camera.Update(p, {0, 0, 0}, 1, true, i * 10, aspect, lens);
  return f;
}
static void projection(const BroadcastFrame& frame, CameraPoint ball, float aspect) {
  blunted::Quaternion tilt, yaw;
  tilt.SetAngleAxis((90 - frame.pitch) * .01745329252f, blunted::Vector3(1, 0, 0));
  yaw.SetAngleAxis(frame.yaw * .01745329252f, blunted::Vector3(0, 0, 1));
  blunted::Matrix4 view, proj;
  view.ConstructInverse(blunted::Vector3(frame.position.x, frame.position.y, frame.position.z),
                        blunted::Vector3(1, 1, 1), yaw * tilt);
  proj.ConstructProjection(frame.fov, aspect, .7f, 220);
  float x, y, z, w;
  (proj * view).MultiplyVec4(ball.x, ball.y, ball.z, 1, x, y, z, w);
  if (!(w > 0 && std::fabs(x / w) < .95f && std::fabs(y / w) < .95f))
    std::fprintf(
        stderr,
        "camera at %.3f %.3f %.3f focus %.3f %.3f %.3f pitch %.3f fov %.3f yaw %.3f ball %.3f %.3f %.3f aspect %.3f ndc %.3f %.3f\n",
        frame.position.x, frame.position.y, frame.position.z, frame.focus.x, frame.focus.y,
        frame.focus.z, frame.pitch, frame.fov, frame.yaw, ball.x, ball.y, ball.z, aspect, x / w,
        y / w);
  assert(w > 0 && std::fabs(x / w) < .95f && std::fabs(y / w) < .95f);
}
static CameraPoint screen(const BroadcastFrame& f, CameraPoint p, float aspect) {
  blunted::Quaternion tilt, yaw;
  tilt.SetAngleAxis((90 - f.pitch) * .01745329252f, blunted::Vector3(1, 0, 0));
  yaw.SetAngleAxis(f.yaw * .01745329252f, blunted::Vector3(0, 0, 1));
  blunted::Matrix4 view, proj;
  view.ConstructInverse(blunted::Vector3(f.position.x, f.position.y, f.position.z),
                        blunted::Vector3(1), yaw * tilt);
  proj.ConstructProjection(f.fov, aspect, .7f, 220);
  float x, y, z, w;
  (proj * view).MultiplyVec4(p.x, p.y, p.z, 1, x, y, z, w);
  return {x / w, y / w, w};
}
int main(int argc, char** argv) {
  if (argc > 1 && std::strcmp(argv[1], "--preview") == 0) {
    bool first = true;
    std::printf("[");
    auto emit = [&](auto f, float by) {
      std::printf("%s{\"camera\":[%f,%f,%f],\"focus\":[%f,%f,%f],\"fov\":%f,\"actors\":[",
                  first ? "" : ",", f.position.x, f.position.y, f.position.z, f.focus.x, f.focus.y,
                  f.focus.z, f.fov);
      first = false;
      bool firstActor = true;
      for (const auto& spot : std::array<CameraPoint, 11>{{{0, by, 0},
                                                           {-9, by < 0 ? -25.f : 25.f, 0},
                                                           {-23, -5, 0},
                                                           {-20, 7, 0},
                                                           {7, 1, 0},
                                                           {-12, -18, 0},
                                                           {-16, 18, 0},
                                                           {-28, 0, 0},
                                                           {3, -12, 0},
                                                           {3, 15, 0},
                                                           {-34, -20, 0}}}) {
        std::printf("%s{\"position\":[%f,%f,0],\"angle\":0,\"pelvis\":0,\"rotations\":[",
                    firstActor ? "" : ",", spot.x, spot.y);
        firstActor = false;
        for (int bone = 0; bone < 13; bone++)
          std::printf("%s[0,0,0,0]", bone ? "," : "");
        std::printf("]}");
      }
      std::printf("]}");
    };
    for (float by : {-36.f, 0.f, 36.f}) {
      ufg_old::DynamicWideCamera c;
      ufg_old::BroadcastFrame f;
      for (int t = 0; t <= 4000; t += 10)
        f = c.Update({0, by, .11f}, {0, 0, 0}, 1, true, t, 16.f / 9.f, {}, 55, 36);
      emit(f, by);
    }
    for (float by : {-36.f, 0.f, 36.f}) {
      DynamicWideCamera c;
      BroadcastFrame f;
      for (int t = 0; t <= 4000; t += 10)
        f = c.Update({0, by, .11f}, {0, 0, 0}, 1, true, t, 16.f / 9.f, {}, 55, 36);
      emit(f, by);
    }
    std::puts("]");
    return 0;
  }
  const auto standard = DynamicWideLens(.36f, .30f, .46f, .25f);
  assert(standard.distance == 47.5f && standard.height == 19.7f && standard.fov == 29.f &&
         standard.yaw == 8);
  // Connected-phone Wide Dynamic reference: approximate measured pitch 21.3
  // degrees. Keep hero-scale actors readable while opening the midfield view.
  {
    auto f = settled({0, 0, .11f}, standard, 20.f / 9.f);
    auto foot = screen(f, {0, 0, .05f}, 20.f / 9.f), head = screen(f, {0, 0, 2.183f}, 20.f / 9.f);
    const float width = 2 * head.z * std::tan(f.fov * .01745329252f * .5f) * (20.f / 9.f);
    const float size = std::fabs(head.y - foot.y) * .5f;
    assert(f.pitch > 21.f && f.pitch < 24.f && width > 55.f && width < 61.f && size > .07f &&
           size < .09f);
    assert(std::fabs(f.focus.x) < 4.f);
    for (float y = -250.f; y <= 250.f; y += .5f) {
      auto eye = CameraStandY(y, -56, -45);
      assert(eye >= -56 && eye <= -45);
    }
    if (argc <= 1)
      std::printf(
          "PASS phone-reference framing: centre pitch %.2f degrees, player %.2f%% frame height, width %.2fm, carrier bias %.2fm; continuously bounded stand clearance.\n",
          f.pitch, size * 100, width, f.focus.x);
  }
  int cases = 0;
  for (float aspect : {4.f / 3.f, 16.f / 9.f, 20.f / 9.f, 21.f / 9.f})
    for (float bx : {-52.5f, -40.f, 0.f, 40.f, 52.5f})
      for (float by : {-34.f, -20.f, 0.f, 20.f, 34.f})
        for (float zoom : {0.f, .36f, 1.f})
          for (float h : {0.f, .30f, 1.f})
            for (float fov : {0.f, .46f, 1.f}) {
              auto lens = DynamicWideLens(zoom, h, fov, 1);
              auto f = settled({bx, by, .11f}, lens, aspect);
              if (!(f.position.y >= -54.001f && f.position.z >= 18.2225f &&
                    f.position.z <= 21.1785f && f.fov >= 20.f && f.fov <= 56.f &&
                    std::fabs(f.yaw) <= 12.001f))
                std::fprintf(
                    stderr,
                    "Lens bounds ball %.2f %.2f lens %.2f %.2f %.2f frame eyeY %.6f height %.3f fov %.3f yaw %.3f\n",
                    bx, by, lens.distance, lens.height, lens.fov, f.position.y, f.position.z, f.fov,
                    f.yaw);
              assert(f.position.y >= -54.001f && f.position.z >= 18.2225f &&
                     f.position.z <= 21.1785f && f.fov >= 20.f && f.fov <= 56.f &&
                     std::fabs(f.yaw) <= 12.001f);
              projection(f, {bx, by, .11f}, aspect);
              projection(f, {bx, by, 1.85f}, aspect);
              cases++;
            }
  // Runtime pitch constants are 55x36; exercise them separately from the original 105x68 calibration.
  for (float aspect : {4.f / 3.f, 16.f / 9.f, 20.f / 9.f, 21.f / 9.f})
    for (float bx : {-55.f, 0.f, 55.f})
      for (float by : {-36.f, 0.f, 36.f})
        for (float zoom : {0.f, .36f, 1.f})
          for (float h : {0.f, .30f, 1.f})
            for (float fov : {0.f, .46f, 1.f}) {
              DynamicWideCamera c;
              BroadcastFrame f;
              for (int t = 0; t <= 4000; t += 10)
                f = c.Update({bx, by, .11f}, {0, 0, 0}, 1, true, t, aspect,
                             DynamicWideLens(zoom, h, fov, 1), 55, 36);
              projection(f, {bx, by, .11f}, aspect);
              projection(f, {bx, by, 1.85f}, aspect);
              assert(f.position.y >= -56);
              cases++;
            }
  for (float bx : {-50.f, 0.f, 50.f})
    for (float by : {-34.f, 0.f, 34.f})
      projection(settled({bx, by, 8.f}), {bx, by, 8.f}, 16.f / 9.f);
  int moving = 0;
  float maximumAngularStep = 0, maximumFovStep = 0;
  auto observeAngles = [&](const BroadcastFrame& frame, const BroadcastFrame& previous) {
    maximumAngularStep = std::max(
        maximumAngularStep,
        std::max(std::fabs(frame.pitch - previous.pitch), std::fabs(frame.yaw - previous.yaw)));
    maximumFovStep = std::max(maximumFovStep, std::fabs(frame.fov - previous.fov));
  };
  for (float aspect : {4.f / 3.f, 16.f / 9.f, 20.f / 9.f})
    for (float by : {-34.f, 0.f, 34.f})
      for (float speed : {-40.f, -20.f, 8.f, 20.f, 40.f}) {
        DynamicWideCamera c;
        float start = speed > 0 ? -45.f : 45.f;
        auto previous = c.Update({start, by, .11f}, {speed, 0, 0}, speed > 0 ? 1.f : -1.f, true, 0,
                                 aspect, standard);
        for (int t = 10; t <= 1800; t += 10) {
          CameraPoint ball{start + speed * t * .001f, by, .11f};
          auto f = c.Update(ball, {speed, 0, 0}, speed > 0 ? 1.f : -1.f, true, t, aspect, standard);
          projection(f, ball, aspect);
          assert(f.position.y >= -54.001f);
          observeAngles(f, previous);
          previous = f;
          moving++;
        }
      }
  for (float aspect : {4.f / 3.f, 16.f / 9.f, 20.f / 9.f})
    for (float bx : {-45.f, 0.f, 45.f})
      for (int direction : {-1, 1}) {
        DynamicWideCamera c;
        auto previous = c.Update({bx, -direction * 30.f, .11f}, {0, direction * 35.f, 0}, 1, true,
                                 0, aspect, standard);
        for (int t = 10; t <= 1700; t += 10) {
          CameraPoint ball{bx, -direction * 30.f + direction * 35.f * t * .001f,
                           .11f + 7.8f * std::sin(3.14159265f * t / 1700.f)};
          auto f = c.Update(ball, {0, direction * 35.f, 0}, 1, true, t, aspect, standard);
          projection(f, ball, aspect);
          assert(f.position.y >= -54.001f);
          observeAngles(f, previous);
          previous = f;
          moving++;
        }
      }
  // Exercise the actual 55x36 pitch through the near-side coverage-FOV blend,
  // including its return to the requested lens. The previous lob fixture never
  // enters this 6m strip and would not detect a discontinuous automatic zoom.
  for (float aspect : {4.f / 3.f, 16.f / 9.f, 20.f / 9.f})
    for (int direction : {-1, 1}) {
      DynamicWideCamera c;
      auto previous = c.Update({0, -direction * 36.f, .11f}, {0, direction * 20.f, 0}, 1, true, 0,
                               aspect, standard, 55, 36);
      for (int t = 10; t <= 3600; t += 10) {
        CameraPoint ball{0, -direction * 36.f + direction * 20.f * t * .001f, .11f};
        auto f = c.Update(ball, {0, direction * 20.f, 0}, 1, true, t, aspect, standard, 55, 36);
        projection(f, ball, aspect);
        assert(f.position.y >= -56.f);
        observeAngles(f, previous);
        previous = f;
        moving++;
      }
    }
  DynamicWideCamera a, b;
  BroadcastFrame af, bf;
  a.Update({0, 0, .11f}, {0, 0, 0}, 0, true, 0, 2.22f, {});
  b.Update({0, 0, .11f}, {0, 0, 0}, 0, true, 0, 2.22f, {});
  float maxAcceleration = 0, maxStep = 0;
  for (float aspect : {4.f / 3.f, 16.f / 9.f, 20.f / 9.f})
    for (float by : {-36.f, 0.f, 36.f}) {
      DynamicWideCamera c;
      float bx = -25;
      auto previous = c.Update({bx, by, .11f}, {8, 0, 0}, 0, true, 0, aspect, standard, 55, 36);
      float previousVelocity = 0;
      for (int t = 10; t <= 2600; t += 10) {
        float v = t < 700 ? 8.f : t < 1400 ? 35.f : t < 2100 ? -20.f : 0.f;
        bx += v * .01f;
        CameraPoint ball{bx, by, .11f};
        auto f =
            c.Update(ball, {v, 0, 0}, t % 100 < 50 ? 1.f : -1.f, true, t, aspect, standard, 55, 36);
        projection(f, ball, aspect);
        const float speed = (f.position.x - previous.position.x) * 100;
        maxAcceleration = std::max(maxAcceleration, std::fabs(speed - previousVelocity) * 100);
        maxStep = std::max(maxStep, std::hypot(f.position.x - previous.position.x,
                                               f.position.y - previous.position.y));
        observeAngles(f, previous);
        previousVelocity = speed;
        previous = f;
        moving++;
      }
    }
  assert(maxStep < .50f && maxAcceleration < 600.f);
  std::fprintf(stderr, "Camera continuity measured pitch %.5f FOV %.5f\n", maximumAngularStep,
               maximumFovStep);
  assert(maximumAngularStep < .75f && maximumFovStep < .10f && maximumFovStep > .001f);
  float maximum = 0;
  auto previous = a.Update({0, 0, .11f}, {0, 0, 0}, 0, true, 0, 2.22f, {});
  for (int t = 10; t <= 3000; t += 10) {
    auto next = a.Update({t * .012f, 0, .11f}, {12, 0, 0}, t % 20 ? 1.f : -1.f, true, t, 2.22f, {});
    maximum = std::max(maximum, std::fabs(next.position.x - previous.position.x));
    previous = next;
  }
  assert(maximum < .3f);
  int minimumPlayers = 9, minimumPhonePlayers = 9, coverageCases = 0;
  float minimumWidth = 100, maximumPitch = 0, minimumPlayerHeight = 1, maximumPlayerHeight = 0;
  for (float aspect : {4.f / 3.f, 16.f / 9.f, 20.f / 9.f})
    for (float bx : {-40.f, 0.f, 40.f})
      for (float by : {-36.f, 0.f, 36.f}) {
        DynamicWideCamera c;
        BroadcastFrame f;
        for (int t = 0; t <= 4000; t += 10)
          f = c.Update({bx, by, .11f}, {0, 0, 0}, 1, true, t, aspect, standard, 55, 36);
        int visible = 0;
        for (float dx : {-6.f, 0.f, 6.f})
          for (float dy : {-5.f, 0.f, 5.f})
            if (std::fabs(by + dy) <= 36) {
              auto p = screen(f, {bx + dx, by + dy, 1.f}, aspect);
              if (p.z > 0 && std::fabs(p.x) < .95f && std::fabs(p.y) < .95f)
                visible++;
            }
        // A 4:3 tablet loses side strips; landscape phones retain the six-player patch.
        const int required = aspect < 1.7f ? 4 : 6;
        if (visible < required || f.pitch >= 40)
          std::fprintf(stderr, "Coverage aspect %.3f ball %.2f %.2f count %d pitch %.2f\n", aspect,
                       bx, by, visible, f.pitch);
        minimumPlayers = std::min(minimumPlayers, visible);
        if (aspect >= 1.7f)
          minimumPhonePlayers = std::min(minimumPhonePlayers, visible);
        maximumPitch = std::max(maximumPitch, f.pitch);
        assert(visible >= required && f.pitch < 40.f);
        auto foot = screen(f, {bx, by, .05f}, aspect),
             head = screen(f, {bx, by, 1.85f * 1.18f}, aspect);
        float size = std::fabs(head.y - foot.y) * .5f;
        minimumPlayerHeight = std::min(minimumPlayerHeight, size);
        maximumPlayerHeight = std::max(maximumPlayerHeight, size);
        if (size <= .045f)
          std::fprintf(stderr,
                       "Small player at %.1f %.1f aspect %.2f size %.5f FOV %.2f eyeY %.2f\n", bx,
                       by, aspect, size, f.fov, f.position.y);
        assert(size > .045f && size < .18f);
        // The requested 23.5-degree lens is narrower than V20.7's 25.5-degree
        // calibration. Still require the unchanged six-player patch, plus a 16m
        // passing lane at the near stand, rather than retaining an impossible 20m
        // width while also claiming the new lens. Conditional widening is <=26.
        if (aspect >= 16.f / 9.f) {
          float width = 2 * head.z * std::tan(f.fov * .01745329252f * .5f) * aspect;
          minimumWidth = std::min(minimumWidth, width);
          assert(width > 30.f);
        }
        coverageCases++;
      }
  int teamCases = 0;
  for (float aspect : {16.f / 9.f, 20.f / 9.f})
    for (int side : {-1, 1})
      for (float by : {-32.f, 0.f, 32.f}) {
        const float bx = side * 38.f;
        DynamicWideCamera c;
        BroadcastFrame f;
        for (int t = 0; t <= 5000; t += 10)
          f = c.Update({bx, by, .11f}, {0, 0, 0}, float(side), true, t, aspect, standard, 55, 36);
        // An attacking carrier, the active wing, two central midfielders and a
        // striker: meaningful team spacing, not six players packed around the ball.
        const CameraPoint players[] = {{bx, by, 1.f},
                                       {bx - side * 9.f, by < 0 ? -25.f : 25.f, 1.f},
                                       {bx - side * 23.f, -5.f, 1.f},
                                       {bx - side * 20.f, 7.f, 1.f},
                                       {bx + side * 7.f, 1.f, 1.f}};
        int visible = 0;
        for (const auto& player : players) {
          auto p = screen(f, player, aspect);
          if (p.z > 0 && std::fabs(p.x) < .95f && std::fabs(p.y) < .95f)
            visible++;
          else
            std::fprintf(stderr, "Context outside player %.2f %.2f ndc %.3f %.3f depth %.3f\n",
                         player.x, player.y, p.x, p.y, p.z);
        }
        if (visible < 5)
          std::fprintf(
              stderr,
              "Team context aspect %.2f side %d by %.1f visible %d eyeY %.2f fov %.2f pitch %.2f\n",
              aspect, side, by, visible, f.position.y, f.fov, f.pitch);
        assert(visible == 5);
        assert(f.position.y <= -45.f);
        teamCases++;
      }
  if (argc <= 1)
    std::printf(
        "PASS real-spacing team context: %d attack-direction/wing/aspect layouts keep carrier, winger, two midfielders and striker visible together.\n",
        teamCases);
  a.Reset();
  b.Reset();
  a.Update({0, 0, .11f}, {0, 0, 0}, 1, true, 0, 2.22f, {});
  b.Update({0, 0, .11f}, {0, 0, 0}, 1, true, 0, 2.22f, {});
  for (int t = 10; t <= 1000; t += 10)
    af = a.Update({20, 0, .11f}, {0, 0, 0}, 1, true, t, 2.22f, {});
  for (int t = 20; t <= 1000; t += 20)
    bf = b.Update({20, 0, .11f}, {0, 0, 0}, 1, true, t, 2.22f, {});
  assert(std::fabs(af.position.x - bf.position.x) < .02f);
  auto outside = settled({1000, 1000, 1000});
  assert(outside.aerial == 0 && outside.position.y >= -54 && outside.focus.x < 53 &&
         outside.focus.y <= 34);
  using namespace ufg::ui;
  LiveSnapshotGate gate;
  LiveSnapshotKey key;
  assert(gate.Publish(key, 0));
  assert(!gate.Publish(key, 100));
  assert(!gate.Publish(key, 499));
  assert(gate.Publish(key, 500));
  key.seconds++;
  assert(gate.Publish(key, 501));
  key.home++;
  assert(gate.Publish(key, 502));
  key.away++;
  assert(gate.Publish(key, 503));
  key.added++;
  assert(gate.Publish(key, 504));
  key.selected++;
  assert(gate.Publish(key, 505));
  key.defending = true;
  assert(gate.Publish(key, 506));
  key.clearance = true;
  assert(gate.Publish(key, 507));
  key.message = "offside";
  assert(gate.Publish(key, 508));
  key.phase++;
  assert(gate.Publish(key, 509));
  key.periodEnd++;
  assert(gate.Publish(key, 510));
  key.epoch++;
  assert(gate.Publish(key, 511));
  gate.Reset();
  assert(gate.Publish(key, 512));
  gate.Reset();
  assert(gate.Publish(key, 0xfffffff0u));
  assert(!gate.Publish(key, 0x10u));
  assert(gate.Publish(key, 0x200u));
  if (argc > 1 && std::strcmp(argv[1], "--frames") == 0) {
    std::printf("[");
    bool first = true;
    for (float bx : {-52.5f, -40.f, 0.f, 40.f, 52.5f})
      for (float by : {-34.f, -20.f, 0.f, 20.f, 34.f})
        for (float h : {0.f, .30f, 1.f})
          for (float zoom : {0.f, .36f, 1.f}) {
            auto f = settled({bx, by, .11f}, DynamicWideLens(zoom, h, .46f, 1));
            std::printf(
                "%s{\"ball\":[%f,%f,0.11],\"position\":[%f,%f,%f],\"focus\":[%f,%f,%f],\"fov\":%f,\"pitch\":%f,\"yaw\":%f}",
                first ? "" : ",", bx, by, f.position.x, f.position.y, f.position.z, f.focus.x,
                f.focus.y, f.focus.z, f.fov, f.pitch, f.yaw);
            first = false;
          }
    for (float bx : {-55.f, -40.f, 0.f, 40.f, 55.f})
      for (float by : {-36.f, -20.f, 0.f, 20.f, 36.f})
        for (float h : {0.f, .30f, 1.f})
          for (float zoom : {0.f, .36f, 1.f}) {
            DynamicWideCamera c;
            BroadcastFrame f;
            for (int t = 0; t <= 4000; t += 10)
              f = c.Update({bx, by, .11f}, {0, 0, 0}, 1, true, t, 16.f / 9.f,
                           DynamicWideLens(zoom, h, .46f, 1), 55, 36);
            std::printf(",{\"ball\":[%f,%f,0.11],\"position\":[%f,%f,%f]}", bx, by, f.position.x,
                        f.position.y, f.position.z);
          }
    std::puts("]");
    return 0;
  }
  std::printf(
      "PASS camera: %d static and %d moving actual engine-matrix projections, aerial tracking, safe stand boundary, yaw, alternating possession (max step %.5f), cadence equivalence; live snapshot fields/expiry/wrap/reset.\n",
      cases, moving, maximum);
  std::printf(
      "PASS camera smoothness: stop/kick/reversal and rapidly alternating possession, no raw framing snap; max 10ms translation %.4fm, max acceleration %.2fm/s2 (fixture, not phone FPS).\n",
      maxStep, maxAcceleration);
  std::printf(
      "PASS camera angular continuity: maximum 10ms pitch/yaw step %.4f degrees, maximum FOV step %.4f degrees, including the narrow-lens aerial visibility guard.\n",
      maximumAngularStep, maximumFovStep);
  std::printf(
      "PASS balanced field view: %d engine-projected layouts, minimum %d nearby fixture players on landscape phones (%d on 4:3), landscape width >= %.2fm, max default downward pitch %.2f degrees, player height %.1f..%.1f%%. Fixture coverage, not guaranteed live player count.\n",
      coverageCases, minimumPhonePlayers, minimumPlayers, minimumWidth, maximumPitch,
      minimumPlayerHeight * 100, maximumPlayerHeight * 100);
}
