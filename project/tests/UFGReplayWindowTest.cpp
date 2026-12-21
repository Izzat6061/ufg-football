// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_broadcast.hpp"
#include <cassert>
#include <cstdio>
int main() {
  auto w = ufg::GoalReplayWindow(20000, 26100, 26000);
  assert(w.available && w.begin == 20000 && w.end == 26000);
  w = ufg::GoalReplayWindow(20000, 21100, 21000);
  assert(w.available && w.begin == 20000 && w.end == 21000);  // early goal: no intro poses
  w = ufg::GoalReplayWindow(54000, 64000, 63950);
  assert(w.available && w.begin == 57950 && w.end == 63950);  // six real seconds
  w = ufg::GoalReplayWindow(20000, 20500, 21000);
  assert(w.available && w.end == 20500);  // slow render device: no future pose
  assert(!ufg::GoalReplayWindow(0, 0, 21000).available);
  assert(!ufg::GoalReplayWindow(22000, 23000, 21000).available);
  assert(!ufg::GoalReplayWindow(21000, 21050, 21000).available);
  std::puts(
      "PASS production replay windows: early goal, six-second history, missing/short captures, slow renderer; no intro/future samples");
}
