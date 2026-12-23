// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-11-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "base/math/vector3.hpp"
#include "mobiletifo.hpp"
#include <algorithm>
#include <cmath>
namespace ufg {
struct MatchIntroFrame {
  blunted::Vector3 eye, focus;
  float fov = 55;
};
inline float IntroEase(float x) {
  x = std::clamp(x, 0.f, 1.f);
  return x * x * x * (x * (6 * x - 15) + 10);
}
// Points on curved "drone" paths around the ground.
inline blunted::Vector3 IntroOrbit(float angle, float radius, float height) {
  return blunted::Vector3(std::cos(angle) * radius, std::sin(angle) * radius, height);
}
// 2027.56 one plan for the camera, the referee and the captions (sent to the UI as "introPlan").
// Nobody stands on the pitch while it runs: the players are drawn when it is over. At its end the
// picture goes to black, the teams take their places for the kick-off, and it opens again.
struct IntroPlan {
  unsigned long cardStart, cardEnd;  // "HOME VS AWAY", over the flight
  unsigned long fans, tifo;          // starts; an absent part has no length
  unsigned long homeLineUp, awayLineUp;
  unsigned long fade, end;  // the picture starts to go / the presentation is over (black)
};
constexpr unsigned long kIntroFade_ms = 750, kIntroBlack_ms = 450, kIntroOpen_ms = 950;
constexpr unsigned long kIntroOut_ms = kIntroFade_ms + kIntroBlack_ms + kIntroOpen_ms;
// From the start of the fade: the end of the presentation, the teams' places, the whistle.
constexpr unsigned long kIntroEnd_ms = kIntroFade_ms + 150, kIntroPlaces_ms = kIntroFade_ms + 50;
constexpr unsigned long kIntroWhistle_ms = kIntroOut_ms + 900;
inline IntroPlan PlanIntro(bool fans, bool tifo) {
  IntroPlan p{};
  p.cardStart = 500;
  p.cardEnd = 3300;
  p.fans = fans ? kDescent_ms : kLongDescent_ms;
  p.tifo = TifoShotStart_ms(fans);
  p.homeLineUp = p.tifo + (tifo ? kTifoShotLength_ms : 0ul);
  p.awayLineUp = p.homeLineUp + kLineUp_ms;
  p.fade = p.awayLineUp + kLineUp_ms;
  p.end = p.fade + kIntroEnd_ms;
  return p;
}
// The supporters' shots: the home fan club, then the visitors (the 3D groups of mobilecrowd.hpp
// at x -14 and +14 m, steps from y 44.8 m), filmed from the walkway behind the boards.
inline MatchIntroFrame SampleFanShot(unsigned long ms) {
  using blunted::Vector3;
  MatchIntroFrame f;
  const bool away = ms >= kDescent_ms + kHomeFanShot_ms;
  const float t = (ms - (kDescent_ms + (away ? kHomeFanShot_ms : 0ul))) * .001f;
  // A slow, steady dolly along the first row; the flags over the group stay in the frame.
  const float k = t / 2.3f;
  if (!away) {
    f.eye = Vector3(-15.9f + 1.2f * k, 40.3f + .25f * k, 2.10f + .10f * k);
    f.focus = Vector3(-12.0f + .3f * k, 46.2f, 2.62f + .06f * k);
    f.fov = 57 - 4 * k;
  } else {
    f.eye = Vector3(15.8f - 1.2f * k, 40.3f + .25f * k, 2.20f - .05f * k);
    f.focus = Vector3(12.1f - .3f * k, 46.2f, 2.66f);
    f.fov = 56 - 3 * k;
  }
  f.eye = f.eye + Vector3(std::sin(t * .8f) * .018f, 0, std::sin(t * 1.1f + .7f) * .010f);
  return f;
}
// 2027.54 the operator on the pitch films the banner behind the goal while the fans raise it: he
// starts low, with the flag bearers left and right in the frame, walks slowly towards it,
// tilts up with its top edge and closes in on the emblem. One unhurried move, no cuts.
inline MatchIntroFrame SampleTifoShot(float seconds) {
  using blunted::Vector3;
  MatchIntroFrame f;
  const float length = kTifoShotLength_ms * .001f, x = std::clamp(seconds / length, 0.f, 1.f);
  const float walk = x * x * (3 - 2 * x), tilt = IntroEase((seconds - .4f) / 6.4f),
              close = IntroEase((seconds - 3.2f) / 6.6f);
  const float t = seconds;
  f.eye = Vector3(-21.f - 11.5f * walk, -13.5f + 8.f * walk, 1.75f + 2.3f * walk) +
          Vector3(0, std::sin(t * .9f) * .035f, std::sin(t * 1.3f + .5f) * .022f);
  f.focus = Vector3(-67.5f - 1.f * tilt, 0.f + .3f * walk, 5.2f + 8.6f * tilt);
  f.fov = 52.f - 6.f * tilt - 6.5f * close;
  return f;
}
inline MatchIntroFrame SampleMatchIntro(unsigned long ms, bool fans = false, bool tifo = false) {
  using blunted::Vector3;
  MatchIntroFrame f;
  const IntroPlan plan = PlanIntro(fans, tifo);
  // Corner position kept from v20.17 (47, -30, 8.2): angle -32.55 deg, radius 55.76 m.
  const float cornerAngle = -0.5681f, cornerRadius = 55.76f;
  if (ms < plan.fans) {
    const float k = IntroEase(float(ms) / float(plan.fans));
    // High shot above the pitch, sweeping ~100 deg around while staying inside
    // the bowl (radius grows late, after the drop), never behind the stands.
    const float angle = -2.45f * (1 - k) + cornerAngle * k;
    const float radius = 26.f + (cornerRadius - 26.f) * k * k;
    const float drop = 1.f - (1.f - k) * (1.f - k);
    f.eye = IntroOrbit(angle, radius, 68.f * (1 - drop) + 7.4f * drop);
    f.focus = Vector3(0, 0, 1.1f * (1 - drop) + 0.8f * drop);
    f.fov = 60 - 6 * k;
    return f;
  }
  if (ms < plan.tifo)
    return SampleFanShot(ms);
  if (tifo && ms < plan.homeLineUp)
    return SampleTifoShot((ms - plan.tifo) * .001f);
  // Under the line-ups: a slow flight along the
  // empty pitch towards the opposite stand, coming down from the roof.
  const float length = float(plan.end - plan.homeLineUp);
  const float k = ms > plan.homeLineUp ? std::min(1.f, float(ms - plan.homeLineUp) / length) : 0.f;
  f.eye = Vector3(-34.f + 26.f * k, -31.f + 5.f * k, 17.f - 6.f * k);
  f.focus = Vector3(6.f + 10.f * k, 30.f, 6.f);
  f.fov = 52 - 4 * k;
  return f;
}
}  // namespace ufg
