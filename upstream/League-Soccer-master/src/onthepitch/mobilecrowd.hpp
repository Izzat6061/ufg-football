// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
// Modified for UFG Android, 2026-10-16: match-specific supporter clothing only.
#include <atomic>
#include <cmath>
#include <algorithm>
#include <cstdint>
namespace ufg {
inline std::atomic<uint32_t> crowdHomePrimary{0xffffff}, crowdHomeSecondary{0xc8c8c8};
inline std::atomic<uint32_t> crowdAwayPrimary{0x004d98}, crowdAwaySecondary{0xa50044};
// The clip a 3D supporter plays is a hash of where he stands (simple.vert, crowdparams.x > 1.5):
// true for the standing one with raised arms once the crowd is on its feet.
inline bool CrowdStandingWithArmsUp(float x, float y) {
  uint32_t hash = uint32_t(int(std::floor(x * 100.f)) + 32768) ^
                  uint32_t(int(std::floor(y * 100.f)) + 32768) * 2654435761u;
  hash ^= hash >> 16;
  hash *= 2146121005u;
  hash ^= hash >> 15;
  hash *= 2221713035u;
  hash ^= hash >> 16;
  return (hash & 8u) != 0u && hash % 5u != 0u;
}
inline uint32_t PackCrowdColor(float r, float g, float b) {
  return (uint32_t(std::clamp(r, 0.f, 255.f)) << 16) | (uint32_t(std::clamp(g, 0.f, 255.f)) << 8) |
         uint32_t(std::clamp(b, 0.f, 255.f));
}
}
