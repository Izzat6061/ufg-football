// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "main.hpp"
#include "data/donorcatalog.hpp"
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
// Isolated migration harness: profile math is not exercised by this DB test.
float CalculateStat(float base, float profile, float age, e_DevelopmentCurveType) {
  return base * profile;
}
static void check(bool ok, const char* why) {
  if (!ok) {
    std::fprintf(stderr, "FAIL %s\n", why);
    std::exit(1);
  }
}
int main(int argc, char** argv) {
  check(argc == 4, "assets, packaged source DB, scratch writable DB");
  if (!std::filesystem::exists(argv[3]))
    std::filesystem::copy_file(argv[2], argv[3]);
  check(database.Load(argv[3]), "writable copy opened");
  std::filesystem::current_path(argv[1]);
  check(ufg::EnsureDonorCatalog(), "production idempotent migration");
  const auto& cards = ufg::DonorCatalog();
  check(cards.size() == 22, "twelve market plus ten distinct donor club cards");
  std::set<int> ids;
  for (const auto& c : cards) {
    check(c.databaseID > 0 && ids.insert(c.databaseID).second, "distinct stable native IDs");
    auto row = database.Query("SELECT id,role,profile_xml FROM players WHERE id=" +
                              std::to_string(c.databaseID));
    check(row->data.size() == 1 && !row->data[0][1].empty() && !row->data[0][2].empty(),
          "playable native player exists");
    if (!c.avatar.empty())
      check(std::filesystem::exists(c.avatar), "bound portrait exists");
    if (c.sourceID == "FA_MESSI")
      check(c.databaseID == 264, "bind existing Lionel Messi, no duplicate");
    if (c.sourceID == "FA_RAMOS")
      check(c.databaseID == 334, "bind Sergio, not Adrian Ramos");
    if (c.sourceID == "FA_DEGEA")
      check(c.databaseID == 107, "compound surname de Gea");
    if (c.sourceID == "FA_MODRIC")
      check(c.databaseID == 270, "accented Modric identity");
    if (c.sourceID == "CUSTOM_IZZAT_J")
      check(c.role == "GK" && c.model == "vratar", "donor keeper ID/model/role linkage");
  }
  for (const auto& c : cards) {
    std::string role = c.role == "RWF"   ? "RM"
                       : c.role == "LWF" ? "LM"
                       : c.role == "AMF" ? "AM"
                       : c.role == "DMF" ? "DM"
                       : c.role == "CMF" ? "CM"
                                         : c.role;
    auto row = database.Query("SELECT role FROM players WHERE id=" + std::to_string(c.databaseID));
    check(row->data[0][0] == role, "donor role applied to new and existing native identity");
  }
  for (const auto& c : cards) {
    auto binding =
        database.Query("SELECT model FROM ufg_donor_bindings WHERE source_id='" + c.sourceID + "'");
    check(binding->data[0][0] == c.model,
          "model upgrade updates existing SQL binding without changing player ID");
    if (c.sourceID == "RMA_01")
      check(c.model == "courtois", "Curtua assigned to Courtois");
    if (c.sourceID == "RMA_03")
      check(c.model == "rudiger", "Rudiger owner");
    if (c.sourceID == "RMA_06")
      check(c.model == "tchouameni", "tchuameni owner");
    if (c.sourceID == "RMA_07")
      check(c.model == "valverde", "Valverde owner");
  }
  const auto* ronaldo = ufg::FindDonorCard(101);
  check(ronaldo && ronaldo->sourceID == "FA_RONALDO" && ronaldo->model == "ronaldo",
        "new Ronaldo mesh retains original market player ID and card");
  check(ufg::EnsureDonorCatalog(), "repeat succeeds");
  auto count = database.Query("SELECT COUNT(*) FROM ufg_donor_bindings");
  check(count->data[0][0] == "22", "no duplicate bindings");
  for (const auto& c : cards)
    std::printf("%s=%d ", c.sourceID.c_str(), c.databaseID);
  std::puts(
      "\nPASS production donor migration, existing real-player identities, native records and avatar/model bindings; run twice against same DB for upgrade verification");
}
