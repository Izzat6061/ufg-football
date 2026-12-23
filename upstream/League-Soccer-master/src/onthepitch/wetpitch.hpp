// UFG_MODIFIED_NOTICE: Playing in the rain for UFG Football Android, 2026-12-23.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>
// 2027.60: what rain does to a match. Until now it was a screen effect and a slicker ball; here is
// everything the ball, the boots and the picture have to agree on: how hard it falls, where water
// stands on the grass, what the studs still hold, and the splashes.
namespace ufg::wet {
// How hard it falls now: a shower comes and goes, never faster than the eye would believe.
inline float Fall(float peak, float seconds) {
  const float gust = .5f * std::sin(seconds * .047f + 1.3f) + .5f * std::sin(seconds * .113f);
  return std::clamp(peak * (.86f + .14f * gust), 0.f, 1.f);
}
// Water standing between the blades at (x, y), 0..1: a few shallow places a couple of metres wide,
// most of all in the worn goal mouths, and only in heavy rain. The turf shader (ufgWater in
// mobile.frag) and the splashes use the same formula, so the ball slows where the water is seen.
// 2027.62: the hollows never change, so the shader reads their depth from a picture (mobile_turf_map.hpp).
inline float WaterLevel(float x, float y) {
  const float broad = std::sin(x * .31f + 1.7f * std::sin(y * .23f + .6f)) *
                      std::sin(y * .37f + 1.3f * std::sin(x * .19f + 2.1f));
  const float fine = std::sin(x * .83f + 2.f * std::sin(y * .51f)) *
                     std::sin(y * .71f - 1.2f * std::sin(x * .44f));
  const float gx = (std::fabs(x) - 50.f) * .24f, gy = y * .20f;
  return broad + .45f * fine + .35f * std::exp(-gx * gx - gy * gy);
}
inline float Water(float x, float y, float rain) {
  if (rain <= .6f)
    return 0.f;
  const float level = WaterLevel(x, y);
  const float t = std::clamp((level - (1.82f - rain)) / .35f, 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}
// What is left of the friction of dry grass: the ball skids over a wet pitch, standing water holds it.
inline float RollingFriction(float wetness, float water = 0.f) {
  const float film = 1.f - .5f * std::clamp(wetness, 0.f, 1.f);
  return film + (1.25f - film) * std::clamp(water, 0.f, 1.f);
}
// The studs hold a little less: turns and stops are wider, the player still answers at once.
inline float Grip(float wetness) { return 1.f - .13f * std::clamp(wetness, 0.f, 1.f); }
// A boot that goes away under a man who turns at full pace. `load` is the share of the grip he uses
// (1 = all of it). The strain has to last, so an ordinary turn never does it.
struct Footing {
  float strain = 0.f;
  bool Slips(float load, float speed, float wetness, float seconds) {
    if (wetness < .6f || speed < 5.8f || load < .90f) {
      strain = std::max(0.f, strain - seconds * 2.f);
      return false;
    }
    strain += seconds;
    if (strain < .20f)
      return false;
    strain = 0.f;
    return true;
  }
};
// Water thrown up by the ball, a boot or a sliding man; drawn by mobile_rain.cpp.
struct Splash {
  float x = 0, y = 0, z = 0;     // where
  float vx = 0, vy = 0, vz = 0;  // m/s
  float at = -100;               // seconds, the clock of the match
  float strength = 0;            // 0..1
};
class Splashes {
 public:
  static constexpr int kCount = 48;
  static constexpr float kLife = .42f;  // seconds a drop is in the air
  void Add(const Splash& splash) {
    std::lock_guard<std::mutex> lock(mutex);
    ring[next] = splash;
    next = (next + 1) % kCount;
  }
  // Those still in the air at `now`.
  int Copy(float now, std::array<Splash, kCount>& out) const {
    std::lock_guard<std::mutex> lock(mutex);
    int count = 0;
    for (const Splash& s : ring)
      if (s.at <= now && now - s.at < kLife)
        out[count++] = s;
    return count;
  }

 private:
  mutable std::mutex mutex;
  std::array<Splash, kCount> ring{};
  int next = 0;
};
inline Splashes splashes;
}  // namespace ufg::wet
