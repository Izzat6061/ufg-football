#pragma once
#include <vector>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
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
  return level >= 2 ? SkinLodLevelParams{.40f, .008f}
                    : (level == 1 ? SkinLodLevelParams{.65f, .003f} : SkinLodLevelParams{.40f, .003f});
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
}
