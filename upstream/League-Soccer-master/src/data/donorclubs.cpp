// UFG_MODIFIED_NOTICE: Transactional 2026 base squads; saved careers remain separate, 2026-10-18.
#include "donorclubs.hpp"
#include "donorcatalog.hpp"
#include "main.hpp"
#include "base/utils.hpp"
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
namespace ufg {
namespace {
std::string Quote(const std::string& value) {
  std::string s = "'";
  for (char c : value) {
    s += c;
    if (c == '\'')
      s += '\'';
  }
  return s + "'";
}
std::vector<std::vector<std::string>> Lines(const std::string& text, int count) {
  std::vector<std::vector<std::string>> rows;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    if (line.empty())
      continue;
    std::vector<std::string> fields;
    size_t start = 0;
    for (size_t i = 0; i <= line.size(); i++)
      if (i == line.size() || line[i] == '\t') {
        fields.push_back(line.substr(start, i - start));
        start = i + 1;
      }
    if (int(fields.size()) != count)
      throw std::runtime_error("Invalid 2026 club columns");
    rows.push_back(std::move(fields));
  }
  return rows;
}
}
bool EnsureDonorClubs() {
  static bool ready = false;
  if (ready)
    return true;
  auto* db = GetDB();
  if (!db)
    return false;
  try {
    const auto clubs = Lines(blunted::file_to_string("media/donor/clubs.tsv"), 13);
    const auto players = Lines(blunted::file_to_string("media/donor/club_players.tsv"), 7);
    const auto leagues = Lines(blunted::file_to_string("media/donor/leagues.tsv"), 3);
    if (clubs.size() < 53 || clubs.size() > 256 || players.size() < 600 || players.size() > 5000)
      throw std::runtime_error("Incomplete 2026 catalogue");
    auto exec = [&](const std::string& sql) {
      if (!db->Execute(sql))
        throw std::runtime_error("Club migration transaction failed");
    };
    auto scalar = [&](const std::string& sql) {
      auto r = db->Query(sql);
      return r->data.empty() ? 0 : std::stoi(r->data[0][0]);
    };
    exec("BEGIN IMMEDIATE");
    exec(
        "CREATE TABLE IF NOT EXISTS ufg_club_bindings(source_id TEXT PRIMARY KEY,team_id INTEGER NOT NULL UNIQUE)");
    exec(
        "CREATE TABLE IF NOT EXISTS ufg_catalogue_state(key TEXT PRIMARY KEY,revision INTEGER NOT NULL)");
    const bool upgrade =
        scalar("SELECT revision FROM ufg_catalogue_state WHERE key='clubs'") < 202613;
    for (const auto& l : leagues) {
      exec("INSERT INTO countries(region_id,name) SELECT 1," + Quote(l[1]) +
           " WHERE NOT EXISTS(SELECT 1 FROM countries WHERE name=" + Quote(l[1]) + ")");
      int country = scalar("SELECT id FROM countries WHERE name=" + Quote(l[1]) + " LIMIT 1");
      exec("INSERT OR IGNORE INTO leagues(id,country_id,name,logo_url) VALUES(" + l[0] + "," +
           std::to_string(country) + "," + Quote(l[2]) + ",'')");
      exec("UPDATE leagues SET name=" + Quote(l[2]) + ",country_id=" + std::to_string(country) +
           " WHERE id=" + l[0]);
    }
    std::map<std::string, int> ids;
    for (const auto& c : clubs) {
      int id = scalar("SELECT team_id FROM ufg_club_bindings WHERE source_id=" + Quote(c[0]));
      if (!id) {
        id = std::stoi(c[1]);
        if (!id) {
          id = scalar("SELECT COALESCE(MAX(id),0)+1 FROM teams");
          exec(
              "INSERT INTO teams(id,league_id,name,logo_url,kit_url,formation_xml,formation_factory_xml,tactics_xml,tactics_factory_xml,shortname,color1,color2) SELECT " +
              std::to_string(id) + "," + c[2] + "," + Quote(c[3]) + "," + Quote(c[7]) + "," +
              Quote(c[8]) + "," + Quote(c[9]) + "," + Quote(c[9]) +
              ",tactics_xml,tactics_factory_xml," + Quote(c[4]) + "," + Quote(c[5]) + "," +
              Quote(c[6]) + " FROM teams WHERE id=8");
        } else if (!scalar("SELECT COUNT(*) FROM teams WHERE id=" + std::to_string(id)))
          throw std::runtime_error("Legacy club identity missing");
        exec("INSERT INTO ufg_club_bindings VALUES(" + Quote(c[0]) + "," + std::to_string(id) +
             ")");
      }
      exec("UPDATE teams SET name=" + Quote(c[3]) + ",shortname=" + Quote(c[4]) +
           ",league_id=" + c[2] + ",logo_url=" + Quote(c[7]) + ",color1=" + Quote(c[5]) +
           ",color2=" + Quote(c[6]) + ",kit_url=" + Quote(c[8]) + " WHERE id=" + std::to_string(id));
      // 2027: the eight legacy clubs (Real, Barcelona, Arsenal, ...) kept the original game's
      // dark fictional kit textures, so they played in near-black shirts. Their kit now comes
      // from the 2026 data: a real kit file, or one built from the club colours.
      if (upgrade) {
        exec("UPDATE teams SET formation_xml=CASE WHEN formation_xml=formation_factory_xml THEN " +
             Quote(c[9]) + " ELSE formation_xml END,formation_factory_xml=" + Quote(c[9]) +
             " WHERE id=" + std::to_string(id));
      }
      ids[c[0]] = id;
    }
    exec("COMMIT");
    if (!EnsureDonorCatalog())
      return false;
    if (upgrade) {
      std::map<std::string, const DonorCard*> cards;
      for (const auto& c : DonorCatalog())
        cards[c.sourceID] = &c;
      std::set<int> assigned;
      std::map<std::string, int> sizes;
      for (const auto& p : players) {
        auto c = cards.find(p[2]);
        if (!ids.count(p[0]) || c == cards.end() || c->second->clubCode != p[0] ||
            !assigned.insert(c->second->databaseID).second)
          throw std::runtime_error("Invalid/duplicate 2026 roster identity");
        sizes[p[0]]++;
      }
      for (const auto& c : clubs)
        if (c[12] == "1" && (sizes[c[0]] < 11 || sizes[c[0]] > 40))
          throw std::runtime_error("Unplayable professional squad");
      exec("BEGIN IMMEDIATE");
      exec(
          "CREATE TABLE IF NOT EXISTS ufg_roster_2026(team_id INTEGER NOT NULL,player_id INTEGER NOT NULL UNIQUE,slot INTEGER NOT NULL,PRIMARY KEY(team_id,slot))");
      exec("DELETE FROM ufg_roster_2026");
      exec(
          "UPDATE players SET team_id=0,formationorder=999 WHERE team_id IN(SELECT team_id FROM ufg_club_bindings)");
      for (const auto& p : players) {
        const int id = cards.at(p[2])->databaseID, team = ids.at(p[0]);
        exec("UPDATE players SET team_id=" + std::to_string(team) + ",formationorder=" + p[1] +
             " WHERE id=" + std::to_string(id));
        exec("INSERT INTO ufg_roster_2026 VALUES(" + std::to_string(team) + "," +
             std::to_string(id) + "," + p[1] + ")");
      }
      exec("INSERT OR REPLACE INTO ufg_catalogue_state VALUES('clubs',202613)");
      exec("COMMIT");
    }
    ready = true;
    return true;
  } catch (const std::exception& e) {
    db->Execute("ROLLBACK");
    blunted::Log(blunted::e_Error, "DonorClubs", "Migration", e.what());
    return false;
  }
}
}
