// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <cmath>
namespace ufg {
inline bool PlayerVisibleForSmoothSkin(float x, float footY, float headY) {
  return std::isfinite(x) && std::isfinite(footY) && std::isfinite(headY) && x >= -15 && x <= 115 &&
         std::fmax(footY, headY) >= -15 && std::fmin(footY, headY) <= 115;
}
inline unsigned PresentationSleepMs(unsigned long long remaining, unsigned long long frequency) {
  // Queue before vsync, not after it. Ceil-to-ms oversleep can miss an entire
  // display interval. The driver handles the remaining sub-ms/guard interval.
  if (!frequency)
    return 0;
  const auto ms = remaining * 1000 / frequency;
  return ms > 1 ? static_cast<unsigned>(ms - 1) : 0;
}
}
