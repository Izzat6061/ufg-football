// UFG_MODIFIED_NOTICE: Rain for UFG Football Android, 2026-12-23.
#pragma once
#include "base/math/matrix4.hpp"
namespace ufg {
// 2027.60: rain that falls through the scene - behind the players, in front of the stands - instead
// of streaks painted over the picture; where drops hit the grass, and the water thrown up by the
// ball and the boots. No textures, no buffers; a few thousand thin quads, less than the full-screen
// pass it replaces. `seconds`: the clock of the match (slow motion and pauses slow the rain too).
void DrawMobileRain(const blunted::Matrix4& projection, const blunted::Matrix4& view, float intensity,
                    float seconds, bool evening);
}
