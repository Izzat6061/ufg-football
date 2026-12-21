// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "systems/graphics/rendering/interface_renderer3d.hpp"
namespace ufg {
void DrawMobilePlayerShadows(const std::deque<blunted::VertexBufferQueueEntry>& players,
                             const blunted::Matrix4& projection, const blunted::Matrix4& view);
void DrawMobilePressureMarks(const std::deque<blunted::VertexBufferQueueEntry>& players,
                             const blunted::Matrix4& projection, const blunted::Matrix4& view,
                             unsigned int depthTexture = 0);
// 2026.21.8: eFootball-style pass guide on the turf after a pass by the human side.
void DrawMobilePassLine(const blunted::Matrix4& projection, const blunted::Matrix4& view);
}
