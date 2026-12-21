// UFG_MODIFIED_NOTICE: UFG Football 2027 release 2027.39 checks, 2026-12-18.
// 2027.39: the steady career camera (careercamera.hpp) and the over-hit end of the long-shot
// gauge (mobilepowerplay.hpp LongShotElevation). (The warm-up shot was removed in 2027.40.)
#include "onthepitch/careercamera.hpp"
#include "onthepitch/mobilepowerplay.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>

static void check(bool ok, const char* message) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}

static float Heading(const ufg::CareerCameraFrame& f) {
  return std::atan2(f.focus[1] - f.eye[1], f.focus[0] - f.eye[0]);
}

static void CareerCamera() {
  // A player at midfield attacking +x; the ball travels around him: at his feet, far ahead, far
  // to his left, straight behind him and over to the other side. 60 fps for 40 s.
  ufg::CareerCameraState s;
  const float px = 0, py = 0, dt = 1.f / 60;
  float lastHeading = 0, worstRate = 0, minHeight = 1e9f, maxHeight = 0, minBack = 1e9f,
        maxBack = 0;
  bool first = true;
  float bx = .6f, by = .1f;
  for (int i = 0; i < 60 * 40; i++) {
    const float t = i * dt;
    float gx, gy;  // where the ball is played to; it travels there at up to 25 m/s (a hard pass)
    if (t < 5) { gx = .6f; gy = .1f; }                       // at his feet
    else if (t < 12) { gx = 35; gy = 5; }                    // far ahead
    else if (t < 20) { gx = 5; gy = 30; }                    // far to the left
    else if (t < 30) { gx = -30 - (t - 20); gy = .5f - .1f * (t - 20); }  // behind, crossing
    else { gx = -10; gy = -25; }                             // behind right
    const float rest = std::hypot(gx - bx, gy - by), stepLength = 25.f * dt;
    if (rest <= stepLength) { bx = gx; by = gy; }
    else { bx += (gx - bx) * stepLength / rest; by += (gy - by) * stepLength / rest; }
    const auto f = ufg::CareerCameraStep(s, px, py, bx, by, 1.f, first ? 0.f : dt, 52.5f, 34.f);
    const float heading = Heading(f);
    if (!first && i > 30) {
      float d = heading - lastHeading;
      while (d > 3.14159265f) d -= 6.2831853f;
      while (d < -3.14159265f) d += 6.2831853f;
      if (std::fabs(d) / dt > worstRate && std::getenv("UFG_CAM_DEBUG")) std::printf("t=%.2f rate %.0f\n", t, std::fabs(d) / dt * 57.3f);
      worstRate = std::max(worstRate, std::fabs(d) / dt);
    }
    lastHeading = heading;
    first = false;
    if (i > 60) {
      minHeight = std::min(minHeight, f.eye[2]);
      maxHeight = std::max(maxHeight, f.eye[2]);
      const float back = std::hypot(f.eye[0] - px, f.eye[1] - py);
      minBack = std::min(minBack, back);
      maxBack = std::max(maxBack, back);
    }
    check(std::isfinite(f.eye[0]) && std::isfinite(f.focus[0]) && f.fov >= 50 && f.fov <= 54,
          "career camera frame is finite, lens 50-54 degrees");
    check(std::fabs(s.turn) <= ufg::CareerCameraMaxTurn + 1e-3f,
          "the view never turns more than 100 degrees from the attack direction");
  }
  std::printf("career camera: height %.2f-%.2f m, behind %.2f-%.2f m, fastest pan %.0f deg/s\n",
              minHeight, maxHeight, minBack, maxBack, worstRate * 57.29578f);
  check(minHeight >= 4.5f && maxHeight <= 5.5f, "eye height stays 4.6-5.4 m (was 4.4-10 m)");
  check(minBack >= 8.5f && maxBack <= 11.f, "eye stays 9-10.5 m behind the player (was 10-18 m)");
  check(worstRate <= .9f, "the camera pans (< 52 deg/s), it does not swing");

  // The ball at his feet does not turn the camera.
  ufg::CareerCameraState d;
  ufg::CareerCameraStep(d, 0, 0, 30, 0, 1.f, 0, 52.5f, 34.f);
  for (int i = 0; i < 120; i++) {
    const float a = i * .3f;
    ufg::CareerCameraStep(d, 0, 0, .5f * std::cos(a), .5f * std::sin(a), 1.f, 1.f / 60, 52.5f, 34.f);
  }
  check(std::fabs(d.turn) < .02f, "dribbling (ball circling the boots) keeps the view still");
}

static void LongShotRedZone() {
  // 28 m drive at 30 m/s: requested power .90 (amber) stays under the bar, .98 (red end of the
  // gauge) is aimed at/over it.
  const float amber = ufg::LongShotElevation(28.f, 30.f, .90f);
  const float red = ufg::LongShotElevation(28.f, 30.f, .98f);
  const float green = ufg::LongShotElevation(28.f, 30.f, .70f);
  std::printf("long shot elevation: green %.3f amber %.3f red %.3f\n", green, amber, red);
  check(green <= amber && amber < red, "height follows the gauge");
  check(red - amber > .015f, "the red end of the gauge lifts the drive clearly");
}

int main() {
  CareerCamera();
  LongShotRedZone();
  std::printf("PASS 2027.39 career camera, long-shot gauge\n");
  return 0;
}
