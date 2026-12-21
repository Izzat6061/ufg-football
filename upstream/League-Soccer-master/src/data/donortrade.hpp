// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "careerdata.hpp"
#include "donorcatalog.hpp"
#include <algorithm>
#include <set>
namespace ufg {
// 2027 sale rules (one place, plain Russian messages):
//  * any player can be sold, starters included: the best bench player of the same line
//    (goalkeeper / defence / midfield / attack) takes the vacated place automatically;
//  * the club receives the full market value shown on the card;
//  * at least 14 players stay at the club and the last goalkeeper is never sold.
constexpr int kMinSquadAfterSale = 14;
inline int PositionLine(const std::string& role) {
  if (role.find("GK") != std::string::npos)
    return 0;
  if (role.find("CB") != std::string::npos || role.find("LB") != std::string::npos ||
      role.find("RB") != std::string::npos || role.find("WB") != std::string::npos ||
      role == "D")
    return 1;
  if (role.find("CF") != std::string::npos || role.find("ST") != std::string::npos ||
      role.find("WF") != std::string::npos || role.find("LW") != std::string::npos ||
      role.find("RW") != std::string::npos || role.find("SS") != std::string::npos)
    return 3;
  return 2;
}
inline std::string ValidateDonorTrade(const CareerSave& s, const DonorCard& c, bool sell) {
  if (!CanManageClub(s))
    return "Трансферы доступны в карьере за клуб.";
  if (s.club.clubID <= 0 || s.roster.size() < 11)
    return "Сначала выберите клуб в карьере.";
  if (c.databaseID <= 0 || c.price <= 0)
    return "Данные игрока не найдены.";
  auto owned = std::find_if(s.roster.begin(), s.roster.end(),
                            [&](const auto& p) { return p.databaseID == c.databaseID; });
  if (sell) {
    if (owned == s.roster.end())
      return "Этого игрока нет в вашей команде.";
    if (s.roster.size() <= size_t(kMinSquadAfterSale))
      return "В команде должно остаться не меньше 14 игроков. Сначала купите замену.";
    if (owned->position.find("GK") != std::string::npos &&
        std::count_if(s.roster.begin(), s.roster.end(), [](const auto& p) {
          return p.position.find("GK") != std::string::npos;
        }) <= 1)
      return "Нельзя продать единственного вратаря.";
  } else {
    if (owned != s.roster.end())
      return "Этот игрок уже в вашей команде.";
    if (s.roster.size() >= 40)
      return "В команде уже 40 игроков — сначала продайте кого-нибудь.";
    if (s.transferBudget < c.price)
      return "Не хватает трансферного бюджета.";
    long long wages = 0;
    for (const auto& p : s.roster)
      wages += p.wage;
    if (wages + std::max(1500LL, c.price / 1400) > s.wageBudget)
      return "Не хватает бюджета на зарплаты.";
  }
  return "";
}
inline void SyncDonorSquad(CareerSave& s) {
  std::set<int> assigned;
  int next = 1;
  for (auto& p : s.roster) {
    if (p.playerID <= 0 || assigned.count(p.playerID)) {
      while (assigned.count(next))
        ++next;
      p.playerID = next++;
    }
    assigned.insert(p.playerID);
  }
  std::set<int> valid;
  for (const auto& p : s.roster)
    valid.insert(p.playerID);
  auto& xi = s.squad.startingXIPlayerIDs;
  std::set<int> seen;
  xi.erase(std::remove_if(xi.begin(), xi.end(),
                          [&](int id) { return !valid.count(id) || !seen.insert(id).second; }),
           xi.end());
  for (const auto& p : s.roster)
    if (xi.size() < 11 && !seen.count(p.playerID)) {
      xi.push_back(p.playerID);
      seen.insert(p.playerID);
    }
  s.squad.benchPlayerIDs.clear();
  s.squad.reservesPlayerIDs.clear();
  for (const auto& p : s.roster)
    if (!seen.count(p.playerID))
      s.squad.benchPlayerIDs.push_back(p.playerID);
  s.squad.roster = s.roster;
  s.finance.transferBudget = s.transferBudget;
  s.finance.weeklyWageSpend = 0;
  for (const auto& p : s.roster)
    s.finance.weeklyWageSpend += p.wage;
  s.finances.playerWages = s.finance.weeklyWageSpend;
}
inline void ApplyDonorTrade(CareerSave& s, const DonorCard& c, bool sell) {
  SyncDonorSquad(s);
  if (sell) {
    auto it = std::find_if(s.roster.begin(), s.roster.end(),
                           [&](const auto& p) { return p.databaseID == c.databaseID; });
    PlayerCareerState released = *it;
    // A sold starter is replaced by the strongest bench player of the same line.
    auto& xi = s.squad.startingXIPlayerIDs;
    auto place = std::find(xi.begin(), xi.end(), released.playerID);
    if (place != xi.end()) {
      const int line = PositionLine(released.position);
      const PlayerCareerState* best = nullptr;
      for (int pass = 0; pass < 2 && !best; pass++)
        for (const auto& p : s.roster) {
          if (std::find(xi.begin(), xi.end(), p.playerID) != xi.end())
            continue;
          const int l = PositionLine(p.position);
          if ((pass == 0 ? l != line : (l == 0) != (line == 0)))
            continue;
          if (!best || p.ovr > best->ovr)
            best = &p;
        }
      if (best)
        *place = best->playerID;
      else
        xi.erase(place);
    }
    s.roster.erase(it);
    released.teamID = 0;
    s.transferBudget += c.price;
    s.finances.transferIncome += c.price;
    s.freeAgents.erase(std::remove_if(s.freeAgents.begin(), s.freeAgents.end(),
                                      [&](const auto& p) { return p.databaseID == c.databaseID; }),
                       s.freeAgents.end());
    s.freeAgents.push_back(released);
  } else {
    PlayerCareerState p;
    auto prior = std::find_if(s.freeAgents.begin(), s.freeAgents.end(),
                              [&](const auto& x) { return x.databaseID == c.databaseID; });
    if (prior != s.freeAgents.end()) {
      p = *prior;
      s.freeAgents.erase(prior);
    } else {
      p.name = c.name;
      p.position = c.role;
      p.preferredPosition = c.role;
      p.age = c.age;
      p.ovr = c.rating;
      p.pot = c.rating;
      p.value = c.price;
      p.fitness = 100;
      p.morale = 70;
    }
    int next = 1;
    for (const auto& old : s.roster)
      next = std::max(next, old.playerID + 1);
    for (const auto& old : s.freeAgents)
      next = std::max(next, old.playerID + 1);
    p.playerID = next;
    p.databaseID = c.databaseID;
    p.teamID = s.club.clubID;
    p.wage = std::max(1500LL, c.price / 1400);
    p.contract.yearsRemaining = 3;
    p.contract.wage = p.wage;
    s.roster.push_back(p);
    s.transferBudget -= c.price;
    s.finances.transferSpending += c.price;
  }
  SyncDonorSquad(s);
}
inline std::vector<int> DonorMatchRoster(const CareerSave& s) {
  std::vector<int> ids;
  std::set<int> used;
  for (int playerID : s.squad.startingXIPlayerIDs)
    for (const auto& p : s.roster)
      if (p.playerID == playerID && p.databaseID > 0 && used.insert(p.databaseID).second)
        ids.push_back(p.databaseID);
  for (const auto& p : s.roster)
    if (p.databaseID > 0 && used.insert(p.databaseID).second)
      ids.push_back(p.databaseID);
  return ids;
}
}
