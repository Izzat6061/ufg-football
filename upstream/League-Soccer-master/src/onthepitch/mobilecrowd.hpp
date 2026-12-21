// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
// Modified for UFG Android, 2026-10-16: match-specific supporter clothing only.
#include <atomic>
#include <algorithm>
#include <cstdint>
namespace ufg {
inline std::atomic<uint32_t> crowdHomePrimary{0xffffff}, crowdHomeSecondary{0xc8c8c8};
inline std::atomic<uint32_t> crowdAwayPrimary{0x004d98}, crowdAwaySecondary{0xa50044};
inline uint32_t PackCrowdColor(float r, float g, float b) {
  return (uint32_t(std::clamp(r, 0.f, 255.f)) << 16) | (uint32_t(std::clamp(g, 0.f, 255.f)) << 8) |
         uint32_t(std::clamp(b, 0.f, 255.f));
}
}
