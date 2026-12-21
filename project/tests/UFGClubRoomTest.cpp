// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_club.hpp"
#include "mobile_room_protocol.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
void check(bool ok, const char* text) {
  if (!ok) {
    std::fprintf(stderr, "FAIL club/room: %s\n", text);
    std::exit(1);
  }
}
int main(int argc, char** argv) {
  check(argc == 2, "isolated database path required");
  const std::string file = argv[1];
  check(!std::filesystem::exists(file), "never replace an existing club DB");
  std::vector<int> ids;
  for (int i = 1; i <= 20; i++)
    ids.push_back(i);
  {
    ufg::club::Store store;
    check(store.Open(file) && store.Ensure(3, ids), "fresh club without career");
    check(store.Read(3).balance == 10000000, "initial funds");
    check(store.Buy(3, 500, 40000000), "allow insufficient funds purchase");
    auto debt = store.Read(3);
    check(debt.balance == -30000000 && debt.roster.back() == 500,
          "persist actual debt and reserve membership");
    check(!store.Buy(3, 500, 40000000) && store.Read(3).balance == debt.balance,
          "duplicate buy cannot debit twice");
    check(store.Starter(3, 500, 9) && store.Read(3).roster[9] == 500,
          "purchased player in saved XI");
    check(!store.Sell(3, 999, 40000000) && store.Read(3).balance == -30000000,
          "foreign player sale rejected without changing funds");
    auto bad = store.Read(3).roster;
    bad.back() = 999;
    check(!store.SaveOrder(3, bad) && store.Read(3).roster[9] == 500, "invalid roster rollback");
    check(store.Ensure(8, ids) && store.Read(8).balance == 10000000, "separate clubs and funds");
  }
  {
    ufg::club::Store store;
    check(store.Open(file), "reopen");
    auto p = store.Read(3);
    check(p.balance == -30000000 && p.roster[9] == 500, "debt/transfers/XI survive restart");
    check(store.Sell(3, 500, 40000000, 15), "starter sale with chosen bench replacement");
    auto after = store.Read(3);
    check(after.balance == 10000000 && after.roster.size() == 20 && after.roster[9] == 15,
          "full market value credited; replacement takes the vacated XI place");
    check(std::find(after.roster.begin(), after.roster.end(), 500) == after.roster.end(),
          "sold player left the club");
    check(store.Sell(3, 3, 1000) && store.Read(3).roster[2] == 12,
          "starter sale without replacement uses the first bench player");
    check(!store.Buy(3, 700, -1) && !store.Buy(3, 700, 1000000000001LL), "invalid price rejected");
  }
  {
    ufg::club::Store store;
    check(store.Open(file) && store.Ensure(8, ids), "retain separate club");
    // 2027.25: the limit is 50 (club::MaxSquad), so a 40-man database squad can still buy.
    for (int i = 0; i < 30; i++)
      check(store.Buy(8, 1000 + i, 1), "append reserve to 50 limit");
    auto p = store.Read(8);
    check(!store.Buy(8, 3000, 1) && store.Read(8).balance == p.balance && p.roster.size() == 50,
          "full club rejects without debit");
  }
  using namespace ufg::room;
  Roster roster;
  roster.team = 3;
  roster.ids = ids;
  roster.sources.resize(ids.size());
  roster.sources[9] = "CR7_DONOR";
  Roster decoded;
  check(DecodeRoster(EncodeRoster(roster), decoded) && decoded.ids == ids &&
            decoded.sources == roster.sources,
        "stable transfer source keys survive wire");
  auto dup = roster;
  dup.ids[1] = dup.ids[0];
  check(!DecodeRoster(EncodeRoster(dup), decoded), "duplicate XI rejected");
  Frame frame;
  frame.sequence = 1;
  frame.stamp = 0xfffffff0;
  frame.home = 1;
  frame.actual = 25000;
  frame.clock = 1500;
  for (int side = 0; side < 2; side++)
    for (int i = 1; i <= 11; i++) {
      Actor a;
      a.side = side;
      a.id = i;
      a.nodes[0].p = {float(i), float(side), 0};
      frame.actors.push_back(a);
    }
  Frame f;
  auto bytes = EncodeFrame(frame);
  check(DecodeFrame(bytes, f) && f.actors.size() == 22 && f.home == 1,
        "authoritative two-sided pose/score frame");
  for (size_t cut = 0; cut < bytes.size(); cut += 17) {
    auto truncated = bytes;
    truncated.resize(cut);
    check(!DecodeFrame(truncated, f), "truncated frame rejected atomically");
  }
  auto invalid = frame;
  invalid.actors[0].nodes[0].p[0] = NAN;
  check(!DecodeFrame(EncodeFrame(invalid), f), "nonfinite pose rejected");
  invalid = frame;
  invalid.actors[0].nodes[0].q.fill(0);
  check(!DecodeFrame(EncodeFrame(invalid), f), "invalid quaternion rejected");
  auto dismissed = frame;
  dismissed.actors[7].active = false;
  check(DecodeFrame(EncodeFrame(dismissed), f) && !f.actors[7].active && f.actors[8].active &&
            f.actors[8].id == dismissed.actors[8].id,
        "dismissal retains all other XI slot identities");
  auto replay = frame;
  replay.fov = 2;
  replay.nearCap = 60;
  replay.farCap = 300;
  check(DecodeFrame(EncodeFrame(replay), f), "native replay capping accepted");
  Timeline time;
  check(time.Push(frame, 1000), "first timeline frame");
  frame.sequence = 2;
  frame.stamp += 40;
  frame.actors[0].nodes[0].p[0] = 5;
  check(time.Push(frame, 1048), "network jitter and tick wrap");
  Frame a, b;
  float blend;
  check(time.Sample(1090, a, b, blend) && std::fabs(blend - .5f) < .001f,
        "70ms interpolation instead of guest simulation");
  check(!time.Push(frame, 1050), "duplicates/out-of-order rejected");
  std::vector<Input> inputs = {{.5f, -.2f, .7f, 2, true}, {0, 0, 0, 0, true}}, restored;
  check(DecodeInputs(EncodeInputs(inputs), restored) && restored.size() == 2 &&
            restored[0].mask == 2 && restored[1].mask == 0,
        "press then release remains ordered");
  inputs[0].x = INFINITY;
  check(!DecodeInputs(EncodeInputs(inputs), restored), "invalid remote input rejected");
  std::puts(
      "PASS independent club: career-free transfers, negative debt, atomic rejection, restart, XI and resale; room codec: two-team pose/score frames, stable transfer source keys, bounded malformed packets, ordered input and jitter/sequence-wrap interpolation.");
}
