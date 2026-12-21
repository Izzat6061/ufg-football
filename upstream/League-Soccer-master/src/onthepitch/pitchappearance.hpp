// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef UFG_PITCH_APPEARANCE_HPP
#define UFG_PITCH_APPEARANCE_HPP
#include <algorithm>
#include <cmath>
#include <string>

namespace pitchappearance {
struct RGB {
  float r, g, b;
};

// Match only generated pitch albedo names, never kits, crowd or markings.
inline bool IsPitchAlbedo(const std::string& name) {
  const auto slash = name.find_last_of("/\\");
  const std::string file = name.substr(slash == std::string::npos ? 0 : slash + 1);
  return file.size() == 12 && file.compare(0, 7, "pitch_0") == 0 && file[7] >= '1' &&
         file[7] <= '4' && file.compare(8, 4, ".png") == 0;
}

// 5.5 m mower lanes, with a soft 0.44 m transition at each shared edge.
inline float MowDirection(float x) {
  const float lane = (x + 52.5f) / 5.5f;
  const float index = std::floor(lane), t = lane - index;
  float edge = std::clamp(std::min(t, 1.0f - t) / 0.08f, 0.0f, 1.0f);
  edge = edge * edge * (3.0f - 2.0f * edge);
  return (static_cast<int>(index) % 2 == 0 ? 1.0f : -1.0f) * edge;
}

// Photographic grade of the existing grass image, not a replacement RGB colour.
// Warm floodlights lift natural green pixels while preserving photographed
// detail. Neutral/black/non-turf pixels keep the original neutral response.
inline RGB MobileGrass(float r, float g, float b, float patchNoise, float x) {
  const float luminance = r * 0.2126f + g * 0.7152f + b * 0.0722f;
  const float patch = 1.0f + std::clamp(patchNoise, -0.5f, 0.5f) * 0.10f;
  const bool greenDominant = g > r + 2.0f && g > b + 2.0f && (r > 0.5f || b > 0.5f);
  if (!greenDominant) {
    const float exposure = 0.94f * patch;
    const auto grade = [&](float channel) {
      return std::clamp((luminance + (channel - luminance) * 0.85f) * exposure, 0.f, 255.f);
    };
    return {grade(r), grade(g), grade(b)};
  }
  const float exposure = 1.12f * patch;
  const auto grade = [&](float channel, float response) {
    return std::clamp((luminance + (channel - luminance) * 1.18f) * exposure * response, 0.f,
                      255.f);
  };
  return {grade(r, 1.03f), grade(g, 1.08f), grade(b, 0.82f)};
}
}
#endif
