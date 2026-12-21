// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_FOOTBALL_ONTHEPITCH_SPRINTTAP
#define _HPP_FOOTBALL_ONTHEPITCH_SPRINTTAP

// A knock-on is a short-lived double tap, never a stored future touch.
class SprintTap {
public:
  void Update(unsigned long now_ms, bool pressed, bool eligible, unsigned requiredTaps = 2) {
    if (!eligible) {
      Reset();
      return;
    }
    if (pending && now_ms - pendingAt_ms >= 280)
      pending = false;
    if (pressed) {
      if (requiredTaps == 3) {
        tapCount = hasPrevious && now_ms - previousAt_ms < 280 ? tapCount + 1 : 1;
        pending = tapCount >= 3;
        if (pending)
          tapCount = 0;
      } else
        pending = hasPrevious && now_ms - previousAt_ms < 280;
      pendingAt_ms = now_ms;
      previousAt_ms = now_ms;
      hasPrevious = true;
    }
  }

  bool Consume() {
    const bool result = pending;
    pending = false;
    return result;
  }

  void Reset() {
    hasPrevious = false;
    tapCount = 0;
    pending = false;
  }

private:
  unsigned long previousAt_ms = 0;
  unsigned long pendingAt_ms = 0;
  unsigned tapCount = 0;
  bool hasPrevious = false;
  bool pending = false;
};

#endif
