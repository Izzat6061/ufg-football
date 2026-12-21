// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <array>
#include <string>
#include <vector>

namespace ufg {
struct DonorCard {
  std::string sourceID, name, role, model, avatar;
  int databaseID = 0, age = 0, rating = 0;
  std::array<int, 9> stats{};
  long long price = 0;
  std::string clubCode, ratingSource = "UFG", alternateRoles;
  int eaID = 0, weight = 77;
  float height = 1.82f;
  std::array<int, 22> profileStats{};
};
std::vector<DonorCard> ParseDonorCatalog(const std::string& text);
// Idempotent migration into the existing writable DB, never replaces user data.
bool EnsureDonorCatalog();
const std::vector<DonorCard>& DonorCatalog();
const DonorCard* FindDonorCard(int databaseID);
}
