// UFG_MODIFIED_NOTICE: UFG Football 2027 walk of a sent-off player, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include "filmmotion.hpp"
// 2027.57: what happens to a man after the red card, as a short film of three shots: his reaction,
// the walk with the head down (the lens moves back in front of him), and the way to the tunnel seen
// from behind. Then the picture closes, he is gone, and it opens again on the restart.
// Bodies come from media/film/sent_off.ufm; the lens is a pure function of the same time.
namespace ufg {
namespace sentoff {
constexpr int CutIn = 170;       // ms from the end of the card clip to the first shot
constexpr int WalkCut = 3250;    // the second shot
constexpr int TunnelCut = 6900;  // the third
constexpr int Dark = 10700;      // the picture is closed: he leaves the match here
constexpr int CloseTime = 850, DarkHold = 320;  // ms the picture takes to close / stays closed
constexpr int SkipAfter = 900;   // a tap closes the picture early, but not at once
constexpr int SkipClose = 380;

struct Lens {
  Vector3 eye, focus;
  float fov = 30.f;
};
inline Vector3 Turned(const Vector3& v, float yaw) {
  const float c = std::cos(yaw), s = std::sin(yaw);
  return Vector3(v.coords[0] * c - v.coords[1] * s, v.coords[0] * s + v.coords[1] * c, v.coords[2]);
}
// The yaw that turns the direction of a track (0, -1) to `direction`.
inline float YawTo(const Vector3& direction) {
  return std::atan2(direction.coords[1], direction.coords[0]) + 1.5707963f;
}
inline int ShotAt(int ms) { return ms < CutIn ? 0 : ms < WalkCut ? 1 : ms < TunnelCut ? 2 : 3; }

struct Scene {
  bool active = false;
  int playerID = -1;
  unsigned long start_ms = 0, dark_ms = 0;
  int skip = -1;               // ms of the scene when the owner tapped
  Vector3 place[4];            // [shot] where his track is laid
  float yaw[4] = {0, 0, 0, 0};
  float side = 1.f;            // on which side of him the lens stands

  // `at`: where he was shown the card, `toReferee`: from him to the referee, `ground`: half sizes.
  void Start(int id, unsigned long now, Vector3 at, Vector3 toReferee, float halfW, float halfH) {
    *this = Scene();
    active = true;
    playerID = id;
    start_ms = now;
    dark_ms = now + Dark;
    at.coords[2] = 0.f;
    // First he turns away from the referee, to the side of the main stand (y < 0).
    const float to = YawTo(toReferee);
    const Vector3 left = Turned(Vector3(0, -1, 0), to + 1.25f), right = Turned(Vector3(0, -1, 0), to - 1.25f);
    side = left.coords[1] < right.coords[1] ? 1.f : -1.f;
    place[1] = at;
    yaw[1] = to + 1.25f * side;
    // Then along the pitch towards the tunnel, with the far stand behind him.
    place[2] = Vector3(std::clamp(at.coords[0], -halfW * .62f, halfW * .62f),
                       std::clamp(at.coords[1] - 4.f, -halfH * .30f, halfH * .45f), 0.f);
    yaw[2] = YawTo(Vector3(-place[2].coords[0] * .55f, -halfH - 6.f - place[2].coords[1], 0.f));
    // Last to the line in front of the main stand.
    place[3] = Vector3(place[2].coords[0] * .25f, -halfH + 2.7f, 0.f);  // he crosses the line before the dark
    yaw[3] = YawTo(Vector3(-place[3].coords[0] * .1f, -1.f, 0.f));
  }
  // `now` in the darkness and later: he is out of the match.
  bool Over(unsigned long now) const { return !active || now >= dark_ms; }
  int Shot(int ms) const { return ShotAt(ms); }
  const char* TrackName(int shot) const { return shot == 1 ? "anger" : "walk"; }
  float TrackTime(int shot, int ms) const {
    return shot == 1 ? (ms - CutIn) * .001f : shot == 2 ? .6f + (ms - WalkCut) * .001f
                                                        : 6.3f + (ms - TunnelCut) * .001f;
  }
  // Where the track begins so that he passes `place` as the shot begins.
  Vector3 Origin(const film::Motion& motion, int shot) const {
    film::Pose first;
    const film::Track* t = motion.Find(TrackName(shot));
    if (!t || !film::Motion::Sample(*t, TrackTime(shot, shot == 1 ? CutIn : shot == 2 ? WalkCut : TunnelCut), first))
      return place[shot];
    first.root.coords[2] = 0.f;
    return place[shot] - Turned(first.root, yaw[shot]);
  }
  // The place of his chest, steadied over a second: the lens follows a man, not every step.
  Vector3 Steady(const film::Motion& motion, int shot, int ms, float window) const {
    const film::Track* t = motion.Find(TrackName(shot));
    if (!t)
      return place[shot];
    Vector3 sum(0, 0, 0);
    for (int i = -4; i <= 4; i++) {
      film::Pose p;
      film::Motion::Sample(*t, TrackTime(shot, ms) + window * i / 8.f, p);
      sum += p.root;
    }
    sum = sum * (1.f / 9.f);
    sum.coords[2] = 0.f;
    return Origin(motion, shot) + Turned(sum, yaw[shot]);
  }
  Lens LensAt(const film::Motion& motion, int ms, float height) const {
    const int shot = std::max(1, ShotAt(ms));
    const float t = std::max(0.f, (ms - (shot == 1 ? CutIn : shot == 2 ? WalkCut : TunnelCut)) * .001f);
    const Vector3 man = Steady(motion, shot, ms, 1.f);
    // A living hand holds the camera: slow, small, never the same twice.
    const Vector3 hand(.018f * std::sin(t * 1.9f) + .010f * std::sin(t * 3.7f + 1.f),
                       .018f * std::sin(t * 1.6f + 2.f), .012f * std::sin(t * 2.3f + .5f));
    const float k = height / 1.8f;
    Lens lens;
    if (shot == 1) {
      const float push = std::min(1.f, t / 3.2f);
      const Vector3 from = Turned(Vector3(side * (1.9f - .3f * push), -3.6f + .7f * push, 0), yaw[1]);
      lens.eye = man + from + Vector3(0, 0, 1.45f) + hand;
      lens.focus = man + Vector3(0, 0, 1.36f * k) + hand * .5f;
      lens.fov = 33.f;
    } else if (shot == 2) {
      // From the boots to the bowed head, then closer to the face.
      const float k2 = std::min(1.f, t / 3.65f), ease = k2 * k2 * (3.f - 2.f * k2);
      const Vector3 from = Turned(Vector3(-side * (1.25f - .75f * ease), -5.3f + 1.9f * ease, 0), yaw[2]);
      lens.eye = man + from + Vector3(0, 0, .72f + .50f * ease) + hand;
      lens.focus = man + Vector3(0, 0, (.98f + .30f * ease) * k) + hand * .5f;
      lens.fov = 34.f;
    } else {
      const float k3 = std::min(1.f, t / 3.8f), ease = k3 * k3 * (3.f - 2.f * k3);
      const Vector3 from = Turned(Vector3(side * (1.5f - .9f * ease), 4.6f, 0), yaw[3]);
      lens.eye = place[3] + from + Vector3(0, 0, .62f + .75f * ease) + hand;
      lens.focus = man + Vector3(0, 0, .98f * k + .22f * ease) + hand * .5f;
      lens.fov = 38.f;
    }
    return lens;
  }
};
}  // namespace sentoff
}  // namespace ufg
