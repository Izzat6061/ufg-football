// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <cstdint>
#include <string>
namespace ufg::ui {
struct LiveSnapshotKey {
  int epoch = 0, seconds = 0, home = 0, away = 0, added = 0, selected = -1, phase = 0,
      periodEnd = 0, training = 0;
  bool defending = false, clearance = false;
  std::string message;
  bool operator==(const LiveSnapshotKey& other) const {
    return epoch == other.epoch && seconds == other.seconds && home == other.home &&
           away == other.away && added == other.added && selected == other.selected &&
           phase == other.phase && periodEnd == other.periodEnd && training == other.training &&
           defending == other.defending &&
           clearance == other.clearance && message == other.message;
  }
};
class LiveSnapshotGate {
  LiveSnapshotKey previous;
  std::uint32_t last = 0;
  bool valid = false;

public:
  void Reset() { valid = false; }
  bool Publish(const LiveSnapshotKey& key, std::uint32_t now) {
    if (valid && key == previous && std::uint32_t(now - last) < 500)
      return false;
    previous = key;
    last = now;
    valid = true;
    return true;
  }
};
}
