// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <mutex>
#include <cstdint>
#include <string>
#include <vector>
namespace ufg {
// 2027.30: one budget for both sides. UFGGameCanvas records up to 144000 floats (24k vertices)
// and 36 labels; the JNI guard still allowed only 36000 floats / 32 labels, so every frame with a
// held stick or a charging button (39.5k floats with the minimap) was dropped and the controls
// stayed frozen on the last idle frame although the input itself worked.
constexpr int MaxControlFloats = 144000, MaxControlTexts = 256;
struct ControlCanvas {
  std::vector<float> vertices, texts;
  std::vector<std::string> labels;
  float width = 1, height = 1;
  std::uint64_t generation = 0;
};
inline std::mutex canvasMutex;
inline ControlCanvas controlCanvas;
void DrawControlCanvas(int width, int height);
void DestroyControlCanvas();
}
