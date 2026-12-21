// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#undef NDEBUG
#include "data/matchcounters.hpp"
#include "mobile_broadcast.hpp"
#include "mobile_competitions.hpp"
#include "sqlite3.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <chrono>
int main(int argc, char** argv) {
  assert(argc == 2);
  ufg::MatchCounters stats;
  for (int i = 0; i < 1000; i++)
    stats.Touch(i % 2, i % 22, false);
  assert(stats.fouls[0] == 0 && stats.fouls[1] == 0);
  for (int i = 0; i < 1000; i++)
    stats.RefereeFoul(0, 7, 1100);
  assert(stats.fouls[0] == 1);
  stats.RefereeFoul(0, 7, 2100);
  assert(stats.fouls[0] == 2);
  stats.Touch(0, 7, true);
  stats.Pass(0);
  stats.Touch(0, 7, true);
  assert(stats.completed[0] == 0);
  stats.Touch(0, 8, false);
  assert(stats.completed[0] == 0);
  stats.Touch(0, 8, true);
  assert(stats.completed[0] == 1);
  stats.Pass(0);
  stats.Touch(1, 9, false);
  stats.Touch(0, 10, true);
  assert(stats.completed[0] == 1);
  stats.Pass(0);
  stats.CancelPass();
  stats.Touch(0, 11, true);
  assert(stats.completed[0] == 1);
  stats.Pass(0);
  stats.Touch(0, 12, true);
  stats.Pass(0);
  assert(stats.completed[0] == 2);
  stats.Shot(0);
  assert(stats.passTeam == -1 && stats.shots[0] == 1);
  stats.LegacyShotProjection(0);
  stats.FinalizeShotProjection(false);
  assert(stats.onTarget[0] == 0);
  stats.Shot(0);
  stats.FinalizeShotProjection(true);
  assert(stats.onTarget[0] == 1 && stats.shots[0] == 2);
  stats.FinalizeShotProjection(true);
  assert(stats.onTarget[0] == 1);
  {
    // 2027.33 full-time table: a save survives the shot projection being resolved on the next
    // tick, the keeper's touch is not a tackle, a cut-out pass is an interception and a ball
    // won off a dribbler is a tackle.
    ufg::MatchCounters c;
    c.Touch(0, 9, true);
    c.Shot(0);
    c.FinalizeShotProjection(true);
    c.Save(1);
    c.Touch(1, 1, true);
    assert(c.saves[1] == 1 && c.tackles[1] == 0);
    c.Save(1);
    assert(c.saves[1] == 1);  // one save per shot
    c.Touch(1, 4, true);
    c.Pass(1);
    c.Touch(0, 6, true);
    assert(c.interceptions[0] == 1 && c.tackles[0] == 0);
    c.Touch(0, 6, true);
    c.Touch(1, 5, true);
    assert(c.tackles[1] == 1);
    c.Touch(1, 5, true);
    c.Shot(1);
    c.Touch(0, 3, true);  // a defender blocks: the keeper's later touch is no save
    c.Save(0);
    assert(c.saves[0] == 0 && c.tackles[0] == 0);
    c.Bump(c.corners, 1);
    c.Bump(c.corners, 7);
    assert(c.corners[1] == 1 && c.corners[0] == 0);
  }
  ufg::MatchCounters nextMatch;
  assert(nextMatch.shots[0] == 0 && nextMatch.fouls[0] == 0 && nextMatch.lastTeam == -1);
  auto window = ufg::GoalReplayWindow(20000, 30750, 30000, 600);
  assert(window.available && window.begin == 24600 && window.end == 30600);
  assert(!ufg::GoalReplayWindow(0, 0, 0).available);
  assert(ufg::GoalReplayWindow(20000, 21000, 20500, 600).begin == 20000);
  for (unsigned cadence : {10u, 16u, 33u, 50u, 100u, 250u}) {
    ufg::ReplayPlaybackClock clock;
    clock.Start(window.begin, 1000);
    unsigned now = 1000;
    unsigned long position = window.begin;
    while (position < window.end) {
      now += cadence;
      position = clock.Advance(now, .8, window.end);
    }
    assert(now - 1000 >= 7500 && now - 1000 < 7500 + cadence);
  }
  ufg::ReplayPlaybackClock wrap;
  wrap.Start(1000, 0xfffffff0u);
  assert(wrap.Advance(0x10u, 1, 2000) == 1032);
  const auto folder =
      std::filesystem::path(argv[1]) /
      ("fresh_v17_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  const auto database = folder / "user" / "competitions.sqlite";
  assert(!std::filesystem::exists(folder));
  sqlite3* oldPath = nullptr;
  assert(sqlite3_open_v2(database.string().c_str(), &oldPath,
                         SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) == SQLITE_CANTOPEN);
  sqlite3_close(oldPath);
  std::vector<ufg::competition::Club> clubs{{8, 1, "Real Madrid", "logo"},
                                            {3, 1, "FC Barcelona", "logo"},
                                            {9, 1, "Atletico", "logo"},
                                            {10, 1, "Sevilla", "logo"}};
  int next = 0;
  {
    ufg::competition::Store store;
    assert(store.Open(database.string()));
    assert(store.Enter("league", 1, 9, clubs));
    auto v = store.Read();
    assert(v.user == 9 && v.fixtures.size() == 12);
    next = v.next.id;
  }
  {
    ufg::competition::Store store;
    assert(store.Open(database.string()));
    assert(store.Enter("league", 1, 9, clubs));
    assert(store.Read().user == 9 && store.Read().next.id == next);
  }
  std::puts(
      "PASS V17: collision != foul, referee dedup, identity-bearing pass completion/interception/out/shot cancellation, corrected shot projection, match reset, real-time replay at 10-250ms cadence + wrap + postroll, fresh-install club selection and persistence");
}
