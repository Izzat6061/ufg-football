// UFG_MODIFIED_NOTICE: Procedural sky for UFG Football Android, 2026-12-02.
#pragma once
#include "base/math/matrix4.hpp"
namespace ufg {
// Draws the sky only where no geometry was rendered (depth still at the far plane):
// horizon-to-zenith gradient, sun glow, drifting clouds by day; dusk glow from the
// floodlights and stars at night. Replaces the flat clear colour.
void DrawMobileSky(const blunted::Matrix4& projection, const blunted::Matrix4& view, bool evening,
                   float timeSeconds);
// 2026.21.13: falling rain streaks over the finished 3D frame (intensity 0..1).
void DrawMobileRain(float intensity, float timeSeconds);
// 2027.56: the finished 3D frame darkened (0..1): soft cuts between cameras (SoftCutDip).
void DrawMobileDip(float amount);
}
