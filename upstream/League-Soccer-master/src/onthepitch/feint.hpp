// UFG_MODIFIED_NOTICE: Feints of the match for UFG Football Android, 2026-12-22; see MODIFICATIONS.md.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "base/math/vector3.hpp"

// 2027.58: stepovers, the drop of the shoulder and the rainbow flick. The clips are made by
// tools/mocap/feints.py; the man is moved by the clip, the ball is led along the places the clip
// knows until it leaves the boot, and from then on it is an ordinary ball. The rules are here, the
// engine side is in humanoid.cpp (Humanoid::*Feint*).
namespace ufg {
using blunted::Vector3;

// The numbers are the specialvar1 of the clips.
enum class Feint { None = 0, Step = 41, DoubleStep = 42, Drop = 43, Rainbow = 44 };
constexpr int kFeintAsk_ms = 550;        // how long he waits for the ball to be at his feet
constexpr int kFeintFade = 26;           // frames in which the ball comes from where it is
constexpr float kFeintLost = 1.05f;      // metres from its place: somebody else has it
constexpr float kFeintStick = .3f;       // how far the stick is pushed to say which side

inline bool IsFeint(int specialVar) {
  return specialVar >= int(Feint::Step) && specialVar <= int(Feint::Rainbow);
}

// The places of the ball in the frame of the clip, every fourth frame.
struct FeintTrack {
  static constexpr int Step = 4;
  std::vector<Vector3> places;
  int release = 0;  // the frame the ball leaves the boot
  float speed = 4.f;
  bool Good() const { return places.size() > 2 && release > 0; }
  Vector3 At(int frame) const {
    if (places.empty())
      return Vector3(0);
    const float x = float(std::clamp(frame, 0, release)) / Step;
    const std::size_t i = std::min(std::size_t(x), places.size() - 1);
    const std::size_t j = std::min(i + 1, places.size() - 1);
    // the last place is that of the release itself, wherever it lies between two of them
    const float from = float(i) * Step, to = std::min(float(i + 1) * Step, float(release));
    const float u = to > from ? std::clamp((float(frame) - from) / (to - from), 0.f, 1.f) : 0.f;
    return places[i] * (1.f - u) + places[j] * u;
  }
};

inline FeintTrack ReadFeintTrack(const std::string& places, const std::string& release,
                                 const std::string& speed, bool mirrored) {
  FeintTrack track;
  const char* at = places.c_str();
  for (;;) {
    float v[3];
    int n = 0;
    for (; n < 3; n++) {
      char* end = nullptr;
      v[n] = std::strtof(at, &end);
      if (end == at || !std::isfinite(v[n]))
        break;
      at = end;
    }
    if (n < 3)
      break;
    track.places.push_back(Vector3(mirrored ? -v[0] : v[0], v[1], v[2]));
  }
  track.release = std::max(0, std::atoi(release.c_str()));
  const float pace = float(std::atof(speed.c_str()));
  track.speed = pace > .5f ? pace : 4.f;
  // a clip that says more than it has: the ball leaves at its last place
  if (!track.places.empty())
    track.release = std::min(track.release, int(track.places.size() - 1) * FeintTrack::Step);
  return track;
}

// Which one: the first dribblers of a team have their own, two stepovers for a right-footed man and
// the drop of the shoulder for a left-footed one; the others know one stepover, and nobody makes two
// with a man in his face.
inline Feint SidewaysFeint(float dribble, bool leftFooted, float rival) {
  if (dribble < .68f || rival < 1.5f)
    return Feint::Step;
  return leftFooted ? Feint::Drop : Feint::DoubleStep;
}

// May he start it now? Where the ball is from him: ahead, aside, height (m), and how much faster it
// goes than he does (m/s).
inline bool FeintBallReady(Feint kind, float ahead, float aside, float height, float faster) {
  if (kind == Feint::None || height > .32f)
    return false;
  const float near = kind == Feint::Rainbow ? -.05f : .02f;
  return ahead > near && ahead < 1.45f && std::fabs(aside) < .62f && std::fabs(faster) < 4.6f;
}

// What is left of the gap between the ball and its place in the clip.
inline float FeintGap(int frame) {
  const float u = std::clamp(float(frame) / kFeintFade, 0.f, 1.f);
  return 1.f - u * u * (3.f - 2.f * u);
}

// He comes faster or slower than the clip: the steps take up to a fifth of it, the rest dies out.
struct FeintPace {
  float scale = 1.f, rest = 0.f;  // m/s
  // metres on top of the clip at a frame
  float Rest(int frame) const {
    constexpr float tau = .24f;
    return rest * tau * (1.f - std::exp(-float(frame) * .01f / tau));
  }
};
inline FeintPace PaceOfFeint(float speed, float clip) {
  FeintPace pace;
  pace.scale = std::clamp(speed / std::max(clip, .5f), .82f, 1.2f);
  pace.rest = std::clamp(speed - pace.scale * clip, -3.5f, 3.5f);
  return pace;
}

// Does an opponent fall for it? `eye`: his tackling and reaction 0..1, `level`: of a computer side
// (CpuProfile::tackle, about -.2 .. .2), `distance` in metres, `luck` 0..1.
inline bool FeintFools(Feint kind, float dribble, float eye, float level, float distance, float luck) {
  if (distance > 4.4f)
    return false;
  const auto unit = [](float v) { return std::clamp(v, 0.f, 1.f); };
  float chance = .50f + .62f * unit(dribble) - .48f * unit(eye) - .8f * level;
  chance += kind == Feint::DoubleStep ? .07f : kind == Feint::Drop ? .09f : kind == Feint::Rainbow ? .12f : 0.f;
  // too far away to be worried, or so near that he only has to put his foot in
  chance -= distance > 3.2f ? .18f : distance < 1.f ? .16f : 0.f;
  return luck < std::clamp(chance, .12f, .94f);
}
// When he goes the wrong way and for how long after the ball is away (ms).
inline int FeintFallsAfter_ms(float eye) {
  return 170 + int(std::lround(140.f * std::clamp(eye, 0.f, 1.f)));
}
inline int FeintStaysFooled_ms(float dribble, float eye) {
  return std::clamp(int(std::lround(300.f + 420.f * dribble - 330.f * eye)), 140, 560);
}

// The flick: up over his own head and down in front of the place he will be. It starts behind him, so
// it has to climb before it catches him up: `faster` is how much quicker than his run it goes.
// A poor dribbler sends it longer and to a side (`luck` 0..1, `turn` -1..1).
constexpr float kFlickFaster = 1.45f;
struct FeintFlick {
  float seconds = 1.38f, metres = 6.f, aside = 0.f;  // aside: radians
};
inline FeintFlick FlickOf(float speed, float dribble, float luck, float turn) {
  FeintFlick flick;
  const float miss = std::clamp(.92f - dribble, .04f, .6f);
  flick.seconds = 1.38f + .14f * miss * luck;
  flick.metres = (std::clamp(speed, 1.5f, 6.5f) + kFlickFaster + 1.2f * miss * luck) * flick.seconds;
  flick.aside = turn * miss * .3f;
  return flick;
}

// Its height `t` seconds after the heel sent it from the height `from` (without the air).
inline float FlickHeight(const FeintFlick& flick, float from, float t) {
  const float up = (.11f - from) / flick.seconds + 4.905f * flick.seconds;
  return from + up * t - 4.905f * t * t;
}

// The computer: how often a carrier who has decided to take his man on makes a feint of it, once in
// every look at it (two or three a second).
inline float CpuFeintChance(float dribble, float drive, float distance) {
  if (dribble < .55f || distance < 1.7f || distance > 4.f)
    return 0.f;
  return std::clamp((dribble - .5f) * .75f + .06f * drive, 0.f, .33f);
}
}  // namespace ufg
