// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <cstdint>
#include <initializer_list>
namespace ufg {
struct SkinInfluence {
  unsigned vertex;
  std::uint8_t count, id[3];
  float weight[3];
};
struct SkinAffine {
  float m[12];
};
inline SkinAffine MakeSkinAffine(const float* r, const float* original, const float* position,
                                 float scale) {
  SkinAffine a;
  for (int row = 0; row < 3; row++) {
    for (int col = 0; col < 3; col++)
      a.m[row * 4 + col] = r[row * 3 + col];
    a.m[row * 4 + 3] = (position[row] - r[row * 3] * original[0] - r[row * 3 + 1] * original[1] -
                        r[row * 3 + 2] * original[2]) *
                       scale;
  }
  return a;
}
// Same linear-blend skinning, but blend the tiny palette once per vertex,
// rather than rotating four separate vectors for every influencing joint.
inline void SkinVertex(const SkinAffine* palette, const SkinInfluence& influences,
                       const float* source, int stride, float* output) {
  SkinAffine blended{};
  const SkinAffine* transform;
  if (influences.count == 1)
    transform = &palette[influences.id[0]];
  else {
    for (int b = 0; b < influences.count; b++) {
      const float w = influences.weight[b];
      const auto& p = palette[influences.id[b]];
      for (int k = 0; k < 12; k++)
        blended.m[k] += p.m[k] * w;
    }
    transform = &blended;
  }
  const float* m = transform->m;
  for (const int attribute : {0, 1, 3, 4}) {
    const float* in = source + attribute * stride;
    float* out = output + attribute * stride;
    for (int row = 0; row < 3; row++)
      out[row] = m[row * 4] * in[0] + m[row * 4 + 1] * in[1] + m[row * 4 + 2] * in[2] +
                 (attribute == 0 ? m[row * 4 + 3] : 0);
  }
}
}
