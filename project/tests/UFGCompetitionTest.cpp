// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#undef NDEBUG
#include "mobile_competitions.hpp"
#include "onthepitch/periodclock.hpp"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <set>
#include <map>
#include <chrono>
#include "sqlite3.h"
using namespace ufg::competition;
int main(int argc, char** argv) {
  assert(argc == 2);
  std::filesystem::create_directories(argv[1]);
  std::string path = std::string(argv[1]) + "/competition_test_" +
                     std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
                     ".sqlite";
  std::vector<Club> clubs;
  for (int i = 1; i <= 36; i++)
    clubs.push_back({i, 1, "Club '" + std::to_string(i), "logo.png"});
  {
    Store store;
    assert(store.Open(path));
    assert(store.Enter("league", 1, 1, {clubs.begin(), clubs.begin() + 8}));
    auto v = store.Read();
    assert(v.fixtures.size() == 56 && v.next.id);
    auto first = v.next;
    assert(!store.NextSeason());
    assert(!store.Arm(first.id + 10000));
    while (!(v = store.Read()).complete) {
      assert(v.next.id);
      assert(store.Arm(v.next.id));
      assert(store.Finish(v.next.home == 1 ? 2 : 0, v.next.away == 1 ? 2 : 0, "[{\"shots\":5}]"));
      assert(!store.Finish(0, 0, ""));
    }
    v = store.Read();
    assert(v.history.size() == 1 && v.history[0].position == 1 && v.history[0].points == 42 &&
           v.history[0].played == 14);
    assert(store.NextSeason());
    v = store.Read();
    assert(v.number == 2 && v.history.size() == 1 && v.table[0].played == 0);
    assert(store.Arm(v.next.id));
  }
  {
    Store store;
    assert(store.Open(path));
    assert(store.Enter("league", 1, 1, {clubs.begin(), clubs.begin() + 8}));
    auto v = store.Read();
    assert(v.number == 2 && v.history.size() == 1 && store.Pending().id == v.next.id);
    sqlite3* blocker = nullptr;
    assert(sqlite3_open(path.c_str(), &blocker) == SQLITE_OK);
    assert(sqlite3_exec(blocker, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) == SQLITE_OK);
    assert(!store.Finish(0, 3, "{}", true));
    assert(store.Pending().id == v.next.id && store.Read().table[0].played == 0);
    assert(sqlite3_exec(blocker, "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK);
    sqlite3_close(blocker);
    assert(store.Finish(0, 3, "{}", true));
    assert(store.Enter("champions", 0, 1, clubs));
    v = store.Read();
    assert(v.fixtures.size() == 144);
    std::map<int, std::set<int>> opponents;
    for (const auto& f : v.fixtures) {
      opponents[f.home].insert(f.away);
      opponents[f.away].insert(f.home);
    }
    for (const auto& e : opponents)
      assert(e.second.size() == 8);
    auto draw = v.fixtures;
    assert(store.Enter("champions", 0, 1, clubs));
    v = store.Read();
    for (size_t i = 0; i < draw.size(); i++)
      assert(draw[i].id == v.fixtures[i].id && draw[i].home == v.fixtures[i].home &&
             draw[i].away == v.fixtures[i].away);
    for (int guard = 0; !(v = store.Read()).complete && guard < 25; ++guard) {
      assert(v.next.id);
      assert(store.Arm(v.next.id));
      assert(store.Finish(0, 0, "{}"));
    }
    v = store.Read();
    assert(v.complete && v.history.size() == 1);
    assert(store.NextSeason());
    assert(store.Read().number == 2);
    assert(store.Enter("cup", 1, 1, {clubs.begin(), clubs.begin() + 9}));
    v = store.Read();
    assert(v.clubs.size() == 8);
    for (int guard = 0; !(v = store.Read()).complete && guard < 10; ++guard) {
      assert(store.Arm(v.next.id));
      assert(store.Finish(1, 1, "{}"));
    }
    assert(store.Read().complete);
    assert(store.Read().history.size() == 1);
  }
  {
    // 2027.51 nations cup: 16 teams, three group rounds, seeded quarter-finals, semis, final.
    std::vector<Club> nations;
    for (int i = 1; i <= 18; i++)
      nations.push_back({500 + i, 90, "Nation " + std::to_string(i), "", .90f - i * .01f});
    Store store;
    const std::string natPath = path + ".nat";
    assert(store.Open(natPath));
    const int user = 501;
    assert(store.Enter("nations", 90, user, nations));
    auto v = store.Read();
    assert(v.clubs.size() == 16 && v.fixtures.size() == 24);
    std::map<int, std::set<int>> met;
    for (const auto& f : v.fixtures) {
      assert(f.round >= 1 && f.round <= 3);
      met[f.home].insert(f.away);
      met[f.away].insert(f.home);
    }
    for (const auto& e : met)
      assert(e.second.size() == 3);
    for (int guard = 0; !(v = store.Read()).complete && guard < 10; ++guard) {
      assert(v.next.id && store.Arm(v.next.id));
      const bool home = v.next.home == user;
      assert(store.Finish(home ? 2 : 0, home ? 0 : 2, "[]"));
    }
    v = store.Read();
    std::map<int, int> perRound;
    for (const auto& f : v.fixtures)
      perRound[f.round]++;
    assert(perRound[10] == 4 && perRound[11] == 2 && perRound[12] == 1 && !perRound.count(9));
    assert(v.complete && v.history.size() == 1 && v.history[0].position == 1 &&
           v.history[0].outcome == "Победитель");
    // 2027.55: the wins of the bracket are in the table and in the history too: 6 matches, 18.
    assert(v.table[0].team == user && v.table[0].played == 6 && v.table[0].points == 18);
    assert(v.history[0].points == 18 && v.history[0].played == 6);
    // The player's own points: 3 for a win and more for a play-off; kept over a restart.
    assert(MatchPoints(1, 0) == 3 && MatchPoints(0, 5) == 1 && MatchPoints(-1, 5) == 0);
    assert(MatchPoints(1, 5) > MatchPoints(1, 4) && MatchPoints(1, 4) > MatchPoints(1, 1));
    assert(store.ReadManager().points == 0);
    assert(store.Award(1, 3, 1, 5, true) == MatchPoints(1, 5));
    assert(store.Award(-1, 0, 3, 0, false) == 0 && store.Award(0, 1, 1, 0, false) == 1);
    {
      Store again;
      assert(again.Open(natPath));
      const auto m = again.ReadManager();
      assert(m.points == MatchPoints(1, 5) + 1 && m.played == 3 && m.w == 1 && m.d == 1 &&
             m.l == 1 && m.gf == 4 && m.ga == 5 && m.trophies == 1 && m.streak == 0);
    }
    // A save made before 2027.55 has no such record: it is added up from the saved results.
    sqlite3* old = nullptr;
    assert(sqlite3_open(natPath.c_str(), &old) == SQLITE_OK);
    assert(sqlite3_exec(old, "DROP TABLE manager", nullptr, nullptr, nullptr) == SQLITE_OK);
    sqlite3_close(old);
    {
      Store again;
      assert(again.Open(natPath));
      const auto m = again.ReadManager();
      assert(m.points == 18 && m.played == 6 && m.w == 6 && m.trophies == 1 && m.streak == 6);
    }
    assert(store.NextSeason());
    assert(store.Read().number == 2 && store.Read().clubs.size() == 16);
    std::filesystem::remove(natPath);
  }
  PeriodClock clock;
  clock.Reset(0, 2700000);
  for (int i = 0; i < 1000; i++)
    clock.Tick(10, false, true);
  assert(clock.Time() == 0);
  for (int i = 0; i < 270000; i++)
    clock.Tick(10, true, i < 12000);
  assert(clock.Time() == 2700000 && clock.AddedMinutes() == 2 && clock.End() == 2820000);
  for (int i = 0; i < 6000; i++)
    clock.Tick(10, false, true);
  assert(clock.End() == 2880000 && clock.AddedMinutes() == 2);
  for (int i = 0; i < 12000; i++)
    clock.Tick(10, true, false);
  assert(clock.Time() == clock.End() && clock.AddedMinutes() == 2);
  clock.Reset(2700000, 2700000);
  assert(clock.Time() == 2700000 && !clock.running && clock.AddedMinutes() == 0);
  {
    // Promotion/relegation: user in the top division (league 4) finishes last,
    // goes down to the second division (16), then wins it and comes back.
    std::vector<Club> universe;
    for (int i = 1; i <= 8; i++)
      universe.push_back({100 + i, 4, "Top " + std::to_string(i), "", .80f - i * .01f});
    for (int i = 1; i <= 8; i++)
      universe.push_back({200 + i, 16, "Low " + std::to_string(i), "", .70f - i * .01f});
    assert(PartnerDivision(4) == 16 && PartnerDivision(16) == 4 && IsSecondDivision(16) &&
           !IsSecondDivision(4) && PartnerDivision(8) == 0);
    Store store;
    const std::string divPath = path + ".div";
    assert(store.Open(divPath));
    const int user = 101;
    assert(store.Enter("league", 4, user, {universe.begin(), universe.begin() + 8}));
    auto play = [&](bool userWins) {
      Fixture f;
      View v;
      while (!(v = store.Read()).complete) {
        assert(v.next.id && store.Arm(v.next.id));
        const bool home = v.next.home == user;
        const int u = userWins ? 3 : 0, o = userWins ? 0 : 3;
        assert(store.Finish(home ? u : o, home ? o : u, "[]"));
      }
      return store.Read();
    };
    auto v = play(false);
    assert(v.history[0].outcome == "Вылет" && v.league == 4);
    assert(store.NextSeason(universe));
    v = store.Read();
    assert(v.league == 16 && v.number == 2 && v.clubs.size() == 8);
    std::set<int> members;
    for (const auto& c : v.clubs)
      members.insert(c.id);
    // Three relegated top clubs (incl. the user) replace three second-division
    // clubs, which went up after a strength-based simulated season.
    int fromTop = 0;
    for (int id : members)
      fromTop += id < 200;
    assert(members.count(user) && fromTop == 3);
    v = play(true);
    assert(v.history[0].outcome == "Чемпион · Повышение");
    assert(store.NextSeason(universe));
    v = store.Read();
    assert(v.league == 4 && v.number == 3 && v.clubs.size() == 8);
    members.clear();
    for (const auto& c : v.clubs)
      members.insert(c.id);
    fromTop = 0;
    for (int id : members)
      fromTop += id < 200;
    assert(members.count(user) && fromTop >= 3);
    // The domestic save survives re-entry from the menu with the top-league pool.
    assert(store.Enter("league", 4, user, {universe.begin(), universe.begin() + 8}));
    assert(store.Read().number == 3);
    std::filesystem::remove(divPath);
  }
  std::printf(
      "PASS SQL league/CL/cup/nations: persistent draw and pending fixture, atomic results, duplicate guards, all stages, season rollover/history; continuous period clock and fixed added time\n");
}
