// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "base/math/vector3.hpp"
#include <algorithm>
#include <cmath>
namespace ufg {
struct BreakPose {
  blunted::Vector3 position;
  float angle = 0;
  bool walk = false;
};
// Render-only trajectory: no Player position, clock, possession or contact writes.
inline BreakPose BreakPresentationPose(int mode, int id, const blunted::Vector3& origin,
                                       float seconds) {
  const unsigned seed = unsigned(id) * 2654435761u;
  BreakPose p;
  seconds = std::max(0.f, seconds);
  if (mode == 1) {
    // At the break the teams are already beyond the touchline, leaving for
    // the tunnel; no frozen second-half kickoff formation behind statistics.
    const blunted::Vector3 start((int(seed % 33) - 16) * .65f, -37.f - float((seed >> 8) % 4) * .7f,
                                 0);
    const blunted::Vector3 end(float(int((seed >> 12) % 5) - 2) * .65f, -47.f, 0);
    const auto delta = end - start;
    const float length = delta.GetLength();
    const float travel = std::min(length, seconds * 1.45f);
    p.position = start + delta * (travel / std::max(.01f, length));
    p.walk = travel < length;
    p.angle = delta.GetAngle2D() + blunted::pi * .5f;
  } else {
    // One short, staggered walk, then a live native idle. Never replay a kick
    // or repeat an endless synchronized marching loop after the final whistle.
    const float delay = float(seed % 1700) * .001f, t = std::max(0.f, seconds - delay);
    const float heading = float(seed % 6283) * .001f;
    const blunted::Vector3 direction(std::cos(heading), std::sin(heading), 0);
    const float duration = 2.f + float((seed >> 10) % 1200) * .001f;
    p.position = origin.Get2D() + direction * (std::min(t, duration) * 1.25f);
    p.position.coords[0] = std::clamp(p.position.coords[0], -51.f, 51.f);
    p.position.coords[1] = std::clamp(p.position.coords[1], -32.f, 32.f);
    p.walk = t > 0 && t < duration;
    p.angle = heading + blunted::pi * .5f;
  }
  return p;
}
}
