// UFG_MODIFIED_NOTICE: UFG Football 2027 career (footballer and coach), 2026-12-03.
// Pure career logic with its own SQLite save. The match engine, the league calendar
// (competition::Store) and the club roster stay in their own modules.
#pragma once
#include <array>
#include <cstdint>
#include <map>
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
  // 2027.61: cases between the matches - a case that comes back later (id, day) and the last ones.
  int later = 0, laterDay = 0;
  std::array<int, 4> recent{};
  // Footballer: team mates, supporters, money, skills (bits, career_player.hpp), own staff, matches
  // without a goal, "I want to leave", penalties (1 his, -1 declined this season), captain (1/-1).
  int team = 50, fans = 20, money = 0, perks = 0, dry = 0, wantsOut = 0, penalties = 0, captain = 0;
  int caps = 0, calledSeason = 0, rivalSeason = 0;
  std::array<int, 3> staff{};
  // Coach: the opponent he has studied (club id), what he did today besides the training, what the
  // team has drilled, the run of results (+ won, - lost), the same plan in a row, his marks and
  // skills (career_coach.hpp), how well the team knows each formation.
  int scouted = 0, officeToday = 0, prepAttack = 40, prepDefence = 40, setPieces = 0, stamina = 40;
  int streak = 0, samePlan = 0, lastPlan = 0, mark = 0, coachSum = 0, coachGames = 0;
  int squadBoost = 0, sponsorSeason = 0, reportOpen = 0;
  std::array<int, kFormations> known{{35, 35, 35, 35, 35}};
  std::array<int, 4> coachSkill{}, coachXp{};
  std::string eleven;  // the coach's own line-up: player ids in the order of the formation
  std::string report;  // analysis of the last match (JSON, written by the bridge)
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
  int duels = 0, errors = 0, cards = 0;  // 2027.61: from the key moments
  bool played = true;
};
// ---- pure rules (no storage, unit-tested) -------------------------------------------------
std::array<int, kAttributes> StartingAttributes(const std::string& role);
int Overall(const Profile& p);  // footballer overall from the six attributes and the role
std::string RoleGroup(const std::string& role);  // "GK", "DEF", "MID", "ATT"
TrainResult Train(Profile& p, int attribute, int load = 1);  // load: career_player.hpp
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
// Coach: one team session per day with the chosen focus (his match: career_coach.hpp).
bool TrainTeam(Profile& p, std::string& message);
// Engine tactic values for the coach settings ("team_pressure" etc., 0..1).
std::vector<std::pair<std::string, float>> TacticValues(const Profile& p);
// Instant result when a match is simulated (bench, or the coach skips watching).
std::pair<int, int> SimulateScore(float home, float away, std::uint32_t seed);
// Transfer offers for a footballer whose level outgrows the club, or after good form.
bool MaybeOffer(Profile& p, const std::vector<ClubInfo>& clubs, float clubStrength, Offer& offer);
// What the season gave: the goals reached, bonuses; call it before NewSeason.
std::vector<std::string> SeasonReview(Profile& p, int place);
void NewSeason(Profile& p, int place, int clubs);
void SeedFormations(Profile& p);  // a new team knows the coach's first formation
std::string AverageRating(const Profile& p);  // "7.2" or "—"
std::int64_t MarketValue(const Profile& p);
// ---- cases between the matches (career_story.cpp) ---------------------------------------
struct Event {
  int id = 0;
  std::string title, text;
  std::vector<std::string> choices;
};
Event DescribeEvent(int id);
// A case that fits the state of the career, or the consequence of an earlier answer.
bool MaybeEvent(Profile& p);
// Applies the chosen answer; returns the news line ("" if the choice was invalid).
std::string ResolveEvent(Profile& p, int choice);
const char* TalkName(int talk);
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
  // Energy of the coach's players (player id -> 0..100); a missing one is fresh.
  std::map<int, int> ReadCondition();
  bool SaveCondition(const std::map<int, int>& energy);
  std::string Error() const { return error; }

private:
  sqlite3* db = nullptr;
  std::string error;
  bool Exec(const std::string& sql);
  bool Fail();  // keeps the database's message; always false
};
}  // namespace ufg::career
