// UFG_MODIFIED_NOTICE: UFG Football 2027 cinematic trailer, 2026-12-04.
// Header-only timeline, camera shots and walk-out poses of the in-game trailer
// (Settings -> "Трейлер"). The match itself is a real CPU-vs-CPU match: Real Madrid vs
// FC Barcelona; the director in match.cpp scripts the presentation, one attack by
// Cristiano Ronaldo, the slow-motion goal and the ending.
#pragma once
#include "base/math/vector3.hpp"
#include <algorithm>
#include <cmath>
namespace ufg {
namespace trailer {
using blunted::Vector3;
// ---- timeline (match actual time, ms) ------------------------------------------------------
constexpr unsigned long TitleEnd = 5000;     // black, "UFG FOOTBALL 27" fades in and out
constexpr unsigned long StadiumEnd = 14000;  // the stadium wakes up from black (drone descent)
constexpr unsigned long WalkStart = StadiumEnd;
constexpr unsigned long WalkEnd = 29500;  // two columns walk onto the pitch
// The referee prepares the kickoff 2 s before the presentation ends (under black).
constexpr unsigned long PresentationDuration = WalkEnd + 2500;
constexpr unsigned long AttackDelay = 900;  // after the kickoff is live, still under black
constexpr unsigned long EndCard = 6500;     // final card, then back to the menu
constexpr float WakeMs = 800, SleepMs = 800;  // film cuts: quick fade from / to black
constexpr int RealMadrid = 8, Barcelona = 3, Ronaldo = 101, Messi = 264;

inline float Smooth(float x) {
  x = std::clamp(x, 0.f, 1.f);
  return x * x * (3 - 2 * x);
}
// One shot between two blacks: quick wake-up, the whole shot, quick sleep. Float maths: the
// unsigned "t - (end - fade)" of 2027.7 wrapped around, keeping the screen black until the
// last two seconds of every shot.
inline float ShotBlack(float t, float start, float end) {
  if (t < start || t >= end)
    return 1.f;
  return std::max(1.f - Smooth((t - start) / WakeMs), Smooth((t - (end - SleepMs)) / SleepMs));
}
// Black overlay (1 = full black) for the presentation part.
inline float PresentationBlack(unsigned long ms) {
  const float t = float(ms);
  if (t < float(TitleEnd))
    return 1.f;
  if (t < float(StadiumEnd))
    return ShotBlack(t, float(TitleEnd), float(StadiumEnd));
  return ShotBlack(t, float(WalkStart), float(WalkEnd));
}
// Title card alpha during the opening black: fade in, hold, fade out.
inline float TitleAlpha(unsigned long ms) {
  const float t = float(ms);
  return Smooth((t - 600.f) / 1000.f) * (1.f - Smooth((t - 3400.f) / 1000.f));
}
struct Shot {
  Vector3 eye, focus;
  float fov = 40;
};
// Stadium: a slow drone descent over the bowl, from high above the far corner down to the
// halfway line, ending low behind the main-stand touchline.
inline Shot StadiumShot(unsigned long t) {
  Shot s;
  const float k = Smooth((float(t) - float(TitleEnd)) / float(StadiumEnd - TitleEnd));
  const float angle = -2.35f + 1.55f * k;
  const float radius = 62.f - 22.f * k;
  s.eye = Vector3(std::cos(angle) * radius, std::sin(angle) * radius, 46.f - 34.f * k);
  s.focus = Vector3(0, 0, 2.f * k);
  s.fov = 52 - 8 * k;
  return s;
}
// ---- walk-out: two columns, render-only (no simulation writes) --------------------------
// 2027.27: 1.40 -> 1.00 m/s, the speed of the motion-captured walk cycle the players now use
// (media/trailer/ufg_cmu_walk_cycle.anim, walk_speed 1.006): any other speed slides the boots.
constexpr float WalkSpeed = 1.00f, WalkGap = 1.55f, WalkLead = -18.0f;
// Distance the leaders have walked after `seconds`.
inline float WalkDistance(float seconds) {
  return std::max(0.f, seconds) * WalkSpeed;
}
struct WalkPose {
  Vector3 position;
  float angle = 0;  // body heading as used by the break presentation
  bool walk = true;
};
// team 0 (home) walks on the left, team 1 on the right; order 0 leads. Officials use
// team 2 (order 0 referee, 1-2 assistants) and lead the teams onto the pitch.
inline WalkPose WalkoutPose(int team, int order, float seconds, unsigned seed) {
  WalkPose p;
  const float d = WalkDistance(seconds);
  float x, y;
  if (team == 2) {  // the officials lead, in one line ahead of the captains
    x = order == 0 ? 0.f : (order == 1 ? -.95f : .95f);
    y = WalkLead + 2.6f;
  } else {
    x = team == 0 ? -1.05f : 1.05f;
    y = WalkLead - order * WalkGap;
  }
  // Small personal variation: no two players walk on an exact rail.
  x += (float((seed >> 3) % 100) - 50.f) * .0022f;
  y += (float((seed >> 11) % 100) - 50.f) * .0016f;
  p.position = Vector3(x, y + d, 0);
  p.angle = 3.14159265f;  // facing +y (same convention as BreakPresentationPose)
  return p;
}
// Front tracking shot: the camera walks backwards ahead of the leaders, at chest height.
inline Shot WalkFrontShot(float seconds) {
  Shot s;
  const float lead = WalkLead + WalkDistance(seconds);
  // Off-centre, so the officials do not hide the two columns behind them.
  s.eye = Vector3(2.6f + .35f * std::sin(seconds * .35f), lead + 7.4f, 1.5f);
  s.focus = Vector3(-.4f, lead - 4.f, 1.2f);
  s.fov = 38;
  return s;
}
// Side tracking shot: low, close to the home column, moving with the middle of the columns.
inline Shot WalkSideShot(float seconds, float shotSeconds) {
  Shot s;
  const float lead = WalkLead + WalkDistance(seconds);
  const float middle = lead - 5.f * WalkGap + shotSeconds * .45f;
  s.eye = Vector3(-7.2f, middle + 1.2f, 1.05f);
  s.focus = Vector3(0, middle - 1.f, 1.35f);
  s.fov = 32;
  return s;
}
// High crane behind the teams at the end of the walk-out.
inline Shot WalkCraneShot(float seconds, float shotSeconds) {
  Shot s;
  const float lead = WalkLead + WalkDistance(seconds);
  const float k = Smooth(shotSeconds / 4.f);
  s.eye = Vector3(-3.f + 3.f * k, lead - 22.f - 2.f * k, 4.f + 9.f * k);
  s.focus = Vector3(0, lead + 6.f, 0.5f);
  s.fov = 44;
  return s;
}
// ---- the goal ----------------------------------------------------------------------------
// Top corner ("девятка") the shot is steered into, on the far side from the shooter.
inline Vector3 TopCorner(float attackSign, float shooterY) {
  return Vector3(attackSign * 55.4f, shooterY < 0 ? 3.0f : -3.0f, 1.86f);  // goal line x = 55
}
// Time-scale curve for the scripted shot. phase: 0 dribble, 1 wind-up/kick, 2 flight,
// 3 keeper dive, 4 into the net.
inline float TimeScale(int phase) {
  switch (phase) {
    case 1: return .22f;
    case 3: return .20f;
    default: return 1.f;
  }
}
}  // namespace trailer
}  // namespace ufg
