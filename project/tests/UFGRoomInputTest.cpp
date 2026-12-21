// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "hid/touchgamepad.hpp"
#include <cassert>
#include <cstdio>
using namespace blunted;
int main() {
  TouchGamepad local;
  local.SetGameplayMode(true);
  {
    TouchGamepad peer(false);
    assert(TouchGamepad::GetInstance() == &local && TouchGamepad::GetRemote() == &peer &&
           TouchGamepad::IsGameplayMode());
    local.SubmitSnapshot(.8f, -.6f, 16, true);
    peer.SubmitSnapshot(-1, 0, 2, true, .9f);
    local.Process();
    peer.Process();
    assert(local.GetButton(e_ButtonFunction_Sprint) && !local.GetButton(e_ButtonFunction_Shot));
    assert(peer.GetButton(e_ButtonFunction_Shot) && !peer.GetButton(e_ButtonFunction_Sprint) &&
           peer.GetActionCharge() == .9f);
    assert(local.GetDirection().coords[0] > .79f && peer.GetDirection().coords[0] < -.99f);
    peer.Reset();
    peer.Process();
    assert(!peer.GetButton(e_ButtonFunction_Shot) && local.GetButton(e_ButtonFunction_Sprint));
    local.Reset();
    peer.SubmitSnapshot(0, 0, 4 | 4096, true, .8f);
    peer.SubmitSnapshot(0, 0, 0, true);
    peer.Process();
    assert(peer.GetButton(e_ButtonFunction_LongPass) && peer.GetActionFlags() == 4096);
    assert(!local.GetButton(e_ButtonFunction_LongPass));
  }
  assert(TouchGamepad::GetInstance() == &local && TouchGamepad::GetRemote() == nullptr &&
         TouchGamepad::IsGameplayMode());
  std::puts(
      "PASS two production touch controllers: separate movement, sprint, shot charge, driven-pass flags, between-tick taps, reset and primary lifecycle.");
}
