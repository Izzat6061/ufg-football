// UFG_MODIFIED_NOTICE: UFG Football 2027 coach career: the plan against an opponent, the talk, the
// match from the touchline and its analysis, 2026-12-23.
#pragma once
#include "mobile_career.hpp"

namespace ufg::career {
// 2027.61: how a club plays. Every style has answers that work against it and answers that do
// not; which is which decides the match together with the freshness, the line-up and the talks.
enum Style { kPossession = 0, kCounter, kHighPress, kWings, kDeepBlock, kLongBall, kStyles };
const char* StyleName(int style);
const char* StyleClue(int style);    // what everybody can see in their last matches
const char* StyleDanger(int style);  // known after a study of the opponent
const char* StyleWeakness(int style);
int StyleFormation(int style);
// The style is a trait of the club; against a much stronger side anybody defends deeper.
int StyleFor(int club, float opponentStrength, float ownStrength);
// Engine tactic values of a club that plays this way (same keys as TacticValues).
std::vector<std::pair<std::string, float>> StyleTactics(int style, bool chasing);

struct Rival {
  int club = 0, style = 0, star = 0, average = 0;  // ratings 0..99; star: the best outfield player
  float strength = .6f;
  std::string name, starName;
};
// The eleven the coach sends out, measured against the best one he could send.
struct Eleven {
  int rating = 70, best = 70, freshness = 80, misplaced = 0, tired = 0;
};
struct Plan {
  int formation = 0, mentality = 1, pressing = 1, tempo = 1, width = 1, mark = 0;
  int Get(int control) const;
  void Set(int control, int value);
};
// Controls of a plan, in this order everywhere.
enum Control { kFormation = 0, kMentality, kPressing, kTempo, kWidth, kControls };
const char* ControlName(int control);
const char* ControlValue(int control, int value);
int ControlValues(int control);

// One reason of the result: value in points of strength (100 points = 1.0), positive helps.
struct Factor {
  int value = 0;
  std::string name, why;
};
struct Verdict {
  std::vector<Factor> factors;  // strongest first
  int total = 0;                // sum of the factors
};
Plan PlanOf(const Profile& p);
int AnswerValue(int style, int control, int value);
const char* AnswerWhy(int style, int control, int value);
// The value that works best (or worst) against the style.
int BestAnswer(int style, int control);
int WorstAnswer(int style, int control);
// What the coach has decided so far, before the whistle.
Verdict Judge(const Profile& p, const Plan& plan, const Rival& rival, const Eleven& eleven,
              int talkValue);

// ---- the dressing room ---------------------------------------------------------------------
enum Mood { kFocused = 0, kRelaxed, kNervous, kDown };
Mood MoodBefore(const Profile& p, float own, float rival);
const char* MoodText(Mood mood);
int TalkValue(Mood mood, int talk);  // -5..5; talk: 0 calm, 1 for the fans, 2 hard
const char* TalkWhy(Mood mood, int talk);
Mood MoodAtBreak(int goalDifference, float own, float rival, int morale);
const char* BreakText(Mood mood, int goalDifference);

// ---- the week ------------------------------------------------------------------------------
enum Office { kStudy = 0, kTalkToSquad, kRecovery, kOffices };
const char* OfficeName(int office);
const char* OfficeNote(int office);
bool DoOffice(Profile& p, int office, int rivalClub, std::string& message);
enum CoachSkill { kSkillTactics = 0, kSkillMotivation, kSkillFitness, kSkillAnalysis, kCoachSkills };
const char* CoachSkillName(int skill);
const char* CoachSkillNote(int skill);
int AddCoachXp(Profile& p, int skill, int amount);  // levels gained

// Energy of a squad player (0..100) after a day / after a match.
int EnergyAfterDay(const Profile& p, int energy, int focus, bool trained, int office);
int EnergyAfterMatch(const Profile& p, int energy, const Plan& plan, int minutes);

// ---- the match from the touchline ------------------------------------------------------------
struct FeedLine {
  int minute = 0, kind = 0;  // 0 text, 1 our goal, 2 their goal, 3 good, 4 bad
  std::string text;
};
struct Case {
  int id = 0, minute = 0;
  std::string title, text;
  std::vector<std::string> choices;
  std::vector<int> effect;    // hidden: what each choice is worth
  std::vector<int> action;    // hidden: control * 10 + value to set, or -1
  std::vector<std::string> outcome;
};
struct Touchline {
  bool active = false, home = true, live = false, finished = false;
  int stage = 0, minute = 0, goals = 0, conceded = 0, subs = 0, style = 0, red = 0;
  int extra = 0;      // points won and lost by the decisions of this match
  int cases = 0, good = 0;
  float own = .6f, other = .6f;
  std::uint32_t seed = 2027;
  Plan plan;
  Rival rival;
  Eleven eleven;
  int talk = 0;       // value of the talks so far
  std::vector<std::string> names;  // our eleven, for the text (surnames), goalkeeper first
  std::vector<int> ratings, energy;
  std::vector<std::string> bench;
  Case now;
  std::vector<FeedLine> feed;
  std::vector<Factor> decisions;  // made during the match
};
// Minutes at which the coach is asked: 30, 45, 60, 75; then 90.
void Kickoff(Touchline& t, const Profile& p, const Rival& rival, const Eleven& eleven, float own,
             bool home, int talkValue, bool live);
// Plays up to the next stop and prepares its case (or finishes the match).
void PlayOn(Touchline& t, const Profile& p);
// Live match: the real score at a stop; prepares the case.
void LiveStop(Touchline& t, const Profile& p, int minute, int goals, int conceded, int freshness);
// Applies the answer to the case; returns the text of its consequence ("" if invalid).
std::string Answer(Touchline& t, Profile& p, int choice);
int TouchlineEdge(const Touchline& t, const Profile& p);  // points, -22..22

// ---- after the match -------------------------------------------------------------------------
struct Report {
  int gf = 0, ga = 0, rating = 60;      // the coach's mark in tenths
  int expected = 1;                      // 2 favourites, 1 equal, 0 underdogs
  std::vector<Factor> factors;
  std::string line;                      // for the news
  std::string lesson, lessonWhy;         // the order that would have helped most, if one was missed
};
Report FinishCoachMatch(Profile& p, const Touchline& t, int gf, int ga);
}  // namespace ufg::career
