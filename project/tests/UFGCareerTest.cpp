// UFG_MODIFIED_NOTICE: UFG Football 2027 career rules test, 2026-12-03.
#include "mobile_career.hpp"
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
  check(TrainTeam(c, msg) && c.sharpness > 50 && !TrainTeam(c, msg), "one team session a day");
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
  ApplyCoachMatch(c, 2, 0);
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
  check(rolled && e.event >= 1 && e.event <= 8 && !DescribeEvent(e.event).choices.empty(),
        "player event rolled from the player pool");
  check(!MaybeEvent(e), "never two pending events");
  check(ResolveEvent(e, 9).empty() && e.event, "invalid answer ignored");
  check(!ResolveEvent(e, 0).empty() && e.event == 0, "answer applies and clears the event");
  for (int id : {1, 2, 3, 4, 5, 6, 7, 8, 101, 102, 103, 104, 105, 106, 107, 108}) {
    Profile x;
    x.mode = id > 100 ? kCoach : kPlayer;
    x.attr = StartingAttributes("CF");
    for (int c = 0; c < 2; c++) {
      x.event = id;
      check(!ResolveEvent(x, c).empty(), "every event answer has an outcome");
    }
  }
  // Coach sacking and job offers.
  Profile s;
  s.mode = kCoach;
  s.trust = 10;
  ApplyCoachMatch(s, 0, 3);
  check(s.sacked == 1, "a coach with no trust left is sacked");
  std::vector<ClubInfo> pool = {{21, 1, "A", .60f}, {22, 1, "B", .62f}, {23, 1, "C", .90f}};
  auto jobs = CoachJobs(s, pool, .61f, 3);
  check(jobs.size() == 2 && jobs[0].club != 23 && jobs[1].club != 23, "jobs at a similar level");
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
