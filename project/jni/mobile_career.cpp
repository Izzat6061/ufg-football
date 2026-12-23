// UFG_MODIFIED_NOTICE: UFG Football 2027 career (footballer and coach), 2026-12-03.
#include "mobile_career.hpp"
#include "career_coach.hpp"
#include "career_internal.hpp"
#include "career_player.hpp"
#include <sqlite3.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
namespace ufg::career {
using namespace detail;
int detail::AddXp(Profile& p, int attribute, int amount) {
  if (attribute < 0 || attribute >= kAttributes || amount <= 0)
    return 0;
  int gained = 0;
  p.xp[attribute] += amount;
  while (p.xp[attribute] >= 100 && p.attr[attribute] < 99) {
    p.xp[attribute] -= 100;
    ++p.attr[attribute];
    ++gained;
  }
  if (p.attr[attribute] >= 99)
    p.xp[attribute] = 0;
  return gained;
}
namespace {
constexpr std::array<std::array<float, kAttributes>, 4> kWeights = {{
    {.20f, .30f, .10f, .25f, .00f, .15f},  // ATT
    {.12f, .13f, .32f, .25f, .08f, .10f},  // MID
    {.15f, .00f, .15f, .05f, .45f, .20f},  // DEF
    {.20f, .00f, .25f, .05f, .30f, .20f},  // GK (not offered in the UI)
}};
int GroupIndex(const std::string& role) {
  const std::string g = RoleGroup(role);
  return g == "ATT" ? 0 : g == "MID" ? 1 : g == "DEF" ? 2 : 3;
}
}  // namespace
const char* FormationName(int index) {
  static const char* names[kFormations] = {"4-3-3", "4-4-2", "4-2-3-1", "3-5-2", "5-3-2"};
  return names[Clamp(index, 0, kFormations - 1)];
}
const char* AttributeName(int index) {
  static const char* names[kAttributes] = {"СКОРОСТЬ", "УДАР", "ПАС", "ДРИБЛИНГ", "ЗАЩИТА",
                                           "ФИЗИКА"};
  return names[Clamp(index, 0, kAttributes - 1)];
}
const char* FocusName(int index) {
  static const char* names[kFocuses] = {"Атака", "Оборона", "Физподготовка", "Тактика", "Отдых"};
  return names[Clamp(index, 0, kFocuses - 1)];
}
std::string RoleGroup(const std::string& r) {
  if (r == "GK")
    return "GK";
  if (r == "CB" || r == "LB" || r == "RB" || r == "LWB" || r == "RWB")
    return "DEF";
  if (r == "CF" || r == "ST" || r == "LW" || r == "RW" || r == "SS" || r == "LWF" || r == "RWF")
    return "ATT";
  return "MID";
}
std::array<int, kAttributes> StartingAttributes(const std::string& role) {
  switch (GroupIndex(role)) {
    // 2027: a debutant who can hold his own (~70), not the weakest man on the pitch.
    case 0:
      return {74, 70, 62, 72, 34, 64};
    case 1:
      return {67, 62, 72, 70, 55, 63};
    case 2:
      return {66, 40, 62, 55, 72, 72};
    default:
      return {50, 20, 55, 30, 64, 62};
  }
}
int Overall(const Profile& p) {
  const auto& w = kWeights[GroupIndex(p.role)];
  float sum = 0;
  for (int i = 0; i < kAttributes; i++)
    sum += w[i] * p.attr[i];
  return Clamp(int(std::lround(sum)), 1, 99);
}
TrainResult Train(Profile& p, int attribute, int load) {
  TrainResult r;
  r.attribute = attribute;
  if (p.mode != kPlayer || attribute < 0 || attribute >= kAttributes) {
    r.message = "Тренировка недоступна";
    return r;
  }
  if (p.daysToMatch == 0) {
    r.message = "Сегодня матч — тренировки отменены";
    return r;
  }
  if (p.sessionsToday >= kSessionsPerDay) {
    r.message = "На сегодня хватит: завершите день";
    return r;
  }
  if (p.injury > 0) {
    r.message = "Вы травмированы: только восстановление";
    return r;
  }
  load = Clamp(load, 0, kLoads - 1);
  const int cost = LoadEnergy(load, attribute), risk = InjuryRisk(p, load);
  if (p.energy < cost) {
    r.message = "Мало энергии — отдохните";
    return r;
  }
  const int roll = Roll(p, 0, 25);
  r.great = roll >= 21;
  // Lower attributes grow faster; morale makes every session a little better.
  float amount = (24 + roll) * (1.45f - p.attr[attribute] / 100.f) * (.8f + p.morale / 250.f);
  if (r.great)
    amount *= 1.35f;
  amount *= std::clamp((100 - p.attr[attribute]) / 28.f, .2f, 1.f);  // the last points are the hardest
  static const float worth[kLoads] = {.6f, 1.f, 1.5f};
  amount *= worth[load] * (1.f + .12f * p.staff[kTrainer]);
  const int before = Overall(p);
  r.gain = AddXp(p, attribute, int(std::lround(amount)));
  r.levelUp = Overall(p) > before;
  p.energy -= cost;
  ++p.sessionsToday;
  if (p.trust < 55)  // later only matches convince the coach
    Add(p.trust, load == kHard ? 2 : load == kLight ? 0 : 1);
  r.ok = true;
  r.message = std::string(r.great ? "Отличная тренировка! " : "Тренировка завершена. ") +
              AttributeName(attribute) + (r.gain > 0 ? " +" + std::to_string(r.gain) : "") +
              (r.levelUp ? " · общий рейтинг " + std::to_string(Overall(p)) : "");
  if (risk > 0 && Roll(p, 0, 99) < risk) {
    p.injury = std::max(1, Roll(p, 2, 4) - p.staff[kPhysio] / 2);
    r.message += " · травма: дней без мяча — " + std::to_string(p.injury);
  }
  return r;
}
bool Rest(Profile& p, std::string& message) {
  if (p.sessionsToday >= kSessionsPerDay) {
    message = "День уже заполнен: завершите его";
    return false;
  }
  p.energy = Clamp(p.energy + 30, 0, 100);
  p.morale = Clamp(p.morale + 2, 0, 100);
  ++p.sessionsToday;
  message = "Отдых: энергия " + std::to_string(p.energy);
  return true;
}
std::vector<std::string> EndDay(Profile& p) {
  std::vector<std::string> news;
  if (p.daysToMatch == 0) {
    news.push_back("Сначала сыграйте матч");
    return news;
  }
  if (p.mode == kPlayer && p.sessionsToday == 0) {
    p.morale = Clamp(p.morale - 2, 0, 100);
    p.trust = Clamp(p.trust - 1, 0, 100);
    news.push_back("Пропущен день без тренировки: тренер заметил");
  }
  ++p.day;
  p.sessionsToday = 0;
  if (p.injury > 0 && --p.injury == 0)
    news.push_back("Врачи дали добро: можно снова играть");
  p.energy = Clamp(p.energy + 25 + 5 * p.staff[kPhysio], 0, 100);
  p.officeToday = 0;
  p.daysToMatch = std::max(0, p.daysToMatch - 1);
  if (p.daysToMatch == 0)
    news.push_back("Сегодня матч!");
  return news;
}
bool MatchDay(const Profile& p) {
  return p.daysToMatch == 0;
}
int MatchRating(const PlayerMatch& m) {
  if (!m.played)
    return 0;
  int r = 60;
  for (const auto& part : MarkParts(m))
    r += part.value;
  return Clamp(r, 40, 100);
}
int PickObjective(const Profile& p) {
  const std::string group = RoleGroup(p.role);
  const int roll = int((p.seed ^ (std::uint32_t(p.day) * 2654435761u)) >> 7) % 100;
  if (group == "ATT")
    return roll < 60 ? 1 : roll < 80 ? 6 : 4;
  if (group == "DEF" || group == "GK")
    return roll < 55 ? 4 : 5;
  if (p.role == "AM" || p.role == "LM" || p.role == "RM")  // (LW/RW are ATT above)
    return roll < 50 ? 2 : roll < 80 ? 6 : 3;
  return roll < 60 ? 3 : roll < 85 ? 4 : 2;
}
std::string ObjectiveText(int objective) {
  switch (objective) {
    case 1: return "забить гол";
    case 2: return "отдать голевую передачу";
    case 3: return "точность передач 80% и выше (не меньше 10 передач)";
    case 4: return "оценка 7.0 и выше";
    case 5: return "сыграть на ноль";
    case 6: return "забить или отдать голевую";
  }
  return "";
}
bool ObjectiveMet(int objective, const PlayerMatch& m, int rating) {
  switch (objective) {
    case 1: return m.goals > 0;
    case 2: return m.assists > 0;
    case 3: return m.passes >= 10 && m.completed * 100 >= m.passes * 80;
    case 4: return rating >= 70;
    case 5: return m.opponentGoals == 0;
    case 6: return m.goals + m.assists > 0;
  }
  return false;
}
namespace {
// Career milestones: announced only in the match that crosses them (a save from before
// milestones existed does not get every old one at once); hat-tricks every time.
std::string Milestones(Profile& p, const PlayerMatch& m) {
  std::string news;
  const int goalsBefore = p.goals - m.goals, assistsBefore = p.assists - m.assists,
            appsBefore = p.apps - 1;
  auto reach = [&](int bit, int before, int after, int at, const std::string& text) {
    if (before >= at)
      p.milestones |= 1 << bit;  // reached earlier: recorded silently
    else if (after >= at && !(p.milestones & (1 << bit))) {
      p.milestones |= 1 << bit;
      p.morale = Clamp(p.morale + 5, 0, 100);
      news += " · " + text;
    }
  };
  reach(0, goalsBefore, p.goals, 1, "первый гол в карьере!");
  reach(1, goalsBefore, p.goals, 10, "10 голов в карьере");
  reach(2, goalsBefore, p.goals, 25, "25 голов в карьере");
  reach(3, goalsBefore, p.goals, 50, "50 голов — легенда клуба");
  reach(4, goalsBefore, p.goals, 100, "100 голов в карьере!");
  reach(5, assistsBefore, p.assists, 10, "10 голевых передач");
  reach(6, assistsBefore, p.assists, 25, "25 голевых передач");
  reach(7, assistsBefore, p.assists, 50, "50 голевых передач");
  reach(8, appsBefore, p.apps, 50, "50 матчей в карьере");
  reach(9, appsBefore, p.apps, 100, "100 матчей в карьере");
  reach(10, appsBefore, p.apps, 200, "200 матчей в карьере");
  if (m.goals >= 3) {
    p.morale = Clamp(p.morale + 6, 0, 100);
    news += " · ХЕТ-ТРИК! Мяч матча остаётся у вас";
  }
  p.value = MarketValue(p);  // milestones count in the value (MarketValue)
  return news;
}
}  // namespace
std::string ApplyPlayerMatch(Profile& p, const PlayerMatch& m) {
  p.daysToMatch = kDaysBetweenMatches;
  p.sessionsToday = 0;
  const std::string score = std::to_string(m.teamGoals) + ":" + std::to_string(m.opponentGoals);
  if (!m.played) {
    p.lastRating = 0;
    p.money += int(p.salary);
    p.morale = Clamp(p.morale - 4, 0, 100);
    return "Матч " + score + " · вы не вышли на поле" +
           (p.injury > 0 ? std::string() : ". Доверие тренера растёт на тренировках");
  }
  const int rating = MatchRating(m);
  p.lastRating = rating;
  ++p.apps;
  ++p.seasonApps;
  p.goals += m.goals;
  p.seasonGoals += m.goals;
  p.assists += m.assists;
  p.seasonAssists += m.assists;
  p.ratingSum += rating;
  int mood = (rating - 65) / 2;
  if (mood < 0)
    mood = mood * (4 - p.staff[kPsychologist]) / 4;
  p.morale = Clamp(p.morale + mood, 0, 100);
  Earn(p.trust, rating >= 66 ? (rating - 66) / 4 : (rating - 66) / 3);
  // 2027.61: team mates value passes and work, supporters value goals; the captain answers for all.
  const bool won = m.teamGoals > m.opponentGoals, lost = m.teamGoals < m.opponentGoals;
  Earn(p.team, m.assists * 3 + (won ? 2 : lost ? -1 : 0) - (m.errors >= 3 ? 2 : 0));
  Earn(p.fans, m.goals * 3 + m.assists + (rating >= 75 ? 2 : rating < 52 ? -2 : 0));
  if (p.captain == 1) {
    Add(p.team, won ? 2 : 0);
    Add(p.trust, lost ? -2 : 0);
  }
  p.dry = m.goals ? 0 : p.dry + 1;
  std::int64_t fees = 0;
  for (int i = 0; i < kStaff; i++)
    fees += StaffFee(p, i, p.staff[i]);
  p.money += int(p.salary - fees);
  if (p.money < 0) {  // no money for them any more
    p.money = 0;
    p.staff = {};
  }
  p.energy = Clamp(p.energy - 35, 10, 100);
  // Playing teaches too: what you did in the match grows.
  AddXp(p, kShooting, m.shots * 6 + m.goals * 15);
  AddXp(p, kPassing, m.completed * 2 + m.assists * 15);
  AddXp(p, kDribbling, m.touches / 2);
  AddXp(p, kPhysical, 12);
  AddXp(p, kPace, 8);
  if (RoleGroup(p.role) == "DEF")
    AddXp(p, kDefending, 18);
  p.value = MarketValue(p);
  std::string line = "Матч " + score + " · оценка " + Tenths(rating);
  if (m.goals)
    line += " · голы: " + std::to_string(m.goals);
  if (m.assists)
    line += " · передачи: " + std::to_string(m.assists);
  // 2027.19: the coach's task for this match, then the next one.
  if (p.objective > 0) {
    if (ObjectiveMet(p.objective, m, rating)) {
      ++p.objectivesMet;
      Earn(p.trust, 4);
      p.morale = Clamp(p.morale + 4, 0, 100);
      // The skill the task trained: passing for passing, defending for a clean sheet, and for
      // the rating task the player's own trade.
      const std::string group = RoleGroup(p.role);
      const int skill = p.objective == 3   ? kPassing
                        : p.objective == 5 ? kDefending
                        : p.objective == 4 ? (group == "ATT" ? kShooting
                                              : group == "MID" ? kPassing
                                                               : kDefending)
                        : p.objective == 2 ? kPassing
                                           : kShooting;
      AddXp(p, skill, 25);
      line += " · задача тренера выполнена (+доверие)";
    } else {
      p.trust = Clamp(p.trust - 3, 0, 100);
      line += " · задача тренера не выполнена";
    }
  }
  line += Milestones(p, m);
  p.objective = PickObjective(p);
  line += " · следующая задача: " + ObjectiveText(p.objective);
  return line;
}
bool TrainTeam(Profile& p, std::string& message) {
  if (p.mode != kCoach) {
    message = "Только для тренера";
    return false;
  }
  if (p.daysToMatch == 0) {
    message = "Сегодня матч — готовьте состав";
    return false;
  }
  if (p.sessionsToday >= 1) {
    message = "Команда уже тренировалась сегодня";
    return false;
  }
  const int roll = Roll(p, 0, 4);
  int& known = p.known[Clamp(p.formation, 0, kFormations - 1)];
  std::string change;
  auto grow = [&](const char* name, int& v, int by) {
    const int before = v;
    Add(v, by);
    change += (change.empty() ? "" : ", ") + std::string(name) + " " + std::to_string(before) + " → " +
              std::to_string(v);
  };
  switch (p.focus) {
    case kFocusAttack:
      grow("атака", p.prepAttack, 17 + roll);
      break;
    case kFocusDefence:
      grow("оборона", p.prepDefence, 17 + roll);
      break;
    case kFocusTactics:
      grow("сыгранность в схеме", known, 15 + roll);
      break;
    case kFocusFitness:
      grow("выносливость", p.stamina, 13 + roll);
      break;
    default:
      grow("настроение", p.morale, 3);
      break;
  }
  ++p.sessionsToday;
  message = "Тренировка прошла: " + change;
  return true;
}
std::vector<std::pair<std::string, float>> TacticValues(const Profile& p) {
  static const float three[3] = {.25f, .5f, .8f};
  const int m = Clamp(p.mentality, 0, 2), pr = Clamp(p.pressing, 0, 2), t = Clamp(p.tempo, 0, 2),
            w = Clamp(p.width, 0, 2);
  return {{"counter_attack", three[m]},
          {"dribble_offensiveness", three[m]},
          {"position_offense_depth_factor", three[m]},
          {"position_defense_depth_factor", three[2 - m]},
          {"team_pressure", three[pr]},
          {"position_defense_midfieldfocus", three[pr]},
          {"support_distance", three[t]},
          {"position_offense_midfieldfocus", three[2 - t]},
          {"position_offense_width_factor", three[w]},
          {"position_defense_width_factor", three[w]},
          {"dribble_centermagnet", three[2 - w]}};
}
std::pair<int, int> SimulateScore(float home, float away, std::uint32_t seed) {
  auto sample = [&](float lambda) {
    // Knuth's Poisson sampler with the deterministic generator.
    const float limit = std::exp(-lambda);
    float product = 1;
    int k = 0;
    do {
      ++k;
      product *= (Next(seed) % 10000) / 10000.f;
    } while (product > limit && k < 10);
    return k - 1;
  };
  const float diff = home - away;
  return {sample(std::clamp(1.45f + diff * 4.5f, .25f, 4.f)),
          sample(std::clamp(1.10f - diff * 4.5f, .2f, 4.f))};
}
std::int64_t MarketValue(const Profile& p) {
  const double ageFactor = p.age <= 21 ? 1.3 : p.age <= 27 ? 1.0 : p.age <= 31 ? .7 : .35;
  // 2027.19: every career milestone reached adds 2 % (fame), kept on every recompute.
  int milestones = 0;
  for (unsigned bits = unsigned(p.milestones); bits; bits &= bits - 1)
    ++milestones;
  const double v = 50000.0 * std::pow(1.15, Overall(p) - 50) * ageFactor * (1.0 + .02 * milestones);
  return std::int64_t(v / 10000) * 10000;
}
std::string AverageRating(const Profile& p) {
  return p.apps ? Tenths(p.ratingSum / p.apps) : "—";
}
bool MaybeOffer(Profile& p, const std::vector<ClubInfo>& clubs, float clubStrength, Offer& offer) {
  if (p.mode != kPlayer || p.apps < 2)
    return false;
  const int overall = Overall(p);
  const bool outgrown = overall >= int(clubStrength * 100) + 2 || p.wantsOut;
  const bool inForm = p.apps && p.ratingSum / p.apps >= 70;
  if (!outgrown && !inForm)
    return false;
  if (Roll(p, 0, 99) >= (outgrown && inForm ? 45 : 25) + (p.wantsOut ? 25 : 0) + p.fans / 10)
    return false;
  std::vector<const ClubInfo*> fits;
  for (const auto& c : clubs) {
    const int level = int(c.strength * 100);
    if (c.id != p.club && level >= overall - 4 && level <= overall + 7)
      fits.push_back(&c);
  }
  if (fits.empty())
    return false;
  const auto* c = fits[Next(p.seed) % fits.size()];
  offer.club = c->id;
  offer.clubName = c->name;
  offer.salary = std::max<std::int64_t>(p.salary + 500, std::int64_t(overall) * overall * 3) *
                 (100 + p.fans / 4) / 100;
  offer.years = Roll(p, 2, 4);
  offer.expiresDay = p.day + 6;
  return true;
}
std::vector<std::string> SeasonReview(Profile& p, int place) {
  std::vector<std::string> lines;
  if (p.mode == kPlayer) {
    const bool goals = p.seasonGoals >= p.goalTarget, apps = p.seasonApps >= p.appsTarget;
    if (goals && apps) {
      const int bonus = int(p.salary * 5);
      p.money += bonus;
      Add(p.trust, 8);
      lines.push_back("Цели сезона выполнены: премия € " + std::to_string(bonus) + ", доверие тренера выросло");
    } else {
      Add(p.trust, -6);
      lines.push_back(std::string("Цель сезона не выполнена: ") +
                      (goals ? "мало матчей, " + std::to_string(p.seasonApps) + " из " + std::to_string(p.appsTarget)
                             : "голов " + std::to_string(p.seasonGoals) + " из " + std::to_string(p.goalTarget)));
    }
  } else if (p.mode == kCoach && place > 0)
    lines.push_back(place <= p.placeTarget
                        ? "Задача клуба выполнена: нужно было " + std::to_string(p.placeTarget) + "-е место или выше"
                        : "Задача клуба не выполнена: ждали " + std::to_string(p.placeTarget) + "-е место");
  return lines;
}
void SeedFormations(Profile& p) {
  p.known.fill(35);
  p.known[size_t(Clamp(p.formation, 0, kFormations - 1))] = 80;
}
void NewSeason(Profile& p, int place, int clubs) {
  ++p.season;
  p.daysToMatch = kDaysBetweenMatches;
  p.sessionsToday = 0;
  p.energy = 100;
  if (p.mode == kPlayer) {
    ++p.age;
    if (p.age >= 30)  // past the peak, pace and physique slowly drop
      for (int a : {kPace, kPhysical})
        p.attr[a] = std::max(30, p.attr[a] - (p.age - 29));
    p.seasonGoals = p.seasonAssists = p.seasonApps = 0;
    p.dry = 0;
    p.penalties = std::max(0, p.penalties);
    const int overall = Overall(p);
    const std::string g = RoleGroup(p.role);
    p.goalTarget = g == "ATT" ? 4 + (overall - 55) / 4 : g == "MID" ? 2 + (overall - 55) / 7 : 1;
    p.appsTarget = 12;
    if (--p.contractYears <= 0) {
      p.contractYears = 3;
      p.salary = std::max<std::int64_t>(p.salary, std::int64_t(overall) * overall * 3);
    }
    p.value = MarketValue(p);
  } else if (p.mode == kCoach) {
    p.trust = Clamp(p.trust + (place > 0 && place <= p.placeTarget ? 15 : -10), 0, 100);
    p.wins = p.draws = p.losses = 0;
    p.streak = p.samePlan = 0;
    p.squadBoost = 100;  // everybody is back from the holidays
    if (clubs > 0)
      p.placeTarget = Clamp(place > 0 ? place - 1 : p.placeTarget, 1, clubs);
  }
}
const char* TalkName(int talk) {
  static const char* names[3] = {"Спокойно", "За болельщиков", "Жёстко"};
  return talk >= 0 && talk < 3 ? names[talk] : "";
}
std::vector<Offer> CoachJobs(Profile& p, const std::vector<ClubInfo>& clubs, float level, int count) {
  std::vector<const ClubInfo*> fits;
  for (const auto& c : clubs)
    if (c.id != p.club && std::fabs(c.strength - level) <= .05f)
      fits.push_back(&c);
  std::vector<Offer> out;
  for (int i = 0; i < count && !fits.empty(); i++) {
    const size_t at = Next(p.seed) % fits.size();
    Offer o;
    o.club = fits[at]->id;
    o.clubName = fits[at]->name;
    o.salary = std::int64_t(fits[at]->strength * fits[at]->strength * 60000);
    o.years = Roll(p, 2, 3);
    o.expiresDay = p.day + 10;
    out.push_back(o);
    fits.erase(fits.begin() + at);
  }
  return out;
}
// ---- storage ------------------------------------------------------------------------------
namespace {
template <class Visit>
void Fields(Profile& p, Visit visit) {
  visit("mode", p.mode);
  visit("club", p.club);
  visit("league", p.league);
  visit("season", p.season);
  visit("day", p.day);
  visit("daysToMatch", p.daysToMatch);
  visit("energy", p.energy);
  visit("morale", p.morale);
  visit("trust", p.trust);
  visit("sessionsToday", p.sessionsToday);
  visit("player", p.player);
  visit("age", p.age);
  visit("number", p.number);
  for (int i = 0; i < kAttributes; i++) {
    visit(("attr" + std::to_string(i)).c_str(), p.attr[i]);
    visit(("xp" + std::to_string(i)).c_str(), p.xp[i]);
  }
  visit("goals", p.goals);
  visit("assists", p.assists);
  visit("apps", p.apps);
  visit("ratingSum", p.ratingSum);
  visit("seasonGoals", p.seasonGoals);
  visit("seasonAssists", p.seasonAssists);
  visit("seasonApps", p.seasonApps);
  visit("goalTarget", p.goalTarget);
  visit("appsTarget", p.appsTarget);
  visit("contractYears", p.contractYears);
  visit("lastRating", p.lastRating);
  visit("formation", p.formation);
  visit("mentality", p.mentality);
  visit("pressing", p.pressing);
  visit("tempo", p.tempo);
  visit("width", p.width);
  visit("focus", p.focus);
  visit("sharpness", p.sharpness);
  visit("fitness", p.fitness);
  visit("wins", p.wins);
  visit("draws", p.draws);
  visit("losses", p.losses);
  visit("placeTarget", p.placeTarget);
  visit("event", p.event);
  visit("lastEvent", p.lastEvent);
  visit("talk", p.talk);
  visit("sacked", p.sacked);
  visit("trophies", p.trophies);
  visit("injury", p.injury);
  visit("objective", p.objective);
  visit("milestones", p.milestones);
  visit("objectivesMet", p.objectivesMet);
  visit("later", p.later);
  visit("laterDay", p.laterDay);
  visit("team", p.team);
  visit("fans", p.fans);
  visit("money", p.money);
  visit("perks", p.perks);
  visit("dry", p.dry);
  visit("wantsOut", p.wantsOut);
  visit("penalties", p.penalties);
  visit("captain", p.captain);
  visit("caps", p.caps);
  visit("calledSeason", p.calledSeason);
  visit("rivalSeason", p.rivalSeason);
  visit("scouted", p.scouted);
  visit("officeToday", p.officeToday);
  visit("prepAttack", p.prepAttack);
  visit("prepDefence", p.prepDefence);
  visit("setPieces", p.setPieces);
  visit("stamina", p.stamina);
  visit("streak", p.streak);
  visit("samePlan", p.samePlan);
  visit("lastPlan", p.lastPlan);
  visit("mark", p.mark);
  visit("coachSum", p.coachSum);
  visit("coachGames", p.coachGames);
  visit("squadBoost", p.squadBoost);
  visit("sponsorSeason", p.sponsorSeason);
  visit("reportOpen", p.reportOpen);
  auto list = [&](const char* name, auto& values) {
    for (size_t i = 0; i < values.size(); i++)
      visit((name + std::to_string(i)).c_str(), values[i]);
  };
  list("recent", p.recent);
  list("staff", p.staff);
  list("known", p.known);
  list("coachSkill", p.coachSkill);
  list("coachXp", p.coachXp);
}
// One prepared statement: the values are bound, never pasted into the SQL text (2027.53).
class Statement {
public:
  Statement(sqlite3* db, const char* sql) {
    if (sqlite3_prepare_v2(db, sql, -1, &s, nullptr) != SQLITE_OK)
      s = nullptr;
  }
  ~Statement() { sqlite3_finalize(s); }
  Statement(const Statement&) = delete;
  Statement& operator=(const Statement&) = delete;
  Statement& Bind(int index, const std::string& v) {
    ok = s && sqlite3_bind_text(s, index, v.data(), int(v.size()), SQLITE_TRANSIENT) == SQLITE_OK && ok;
    return *this;
  }
  Statement& Bind(int index, long long v) {
    ok = s && sqlite3_bind_int64(s, index, v) == SQLITE_OK && ok;
    return *this;
  }
  // Runs a statement without rows; it can be bound and run again.
  bool Run() {
    const bool done = s && ok && sqlite3_step(s) == SQLITE_DONE;
    if (s)
      sqlite3_reset(s);
    ok = true;
    return done;
  }

private:
  sqlite3_stmt* s = nullptr;
  bool ok = true;
};
// A NULL cell reads as an empty string.
std::string Text(sqlite3_stmt* s, int column) {
  const auto* v = reinterpret_cast<const char*>(sqlite3_column_text(s, column));
  return v ? v : "";
}
}  // namespace
Store::~Store() {
  if (db)
    sqlite3_close(db);
}
bool Store::Exec(const std::string& sql) {
  char* e = nullptr;
  const int rc = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &e);
  if (rc != SQLITE_OK)
    error = e ? e : "Не удалось сохранить карьеру";
  sqlite3_free(e);
  return rc == SQLITE_OK;
}
bool Store::Fail() {
  error = sqlite3_errmsg(db);
  return false;
}
bool Store::Open(const std::string& path) {
  if (db)
    return true;
  // A fresh install has no user/ folder yet: SQLite creates files, not directories.
  std::error_code ec;
  const auto parent = std::filesystem::path(path).parent_path();
  if (!parent.empty())
    std::filesystem::create_directories(parent, ec);
  if (sqlite3_open_v2(path.c_str(), &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
                      nullptr) != SQLITE_OK) {
    error = "Не удалось открыть сохранение карьеры";
    if (db)
      sqlite3_close(db);
    db = nullptr;
    return false;
  }
  sqlite3_busy_timeout(db, 1000);
  return Exec(
      "CREATE TABLE IF NOT EXISTS profile(key TEXT PRIMARY KEY,value TEXT NOT NULL);"
      "CREATE TABLE IF NOT EXISTS news(id INTEGER PRIMARY KEY AUTOINCREMENT,day INTEGER,text TEXT);"
      "CREATE TABLE IF NOT EXISTS offers(club INTEGER PRIMARY KEY,name TEXT,salary INTEGER,"
      "years INTEGER,expires INTEGER);"
      "CREATE TABLE IF NOT EXISTS condition(player INTEGER PRIMARY KEY,energy INTEGER NOT NULL);");
}
Profile Store::Read() {
  Profile p;
  if (!db)
    return p;
  std::map<std::string, std::string> kv;
  sqlite3_stmt* s = nullptr;
  if (sqlite3_prepare_v2(db, "SELECT key,value FROM profile", -1, &s, nullptr) == SQLITE_OK)
    while (sqlite3_step(s) == SQLITE_ROW)
      kv[Text(s, 0)] = Text(s, 1);
  sqlite3_finalize(s);
  if (kv.empty())
    return p;
  Fields(p, [&](const char* key, int& value) {
    auto it = kv.find(key);
    if (it != kv.end())
      value = std::atoi(it->second.c_str());
  });
  p.name = kv["name"];
  p.eleven = kv["eleven"];
  p.report = kv["report"];
  if (!kv.count("known0"))  // a save from before 2027.61
    SeedFormations(p);
  p.role = kv["role"].empty() ? "CF" : kv["role"];
  p.seed = std::uint32_t(std::strtoul(kv["seed"].c_str(), nullptr, 10));
  p.salary = std::atoll(kv["salary"].c_str());
  p.value = std::atoll(kv["value"].c_str());
  return p;
}
bool Store::Save(const Profile& profile) {
  if (!db)
    return false;
  Profile p = profile;
  if (!Exec("BEGIN IMMEDIATE;"))
    return false;
  bool ok = Exec("DELETE FROM profile;");
  Statement insert(db, "INSERT INTO profile VALUES(?,?)");
  auto put = [&](const std::string& key, const std::string& value) {
    if (ok && !insert.Bind(1, key).Bind(2, value).Run())
      ok = Fail();
  };
  Fields(p, [&](const char* key, int& value) { put(key, std::to_string(value)); });
  put("name", p.name);
  put("role", p.role);
  put("eleven", p.eleven);
  put("report", p.report);
  put("seed", std::to_string(p.seed));
  put("salary", std::to_string(p.salary));
  put("value", std::to_string(p.value));
  if (ok && Exec("COMMIT;"))
    return true;
  const std::string reason = error;
  Exec("ROLLBACK;");
  error = reason;
  return false;
}
bool Store::Reset() {
  return db && Exec("DELETE FROM profile;DELETE FROM news;DELETE FROM offers;DELETE FROM condition;");
}
std::vector<News> Store::ReadNews(int limit) {
  std::vector<News> out;
  sqlite3_stmt* s = nullptr;
  if (db && sqlite3_prepare_v2(db, "SELECT day,text FROM news ORDER BY id DESC LIMIT ?", -1, &s,
                               nullptr) == SQLITE_OK) {
    sqlite3_bind_int(s, 1, limit);
    while (sqlite3_step(s) == SQLITE_ROW)
      out.push_back({sqlite3_column_int(s, 0), Text(s, 1)});
  }
  sqlite3_finalize(s);
  return out;
}
bool Store::AddNews(int day, const std::string& text) {
  if (!db || text.empty())
    return false;
  Statement insert(db, "INSERT INTO news(day,text) VALUES(?,?)");
  if (!insert.Bind(1, day).Bind(2, text).Run())
    return Fail();
  return Exec("DELETE FROM news WHERE id NOT IN(SELECT id FROM news ORDER BY id DESC LIMIT 60);");
}
std::vector<Offer> Store::ReadOffers() {
  std::vector<Offer> out;
  sqlite3_stmt* s = nullptr;
  if (db && sqlite3_prepare_v2(db, "SELECT club,name,salary,years,expires FROM offers ORDER BY salary DESC",
                               -1, &s, nullptr) == SQLITE_OK)
    while (sqlite3_step(s) == SQLITE_ROW) {
      Offer o;
      o.club = sqlite3_column_int(s, 0);
      o.clubName = Text(s, 1);
      o.salary = sqlite3_column_int64(s, 2);
      o.years = sqlite3_column_int(s, 3);
      o.expiresDay = sqlite3_column_int(s, 4);
      out.push_back(o);
    }
  sqlite3_finalize(s);
  return out;
}
bool Store::AddOffer(const Offer& o) {
  if (!db)
    return false;
  Statement insert(db, "INSERT OR REPLACE INTO offers VALUES(?,?,?,?,?)");
  return insert.Bind(1, o.club).Bind(2, o.clubName).Bind(3, o.salary).Bind(4, o.years)
             .Bind(5, o.expiresDay).Run() ||
         Fail();
}
bool Store::RemoveOffer(int club) {
  return db && Exec("DELETE FROM offers WHERE club=" + std::to_string(club) + ";");
}
bool Store::ClearOffers() {
  return db && Exec("DELETE FROM offers;");
}
std::map<int, int> Store::ReadCondition() {
  std::map<int, int> out;
  sqlite3_stmt* s = nullptr;
  if (db && sqlite3_prepare_v2(db, "SELECT player,energy FROM condition", -1, &s, nullptr) == SQLITE_OK)
    while (sqlite3_step(s) == SQLITE_ROW)
      out[sqlite3_column_int(s, 0)] = Clamp(sqlite3_column_int(s, 1), 0, 100);
  sqlite3_finalize(s);
  return out;
}
bool Store::SaveCondition(const std::map<int, int>& energy) {
  if (!db || !Exec("BEGIN IMMEDIATE;"))
    return false;
  bool ok = Exec("DELETE FROM condition;");
  {
    Statement insert(db, "INSERT INTO condition VALUES(?,?)");
    for (const auto& e : energy)
      if (ok && !insert.Bind(1, e.first).Bind(2, e.second).Run())
        ok = Fail();
  }
  if (ok && Exec("COMMIT;"))
    return true;
  Exec("ROLLBACK;");
  return false;
}
}  // namespace ufg::career
