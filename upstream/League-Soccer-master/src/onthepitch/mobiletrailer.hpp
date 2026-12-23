// UFG_MODIFIED_NOTICE: UFG Football 2027 cinematic trailer, 2026-12-22.
// The film of Settings -> "Трейлер": Uzbekistan - Spain on an evening of a final.
//
//   title - the stadium - the home fan club - the visitors - the banner - the teams walk out in two
//   columns - the five stars, one by one - the emblem - Farrukh > Abdujabborov > Neymar > Messi >
//   Ronaldo - the shot into the top corner - net, fans, the leap, five in one embrace - the emblem.
//
// 2027.57: everything on the screen is a function of the time of the film, and of nothing else. The
// people are recordings (media/film/trailer.ufm, tools/mocap/film_scenes.py), put into place for the
// moment of every drawn frame; the match only waits behind them. So the film cannot stutter with the
// simulation, it is the same every time, and it can be written frame by frame into a video.
#pragma once
#include "base/math/vector3.hpp"
#include "filmreel.hpp"
#include "mobilematchintro.hpp"
#include <algorithm>
#include <cmath>
#include <vector>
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
// ---- timeline of the film (ms) ----------------------------------------------------------------
constexpr unsigned long TitleEnd = 3400;      // "UFG FOOTBALL 27"
constexpr unsigned long StadiumEnd = 8800;    // over the bowl and down to the grass
constexpr unsigned long HomeFansEnd = 11800;  // the fan club, its flags and its songs
constexpr unsigned long AwayFansEnd = 14000;
constexpr unsigned long BannerEnd = 18000;  // the banner of a final goes up behind the goal
constexpr unsigned long WalkStart = BannerEnd;
constexpr unsigned long WalkFrontEnd = WalkStart + 2550;    // both teams, from the front
constexpr unsigned long WalkSideEnd = WalkFrontEnd + 2550;  // along the columns and up over them
constexpr unsigned long StarShot = 1700;                    // each of the five close-ups
constexpr unsigned long LastStarStays = 1400;               // the last of them longer: the eyes, then the game
constexpr unsigned long WalkEnd = WalkSideEnd + StarCount * StarShot + LastStarStays;
constexpr unsigned long AttackStart = WalkEnd;  // a plain cut to the kick-off, on the drum
constexpr unsigned long EndCard = 5600;                // the last emblem, then back to the menu
// The match never kicks off behind the film (an hour: a recording runs slower than real time).
constexpr unsigned long PresentationDuration = 3600000, PreparePlaces = PresentationDuration - 700;
constexpr float BannerLead = 1.5f;  // seconds the banner is already moving when its shot begins
constexpr float NetLine = 12.55f;   // the second of the scene the ball crosses the line at

inline float Smooth(float x) {
  x = std::clamp(x, 0.f, 1.f);
  return x * x * (3 - 2 * x);
}
// The time of the film. Frames do not come exactly evenly, and a picture that follows every tremble
// of the clock trembles as well: the film goes on by the even length of a frame, and drifts to the
// real time unseen.
struct FilmClock {
  double shown = 0, real = 0;  // ms
  long long before = -1;       // us
  double step = 1000. / 60.;
  double Tick(long long now, bool still) {
    if (before >= 0 && !still) {
      const double dt = std::clamp(double(now - before) * .001, 0., 250.);
      real += dt;
      step += (dt - step) * .1;
      const double behind = real - (shown + step);
      shown = std::fabs(behind) > 90. ? real : shown + std::max(0., step + behind * .06);
    }
    before = now;
    return shown;
  }
};
// The second half comes from the reel; its marks say when (ms of the film).
struct Plan {
  unsigned long strike = AttackStart, net = AttackStart, fans = AttackStart, joy = AttackStart,
                last = AttackStart, end = AttackStart + EndCard;
  std::vector<float> crowd;       // seconds of the stands at every 10 ms of the film
  std::vector<float> nets;        // seconds of the film the ball is seen going into the net at
  bool Read(const film::Reel& reel) {
    const auto* marks = reel.motion.Find("marks");
    float v[5];
    if (!marks || !film::Motion::Read(*marks, 0.f, v, 5))
      return false;
    unsigned long* const to[5] = {&strike, &net, &fans, &joy, &last};
    for (int i = 0; i < 5; i++)
      *to[i] = AttackStart + (unsigned long)std::lround(v[i] * 1000.f);
    end = last + EndCard;
    // The stands live on in slow motion: slower than life, never still.
    crowd.assign(end / 10 + 2, 0.f);
    float pace = 1.f, before = 0.f;
    int previous = -1;
    nets.clear();
    for (size_t i = 1; i < crowd.size(); i++) {
      const float t = float(i) * .01f - AttackStart * .001f;
      const int shot = reel.ShotAt(t);
      film::Lens lens;
      float wanted = 1.f;
      if (shot >= 0 && reel.LensAt(shot, t, lens)) {
        if (shot == previous) {
          wanted = std::clamp((lens.scene - before) * 100.f, CrowdSlowest, 1.f);
          if (before < NetLine && lens.scene >= NetLine)
            nets.push_back(float(i) * .01f);
        }
        before = lens.scene;
      }
      previous = shot;
      pace += (wanted - pace) * .08f;
      crowd[i] = crowd[i - 1] + pace * .01f;
    }
    return true;
  }
  float CrowdSeconds(float ms) const {
    if (crowd.size() < 2)
      return ms * .001f;
    const float x = std::clamp(ms * .1f, 0.f, float(crowd.size() - 2));
    const size_t i = size_t(x);
    return crowd[i] + (crowd[i + 1] - crowd[i]) * (x - float(i));
  }
  static constexpr float CrowdSlowest = .62f;
};
// How much the stands are on their feet: songs, a hush before the shot, the roar.
inline float Noise(const Plan& plan, float ms) {
  if (ms < float(AttackStart))
    return 1.f;
  const float attack = .58f + .22f * Smooth((ms - float(AttackStart) - 8000.f) / 4000.f);
  return attack + (1.f - attack) * std::clamp((ms - float(plan.net)) / 900.f, 0.f, 1.f);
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
// Along the first row of a fan club; k 0..1.
inline Shot FanShot(bool away, float k) {
  const unsigned long from = away ? kDescent_ms + kHomeFanShot_ms : kDescent_ms,
                      length = away ? kFanShots_ms - kHomeFanShot_ms : kHomeFanShot_ms;
  return ShotOf(SampleFanShot(from + (unsigned long)(std::clamp(k, 0.f, 1.f) * float(length - 20))));
}
// The life of a hand that holds the camera: slow, a centimetre or two, never a shake.
inline Vector3 Hand(float seconds, float amount) {
  return Vector3(std::sin(seconds * 1.7f) + .4f * std::sin(seconds * 4.3f),
                 .8f * std::cos(seconds * 1.3f), .6f * std::sin(seconds * 2.3f + 1.f)) * amount;
}
// Stadium: down over the bowl in one long curve, from under the roof to the grass; it ends low,
// looking along the pitch at the stand of the fan clubs.
inline Shot StadiumShot(float t) {
  Shot s;
  const float x = (t - float(TitleEnd)) / float(StadiumEnd - TitleEnd);
  const float k = Smooth(x), fall = 1.f - (1.f - k) * (1.f - k);
  const float angle = -2.55f + 1.15f * k, radius = 58.f - 27.f * k;
  s.eye = Vector3(std::cos(angle) * radius, std::sin(angle) * radius, 33.f - 28.5f * fall);
  s.focus = Vector3(4.f * k, 6.f + 26.f * k, 1.f + 5.5f * k);
  s.fov = 58 - 8 * k;
  return s;
}
// ---- walk-out: two columns ----------------------------------------------------------------------
// The pace of the recorded walks (film_scenes.py, walkers); every man walks his own way at it.
constexpr float WalkSpeed = 1.25f, WalkGap = 1.62f, WalkLead = -19.0f;
constexpr int WalkCount = 5;  // recorded walks: long ones, no step in them is played twice (2027.57.2)
inline float WalkDistance(float seconds) {
  return std::max(0.f, seconds) * WalkSpeed;
}
struct WalkPlace {
  Vector3 position;  // at the first moment of the shot
  int walk = 0;      // whose walk
  float from = 0;    // and where in it (seconds)
};
// team 0 (home) walks on the left, team 1 on the right; order 0 leads. Only the two teams: nobody
// stands between the lens and the captains.
inline WalkPlace WalkoutPlace(int team, int order, unsigned seed) {
  WalkPlace p;
  // Small personal variation: no two players walk on an exact rail.
  p.position = Vector3((team == 0 ? -1.18f : 1.18f) + (float((seed >> 3) % 100) - 50.f) * .0024f,
                       WalkLead - order * WalkGap + (order ? (float((seed >> 11) % 100) - 50.f) * .0032f : 0.f), 0);
  // Neighbours in the column and across it never walk the same recording; who shares one is five
  // places further back and at another step of it.
  p.walk = (order * 2 + team * 2) % WalkCount;
  p.from = float(order / WalkCount) * .57f + float((seed >> 22) % 40) * .02f;
  return p;
}
// Places in the home column: Ronaldo leads, the goalkeeper behind him, then the other stars with
// a team mate between them, so that nobody stands behind a face in close-up.
inline int WalkOrder(int star) {
  constexpr int order[StarCount] = {8, 6, 4, 2, 0};
  return star < 0 || star >= StarCount ? -1 : order[star];
}
// From the front, on the axis of the two columns, close to the grass: the captains side by side and
// both teams behind them; the lens draws back with them and rises to their eyes.
inline Shot WalkFrontShot(float seconds) {
  Shot s;
  const float lead = WalkLead + WalkDistance(seconds), k = Smooth(seconds / 2.55f);
  s.eye = Vector3(.45f - .45f * k, lead + 7.4f - .8f * k, .30f + .80f * k);
  s.focus = Vector3(0, lead - 2.f, 1.12f + .06f * k);
  s.fov = 31.f + 2.f * k;
  return s;
}
// From the side: the lens overtakes both teams - faces and shoulders go by - until it looks back at
// the captains and the two lines behind them, with the stand and its flags above.
inline Shot WalkSideShot(float seconds) {
  Shot s;
  const float lead = WalkLead + WalkDistance(seconds + (WalkFrontEnd - WalkStart) * .001f);
  const float x = std::clamp(seconds / 2.55f, 0.f, 1.f), k = .5f * x + .5f * Smooth(x);
  s.eye = Vector3(-4.5f + .5f * k, lead - 8.6f + 13.2f * k, 1.22f + .85f * k * k);
  s.focus = Vector3(.1f, lead - 6.6f + 4.4f * k, 1.22f + .12f * k);
  s.fov = 42.f - 4.f * k;
  return s;
}
// A star in close-up while he walks. `at`: where he is, `height`: his own. The lens is long and
// near his eyes; every one of the five has its own angle and its own slow move.
inline Shot StarWalkShot(int star, const Vector3& at, float height, float seconds) {
  Shot s;
  const unsigned long length = StarShot + (star == int(StarCount) - 1 ? LastStarStays : 0);
  const float k = Smooth(seconds / (length * .001f));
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
}  // namespace trailer
}  // namespace ufg
