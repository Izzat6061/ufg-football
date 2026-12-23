// UFG_MODIFIED_NOTICE: UFG Football 2027 career: squad condition, the match from the touchline (live
// and quick), the footballer's key moments and the analysis; included by mobile_career_bridge.inc,
// 2026-12-23.
career::Touchline touchline;  // the coach's match in progress
career::Moments moments;      // the footballer's quick match in progress
int quickMode = 0;            // 1 the footballer's moments, 2 the coach's quick match
bool liveSent = false, rivalChasing = false, breakSeen = false;
Uint32 liveCaseAt = 0;
constexpr Uint32 kCaseTime_ms = 25000;  // a live case waits this long for the coach

int EnergyOf(const std::map<int, int>& energy, int id) {
  const auto i = energy.find(id);
  return i == energy.end() ? 94 : i->second;
}
// What a player is worth today: a tired one plays below his rating.
int FormRating(int rating, int energy) {
  return rating - std::max(0, 78 - energy) * 3 / 10;
}
std::vector<int> OwnEleven(const career::Profile& p, const std::vector<CareerSquadRow>& squad) {
  std::vector<int> ids;
  std::istringstream in(p.eleven);
  for (int id = 0; in >> id;)
    ids.push_back(id);
  if (ids.size() != 11 || std::set<int>(ids.begin(), ids.end()).size() != 11)
    return {};
  for (size_t i = 0; i < ids.size(); i++) {
    const auto row = std::find_if(squad.begin(), squad.end(), [&](const auto& r) { return r.id == ids[i]; });
    if (row == squad.end() || (row->role == "GK") != (i == 0))
      return {};
  }
  return ids;
}
// The coach's eleven in the order of the formation, then the bench: his own choice, or the best
// one for today (rating and energy).
std::vector<int> CoachOrder(const career::Profile& p, const std::vector<CareerSquadRow>& squad,
                            const std::map<int, int>& energy, bool own) {
  auto today = squad;
  for (auto& r : today)
    r.rating = FormRating(r.rating, EnergyOf(energy, r.id));
  auto order = LineupForFormation(today, p.formation);
  const auto mine = own ? OwnEleven(p, squad) : std::vector<int>();
  if (mine.empty() || order.size() < 11)
    return order;
  auto result = mine;
  for (int id : order)
    if (std::find(mine.begin(), mine.end(), id) == mine.end())
      result.push_back(id);
  return result;
}
const CareerSquadRow* SquadRow(const std::vector<CareerSquadRow>& squad, int id) {
  const auto row = std::find_if(squad.begin(), squad.end(), [&](const auto& r) { return r.id == id; });
  return row == squad.end() ? nullptr : &*row;
}
bool Misplaced(const career::Profile& p, const CareerSquadRow& row, int slot) {
  const auto& slots = CareerFormations()[std::clamp(p.formation, 0, career::kFormations - 1)];
  return slot < 11 && CareerRoleGroup(row.role) != CareerRoleGroup(slots[slot].role);
}
career::Eleven ElevenOf(const career::Profile& p, const std::vector<CareerSquadRow>& squad,
                        const std::map<int, int>& energy) {
  career::Eleven e;
  const auto order = CoachOrder(p, squad, energy, true), best = CoachOrder(p, squad, energy, false);
  if (order.size() < 11 || best.size() < 11)
    return e;
  int mine = 0, top = 0, fresh = 0;
  for (int i = 0; i < 11; i++) {
    const auto *a = SquadRow(squad, order[i]), *b = SquadRow(squad, best[i]);
    if (!a || !b)
      return e;
    const int left = EnergyOf(energy, a->id);
    mine += FormRating(a->rating, left);
    top += FormRating(b->rating, EnergyOf(energy, b->id));
    fresh += left;
    e.tired += left < 60;
    e.misplaced += Misplaced(p, *a, i) && !Misplaced(p, *b, i);
  }
  e.rating = mine / 11;
  e.best = top / 11;
  e.freshness = fresh / 11;
  return e;
}
career::Rival RivalOf(int club, float own) {
  career::Rival r;
  auto* team = FindTeam(club);
  if (!team)
    return r;
  r.club = club;
  r.name = team->name;
  r.strength = team->strength;
  r.style = career::StyleFor(club, r.strength, own);
  std::vector<int> ids;
  auto q = GetDB()->Query("select id from players where team_id=" + std::to_string(club) +
                          " order by base_stat desc limit 14");
  for (const auto& row : q->data)
    if (!row.empty())
      ids.push_back(std::atoi(row[0].c_str()));
  const auto squad = DatabaseSquad(ids);
  int sum = 0, count = 0;
  for (const auto& s : squad) {
    if (count < 11) {
      sum += s.rating;
      ++count;
    }
    if (s.role != "GK" && s.rating > r.star) {
      r.star = s.rating;
      r.starName = s.name;
    }
  }
  r.average = count ? sum / count : 0;
  return r;
}
// Days, rests and matches move the energy of every player of the club.
void ShiftSquadEnergy(career::Profile& p, const std::function<int(int, int)>& change) {
  const auto squad = CareerSquad(p.club);
  const auto before = careerStore.ReadCondition();
  std::map<int, int> after;
  for (const auto& r : squad)
    after[r.id] = std::clamp(change(r.id, EnergyOf(before, r.id)), 5, 100);
  careerStore.SaveCondition(after);
  p.fitness = ElevenOf(p, squad, after).freshness;
}
void ApplySquadBoost(career::Profile& p) {
  if (p.mode != career::kCoach || !p.squadBoost)
    return;
  const int boost = p.squadBoost;
  p.squadBoost = 0;
  ShiftSquadEnergy(p, [&](int, int energy) { return energy + boost; });
}
// The touchline of the next match: who plays, against whom, and the words before it.
void PrepareTouchline(const career::Profile& p, int opponent, bool homeUser, bool live) {
  const auto squad = CareerSquad(p.club);
  const auto energy = careerStore.ReadCondition();
  const auto order = CoachOrder(p, squad, energy, true);
  auto* club = FindTeam(p.club);
  const float own = club ? club->strength : .65f;
  const auto rival = RivalOf(opponent, own);
  touchline.names.clear();
  touchline.bench.clear();
  touchline.ratings.clear();
  touchline.energy.clear();
  std::vector<std::string> defenders, others;
  std::string midfielder;
  for (size_t i = 0; i < order.size(); i++) {
    const auto* row = SquadRow(squad, order[i]);
    if (!row)
      continue;
    if (i < 11) {
      touchline.names.push_back(row->name);
      touchline.ratings.push_back(row->rating);
      touchline.energy.push_back(EnergyOf(energy, row->id));
    } else if (row->role != "GK") {
      const auto group = CareerRoleGroup(row->role);
      if (group == "DEF" && defenders.empty())
        defenders.push_back(row->name);
      else if (group == "MID" && midfielder.empty())
        midfielder = row->name;
      else
        others.push_back(row->name);
    }
  }
  // Bench order the cases expect: a defender, a midfielder, then the rest.
  if (!defenders.empty() && !midfielder.empty()) {
    touchline.bench = {defenders[0], midfielder};
    touchline.bench.insert(touchline.bench.end(), others.begin(), others.end());
  }
  const auto mood = career::MoodBefore(p, own, rival.strength);
  career::Kickoff(touchline, p, rival, ElevenOf(p, squad, energy), own, homeUser,
                  career::TalkValue(mood, p.talk), live);
  if (p.talk >= 0)
    CareerNews(p, std::string("Установка «") + career::TalkName(p.talk) + "». " + career::TalkWhy(mood, p.talk));
}
std::string FactorsJson(const std::vector<std::array<std::string, 3>>& rows) {
  std::string out = "[";
  for (size_t i = 0; i < rows.size(); i++)
    out += (i ? "," : "") + std::string("{\"v\":") + rows[i][0] + ",\"n\":" + Q(rows[i][1]) +
           ",\"w\":" + Q(rows[i][2]) + "}";
  return out + "]";
}
// The analysis after a match, kept in the save until the next one.
std::string ReportJson(const career::Profile& was, const career::Profile& now, int home, int away,
                       int homeGoals, int awayGoals, int rating, const std::string& note,
                       const std::vector<std::array<std::string, 3>>& rows) {
  std::ostringstream out;
  char mark[16];
  std::snprintf(mark, sizeof mark, "%d.%d", rating / 10, rating % 10);
  out << "{\"home\":" << home << ",\"away\":" << away << ",\"hg\":" << homeGoals << ",\"ag\":" << awayGoals
      << ",\"mark\":" << Q(rating > 0 ? mark : "—") << ",\"rating\":" << rating << ",\"note\":" << Q(note)
      << ",\"factors\":" << FactorsJson(rows) << ",\"changes\":[";
  bool first = true;
  auto change = [&](const char* name, int before, int after) {
    if (before == after)
      return;
    out << (first ? "" : ",") << "{\"n\":" << Q(name) << ",\"a\":" << before << ",\"b\":" << after << '}';
    first = false;
  };
  const bool coach = now.mode == career::kCoach;
  change(coach ? "Доверие президента" : "Доверие тренера", was.trust, now.trust);
  change("Настроение", was.morale, now.morale);
  if (coach)
    change("Свежесть состава", was.fitness, now.fitness);
  else {
    change("Энергия", was.energy, now.energy);
    change("Партнёры", was.team, now.team);
    change("Болельщики", was.fans, now.fans);
    change("Рейтинг", career::Overall(was), career::Overall(now));
    change("Счёт, €", was.money, now.money);
  }
  out << "]}";
  return out.str();
}
void CoachMatchEnd(career::Profile& p, int gf, int ga, const std::map<int, int>& minutes) {
  const auto was = p;
  const bool home = touchline.home;
  const auto report = career::FinishCoachMatch(p, touchline, gf, ga);
  const auto plan = touchline.plan;
  const auto order = CoachOrder(p, CareerSquad(p.club), careerStore.ReadCondition(), true);
  ShiftSquadEnergy(p, [&](int id, int energy) {
    int played = 0;
    if (!minutes.empty()) {
      const auto i = minutes.find(id);
      played = i == minutes.end() ? 0 : i->second;
    } else {
      const auto at = std::find(order.begin(), order.end(), id) - order.begin();
      played = at < 11 ? 90 : at < 11 + touchline.subs ? 25 : 0;
    }
    return played ? career::EnergyAfterMatch(p, energy, plan, played) : energy;
  });
  std::vector<std::array<std::string, 3>> rows;
  for (const auto& f : report.factors)
    rows.push_back({std::to_string(f.value), f.name, f.why});
  if (!report.lesson.empty())
    rows.push_back({"0", report.lesson, report.lessonWhy});
  std::string note = report.expected == 2 ? "От вас ждали победы: состав сильнее"
                     : report.expected == 0 ? "Соперник был сильнее по составу"
                                            : "Команды равны по составу";
  p.report = ReportJson(was, p, home ? p.club : touchline.rival.club, home ? touchline.rival.club : p.club,
                        home ? gf : ga, home ? ga : gf, report.rating, note, rows);
  p.reportOpen = 1;
  CareerNews(p, report.line);
  notice = report.line;
  touchline = career::Touchline{};
}
void PlayerMatchEnd(career::Profile& p, const career::PlayerMatch& m, int opponent, bool home) {
  const auto was = p;
  const std::string text = career::ApplyPlayerMatch(p, m);
  std::vector<std::array<std::string, 3>> rows;
  for (const auto& part : career::MarkParts(m)) {
    char value[16];
    std::snprintf(value, sizeof value, "%d", part.value);
    rows.push_back({value, part.why, ""});
  }
  const std::string task = was.objective > 0 && m.played
                               ? "Задача тренера: " + career::ObjectiveText(was.objective) +
                                     (career::ObjectiveMet(was.objective, m, p.lastRating) ? " — выполнена"
                                                                                          : " — не выполнена")
                               : std::string(m.played ? "" : "Вы не выходили на поле");
  p.report = ReportJson(was, p, home ? p.club : opponent, home ? opponent : p.club,
                        home ? m.teamGoals : m.opponentGoals, home ? m.opponentGoals : m.teamGoals,
                        p.lastRating, task, rows);
  p.reportOpen = 1;
  CareerNews(p, text);
  notice = text;
}
// ---- the live match of a coach ------------------------------------------------------------------
void SendCoachOrders(const career::Profile& p) {
  const int side = touchline.home ? 0 : 1;
  float edge = career::TouchlineEdge(touchline, p) * .0125f;
#if defined(__ANDROID__) && !defined(__aarch64__)
  // PC preview only: UFG_COACH_EDGE=.1 fixes the edge of the bench (balance runs).
  if (const char* fixed = std::getenv("UFG_COACH_EDGE"))
    edge = float(std::atof(fixed));
#endif
  TeamEdge(side) = edge;
  TeamEdge(1 - side) = -edge;
  auto plan = p;
  plan.mentality = touchline.plan.mentality;
  plan.pressing = touchline.plan.pressing;
  plan.tempo = touchline.plan.tempo;
  plan.width = touchline.plan.width;
  auto& orders = Orders();
  std::lock_guard<std::mutex> lock(orders.mutex);
  orders.tactics[side] = career::TacticValues(plan);
  orders.tactics[1 - side] = career::StyleTactics(touchline.rival.style, rivalChasing);
  orders.pending = true;
}
void ApplyCareerRival(TeamData* team) {
  auto& tactics = team->GetTacticsWritable().userProperties;
  for (const auto& kv : career::StyleTactics(touchline.rival.style, false))
    tactics.Set(kv.first.c_str(), kv.second);
}
// Every frame of a live career match.
void CareerLive(Match* match, int pageID) {
  if (!match || !careerMatch || !careerLiveMode)
    return;
  if (careerLiveMode == career::kPlayer) {
    if (!liveSent) {  // team mates look for a man they like
      const auto p = careerStore.Read();
      CareerPassTrust() = (p.team - 50) / 50.f;
      liveSent = true;
    }
    return;
  }
  if (!touchline.active || !touchline.live)
    return;
  if (!liveSent) {
    SendCoachOrders(careerStore.Read());
    liveSent = true;
  }
  static const int stops[4] = {30, 45, 60, 75};
  const int minute = int(match->GetMatchTime_ms() / 60000);
  const bool pause = pageID == e_PageID_MatchPhase;
  const bool secondHalf = match->GetMatchPhase() >= e_MatchPhase_2ndHalf;
  const bool talk = touchline.stage == 2;  // the talk belongs to the break
  breakSeen |= pause && talk;  // the second half counts from the whistle, before the break is shown
  if (touchline.now.id && !pause &&
      ((talk && breakSeen) || SDL_GetTicks() - liveCaseAt > kCaseTime_ms)) {
    touchline.now = career::Case{};  // nobody answered: the match goes on
    notice = talk ? "В перерыве вы промолчали" : "";
    ++epoch;
  }
  if (touchline.stage >= 4 || (pageID != e_PageID_Game && !pause))
    return;
  const int stop = stops[touchline.stage];
  const bool due = stop == 45 ? pause || secondHalf : !pause && minute >= stop;
  if (!due)
    return;
  const int side = touchline.home ? 0 : 1;
  const auto p = careerStore.Read();
  career::LiveStop(touchline, p, stop == 45 ? 45 : std::max(minute, stop), match->GetScore(side), match->GetScore(1 - side), 0);
  liveCaseAt = SDL_GetTicks();
  notice.clear();
  if (minute >= 70)
    rivalChasing = touchline.goals > touchline.conceded;
  SendCoachOrders(p);
  ++epoch;
}
bool CareerLiveCommand(const Action& command) {
  if (careerLiveMode != career::kCoach || !touchline.active)
    return false;
  if (command.id == "career_case") {
    auto p = careerStore.Read();
    const std::string line = career::Answer(touchline, p, std::atoi(command.value.c_str()));
    if (!line.empty()) {
      careerStore.Save(p);
      SendCoachOrders(p);
      notice = line;
    }
  } else if (command.id == "career_order") {
    std::istringstream in(command.value);
    int control = 0, value = 0;
    in >> control >> value;
    if (control <= career::kFormation || control >= career::kControls)
      return true;  // the formation is chosen before the match
    touchline.plan.Set(control, value);
    SendCoachOrders(careerStore.Read());
    notice = std::string(career::ControlName(control)) + ": " +
             career::ControlValue(control, touchline.plan.Get(control));
  } else
    return false;
  ++epoch;
  return true;
}
void CareerLiveJson(std::ostringstream& out) {
  out << ",\"careerLive\":" << careerLiveMode;
  if (careerLiveMode != career::kCoach || !touchline.active)
    return;
  out << ",\"coachPlan\":[";
  for (int c = 0; c < career::kControls; c++)
    out << (c ? "," : "") << touchline.plan.Get(c);
  out << ']';
  if (!touchline.now.id)
    return;
  out << ",\"coachCase\":{\"minute\":" << touchline.now.minute << ",\"title\":" << Q(touchline.now.title)
      << ",\"text\":" << Q(touchline.now.text) << ",\"choices\":[";
  for (size_t i = 0; i < touchline.now.choices.size(); i++)
    out << (i ? "," : "") << Q(touchline.now.choices[i]);
  out << "]}";
}
// ---- quick matches ------------------------------------------------------------------------------
const char* ChanceWord(int chance) {
  return chance >= 62 ? "легко" : chance >= 44 ? "50 на 50" : chance >= 27 ? "трудно" : "очень трудно";
}
void QuickJson(std::ostringstream& out, const career::Profile& p, int home, int away) {
  if (!quickMode)
    return;
  const bool coach = quickMode == 2, finished = coach ? touchline.finished : moments.finished;
  const bool atHome = coach ? touchline.home : moments.home;
  const int gf = coach ? touchline.goals : moments.line.teamGoals,
            ga = coach ? touchline.conceded : moments.line.opponentGoals;
  out << ",\"quick\":{\"mode\":" << quickMode << ",\"minute\":" << (coach ? touchline.minute : moments.minute)
      << ",\"home\":" << home << ",\"away\":" << away << ",\"hg\":" << (atHome ? gf : ga)
      << ",\"ag\":" << (atHome ? ga : gf) << ",\"finished\":" << (finished ? "true" : "false") << ",\"feed\":[";
  bool first = true;
  auto line = [&](int minute, int kind, const std::string& text) {
    out << (first ? "" : ",") << "{\"m\":" << minute << ",\"k\":" << kind << ",\"t\":" << Q(text) << '}';
    first = false;
  };
  if (coach)
    for (const auto& f : touchline.feed)
      line(f.minute, f.kind, f.text);
  else
    for (const auto& f : moments.feed)
      line(f.minute, f.kind, f.text);
  out << "],\"title\":" << Q(coach ? touchline.now.title : moments.now.id >= 0 ? "Мяч у вас" : "")
      << ",\"text\":" << Q(coach ? touchline.now.text : moments.now.title) << ",\"choices\":[";
  const auto& choices = coach ? touchline.now.choices : moments.now.choices;
  for (size_t i = 0; i < choices.size(); i++)
    out << (i ? "," : "") << Q(choices[i]);
  out << "],\"hints\":[";
  if (!coach)
    for (size_t i = 0; i < moments.now.attribute.size(); i++)
      out << (i ? "," : "")
          << Q(std::string(career::AttributeName(moments.now.attribute[i])) + " " +
               std::to_string(p.attr[moments.now.attribute[i]]) + " · " + ChanceWord(moments.now.chance[i]));
  out << "]}";
}
// ---- the rest of the career screen (2027.61) -------------------------------------------------------
void CareerDeepJson(std::ostringstream& out, const career::Profile& p, int opponent, bool atHome) {
  auto* club = FindTeam(p.club);
  const float own = club ? club->strength : .65f;
  if (!p.report.empty())
    out << ",\"report\":" << p.report;
  out << ",\"reportOpen\":" << p.reportOpen;
  QuickJson(out, p, atHome ? p.club : opponent, atHome ? opponent : p.club);
  if (p.mode == career::kPlayer) {
    std::string name;
    int rating = 0;
    for (const auto& r : CareerSquad(p.club))
      if (r.id != p.player && r.role == p.role && r.rating > rating) {
        rating = r.rating;
        name = career::detail::Surname(r.name);
      }
    const auto status = career::SquadStatus(p);
    out << ",\"status\":" << int(status) << ",\"statusName\":" << Q(career::StatusName(status))
        << ",\"statusHint\":" << Q(career::StatusHint(p, name, rating)) << ",\"team\":" << p.team
        << ",\"fans\":" << p.fans << ",\"money\":" << p.money << ",\"caps\":" << p.caps
        << ",\"captain\":" << (p.captain == 1 ? 1 : 0) << ",\"number\":" << p.number
        << ",\"task\":" << Q(career::ObjectiveText(p.objective)) << ",\"risk\":[" << career::InjuryRisk(p, 0)
        << ',' << career::InjuryRisk(p, 1) << ',' << career::InjuryRisk(p, 2)
        << "],\"perkPoints\":" << career::PerkPoints(p) << ",\"perks\":[";
    for (int i = 0; i < career::kPerks; i++)
      out << (i ? "," : "") << "{\"n\":" << Q(career::PerkName(i)) << ",\"w\":" << Q(career::PerkNote(i))
          << ",\"on\":" << (career::HasPerk(p, i) ? "true" : "false") << '}';
    out << "],\"staff\":[";
    for (int i = 0; i < career::kStaff; i++)
      out << (i ? "," : "") << "{\"n\":" << Q(career::StaffName(i)) << ",\"w\":" << Q(career::StaffNote(i))
          << ",\"level\":" << p.staff[i] << ",\"fee\":" << career::StaffFee(p, i, p.staff[i])
          << ",\"next\":" << (p.staff[i] < 3 ? career::StaffFee(p, i, p.staff[i] + 1) : 0) << '}';
    out << ']';
    return;
  }
  const auto rival = RivalOf(opponent, own);
  const bool studied = opponent > 0 && p.scouted == opponent;
  const int analysis = p.coachSkill[career::kSkillAnalysis];
  out << ",\"mood\":" << Q(career::MoodText(career::MoodBefore(p, own, rival.strength)))
      << ",\"prepAttack\":" << p.prepAttack << ",\"prepDefence\":" << p.prepDefence
      << ",\"setPieces\":" << p.setPieces << ",\"stamina\":" << p.stamina << ",\"mark\":" << p.mark
      << ",\"office\":" << p.officeToday << ",\"samePlan\":" << p.samePlan << ",\"coachAvg\":"
      << (p.coachGames ? p.coachSum / p.coachGames : 0) << ",\"known\":[";
  for (int f = 0; f < career::kFormations; f++)
    out << (f ? "," : "") << p.known[f];
  out << "],\"offices\":[";
  for (int i = 0; i < career::kOffices; i++)
    out << (i ? "," : "") << "[" << Q(career::OfficeName(i)) << ',' << Q(career::OfficeNote(i)) << ']';
  out << "],\"skills\":[";
  for (int i = 0; i < career::kCoachSkills; i++)
    out << (i ? "," : "") << "{\"n\":" << Q(career::CoachSkillName(i)) << ",\"w\":" << Q(career::CoachSkillNote(i))
        << ",\"level\":" << p.coachSkill[i] << ",\"xp\":"
        << (p.coachSkill[i] >= 10 ? 100 : p.coachXp[i] * 100 / (60 + 30 * p.coachSkill[i])) << '}';
  // The opponent: the clue is for everybody, the rest after a study (or with experience).
  out << "],\"rival\":{\"clue\":" << Q(opponent > 0 ? career::StyleClue(rival.style) : "")
      << ",\"studied\":" << (studied ? "true" : "false")
      << ",\"style\":" << Q(studied || analysis >= 7 ? career::StyleName(rival.style) : "")
      << ",\"formation\":"
      << Q(studied || analysis >= 3 ? career::FormationName(career::StyleFormation(rival.style)) : "")
      << ",\"danger\":" << Q(studied ? career::StyleDanger(rival.style) : "")
      << ",\"weak\":" << Q(studied ? career::StyleWeakness(rival.style) : "")
      << ",\"star\":" << Q(rival.starName) << ",\"starRating\":" << rival.star << ",\"average\":" << rival.average
      << "}";
}
void CoachSquadJson(std::ostringstream& out, const career::Profile& p) {
  const auto squad = CareerSquad(p.club);
  const auto energy = careerStore.ReadCondition();
  const auto order = CoachOrder(p, squad, energy, true);
  const auto& slots = CareerFormations()[std::clamp(p.formation, 0, career::kFormations - 1)];
  bool first = true;
  for (size_t i = 0; i < order.size(); i++) {
    const auto* s = SquadRow(squad, order[i]);
    if (!s)
      continue;
    out << (first ? "" : ",") << "{\"id\":" << s->id << ",\"name\":" << Q(s->name) << ",\"role\":" << Q(s->role)
        << ",\"rating\":" << s->rating << ",\"starter\":" << (i < 11 ? "true" : "false")
        << ",\"energy\":" << EnergyOf(energy, s->id) << ",\"slot\":" << Q(i < 11 ? slots[i].role : "")
        << ",\"misplaced\":" << (i < 11 && Misplaced(p, *s, int(i)) ? "true" : "false") << '}';
    first = false;
  }
}
// Swaps two players of the coach's list; the goalkeepers only between themselves.
bool CoachSwap(career::Profile& p, int a, int b) {
  const auto squad = CareerSquad(p.club);
  auto order = CoachOrder(p, squad, careerStore.ReadCondition(), true);
  auto ia = std::find(order.begin(), order.end(), a), ib = std::find(order.begin(), order.end(), b);
  if (order.size() < 11 || a == b || ia == order.end() || ib == order.end())
    return false;
  const auto *ra = SquadRow(squad, a), *rb = SquadRow(squad, b);
  if (!ra || !rb || (ra->role == "GK") != (rb->role == "GK")) {
    notice = "Вратаря меняют только на вратаря";
    return false;
  }
  std::iter_swap(ia, ib);
  p.eleven.clear();
  for (int i = 0; i < 11; i++)
    p.eleven += (i ? " " : "") + std::to_string(order[i]);
  return true;
}
