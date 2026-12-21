// UFG_MODIFIED_NOTICE: Actual native intro/matrix continuity, 2026-11-17.
#include "onthepitch/mobilematchintro.hpp"
#include "onthepitch/broadcastcamera.hpp"
#include "base/math/quaternion.hpp"
#include "base/math/matrix4.hpp"
#include "base/log.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& m) {
  std::fprintf(stderr, "%s\n", m.c_str());
  std::exit(1);
}
}
using namespace blunted;
void check(bool b, const char* m) {
  if (!b) {
    std::fprintf(stderr, "FAIL %s\n", m);
    std::exit(1);
  }
}
int main(int argc, char** argv) {
  bool frames = argc > 1 && std::strcmp(argv[1], "--frames") == 0;
  float maximum = 0, angular = 0;
  int samples = 0;
  if (frames)
    std::printf("[");
  bool first = true;
  for (float aspect : {4.f / 3, 16.f / 9, 20.f / 9}) {
    ufg::DynamicWideCamera live;
    ufg::BroadcastFrame broadcast;
    for (int t = 0; t <= 4000; t += 10)
      broadcast = live.Update({0, 0, .11f}, {0, 0, 0}, 1, false, t, aspect, {});
    Quaternion liveTilt, liveYaw;
    liveTilt.SetAngleAxis((90 - broadcast.pitch) * pi / 180, Vector3(1, 0, 0));
    liveYaw.SetAngleAxis(broadcast.yaw * pi / 180, Vector3(0, 0, 1));
    Vector3 previous;
    Quaternion previousRotation;
    for (unsigned long t = 0; t <= 20000; t += 10) {
      auto f = ufg::SampleMatchIntro(t);
      Vector3 d = f.focus - f.eye;
      Quaternion tilt, yaw;
      tilt.SetAngleAxis(
          std::atan2(std::hypot(d.coords[0], d.coords[1]), f.eye.coords[2] - f.focus.coords[2]),
          Vector3(1, 0, 0));
      yaw.SetAngleAxis(d.GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
      tilt = tilt.GetSlerped(f.handoff, liveTilt);
      yaw = yaw.GetSlerped(f.handoff, liveYaw);
      Vector3 eye =
          f.eye * (1 - f.handoff) +
          Vector3(broadcast.position.x, broadcast.position.y, broadcast.position.z) * f.handoff;
      Quaternion rotation = yaw * tilt;
      const float fov = f.fov * (1 - f.handoff) + broadcast.fov * f.handoff;
      Matrix4 view, projection;
      view.ConstructInverse(eye, Vector3(1), rotation);
      projection.ConstructProjection(fov, aspect, .5f, 260);
      float x, y, z, w;
      (projection * view)
          .MultiplyVec4(f.focus.coords[0], f.focus.coords[1], f.focus.coords[2], 1, x, y, z, w);
      check(w > 0 && std::isfinite(x / w) && std::isfinite(y / w),
            "finite actual matrix projection");
      if (t) {
        maximum = std::max(maximum, (eye - previous).GetLength());
        float dot = 0;
        for (int i = 0; i < 4; i++)
          dot += rotation.elements[i] * previousRotation.elements[i];
        float angle = 2 * std::acos(std::clamp(std::fabs(dot), 0.f, 1.f)) * 180 / pi;
        angular = std::max(angular, angle);
      }
      if (t == 0)
        check(eye.coords[2] == 70, "opening overhead stadium height");
      if (t == 7600)
        check((eye - Vector3(47, -30, 8.2f)).GetLength() < .001f, "corner arrival");
      if (t == 20000)
        check((eye - Vector3(broadcast.position.x, broadcast.position.y, broadcast.position.z))
                      .GetLength() < .001f,
              "exact live handoff");
      if (frames && aspect > 1.7f && aspect < 1.8f && t % 250 == 0) {
        std::printf("%s{\"t\":%lu,\"eye\":[%f,%f,%f],\"focus\":[%f,%f,%f],\"fov\":%f}",
                    first ? "" : ",", t, eye.coords[0], eye.coords[1], eye.coords[2],
                    f.focus.coords[0], f.focus.coords[1], f.focus.coords[2], fov);
        first = false;
      }
      previous = eye;
      previousRotation = rotation;
      samples++;
    }
  }
  check(maximum < .5f && angular < 1.f, "continuous crane/corner/live motion boundaries");
  if (frames)
    std::puts("]");
  else
    std::printf(
        "PASS %d actual native camera frames: 70m overhead→8.2m corner dolly→live handoff, three aspects, max10ms translation %.4fm/rotation %.4fdeg; no fan shot or hard cut.\n",
        samples, maximum, angular);
}
