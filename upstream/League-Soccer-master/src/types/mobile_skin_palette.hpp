// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <array>
#include <memory>
#include <mutex>
namespace ufg {
// Render-only state. Original skeleton/animation evaluation owns the pose;
// the GPU consumes the very same 13 affine transforms as the CPU path.
struct MobileSkinPalette {
  std::mutex mutex;
  std::array<float, 156> columns{};  // 13 * (3 rotation columns + translation)
  int playerID = -1;                 // render snapshot identity for ground command feedback
};
}
