// UFG_MODIFIED_NOTICE: UFG Football 2027 cinematic trailer, 2026-12-22.
// The film of Settings -> "Трейлер": Uzbekistan - Spain on an evening of a final. This header has
// what does not need a match: the timeline, the cast, the camera of the opening and the places of
// the attack. The director (mobiletrailer_director.inc) runs it on a real CPU-vs-CPU match.
//
//   title - the stadium - the home fan club - the visitors - the banner - the teams walk out -
//   the five stars, one by one - a line on black - Farrukh > Abdujabborov > Neymar > Messi >
//   Ronaldo - the shot into the top corner - net, keeper, fans, team mates, the celebration - end.
#pragma once
#include "base/math/vector3.hpp"
#include "mobilematchintro.hpp"
#include <algorithm>
#include <cmath>
namespace ufg {
namespace trailer {
using blunted::Vector3;
// ---- the cast (database ids) -----------------------------------------------------------------
constexpr int HomeTeam = 304, AwayTeam = 314;            // Uzbekistan - Spain
constexpr int FallbackHome = 8, FallbackAway = 3;        // a database without national teams
enum Star { Farrukh, Abdujabborov, Neymar, Messi, Ronaldo, StarCount };
constexpr int StarIds[StarCount] = {2089, 2090, 2085, 264, 101};
constexpr int NeymarFallback = 290;  // his second record (the free agent)
inline int StarOf(int databaseID) {
  if (databaseID == NeymarFallback)
    return Neymar;
  for (int i = 0; i < StarCount; i++)
    if (StarIds[i] == databaseID)
      return i;
  return -1;
}
// ---- timeline of the opening (match actual time, ms) -------------------------------------------
constexpr unsigned long TitleEnd = 3400;      // black, "UFG FOOTBALL 27" breathes in and out
constexpr unsigned long StadiumEnd = 8800;    // the ground wakes up from black
constexpr unsigned long HomeFansEnd = 11800;  // the fan club, its flags and its songs
constexpr unsigned long AwayFansEnd = 14000;
constexpr unsigned long BannerEnd = 18000;  // the banner of a final goes up behind the goal
constexpr unsigned long WalkStart = BannerEnd;
constexpr unsigned long WalkFrontEnd = WalkStart + 3000;  // both teams, from the front
constexpr unsigned long StarShot = 1700;                  // each of the five close-ups
constexpr unsigned long WalkEnd = WalkFrontEnd + StarCount * StarShot;
// A line on black; behind it the teams take their places and the match kicks off.
constexpr unsigned long LineEnd = WalkEnd + 2300;
constexpr unsigned long PresentationDuration = LineEnd - 900;  // the whistle
constexpr unsigned long PreparePlaces = PresentationDuration - 700;
constexpr unsigned long EndCard = 5600;  // final card, then back to the menu
constexpr float WakeMs = 700, SleepMs = 500;
constexpr float BannerLead = 1.5f;  // seconds the banner is already moving when its shot begins

inline float Smooth(float x) {
  x = std::clamp(x, 0.f, 1.f);
  return x * x * (3 - 2 * x);
}
// Black overlay (1 = full black). Inside the film the cuts are hard or go through the short dip
// of ufg::SoftCut; only its beginning and its end are faded here (the UI draws them).
inline float PresentationBlack(unsigned long ms) {
  const float t = float(ms);
  if (t < float(TitleEnd) || t >= float(WalkEnd))
    return 1.f;
  return std::max(1.f - Smooth((t - float(TitleEnd)) / WakeMs),
                  Smooth((t - (float(WalkEnd) - SleepMs)) / SleepMs));
}
// Which writing is on the screen: 0 none, 1 title, 2 end card, 3 the match, 4 the line on black,
// 10 + star his name. `alpha`: how much of it.
inline int CardAt(unsigned long ms, float& alpha) {
  const float t = float(ms);
  auto show = [&](float from, float to, float fade) {
    alpha = Smooth((t - from) / fade) * (1.f - Smooth((t - (to - fade)) / fade));
    return alpha > 0.f;
  };
  alpha = 0;
  if (ms < TitleEnd)
    return show(400.f, float(TitleEnd) - 100.f, 800.f) ? 1 : 0;
  if (ms < StadiumEnd)
    return show(float(TitleEnd) + 1300.f, float(StadiumEnd) - 200.f, 500.f) ? 3 : 0;
  if (ms >= WalkFrontEnd && ms < WalkEnd) {
    const unsigned long star = (ms - WalkFrontEnd) / StarShot;
    const float from = float(WalkFrontEnd + star * StarShot);
    return show(from + 150.f, from + float(StarShot) - 60.f, 220.f) ? 10 + int(star) : 0;
  }
  if (ms >= WalkEnd && ms < LineEnd)
    return show(float(WalkEnd) + 60.f, float(LineEnd) - 60.f, 420.f) ? 4 : 0;
  return 0;
}
struct Shot {
  Vector3 eye, focus;
  float fov = 40;
};
inline Shot ShotOf(const MatchIntroFrame& f) {
  Shot s;
  s.eye = f.eye;
  s.focus = f.focus;
  s.fov = f.fov;
  return s;
}
// The life of a hand that holds the camera: slow, a centimetre or two, never a shake.
inline Vector3 Hand(float seconds, float amount) {
  return Vector3(std::sin(seconds * 1.7f) + .4f * std::sin(seconds * 4.3f),
                 .8f * std::cos(seconds * 1.3f), .6f * std::sin(seconds * 2.3f + 1.f)) * amount;
}
// Stadium: down over the bowl in one long curve, from under the roof to the grass; it ends low,
// looking along the pitch at the stand of the fan clubs.
inline Shot StadiumShot(unsigned long t) {
  Shot s;
  const float x = (float(t) - float(TitleEnd)) / float(StadiumEnd - TitleEnd);
  const float k = Smooth(x), fall = 1.f - (1.f - k) * (1.f - k);
  const float angle = -2.55f + 1.15f * k, radius = 58.f - 27.f * k;
  s.eye = Vector3(std::cos(angle) * radius, std::sin(angle) * radius, 33.f - 28.5f * fall);
  s.focus = Vector3(4.f * k, 6.f + 26.f * k, 1.f + 5.5f * k);
  s.fov = 58 - 8 * k;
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
// Places in the home column: Ronaldo leads, the goalkeeper behind him, then the other stars with
// a team mate between them, so that nobody stands behind a face in close-up.
inline int WalkOrder(int star) {
  constexpr int order[StarCount] = {8, 6, 4, 2, 0};
  return star < 0 || star >= StarCount ? -1 : order[star];
}
// Front tracking shot: the camera walks backwards ahead of the leaders, at chest height.
inline Shot WalkFrontShot(float seconds) {
  Shot s;
  const float lead = WalkLead + WalkDistance(seconds), k = Smooth(seconds / 3.f);
  s.eye = Vector3(3.0f - 1.1f * k, lead + 8.6f - .8f * k, .75f + .55f * k);
  s.focus = Vector3(-.4f, lead - 4.f, 1.25f);
  s.fov = 40;
  return s;
}
// A star in close-up while he walks. `at`: where he is, `height`: his own. The lens is long and
// near his eyes; every one of the five has its own angle and its own slow move.
inline Shot StarWalkShot(int star, const Vector3& at, float height, float seconds) {
  Shot s;
  const float k = Smooth(seconds / (StarShot * .001f));
  const float head = height * .93f;
  //                              from the side, ahead, below the eyes, up, field of view
  struct Angle { float side0, side1, ahead0, ahead1, low0, low1, fov; };
  constexpr Angle angles[StarCount] = {{-2.1f, -1.5f, 3.0f, 2.9f, .10f, .06f, 21},
                                       {-2.0f, -1.7f, 2.9f, 2.7f, .45f, .10f, 23},
                                       {-2.7f, -2.1f, 2.1f, 2.5f, .04f, .04f, 20},
                                       {-1.7f, -1.5f, 3.3f, 3.0f, .20f, .05f, 19},
                                       {-1.5f, -.95f, 3.3f, 2.9f, .75f, .16f, 22}};
  const Angle& a = angles[std::clamp(star, 0, int(StarCount) - 1)];
  const float side = a.side0 + (a.side1 - a.side0) * k, ahead = a.ahead0 + (a.ahead1 - a.ahead0) * k,
              low = a.low0 + (a.low1 - a.low0) * k;
  s.eye = at.Get2D() + Vector3(side, ahead, head - low) + Hand(seconds + star, .008f);
  s.focus = at.Get2D() + Vector3(.10f, 0, head - .13f);
  s.fov = a.fov;
  return s;
}
// ---- the attack: x towards the goal of Spain (55), y across -------------------------------------
struct Place {
  float x, y;
};
struct Leg {
  Star from, to;
  Place meet;      // where the ball and the receiver come together
  float speed;     // of the ball on its way (m/s, mean)
  long hold_ms;    // from the passer's first touch to his kick, at least
};
constexpr int LegCount = 4;
inline constexpr Leg Legs[LegCount] = {{Farrukh, Abdujabborov, {3.f, 14.5f}, 14.5f, 1100},
                                       {Abdujabborov, Neymar, {15.f, 3.0f}, 14.0f, 520},
                                       {Neymar, Messi, {27.5f, -11.5f}, 14.5f, 1550},
                                       {Messi, Ronaldo, {26.8f, 1.2f}, 9.6f, 1450}};
inline constexpr Place Starts[StarCount] = {{-12.f, 1.5f}, {-3.5f, 15.4f}, {11.f, 6.f}, {16.f, -17.f},
                                            {5.f, 9.5f}};
// Top corner ("девятка") the shot is steered into, on the far side from the shooter. A ball of
// 11 cm radius under a bar at 2.44 m, inside a post at 3.66 m.
inline Vector3 TopCorner(float attackSign, float shooterY) {
  return Vector3(attackSign * 55.4f, shooterY < 0 ? 3.22f : -3.22f, 2.12f);  // goal line x = 55
}
// ---- after the goal (ms since the ball crossed the line) -----------------------------------------
constexpr unsigned long NetShotEnd = 520;     // the net and the frame, in slow motion
constexpr unsigned long KeeperShotEnd = 1500;  // the beaten keeper
constexpr unsigned long FansShotEnd = 3100;    // the stand explodes
constexpr unsigned long TeamShotEnd = 5000;    // Messi, Neymar, Abdujabborov, Farrukh
// They celebrate in front of their own supporters (the left half of the far stand).
inline Vector3 CelebrationSpot() { return Vector3(-21.f, 31.0f, 0); }
inline Vector3 CelebrationRun() { return Vector3(-.32f, 1.f, 0).GetNormalized(); }
// The keeper's dive, drawn longer than the clip: how far he is in it (0..1) `ms` after it began.
inline float DiveStretch(float ms) {
  return Smooth((ms - 110.f) / 210.f) * (1.f - Smooth((ms - 430.f) / 260.f));
}
constexpr float DiveLean = .44f, DiveLift = .24f, DiveAcross = .26f;  // rad, m, m
}  // namespace trailer
}  // namespace ufg
