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
// 2027.6 supporters' shot: a 3 s close-up of the 3D supporter group in the first rows at
// x = +19 m (match.cpp places them at y 44.65-45.45 m), filmed from the touchline moat with a
// slow lateral dolly, between the stadium descent and the line-up tracking shot. Only when the
// detailed supporters exist (graphics quality above low); otherwise the descent keeps 10 s.
inline bool IntroFanShot(unsigned long ms, bool fans) {
  return fans && ms >= 7000 && ms < 10000;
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
  if (tifo && ms >= TifoShotStart_ms(fans)) {
    if (ms < TifoShotStart_ms(fans) + kTifoShotLength_ms)
      return SampleTifoShot((ms - TifoShotStart_ms(fans)) * .001f);
    ms -= kTifoShotLength_ms;  // the rest of the presentation is the usual one
  }
  if (IntroFanShot(ms, fans)) {
    const float k = IntroEase((ms - 7000) / 3000.f);
    // Hold the group in a low three-quarter view; drift right and push in slightly.
    // The eye stays in the walkway behind the advertising boards (y 40 m, 1 m high) and in
    // front of the first row (y 44.65 m).
    f.eye = Vector3(15.8f + 3.0f * k, 40.6f + .45f * k, 1.65f + .12f * k);
    f.focus = Vector3(19.0f + .2f * k, 45.0f, 1.85f);
    f.fov = 44 - 7 * k;
    // Gentle steadicam drift (no jittery bounce).
    const float t = (ms - 7000) * .001f;
    f.eye = f.eye + Vector3(std::sin(t * 0.8f) * .018f, 0, std::sin(t * 1.1f + 0.7f) * .010f);
    return f;
  }
  // With the supporters' shot the descent is played in 7 s.
  if (fans && ms < 7000)
    ms = ms * 10000 / 7000;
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

struct IntroLife {
  float breathZ = 0.f;
  float swayX = 0.f;
  float headYaw = 0.f;
  float headPitch = 0.f;
  float weight = 0.f;
};
// Render-only organic micro-motion for players during pre-match close-ups so they
// breathe, shift weight and glance around instead of standing like frozen statues.
inline IntroLife IntroPlayerLiveliness(int playerID, unsigned long ms, unsigned long durationMs = 24000) {
  IntroLife l;
  if (ms >= durationMs)
    return l;
  const float fadeOut = IntroEase(float(durationMs - ms) / 2000.f);
  const unsigned seed = unsigned(playerID) * 2654435761u;
  const float phase = float(seed & 255u) * 0.02454f;
  const float rate = 0.72f + float((seed >> 8) & 7u) * 0.07f;
  const float t = float(ms) * 0.001f * rate;
  l.weight = fadeOut;
  l.breathZ = std::sin(t * 2.1f + phase) * 0.020f * fadeOut;
  l.swayX = std::sin(t * 0.85f + phase * 1.7f) * 0.022f * fadeOut;
  l.headYaw = std::sin(t * 0.62f + phase * 2.3f) * 0.24f * fadeOut;
  l.headPitch = std::sin(t * 0.95f + phase * 1.1f) * 0.085f * fadeOut;
  return l;
}
}
