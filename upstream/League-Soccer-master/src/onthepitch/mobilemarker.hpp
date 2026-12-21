// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "base/math/vector3.hpp"
namespace ufg {
inline std::uint64_t PackMarkerStick(float x, float y) {
  std::uint32_t a, b;
  std::memcpy(&a, &x, 4);
  std::memcpy(&b, &y, 4);
  return std::uint64_t(a) | (std::uint64_t(b) << 32);
}
// Shared by the production draw pass and host geometry tests. No player writes.
template <class Players>
std::size_t BuildMobileMarkerVertices(const Players& players, int primary, int helper,
                                      bool defending, int mode, std::uint64_t stick,
                                      std::array<float, 96>& vertices) {
  std::uint32_t a = std::uint32_t(stick), b = std::uint32_t(stick >> 32);
  float sx, sy;
  std::memcpy(&sx, &a, 4);
  std::memcpy(&sy, &b, 4);
  const float length = std::hypot(sx, sy);
  const bool directed = std::isfinite(length) && length > .06f;
  constexpr float corners[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
  std::size_t size = 0;
  bool drawnPrimary = false, drawnHelper = false;
  for (const auto& player : players) {
    const bool main = primary >= 0 && player.mobilePlayerID == primary;
    const bool second = !main && helper >= 0 && player.mobilePlayerID == helper;
    if ((!main && !second) || (main && drawnPrimary) || (second && drawnHelper) ||
        size + 48 > vertices.size())
      continue;
    if (main)
      drawnPrimary = true;
    else
      drawnHelper = true;
    blunted::Vector3 forward(0, -1, 0);
    if (main && directed)
      forward = blunted::Vector3(sx / length, sy / length, 0);
    else {
      forward.Rotate(player.rotation);
      forward = forward.Get2D().GetNormalized(blunted::Vector3(0, -1, 0));
    }
    const float fx = forward.coords[0], fy = forward.coords[1];
    const bool pressing = main && defending && mode == 1;
    for (int i = 0; i < 6; i++) {
      const float x = corners[i * 2], y = corners[i * 2 + 1];
      vertices[size++] = player.position.coords[0] + fy * (x * .95f) + fx * (y * .95f);
      vertices[size++] = player.position.coords[1] - fx * (x * .95f) + fy * (y * .95f);
      vertices[size++] = .025f;
      vertices[size++] = x;
      vertices[size++] = y;
      vertices[size++] = second ? 1.f : pressing ? .12f : .14f;
      vertices[size++] = second ? .79f : pressing ? .92f : .86f;
      vertices[size++] = second ? .18f : pressing ? .44f : 1.f;
    }
  }
  return size;
}
}
