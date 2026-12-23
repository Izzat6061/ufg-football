#pragma once
#include <vector>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_map>
// Pinned MIT dependency; implementations are included exactly once by renderer.
#include "../../../../../../project/vendor/meshoptimizer/meshoptimizer.h"
namespace ufg {
struct SkinLod {
  std::vector<unsigned> indices;
  float error = 0;
};
inline bool IsSkinLodStream(const float* data, size_t floats) {
  if (!data || floats % 15 || floats < 150)
    return false;
  const size_t n = floats / 15, stride = n * 3;
  bool articulated = false;
  for (size_t v = 0; v < n; v += std::max(size_t(1), n / 128)) {
    float sum = 0;
    for (int k = 0; k < 3; k++) {
      const float id = data[stride * 3 + v * 3 + k], weight = data[stride * 4 + v * 3 + k];
      if (!std::isfinite(id) || !std::isfinite(weight) || id < 0 || id > 12 ||
          std::fabs(id - std::round(id)) > .001f || weight < 0 || weight > 1.001f)
        return false;
      sum += weight;
      if (weight > .01f && id >= 2)
        articulated = true;
    }
    if (std::fabs(sum - 1.f) > .002f)
      return false;
  }
  return articulated;
}
// 2026.21.3: two levels. Level 1 (player <= ~230 px tall): ~50% of triangles,
// <= 6 mm error; level 2 (<= ~110 px): ~28%, <= 2 cm. Both under ~1 px on screen.
struct SkinLodLevelParams {
  float ratio, maxError;
};
inline SkinLodLevelParams SkinLodParams(int level) {
  // 2026.21.5: the far level used to keep 20% of the triangles with 2 cm error and kicked in
  // for players up to ~107 px tall: on the phone they read as blocky "robots". Far level is
  // now 40% / 8 mm and only for players under ~65 px; mid level keeps 65%.
  // 2027.62: the error is what is seen, not the number of triangles. 3 mm and 8 mm stay under a third
  // of a pixel where the levels are used; the shares went down (65% -> 45%, 40% -> 22%), and the
  // reduction still stops at the error.
  return level >= 2 ? SkinLodLevelParams{.22f, .008f} : SkinLodLevelParams{level == 1 ? .45f : .40f, .003f};
}
inline int SkinLodLevel(float depth, float projectionY, int viewportHeight) {
  if (depth <= 5.f || projectionY <= 0 || viewportHeight <= 0)
    return 0;
  const float conservativeHeight = 2.5f * viewportHeight * projectionY / (2.f * (depth - 2.5f));
  // conservativeHeight assumes a 2.5 m figure (~1.4x a real player's height).
  return conservativeHeight <= 90.f ? 2 : (conservativeHeight <= 240.f ? 1 : 0);
}
inline bool UseSkinLod(float depth, float projectionY, int viewportHeight) {
  if (depth <= 5.f || projectionY <= 0 || viewportHeight <= 0)
    return false;
  const float conservativeHeight = 2.5f * viewportHeight * projectionY / (2.f * (depth - 2.5f));
  return conservativeHeight <= 135.f;
}
inline SkinLod BuildSkinLod(const float* data, size_t floats, const std::vector<unsigned>& input,
                            int start, int count, float targetRatio = .40f,
                            float maxError = .003f) {
  SkinLod result;
  if (!data || floats % 15 || start < 0 || count < 1800 || count % 3 ||
      size_t(start) + count > input.size())
    return result;
  const size_t vertices = floats / 15, stride = vertices * 3;
  if (vertices > 250000)
    return result;
  for (int i = start; i < start + count; i++)
    if (input[i] >= vertices)
      return result;
  // Normal, original UV and all thirteen bone weights are appearance metrics.
  // Skin weights prevent simplification across unrelated moving body regions.
  constexpr size_t attributeCount = 18;
  std::vector<float> attributes(vertices * attributeCount, 0);
  for (size_t v = 0; v < vertices; v++) {
    float* out = attributes.data() + v * attributeCount;
    for (int k = 0; k < 3; k++)
      out[k] = data[stride + v * 3 + k];
    for (int k = 0; k < 2; k++)
      out[3 + k] = data[stride * 2 + v * 3 + k];
    float sum = 0;
    for (int k = 0; k < 3; k++) {
      const float id = data[stride * 3 + v * 3 + k], weight = data[stride * 4 + v * 3 + k];
      if (!std::isfinite(id) || !std::isfinite(weight) || id < 0 || id > 12 ||
          std::fabs(id - std::round(id)) > .001f || weight < 0 || weight > 1.001f)
        return result;
      out[5 + int(std::round(id))] += weight;
      sum += weight;
    }
    if (std::fabs(sum - 1.f) > .002f)
      return result;
  }
  std::array<float, attributeCount> weights{};
  weights.fill(2.f);
  for (int k = 0; k < 3; k++)
    weights[k] = .05f;
  weights[3] = weights[4] = 1.f;
  result.indices.resize(count);
  const unsigned flags =
      meshopt_SimplifyLockBorder | meshopt_SimplifyErrorAbsolute | meshopt_SimplifySparse;
  const size_t n = meshopt_simplifyWithAttributes(
      result.indices.data(), input.data() + start, count, data, vertices, 12, attributes.data(),
      attributeCount * 4, weights.data(), attributeCount, nullptr,
      size_t(count * targetRatio) / 3 * 3, maxError, flags, &result.error);
  if (n < 3 || n >= size_t(count * .94f) || !std::isfinite(result.error) ||
      result.error > maxError * 1.0004f) {
    result.indices.clear();
    return result;
  }
  result.indices.resize(n);
  std::vector<unsigned> reordered(n);
  meshopt_optimizeVertexCache(reordered.data(), result.indices.data(), n, vertices);
  result.indices.swap(reordered);
  return result;
}
// 2027.62: the 3D supporters of the front rows. Their meshes come with three vertices of their own for
// every triangle (65 thousand a head, posed one by one by the vertex shader), as much work for a phone
// as the whole lawn. Level 0 is the same mesh with shared vertices; the others leave out what cannot
// be seen from where the camera is. A vertex carries its number in UV.z (make_supporters.py), so any
// subset of the triangles moves exactly like the whole body.
inline bool IsFanStream(const float* data, size_t floats) {
  if (!data || floats % 15 || floats < 15 * 6000)
    return false;
  const size_t n = floats / 15, stride = n * 3;
  float largest = 0;
  for (size_t v = 0; v < n; v += n / 512 + 1) {
    const float number = data[stride * 2 + v * 3 + 2];
    if (!(number >= 1.f && number < 65536.f) || number != std::round(number))
      return false;
    largest = std::max(largest, number);
  }
  return largest > 1000.f;
}
constexpr int kFanLods = 4;
inline SkinLodLevelParams FanLodParams(int level) {
  return level >= 3   ? SkinLodLevelParams{.05f, .030f}
         : level == 2 ? SkinLodLevelParams{.14f, .010f}
                      : SkinLodLevelParams{.40f, .003f};
}
// By the height of a person on the picture: the error stays under half a pixel.
inline int FanLodLevel(float depth, float projectionY, int viewportHeight) {
  if (depth <= 1.f || projectionY <= 0 || viewportHeight <= 0)
    return 0;
  const float height = 1.8f * viewportHeight * projectionY / (2.f * depth);
  return height > 330.f ? 0 : height > 120.f ? 1 : height > 48.f ? 2 : 3;
}
inline SkinLod BuildFanLod(const float* data, size_t floats, const std::vector<unsigned>& input,
                           int start, int count, int level) {
  SkinLod result;
  if (!data || floats % 15 || start < 0 || count < 3 || count % 3 ||
      size_t(start) + count > input.size())
    return result;
  const size_t vertices = floats / 15, stride = vertices * 3;
  for (int i = start; i < start + count; i++)
    if (input[i] >= vertices)
      return result;
  // the first vertex with the same number, place, normal and picture stands for all of them
  std::vector<unsigned> shared(count);
  {
    std::unordered_map<std::uint64_t, std::vector<unsigned>> seen;
    seen.reserve(count / 2);
    for (int i = 0; i < count; i++) {
      const unsigned v = input[start + i];
      std::uint64_t key = 1469598103934665603ull;
      for (int stream = 0; stream < 3; stream++)
        for (int k = 0; k < 3; k++) {
          std::uint32_t bits;
          std::memcpy(&bits, &data[stride * stream + v * 3 + k], 4);
          key = (key ^ bits) * 1099511628211ull;
        }
      auto& bucket = seen[key];
      unsigned found = v;
      for (const unsigned other : bucket)
        if (!std::memcmp(&data[other * 3], &data[v * 3], 12) &&
            !std::memcmp(&data[stride + other * 3], &data[stride + v * 3], 12) &&
            !std::memcmp(&data[stride * 2 + other * 3], &data[stride * 2 + v * 3], 12)) {
          found = other;
          break;
        }
      if (found == v)
        bucket.push_back(v);
      shared[i] = found;
    }
  }
  std::vector<unsigned> reduced = shared;
  if (level > 0) {
    std::vector<float> attributes(vertices * 5);
    for (size_t v = 0; v < vertices; v++) {
      for (int k = 0; k < 3; k++)
        attributes[v * 5 + k] = data[stride + v * 3 + k];
      attributes[v * 5 + 3] = data[stride * 2 + v * 3];
      attributes[v * 5 + 4] = data[stride * 2 + v * 3 + 1];
    }
    const float weights[5] = {.03f, .03f, .03f, .5f, .5f};
    const auto params = FanLodParams(level);
    const size_t n = meshopt_simplifyWithAttributes(
        reduced.data(), shared.data(), count, data, vertices, 12, attributes.data(), 20, weights, 5,
        nullptr, size_t(count * params.ratio) / 3 * 3, params.maxError,
        meshopt_SimplifyErrorAbsolute | meshopt_SimplifySparse, &result.error);
    if (n < 3 || !std::isfinite(result.error))
      return SkinLod();
    reduced.resize(n);
  }
  result.indices.resize(reduced.size());
  meshopt_optimizeVertexCache(result.indices.data(), reduced.data(), reduced.size(), vertices);
  return result;
}
}
