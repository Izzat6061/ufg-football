// UFG_MODIFIED_NOTICE: 20.14 bounded full source-rig data, shared by native goal visual and host QA.
#pragma once
#include "systems/graphics/mobile_player_visual.hpp"
#include <array>
#include <vector>
#include <string>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <stdexcept>
namespace ufg {
struct FullGoalPart {
  std::string texture;
  bool club;
  std::vector<std::array<float, 16>> vertices;
  std::vector<unsigned> indices;
};
struct FullGoalAsset {
  unsigned duration = 0, goal = 0, walk = 0, idle = 0, sprint = 0, kick = 0;
  std::vector<FullGoalPart> parts;
  std::vector<float> motion;
  float Sample(unsigned offset, unsigned count, float frame, unsigned index) const {
    frame = std::clamp(frame, 0.f, float(count - 1));
    unsigned a = unsigned(frame), b = std::min(a + 1, count - 1);
    float f = frame - a;
    return motion[(offset + a) * 624 + index] * (1 - f) + motion[(offset + b) * 624 + index] * f;
  }
  void Palette(float elapsed, float distance, float speed, std::array<float, 624>& output) const {
    const float phase = distance / 1.8f - std::floor(distance / 1.8f);
    float moving = std::clamp(speed / 1.2f, 0.f, 1.f),
          run = std::clamp((speed - 3.3f) / 3.5f, 0.f, 1.f);
    float enter = std::clamp((elapsed + 180.f) / 180.f, 0.f, 1.f);
    enter = enter * enter * (3 - 2 * enter);
    for (unsigned i = 0; i < 624; i++) {
      const float rest = Sample(goal + walk, idle, 0, i),
                  walking = Sample(goal, walk, phase * (walk - 1), i),
                  running = Sample(goal + walk + idle, sprint, phase * (sprint - 1), i);
      const float gait = rest * (1 - moving) + (walking * (1 - run) + running * run) * moving;
      output[i] = elapsed >= -180.f ? gait * (1 - enter) +
                                          Sample(0, goal, std::max(0.f, elapsed) * .06f, i) * enter
                                    : gait;
    }
  }
};
inline FullGoalAsset ParseFullGoal(const std::string& raw) {
  size_t at = 0;
  auto need = [&](size_t n) {
    if (at > raw.size() || n > raw.size() - at)
      throw std::runtime_error("Truncated full goal asset");
  };
  auto u32 = [&]() {
    need(4);
    unsigned v;
    std::memcpy(&v, raw.data() + at, 4);
    at += 4;
    return v;
  };
  auto real = [&]() {
    need(4);
    float v;
    std::memcpy(&v, raw.data() + at, 4);
    at += 4;
    if (!std::isfinite(v))
      throw std::runtime_error("Nonfinite full goal");
    return v;
  };
  need(40);
  if (raw.size() > 12 * 1024 * 1024 || std::memcmp(raw.data(), "UFGFUL1\0", 8))
    throw std::runtime_error("Invalid full goal schema");
  at = 8;
  unsigned count = u32(), bones = u32();
  FullGoalAsset a;
  a.duration = u32();
  a.goal = u32();
  a.walk = u32();
  a.idle = u32();
  a.sprint = u32();
  a.kick = u32();
  if (count < 1 || count > 20 || bones != 52 || a.duration < 1000 || a.duration > 16000 ||
      a.goal < 2 || a.goal > 1000 || a.walk != 61 || a.idle != 121 || a.sprint != 61 ||
      a.kick != 61)
    throw std::runtime_error("Full goal bounds");
  for (unsigned p = 0; p < count; p++) {
    FullGoalPart part;
    unsigned n = u32();
    if (n < 1 || n > 512)
      throw std::runtime_error("Full goal texture bounds");
    need(n);
    part.texture = raw.substr(at, n);
    at += n;
    if (part.texture.find("..") != std::string::npos ||
        part.texture.find("media/objects/players/donor/") != 0)
      throw std::runtime_error("Unsafe full goal path");
    part.club = u32() != 0;
    unsigned nv = u32(), ni = u32();
    if (!nv || nv > 65535 || ni < 3 || ni > 600000 || ni % 3)
      throw std::runtime_error("Full goal topology bounds");
    part.vertices.resize(nv);
    part.indices.resize(ni);
    for (auto& v : part.vertices) {
      for (float& f : v)
        f = real();
      float sum = 0;
      for (int k = 0; k < 4; k++) {
        if (v[8 + k] < 0 || v[8 + k] >= 52 || v[8 + k] != int(v[8 + k]) || v[12 + k] < 0 ||
            v[12 + k] > 1.001f)
          throw std::runtime_error("Full goal weights");
        sum += v[12 + k];
      }
      if (std::fabs(sum - 1) > .001f)
        throw std::runtime_error("Full goal weight sum");
    }
    for (auto& i : part.indices) {
      need(2);
      unsigned short id;
      std::memcpy(&id, raw.data() + at, 2);
      at += 2;
      i = id;
      if (i >= nv)
        throw std::runtime_error("Full goal index");
    }
    a.parts.push_back(std::move(part));
  }
  size_t values = size_t(a.goal + a.walk + a.idle + a.sprint + a.kick) * 624;
  if (raw.size() - at != values * 4)
    throw std::runtime_error("Full goal motion length");
  a.motion.resize(values);
  std::memcpy(a.motion.data(), raw.data() + at, values * 4);
  for (float v : a.motion)
    if (!std::isfinite(v))
      throw std::runtime_error("Full goal pose finite");
  return a;
}
// The output stays local to the presentation geometry. Native player/ball data,
// contacts, currentAnim, controllers and replay buffers are never passed here.
inline void SkinFullGoalHeading(const std::array<float, 16>& v, const std::array<float, 624>& pose,
                                float c, float s, float height, float* xyz, float* normal) {
  float p[3]{}, n[3]{};
  for (int k = 0; k < 4; k++) {
    const unsigned bone = unsigned(v[8 + k]);
    const float w = v[12 + k];
    if (w == 0)
      continue;
    const float* b = pose.data() + bone * 12;
    for (int r = 0; r < 3; r++) {
      p[r] += w * (b[r] * v[0] + b[3 + r] * v[1] + b[6 + r] * v[2] + b[9 + r]);
      n[r] += w * (b[r] * v[3] + b[3 + r] * v[4] + b[6 + r] * v[5]);
    }
  }
  // Same proportions as ufg::MobilePlayerVisualScale (2027.30: life size, as the live bodies).
  p[0] *= height * kPlayerWidthScale;
  p[1] *= height * kPlayerWidthScale;
  p[2] *= height * kPlayerHeightScale;
  n[0] /= kPlayerWidthScale;
  n[1] /= kPlayerWidthScale;
  n[2] /= kPlayerHeightScale;
  xyz[0] = p[0] * c - p[1] * s;
  xyz[1] = p[0] * s + p[1] * c;
  xyz[2] = p[2];
  normal[0] = n[0] * c - n[1] * s;
  normal[1] = n[0] * s + n[1] * c;
  normal[2] = n[2];
  const float length =
      std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
  if (length > 1e-8f)
    for (int r = 0; r < 3; r++)
      normal[r] /= length;
}
inline void SkinFullGoal(const std::array<float, 16>& v, const std::array<float, 624>& pose,
                         float angle, float height, float* xyz, float* normal) {
  SkinFullGoalHeading(v, pose, std::cos(angle), std::sin(angle), height, xyz, normal);
}
}
