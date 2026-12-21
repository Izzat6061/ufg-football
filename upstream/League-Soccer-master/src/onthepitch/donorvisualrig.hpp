// UFG_MODIFIED_NOTICE: Model-specific render pivots, 2026-10-18.
#pragma once
#include <array>
#include "systems/graphics/mobile_skinning.hpp"
namespace ufg {
struct DonorVisualRig {
  bool present = false;
  std::array<std::array<float, 3>, 13> bind{};
};
struct DonorJointPose {
  float rotation[9], position[3], original[3];
};
// Hierarchy order used by the existing native mesh weights. Legs deliberately
// retain their original palette so foot contacts and locomotion stay identical.
inline constexpr int DonorVisualParents[13] = {-1, 0, 1, 1, 3, 1, 5, 0, 7, 8, 0, 10, 11};
inline void ApplyDonorUpperRig(const DonorVisualRig& rig, const DonorJointPose* joints,
                               SkinAffine* palette, float scale) {
  if (!rig.present)
    return;
  float positions[7][3];
  for (int k = 0; k < 3; k++)
    positions[0][k] = joints[0].position[k];
  for (int i = 1; i < 7; i++) {
    const int p = DonorVisualParents[i];
    const auto& parent = joints[p];
    float local[3];
    for (int k = 0; k < 3; k++) {
      float current = 0;
      for (int r = 0; r < 3; r++)
        current += parent.rotation[r * 3 + k] * (joints[i].position[r] - parent.position[r]);
      local[k] =
          rig.bind[i][k] - rig.bind[p][k] + current - (joints[i].original[k] - parent.original[k]);
    }
    for (int r = 0; r < 3; r++) {
      positions[i][r] = positions[p][r];
      for (int k = 0; k < 3; k++)
        positions[i][r] += parent.rotation[r * 3 + k] * local[k];
    }
    palette[i] = MakeSkinAffine(joints[i].rotation, rig.bind[i].data(), positions[i], scale);
  }
}
}
