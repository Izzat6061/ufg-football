// UFG_MODIFIED_NOTICE: Actual SQL migrations and purchase/reload/crest regression, 2026-10-18.
#include "main.hpp"
#include "data/donorcatalog.hpp"
#include "data/donorclubs.hpp"
#ifdef UFG_LEGACY_SEED
#include "../../history/pre_market_20_11/project/jni/mobile_club.hpp"
#elif defined(UFG_V20_11_SEED)
#include "../../history/pre_media_20_13/project/jni/mobile_club.hpp"
#else
#include "mobile_club.hpp"
#endif
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <cmath>
#undef main
using namespace blunted;
using namespace ufg;
static blunted::Database database;
blunted::Database* GetDB() {
  return &database;
}
namespace blunted {
std::string file_to_string(const std::string& path) {
  std::ifstream in(path);
  return std::string((std::istreambuf_iterator<char>(in)), {});
}
void Log(e_LogType type, const std::string&, const std::string&, const std::string& text) {
  std::fprintf(stderr, "DB %s\n", text.c_str());
  if (type == e_FatalError)
    std::abort();
}
}
#include "UFGProductionCalculateStat.hpp"
#if !defined(UFG_LEGACY_SEED) && !defined(UFG_V20_11_SEED)
#include "UFGProductionMarketMetadata.hpp"
#endif
static void check(bool ok, const std::string& message) {
  if (!ok) {
    std::fprintf(stderr, "FAIL %s\n", message.c_str());
    std::exit(1);
  }
}
static int scalar(const std::string& sql) {
  auto r = database.Query(sql);
  return r->data.empty() ? 0 : std::stoi(r->data[0][0]);
}
static std::vector<std::vector<std::string>> rows(const std::string& sql) {
  return database.Query(sql)->data;
}
static std::vector<int> roster(int team) {
  std::vector<int> ids;
  for (const auto& r : rows("SELECT id FROM players WHERE team_id=" + std::to_string(team) +
                            " ORDER BY formationorder,id"))
    ids.push_back(std::stoi(r[0]));
  return ids;
}
static const DonorCard& card(const std::string& source) {
  for (const auto& c : DonorCatalog())
    if (c.sourceID == source)
      return c;
  check(false, "missing " + source);
  return DonorCatalog()[0];
}
int main(int argc, char** argv) {
  check(argc == 6 || argc == 7,
        "assets, source DB, scratch DB, personal DB and output folder required");
  if (!std::filesystem::exists(argv[3]))
    std::filesystem::copy_file(argv[2], argv[3]);
  check(database.Load(argv[3]), "scratch DB opened");
  std::filesystem::current_path(argv[1]);
#ifdef UFG_LEGACY_SEED
  check(EnsureDonorCatalog() && EnsureDonorClubs(), "actual legacy migrations");
  check(DonorCatalog().size() == 22, "legacy 22 cards");
  club::Store store;
  check(store.Open(argv[4]) && store.Ensure(8, roster(8)), "legacy personal roster");
  for (const auto* key : {"RMA_10", "CUSTOM_IZZATJON", "CUSTOM_IZZAT_J"}) {
    const auto& c = card(key);
    check(store.Buy(8, c.databaseID, c.price), "legacy purchase " + c.name);
  }
  check(store.Starter(8, card("CUSTOM_IZZAT_J").databaseID, 0),
        "custom goalkeeper explicitly started before upgrade");
  check(store.Read(8).balance == -235000000, "legacy budget fixture");
  std::puts(
      "PASS seeded actual 20.10 catalogue/clubs, saved purchases, custom keeper/XI and negative budget before migration.");
  return 0;
#elif defined(UFG_V20_11_SEED)
  check(EnsureDonorClubs(), "seed actual delivered 20.11 catalogue");
  auto initial = roster(8);
  for (const auto* key : {"CUSTOM_IZZATJON", "CUSTOM_IZZAT_J", "CUSTOM_ABDUKHOLIQOV"})
    initial.push_back(card(key).databaseID);
  std::swap(initial[0],
            *std::find(initial.begin(), initial.end(), card("CUSTOM_IZZAT_J").databaseID));
  club::Store store;
  check(store.Open(argv[4]) && store.Ensure(8, initial),
        "factory agents without purchase transaction");
  std::set<int> keeperIDs;
  for (const auto& c : DonorCatalog())
    if (c.role == "GK")
      keeperIDs.insert(c.databaseID);
  check(store.RefreshBase(8, roster(8), {}, keeperIDs), "20.11 saved profile stamped");
  check(store.Read(8).roster[0] == card("CUSTOM_IZZAT_J").databaseID,
        "reproduce unpaid factory keeper in Real XI");
  std::puts(
      "PASS seeded delivered 20.11 source and unpaid custom defaults in persisted Real roster.");
  return 0;
#else
  const bool factory = argc == 7;
  const bool upgraded =
      scalar("SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name='ufg_club_players'") >
      0;
  check(EnsureDonorClubs(), "current actual production migration");
  const auto& cards = DonorCatalog();
  check(cards.size() == 1660, "1660 distinct current cards");
  check(scalar("SELECT COUNT(*) FROM teams") == 58, "58 clubs including empty Media club");
  check(
      scalar(
          "SELECT COUNT(*) FROM players p JOIN ufg_club_bindings b ON b.team_id=p.team_id WHERE b.source_id='UBOY'") ==
          3,
      "Unwanted Boys has three actual media members");
  check(
      scalar(
          "SELECT COUNT(*) FROM players p JOIN ufg_club_bindings b ON b.team_id=p.team_id WHERE b.source_id='ALN'") >=
          11,
      "Al Nassr playable");
  check(
      scalar(
          "SELECT COUNT(*) FROM players p JOIN ufg_club_bindings b ON b.team_id=p.team_id WHERE b.source_id='MIA'") >=
          11,
      "Inter Miami playable");
  int official = 0, custom = 0, unrated = 0;
  std::set<int> ids;
  for (const auto& c : cards) {
    check(c.databaseID > 0 && ids.insert(c.databaseID).second, "stable unique native player IDs");
    if (c.ratingSource == "FC26")
      official++;
    else if (c.ratingSource == "UFG")
      custom++;
    else
      unrated++;
    if (!c.avatar.empty())
      check(std::filesystem::exists(c.avatar), "portrait exists: " + c.avatar);
    auto row =
        database.Query("SELECT profile_xml FROM players WHERE id=" + std::to_string(c.databaseID));
    check(row->data.size() == 1, "native player exists");
    const auto& xml = row->data[0][0];
    const auto at = xml.find("<physical_reaction>");
    check(at != std::string::npos, "native reaction stat");
    const float profile = std::stof(xml.substr(at + 19));
    check(std::fabs(CalculateStat(c.rating / 100.f, profile, c.age, e_DevelopmentCurveType_Normal) -
                    c.profileStats[1] / 100.f) < .00002f,
          "production age/attribute calibration: " + c.name);
  }
  check(official == 1389 && custom == 6 && unrated == 265,
        "official, custom and missing ratings never conflated");
  check(card("EA_20801").databaseID == 101 && card("EA_20801").rating == 85 &&
            card("EA_20801").clubCode == "ALN",
        "Ronaldo keeps original entity and FC26 rating");
  check(card("EA_158023").databaseID == 264 && card("EA_158023").rating == 86 &&
            card("EA_158023").clubCode == "MIA",
        "Messi identity and affiliation");
  check(card("EA_176580").rating == 79 && card("EA_176580").clubCode == "MIA", "Suarez FC26/club");
  check(card("EA_241637").model == "tchouameni" && card("EA_234396").model == "hammaga",
        "real EA identities prevent Davies/Tchouameni model confusion");
  check(scalar("SELECT team_id FROM players WHERE id=220") == 0,
        "retired Kroos removed from default active squad");
  check(!FindDonorCard(220), "retired legacy entry is not resold under a new name");
  for (
      const auto& row : rows(
          "SELECT t.id,COUNT(*) FROM teams t JOIN players p ON p.team_id=t.id GROUP BY t.id HAVING COUNT(*)>=11")) {
    const int team = std::stoi(row[0]);
    check(std::stoi(row[1]) <= 40, "native roster cap");
    auto first = database.Query("SELECT role FROM players WHERE team_id=" + std::to_string(team) +
                                " ORDER BY formationorder,id LIMIT 1");
    check(first->data[0][0] == "GK", "every playable club starts a goalkeeper");
  }
  std::set<int> previous, keepers, factoryAgents;
  for (const auto& c : cards)
    if (c.sourceID.rfind("CUSTOM_", 0) == 0 && c.clubCode.empty())
      factoryAgents.insert(c.databaseID);
  for (const auto& r : rows("SELECT player_id FROM ufg_roster_previous WHERE team_id=8"))
    previous.insert(std::stoi(r[0]));
  for (const auto& r : rows("SELECT id FROM players WHERE role='GK'"))
    keepers.insert(std::stoi(r[0]));
  {
    club::Store store;
    check(store.Open(argv[4]), "open saved club");
    auto before = store.Read(8);
    if (!before.ready())
      check(store.Ensure(8, roster(8)), "fresh roster seeded");
    check(store.RefreshBase(8, roster(8), previous, keepers, factoryAgents),
          "transactional base refresh");
    auto after = store.Read(8);
    check(after.ready() && keepers.count(after.roster[0]),
          "refreshed roster has a real goalkeeper");
    if (factory) {
      check(after.balance == before.balance && after.balance == 10000000,
            "unpaid cleanup does not charge or refund budget");
      for (int id : factoryAgents)
        check(std::find(after.roster.begin(), after.roster.end(), id) == after.roster.end(),
              "unpaid default agent removed");
    }
    if (upgraded && !factory) {
      check(after.balance == before.balance && after.balance == -235000000,
            "existing budget/credit preserved");
      for (const auto* key : {"EA_231747", "CUSTOM_IZZATJON", "CUSTOM_IZZAT_J"})
        check(std::find(after.roster.begin(), after.roster.end(), card(key).databaseID) !=
                  after.roster.end(),
              "saved purchase retained");
      check(after.roster[0] == card("CUSTOM_IZZAT_J").databaseID,
            "user's selected custom keeper preserved");
    }
    auto saved = after;
    check(store.RefreshBase(8, roster(8), previous, keepers, factoryAgents), "refresh idempotent");
    check(store.Read(8).roster == saved.roster && store.Read(8).balance == saved.balance,
          "refresh never duplicates/spends");
    check(store.Buy(8, card("EA_20801").databaseID, card("EA_20801").price),
          "buy Ronaldo after refresh");
  }
  marketTeams.clear();
  for (
      const auto& r : rows(
          "SELECT t.id,t.name,t.shortname,t.logo_url,l.name,t.league_id,b.source_id FROM teams t JOIN leagues l ON l.id=t.league_id JOIN ufg_club_bindings b ON b.team_id=t.id"))
    marketTeams.push_back(
        {std::stoi(r[0]), r[1], r[2], "databases/default/" + r[3], r[4], std::stoi(r[5]), 0, r[6]});
  auto metadata = [&](bool owned, bool released) {
    std::ostringstream out;
    out << "{\"id\":" << card("EA_20801").databaseID;
    CardMetadata(out, card("EA_20801"), owned, 8, released);
    out << '}';
    return out.str();
  };
  check(metadata(false, false).find("\"clubCode\":\"ALN\"") != std::string::npos,
        "source club badge before purchase");
  check(metadata(true, false).find("\"clubCode\":\"RMA\"") != std::string::npos,
        "actual production serializer uses destination badge");
  {
    club::Store reload;
    check(reload.Open(argv[4]), "reopen purchases");
    auto owned = reload.Read(8);
    check(std::find(owned.roster.begin(), owned.roster.end(), 101) != owned.roster.end(),
          "purchase survives restart");
    check(reload.Sell(8, 101, card("EA_20801").price), "reserve resale succeeds");
    check(reload.Released(8).count(101), "sale recorded as clubless in saved context");
    check(metadata(false, true).find("\"clubCode\":\"\"") != std::string::npos,
          "released card has no original-club badge");
  }
  {
    club::Store reload;
    check(reload.Open(argv[4]) && reload.Released(8).count(101), "release status persists");
    check(reload.Buy(8, 101, card("EA_20801").price) && !reload.Released(8).count(101),
          "repurchase clears free-agent flag");
  }
  for (const auto* key : {"CUSTOM_IZZATJON", "CUSTOM_ABDUKHOLIQOV", "CUSTOM_IZZAT_J"})
    check(
        scalar("SELECT team_id FROM players WHERE id=" + std::to_string(card(key).databaseID)) == 0,
        "base custom identity is clubless");
  check(card("CUSTOM_IZZATJON").rating == 80 && card("CUSTOM_IZZATJON").role == "RW",
        "Izzatjon 80 right forward");
  check(card("CUSTOM_ABDUKHOLIQOV").rating == 77 && card("CUSTOM_ABDUKHOLIQOV").role == "CB",
        "Abduholiqov 77 centre back");
  check(card("CUSTOM_IZZAT_J").rating == 79 && card("CUSTOM_IZZAT_J").role == "GK",
        "Izzat keeper 79");
  for (const auto* key : {"CUSTOM_IZZATJON", "CUSTOM_ABDUKHOLIQOV", "CUSTOM_IZZAT_J"}) {
    const auto& c = card(key);
    auto q = rows("SELECT base_stat FROM players WHERE id=" + std::to_string(c.databaseID));
    check(std::fabs(std::stof(q[0][0]) - c.rating / 100.f) < .00001f,
          "rating revision updates actual saved player attributes");
  }
  for (const auto* key : {"CUSTOM_FARRUKH", "CUSTOM_ABDUJABBOROV", "CUSTOM_ISRAILOV"}) {
    const auto& c = card(key);
    check(c.clubCode == "UBOY", "three media players bind to Unwanted Boys");
    check(c.avatar.find("20_13.png") != std::string::npos,
          "three new portrait paths reach native catalogue");
    check(scalar("SELECT team_id FROM players WHERE id=" + std::to_string(c.databaseID)) > 0,
          "media players are assigned to club in actual database");
  }
  check(card("EA_20801").avatar == "media/avatars/ronaldo.png" &&
            card("EA_158023").avatar == "media/avatars/messi.png",
        "both original star portrait exceptions reach native catalogue");
  for (const auto* key : {"CUSTOM_FARRUKH", "CUSTOM_ABDUJABBOROV", "CUSTOM_ISRAILOV",
                          "CUSTOM_IZZATJON", "CUSTOM_ABDUKHOLIQOV", "CUSTOM_IZZAT_J"}) {
    const auto& c = card(key);
    auto persisted = rows("SELECT lastname FROM players WHERE id=" + std::to_string(c.databaseID));
    check(persisted.size() == 1 && persisted[0][0] == c.name,
          "Latin media names migrate to actual saved player identities");
    for (unsigned char ch : c.name)
      check(ch < 128, "media display names use Latin characters");
  }
  check(CardDisplayStats().at("EA_192119") == std::array<int, 6>{85, 89, 76, 90, 46, 88},
        "production keeper JSON stats match FC26");
  check(metadata(false, false).find("detailStats") != std::string::npos,
        "production JSON includes six card stats");
  check(EnsureDonorClubs() && EnsureDonorCatalog(), "repeat production ensures");
  check(scalar("SELECT COUNT(*) FROM ufg_roster_2026") == 1657, "no duplicate roster migration");
  std::ofstream report(std::filesystem::path(argv[5]) / (factory    ? "factory_metadata.json"
                                                         : upgraded ? "upgrade_metadata.json"
                                                                    : "fresh_metadata.json"));
  report << "[" << metadata(false, false) << "," << metadata(true, false) << ","
         << metadata(false, true) << "]";
  std::printf(
      "PASS %s: actual SQL catalogue/club migration, 1660 stable entities, 58 clubs, calibrated native attributes, FC26 provenance, retired default removal, custom model/keeper and purchases/budget retained, buy/sell/reload, actual destination-club serializer.\n",
      upgraded ? "20.10 upgrade" : "fresh install");
#endif
}
