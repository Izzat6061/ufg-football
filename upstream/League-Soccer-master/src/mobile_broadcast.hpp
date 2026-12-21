// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <algorithm>
#include <cstdint>
namespace ufg {
struct ReplayWindow {
  unsigned long begin = 10, end = 10;
  bool available = false;
};
inline ReplayWindow GoalReplayWindow(unsigned long first, unsigned long last, unsigned long goal,
                                     unsigned long postRoll = 0) {
  ReplayWindow w;
  if (!first || last < first)
    return w;
  w.end = std::min(last, goal + postRoll);
  if (w.end < first)
    return w;
  w.begin = std::max(first, w.end > 6000 ? w.end - 6000 : 10UL);
  w.available = w.end > w.begin + 100;
  return w;
}
unsigned long FirstMobileReplayFrame();
unsigned long LastMobileReplayFrame();
// Real elapsed time instead of 8 ms per menu Process (a PC tick assumption).
struct ReplayPlaybackClock {
  std::uint32_t previous = 0;
  double cursor = 0;
  void Start(unsigned long position, std::uint32_t now) {
    cursor = double(position);
    previous = now;
  }
  unsigned long Advance(std::uint32_t now, double speed, unsigned long end) {
    cursor = std::min(double(end), cursor + double(std::uint32_t(now - previous)) * speed);
    previous = now;
    return static_cast<unsigned long>(cursor);
  }
};
}
