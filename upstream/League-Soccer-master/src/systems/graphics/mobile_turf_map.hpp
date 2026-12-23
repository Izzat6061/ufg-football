// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-23.
// 2027.62: what lies in the lawn and never changes - the light and dark patches, the worn places, the
// hollows where rain stands, the clumps of the blades. The shader used to work all of it out again for
// every pixel of every picture (a quarter of the lawn's cost, a third in the rain); now it is worked
// out once and read from one small picture of the whole ground.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../../onthepitch/wetpitch.hpp"
namespace ufg::turf {
// The picture covers 128 x 96 m around the centre spot (ufgTurfMap in mobile.frag).
constexpr float kMapWidth = 128.f, kMapHeight = 96.f;
constexpr int kMapSize = 512;
// The value noise of mobile.frag (turfNoise).
inline float Hash(int x, int y) {
  const double s = std::sin(x * 127.1 + y * 311.7) * 43758.5453;
  return float(s - std::floor(s));
}
inline float Noise(float x, float y) {
  const float ix = std::floor(x), iy = std::floor(y);
  float fx = x - ix, fy = y - iy;
  fx = fx * fx * (3.f - 2.f * fx);
  fy = fy * fy * (3.f - 2.f * fy);
  const int i = int(ix), j = int(iy);
  const float a = Hash(i, j), b = Hash(i + 1, j), c = Hash(i, j + 1), d = Hash(i + 1, j + 1);
  return (a + (b - a) * fx) * (1.f - fy) + (c + (d - c) * fx) * fy;
}
struct Ground {
  float tone;   // -.06 .. .06: patches of 8-25 m and clumps of 3-6 m
  float wear;   // 0..1: the goal mouths and the centre circle
  float level;  // of the water (wetpitch.hpp)
  float clump;  // 0..1: what breaks up the mirror of the wet blades
};
inline Ground At(float x, float y) {
  Ground g;
  g.tone = (Noise(x * .07f, y * .07f) - .5f) * .07f +
           (Noise(x * .23f + 17.f, y * .23f + 5.f) - .5f) * .05f;
  const float mx = (x - std::copysign(49.f, x)) * .26f, my = y * .19f;
  const float cx = x * .17f, cy = y * .17f;
  g.wear = std::min(1.f, std::exp(-mx * mx - my * my) + .5f * std::exp(-cx * cx - cy * cy));
  g.level = wet::WaterLevel(x, y);
  g.clump = Noise(x * 1.3f, y * 1.7f);
  return g;
}
inline std::uint8_t Byte(float v) {
  return std::uint8_t(std::clamp(v, 0.f, 1.f) * 255.f + .5f);
}
// Red: tone, green: wear, blue: level of the water (-1.5 .. 1.9), alpha: clumps.
inline std::vector<std::uint8_t> BuildMap(int size = kMapSize) {
  std::vector<std::uint8_t> map(size_t(size) * size * 4);
  std::uint8_t* out = map.data();
  for (int row = 0; row < size; ++row)
    for (int column = 0; column < size; ++column, out += 4) {
      const Ground g = At(((column + .5f) / size - .5f) * kMapWidth, ((row + .5f) / size - .5f) * kMapHeight);
      out[0] = Byte(g.tone / .12f + .5f);
      out[1] = Byte(g.wear);
      out[2] = Byte((g.level + 1.5f) / 3.4f);
      out[3] = Byte(g.clump);
    }
  return map;
}
}  // namespace ufg::turf
