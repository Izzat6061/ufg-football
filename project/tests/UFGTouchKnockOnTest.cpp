// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "onthepitch/sprinttap.hpp"
#include <cassert>
#include <cstdio>
int main() {
  SprintTap tap;
  tap.Update(100, true, true, 3);
  assert(!tap.Consume());
  tap.Update(180, true, true, 3);
  assert(!tap.Consume());
  tap.Update(260, true, true, 3);
  assert(tap.Consume() && !tap.Consume());
  tap.Reset();
  tap.Update(100, true, true, 3);
  for (int i = 110; i < 1000; i += 10) {
    tap.Update(i, false, true, 3);
    assert(!tap.Consume());
  }
  tap.Update(1000, true, true, 3);
  tap.Update(1400, true, true, 3);
  assert(!tap.Consume());
  tap.Update(1450, true, false, 3);
  tap.Update(1500, true, true, 3);
  tap.Update(1600, true, true, 3);
  assert(!tap.Consume());
  tap.Update(1700, true, true, 3);
  assert(tap.Consume());
  tap.Reset();
  tap.Update(0xfffffff0UL, true, true, 3);
  tap.Update(0xfffffff5UL, true, true, 3);
  tap.Update(0xfffffffaUL, true, true, 3);
  assert(tap.Consume());
  tap.Reset();
  tap.Update(100, true, true, 3);
  tap.Update(180, true, true, 3);
  tap.Update(260, true, true, 3);
  tap.Update(540, false, true, 3);
  assert(!tap.Consume());
  // The unchanged two-tap contract remains the default for desktop controllers.
  tap.Reset();
  tap.Update(100, true, true);
  assert(!tap.Consume());
  tap.Update(180, true, true);
  assert(tap.Consume());
  tap.Update(220, true, true);
  assert(tap.Consume());
  tap.Reset();
  tap.Update(0, true, true);
  tap.Update(280, true, true);
  assert(!tap.Consume());
  std::puts(
      "PASS production sprint gesture: only third rapid eligible forward tap arms original knock-on, held button/one/two/slow taps do not; changing direction/possession gate resets burst; pending expires; desktop double-tap unchanged.");
}
