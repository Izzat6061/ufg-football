// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_competitions.hpp"
#undef NDEBUG
#include <cassert>
#include <filesystem>
#include <chrono>
#include <cstdio>
using namespace ufg::competition;
int main(int argc, char** argv) {
  assert(argc == 2);
  const auto path =
      std::filesystem::path(argv[1]) /
      ("expansion-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
       ".sqlite");
  Store s;
  assert(s.Open(path.string()));
  std::vector<Club> clubs;
  for (int i = 1; i <= 12; i++)
    clubs.push_back({i, 4, "Club " + std::to_string(i), "crest.png"});
  assert(s.Enter("league", 4, 1, {clubs.begin(), clubs.begin() + 2}));
  assert(s.Read().fixtures.size() == 2);
  assert(s.Enter("league", 4, 1, clubs));
  auto v = s.Read();
  assert(v.clubs.size() == 12 && v.fixtures.size() == 132 && v.number == 1 && v.history.empty());
  assert(s.Enter("league", 4, 2, {clubs.begin(), clubs.begin() + 2}));
  auto before = s.Read();
  assert(s.Arm(before.next.id));
  assert(s.Enter("league", 4, 2, clubs));
  assert(s.Read().clubs.size() == 2 && s.Pending().id == before.next.id);
  assert(s.Finish(2, 0, "saved stats"));
  assert(s.Enter("league", 4, 2, clubs));
  assert(s.Read().clubs.size() == 2);
  while (!(v = s.Read()).complete) {
    assert(s.Arm(v.next.id));
    assert(s.Finish(1, 0, ""));
  }
  auto history = s.Read().history;
  assert(history.size() == 1);
  assert(s.NextSeason());
  v = s.Read();
  assert(v.clubs.size() == 12 && v.fixtures.size() == 132 && v.number == 2 &&
         v.history.size() == 1);
  assert(s.Enter("champions", 0, 1, {clubs.begin(), clubs.begin() + 8}));
  auto draw = s.Read();
  assert(s.Enter("champions", 0, 1, clubs));
  v = s.Read();
  assert(v.clubs.size() == 8 && v.fixtures.size() == draw.fixtures.size());
  for (size_t i = 0; i < v.fixtures.size(); i++)
    assert(v.fixtures[i].id == draw.fixtures[i].id && v.fixtures[i].home == draw.fixtures[i].home &&
           v.fixtures[i].away == draw.fixtures[i].away);
  std::puts(
      "PASS safe league expansion: untouched 2 -> 12 clubs / 132 fixtures; pending/results/CL draw preserved; next season expands with history intact");
}
