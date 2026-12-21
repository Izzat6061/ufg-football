// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <string>
#include <algorithm>
#include <cmath>
namespace ufg {
// The imported garment UVs already use the native club atlas. Do not tint or
// duplicate that atlas: bind the owning team's actual home/away kit resource.
inline bool DonorUsesClubAtlas(const std::string& texture) {
  return texture.find("donor_") == 0 && texture.find("_clubkit_") != std::string::npos;
}
inline float DonorFabricResponse(float r, float g, float b) {
  // A neutral outfit map is fabric detail, not an extra dark albedo multiplier.
  // Preserve source folds and seams, with a bounded neutral response.
  const float luma = std::clamp((r * .2126f + g * .7152f + b * .0722f) / 255.f, 0.f, 1.f);
  return std::clamp(.70f + .34f * std::pow(luma, .90f), .65f, 1.04f);
}
}
