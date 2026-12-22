// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_competitions.hpp"
#include "sqlite3.h"
#include <algorithm>
#include <functional>
#include <random>
#include <set>
#include <stdexcept>
#include <map>
#include <filesystem>
namespace ufg::competition {
namespace {
std::string N(int v) {
  return std::to_string(v);
}
std::string S(const std::string& v) {
  std::string r = "'";
  for (char c : v) {
    r += c;
    if (c == '\'')
      r += '\'';
  }
  return r + "'";
}
int I(const std::string& v) {
  return std::stoi(v);
}
constexpr int kDivisions[][2] = {{1, 14}, {2, 15}, {4, 16}, {5, 13}, {9, 17}};
Fixture F(const std::vector<std::string>& r) {
  Fixture f;
  if (r.size() < 11)
    return f;
  f.id = I(r[0]);
  f.round = I(r[1]);
  f.home = I(r[2]);
  f.away = I(r[3]);
  f.hg = I(r[4]);
  f.ag = I(r[5]);
  f.winner = I(r[6]);
  f.ph = I(r[7]);
  f.pa = I(r[8]);
  f.played = I(r[9]) != 0;
  return f;
}
const char* cols = "id,round,home,away,hg,ag,winner,ph,pa,played,season";
}
Store::~Store() {
  if (db)
    sqlite3_close(db);
}
void Store::Exec(const std::string& sql) {
  char* e = nullptr;
  if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &e) != SQLITE_OK) {
    std::string m = e ? e : "SQLite write failed";
    sqlite3_free(e);
    throw std::runtime_error(m);
  }
}
Store::Rows Store::Query(const std::string& sql) {
  sqlite3_stmt* s = nullptr;
  if (sqlite3_prepare_v2(db, sql.c_str(), -1, &s, nullptr) != SQLITE_OK)
    throw std::runtime_error(sqlite3_errmsg(db));
  Rows rows;
  int rc;
  while ((rc = sqlite3_step(s)) == SQLITE_ROW) {
    std::vector<std::string> r;
    for (int i = 0; i < sqlite3_column_count(s); ++i) {
      auto* t = sqlite3_column_text(s, i);
      r.emplace_back(t ? reinterpret_cast<const char*>(t) : "");
    }
    rows.push_back(r);
  }
  sqlite3_finalize(s);
  if (rc != SQLITE_DONE)
    throw std::runtime_error(sqlite3_errmsg(db));
  return rows;
}
int Store::Scalar(const std::string& sql) {
  auto r = Query(sql);
  return r.empty() || r[0][0].empty() ? 0 : I(r[0][0]);
}
bool Store::Transaction(const std::function<void()>& fn) {
  if (!db) {
    error = "База турниров недоступна";
    return false;
  }
  int previous = current;
  try {
    Exec("BEGIN IMMEDIATE");
    fn();
    Exec("COMMIT");
    error.clear();
    return true;
  } catch (const std::exception& e) {
    error = e.what();
    try {
      Exec("ROLLBACK");
    } catch (...) {
    }
    current = previous;
    return false;
  }
}
bool Store::Open(const std::string& path) {
  if (db)
    return true;
  // Fresh installs have no career/user directory yet. SQLite creates a file,
  // not its parent; this must not depend on opening Career first.
  std::error_code directoryError;
  const auto parent = std::filesystem::path(path).parent_path();
  if (!parent.empty())
    std::filesystem::create_directories(parent, directoryError);
  if (directoryError) {
    error = "Не удалось создать папку турниров: " + directoryError.message();
    return false;
  }
  if (sqlite3_open_v2(path.c_str(), &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) !=
      SQLITE_OK) {
    error = "Не удалось открыть базу турниров";
    if (db)
      sqlite3_close(db);
    db = nullptr;
    return false;
  }
  sqlite3_busy_timeout(db, 3000);
  return Transaction([&] {
    Exec("PRAGMA foreign_keys=ON");
    Exec(
        "CREATE TABLE IF NOT EXISTS seasons(id INTEGER PRIMARY KEY,key TEXT NOT NULL,type TEXT NOT NULL,league INTEGER NOT NULL,user INTEGER NOT NULL,number INTEGER NOT NULL,seed INTEGER NOT NULL,stage INTEGER NOT NULL DEFAULT 0,complete INTEGER NOT NULL DEFAULT 0,UNIQUE(key,number))");
    Exec(
        "CREATE TABLE IF NOT EXISTS clubs(season INTEGER NOT NULL,team INTEGER NOT NULL,league INTEGER NOT NULL,name TEXT NOT NULL,logo TEXT NOT NULL,PRIMARY KEY(season,team))");
    Exec(
        "CREATE TABLE IF NOT EXISTS fixtures(id INTEGER PRIMARY KEY,season INTEGER NOT NULL,round INTEGER NOT NULL,home INTEGER NOT NULL,away INTEGER NOT NULL,hg INTEGER NOT NULL DEFAULT 0,ag INTEGER NOT NULL DEFAULT 0,winner INTEGER NOT NULL DEFAULT 0,ph INTEGER NOT NULL DEFAULT 0,pa INTEGER NOT NULL DEFAULT 0,played INTEGER NOT NULL DEFAULT 0,stats TEXT NOT NULL DEFAULT '',forfeit INTEGER NOT NULL DEFAULT 0,CHECK(home<>away),UNIQUE(season,round,home,away))");
    Exec("CREATE INDEX IF NOT EXISTS fixture_season ON fixtures(season,round,played)");
    Exec(
        "CREATE TABLE IF NOT EXISTS history(season INTEGER PRIMARY KEY,position INTEGER NOT NULL,points INTEGER NOT NULL,played INTEGER NOT NULL,gf INTEGER NOT NULL,ga INTEGER NOT NULL,outcome TEXT NOT NULL)");
    Exec(
        "CREATE TABLE IF NOT EXISTS state(id INTEGER PRIMARY KEY CHECK(id=1),pending INTEGER NOT NULL DEFAULT 0)");
    Exec("INSERT OR IGNORE INTO state VALUES(1,0)");
    Exec(
        "CREATE TABLE IF NOT EXISTS manager(id INTEGER PRIMARY KEY CHECK(id=1),points INTEGER NOT NULL DEFAULT 0,played INTEGER NOT NULL DEFAULT 0,w INTEGER NOT NULL DEFAULT 0,d INTEGER NOT NULL DEFAULT 0,l INTEGER NOT NULL DEFAULT 0,gf INTEGER NOT NULL DEFAULT 0,ga INTEGER NOT NULL DEFAULT 0,trophies INTEGER NOT NULL DEFAULT 0,streak INTEGER NOT NULL DEFAULT 0)");
    SeedManager();
    Exec(
        "CREATE TABLE IF NOT EXISTS selections(type TEXT PRIMARY KEY,league INTEGER NOT NULL,user INTEGER NOT NULL)");
    // Membership of the division the user is not playing in, per save.
    Exec(
        "CREATE TABLE IF NOT EXISTS divisions(key TEXT NOT NULL,team INTEGER NOT NULL,league INTEGER NOT NULL,name TEXT NOT NULL,logo TEXT NOT NULL,PRIMARY KEY(key,team))");
  });
}
int PartnerDivision(int league) {
  for (const auto& d : kDivisions)
    if (d[0] == league || d[1] == league)
      return d[0] == league ? d[1] : d[0];
  return 0;
}
bool IsSecondDivision(int league) {
  for (const auto& d : kDivisions)
    if (d[1] == league)
      return true;
  return false;
}
Selection Store::LastSelection(const std::string& type) {
  if (!db)
    return {};
  try {
    auto rows = Query("SELECT league,user FROM selections WHERE type=" + S(type));
    // Additive migration for saves made before selections were recorded.
    if (rows.empty())
      rows = Query("SELECT league,user FROM seasons WHERE type=" + S(type) +
                   " ORDER BY id DESC LIMIT 1");
    return rows.empty() ? Selection{} : Selection{I(rows[0][0]), I(rows[0][1])};
  } catch (const std::exception& e) {
    error = e.what();
    return {};
  }
}
bool Store::Enter(const std::string& type, int league, int user, const std::vector<Club>& clubs) {
  if (type != "league" && type != "champions" && type != "cup" && type != "nations") {
    error = "Неизвестный турнир";
    return false;
  }
  if (user <= 0 || clubs.size() < 2 || clubs.size() > 128 ||
      std::none_of(clubs.begin(), clubs.end(), [&](const Club& c) { return c.id == user; })) {
    error = "Выберите клуб турнира";
    return false;
  }
  std::set<int> unique;
  for (const auto& c : clubs)
    if (c.id <= 0 || !unique.insert(c.id).second) {
      error = "Некорректные участники";
      return false;
    }
  std::string nextKey = type + ":" + N(league) + ":" + N(user), oldKey = key;
  key = nextKey;
  bool ok = Transaction([&] {
    current =
        Scalar("SELECT id FROM seasons WHERE key=" + S(key) + " ORDER BY number DESC LIMIT 1");
    if (!current)
      Create(type, league, user, 1, clubs);
    else if (type == "league" &&
             Scalar("SELECT COUNT(*) FROM clubs WHERE season=" + N(current)) < int(clubs.size()) &&
             Scalar("SELECT complete FROM seasons WHERE id=" + N(current)) == 0 &&
             Scalar("SELECT COUNT(*) FROM fixtures WHERE season=" + N(current) + " AND played=1") ==
                 0 &&
             Scalar("SELECT pending FROM state WHERE id=1") == 0 &&
             Scalar("SELECT league FROM seasons WHERE id=" + N(current)) == league) {
      // Expand only an untouched domestic season. Played results, an armed
      // match and a saved Champions League draw are never discarded.
      const int number = Scalar("SELECT number FROM seasons WHERE id=" + N(current));
      Exec("DELETE FROM fixtures WHERE season=" + N(current));
      Exec("DELETE FROM clubs WHERE season=" + N(current));
      Exec("DELETE FROM seasons WHERE id=" + N(current));
      Create(type, league, user, number, clubs);
    }
    Exec("INSERT OR REPLACE INTO selections(type,league,user) VALUES(" + S(type) + "," + N(league) +
         "," + N(user) + ")");
  });
  if (!ok)
    key = oldKey;
  else {
    currentCatalogue = clubs;
    catalogueKey = key;
  }
  return ok;
}
void Store::Create(const std::string& type, int league, int user, int number,
                   std::vector<Club> clubs) {
  std::random_device rd;
  const std::uint32_t seed = rd() & 0x7fffffff;
  std::mt19937 rng(seed);
  if (type != "league") {
    std::shuffle(clubs.begin(), clubs.end(), rng);
    auto it = std::find_if(clubs.begin(), clubs.end(), [&](const Club& c) { return c.id == user; });
    std::iter_swap(clubs.begin(), it);
    // Nations cup (2027.51): 16 national teams, three group-stage rounds, then a top-8 bracket.
    size_t count = type == "champions" ? std::min<size_t>(36, clubs.size())
                   : type == "nations" ? std::min<size_t>(16, clubs.size())
                                       : 1;
    if (type == "cup")
      while (count * 2 <= clubs.size())
        count *= 2;
    if (count % 2)
      --count;
    clubs.resize(count);
    std::shuffle(clubs.begin(), clubs.end(), rng);
  }
  Exec("INSERT INTO seasons(key,type,league,user,number,seed) VALUES(" + S(key) + "," + S(type) +
       "," + N(league) + "," + N(user) + "," + N(number) + "," + N(seed) + ")");
  current = int(sqlite3_last_insert_rowid(db));
  std::vector<int> ids;
  for (const auto& c : clubs) {
    Exec("INSERT INTO clubs VALUES(" + N(current) + "," + N(c.id) + "," + N(c.league) + "," +
         S(c.name) + "," + S(c.logo) + ")");
    ids.push_back(c.id);
  }
  if (type == "cup") {
    Schedule(1, ids, false, seed);
    Exec("UPDATE seasons SET stage=1 WHERE id=" + N(current));
    return;
  }
  // Circle schedule: no duplicate opponent in a league-phase draw, balanced sides.
  if (ids.size() % 2)
    ids.push_back(0);
  const int n = int(ids.size()), rounds = type == "league"    ? n - 1
                                         : type == "nations" ? std::min(3, n - 1)
                                                             : std::min(8, n - 1);
  for (int r = 0; r < rounds; ++r) {
    for (int p = 0; p < n / 2; ++p) {
      int a = ids[p], b = ids[n - 1 - p];
      if (!a || !b)
        continue;
      if ((r + p) % 2)
        std::swap(a, b);
      Exec("INSERT INTO fixtures(season,round,home,away) VALUES(" + N(current) + "," + N(r + 1) +
           "," + N(a) + "," + N(b) + ")");
      if (type == "league")
        Exec("INSERT INTO fixtures(season,round,home,away) VALUES(" + N(current) + "," +
             N(r + 1 + rounds) + "," + N(b) + "," + N(a) + ")");
    }
    std::rotate(ids.begin() + 1, ids.end() - 1, ids.end());
  }
}
std::vector<Standing> Store::Table(bool wholeTournament) {
  std::map<int, Standing> map;
  for (const auto& r : Query("SELECT team FROM clubs WHERE season=" + N(current)))
    map[I(r[0])].team = I(r[0]);
  auto type = Query("SELECT type FROM seasons WHERE id=" + N(current));
  bool champions = !type.empty() && (type[0][0] == "champions" || type[0][0] == "nations");
  for (const auto& r : Query(std::string("SELECT ") + cols + " FROM fixtures WHERE season=" +
                             N(current) + " AND played=1" +
                             (champions && !wholeTournament ? " AND round<=8" : ""))) {
    auto f = F(r);
    auto& a = map[f.home];
    auto& b = map[f.away];
    a.played++;
    b.played++;
    a.gf += f.hg;
    a.ga += f.ag;
    b.gf += f.ag;
    b.ga += f.hg;
    if (f.hg > f.ag) {
      a.w++;
      a.points += 3;
      b.l++;
    } else if (f.hg < f.ag) {
      b.w++;
      b.points += 3;
      a.l++;
    } else if (f.winner) {  // 2027.55: on penalties - a win of the tournament, a draw for the loser
      auto& won = f.winner == f.home ? a : b;
      auto& lost = f.winner == f.home ? b : a;
      won.w++;
      won.points += 3;
      lost.d++;
      lost.points++;
    } else {
      a.d++;
      b.d++;
      a.points++;
      b.points++;
    }
  }
  std::vector<Standing> table;
  for (auto& e : map)
    table.push_back(e.second);
  std::sort(table.begin(), table.end(), [](const Standing& a, const Standing& b) {
    if (a.points != b.points)
      return a.points > b.points;
    if (a.gf - a.ga != b.gf - b.ga)
      return a.gf - a.ga > b.gf - b.ga;
    if (a.gf != b.gf)
      return a.gf > b.gf;
    return a.team < b.team;
  });
  return table;
}
void Store::Schedule(int round, const std::vector<int>& pool, bool shuffle, std::uint32_t seed) {
  auto ids = pool;
  if (shuffle) {
    std::mt19937 rng(seed);
    std::shuffle(ids.begin(), ids.end(), rng);
  }
  for (size_t i = 0; i + 1 < ids.size(); i += 2)
    Exec("INSERT INTO fixtures(season,round,home,away) VALUES(" + N(current) + "," + N(round) +
         "," + N(ids[i]) + "," + N(ids[i + 1]) + ")");
}
void Store::Archive() {
  if (Scalar("SELECT complete FROM seasons WHERE id=" + N(current)))
    return;
  auto t = Table(true);
  int user = Scalar("SELECT user FROM seasons WHERE id=" + N(current));
  auto type = Query("SELECT type FROM seasons WHERE id=" + N(current))[0][0];
  int position = 0;
  Standing s;
  for (size_t i = 0; i < t.size(); ++i)
    if (t[i].team == user) {
      position = int(i + 1);
      s = t[i];
    }
  std::string outcome = position == 1 ? "Чемпион" : "Сезон завершён";
  if (type == "league") {
    const int division = Scalar("SELECT league FROM seasons WHERE id=" + N(current));
    const int size = int(t.size());
    if (PartnerDivision(division) && size > 2 * kDivisionSwaps) {
      if (!IsSecondDivision(division) && position > size - kDivisionSwaps)
        outcome = "Вылет";
      else if (IsSecondDivision(division) && position >= 1 && position <= kDivisionSwaps)
        outcome = position == 1 ? "Чемпион · Повышение" : "Повышение";
    }
  }
  if (type != "league") {
    auto last = Query("SELECT winner,home,away,round FROM fixtures WHERE season=" + N(current) +
                      " ORDER BY round DESC,id DESC LIMIT 1");
    bool won = !last.empty() && I(last[0][0]) == user;
    position = won ? 1 : 0;
    outcome = won ? "Победитель" : "Турнир завершён";
    auto own =
        Query("SELECT round FROM fixtures WHERE season=" + N(current) + " AND (home=" + N(user) +
              " OR away=" + N(user) + ") ORDER BY round DESC LIMIT 1");
    if (!won && !own.empty()) {
      const int r = I(own[0][0]);
      outcome = type != "nations" ? "Раунд " + own[0][0]
                : r <= 8          ? std::string("Групповой этап")
                : r == 10         ? std::string("1/4 финала")
                : r == 11         ? std::string("Полуфинал")
                                  : std::string("Финал");
    }
  }
  Exec("INSERT INTO history VALUES(" + N(current) + "," + N(position) + "," + N(s.points) + "," +
       N(s.played) + "," + N(s.gf) + "," + N(s.ga) + "," + S(outcome) + ")");
  Exec("UPDATE seasons SET complete=1 WHERE id=" + N(current));
}
void Store::Progress() {
  if (Scalar("SELECT COUNT(*) FROM fixtures WHERE season=" + N(current) + " AND played=0"))
    return;
  auto row = Query("SELECT type,seed,stage FROM seasons WHERE id=" + N(current))[0];
  if (row[0] == "league") {
    Archive();
    return;
  }
  int stage = I(row[2]), seed = I(row[1]);
  std::vector<int> ids;
  if (row[0] == "nations" && stage == 0) {
    // Seeded bracket: 1-8, 4-5, 2-7, 3-6, so the two best sides meet only in the final.
    auto table = Table();
    const int size = int(table.size());
    int n = 1;
    while (n * 2 <= size && n < 8)
      n *= 2;
    static const int seeded[8] = {0, 7, 3, 4, 1, 6, 2, 5};
    for (int i = 0; i < n; ++i)
      ids.push_back(table[n == 8 ? seeded[i] : i].team);
    if (n < 2) {
      Archive();
      return;
    }
    Schedule(10, ids, false, seed);
    Exec("UPDATE seasons SET stage=10 WHERE id=" + N(current));
    return;
  }
  if (row[0] == "champions" && stage == 0) {
    auto table = Table();
    int size = int(table.size());
    if (size >= 24) {
      for (int i = 8; i < 16; ++i) {
        ids.push_back(table[i].team);
        ids.push_back(table[31 - i].team);
      }
      Schedule(9, ids, false, seed);
      Exec("UPDATE seasons SET stage=9 WHERE id=" + N(current));
      return;
    }
    int n = 1;
    while (n * 2 <= size)
      n *= 2;
    for (int i = 0; i < n; ++i)
      ids.push_back(table[i].team);
    Schedule(10, ids, true, seed);
    Exec("UPDATE seasons SET stage=10 WHERE id=" + N(current));
    return;
  }
  for (const auto& r : Query("SELECT winner FROM fixtures WHERE season=" + N(current) +
                             " AND round=" + N(stage) + " ORDER BY id"))
    ids.push_back(I(r[0]));
  if (row[0] == "champions" && stage == 9) {
    auto table = Table();
    std::vector<int> bracket;
    for (int i = 0; i < 8; ++i) {
      bracket.push_back(table[i].team);
      bracket.push_back(ids[i]);
    }
    ids = bracket;
  }
  if (ids.size() <= 1) {
    Archive();
    return;
  }
  Schedule(stage + 1, ids, false, seed);
  Exec("UPDATE seasons SET stage=" + N(stage + 1) + " WHERE id=" + N(current));
}
View Store::Read() {
  View v;
  if (!db || !current)
    return v;
  try {
    auto r = Query("SELECT key,type,league,user,number,stage,complete FROM seasons WHERE id=" +
                   N(current));
    if (r.empty())
      return v;
    v.id = current;
    v.key = r[0][0];
    v.type = r[0][1];
    v.league = I(r[0][2]);
    v.user = I(r[0][3]);
    v.number = I(r[0][4]);
    v.stage = I(r[0][5]);
    v.complete = I(r[0][6]);
    for (const auto& c : Query("SELECT team,league,name,logo FROM clubs WHERE season=" +
                               N(current) + " ORDER BY team"))
      v.clubs.push_back({I(c[0]), I(c[1]), c[2], c[3]});
    for (const auto& f : Query(std::string("SELECT ") + cols + " FROM fixtures WHERE season=" +
                               N(current) + " ORDER BY round,id")) {
      auto fixture = F(f);
      v.fixtures.push_back(fixture);
      if (!fixture.played && !v.next.id && (fixture.home == v.user || fixture.away == v.user))
        v.next = fixture;
    }
    // 2027.55: a win in the quarter-final gives points as well. The table used to stop after the
    // group stage: three wins in the bracket, the cup itself, and not one point more.
    v.table = Table(v.stage > 0);
    for (
        const auto& h : Query(
            "SELECT s.number,h.position,h.points,h.played,h.gf,h.ga,h.outcome FROM history h JOIN seasons s ON s.id=h.season WHERE s.key=" +
            S(v.key) + " ORDER BY s.number DESC"))
      v.history.push_back({I(h[0]), I(h[1]), I(h[2]), I(h[3]), I(h[4]), I(h[5]), h[6]});
    error.clear();
  } catch (const std::exception& e) {
    error = e.what();
  }
  return v;
}
bool Store::NextSeason(const std::vector<Club>& universe) {
  return Transaction([&] {
    auto v = Read();
    if (!v.id || !v.complete)
      throw std::runtime_error("Сначала завершите текущий сезон");
    const int partner = v.type == "league" ? PartnerDivision(v.league) : 0;
    if (partner && int(v.table.size()) > 2 * kDivisionSwaps && !universe.empty()) {
      PromoteAndRelegate(v, partner, universe);
      return;
    }
    Create(v.type, v.league, v.user, v.number + 1,
           v.key == catalogueKey && !currentCatalogue.empty() ? currentCatalogue : v.clubs);
  });
}
void Store::PromoteAndRelegate(const View& v, int partner, const std::vector<Club>& universe) {
  std::map<int, Club> known;
  for (const auto& c : universe)
    known[c.id] = c;
  for (const auto& c : v.clubs)
    if (!known.count(c.id))
      known[c.id] = c;
  std::set<int> inCurrent;
  for (const auto& c : v.clubs)
    inCurrent.insert(c.id);
  // The other division: saved membership, or the clubs of both divisions not
  // playing in the user's division (first relegation/promotion of this save).
  std::vector<Club> other;
  for (const auto& r :
       Query("SELECT team,name,logo FROM divisions WHERE key=" + S(v.key) + " AND league=" +
             N(partner) + " ORDER BY team")) {
    const int id = I(r[0]);
    Club c = known.count(id) ? known[id] : Club{id, partner, r[1], r[2]};
    if (!inCurrent.count(id))
      other.push_back(c);
  }
  if (other.empty())
    for (const auto& c : universe)
      if ((c.league == partner || c.league == v.league) && !inCurrent.count(c.id))
        other.push_back(c);
  const int swaps = std::min<int>(kDivisionSwaps, int(other.size()));
  if (swaps <= 0) {
    Create(v.type, v.league, v.user, v.number + 1, v.clubs);
    return;
  }
  // Simulated season of the other division: squad strength plus luck.
  const std::uint32_t seed =
      std::uint32_t(Scalar("SELECT seed FROM seasons WHERE id=" + N(v.id))) * 2654435761u + 7;
  std::mt19937 rng(seed);
  std::normal_distribution<float> luck(0.f, .025f);
  std::vector<std::pair<float, Club>> simulated;
  for (const auto& c : other)
    simulated.push_back({c.strength + luck(rng), c});
  std::stable_sort(simulated.begin(), simulated.end(),
                   [](const auto& a, const auto& b) { return a.first > b.first; });
  const bool second = IsSecondDivision(v.league);
  std::set<int> up, down;  // clubs moving to the top / second division
  const int size = int(v.table.size());
  for (int i = 0; i < swaps; ++i) {
    if (second) {
      up.insert(v.table[i].team);
      down.insert(simulated[simulated.size() - 1 - i].second.id);
    } else {
      down.insert(v.table[size - 1 - i].team);
      up.insert(simulated[i].second.id);
    }
  }
  std::vector<Club> top, low;
  auto place = [&](const Club& c, bool currentTop) {
    Club copy = c;
    if (up.count(c.id))
      currentTop = true;
    else if (down.count(c.id))
      currentTop = false;
    (currentTop ? top : low).push_back(copy);
  };
  for (const auto& c : v.clubs)
    place(known.count(c.id) ? known[c.id] : c, !second);
  for (const auto& c : other)
    place(c, second);
  const int topLeague = second ? partner : v.league, lowLeague = second ? v.league : partner;
  const bool userTop = std::any_of(top.begin(), top.end(), [&](const Club& c) { return c.id == v.user; });
  auto& mine = userTop ? top : low;
  auto& rest = userTop ? low : top;
  const int restLeague = userTop ? lowLeague : topLeague;
  Exec("DELETE FROM divisions WHERE key=" + S(v.key));
  for (const auto& c : rest)
    Exec("INSERT OR REPLACE INTO divisions VALUES(" + S(v.key) + "," + N(c.id) + "," +
         N(restLeague) + "," + S(c.name) + "," + S(c.logo) + ")");
  Create(v.type, userTop ? topLeague : lowLeague, v.user, v.number + 1, mine);
}
Fixture Store::Pending() {
  if (!db)
    return {};
  try {
    auto r = Query(std::string("SELECT ") + cols +
                   " FROM fixtures WHERE id=(SELECT pending FROM state WHERE id=1) AND played=0");
    return r.empty() ? Fixture{} : F(r[0]);
  } catch (...) {
    return {};
  }
}
bool Store::Arm(int fixture) {
  return Transaction([&] {
    auto v = Read();
    if (!v.next.id || v.next.id != fixture)
      throw std::runtime_error("Матч недоступен");
    Exec("UPDATE state SET pending=" + N(fixture) + " WHERE id=1");
  });
}
int MatchPoints(int outcome, int importance) {
  static const int bonus[] = {0, 1, 2, 3, 5, 10};
  return outcome > 0 ? 3 + bonus[std::clamp(importance, 0, 5)] : outcome == 0 ? 1 : 0;
}
// The matches played before 2027.55 count too: the first start adds up the saved results.
void Store::SeedManager() {
  if (Scalar("SELECT COUNT(*) FROM manager"))
    return;
  Manager m;
  for (const auto& r : Query(
           "SELECT f.home,f.hg,f.ag,f.winner,s.user FROM fixtures f JOIN seasons s ON "
           "s.id=f.season WHERE f.played=1 AND f.stats<>'' ORDER BY f.id")) {
    const bool home = I(r[0]) == I(r[4]);
    const int own = I(home ? r[1] : r[2]), other = I(home ? r[2] : r[1]), winner = I(r[3]);
    const int outcome = winner == I(r[4]) ? 1 : winner || own < other ? -1 : own > other ? 1 : 0;
    ++m.played;
    m.gf += own;
    m.ga += other;
    m.points += MatchPoints(outcome, 0);
    ++(outcome > 0 ? m.w : outcome < 0 ? m.l : m.d);
    m.streak = outcome > 0 ? m.streak + 1 : 0;
  }
  m.trophies = Scalar("SELECT COUNT(*) FROM history WHERE position=1");
  Exec("INSERT INTO manager VALUES(1," + N(m.points) + "," + N(m.played) + "," + N(m.w) + "," +
       N(m.d) + "," + N(m.l) + "," + N(m.gf) + "," + N(m.ga) + "," + N(m.trophies) + "," +
       N(m.streak) + ")");
}
Manager Store::ReadManager() {
  Manager m;
  if (!db)
    return m;
  try {
    auto r = Query("SELECT points,played,w,d,l,gf,ga,trophies,streak FROM manager WHERE id=1");
    if (!r.empty())
      m = {I(r[0][0]), I(r[0][1]), I(r[0][2]), I(r[0][3]), I(r[0][4]),
           I(r[0][5]), I(r[0][6]), I(r[0][7]), I(r[0][8])};
  } catch (const std::exception& e) {
    error = e.what();
  }
  return m;
}
int Store::Award(int outcome, int goalsFor, int goalsAgainst, int importance, bool trophy) {
  const int points = MatchPoints(outcome, importance);
  const bool ok = Transaction([&] {
    Exec("UPDATE manager SET points=points+" + N(points) + ",played=played+1," +
         (outcome > 0 ? "w=w+1,streak=streak+1" : outcome < 0 ? "l=l+1,streak=0" : "d=d+1,streak=0") +
         ",gf=gf+" + N(goalsFor) + ",ga=ga+" + N(goalsAgainst) + ",trophies=trophies+" +
         N(trophy ? 1 : 0) + " WHERE id=1");
  });
  return ok ? points : -1;
}
bool Store::Finish(int hg, int ag, const std::string& stats, bool forfeit) {
  if (hg < 0 || ag < 0 || hg > 99 || ag > 99) {
    error = "Некорректный счёт";
    return false;
  }
  return Transaction([&] {
    auto f = Pending();
    if (!f.id)
      throw std::runtime_error("Нет ожидающего результата");
    current = Scalar("SELECT season FROM fixtures WHERE id=" + N(f.id));
    auto v = Read();
    key = v.key;
    std::mt19937 rng(std::uint32_t(Scalar("SELECT seed FROM seasons WHERE id=" + N(current))) ^
                     (std::uint32_t(f.id) * 7919u));
    auto save = [&](Fixture a, int home, int away, bool manual) {
      int ph = 0, pa = 0, winner = home > away ? a.home : home < away ? a.away : 0;
      if ((v.type == "cup" || ((v.type == "champions" || v.type == "nations") && a.round >= 9)) &&
          home == away) {
        for (int k = 0; k < 5; ++k) {
          ph += rng() % 100 < 76;
          pa += rng() % 100 < 76;
        }
        for (int k = 0; ph == pa && k < 30; ++k) {
          ph += rng() % 100 < 76;
          pa += rng() % 100 < 76;
        }
        if (ph == pa) {
          if (rng() % 2)
            ++ph;
          else
            ++pa;
        }
        winner = ph > pa ? a.home : a.away;
      }
      Exec("UPDATE fixtures SET hg=" + N(home) + ",ag=" + N(away) + ",winner=" + N(winner) +
           ",ph=" + N(ph) + ",pa=" + N(pa) + ",played=1,stats=" + S(manual ? stats : "") +
           ",forfeit=" + N(manual && forfeit) + " WHERE id=" + N(a.id) + " AND played=0");
    };
    save(f, hg, ag, true);
    for (const auto& r : Query(std::string("SELECT ") + cols + " FROM fixtures WHERE season=" +
                               N(current) + " AND round<=" + N(f.round) + " AND played=0")) {
      auto other = F(r);
      save(other, int(rng() % 4), int(rng() % 4), false);
    }
    Exec("UPDATE state SET pending=0 WHERE id=1");
    Progress();
    // If eliminated, the remaining bracket is simulated once and archived too.
    for (int guard = 0; guard < 8; ++guard) {
      auto next = Read();
      if (next.complete || next.next.id)
        break;
      auto remaining = Query(std::string("SELECT ") + cols +
                             " FROM fixtures WHERE season=" + N(current) + " AND played=0");
      if (remaining.empty())
        break;
      for (const auto& r : remaining)
        save(F(r), int(rng() % 4), int(rng() % 4), false);
      Progress();
    }
  });
}
}
