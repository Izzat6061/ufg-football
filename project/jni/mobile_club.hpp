// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <sqlite3.h>
#include <algorithm>
#include <cstdint>
#include <set>
#include <filesystem>
#include <string>
#include <vector>
namespace ufg::club {
// 2027.25: 50, not 40 - a club imported with a full 40-man database squad could never buy
// (no "Buy" button on the market) and its room roster failed the 40 limit ("squad not ready").
constexpr size_t MaxSquad = 50;
struct Profile {
  int team = 0;
  std::int64_t balance = 0;
  std::vector<int> roster;
  bool ready() const { return team > 0 && roster.size() >= 11 && roster.size() <= MaxSquad; }
};
// Separate from career/tournament databases. Only local purchases persist here;
// peer rosters are session data and never write into a friend's saved club.
class Store {
  sqlite3* db = nullptr;
  std::string error;
  bool exec(const char* sql) {
    char* e = nullptr;
    int rc = sqlite3_exec(db, sql, nullptr, nullptr, &e);
    if (rc != SQLITE_OK)
      error = e ? e : "Klubni saqlash amalga oshmadi";
    sqlite3_free(e);
    return rc == SQLITE_OK;
  }
  struct Query {
    sqlite3_stmt* s = nullptr;
    Query(sqlite3* db, const char* sql) { sqlite3_prepare_v2(db, sql, -1, &s, nullptr); }
    ~Query() { sqlite3_finalize(s); }
    bool bind(int n, std::int64_t v) { return s && sqlite3_bind_int64(s, n, v) == SQLITE_OK; }
    bool done() { return s && sqlite3_step(s) == SQLITE_DONE; }
  };
  bool begin() {
    error.clear();
    return db && exec("BEGIN IMMEDIATE");
  }
  bool finish(bool ok) {
    if (ok && exec("COMMIT"))
      return true;
    exec("ROLLBACK");
    if (error.empty())
      error = "Klub o'zgarishi saqlanmadi";
    return false;
  }
  bool order(int team, const std::vector<int>& ids) {
    Query q(db, "UPDATE roster SET slot=? WHERE club=? AND player=?");
    if (!q.s)
      return false;
    for (size_t i = 0; i < ids.size(); i++) {
      sqlite3_reset(q.s);
      q.bind(1, i);
      q.bind(2, team);
      q.bind(3, ids[i]);
      if (!q.done() || sqlite3_changes(db) != 1)
        return false;
    }
    return true;
  }
  bool markReleased(int team, int player, bool released) {
    Query q(db, released ? "INSERT OR IGNORE INTO released VALUES(?,?)"
                         : "DELETE FROM released WHERE club=? AND player=?");
    q.bind(1, team);
    q.bind(2, player);
    return q.done();
  }

public:
  Store() = default;
  Store(const Store&) = delete;
  Store& operator=(const Store&) = delete;
  ~Store() {
    if (db)
      sqlite3_close(db);
  }
  const std::string& Error() const { return error; }
  bool Open(const std::string& file) {
    if (db)
      return true;
    // 2027.29: create the folder first. "user/" exists only after something else wrote to it
    // (a career save); on a phone without one SQLite could not create the file, the personal
    // club stayed empty and both room phones said "squad not ready" with a club selected.
    {
      std::error_code ignored;
      const auto parent = std::filesystem::path(file).parent_path();
      if (!parent.empty())
        std::filesystem::create_directories(parent, ignored);
    }
    if (sqlite3_open_v2(file.c_str(), &db,
                        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
                        nullptr) != SQLITE_OK) {
      error = "Klub faylini ochib bo'lmadi";
      if (db)
        sqlite3_close(db);
      db = nullptr;
      return false;
    }
    sqlite3_busy_timeout(db, 1000);
    return exec(
        "PRAGMA foreign_keys=ON;CREATE TABLE IF NOT EXISTS clubs(id INTEGER PRIMARY KEY,balance INTEGER NOT NULL);CREATE TABLE IF NOT EXISTS roster(club INTEGER NOT NULL REFERENCES clubs(id),player INTEGER NOT NULL,slot INTEGER NOT NULL,price INTEGER NOT NULL DEFAULT 0,PRIMARY KEY(club,player));CREATE TABLE IF NOT EXISTS catalog_versions(club INTEGER PRIMARY KEY,version INTEGER NOT NULL);CREATE TABLE IF NOT EXISTS released(club INTEGER NOT NULL,player INTEGER NOT NULL,PRIMARY KEY(club,player));");
  }
  bool NeedsRefresh(int team) {
    Query q(db, "SELECT version FROM catalog_versions WHERE club=?");
    q.bind(1, team);
    return !q.s || sqlite3_step(q.s) != SQLITE_ROW || sqlite3_column_int(q.s, 0) < 202613;
  }
  std::set<int> Released(int team) {
    std::set<int> result;
    Query q(db, "SELECT player FROM released WHERE club=?");
    q.bind(1, team);
    while (q.s && sqlite3_step(q.s) == SQLITE_ROW)
      result.insert(sqlite3_column_int(q.s, 0));
    return result;
  }
  bool RefreshBase(int team, const std::vector<int>& current, const std::set<int>& previous,
                   const std::set<int>& keepers, const std::set<int>& factoryAgents = {}) {
    if (!NeedsRefresh(team))
      return true;
    if (current.size() < 11 || current.size() > MaxSquad || !begin())
      return false;
    auto p = Read(team);
    if (!p.ready())
      return finish(false);
    auto released = Released(team);
    std::set<int> desired(current.begin(), current.end()), held(p.roster.begin(), p.roster.end()),
        paid;
    Query prices(db, "SELECT player FROM roster WHERE club=? AND price>0");
    prices.bind(1, team);
    while (prices.s && sqlite3_step(prices.s) == SQLITE_ROW)
      paid.insert(sqlite3_column_int(prices.s, 0));
    // A missing previous base player may have been sold before this update.
    for (int id : previous)
      if (!held.count(id) && desired.count(id))
        released.insert(id);
    std::vector<int> protectedIDs, ids;
    std::set<int> protectedSet, used;
    for (int id : p.roster)
      if (paid.count(id) || (!previous.count(id) && !factoryAgents.count(id))) {
        protectedIDs.push_back(id);
        protectedSet.insert(id);
      }
    // Use the new position-balanced base XI, then restore deliberately owned
    // players at their saved starting slots. Never relabel one person as another.
    for (int id : current)
      if (ids.size() < MaxSquad - protectedIDs.size() && !released.count(id) && !protectedSet.count(id) &&
          used.insert(id).second)
        ids.push_back(id);
    for (int id : protectedIDs)
      if (used.insert(id).second)
        ids.push_back(id);
    for (size_t i = 0; i < p.roster.size() && i < 11 && i < ids.size(); i++)
      if (protectedSet.count(p.roster[i])) {
        auto at = std::find(ids.begin(), ids.end(), p.roster[i]);
        if (at != ids.end() && (i != 0 || keepers.count(*at)))
          std::iter_swap(ids.begin() + i, at);
      }
    if (!ids.empty() && !keepers.count(ids[0])) {
      auto at =
          std::find_if(ids.begin(), ids.end(), [&](int id) { return keepers.count(id) != 0; });
      if (at == ids.end())
        return finish(false);
      std::iter_swap(ids.begin(), at);
    }
    if (ids.size() < 11)
      return finish(false);
    Query erase(db, "DELETE FROM roster WHERE club=? AND player=?");
    Query add(db, "INSERT OR IGNORE INTO roster(club,player,slot) VALUES(?,?,?)");
    Query release(db, "INSERT OR IGNORE INTO released VALUES(?,?)");
    bool ok = erase.s && add.s && release.s;
    for (int id : p.roster)
      if (ok && !used.count(id)) {
        sqlite3_reset(erase.s);
        erase.bind(1, team);
        erase.bind(2, id);
        ok = erase.done();
      }
    for (size_t i = 0; ok && i < ids.size(); i++) {
      sqlite3_reset(add.s);
      add.bind(1, team);
      add.bind(2, ids[i]);
      add.bind(3, i);
      ok = add.done();
    }
    for (int id : released)
      if (ok) {
        sqlite3_reset(release.s);
        release.bind(1, team);
        release.bind(2, id);
        ok = release.done();
      }
    Query stamp(db, "INSERT OR REPLACE INTO catalog_versions VALUES(?,202613)");
    stamp.bind(1, team);
    return finish(ok && order(team, ids) && stamp.done());
  }
  Profile Read(int team) {
    Profile p;
    p.team = team;
    if (!db)
      return p;
    Query c(db, "SELECT balance FROM clubs WHERE id=?");
    c.bind(1, team);
    if (c.s && sqlite3_step(c.s) == SQLITE_ROW)
      p.balance = sqlite3_column_int64(c.s, 0);
    else
      return p;
    Query r(db, "SELECT player FROM roster WHERE club=? ORDER BY slot,player");
    r.bind(1, team);
    while (r.s && sqlite3_step(r.s) == SQLITE_ROW)
      p.roster.push_back(sqlite3_column_int(r.s, 0));
    return p;
  }
  bool Ensure(int team, const std::vector<int>& initial, std::int64_t balance = 10000000) {
    if (Read(team).ready())
      return true;
    std::set<int> unique(initial.begin(), initial.end());
    if (team <= 0 || initial.size() < 11 || initial.size() > MaxSquad ||
        unique.size() != initial.size() || *unique.begin() <= 0) {
      error = "Klub tarkibi to'liq emas";
      return false;
    }
    if (!begin())
      return false;
    Query c(db, "INSERT OR IGNORE INTO clubs(id,balance) VALUES(?,?)");
    c.bind(1, team);
    c.bind(2, balance);
    bool ok = c.done();
    Query q(db, "INSERT OR IGNORE INTO roster(club,player,slot) VALUES(?,?,?)");
    ok = ok && q.s;
    for (size_t i = 0; ok && i < initial.size(); i++) {
      sqlite3_reset(q.s);
      q.bind(1, team);
      q.bind(2, initial[i]);
      q.bind(3, i);
      ok = q.done();
    }
    return finish(ok);
  }
  bool Buy(int team, int player, std::int64_t price) {
    if (player <= 0 || price <= 0 || price > 1000000000000LL) {
      error = "Xarid ma'lumoti noto'g'ri";
      return false;
    }
    if (!begin())
      return false;
    auto p = Read(team);
    if (!p.ready() || p.roster.size() >= MaxSquad ||
        std::find(p.roster.begin(), p.roster.end(), player) != p.roster.end() ||
        p.balance < (-9000000000000000LL + price)) {
      error = "Futbolchi allaqachon klubda yoki tarkib limiti to'lgan";
      return finish(false);
    }
    Query q(db, "INSERT INTO roster(club,player,slot,price) VALUES(?,?,?,?)");
    q.bind(1, team);
    q.bind(2, player);
    q.bind(3, p.roster.size());
    q.bind(4, price);
    bool ok = q.done();
    Query c(db, "UPDATE clubs SET balance=balance-? WHERE id=?");
    c.bind(1, price);
    c.bind(2, team);
    ok = ok && c.done();
    return finish(ok && markReleased(team, player, false));
  }
  // 2027 sale rule: any player can go, starters included. A starter's place is taken by
  // `replacement` (a bench player chosen by the caller for the same line) or, without one,
  // by the first bench player. The club receives the full market value; at least 14 stay.
  bool Sell(int team, int player, std::int64_t price, int replacement = 0) {
    if (price <= 0 || price > 1000000000000LL) {
      error = "Цена игрока не определена";
      return false;
    }
    if (!begin())
      return false;
    auto p = Read(team);
    auto it = std::find(p.roster.begin(), p.roster.end(), player);
    if (!p.ready() || it == p.roster.end()) {
      error = "Этого игрока нет в вашей команде";
      return finish(false);
    }
    if (p.roster.size() <= 14) {
      error = "В команде должно остаться не меньше 14 игроков. Сначала купите замену";
      return finish(false);
    }
    size_t index = it - p.roster.begin();
    if (index < 11) {
      auto sub = std::find(p.roster.begin() + 11, p.roster.end(), replacement);
      if (replacement == 0 || sub == p.roster.end())
        sub = p.roster.begin() + 11;
      std::iter_swap(it, sub);
      it = sub;
    }
    Query r(db, "DELETE FROM roster WHERE club=? AND player=?");
    r.bind(1, team);
    r.bind(2, player);
    bool ok = r.done();
    Query c(db, "UPDATE clubs SET balance=balance+? WHERE id=?");
    c.bind(1, price);
    c.bind(2, team);
    ok = ok && c.done();
    p.roster.erase(it);
    return finish(ok && markReleased(team, player, true) && order(team, p.roster));
  }
  // UFG 2027 career: the footballer joins (free, kept like a purchase) or leaves a club.
  bool Sign(int team, int player) {
    if (player <= 0 || !begin())
      return false;
    auto p = Read(team);
    if (!p.ready() || p.roster.size() >= MaxSquad) {
      error = "Состав клуба заполнен";
      return finish(false);
    }
    if (std::find(p.roster.begin(), p.roster.end(), player) != p.roster.end())
      return finish(true);
    Query q(db, "INSERT INTO roster(club,player,slot,price) VALUES(?,?,?,1)");
    q.bind(1, team);
    q.bind(2, player);
    q.bind(3, p.roster.size());
    return finish(q.done() && markReleased(team, player, false));
  }
  bool Release(int team, int player) {
    if (!begin())
      return false;
    auto p = Read(team);
    auto it = std::find(p.roster.begin(), p.roster.end(), player);
    if (it == p.roster.end())
      return finish(true);
    if (it - p.roster.begin() < 11 && p.roster.size() > 11)
      std::iter_swap(it, p.roster.begin() + 11);  // keep the XI full
    p.roster.erase(std::find(p.roster.begin(), p.roster.end(), player));
    Query r(db, "DELETE FROM roster WHERE club=? AND player=?");
    r.bind(1, team);
    r.bind(2, player);
    return finish(r.done() && order(team, p.roster));
  }
  bool SaveOrder(int team, const std::vector<int>& ids) {
    if (!begin())
      return false;
    auto p = Read(team);
    auto a = p.roster, b = ids;
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    if (!p.ready() || a != b) {
      error = "Tarkib o'yinchilari mos emas";
      return finish(false);
    }
    return finish(order(team, ids));
  }
  bool Starter(int team, int player, int slot) {
    auto p = Read(team);
    auto it = std::find(p.roster.begin(), p.roster.end(), player);
    if (!p.ready() || slot < 0 || slot >= 11 || it == p.roster.end()) {
      error = "Asosiy tarkib joyi noto'g'ri";
      return false;
    }
    std::iter_swap(p.roster.begin() + slot, it);
    return SaveOrder(team, p.roster);
  }
};
}
