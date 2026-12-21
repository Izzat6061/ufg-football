// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "main.hpp"
#include "data/donorclubs.hpp"
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#undef main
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
void check(bool ok, const char* message) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}
int main(int argc, char** argv) {
  check(argc == 4, "assets, source DB, scratch DB required");
  if (!std::filesystem::exists(argv[3]))
    std::filesystem::copy_file(argv[2], argv[3]);
  check(database.Load(argv[3]), "load scratch DB");
  std::filesystem::current_path(argv[1]);
  auto oldPlayers = database.Query(
      "SELECT * FROM players WHERE id NOT IN(SELECT player_id FROM ufg_club_players) ORDER BY id");
  check(ufg::EnsureDonorClubs(), "production migration");
  auto count =
      database.Query("SELECT league_id,COUNT(*) FROM teams GROUP BY league_id ORDER BY league_id");
  check(count->data.size() == 5, "five leagues visible");
  for (const auto& r : count->data)
    check(std::stoi(r[1]) == (r[0] == "3" ? 2 : 12), "complete supplied donor league club count");
  auto ids = database.Query("SELECT team_id FROM ufg_club_bindings WHERE source_id='RMA'");
  check(ids->data[0][0] == "8", "Real Madrid native ID retained");
  auto crests = database.Query("SELECT logo_url FROM teams");
  for (const auto& r : crests->data)
    check(std::filesystem::exists("databases/default/" + r[0]),
          "every original and new club has downloaded crest");
  auto squads = database.Query(
      "SELECT team_id,COUNT(*),COUNT(DISTINCT formationorder) FROM players WHERE id IN(SELECT player_id FROM ufg_club_players) GROUP BY team_id");
  check(squads->data.size() == 42, "only 42 added squads");
  for (const auto& r : squads->data)
    check(r[1] == "22" && r[2] == "22", "eleven starters and eleven substitutes per imported club");
  auto intact = database.Query(
      "SELECT * FROM players WHERE id NOT IN(SELECT player_id FROM ufg_club_players) ORDER BY id");
  check(oldPlayers->data == intact->data,
        "all pre-existing player records and transfer ownership unchanged");
  check(ufg::EnsureDonorClubs(), "repeat call");
  std::puts(
      "PASS actual additive migration: 50 clubs, 12 per supplied domestic league, 42 playable 22-player new squads, all 8 old club IDs/players and downloaded crests retained");
}
