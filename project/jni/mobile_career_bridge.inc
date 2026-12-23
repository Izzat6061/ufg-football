// UFG_MODIFIED_NOTICE: UFG Football 2027 career bridge (included by mobile_ui.cpp), 2026-12-03.
// Footballer and coach careers: creation, days, training, offers, league calendar and the
// match handoff (locked footballer with chase camera, or a coach's AI-only match).
// State (careerStore, careerLeague, careerOpen, careerMatch...) is declared with the UI globals.

bool CareerReady() {
  return careerStore.Open("user/career2027.sqlite") &&
         careerLeague.Open("user/career2027_league.sqlite");
}
career::Profile CareerProfile() {
  return CareerReady() ? careerStore.Read() : career::Profile{};
}
void CareerNews(const career::Profile& p, const std::string& text) {
  if (!text.empty())
    careerStore.AddNews(p.day, text);
}
std::vector<competition::Club> CareerPool(int league, int user) {
  std::vector<competition::Club> pool;
  auto* chosen = FindTeam(user);
  if (!chosen)
    return pool;
  pool.push_back({chosen->id, chosen->leagueID, chosen->name, chosen->logo, chosen->strength});
  for (const auto& t : teams)
    if (t.id != user && t.leagueID == league && pool.size() < 24)
      pool.push_back({t.id, t.leagueID, t.name, t.logo, t.strength});
  return pool;
}
bool CareerEnterLeague(career::Profile& p) {
  auto* club = FindTeam(p.club);
  if (!club)
    return false;
  p.league = club->leagueID;
  if (!careerLeague.Enter("league", p.league, p.club, CareerPool(p.league, p.club))) {
    notice = careerLeague.Error();
    return false;
  }
  return true;
}
std::string CareerRoleGroup(const std::string& role) {
  return career::RoleGroup(role);
}
// Puts the footballer into his club's saved XI on a slot of his line (keeps him out of goal).
bool CareerPlaceInXI(const career::Profile& p) {
  auto profile = PersonalClub(p.club);
  if (!profile.ready() || !personalStore.Sign(p.club, p.player))
    return false;
  profile = personalStore.Read(p.club);
  auto at = std::find(profile.roster.begin(), profile.roster.end(), p.player);
  if (at != profile.roster.end() && at - profile.roster.begin() < 11)
    return true;
  int best = -1, bestScore = -1;
  for (int slot = 1; slot < 11 && slot < int(profile.roster.size()); slot++) {
    auto q = GetDB()->Query("select role,base_stat from players where id=" +
                            std::to_string(profile.roster[slot]));
    if (q->data.empty())
      continue;
    const std::string role = q->data[0][0];
    const int score = (role == p.role ? 200 : CareerRoleGroup(role) == CareerRoleGroup(p.role) ? 100 : 0) +
                      (100 - int(std::atof(q->data[0][1].c_str()) * 100));  // replace the weakest
    if (score > bestScore) {
      bestScore = score;
      best = slot;
    }
  }
  return best > 0 && personalStore.Starter(p.club, p.player, best);
}
// Formation presets in career::FormationName order; pitch coordinates as the engine expects.
struct CareerSlot {
  const char* role;
  float x, y;
};
const std::array<std::array<CareerSlot, 11>, career::kFormations>& CareerFormations() {
  static const std::array<std::array<CareerSlot, 11>, career::kFormations> f = {{
      {{{"GK", -1, 0}, {"LB", -.7f, .8f}, {"CB", -1, .28f}, {"CB", -1, -.28f}, {"RB", -.7f, -.8f},
        {"CM", -.3f, .45f}, {"DM", -.45f, 0}, {"CM", -.3f, -.45f}, {"LM", .7f, .7f}, {"CF", .95f, 0},
        {"RM", .7f, -.7f}}},
      {{{"GK", -1, 0}, {"LB", -.7f, .75f}, {"CB", -1, .25f}, {"CB", -1, -.25f}, {"RB", -.7f, -.75f},
        {"LM", -.2f, .75f}, {"CM", -.2f, .25f}, {"CM", -.2f, -.25f}, {"RM", -.2f, -.75f},
        {"CF", .8f, .3f}, {"CF", .8f, -.3f}}},
      {{{"GK", -1, 0}, {"LB", -.7f, .8f}, {"CB", -1, .28f}, {"CB", -1, -.28f}, {"RB", -.7f, -.8f},
        {"DM", -.35f, .25f}, {"DM", -.35f, -.25f}, {"LM", .15f, .7f}, {"AM", .25f, 0},
        {"RM", .15f, -.7f}, {"CF", .9f, 0}}},
      {{{"GK", -1, 0}, {"CB", -1, .4f}, {"CB", -1, 0}, {"CB", -1, -.4f}, {"LM", -.4f, .9f},
        {"CM", -.3f, .4f}, {"DM", -.5f, 0}, {"CM", -.3f, -.4f}, {"RM", -.4f, -.9f},
        {"CF", .85f, .25f}, {"CF", .85f, -.25f}}},
      {{{"GK", -1, 0}, {"LB", -.65f, .9f}, {"CB", -1, .45f}, {"CB", -1, 0}, {"CB", -1, -.45f},
        {"RB", -.65f, -.9f}, {"CM", -.25f, .4f}, {"DM", -.4f, 0}, {"CM", -.25f, -.4f},
        {"CF", .85f, .25f}, {"CF", .85f, -.25f}}},
  }};
  return f;
}
struct CareerSquadRow {
  int id = 0, rating = 0;
  std::string role, name;
};
std::vector<CareerSquadRow> CareerSquad(int club) {
  std::vector<CareerSquadRow> rows;
  auto profile = PersonalClub(club);
  for (int id : profile.roster) {
    auto q = GetDB()->Query("select id,firstname,lastname,role,base_stat,profile_xml,age from players where id=" +
                            std::to_string(id));
    if (q->data.empty())
      continue;
    const auto& r = q->data[0];
    rows.push_back({id, PreviewRating(r), r[3], (r[1].empty() ? "" : r[1] + " ") + r[2]});
  }
  return rows;
}
// The club's squad straight from the database (no personal-club profile is created), for the
// formation of clubs the user does not manage (2027.19).
std::vector<CareerSquadRow> DatabaseSquad(const std::vector<int>& ids) {
  // By player id (not team_id): personal-club signings and free agents keep their place.
  std::vector<CareerSquadRow> rows;
  for (int id : ids) {
    auto q = GetDB()->Query("select id,firstname,lastname,role,base_stat,profile_xml,age from "
                            "players where id=" + std::to_string(id));
    if (!q->data.empty() && q->data[0].size() >= 7 && rows.size() < 40) {
      const auto& r = q->data[0];
      rows.push_back({id, PreviewRating(r), r[3], (r[1].empty() ? "" : r[1] + " ") + r[2]});
    }
  }
  return rows;
}
std::vector<int> LineupForFormation(const std::vector<CareerSquadRow>& squad, int formation);
std::vector<int> LineupForFormation(const std::vector<CareerSquadRow>& squad, int formation) {
  std::vector<int> order;
  std::set<int> used;
  const auto& slots = CareerFormations()[std::clamp(formation, 0, career::kFormations - 1)];
  // Fill the scarce roles first (keeper, forwards), then the rest.
  std::array<int, 11> chosen{};
  for (int pass = 0; pass < 3; pass++)
    for (int s = 0; s < 11; s++) {
      if (chosen[s])
        continue;
      const std::string want = slots[s].role;
      const CareerSquadRow* best = nullptr;
      for (const auto& p : squad) {
        if (used.count(p.id))
          continue;
        const bool keeper = p.role == "GK";
        if ((want == "GK") != keeper)
          continue;
        const bool fit = pass == 0 ? p.role == want
                         : pass == 1 ? CareerRoleGroup(p.role) == CareerRoleGroup(want)
                                     : true;
        if (fit && (!best || p.rating > best->rating))
          best = &p;
      }
      if (best) {
        chosen[s] = best->id;
        used.insert(best->id);
      }
    }
  for (int s = 0; s < 11; s++)
    if (chosen[s])
      order.push_back(chosen[s]);
  if (order.size() < 11)
    return {};
  std::vector<const CareerSquadRow*> bench;
  for (const auto& p : squad)
    if (!used.count(p.id))
      bench.push_back(&p);
  std::stable_sort(bench.begin(), bench.end(),
                   [](auto* a, auto* b) { return a->rating > b->rating; });
  for (auto* p : bench)
    order.push_back(p->id);
  return order;
}
#include "career_match_bridge.inc"
// Applies the coach's lineup, formation and tactics to the club before the match is built.
void ApplyCareerCoach(TeamData* team, const career::Profile& p) {
  const auto order = CoachOrder(p, CareerSquad(p.club), careerStore.ReadCondition(), true);
  if (order.size() >= 11)
    team->ReplaceCareerRoster(order);
  const auto& slots = CareerFormations()[std::clamp(p.formation, 0, career::kFormations - 1)];
  for (int i = 0; i < 11; i++) {
    FormationEntry e;
    e.role = GetRoleFromString(slots[i].role);
    e.databasePosition = Vector3(slots[i].x, slots[i].y, 0);
    e.position = e.databasePosition * .6f + GetDefaultRolePosition(e.role) * .4f;
    team->SetFormationEntry(i, e);
  }
  auto& tactics = team->GetTacticsWritable().userProperties;
  for (const auto& kv : career::TacticValues(p))
    tactics.Set(kv.first.c_str(), kv.second);
}
void CareerSyncPlayer(const career::Profile& p) {
  if (p.mode == career::kPlayer && p.player > 0)
    UpdateCareerPlayer(p.player, p.club, p.attr.data(), career::Overall(p), p.age,
                       [perks = p.perks](const std::string& stat) { return career::PerkBonus(perks, stat); });
}
std::vector<career::ClubInfo> CareerClubs() {
  std::vector<career::ClubInfo> all;
  for (const auto& t : teams)
    if (!IsNationalTeam(t))
      all.push_back({t.id, t.leagueID, t.name, t.strength});
  return all;
}
// Offers expire; a new one may arrive after good form.
void CareerOffers(career::Profile& p) {
  for (const auto& o : careerStore.ReadOffers())
    if (o.expiresDay < p.day)
      careerStore.RemoveOffer(o.club);
  auto* club = FindTeam(p.club);
  career::Offer offer;
  if (club && careerStore.ReadOffers().size() < 3 &&
      career::MaybeOffer(p, CareerClubs(), club->strength, offer)) {
    careerStore.AddOffer(offer);
    CareerNews(p, "Предложение от клуба " + offer.clubName + ": " + MoneyText(offer.salary) +
                      " в неделю");
  }
}
// Records a career match (played or simulated) in the calendar and the career.
bool CareerFinishMatch(int gf, int ga, bool homeUser, const std::string& stats,
                       const Match::CareerLine* line, const career::PlayerMatch* quick = nullptr,
                       const std::map<int, int>& minutes = {}) {
  auto p = careerStore.Read();
  const auto fixture = careerLeague.Read().next;
  const int opponent = fixture.home == p.club ? fixture.away : fixture.home;
  if (!careerLeague.Finish(homeUser ? gf : ga, homeUser ? ga : gf, stats)) {
    notice = careerLeague.Error();
    return false;
  }
  if (p.mode == career::kPlayer) {
    career::PlayerMatch m;
    if (quick)
      m = *quick;
    m.teamGoals = gf;
    m.opponentGoals = ga;
    m.played = quick || (line && line->present);
    if (line) {
      m.goals = line->goals;
      m.assists = line->assists;
      m.shots = line->shots;
      m.passes = line->passes;
      m.completed = line->completed;
      m.touches = line->touches;
    }
    PlayerMatchEnd(p, m, opponent, homeUser);
    CareerSyncPlayer(p);
    CareerOffers(p);
  } else {
    CoachMatchEnd(p, gf, ga, minutes);
    if (p.sacked) {
      auto* club = FindTeam(p.club);
      careerStore.ClearOffers();
      for (const auto& o : career::CoachJobs(p, CareerClubs(), (club ? club->strength : .65f) - .04f, 3))
        careerStore.AddOffer(o);
    }
  }
  careerStore.Save(p);
  return true;
}
// Starts the next calendar match. Footballer: touch controls his player only, chase camera.
// Coach: nobody holds the touch controls, both clubs are AI and his club uses his tactics.
// quick: the footballer's key moments, or the coach's match from the touchline without the 3D game.
bool CareerStartMatch(Gui2Page* page, bool quick) {
  auto p = careerStore.Read();
  auto view = careerLeague.Read();
  if (!p.active() || !career::MatchDay(p)) {
    notice = "Матч ещё не сегодня";
    return false;
  }
  if (!view.next.id || !careerLeague.Arm(view.next.id)) {
    notice = careerLeague.Error().empty() ? "В календаре нет матча" : careerLeague.Error();
    return false;
  }
  const int homeID = view.next.home, awayID = view.next.away;
  const bool homeUser = homeID == p.club;
  auto* home = FindTeam(homeID);
  auto* away = FindTeam(awayID);
  if (!home || !away)
    return false;
  if (p.sacked) {
    notice = "Вы без клуба: выберите новую команду";
    return false;
  }
  auto* club = homeUser ? home : away;
  auto* other = homeUser ? away : home;
  if (p.mode == career::kPlayer) {
    const auto status = career::SquadStatus(p);
    if (p.injury > 0 || status == career::kOutside) {  // the team plays without him
      const auto score = career::SimulateScore(home->strength, away->strength,
                                               p.seed ^ std::uint32_t(view.next.id * 2654435761u));
      CareerFinishMatch(homeUser ? score.first : score.second, homeUser ? score.second : score.first,
                        homeUser, "[]", nullptr);
      ++epoch;
      return true;
    }
    if (quick || status == career::kBench) {  // from the bench he comes on for the key moments
      career::StartMoments(moments, p, club->strength, other->strength, homeUser);
      career::PlayMoments(moments, p);
      quickMode = 1;
      ++epoch;
      return true;
    }
  } else {
    PrepareTouchline(p, other->id, homeUser, !quick);
    if (quick) {
      career::PlayOn(touchline, p);
      quickMode = 2;
      ++epoch;
      return true;
    }
  }
  if (p.mode == career::kPlayer && !CareerPlaceInXI(p)) {
    notice = "Не удалось поставить вас в состав";
    return false;
  }
  CareerDatabase::GetInstance().ClearPendingFixture();
  LeagueClearPendingFixture();
  competitionMatch = 0;
  competitionScreen = 0;
  careerMatch = view.next.id;
  if (p.mode == career::kPlayer)  // 2027.19: the career player wears his own number
    ShirtNumberOverride(p.player, p.number);
  careerResultSaved = false;
  careerLiveMode = p.mode;
  liveSent = rivalChasing = breakSeen = false;
  forfeitResult = false;
  careerLastAttempt = 0;
  mobileTeamSide = homeUser ? 0 : 1;
  std::vector<SideSelection> setup;
  for (size_t i = 0; i < GetControllers().size(); ++i) {
    SideSelection side;
    side.controllerID = static_cast<int>(i);
    const bool touch = GetControllers()[i] == TouchGamepad::GetInstance();
    side.side = touch && p.mode == career::kPlayer ? (homeUser ? -1 : 1) : 0;
    setup.push_back(side);
  }
  GetMenuTask()->SetControllerSetup(setup);
  GetMenuTask()->SetTeamIDs(std::to_string(homeID), std::to_string(awayID));
  AssignMatchKits(homeID, awayID);
  GetConfiguration()->Set("match_weather", std::string("auto"));
  GetConfiguration()->Set("match_lighting", std::string("auto"));
  GetConfiguration()->Set("match_duration_minutes", 10.f);
  GetConfiguration()->SetBool("mobile_knockout_match", false);
  GetConfiguration()->Set("mobile_match_importance", NextSeriesImportance());
  GetConfiguration()->SetBool("mobile_custom_lineup_match", true);
  GetConfiguration()->Set("mobile_custom_lineup_team", p.club);
  GetConfiguration()->Set("mobile_career_focus", p.mode == career::kPlayer ? p.player : 0);
  GetConfiguration()->Set("mobile_career_coach", p.mode == career::kCoach ? p.club : 0);
  GetConfiguration()->SetBool("mobile_career_coach_lineup", p.mode == career::kCoach);
  GetConfiguration()->SaveFile(GetConfigFilename());
  worldFrames = 0;
  renderError = 0;
  page->CreatePage(e_PageID_LoadingMatch);
  return true;
}
bool CareerCreate(const std::string& value) {
  // "mode role club name"
  std::istringstream in(value);
  int mode = 0, club = 0;
  std::string role, name;
  in >> mode >> role >> club;
  std::getline(in, name);
  name.erase(0, name.find_first_not_of(' '));
  if ((mode != career::kPlayer && mode != career::kCoach) || !HasTeam(club) || !CareerReady()) {
    notice = "Выберите режим и клуб";
    return false;
  }
  careerStore.Reset();
  career::Profile p;
  p.mode = mode;
  p.club = club;
  p.seed = std::uint32_t(SDL_GetTicks() * 2654435761u + club);
  if (mode == career::kPlayer) {
    static const std::set<std::string> roles = {"CF", "RW", "LW", "AM", "CM", "DM", "CB", "RB", "LB"};
    p.role = roles.count(role) ? role : "CF";
    p.name = name.empty() ? "Новый игрок" : name.substr(0, 40);
    p.attr = career::StartingAttributes(p.role);
    p.number = p.role == "CF" ? 9 : p.role == "CB" ? 4 : p.role == "CM" ? 8 : 7;
    p.player = CreateCareerPlayer(club, p.name, p.role, p.attr.data(), career::Overall(p), p.age);
    if (!p.player) {
      notice = "Не удалось создать игрока";
      return false;
    }
    p.value = career::MarketValue(p);
    p.goalTarget = CareerRoleGroup(p.role) == "ATT" ? 5 : CareerRoleGroup(p.role) == "MID" ? 3 : 1;
  } else {
    auto* t = FindTeam(club);
    const int clubs = int(CareerPool(t->leagueID, club).size());
    int rank = 1;  // board target from the squad's strength rank in its league
    for (const auto& o : teams)
      if (o.leagueID == t->leagueID && o.strength > t->strength)
        ++rank;
    p.placeTarget = std::clamp(rank + 1, 1, clubs);
    career::SeedFormations(p);
  }
  if (!CareerEnterLeague(p))
    return false;
  if (mode == career::kPlayer) {
    CareerPlaceInXI(p);
    p.objective = career::PickObjective(p);  // 2027.19: the coach's task for the first match
  }
  careerStore.Save(p);
  CareerNews(p, mode == career::kPlayer
                    ? "Контракт подписан: " + FindTeam(club)->name +
                          ". Задача тренера на первый матч: " +
                          career::ObjectiveText(p.objective)
                    : "Вы приняли " + FindTeam(club)->name + ". Задача на сезон: " +
                          std::to_string(p.placeTarget) + "-е место");
  return true;
}
bool CareerAcceptOffer(int club) {
  auto p = careerStore.Read();
  auto offers = careerStore.ReadOffers();
  auto o = std::find_if(offers.begin(), offers.end(), [&](const auto& x) { return x.club == club; });
  if (o == offers.end() || !HasTeam(club))
    return false;
  if (p.mode == career::kCoach) {  // a new job
    auto* t = FindTeam(club);
    p.club = club;
    p.sacked = 0;
    p.trust = 55;
    p.morale = 65;
    p.wins = p.draws = p.losses = 0;
    p.daysToMatch = career::kDaysBetweenMatches;
    int rank = 1;
    for (const auto& x : teams)
      if (x.leagueID == t->leagueID && x.strength > t->strength)
        ++rank;
    p.placeTarget = std::max(1, rank);
    p.streak = p.samePlan = p.scouted = p.setPieces = 0;
    p.prepAttack = p.prepDefence = p.stamina = 40;
    p.eleven.clear();
    p.report.clear();
    p.reportOpen = 0;
    career::SeedFormations(p);
    careerStore.ClearOffers();
    if (!CareerEnterLeague(p))
      return false;
    careerStore.Save(p);
    CareerNews(p, "Новая работа: вы возглавили " + o->clubName + ". Цель — " +
                      std::to_string(p.placeTarget) + "-е место");
    return true;
  }
  const int old = p.club;
  PersonalClub(old);
  personalStore.Release(old, p.player);
  p.club = club;
  p.salary = o->salary;
  p.contractYears = o->years;
  p.trust = 45;
  p.team = 45;
  p.wantsOut = 0;
  p.captain = std::min(0, p.captain);
  p.penalties = 0;
  p.daysToMatch = career::kDaysBetweenMatches;
  CareerSyncPlayer(p);
  careerStore.ClearOffers();
  if (!CareerEnterLeague(p))
    return false;
  CareerPlaceInXI(p);
  careerStore.Save(p);
  CareerNews(p, "Трансфер! Вы подписали контракт с " + o->clubName + " на " +
                    std::to_string(o->years) + " г.");
  return true;
}
void CareerJson(std::ostringstream& out) {
  auto p = CareerProfile();
  auto view = p.active() ? careerLeague.Read() : competition::View{};
  auto* club = FindTeam(p.club);
  out << ",\"career\":{\"mode\":" << p.mode << ",\"club\":" << p.club
      << ",\"clubName\":" << Q(club ? club->name : "") << ",\"league\":" << Q(LeagueName(view.league ? view.league : p.league))
      << ",\"season\":" << p.season << ",\"day\":" << p.day << ",\"daysToMatch\":" << p.daysToMatch
      << ",\"energy\":" << p.energy << ",\"morale\":" << p.morale << ",\"trust\":" << p.trust
      << ",\"sessions\":" << p.sessionsToday << ",\"maxSessions\":" << career::kSessionsPerDay
      << ",\"name\":" << Q(p.name) << ",\"role\":" << Q(p.role) << ",\"overall\":"
      << (p.mode == career::kPlayer ? career::Overall(p) : 0) << ",\"age\":" << p.age
      << ",\"goals\":" << p.goals << ",\"assists\":" << p.assists << ",\"apps\":" << p.apps
      << ",\"avg\":" << Q(career::AverageRating(p)) << ",\"seasonGoals\":" << p.seasonGoals
      << ",\"seasonAssists\":" << p.seasonAssists << ",\"seasonApps\":" << p.seasonApps
      << ",\"goalTarget\":" << p.goalTarget << ",\"appsTarget\":" << p.appsTarget
      << ",\"salary\":" << p.salary << ",\"value\":" << p.value
      << ",\"contract\":" << p.contractYears << ",\"lastRating\":" << p.lastRating
      << ",\"formation\":" << p.formation << ",\"mentality\":" << p.mentality
      << ",\"pressing\":" << p.pressing << ",\"tempo\":" << p.tempo << ",\"width\":" << p.width
      << ",\"focus\":" << p.focus << ",\"sharpness\":" << p.sharpness << ",\"fitness\":" << p.fitness
      << ",\"wins\":" << p.wins << ",\"draws\":" << p.draws << ",\"losses\":" << p.losses
      << ",\"talk\":" << p.talk << ",\"sacked\":" << p.sacked << ",\"trophies\":" << p.trophies
      << ",\"injury\":" << p.injury
      << ",\"budget\":" << (p.mode == career::kCoach ? PersonalClub(p.club).balance : 0)
      << ",\"placeTarget\":" << p.placeTarget << ",\"seasonComplete\":" << (view.complete ? "true" : "false")
      << ",\"nextHome\":" << view.next.home << ",\"nextAway\":" << view.next.away
      << ",\"nextRound\":" << view.next.round << ",\"attr\":[";
  for (int i = 0; i < career::kAttributes; i++)
    out << (i ? "," : "") << p.attr[i];
  out << "],\"xp\":[";
  for (int i = 0; i < career::kAttributes; i++)
    out << (i ? "," : "") << p.xp[i];
  out << "],\"place\":";
  int place = 0;
  for (size_t i = 0; i < view.table.size(); i++)
    if (view.table[i].team == p.club)
      place = int(i) + 1;
  out << place << ",\"clubs\":" << view.table.size() << ",\"table\":[";
  for (size_t i = 0; i < view.table.size(); i++) {
    const auto& r = view.table[i];
    out << (i ? "," : "") << "{\"team\":" << r.team << ",\"played\":" << r.played << ",\"w\":" << r.w
        << ",\"d\":" << r.d << ",\"l\":" << r.l << ",\"gf\":" << r.gf << ",\"ga\":" << r.ga
        << ",\"points\":" << r.points << '}';
  }
  out << "],\"fixtures\":[";
  bool first = true;
  for (const auto& f : view.fixtures) {
    if (f.home != p.club && f.away != p.club)
      continue;
    out << (first ? "" : ",") << "{\"round\":" << f.round << ",\"home\":" << f.home
        << ",\"away\":" << f.away << ",\"hg\":" << f.hg << ",\"ag\":" << f.ag
        << ",\"played\":" << (f.played ? "true" : "false") << '}';
    first = false;
  }
  out << "],\"news\":[";
  first = true;
  for (const auto& n : careerStore.ReadNews(10)) {
    out << (first ? "" : ",") << "{\"day\":" << n.day << ",\"text\":" << Q(n.text) << '}';
    first = false;
  }
  out << "],\"offers\":[";
  first = true;
  for (const auto& o : careerStore.ReadOffers()) {
    out << (first ? "" : ",") << "{\"club\":" << o.club << ",\"name\":" << Q(o.clubName)
        << ",\"salary\":" << o.salary << ",\"years\":" << o.years
        << ",\"expires\":" << std::max(0, o.expiresDay - p.day) << '}';
    first = false;
  }
  out << "]";
  // Event of the day.
  const auto event = career::DescribeEvent(p.event);
  out << ",\"eventTitle\":" << Q(event.title) << ",\"eventText\":" << Q(event.text)
      << ",\"eventChoices\":[";
  for (size_t i = 0; i < event.choices.size(); i++)
    out << (i ? "," : "") << Q(event.choices[i]);
  out << "]";
  // Scouting report on the next opponent: form, place, squad level and their best player.
  const int opponent = view.next.home == p.club ? view.next.away : view.next.home;
  std::string form;
  for (auto f = view.fixtures.rbegin(); f != view.fixtures.rend() && form.size() < 5; ++f)
    if (f->played && (f->home == opponent || f->away == opponent)) {
      const int a = f->home == opponent ? f->hg : f->ag, b = f->home == opponent ? f->ag : f->hg;
      form.insert(form.begin(), a > b ? 'W' : a < b ? 'L' : 'D');
    }
  int opponentPlace = 0;
  for (size_t i = 0; i < view.table.size(); i++)
    if (view.table[i].team == opponent)
      opponentPlace = int(i) + 1;
  std::string star;
  if (opponent > 0) {
    auto q = GetDB()->Query("select firstname,lastname from players where team_id=" +
                            std::to_string(opponent) + " order by base_stat desc limit 1");
    if (!q->data.empty())
      star = (q->data[0][0].empty() ? "" : q->data[0][0] + " ") + q->data[0][1];
  }
  auto* rival = FindTeam(opponent);
  out << ",\"scoutForm\":" << Q(form) << ",\"scoutPlace\":" << opponentPlace
      << ",\"scoutRating\":" << (rival ? int(rival->strength * 100) : 0)
      << ",\"scoutStar\":" << Q(star)
      << ",\"clubRating\":" << (club ? int(club->strength * 100) : 0);
  if (p.active())
    CareerDeepJson(out, p, opponent, view.next.home == p.club);
  out << ",\"squad\":[";
  if (p.mode == career::kCoach)
    CoachSquadJson(out, p);
  out << "]}";
}
// Called every frame from Process: saves the finished career match once.
void CareerResult(Match* match, int pageID) {
  if (!match || pageID != e_PageID_GameOver || !careerMatch || careerResultSaved ||
      SDL_GetTicks() - careerLastAttempt < 1000)
    return;
  careerLastAttempt = SDL_GetTicks();
  auto p = careerStore.Read();
  const bool homeUser = match->GetMatchData()->GetTeamData(0)->GetDatabaseID() == p.club;
  const int side = homeUser ? 0 : 1;
  const auto line = match->GetCareerLine();
  // Who played, for the energy of the squad: a starter who left had about an hour, a substitute
  // the rest.
  std::map<int, int> minutes;
  if (p.mode == career::kCoach) {
    const auto start = CoachOrder(p, CareerSquad(p.club), careerStore.ReadCondition(), true);
    for (size_t i = 0; i < start.size() && i < 11; i++)
      minutes[start[i]] = 60;
    for (const auto& player : match->GetTeam(side)->GetAllPlayers())
      if (player->IsActive()) {
        const int db = player->GetPlayerData()->GetDatabaseID();
        minutes[db] = minutes.count(db) ? 90 : 30;
      }
  }
  careerResultSaved = CareerFinishMatch(match->GetScore(side), match->GetScore(1 - side), homeUser,
                                        MatchStatistics(match), &line, nullptr, minutes);
  ++epoch;
}
// Handles every career_* command. Returns true when the command was consumed.
bool CareerCommand(const Action& command, Gui2Page* page, bool home, Match* match) {
  const std::string& id = command.id;
  if (id == "career" && home && !match) {
    LoadTeams();
    careerOpen = CareerReady();
    if (!careerOpen)
      notice = "Не удалось открыть карьеру: " + careerStore.Error() + careerLeague.Error();
    marketOpen = false;
    competitionScreen = 0;
    inspectedTeam = 0;
    notice.clear();
    ++epoch;
    return true;
  }
  if (id == "career_owner" && careerOpen) {
    careerOpen = false;
    CareerDatabase::GetInstance().Initialize("user/career");
    page->CreatePage(e_PageID_CareerMenu);
    return true;
  }
  if (id.rfind("career_", 0) != 0 || !careerOpen || match)
    return false;
  auto p = careerStore.Read();
  std::string message;
  if (id == "career_new")
    CareerCreate(command.value);
  else if (id == "career_quit") {
    careerStore.Reset();
    quickMode = 0;
    notice = "Карьера завершена";
  } else if (!p.active()) {
    notice = "Сначала начните карьеру";
  } else if (id == "career_train") {
    int attribute = -1, load = career::kNormal;
    std::istringstream in(command.value);
    in >> attribute >> load;
    auto r = career::Train(p, attribute, load);
    notice = r.message;
    if (r.ok) {
      CareerSyncPlayer(p);
      careerStore.Save(p);
    }
  } else if (id == "career_rest") {
    if (career::Rest(p, message))
      careerStore.Save(p);
    notice = message;
  } else if (id == "career_day") {
    if (p.event) {
      notice = "Сначала решите, как поступить";
    } else if (p.sacked) {
      notice = "Выберите новый клуб";
    } else {
      if (p.mode == career::kCoach && p.daysToMatch > 0) {
        const bool trained = p.sessionsToday > 0;
        ShiftSquadEnergy(p, [&](int, int energy) {
          return career::EnergyAfterDay(p, energy, p.focus, trained, p.officeToday);
        });
      }
      auto lines = career::EndDay(p);
      if (!(lines.size() == 1 && lines[0] == "Сначала сыграйте матч")) {
        if (p.mode == career::kPlayer)
          CareerOffers(p);
        career::MaybeEvent(p);
        for (const auto& l : lines)
          if (l != "Сегодня матч!")  // the day strip says it
            CareerNews(p, l);
        careerStore.Save(p);
      }
      notice = lines.empty() ? "" : lines.back();
    }
  } else if (id == "career_event") {
    const std::string line = career::ResolveEvent(p, std::atoi(command.value.c_str()));
    if (!line.empty()) {
      CareerSyncPlayer(p);
      ApplySquadBoost(p);
      careerStore.Save(p);
      CareerNews(p, line);
      notice = line;
    }
  } else if (id == "career_talk") {
    p.talk = std::clamp(std::atoi(command.value.c_str()), 0, 2);
    careerStore.Save(p);
  } else if (id == "career_train_team") {
    if (career::TrainTeam(p, message))
      careerStore.Save(p);
    notice = message;
  } else if (id == "career_focus") {
    p.focus = std::clamp(std::atoi(command.value.c_str()), 0, career::kFocuses - 1);
    careerStore.Save(p);
  } else if (id == "career_tactic") {
    std::istringstream in(command.value);
    std::string field;
    int v = 0;
    in >> field >> v;
    if (field == "formation")
      p.formation = std::clamp(v, 0, career::kFormations - 1);
    else if (field == "mentality")
      p.mentality = std::clamp(v, 0, 2);
    else if (field == "pressing")
      p.pressing = std::clamp(v, 0, 2);
    else if (field == "tempo")
      p.tempo = std::clamp(v, 0, 2);
    else if (field == "width")
      p.width = std::clamp(v, 0, 2);
    careerStore.Save(p);
  } else if (id == "career_play" || id == "career_quick") {
    if (!quickMode && CareerStartMatch(page, id == "career_quick"))
      return true;
  } else if (id == "career_answer" && quickMode) {
    const int choice = std::atoi(command.value.c_str());
    notice.clear();
    if (quickMode == 2) {
      if (!career::Answer(touchline, p, choice).empty()) {
        careerStore.Save(p);
        career::PlayOn(touchline, p);
      }
    } else if (!career::Act(moments, p, choice).empty())
      career::PlayMoments(moments, p);
  } else if (id == "career_continue" && quickMode) {
    const bool coach = quickMode == 2;
    if (coach ? touchline.finished : moments.finished) {
      const auto line = moments.line;
      const bool atHome = coach ? touchline.home : moments.home;
      const int gf = coach ? touchline.goals : line.teamGoals, ga = coach ? touchline.conceded : line.opponentGoals;
      if (CareerFinishMatch(gf, ga, atHome, "[]", nullptr, coach ? nullptr : &line)) {
        quickMode = 0;
        moments = career::Moments{};
      }
    }
  } else if (id == "career_report") {
    p.reportOpen = !p.report.empty() && command.value == "1";
    careerStore.Save(p);
    notice.clear();
  } else if (id == "career_perk") {
    if (career::TakePerk(p, std::atoi(command.value.c_str()), message)) {
      CareerSyncPlayer(p);
      careerStore.Save(p);
      CareerNews(p, message);
    }
    notice = message;
  } else if (id == "career_staff") {
    if (career::HireStaff(p, std::atoi(command.value.c_str()), message))
      careerStore.Save(p);
    notice = message;
  } else if (id == "career_office") {
    const auto next = careerLeague.Read().next;
    if (career::DoOffice(p, std::atoi(command.value.c_str()), next.home == p.club ? next.away : next.home, message))
      careerStore.Save(p);
    notice = message;
  } else if (id == "career_mark") {
    p.mark = !p.mark;
    careerStore.Save(p);
  } else if (id == "career_swap") {
    int a = 0, b = 0;
    std::istringstream in(command.value);
    in >> a >> b;
    if (CoachSwap(p, a, b)) {
      p.fitness = ElevenOf(p, CareerSquad(p.club), careerStore.ReadCondition()).freshness;
      careerStore.Save(p);
    }
  } else if (id == "career_best") {
    p.eleven.clear();
    p.fitness = ElevenOf(p, CareerSquad(p.club), careerStore.ReadCondition()).freshness;
    careerStore.Save(p);
    notice = "Состав собран: лучшие по рейтингу и свежести";
  } else if (id == "career_offer_accept") {
    if (CareerAcceptOffer(std::atoi(command.value.c_str())))
      notice = "Контракт подписан";
  } else if (id == "career_offer_decline") {
    careerStore.RemoveOffer(std::atoi(command.value.c_str()));
    notice = "Предложение отклонено";
  } else if (id == "career_next_season") {
    auto view = careerLeague.Read();
    if (view.complete) {
      int place = 0;
      for (size_t i = 0; i < view.table.size(); i++)
        if (view.table[i].team == p.club)
          place = int(i) + 1;
      CareerNews(p, "Сезон окончен: " + std::to_string(place) + "-е место" +
                        (p.mode == career::kPlayer ? " · голы: " + std::to_string(p.seasonGoals) : ""));
      if (place == 1) {
        ++p.trophies;
        CareerNews(p, "Чемпионы! Трофеев в карьере: " + std::to_string(p.trophies));
      }
      if (p.mode == career::kCoach && place > 0 && place <= p.placeTarget) {
        auto* club = FindTeam(p.club);
        careerStore.ClearOffers();
        for (const auto& o : career::CoachJobs(p, CareerClubs(), (club ? club->strength : .65f) + .05f, 2)) {
          careerStore.AddOffer(o);
          CareerNews(p, o.clubName + " хочет видеть вас главным тренером");
        }
      }
      if (careerLeague.NextSeason(CompetitionUniverse())) {
        for (const auto& l : career::SeasonReview(p, place))
          CareerNews(p, l);
        career::NewSeason(p, place, int(view.table.size()));
        ApplySquadBoost(p);
        p.league = careerLeague.Read().league;
        CareerSyncPlayer(p);
        careerStore.Save(p);
        notice = "Новый сезон начался";
      } else
        notice = careerLeague.Error();
    }
  } else if (id == "career_market" && p.mode == career::kCoach) {
    personalTeam = p.club;
    PersonalClub(personalTeam);
    marketOpen = true;
    careerOpen = false;
    careerReturn = true;
  } else
    return false;
  ++epoch;
  return true;
}
