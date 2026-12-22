// UFG_MODIFIED_NOTICE: Stadium atmosphere for UFG Football Android, 2026-12-22.
#pragma once
#include "base/math/matrix4.hpp"
namespace ufg {
// 2027.54. Everything here is procedural and self-contained: no scene-graph nodes, no engine
// materials, three small draw calls with static vertex buffers.
//  - cloth: supporters' flags on poles in the stands (club colours; the UFG flag in an important
//    match), the big flags of the bearers on the pitch before kick-off, and in an important
//    match the giant UFG banner (tifo) the fans raise behind the goal;
//  - light: the lamps' glare and the blue shafts of light under the roof of an evening match.
// Opaque and depth-writing: call before the sky. timeSeconds: the clock of the stands (the wind),
// matchSeconds: the clock of the match, on which the banner is raised.
void DrawMobileCloth(const blunted::Matrix4& projection, const blunted::Matrix4& view,
                     bool evening, float timeSeconds, float matchSeconds);
// Additive: call after the sky and the shadows.
void DrawMobileFloodlights(const blunted::Matrix4& projection, const blunted::Matrix4& view,
                           bool evening, float timeSeconds);
}
