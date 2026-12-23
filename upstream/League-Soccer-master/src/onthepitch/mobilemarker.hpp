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
using MarkerVertices = std::array<float, 144>;
// Shared by the production draw pass and host geometry tests. No player writes.
// 2027.60: `next` is the man the Switch button gives (a small dashed ring: red above 2 tells the
// shader); the ring of the user's own man goes over to amber when he is out of breath.
template <class Players>
std::size_t BuildMobileMarkerVertices(const Players& players, int primary, int helper, int next,
                                      bool defending, int mode, float breath, std::uint64_t stick,
                                      MarkerVertices& vertices) {
  std::uint32_t a = std::uint32_t(stick), b = std::uint32_t(stick >> 32);
  float sx, sy;
  std::memcpy(&sx, &a, 4);
  std::memcpy(&sy, &b, 4);
  const float length = std::hypot(sx, sy);
  const bool directed = std::isfinite(length) && length > .06f;
  constexpr float corners[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
  std::size_t size = 0;
  bool drawnPrimary = false, drawnHelper = false, drawnNext = false;
  const float tired = std::isfinite(breath) ? 1.f - std::fmin(1.f, std::fmax(0.f, breath) / .55f) : 0.f;
  for (const auto& player : players) {
    const bool main = primary >= 0 && player.mobilePlayerID == primary;
    const bool second = !main && helper >= 0 && player.mobilePlayerID == helper;
    const bool third = !main && !second && next >= 0 && player.mobilePlayerID == next;
    if ((!main && !second && !third) || (main && drawnPrimary) || (second && drawnHelper) ||
        (third && drawnNext) || size + 48 > vertices.size())
      continue;
    (main ? drawnPrimary : second ? drawnHelper : drawnNext) = true;
    blunted::Vector3 forward(0, -1, 0);
    if (main && directed)
      forward = blunted::Vector3(sx / length, sy / length, 0);
    else {
      forward.Rotate(player.rotation);
      forward = forward.Get2D().GetNormalized(blunted::Vector3(0, -1, 0));
    }
    const float fx = forward.coords[0], fy = forward.coords[1];
    const bool pressing = main && defending && mode == 1;
    const float reach = third ? .74f : .95f;
    const float tint = main ? tired : 0.f;
    const auto shade = [&](float own, float amber) { return own + (amber - own) * tint; };
    for (int i = 0; i < 6; i++) {
      const float x = corners[i * 2], y = corners[i * 2 + 1];
      vertices[size++] = player.position.coords[0] + fy * (x * reach) + fx * (y * reach);
      vertices[size++] = player.position.coords[1] - fx * (x * reach) + fy * (y * reach);
      vertices[size++] = .025f;
      vertices[size++] = x;
      vertices[size++] = y;
      vertices[size++] = third ? 2.92f : second ? 1.f : shade(pressing ? .12f : .14f, 1.f);
      vertices[size++] = third ? .96f : second ? .79f : shade(pressing ? .92f : .86f, .58f);
      vertices[size++] = third ? 1.f : second ? .18f : shade(pressing ? .44f : 1.f, .16f);
    }
  }
  return size;
}
}
