// UFG_MODIFIED_NOTICE: Generated squads for clubs without a licensed roster, 2026-12-02.
#pragma once
#include <functional>
#include <string>
#include <vector>
namespace ufg {
struct GeneratedClub {
  std::string code, name, shortName, colour1, colour2;
  int league = 0, rating = 0;
};
struct GeneratedPlayer {
  std::string firstName, lastName, role, profile, hairStyle, hairColour;
  int slot = 0, rating = 0, age = 0, skin = 1, weight = 75;
  float height = 1.8f;
};
// 2027.51: league of the national teams ("Кубок Наций UFG"); never a domestic league.
constexpr int kNationsLeague = 90;
std::vector<GeneratedClub> ParseGeneratedClubs(const std::string& text);
// Deterministic: the same club code always yields the same 18-man squad.
std::vector<GeneratedPlayer> GenerateSquad(const GeneratedClub& club);
// Idempotent, transaction-backed: adds the missing clubs of the top divisions
// and the second divisions with generated squads; never touches user transfers.
bool EnsureGeneratedClubs();
// Idempotent: adds the 16 national teams (league kNationsLeague) with generated squads.
bool EnsureNationalTeams();
// Deterministic national-team squad for a three-letter team code ("UZB"); empty if unknown.
std::vector<GeneratedPlayer> GenerateNationalSquad(const std::string& code);
int NationalTeamCount();
// UFG 2027 career footballer. Six career attributes (pace, shooting, passing, dribbling,
// defending, physical) become the engine's 22-value profile, normalised like the catalogue.
std::string CareerProfileXml(const int attributes[6], int overall, int age,
                             const std::function<int(const std::string&)>& extra = {});
// Inserts a new player row for the club and returns its database ID (0 on failure).
int CreateCareerPlayer(int club, const std::string& name, const std::string& role,
                       const int attributes[6], int overall, int age);
// Rewrites rating/profile/age/club of an existing career player.
// extra: points added to an engine stat by the career's skills ("technical_shot", ...).
bool UpdateCareerPlayer(int id, int club, const int attributes[6], int overall, int age,
                        const std::function<int(const std::string&)>& extra = {});
}  // namespace ufg
