// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_room.hpp"
#include <cassert>
#include <cstdio>
int main() {
  using namespace ufg::room;
  Close();
  QueueLocalInput({1, 0, .8f, 2, true});
  assert(Poll().empty());
  Begin(2);
  inMatch = true;
  connected = true;
  QueueLocalInput({.8f, -.6f, .7f, 18, true});
  QueueLocalInput({0, 0, 0, 0, true});
  auto b = Poll();
  assert(b[0] == Inputs);
  std::vector<Input> inputs;
  assert(DecodeInputs(Bytes(b.begin() + 1, b.end()), inputs) && inputs.size() == 2 &&
         inputs[0].mask == 18 && inputs[1].mask == 0);
  Receive(Ready, {});
  assert(!peerReady);
  MarkLoaded();
  b = Poll();
  assert(localLoaded && b.size() == 1 && b[0] == Ready);
  Begin(1);
  inMatch = true;
  connected = true;
  MarkLoaded();
  assert(Poll().empty());
  Receive(Ready, {});
  assert(peerReady);
  Receive(Inputs, EncodeInputs(inputs));
  auto remote = DrainRemoteInput();
  assert(remote.size() == 2 && remote[0].mask == 18 && remote[1].mask == 0);
  remoteInputAt = Now() - 450;  // 2027.23: the host waits 400 ms (was 250) before releasing
  remote = DrainRemoteInput();
  assert(remote.size() == 1 && !remote[0].playing && remote[0].mask == 0);
  Receive(Inputs, EncodeInputs({{0, 0, 1, 2, true}}));
  lost = true;
  remote = DrainRemoteInput();
  assert(remote.back().mask == 0 && !remote.back().playing);
  Begin(1);
  inMatch = true;
  connected = true;
  for (int i = 0; i < 500; i++) {
    Send(Pose, {std::uint8_t(i)});
    PublishUi(std::to_string(i));
  }
  Send(Start, {1});
  assert(Poll() == Bytes({Start, 1}));
  assert(Poll() == Bytes({Pose, 243}));
  b = Poll();
  assert(std::string(b.begin() + 1, b.end()) == "499");
  assert(Poll().empty());
  for (const auto& id :
       {"pause", "button_resume", "presentation_skip", "broadcast_skip_goal", "broadcast_skip",
        "break_resume", "break_stats", "break_continue", "result_continue"})
    assert(AllowAction(id));
  for (const auto& id :
       {"market_buy", "lineup_swap", "start", "test_finish", "button_quit", "settings"})
    assert(!AllowAction(id));
  Begin(2);
  Receive(Action, {'p'});
  assert(DrainEvents().empty());
  Receive(Start, {1});
  assert(DrainEvents().size() == 1);
  Close();
  assert(!Active() && !connected && !peerReady && !localLoaded && !firstFrame && !lost &&
         Poll().empty());
  std::puts(
      "PASS production room runtime: ordered taps/releases, guest READY, host load barrier, stale/disconnect release, bounded latest pose/HUD queues, remote action whitelist and session reset.");
}
