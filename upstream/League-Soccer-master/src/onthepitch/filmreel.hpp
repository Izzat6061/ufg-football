// UFG_MODIFIED_NOTICE: UFG Football 2027 film reel, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "filmmotion.hpp"
// 2027.57: a directed scene: the bodies of filmmotion.hpp and, with them, the shots. A shot is a
// track "camNN" on the clock of the film: eye, focus, field of view and the second of the scene it
// shows, so slow motion is a property of the shot and never of the game.
namespace ufg {
namespace film {
struct Lens {
  Vector3 eye, focus;
  float fov = 40.f, scene = 0.f;
};
class Reel {
public:
  static constexpr float Spare = .12f;  // every shot is recorded a little longer than it is shown
  static constexpr float Seam = .05f;   // a shorter hole between two shots is a cut, not a gap
  bool Load(const std::string& path) { return motion.Load(path) && Cut(); }
  bool Parse(const std::vector<std::uint8_t>& data) { return motion.Parse(data) && Cut(); }
  bool Loaded() const { return !shots.empty(); }
  int ShotCount() const { return int(shots.size()); }
  float Start(int shot) const { return motion.tracks[shots[shot]].start; }
  float End(int shot) const { return motion.tracks[shots[shot]].End() - Spare; }
  float End() const { return shots.empty() ? 0.f : End(ShotCount() - 1); }
  // The shot on the screen at a second of the film; -1: none (before, after, or a gap between two).
  int ShotAt(float seconds) const {
    int found = -1;
    for (int i = 0; i < ShotCount(); i++)
      if (seconds >= Start(i) - 1e-4f)
        found = i;
    if (found < 0 || seconds < End(found) + 1e-3f)
      return found;
    // The keys lie 20 ms apart, so a shot may end some milliseconds before the next one starts: it
    // stays until then (it is recorded longer than shown), or one frame would have no lens at all.
    return found + 1 < ShotCount() && Start(found + 1) - End(found) < Seam ? found : -1;
  }
  bool LensAt(int shot, float seconds, Lens& out) const {
    float v[8];
    if (shot < 0 || shot >= ShotCount() || !Motion::Read(motion.tracks[shots[shot]], seconds, v, 8))
      return false;
    out.eye = Vector3(v[0], v[1], v[2]);
    out.focus = Vector3(v[3], v[4], v[5]);
    out.fov = v[6];
    out.scene = v[7];
    return true;
  }
  // The body `name` at a second of the scene; false when he is not in it then.
  bool Body(const Track* track, float scene, Pose& out) const {
    return track && scene >= track->start - .02f && scene <= track->End() + .02f &&
           Motion::Sample(*track, scene, out);
  }
  Motion motion;

private:
  bool Cut() {
    shots.clear();
    for (size_t i = 0; i < motion.tracks.size(); i++)
      if (motion.tracks[i].name.compare(0, 3, "cam") == 0 && motion.tracks[i].values >= 8)
        shots.push_back(i);
    std::sort(shots.begin(), shots.end(),
              [&](size_t a, size_t b) { return motion.tracks[a].start < motion.tracks[b].start; });
    return !shots.empty();
  }
  std::vector<size_t> shots;
};
}  // namespace film
}  // namespace ufg
