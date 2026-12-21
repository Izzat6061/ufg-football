// UFG_MODIFIED_NOTICE: UFG Football Android, 2026-12-18; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
// 2027.39 footballer-career camera: a steady third-person camera behind the controlled player.
//
// The 2027.19 chase camera turned up to 75 % of the way to a distant ball, rose from 4.4 to 10 m,
// pulled back from 10 to 18 m and widened the lens: whenever the ball was with other players the
// view flew across the pitch (owner's report). A "player lock" camera in a real game, and the
// eyes of a player on the pitch, stay with the player:
//  * the eye is 9 m behind him and 4.6 m up (at most 10.5 m / 5.4 m when the ball is far away),
//    so he is always in the same place on screen;
//  * the view looks the way his team attacks and turns towards the play only part of the way
//    (55 %, at most 100 degrees), at no more than 40 degrees per second - the camera pans, it
//    never swings;
//  * with the ball at his feet (< 2 m) the turn holds still, so dribbling does not shake the view.
#include <algorithm>
#include <cmath>

namespace ufg {
struct CareerCameraState {
  bool init = false;
  float turn = 0;              // smoothed turn of the view from the attack direction (rad)
  float wide = 0;              // 0 near the ball .. 1 far from it (smoothed)
  float eye[3] = {0, 0, 0}, focus[3] = {0, 0, 0};
};
struct CareerCameraFrame {
  float eye[3], focus[3], fov;
};
constexpr float CareerCameraBack = 9.f, CareerCameraHeight = 4.6f;
constexpr float CareerCameraMaxTurn = 1.75f;        // ~100 degrees
constexpr float CareerCameraTurnRate = .70f;        // rad/s, ~40 degrees per second
inline float CareerCameraSmooth(float a, float b, float x) {
  const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}
// player/ball: positions on the pitch (x, y); attackX: +1 or -1, the direction the player's team
// attacks; dt: seconds since the last frame (0 = snap); halfW/halfH: pitch half sizes.
inline CareerCameraFrame CareerCameraStep(CareerCameraState& s, float px, float py, float bx,
                                          float by, float attackX, float dt, float halfW,
                                          float halfH) {
  constexpr float pi = 3.14159265f;
  const float tx = bx - px, ty = by - py, ballDistance = std::sqrt(tx * tx + ty * ty);
  const float attackAngle = attackX >= 0 ? 0.f : pi;
  float toBall = std::atan2(ty, tx) - attackAngle;
  while (toBall > pi) toBall -= 2 * pi;
  while (toBall < -pi) toBall += 2 * pi;
  // A ball crossing the line straight behind him keeps the side the camera is already turned to
  // (no 200 degree swing from one side to the other).
  if (s.init && std::fabs(toBall) > .8f * pi && toBall * s.turn < 0)
    toBall += toBall < 0 ? 2 * pi : -2 * pi;
  // Near the ball (at his feet) the direction to it is noise: hold the current turn.
  const float follow = CareerCameraSmooth(2.f, 7.f, ballDistance);
  const float desired = std::clamp(toBall * .55f, -CareerCameraMaxTurn, CareerCameraMaxTurn) * follow +
                        s.turn * (1 - follow);
  const float wideTarget = CareerCameraSmooth(18.f, 38.f, ballDistance);
  if (!s.init || dt <= 0) {
    s.turn = desired;
    s.wide = wideTarget;
  } else {
    // Ease towards the target, then cap the speed: a pan, never a whip.
    float step = (desired - s.turn) * (1.f - std::exp(-dt * 2.5f));
    const float cap = CareerCameraTurnRate * dt;
    step = std::clamp(step, -cap, cap);
    s.turn += step;
    s.wide += (wideTarget - s.wide) * (1.f - std::exp(-dt * 1.2f));
  }
  const float va = attackAngle + s.turn, vx = std::cos(va), vy = std::sin(va);
  const float back = CareerCameraBack + 1.5f * s.wide, height = CareerCameraHeight + .8f * s.wide;
  float eye[3] = {px - vx * back, py - vy * back, height};
  eye[0] = std::clamp(eye[0], -halfW - 4.f, halfW + 4.f);
  eye[1] = std::clamp(eye[1], -halfH - 3.f, halfH + 3.f);
  // Look past the player into the play; a little towards the ball, at most 2.5 m.
  const float lead = 6.5f + 1.5f * s.wide;
  float pullX = tx * .15f, pullY = ty * .15f;
  const float pull = std::sqrt(pullX * pullX + pullY * pullY);
  if (pull > 2.5f) {
    pullX *= 2.5f / pull;
    pullY *= 2.5f / pull;
  }
  float focus[3] = {px + vx * lead + pullX, py + vy * lead + pullY, 1.05f};
  if (!s.init || dt <= 0) {
    std::copy(eye, eye + 3, s.eye);
    std::copy(focus, focus + 3, s.focus);
    s.init = true;
  } else {
    const float ke = 1.f - std::exp(-dt * 5.f), kf = 1.f - std::exp(-dt * 4.f);
    for (int i = 0; i < 3; i++) {
      s.eye[i] += (eye[i] - s.eye[i]) * ke;
      s.focus[i] += (focus[i] - s.focus[i]) * kf;
    }
  }
  CareerCameraFrame f;
  std::copy(s.eye, s.eye + 3, f.eye);
  std::copy(s.focus, s.focus + 3, f.focus);
  f.fov = 50.f + 4.f * s.wide;
  return f;
}
}  // namespace ufg
