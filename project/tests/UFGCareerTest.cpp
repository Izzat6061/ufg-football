// UFG_MODIFIED_NOTICE: UFG Football 2027 career rules test, 2026-12-03.
#include "career_coach.hpp"
#include "career_player.hpp"
#include "mobile_career.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
using namespace ufg::career;
static void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL career: %s\n", what);
    std::exit(1);
  }
}
// One coach against equal opponents: returns wins and points per 100 matches.
struct Season {
  int wins = 0, points = 0, mark = 0;
};
static Season PlayCoach(bool careful) {
  constexpr int kGames = 400;
  Season sum;
  Profile p;
  p.mode = kCoach;
  p.club = 1;
  p.seed = careful ? 11 : 12;
  SeedFormations(p);
  std::vector<int> energy(11, 90);
  for (int g = 0; g < kGames; g++) {
    Rival r;
    r.club = 100 + (g * 7) % 97;
    r.strength = .70f;
    r.style = StyleFor(r.club, r.strength, .70f);
    r.average = 70;
    r.star = 70 + g % 12;
    r.name = "Rival";
    r.starName = "Their Star";
    Eleven e;
    for (int day = 0; day < 3; day++) {
      std::string message;
      if (careful) {
        const int fresh = energy[0];
        const bool attack = r.style == kCounter || r.style == kHighPress || r.style == kDeepBlock;
        p.focus = fresh < 70 ? kFocusRest : attack ? kFocusAttack : kFocusDefence;
        TrainTeam(p, message);
        DoOffice(p, day == 0 ? kStudy : fresh < 76 ? kRecovery : kTalkToSquad, r.club, message);
      }
      for (int& one : energy)
        one = EnergyAfterDay(p, one, p.focus, careful, p.officeToday);
      EndDay(p);
    }
    if (careful) {
      p.mentality = BestAnswer(r.style, kMentality);
      p.pressing = BestAnswer(r.style, kPressing);
      p.tempo = BestAnswer(r.style, kTempo);
      p.width = BestAnswer(r.style, kWidth);
      p.mark = r.star >= r.average + 5;
    }
    e.freshness = energy[0];
    const Mood mood = MoodBefore(p, .70f, r.strength);
    int talk = -1;
    if (careful)
      for (int t = 0; t < 3; t++)
        if (talk < 0 || TalkValue(mood, t) > TalkValue(mood, talk))
          talk = t;
    Touchline t;
    t.names = {"One", "Two", "Three", "Four", "Five", "Six", "Seven", "Eight", "Nine", "Ten", "Eleven"};
    t.bench = {"Defender", "Midfielder", "Forward"};
    t.ratings.assign(11, 70);
    t.energy = energy;
    Kickoff(t, p, r, e, .70f, g % 2, TalkValue(mood, talk), false);
    PlayOn(t, p);
    for (int stop = 0; !t.finished; stop++) {
      check(stop < 6 && t.now.id && t.now.choices.size() >= 2 &&
                t.now.choices.size() == t.now.effect.size() &&
                t.now.choices.size() == t.now.outcome.size() && !t.now.text.empty(),
            "every stop is a case with answers");
      int choice = 0;
      if (careful)
        for (size_t i = 1; i < t.now.choices.size(); i++)
          if (t.now.effect[i] > t.now.effect[choice])
            choice = int(i);
      check(Answer(t, p, 99).empty() && t.now.id, "an unknown answer changes nothing");
      check(!Answer(t, p, choice).empty(), "an answer has a consequence");
      PlayOn(t, p);
    }
    check(std::abs(TouchlineEdge(t, p)) <= 22, "the edge stays within the scale");
    const Report report = FinishCoachMatch(p, t, t.goals, t.conceded);
    check(!report.line.empty() && report.rating >= 30 && report.rating <= 100, "coach report");
    sum.wins += t.goals > t.conceded;
    sum.points += t.goals > t.conceded ? 3 : t.goals == t.conceded ? 1 : 0;
    sum.mark += report.rating;
    if (p.sacked) {
      p.sacked = 0;
      p.trust = 50;
    }
    for (int& one : energy)
      one = EnergyAfterMatch(p, one, t.plan, 90);
  }
  sum.wins = sum.wins * 100 / kGames;
  sum.points = sum.points * 100 / kGames;
  sum.mark /= kGames;
  return sum;
}
int main(int argc, char** argv) {
  check(argc == 2, "database path or temp directory");
  std::filesystem::path file = argv[1];
  if (std::filesystem::is_directory(file)) {
    file /= "career2027_test.sqlite";
    std::filesystem::remove(file);
  }
  check(!std::filesystem::exists(file), "fresh database path");
  Profile p;
  p.mode = kPlayer;
  p.role = "CF";
  p.attr = StartingAttributes(p.role);
  const int start = Overall(p);
  check(start >= 66 && start <= 74, "starting footballer around 70");
  check(MatchDay(p) == false && p.daysToMatch == kDaysBetweenMatches, "first match in three days");
  // Two sessions a day, energy gated.
  auto a = Train(p, kShooting);
  check(a.ok && p.energy == 80 && p.sessionsToday == 1, "training costs energy");
  auto b = Train(p, kShooting);
  check(b.ok && !Train(p, kShooting).ok, "max two sessions a day");
  std::string msg;
  check(!Rest(p, msg), "rest also uses a slot");
  EndDay(p);
  check(p.day == 2 && p.sessionsToday == 0 && p.energy == 85 && p.daysToMatch == 2, "day ends");
  // Repeated training raises the overall.
  for (int d = 0; d < 30; d++) {
    p.daysToMatch = 3;
    Train(p, kShooting);
    Train(p, kDribbling);
    EndDay(p);
    p.energy = 100;
  }
  check(Overall(p) > start + 3, "training develops the player");
  // Match day: no training, the match result is applied.
  p.daysToMatch = 1;
  EndDay(p);
  check(MatchDay(p) && !Train(p, kPace).ok, "match day blocks training");
  PlayerMatch m;
  m.goals = 2;
  m.assists = 1;
  m.shots = 4;
  m.passes = 20;
  m.completed = 17;
  m.touches = 35;
  m.teamGoals = 3;
  m.opponentGoals = 1;
  const int rating = MatchRating(m);
  check(rating >= 85 && rating <= 100, "two goals and an assist rate high");
  p.objective = 1;  // 2027.19: the coach's task - score
  const int trustBefore = p.trust;
  const std::string line = ApplyPlayerMatch(p, m);
  check(p.apps == 1 && p.goals == 2 && p.assists == 1 && p.daysToMatch == kDaysBetweenMatches,
        "stats and next match");
  check(p.objectivesMet == 1 && p.trust > trustBefore, "met task raises trust");
  check(line.find("задача тренера выполнена") != std::string::npos, "task reported");
  check(p.objective >= 1 && p.objective <= 6, "next task chosen");
  check((p.milestones & 1) && line.find("первый гол") != std::string::npos, "first goal milestone");
  {
    Profile old;  // a save from before milestones: 60 goals, 30 assists, 120 matches
    old.mode = kPlayer;
    old.role = "CF";
    old.attr = StartingAttributes("CF");
    old.goals = 60;
    old.assists = 30;
    old.apps = 120;
    PlayerMatch one;
    one.goals = 1;
    one.teamGoals = 1;
    const int morale = old.morale;
    const std::string news = ApplyPlayerMatch(old, one);
    check(news.find("голов в карьере") == std::string::npos &&
              news.find("первый гол") == std::string::npos && old.morale <= morale + 12,
          "old milestones recorded silently");
    check((old.milestones & 0x7ff) == 0x36f, "old milestones recorded");  // 1,10,25,50 g; 10,25 a; 50,100 apps
  }
  check(ObjectiveMet(3, m, 70) && !ObjectiveMet(5, m, 70) && ObjectiveMet(6, m, 50),
        "task rules: 85% passing, conceded, goal or assist");
  PlayerMatch quiet;
  quiet.teamGoals = 0;
  quiet.opponentGoals = 2;
  check(MatchRating(quiet) < 62, "quiet loss rates low");
  // Offers once the player outgrows the club.
  std::vector<ClubInfo> clubs = {{11, 1, "Big Club", Overall(p) / 100.f + .02f},
                                 {12, 1, "Tiny Club", .40f}};
  ApplyPlayerMatch(p, m);
  Offer offer;
  bool got = false;
  for (int i = 0; i < 40 && !got; i++)
    got = MaybeOffer(p, clubs, .45f, offer);
  check(got && offer.club == 11 && offer.salary > p.salary, "offer from a fitting club");
  // Coach.
  Profile c;
  c.mode = kCoach;
  c.focus = kFocusTactics;
  SeedFormations(c);
  const int knew = c.known[c.formation];
  check(TrainTeam(c, msg) && c.known[c.formation] > knew && !TrainTeam(c, msg), "one team session a day");
  c.mentality = 2;
  c.pressing = 0;
  bool pressure = false;
  for (auto& kv : TacticValues(c))
    if (kv.first == "team_pressure")
      pressure = kv.second < .3f;
  check(pressure, "low pressing maps to low engine pressure");
  int homeGoals = 0, awayGoals = 0;
  for (std::uint32_t s = 1; s < 400; s++) {
    auto r = SimulateScore(.80f, .60f, s);
    homeGoals += r.first;
    awayGoals += r.second;
  }
  check(homeGoals > awayGoals * 2, "stronger side scores more in simulations");
  {
    Touchline t;
    Rival rival;
    rival.club = 5;
    Kickoff(t, c, rival, Eleven(), .65f, true, 0, true);
    check(t.active && t.live && !t.now.id, "a live match starts without a case");
    LiveStop(t, c, 31, 1, 0, 0);
    check(t.now.id && t.goals == 1 && t.stage == 1, "a live stop asks the coach at the real score");
    const Report report = FinishCoachMatch(c, t, 2, 0);
    check(report.gf == 2 && !report.factors.empty(), "the live match is explained");
  }
  check(c.wins == 1 && c.daysToMatch == kDaysBetweenMatches, "coach result");
  NewSeason(c, 3, 20);
  check(c.season == 2 && c.wins == 0, "coach season rollover");
  // Events of the day: one pending at a time, answers apply and clear it.
  Profile e;
  e.mode = kPlayer;
  e.attr = StartingAttributes("CF");
  bool rolled = false;
  for (int i = 0; i < 50 && !rolled; i++)
    rolled = MaybeEvent(e);
  check(rolled && e.event >= 1 && e.event <= 21 && !DescribeEvent(e.event).choices.empty(),
        "player event rolled from the player pool");
  check(!MaybeEvent(e), "never two pending events");
  check(ResolveEvent(e, 9).empty() && e.event, "invalid answer ignored");
  check(!ResolveEvent(e, 0).empty() && e.event == 0, "answer applies and clears the event");
  std::vector<int> ids;
  for (int id = 1; id <= 21; id++)
    ids.push_back(id);
  for (int id = 101; id <= 116; id++)
    ids.push_back(id);
  for (int id : ids) {
    Profile x;
    x.mode = id > 100 ? kCoach : kPlayer;
    x.attr = StartingAttributes("CF");
    x.club = 1;
    check(DescribeEvent(id).choices.size() >= 2 && !DescribeEvent(id).text.empty(), "every event has a text");
    for (size_t c = 0; c < DescribeEvent(id).choices.size(); c++) {
      x.event = id;
      check(!ResolveEvent(x, c).empty(), "every event answer has an outcome");
    }
  }
  // Coach sacking and job offers.
  Profile s;
  s.mode = kCoach;
  s.trust = 10;
  {
    Touchline t;
    Kickoff(t, s, Rival(), Eleven(), .70f, true, 0, true);
    FinishCoachMatch(s, t, 0, 3);
  }
  check(s.sacked == 1, "a coach with no trust left is sacked");
  std::vector<ClubInfo> pool = {{21, 1, "A", .60f}, {22, 1, "B", .62f}, {23, 1, "C", .90f}};
  auto jobs = CoachJobs(s, pool, .61f, 3);
  check(jobs.size() == 2 && jobs[0].club != 23 && jobs[1].club != 23, "jobs at a similar level");
  // 2027.61: the decisions of the coach decide. Equal squads, nothing but the work differs.
  const Season good = PlayCoach(true), idle = PlayCoach(false);
  std::printf("coach: careful %d%% wins, mark %d; idle %d%% wins, mark %d\n", good.wins, good.mark,
              idle.wins, idle.mark);
  check(good.wins >= 58 && idle.wins <= 45 && good.points > idle.points + 60 && good.mark > idle.mark + 8,
        "a coach who works wins clearly more than one who does not");
  // Every style has an answer that helps and one that hurts, each with its reason.
  for (int style = kPossession; style <= kLongBall; style++)
    for (int control = kMentality; control < kControls; control++) {
      const int best = BestAnswer(style, control), worst = WorstAnswer(style, control);
      check(AnswerValue(style, control, best) >= AnswerValue(style, control, worst) &&
                *AnswerWhy(style, control, best) && *AnswerWhy(style, control, worst),
            "answers to a style are explained");
    }
  // The footballer's key moments: the better player scores more, and every scene has three ways.
  {
    double goals[2] = {0, 0};
    for (int level = 0; level < 2; level++) {
      Profile f;
      f.mode = kPlayer;
      f.role = "CF";
      f.attr.fill(level ? 86 : 66);
      for (int i = 0; i < 400; i++) {
        f.seed = i * 7919 + 3;
        f.day = i;
        Moments scene;
        StartMoments(scene, f, .70f, .70f, i % 2);
        PlayMoments(scene, f);
        while (!scene.finished) {
          check(scene.now.choices.size() == 3 && scene.now.chance.size() == 3, "three ways in a scene");
          Act(scene, f, i % 3);
          PlayMoments(scene, f);
        }
        goals[level] += scene.line.goals;
      }
    }
    check(goals[1] > goals[0] * 1.25, "training pays off in the key moments");
  }
  {  // status, skills and own staff
    Profile f;
    f.mode = kPlayer;
    f.role = "CF";
    f.attr.fill(80);
    f.trust = 20;
    check(SquadStatus(f) == kBench, "little trust: the bench");
    f.trust = 60;
    check(SquadStatus(f) == kStarter, "trust: the first eleven");
    check(PerkPoints(f) > 0 && TakePerk(f, 0, msg) && HasPerk(f, 0) && !TakePerk(f, 0, msg),
          "a skill is taken once");
    f.money = 0;
    check(!HireStaff(f, 0, msg), "no money, no staff");
    f.money = 1000000;
    check(HireStaff(f, 0, msg) && f.staff[0] == 1, "a specialist is hired");
    check(InjuryRisk(f, kHard) >= InjuryRisk(f, kLight), "hard work is riskier");
  }
  // Storage round trip.
  Store store;
  check(store.Open(file.string()), "open");
  p.name = "Иван O'Brien";
  p.event = 4;
  p.injury = 2;
  check(store.Save(p), "save");
  Profile r = store.Read();
  check(r.name == p.name && r.goals == p.goals && r.attr == p.attr && r.xp == p.xp &&
            r.seed == p.seed && r.salary == p.salary && r.mode == kPlayer && r.event == 4 &&
            r.injury == 2,
        "profile survives reload");
  {
    Profile deep = p;
    deep.team = 61;
    deep.fans = 33;
    deep.money = 1234567890;
    deep.perks = 5;
    deep.known = {80, 70, 60, 50, 40};
    deep.coachSkill = {1, 2, 3, 4};
    deep.staff = {3, 2, 1};
    deep.eleven = "1 2 3 4 5 6 7 8 9 10 11";
    deep.report = "{\"note\":\"O'Brien\"}";
    deep.reportOpen = 1;
    check(store.Save(deep), "deep save");
    const Profile back = store.Read();
    check(back.team == 61 && back.fans == 33 && back.money == deep.money && back.perks == 5 &&
              back.known == deep.known && back.coachSkill == deep.coachSkill && back.staff == deep.staff &&
              back.eleven == deep.eleven && back.report == deep.report && back.reportOpen == 1,
          "2027.61 fields survive reload");
    const std::map<int, int> tired = {{10, 55}, {11, 97}};
    check(store.SaveCondition(tired) && store.ReadCondition() == tired, "squad energy survives reload");
    check(store.Save(p), "save again");
  }
  check(store.AddNews(3, "Новость") && store.ReadNews().size() == 1, "news");
  check(store.AddOffer(offer) && store.ReadOffers().size() == 1 && store.RemoveOffer(offer.club) &&
            store.ReadOffers().empty(),
        "offers");
  // 2027.53: texts are bound, not pasted into the SQL - quotes and SQL inside a name stay a name.
  const std::string nasty = "O'Neil'); DROP TABLE news;--";
  p.name = nasty;
  check(store.Save(p) && store.Save(p) && store.Read().name == nasty, "hostile name is stored as is");
  check(store.AddNews(4, nasty) && store.ReadNews().size() == 2 && store.ReadNews()[0].text == nasty &&
            store.ReadNews()[0].day == 4,
        "hostile news line is stored as is");
  check(!store.AddNews(5, "") && store.ReadNews().size() == 2, "an empty news line is not stored");
  Offer other = offer;
  other.clubName = nasty;
  other.salary = 5000000000LL;
  check(store.AddOffer(offer) && store.AddOffer(other) && store.ReadOffers().size() == 1 &&
            store.ReadOffers()[0].clubName == nasty && store.ReadOffers()[0].salary == other.salary &&
            store.ReadOffers()[0].years == other.years &&
            store.ReadOffers()[0].expiresDay == other.expiresDay && store.ClearOffers(),
        "offer is replaced, texts and a 64-bit salary survive");
  for (int i = 0; i < 70; ++i)
    check(store.AddNews(10 + i, "n" + std::to_string(i)), "news line");
  check(store.ReadNews(100).size() == 60 && store.ReadNews(1)[0].text == "n69",
        "only the last 60 news lines are kept");
  check(store.Reset() && !store.Read().active(), "reset");
  std::puts("PASS career: training/energy/day cycle, match ratings, offers, coach sessions, "
            "tactic mapping, simulation and SQLite round trip");
}
