// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>

namespace ufg::ui {
inline float NormalizeMobileDifficulty(float value) {
  return std::isfinite(value) ? std::round(std::clamp(value, 0.f, 1.f) * 4.f) * .25f : .25f;
}
inline float ParseMobileDifficulty(const std::string& text, float fallback = .25f) {
  float value = 0;
  std::istringstream in(text);
  if (!(in >> value) || !std::isfinite(value))
    return NormalizeMobileDifficulty(fallback);
  in >> std::ws;
  if (!in.eof())
    return NormalizeMobileDifficulty(fallback);
  return NormalizeMobileDifficulty(value);
}
struct MobileMatchSettings {
  int home = 0, away = 0, minutes = 10;
  float difficulty = .25f;
  int weather = 0, lighting = 0;  // 2026.21.14: 0 auto, 1 clear/day, 2 rain/night
};
inline bool ParseMobileMatchSettings(const std::string& text, MobileMatchSettings& result) {
  MobileMatchSettings parsed;
  std::istringstream in(text);
  if (!(in >> parsed.home >> parsed.away >> parsed.minutes >> parsed.difficulty) ||
      parsed.home <= 0 || parsed.away <= 0 || parsed.home == parsed.away ||
      !std::isfinite(parsed.difficulty))
    return false;
  in >> std::ws;
  if (!in.eof()) {  // optional weather + time of day (older callers send four values)
    if (!(in >> parsed.weather >> parsed.lighting))
      return false;
    in >> std::ws;
    if (!in.eof())
      return false;
    parsed.weather = std::clamp(parsed.weather, 0, 2);
    parsed.lighting = std::clamp(parsed.lighting, 0, 2);
  }
  parsed.minutes = std::clamp(parsed.minutes, 5, 20);
  parsed.difficulty = NormalizeMobileDifficulty(parsed.difficulty);
  result = parsed;
  return true;
}
}
