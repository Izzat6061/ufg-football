// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "data/donortrade.hpp"
#include "menu/career/career_persistence.hpp"
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstdlib>
static void check(bool ok, const char* why) {
  if (!ok) {
    std::fprintf(stderr, "FAIL %s\n", why);
    std::exit(1);
  }
}
int main(int argc, char** argv) {
  check(argc == 2, "save test path");
  CareerSave s;
  s.mode = CareerMode::OWNER_GM;
  s.club.clubID = 8;
  s.name = "Donor integration";
  s.transferBudget = 100000000;
  s.wageBudget = 1000000;
  for (int i = 0; i < 18; i++) {
    PlayerCareerState p;
    p.name = "Existing " + std::to_string(i);
    p.databaseID = i + 1;
    p.position = i == 0 ? "GK" : "CM";
    p.wage = 2000;
    p.value = 1000000;
    s.roster.push_back(p);
  }
  ufg::DonorCard c;
  c.databaseID = 901;
  c.sourceID = "CUSTOM_IZZATJON";
  c.name = "Izzatjon";
  c.role = "RWF";
  c.age = 18;
  c.rating = 88;
  c.price = 50000000;
  c.model = "izzat";
  c.avatar = "media/avatars/izzatjon.png";
  check(ufg::ValidateDonorTrade(s, c, false).empty(), "can afford donor");
  ufg::ApplyDonorTrade(s, c, false);
  check(s.transferBudget == 50000000 && s.roster.size() == 19 && s.roster.back().databaseID == 901,
        "real native player and exact debit");
  check(!ufg::ValidateDonorTrade(s, c, false).empty(), "duplicate rejected");
  std::set<int> unique;
  for (const auto& p : s.roster)
    check(p.playerID > 0 && unique.insert(p.playerID).second, "legacy zero IDs normalized");
  s.squad.startingXIPlayerIDs[8] = s.roster.back().playerID;
  ufg::SyncDonorSquad(s);
  auto ids = ufg::DonorMatchRoster(s);
  check(ids.size() == 19 && ids[8] == 901, "purchased player in actual starting match order");
  std::vector<TransferBid> bids;
  check(blunted::CareerPersistence::Save(s, bids, argv[1]), "production SQLite save");
  CareerSave reloaded;
  check(blunted::CareerPersistence::Load(reloaded, bids, argv[1]), "production SQLite reload");
  check(reloaded.transferBudget == 50000000 && reloaded.roster.back().databaseID == 901 &&
            ufg::DonorMatchRoster(reloaded)[8] == 901,
        "budget, native ID, lineup survive reload");
  check(ufg::ValidateDonorTrade(reloaded, c, true).empty(), "starter can be sold");
  ufg::ApplyDonorTrade(reloaded, c, true);
  check(reloaded.transferBudget == 100000000 && reloaded.roster.size() == 18 &&
            reloaded.freeAgents.back().databaseID == 901,
        "sell donor at full market value, remove from match roster");
  check(reloaded.squad.startingXIPlayerIDs.size() == 11, "bench player fills the vacated XI place");
  auto sold = ufg::DonorMatchRoster(reloaded);
  check(std::find(sold.begin(), sold.end(), 901) == sold.end(),
        "sold player cannot spawn for club");
  check(!ufg::ValidateDonorTrade(reloaded, c, true).empty(), "double sell blocked");
  ufg::ApplyDonorTrade(reloaded, c, false);
  check(reloaded.transferBudget == 50000000 && reloaded.roster.back().databaseID == 901 &&
            reloaded.freeAgents.empty(),
        "buyback retains native identity without free-agent duplicate");
  check(!ufg::ValidateDonorTrade(reloaded, c, false).empty(), "buyback duplicate rejected");
  reloaded.transferBudget = 0;
  ufg::DonorCard other = c;
  other.databaseID = 902;
  check(!ufg::ValidateDonorTrade(reloaded, other, false).empty(), "no overdraft");
  reloaded.transferBudget = 100000000;
  reloaded.wageBudget = 0;
  check(!ufg::ValidateDonorTrade(reloaded, other, false).empty(), "no wage overdraft");
  other.databaseID = 1;
  other.role = "GK";
  check(!ufg::ValidateDonorTrade(reloaded, other, true).empty(), "last goalkeeper protected");
  reloaded.roster.resize(11);
  other.databaseID = 2;
  check(!ufg::ValidateDonorTrade(reloaded, other, true).empty(), "minimum eleven protected");
  reloaded.mode = CareerMode::PLAYER;
  check(!ufg::ValidateDonorTrade(reloaded, other, false).empty(),
        "player mode cannot spend club budget");
  std::puts(
      "PASS donor transfer: budget/wage/ownership/duplicate/GK/minimum-roster/starter replacement, full-value resale, buy/sell/buyback, production SQLite save/reload and actual match lineup IDs");
}
