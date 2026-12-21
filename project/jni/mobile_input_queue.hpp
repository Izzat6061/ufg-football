// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace ufg {
struct MobileInput {
  float x, y;
  unsigned int mask;
  bool playing;
  float actionCharge = 0;
  uint32_t queuedAt = 0;
};
// The bridge owns the mutex. Storage stays fixed across touch events and the
// 100 Hz simulation drain, so input delivery cannot cause heap churn.
class MobileInputQueue {
public:
  static constexpr size_t Capacity = 64;
  void Push(const MobileInput& input) {
    if (count == Capacity)
      head = (head + 1) % Capacity;
    else
      ++count;
    samples[tail] = input;
    tail = (tail + 1) % Capacity;
  }
  size_t Drain(std::array<MobileInput, Capacity>& output) {
    const size_t length = count;
    for (size_t i = 0; i < length; ++i)
      output[i] = samples[(head + i) % Capacity];
    head = tail;
    count = 0;
    return length;
  }

private:
  std::array<MobileInput, Capacity> samples{};
  size_t head = 0, tail = 0, count = 0;
};
}
