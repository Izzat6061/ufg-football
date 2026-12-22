// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <functional>
struct sqlite3;
namespace ufg::competition {
struct Club {
  int id = 0, league = 0;
  std::string name, logo;
  float strength = 0;  // squad average; only used to simulate the other division
};
// Promotion/relegation pairs (top division <-> second division); 0 if none.
int PartnerDivision(int league);
bool IsSecondDivision(int league);
// Clubs swapped between the divisions at the end of a season.
constexpr int kDivisionSwaps = 3;
struct Fixture {
  int id = 0, round = 0, home = 0, away = 0, hg = 0, ag = 0, winner = 0, ph = 0, pa = 0;
  bool played = false;
};
struct Standing {
  int team = 0, played = 0, w = 0, d = 0, l = 0, gf = 0, ga = 0, points = 0;
};
struct History {
  int season = 0, position = 0, points = 0, played = 0, gf = 0, ga = 0;
  std::string outcome;
};
struct View {
  int id = 0, number = 1, user = 0, league = 0, stage = 0;
  std::string type, key;
  bool complete = false;
  std::vector<Club> clubs;
  std::vector<Fixture> fixtures;
  std::vector<Standing> table;
  std::vector<History> history;
  Fixture next;
};
struct Selection {
  int league = 0, user = 0;
};
// 2027.55: what the player has earned in every match of every mode (friendlies too).
struct Manager {
  int points = 0, played = 0, w = 0, d = 0, l = 0, gf = 0, ga = 0, trophies = 0, streak = 0;
};
// Points of one match: 3 / 1 / 0 and, for a win, a bonus for what was at stake
// (ufg::MatchImportance: a big match, the play-offs ... the final).
int MatchPoints(int outcome, int importance);
// A separate, transaction-backed save: never replace the roster/career database.
class Store {
public:
  ~Store();
  bool Open(const std::string& path);
  bool Enter(const std::string& type, int league, int user, const std::vector<Club>& clubs);
  Selection LastSelection(const std::string& type);
  // universe: every playable club, used to fill and simulate the partner division.
  bool NextSeason(const std::vector<Club>& universe = {});
  bool Arm(int fixture);
  bool Finish(int home, int away, const std::string& stats, bool forfeit = false);
  View Read();
  Fixture Pending();
  Manager ReadManager();
  // outcome: 1 won, 0 drawn, -1 lost. Returns the points earned (-1: not saved).
  int Award(int outcome, int goalsFor, int goalsAgainst, int importance, bool trophy);
  std::string Error() const { return error; }

private:
  sqlite3* db = nullptr;
  std::string key, error;
  int current = 0;
  std::vector<Club> currentCatalogue;
  std::string catalogueKey;
  using Rows = std::vector<std::vector<std::string>>;
  Rows Query(const std::string& sql);
  void Exec(const std::string& sql);
  void PromoteAndRelegate(const View& v, int partner, const std::vector<Club>& universe);
  int Scalar(const std::string& sql);
  bool Transaction(const std::function<void()>& fn);
  void Create(const std::string& type, int league, int user, int number, std::vector<Club> clubs);
  void Schedule(int round, const std::vector<int>& ids, bool shuffle, std::uint32_t seed);
  void Progress();
  void SeedManager();
  void Archive();
  // The group stage alone (seeds the bracket), or every match of the tournament.
  std::vector<Standing> Table(bool wholeTournament = false);
};
}
