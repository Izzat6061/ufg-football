// UFG_MODIFIED_NOTICE: UFG Football 2027 career (footballer and coach), 2026-12-03.
// Pure career logic with its own SQLite save. The match engine, the league calendar
// (competition::Store) and the club roster stay in their own modules.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
struct sqlite3;
namespace ufg::career {
enum Mode { kNone = 0, kPlayer = 1, kCoach = 2 };
// Footballer attributes, in this order everywhere (UI, save, training drills).
enum Attribute { kPace = 0, kShooting, kPassing, kDribbling, kDefending, kPhysical, kAttributes };
// Coach training focus.
enum Focus { kFocusAttack = 0, kFocusDefence, kFocusFitness, kFocusTactics, kFocusRest, kFocuses };
constexpr int kDaysBetweenMatches = 3;  // two training days and the match day
constexpr int kSessionsPerDay = 2;
constexpr int kTrainingEnergy = 20;
constexpr int kFormations = 5;
const char* FormationName(int index);   // 4-3-3, 4-4-2, 4-2-3-1, 3-5-2, 5-3-2
const char* AttributeName(int index);   // Russian, upper case
const char* FocusName(int index);       // Russian
struct Profile {
  int mode = kNone;
  int club = 0, league = 0, season = 1, day = 1, daysToMatch = kDaysBetweenMatches;
  int energy = 100, morale = 70, trust = 50, sessionsToday = 0;
  std::uint32_t seed = 2027;
  // footballer
  std::string name, role = "CF";
  int player = 0, age = 18, number = 9;
  std::array<int, kAttributes> attr{}, xp{};
  int goals = 0, assists = 0, apps = 0, ratingSum = 0;  // ratingSum in tenths
  int seasonGoals = 0, seasonAssists = 0, seasonApps = 0;
  int goalTarget = 5, appsTarget = 10;
  std::int64_t salary = 2000, value = 300000;
  int contractYears = 3, lastRating = 0;  // tenths
  // coach
  int formation = 0, mentality = 1, pressing = 1, tempo = 1, width = 1, focus = kFocusTactics;
  int sharpness = 50, fitness = 90, wins = 0, draws = 0, losses = 0, placeTarget = 8;
  // 2027.3: a pending event of the day (0 = none), the coach's team talk for the next match
  // (-1 = not chosen), a sacked coach, trophies won and an injury that keeps a player out.
  int event = 0, lastEvent = 0, talk = -1, sacked = 0, trophies = 0, injury = 0;
  // 2027.19: the coach's task for the next match (see ObjectiveText) and reached milestones
  // (bit flags, MilestoneNews).
  int objective = 0, milestones = 0, objectivesMet = 0;
  bool active() const { return mode == kPlayer || mode == kCoach; }
};
struct Offer {
  int club = 0;
  std::string clubName;
  std::int64_t salary = 0;
  int years = 3, expiresDay = 0;
};
struct News {
  int day = 0;
  std::string text;
};
// Club pool used for transfer offers: id, name and squad strength (0..1).
struct ClubInfo {
  int id = 0, league = 0;
  std::string name;
  float strength = .6f;
};
struct TrainResult {
  bool ok = false;
  int attribute = -1, gain = 0;  // points added to the attribute this session (0 or more)
  bool levelUp = false, great = false;
  std::string message;
};
// What the footballer did in one match (from the engine counters).
struct PlayerMatch {
  int goals = 0, assists = 0, shots = 0, passes = 0, completed = 0, touches = 0;
  int teamGoals = 0, opponentGoals = 0;
  bool played = true;
};
// ---- pure rules (no storage, unit-tested) -------------------------------------------------
std::array<int, kAttributes> StartingAttributes(const std::string& role);
int Overall(const Profile& p);  // footballer overall from the six attributes and the role
std::string RoleGroup(const std::string& role);  // "GK", "DEF", "MID", "ATT"
TrainResult Train(Profile& p, int attribute);
bool Rest(Profile& p, std::string& message);
// Ends the day: energy recovers, the next match gets closer. Returns news lines.
std::vector<std::string> EndDay(Profile& p);
bool MatchDay(const Profile& p);
// Match rating in tenths (40..100) and all career effects; returns the news line.
std::string ApplyPlayerMatch(Profile& p, const PlayerMatch& m);
// 2027.19: the coach's task for a footballer's next match, by position and form: 1 score,
// 2 assist, 3 pass accuracy 80 %+, 4 rating 7.0+, 5 clean sheet, 6 goal or assist.
int PickObjective(const Profile& p);
std::string ObjectiveText(int objective);
bool ObjectiveMet(int objective, const PlayerMatch& m, int rating);
int MatchRating(const PlayerMatch& m);
// Coach: one team session per day with the chosen focus.
bool TrainTeam(Profile& p, std::string& message);
std::string ApplyCoachMatch(Profile& p, int goalsFor, int goalsAgainst);
// Strength bonus (-0.05..+0.08) the coach's preparation adds to a simulated match.
float CoachEdge(const Profile& p);
// Engine tactic values for the coach settings ("team_pressure" etc., 0..1).
std::vector<std::pair<std::string, float>> TacticValues(const Profile& p);
// Instant result when a match is simulated (bench, or the coach skips watching).
std::pair<int, int> SimulateScore(float home, float away, std::uint32_t seed);
// Transfer offers for a footballer whose level outgrows the club, or after good form.
bool MaybeOffer(Profile& p, const std::vector<ClubInfo>& clubs, float clubStrength, Offer& offer);
void NewSeason(Profile& p, int place, int clubs);
std::string AverageRating(const Profile& p);  // "7.2" or "—"
std::int64_t MarketValue(const Profile& p);
// ---- events of the day and the dressing room (2027.3) -----------------------------------
struct Event {
  int id = 0;
  std::string title, text;
  std::vector<std::string> choices;
};
Event DescribeEvent(int id);
// Rolls a new event at the end of a day (about two days in five), never twice in a row.
bool MaybeEvent(Profile& p);
// Applies the chosen answer; returns the news line ("" if the choice was invalid).
std::string ResolveEvent(Profile& p, int choice);
const char* TalkName(int talk);
// Team talk effect: returns the strength bonus for a simulated match and adjusts morale.
float ApplyTalk(Profile& p, std::uint32_t roll);
// Clubs for a coach looking for a job (after a sacking or a strong season).
std::vector<Offer> CoachJobs(Profile& p, const std::vector<ClubInfo>& clubs, float level, int count);
// ---- storage ------------------------------------------------------------------------------
class Store {
public:
  ~Store();
  bool Open(const std::string& path);
  Profile Read();
  bool Save(const Profile& p);
  bool Reset();
  std::vector<News> ReadNews(int limit = 12);
  bool AddNews(int day, const std::string& text);
  std::vector<Offer> ReadOffers();
  bool AddOffer(const Offer& o);
  bool RemoveOffer(int club);
  bool ClearOffers();
  std::string Error() const { return error; }

private:
  sqlite3* db = nullptr;
  std::string error;
  bool Exec(const std::string& sql);
  bool Fail();  // keeps the database's message; always false
};
}  // namespace ufg::career
