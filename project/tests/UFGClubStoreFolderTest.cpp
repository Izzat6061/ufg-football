// UFG_MODIFIED_NOTICE: UFG Football 2027 room squad test, 2026-12-15.
// 2027.29: on a phone without a career save the folder "user/" did not exist; SQLite does not
// create folders, so the personal club store never opened and both room phones said "squad not
// ready" with a club selected. The store must create its folder and work on a clean install.
#include "mobile_club.hpp"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

static void check(bool ok, const char* message) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}

int main(int argc, char** argv) {
  const std::filesystem::path root =
      std::filesystem::path(argc > 1 ? argv[1] : ".") / "club_store_folder_test";
  std::error_code ignored;
  std::filesystem::remove_all(root, ignored);
  const std::string file = (root / "user" / "personal_clubs.sqlite").string();
  ufg::club::Store store;
  check(store.Open(file), "the store opens although user/ does not exist yet");
  check(std::filesystem::exists(file), "the database file is created");
  std::vector<int> squad;
  for (int i = 1; i <= 18; i++)
    squad.push_back(100 + i);
  check(store.Ensure(59, squad), "a club squad can be stored");
  const auto profile = store.Read(59);
  check(profile.ready() && profile.roster.size() == 18, "the squad reads back ready (room roster)");
  std::printf("PASS UFGClubStoreFolderTest\n");
  return 0;
}
