// UFG_MODIFIED_NOTICE: FC26 factual catalogue and stable identity migration, 2026-10-18.
#include "donorcatalog.hpp"
#include "main.hpp"
#include "base/utils.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace ufg {
namespace {
std::vector<DonorCard> cards;
bool ready = false;
std::unordered_map<int, size_t> cardIndex;
std::string SQL(const std::string& value) {
  std::string s = "'";
  for (char c : value) {
    s += c;
    if (c == '\'')
      s += '\'';
  }
  return s + "'";
}
std::vector<std::string> Fields(std::string line, char separator = '\t') {
  if (!line.empty() && line.back() == '\r')
    line.pop_back();
  std::vector<std::string> p;
  size_t start = 0;
  for (size_t i = 0; i <= line.size(); i++)
    if (i == line.size() || line[i] == separator) {
      p.push_back(line.substr(start, i - start));
      start = i + 1;
    }
  return p;
}
std::vector<std::vector<std::string>> Rows(const std::string& file, int size) {
  std::vector<std::vector<std::string>> rows;
  std::istringstream in(blunted::file_to_string(file));
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty())
      continue;
    auto p = Fields(line);
    if (int(p.size()) != size)
      throw std::runtime_error("Catalogue alias columns");
    rows.push_back(std::move(p));
  }
  return rows;
}
std::string NativeRole(std::string role) {
  role = role.substr(0, role.find(','));
  if (role == "RW" || role == "RWF")
    return "RM";
  if (role == "LW" || role == "LWF")
    return "LM";
  if (role == "CMF")
    return "CM";
  if (role == "DMF" || role == "CDM")
    return "DM";
  if (role == "AMF" || role == "CAM")
    return "AM";
  if (role == "ST" || role == "SS")
    return "CF";
  if (role == "LWB")
    return "LB";
  if (role == "RWB")
    return "RB";
  return role;
}
std::string Profile(const DonorCard& c) {
  static const char* keys[] = {"physical_balance",
                               "physical_reaction",
                               "physical_acceleration",
                               "physical_velocity",
                               "physical_stamina",
                               "physical_agility",
                               "physical_shotpower",
                               "technical_standingtackle",
                               "technical_slidingtackle",
                               "technical_ballcontrol",
                               "technical_dribble",
                               "technical_shortpass",
                               "technical_highpass",
                               "technical_header",
                               "technical_shot",
                               "technical_volley",
                               "mental_calmness",
                               "mental_workrate",
                               "mental_resilience",
                               "mental_defensivepositioning",
                               "mental_offensivepositioning",
                               "mental_vision"};
  const float scale =
      4 * CalculateStat(c.rating / 100.f, .25f, c.age, e_DevelopmentCurveType_Normal);
  std::string xml;
  for (int i = 0; i < 22; i++) {
    int value = c.profileStats[i] > 0 ? c.profileStats[i] : c.rating;
    xml += "<" + std::string(keys[i]) + ">" + std::to_string((value / 100.f) / scale) + "</" +
           keys[i] + ">";
  }
  return xml;
}
}
std::vector<DonorCard> ParseDonorCatalog(const std::string& text) {
  std::vector<DonorCard> result;
  std::set<std::string> unique;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty())
      continue;
    auto p = Fields(line);
    if (p.size() != 17 && p.size() != 24)
      throw std::runtime_error("Donor card column count");
    DonorCard c;
    c.sourceID = p[0];
    c.name = p[1];
    c.age = std::stoi(p[2]);
    c.role = p[3];
    c.rating = std::stoi(p[4]);
    for (int i = 0; i < 9; i++) {
      c.stats[i] = std::stoi(p[i + 5]);
      if (c.stats[i] < 1 || c.stats[i] > 99)
        throw std::runtime_error("Donor stat range");
    }
    c.price = std::stoll(p[14]);
    c.model = p[15];
    {
      // 2027.21: the catalogue gave Neymar the shared generic body, so neither the match nor the
      // transfer-market stage ever showed his own model (neymar.ufgp, reveal neymar.ufgr).
      std::string lower = c.name;
      std::transform(lower.begin(), lower.end(), lower.begin(),
                     [](unsigned char ch) { return char(std::tolower(ch)); });
      if (c.model == "hammaga" && lower.find("neymar") != std::string::npos)
        c.model = "neymar";
    }
    c.avatar = p[16];
    if (p.size() == 24) {
      c.clubCode = p[17];
      c.ratingSource = p[18];
      c.eaID = std::stoi(p[19]);
      c.height = std::stof(p[20]);
      c.weight = std::stoi(p[21]);
      c.alternateRoles = p[22];
      auto values = Fields(p[23], ',');
      if (values.size() != 22)
        throw std::runtime_error("Native profile columns");
      for (int i = 0; i < 22; i++) {
        c.profileStats[i] = std::stoi(values[i]);
        if (c.profileStats[i] < 1 || c.profileStats[i] > 99)
          throw std::runtime_error("Native profile range");
      }
    }
    if (!unique.insert(c.sourceID).second || c.name.empty() || c.age < 15 || c.age > 50 ||
        c.rating < 1 || c.rating > 99 || c.price <= 0 || !std::isfinite(c.height) ||
        c.height < 1.4f || c.height > 2.2f || c.weight < 40 || c.weight > 130 || c.model.empty() ||
        c.model.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") != std::string::npos)
      throw std::runtime_error("Invalid donor card");
    if (c.ratingSource != "FC26" && c.ratingSource != "UFG" && c.ratingSource != "UNRATED")
      throw std::runtime_error("Unknown rating provenance");
    result.push_back(std::move(c));
  }
  return result;
}
bool EnsureDonorCatalog() {
  if (ready)
    return true;
  auto* db = GetDB();
  if (!db)
    return false;
  try {
    auto imported = ParseDonorCatalog(blunted::file_to_string("media/donor/players.tsv"));
    if (imported.size() < 12 || imported.size() > 5000)
      throw std::runtime_error("Catalogue size");
    auto exec = [&](const std::string& sql) {
      if (!db->Execute(sql))
        throw std::runtime_error("Catalogue transaction failed");
    };
    auto scalar = [&](const std::string& sql) {
      auto r = db->Query(sql);
      return r->data.empty() ? 0 : std::stoi(r->data[0][0]);
    };
    exec("BEGIN IMMEDIATE");
    exec(
        "CREATE TABLE IF NOT EXISTS ufg_donor_bindings(source_id TEXT PRIMARY KEY,player_id INTEGER NOT NULL UNIQUE,model TEXT NOT NULL,avatar TEXT NOT NULL)");
    exec(
        "CREATE TABLE IF NOT EXISTS ufg_catalogue_state(key TEXT PRIMARY KEY,revision INTEGER NOT NULL)");
    const bool upgrade =
        scalar("SELECT revision FROM ufg_catalogue_state WHERE key='players'") < 202613;
    if (upgrade) {
      exec(
          "CREATE TABLE IF NOT EXISTS ufg_roster_previous(team_id INTEGER NOT NULL,player_id INTEGER NOT NULL,PRIMARY KEY(team_id,player_id))");
      exec(
          "INSERT OR IGNORE INTO ufg_roster_previous SELECT team_id,id FROM players WHERE team_id>0");
      for (const auto& a : Rows("media/donor/player_aliases.tsv", 2))
        if (!scalar("SELECT player_id FROM ufg_donor_bindings WHERE source_id=" + SQL(a[1])))
          exec("UPDATE ufg_donor_bindings SET source_id=" + SQL(a[1]) +
               " WHERE source_id=" + SQL(a[0]));
    }
    std::map<std::string, int> ids;
    std::set<int> bound;
    auto bindings = db->Query("SELECT source_id,player_id FROM ufg_donor_bindings");
    for (const auto& r : bindings->data) {
      ids[r[0]] = std::stoi(r[1]);
      bound.insert(std::stoi(r[1]));
    }
    std::map<std::string, int> aliases;
    if (upgrade) {
      for (const auto& a : Rows("media/donor/native_aliases.tsv", 4)) {
        int id = scalar("SELECT id FROM players WHERE id=" + a[1] + " AND firstname=" + SQL(a[2]) +
                        " AND lastname=" + SQL(a[3]));
        if (id && !bound.count(id))
          aliases.emplace(a[0], id);
      }
      if (scalar(
              "SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name='ufg_club_players'"))
        for (const auto& a : Rows("media/donor/club_aliases.tsv", 3)) {
          int id = scalar(
              "SELECT p.id FROM ufg_club_players b JOIN players p ON p.id=b.player_id WHERE b.source_id=" +
              SQL(a[1]) + " AND p.lastname=" + SQL(a[2]));
          if (id && !bound.count(id))
            aliases.emplace(a[0], id);
        }
    }
    int next = scalar("SELECT COALESCE(MAX(id),0)+1 FROM players");
    for (auto& c : imported) {
      auto found = ids.find(c.sourceID);
      bool insert = found == ids.end();
      if (!insert)
        c.databaseID = found->second;
      else {
        auto alias = aliases.find(c.sourceID);
        if (alias != aliases.end() && !bound.count(alias->second))
          c.databaseID = alias->second;
        if (!c.databaseID) {
          c.databaseID = next++;
          exec(
              "INSERT INTO players(id,team_id,nationalteam_id,firstname,lastname,role,age,base_stat,profile_xml,skincolor,hairstyle,haircolor,height,weight,formationorder,nationalteamformationorder) VALUES(" +
              std::to_string(c.databaseID) + ",0,-1,''," + SQL(c.name) + "," +
              SQL(NativeRole(c.role)) + "," + std::to_string(c.age) + "," +
              std::to_string(c.rating / 100.f) + "," + SQL(Profile(c)) + ",2,'short01','black'," +
              std::to_string(c.height) + "," + std::to_string(c.weight) + ",999,-1)");
        }
        exec("INSERT INTO ufg_donor_bindings VALUES(" + SQL(c.sourceID) + "," +
             std::to_string(c.databaseID) + "," + SQL(c.model) + "," + SQL(c.avatar) + ")");
        bound.insert(c.databaseID);
      }
      if (upgrade) {
        // Entity IDs and saved transactions are never replaced by an unrelated name.
        exec("UPDATE players SET firstname='',lastname=" + SQL(c.name) +
             ",role=" + SQL(NativeRole(c.role)) + ",age=" + std::to_string(c.age) +
             ",base_stat=" + std::to_string(c.rating / 100.f) + ",profile_xml=" + SQL(Profile(c)) +
             ",height=" + std::to_string(c.height) + ",weight=" + std::to_string(c.weight) +
             " WHERE id=" + std::to_string(c.databaseID));
        exec("UPDATE ufg_donor_bindings SET model=" + SQL(c.model) + ",avatar=" + SQL(c.avatar) +
             " WHERE player_id=" + std::to_string(c.databaseID));
      }
    }
    exec("INSERT OR REPLACE INTO ufg_catalogue_state VALUES('players',202613)");
    exec("COMMIT");
    cards = std::move(imported);
    cardIndex.clear();
    for (size_t i = 0; i < cards.size(); i++)
      cardIndex[cards[i].databaseID] = i;
    ready = true;
    return true;
  } catch (const std::exception& e) {
    db->Execute("ROLLBACK");
    blunted::Log(blunted::e_Error, "DonorCatalog", "Load", e.what());
    return false;
  }
}
const std::vector<DonorCard>& DonorCatalog() {
  EnsureDonorCatalog();
  return cards;
}
const DonorCard* FindDonorCard(int id) {
  if (!EnsureDonorCatalog())
    return nullptr;
  auto it = cardIndex.find(id);
  return it == cardIndex.end() ? nullptr : &cards[it->second];
}
}
