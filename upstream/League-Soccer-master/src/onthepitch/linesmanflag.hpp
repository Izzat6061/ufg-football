// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-21; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <algorithm>
#include <cmath>
// 2027.53: the assistants' flag as cloth. Not a solver: two travelling sine waves whose height
// grows from nothing at the stick to the free edge, a gust that comes and goes, more of it while
// the assistant runs. Model space of flag.ase: the stick along z, the cloth along +x, y across.
namespace ufg::flag {
constexpr float kStickX = .009f, kClothLength = .40f, kTopZ = -.52f, kClothHeight = .30f;

struct Wave {
  float y = 0.f, dydx = 0.f, dydz = 0.f;  // displacement across the cloth and its slopes
  float shrink = 0.f;                     // how much the free edge is drawn in (x)
};
// u: 0 at the stick .. 1 at the free edge, v: 0..1 along the stick, t in seconds.
inline Wave Sample(float u, float v, float t, float speed) {
  u = std::clamp(u, 0.f, 1.f);
  const float gust = .72f + .20f * std::sin(t * 1.7f) + .13f * std::sin(t * 2.9f + 1.3f);
  const float amp = (.040f + .006f * std::min(speed, 7.f)) * gust;
  const float env = u * (.35f + .65f * u), denv = .35f + 1.3f * u;
  const float rate = 1.f + .06f * std::min(speed, 7.f);
  const float p1 = 7.2f * u - 13.f * rate * t + 1.1f * v, p2 = 12.7f * u - 21.f * rate * t - 2.3f * v;
  const float wave = std::sin(p1) + .38f * std::sin(p2);
  const float du = 7.2f * std::cos(p1) + .38f * 12.7f * std::cos(p2);
  const float dv = 1.1f * std::cos(p1) - .38f * 2.3f * std::cos(p2);
  Wave w;
  w.y = amp * env * wave;
  w.dydx = amp * (denv * wave + env * du) / kClothLength;
  w.dydz = amp * env * dv / kClothHeight;
  w.shrink = .035f * gust * u * u * (1.f + .5f * std::sin(p1 * .5f));
  return w;
}
// Tremor of the wrist and the stick (radians) round the two axes across the stick.
inline void Tremor(float t, float& aboutX, float& aboutY) {
  aboutX = .040f * std::sin(t * 6.1f) + .022f * std::sin(t * 10.7f + .6f);
  aboutY = .052f * std::sin(t * 4.3f + 1.9f) + .020f * std::sin(t * 12.1f);
}
}  // namespace ufg::flag
