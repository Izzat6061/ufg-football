// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-11-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "base/math/vector3.hpp"
#include "mobiletifo.hpp"
#include <algorithm>
#include <cmath>
namespace ufg {
struct MatchIntroFrame {
  blunted::Vector3 eye, focus;
  float fov = 55, handoff = 0;
};
inline float IntroEase(float x) {
  x = std::clamp(x, 0.f, 1.f);
  return x * x * x * (x * (6 * x - 15) + 10);
}
// 2026.21: the same timeline (descent 0-7.6 s, lineup slates 7.6-17 s,
// handoff 17-20 s) on curved "drone" paths: the descent orbits around the
// stadium instead of cutting straight over the pitch, and the lineup shot
// keeps a slow lateral orbit for parallax instead of a near-static dolly.
inline blunted::Vector3 IntroOrbit(float angle, float radius, float height) {
  return blunted::Vector3(std::cos(angle) * radius, std::sin(angle) * radius, height);
}
// 2027.6, 2027.55 supporters' shots between the stadium descent and the line-up tracking shot:
// 2.3 s with the home fan club and 2.1 s with the visitors (the 3D groups of mobilecrowd.hpp at
// x -14 and +14 m, steps from y 44.8 m), filmed from the walkway behind the advertising boards.
// Only when the 3D supporters exist (graphics quality above low); otherwise the descent keeps 10 s.
constexpr unsigned long kFanShot_ms = 5600, kAwayFanShot_ms = 7900;
inline bool IntroFanShot(unsigned long ms, bool fans) {
  return fans && ms >= kFanShot_ms && ms < 10000;
}
inline MatchIntroFrame SampleFanShot(unsigned long ms) {
  using blunted::Vector3;
  MatchIntroFrame f;
  const bool away = ms >= kAwayFanShot_ms;
  const float t = (ms - (away ? kAwayFanShot_ms : kFanShot_ms)) * .001f;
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
// 2027.55 0: no close-up now, 1 / 2: of the home / the away player. `time_ms`: since its start.
inline int HeroShotAt(unsigned long ms, bool fans, bool tifo, unsigned long& time_ms) {
  const unsigned long start = TifoShotStart_ms(fans) + (tifo ? kTifoShotLength_ms : 0ul);
  if (ms < start || ms >= start + kHeroShots_ms)
    return 0;
  time_ms = (ms - start) % kHeroShot_ms;
  return ms - start < kHeroShot_ms ? 1 : 2;
}
// He stands at `at` and looks along `ahead`. A slow quarter-front arc at the height of his eyes,
// from the waist to the head, closing in a little.
inline MatchIntroFrame SampleHeroShot(const blunted::Vector3& at, const blunted::Vector3& ahead,
                                      int side, unsigned long time_ms, float height) {
  using blunted::Vector3;
  MatchIntroFrame f;
  const float t = time_ms * .001f, k = t / (kHeroShot_ms * .001f);
  const float turn = side == 1 ? 1.f : -1.f;
  const Vector3 look = ahead.Get2D().GetNormalized(Vector3(1, 0, 0));
  const Vector3 from = look.GetRotated2D(turn * (.72f - .34f * k));
  const float head = height * .93f;
  f.eye = at.Get2D() + from * (2.55f - .35f * k) +
          Vector3(std::sin(t * 1.0f) * .010f, 0, head - .22f + .05f * k + std::sin(t * 1.4f) * .007f);
  // he stands off the middle of the picture, his name on the other side
  const Vector3 across(-from.coords[1], from.coords[0], 0);
  f.focus = at.Get2D() + across * (turn * .30f) + Vector3(0, 0, head - .20f + .03f * k);
  f.fov = 34;
  return f;
}
inline MatchIntroFrame SampleMatchIntro(unsigned long ms, bool fans = false, bool tifo = false,
                                        bool heroes = false) {
  using blunted::Vector3;
  MatchIntroFrame f;
  if (tifo && ms >= TifoShotStart_ms(fans)) {
    if (ms < TifoShotStart_ms(fans) + kTifoShotLength_ms)
      return SampleTifoShot((ms - TifoShotStart_ms(fans)) * .001f);
    ms -= kTifoShotLength_ms;  // the rest of the presentation is the usual one
  }
  if (heroes && ms >= TifoShotStart_ms(fans))  // (the close-ups themselves need the players)
    ms = std::max(TifoShotStart_ms(fans), ms < kHeroShots_ms ? 0ul : ms - kHeroShots_ms);
  if (IntroFanShot(ms, fans))
    return SampleFanShot(ms);
  // With the supporters' shots the descent is played in kFanShot_ms.
  if (fans && ms < kFanShot_ms)
    ms = ms * 10000 / kFanShot_ms;
  // Corner position kept from v20.17 (47, -30, 8.2): angle -32.55 deg, radius 55.76 m.
  const float cornerAngle = -0.5681f, cornerRadius = 55.76f;
  // 2026.21.6: 24 s presentation - slower descent (0-10 s), long low tracking shot under
  // the line-ups (10-21 s), gentle handoff to the broadcast lens (21-24 s).
  if (ms < 10000) {
    const float k = IntroEase(ms / 10000.f);
    // High shot above the pitch, sweeping ~100 deg around while staying inside
    // the bowl (radius grows late, after the drop), never behind the stands.
    const float angle = -2.45f * (1 - k) + cornerAngle * k;
    const float radius = 26.f + (cornerRadius - 26.f) * k * k;
    const float drop = 1.f - (1.f - k) * (1.f - k);
    f.eye = IntroOrbit(angle, radius, 68.f * (1 - drop) + 7.4f * drop);
    f.focus = Vector3(0, 0, 1.1f * (1 - drop) + 0.8f * drop);
    f.fov = 60 - 6 * k;
  } else {
    const float k = IntroEase((ms - 10000) / 11000.f);
    // Slow orbit from the corner towards the halfway line, dropping to player height
    // for a low, filmic look across the teams, then rising slightly for the handoff.
    const float angle = cornerAngle - .48f * k;
    const float low = std::sin(k * 3.14159265f);
    f.eye = IntroOrbit(angle, cornerRadius - 12.f * k, 7.4f - 4.2f * low + 1.8f * k * k);
    f.focus = Vector3(0, 0, .85f + .45f * low) + Vector3(1.6f, 1.0f, 0) * k;
    f.fov = 52 - 12 * low - 2 * k;
  }
  f.handoff = IntroEase((float(ms) - 21000) / 3000.f);
  return f;
}
}
