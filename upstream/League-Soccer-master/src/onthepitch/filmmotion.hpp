// UFG_MODIFIED_NOTICE: UFG Football 2027 film motion player, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "base/math/quaternion.hpp"
#include "base/math/vector3.hpp"
// 2027.57: whole performances recorded from living people (tools/mocap/film_scenes.py), played as a
// pure function of time. The body of an actor is put straight from the track for the moment of the
// drawn frame, so it moves as smoothly as the display does, whatever the simulation is doing.
namespace ufg {
using blunted::Quaternion;
using blunted::Vector3;
namespace film {
constexpr int BoneCount = 13;
inline const char* BoneName(int bone) {
  static const char* const names[BoneCount] = {
      "body",       "middle",      "neck",      "left_shoulder", "right_shoulder", "left_elbow", "right_elbow",
      "left_thigh", "right_thigh", "left_knee", "right_knee",    "left_ankle",     "right_ankle"};
  return names[bone];
}
constexpr float PelvisHeight = .96f;
// Rest places of the joints in their parents (as ufg_mocap.py OFFSETS).
inline Vector3 JointOffset(int bone) {
  static const float o[BoneCount][3] = {{0.f, 0.f, 0.96f}, {0.f, 0.f, 0.15f}, {0.f, -0.03f, 0.5f}, {0.16f, -0.01f, 0.48f}, {-0.16f, -0.01f, 0.48f}, {-0.01f, 0.f, -0.33f}, {0.01f, 0.f, -0.33f}, {0.087f, 0.f, -0.01f}, {-0.087f, 0.f, -0.01f}, {0.f, 0.f, -0.42f}, {0.f, 0.f, -0.42f}, {0.f, -0.04f, -0.44f}, {0.f, -0.04f, -0.44f}};
  return Vector3(o[bone][0], o[bone][1], o[bone][2]);
}

struct Pose {
  Vector3 root;  // offset of the pelvis from its rest place (0, 0, .96), metres
  Quaternion q[BoneCount];
};

struct Track {
  std::string name;
  float start = 0.f;  // second of the scene of the first key
  int rate = 50, count = 0, bones = 0;
  // Bodies: per key the root (three 16 bit parts of its own box), then a quaternion (1/32767) per
  // bone. Lenses and clocks (`values` > 0): that many floats per key.
  int values = 0;
  float origin[3] = {0, 0, 0}, scale[3] = {0, 0, 0};
  std::vector<std::int16_t> keys;
  std::vector<float> numbers;
  float End() const { return start + (count > 0 ? float(count - 1) / float(rate) : 0.f); }
};

inline float Cubic(float a, float b, float c, float d, float t) {
  return b + .5f * t * (c - a + t * (2.f * a - 5.f * b + 4.f * c - d + t * (3.f * (b - c) + d - a)));
}

class Motion {
public:
  bool Loaded() const { return !tracks.empty(); }
  // "UFGM", version 2 (little endian, as every device this runs on).
  bool Parse(const std::vector<std::uint8_t>& data) {
    tracks.clear();
    size_t at = 0;
    const auto take = [&](void* to, size_t n) {
      if (at + n > data.size())
        return false;
      std::memcpy(to, data.data() + at, n);
      at += n;
      return true;
    };
    char magic[4];
    std::uint16_t version = 0, count = 0;
    if (!take(magic, 4) || std::memcmp(magic, "UFGM", 4) != 0 || !take(&version, 2) || version != 2 ||
        !take(&count, 2) || count > 256)
      return false;
    for (int i = 0; i < count; i++) {
      Track t;
      char name[17] = {};
      std::uint16_t head[4];
      if (!take(name, 16) || !take(&t.start, 4) || !take(head, 8) || !take(t.origin, 12) ||
          !take(t.scale, 12) || head[0] == 0 || head[1] == 0 || head[2] > BoneCount || head[3] > 16 ||
          (head[2] == 0) == (head[3] == 0)) {
        tracks.clear();
        return false;
      }
      t.name = name;
      t.rate = head[0];
      t.count = head[1];
      t.bones = head[2];
      t.values = head[3];
      t.keys.resize(t.values ? 0 : size_t(t.count) * (3 + 4 * t.bones));
      t.numbers.resize(size_t(t.count) * t.values);
      if (!take(t.keys.data(), t.keys.size() * 2) || !take(t.numbers.data(), t.numbers.size() * 4)) {
        tracks.clear();
        return false;
      }
      tracks.push_back(std::move(t));
    }
    return true;
  }
  bool Load(const std::string& path) {
    SDL_RWops* file = SDL_RWFromFile(path.c_str(), "rb");
    if (!file)
      return false;
    const Sint64 size = SDL_RWsize(file);
    std::vector<std::uint8_t> data(size > 0 && size < (16 << 20) ? size_t(size) : 0);
    size_t got = 0;
    while (got < data.size()) {
      const size_t n = SDL_RWread(file, data.data() + got, 1, data.size() - got);
      if (!n)
        break;
      got += n;
    }
    SDL_RWclose(file);
    return got == data.size() && !data.empty() && Parse(data);
  }
  const Track* Find(const std::string& name) const {
    for (const auto& t : tracks)
      if (t.name == name)
        return &t;
    return nullptr;
  }
  // The pose at a second of the scene; before and after the track its first / last key.
  static bool Sample(const Track& t, float seconds, Pose& out) {
    if (t.count < 1 || !t.bones)
      return false;
    const float x = std::clamp((seconds - t.start) * float(t.rate), 0.f, float(t.count - 1));
    const int i = std::min(int(x), std::max(0, t.count - 2));
    const float f = x - float(i);
    const int stride = 3 + 4 * t.bones;
    const std::int16_t* k[4];
    for (int j = 0; j < 4; j++)
      k[j] = t.keys.data() + size_t(std::clamp(i - 1 + j, 0, t.count - 1)) * stride;
    for (int c = 0; c < 3; c++)
      out.root.coords[c] = Cubic(k[0][c], k[1][c], k[2][c], k[3][c], f) * t.scale[c] + t.origin[c];
    for (int b = 0; b < t.bones; b++) {
      float v[4];
      const int o = 3 + 4 * b;
      for (int c = 0; c < 4; c++)
        v[c] = Cubic(k[0][o + c], k[1][o + c], k[2][o + c], k[3][o + c], f);
      const float n = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]);
      for (int c = 0; c < 4; c++)
        out.q[b].elements[c] = n > 1.f ? v[c] / n : (c == 3 ? 1.f : 0.f);
    }
    return true;
  }
  // A lens or a clock: `count` floats at a second; before and after the track the first / last key.
  static bool Read(const Track& t, float seconds, float* out, int count) {
    if (t.count < 1 || t.values < count)
      return false;
    const float x = std::clamp((seconds - t.start) * float(t.rate), 0.f, float(t.count - 1));
    const int i = std::min(int(x), std::max(0, t.count - 2));
    const auto key = [&](int k, int c) {
      return t.numbers[size_t(std::clamp(k, 0, t.count - 1)) * t.values + c];
    };
    for (int c = 0; c < count; c++)
      out[c] = Cubic(key(i - 1, c), key(i, c), key(i + 1, c), key(i + 2, c), x - float(i));
    return true;
  }
  std::vector<Track> tracks;
};
}  // namespace film
}  // namespace ufg
