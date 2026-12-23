// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_ui.hpp"
#include "mobile_room.hpp"
#include "mobile_club.hpp"
#include "mobile_match_settings.hpp"
#include "mobile_live_snapshot.hpp"
#include "mobile_metrics.hpp"
#include "mobile_runtime.hpp"
#include "onthepitch/mobiletraining.hpp"
#include "mobile_competitions.hpp"
#include "career_coach.hpp"
#include "career_internal.hpp"
#include "career_player.hpp"
#include "mobile_career.hpp"
#include "main.hpp"
#include "hid/touchgamepad.hpp"
#include "onthepitch/mobilemarker.hpp"
#include "onthepitch/mobiletifo.hpp"
#include "onthepitch/AIsupport/AIfunctions.hpp"
#include "menu/pagefactory.hpp"
#include "menu/ingame/gamepage.hpp"
#include "menu/ingame/replaymenu.hpp"
#include "menu/career/career_database.hpp"
#include "league/leaguecode.hpp"
#include "data/donortrade.hpp"
#include "data/donorclubs.hpp"
#include "data/generatedclubs.hpp"
#include "onthepitch/donorplayers.hpp"
#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "utils/gui2/widgets/slider.hpp"
#include "utils/gui2/widgets/iconselector.hpp"
#include "utils/gui2/widgets/editline.hpp"
#include "utils/gui2/widgets/grid.hpp"
#include "utils/xmlloader.hpp"
#include "utils/localization.hpp"
#include "onthepitch/mobileoffside.hpp"
#include <SDL_image.h>
#include <array>
#include <cstring>
#include <map>
#include <cstdio>
#include <algorithm>
#include <sstream>
#include <cmath>
#include <deque>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <set>

using namespace blunted;
Vector3 GetDefaultRolePosition(e_PlayerRole role);  // data/teamdata.cpp
namespace ufg::ui {
namespace {
// 2026.21.7 kit choice: the away side wears its first kit like in real football and only
// changes to its second kit when the shirts clash with the home kit (was: always kit 2).
struct ClubKitInfo {
  std::string base;
  float colour1[3] = {0, 0, 0}, colour2[3] = {255, 255, 255};
};
ClubKitInfo KitInfo(int teamID) {
  ClubKitInfo info;
  if (!GetDB())
    return info;
  auto rows =
      GetDB()->Query("select kit_url,color1,color2 from teams where id=" + std::to_string(teamID));
  if (!rows || rows->data.empty() || rows->data[0].size() < 3)
    return info;
  if (!rows->data[0][0].empty())
    info.base = "databases/default/" + rows->data[0][0];
  std::sscanf(rows->data[0][1].c_str(), "%f , %f , %f", &info.colour1[0], &info.colour1[1],
              &info.colour1[2]);
  std::sscanf(rows->data[0][2].c_str(), "%f , %f , %f", &info.colour2[0], &info.colour2[1],
              &info.colour2[2]);
  return info;
}
bool ShirtColour(const std::string& file, float rgb[3]) {
  SDL_Surface* image = IMG_Load(file.c_str());
  if (!image)
    return false;
  std::map<int, std::pair<int, std::array<float, 3>>> bins;
  for (int y = 0; y < image->h / 2; y += std::max(1, image->h / 40))
    for (int x = 0; x < image->w; x += std::max(1, image->w / 48)) {
      Uint8 r, g, b, a;
      Uint32 pixel = 0;
      const Uint8* at = static_cast<const Uint8*>(image->pixels) + y * image->pitch +
                        x * image->format->BytesPerPixel;
      std::memcpy(&pixel, at, image->format->BytesPerPixel);
      SDL_GetRGBA(pixel, image->format, &r, &g, &b, &a);
      if (a < 128)
        continue;
      auto& bin = bins[(r / 32) * 64 + (g / 32) * 8 + b / 32];
      ++bin.first;
      bin.second[0] += r;
      bin.second[1] += g;
      bin.second[2] += b;
    }
  SDL_FreeSurface(image);
  int best = 0;
  for (const auto& bin : bins)
    if (bin.second.first > best) {
      best = bin.second.first;
      for (int c = 0; c < 3; c++) rgb[c] = bin.second.second[c] / best;
    }
  return best > 0;
}
// Shirt colour of a kit: the kit texture when the club has one, otherwise the same club
// colours Team::FetchClubKit paints (kit 1 = colour 1, kit 2 = colour 2).
bool KitShirt(const ClubKitInfo& club, int kit, float rgb[3]) {
  if (!club.base.empty() &&
      ShirtColour(club.base + "_kit_0" + std::to_string(kit) + ".png", rgb))
    return true;
  const float* c = kit == 1 ? club.colour1 : club.colour2;
  for (int k = 0; k < 3; k++) rgb[k] = c[k];
  return true;
}
bool Clash(const float h[3], const float a[3]) {
  const float d = std::sqrt((h[0] - a[0]) * (h[0] - a[0]) + (h[1] - a[1]) * (h[1] - a[1]) +
                            (h[2] - a[2]) * (h[2] - a[2]));
  const float lh = .3f * h[0] + .59f * h[1] + .11f * h[2],
              la = .3f * a[0] + .59f * a[1] + .11f * a[2];
  return d < 120.f || (std::fabs(lh - la) < 40.f && d < 170.f);
}
// How far apart two shirts read on the pitch (colour distance plus brightness difference).
float Separation(const float h[3], const float a[3]) {
  const float d = std::sqrt((h[0] - a[0]) * (h[0] - a[0]) + (h[1] - a[1]) * (h[1] - a[1]) +
                            (h[2] - a[2]) * (h[2] - a[2]));
  const float lh = .3f * h[0] + .59f * h[1] + .11f * h[2],
              la = .3f * a[0] + .59f * a[1] + .11f * a[2];
  return d + 1.2f * std::fabs(lh - la);
}
void AssignMatchKits(int homeID, int awayID) {
  const auto home = KitInfo(homeID), away = KitInfo(awayID);
  float h1[3], h2[3], a1[3], a2[3];
  KitShirt(home, 1, h1);
  KitShirt(home, 2, h2);
  KitShirt(away, 1, a1);
  KitShirt(away, 2, a2);
  int homeKit = 1, awayKit = 1;
  if (Clash(h1, a1)) {
    // 2027.18: the away side changes first; when its second kit clashes too, the pairing that
    // reads apart best wins (the home side may change as well).
    awayKit = 2;
    if (Clash(h1, a2)) {
      const float* hk[2] = {h1, h2};
      const float* ak[2] = {a1, a2};
      float best = -1;
      for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) {
          const float s = Separation(hk[i], ak[j]) - (i == 1 ? 25.f : 0.f);  // prefer home kit 1
          if (s > best) {
            best = s;
            homeKit = i + 1;
            awayKit = j + 1;
          }
        }
    }
  }
  GetMenuTask()->SetTeamKitNum(0, homeKit);
  GetMenuTask()->SetTeamKitNum(1, awayKit);
}
struct Action {
  int epoch;
  std::string id, value;
};
struct TeamRow {
  int id;
  std::string name, shortName, logo, league;
  int leagueID = 0;
  float strength = 0;
  std::string code;
  unsigned colour1 = 0xff2f6fd6, colour2 = 0xffffffff;  // club colours, ARGB
};
unsigned ClubColour(const std::string& rgb, unsigned fallback) {
  int r, g, b;
  if (std::sscanf(rgb.c_str(), "%d,%d,%d", &r, &g, &b) != 3)
    return fallback;
  return 0xff000000u | unsigned(std::clamp(r, 0, 255)) << 16 |
         unsigned(std::clamp(g, 0, 255)) << 8 | unsigned(std::clamp(b, 0, 255));
}
std::mutex bridgeMutex;
std::deque<Action> actions;
std::string snapshot = "{\"kind\":\"boot\",\"title\":\"UFG Football 2027\",\"epoch\":0}";
std::vector<TeamRow> teams, marketTeams;
Gui2Page* lastPage = nullptr;
int epoch = 1;
int lastPageID = -1;
Uint32 lastPublish = 0;
std::string notice;
std::set<std::string> allowedControls;
int inspectedTeam = 0;
std::string inspectedData;
bool matchSquadOpen = false;
bool marketOpen = false;
unsigned long purchaseEvent = 0;
int purchasedPlayer = 0;
// UFG_ROOM_UI_STATE_BEGIN
bool roomOpen = false;
int personalTeam = 0;
club::Store personalStore;
// UFG_ROOM_UI_STATE_END
int mobileTeamSide = 0;
competition::Store tournamentStore;
int competitionScreen = 0, competitionLeague = 0, competitionUser = 0, competitionMatch = 0;
std::string competitionType = "league";
bool competitionResultSaved = false, breakHub = false, forfeitConfirm = false;
bool forfeitResult = false;
Uint32 lastResultAttempt = 0;
unsigned long broadcastGoalStamp = 0;
// A transition is committed once at full black, never from a drawing callback.
int matchTransition = 0;
Uint32 transitionStarted = 0;
bool transitionCommitted = false;
// UFG 2027 career state (logic in mobile_career_bridge.inc).
career::Store careerStore;
competition::Store careerLeague;
bool careerOpen = false, careerReturn = false, careerResultSaved = false;
bool trailerRun = false;  // 2027.7 cinematic trailer (Settings -> "Трейлер")
int careerMatch = 0;  // armed calendar fixture of a live career match
int careerLiveMode = 0;
Uint32 careerLastAttempt = 0;

std::string Q(const std::string& text) {
  std::ostringstream out;
  out << '"';
  for (unsigned char c : text) {
    switch (c) {
      case '"':
        out << "\\\"";
        break;
      case '\\':
        out << "\\\\";
        break;
      case '\n':
        out << "\\n";
        break;
      case '\r':
        break;
      case '\t':
        out << "\\t";
        break;
      default:
        if (c >= 32)
          out << c;
        break;
    }
  }
  out << '"';
  return out.str();
}
Gui2Page* Page(Gui2WindowManager* manager) {
  for (Gui2View* view = manager->GetFocus(); view; view = view->GetParent())
    if (auto* page = dynamic_cast<Gui2Page*>(view))
      return page;
  return nullptr;
}
int PageID(Gui2Page* page) {
  return page ? std::atoi(page->GetName().substr(5).c_str()) : -1;
}
void Observe(Gui2Page* page) {
  const int id = PageID(page);
  if (id == e_PageID_MatchPhase && (lastPageID == e_PageID_Game || lastPageID < 0))
    breakHub = false;
  if (page != lastPage || id != lastPageID) {
    lastPage = page;
    lastPageID = id;
    ++epoch;
    notice.clear();
    inspectedTeam = 0;
    inspectedData.clear();
    matchSquadOpen = false;
    marketOpen = false;
    careerOpen = careerReturn && (id == e_PageID_MainMenu || id == e_PageID_Intro);
    // 2027.52: back in the main menu no training card is running any more. Leaving a drill
    // through the pause menu used to keep its mode, so the next tournament, career or room
    // match ran as a drill (drill cameras, no officials, no score).
    if ((id == e_PageID_MainMenu || id == e_PageID_Intro) && !GetGameTask()->GetMatch())
      ufg::training::SetMode(ufg::training::Mode::None);
    if (careerOpen)
      careerReturn = false;
  }
}
void LoadTeams() {
  EnsureDonorCatalog();
  if (!EnsureDonorClubs())
    return;
  EnsureGeneratedClubs();
  EnsureNationalTeams();
  if (!teams.empty() || !GetDB())
    return;
  auto rows = GetDB()->Query(
      "select t.id,t.name,t.shortname,t.logo_url,l.name,t.league_id,coalesce(p.strength,0),coalesce(b.source_id,''),coalesce(p.members,0),coalesce(t.color1,''),coalesce(t.color2,'') from teams t left join leagues l on l.id=t.league_id left join ufg_club_bindings b on b.team_id=t.id left join (select team_id,avg(base_stat) strength,count(*) members from players group by team_id) p on p.team_id=t.id order by t.league_id,t.name");
  for (const auto& row : rows->data)
    if (row.size() >= 9) {
      TeamRow team{std::atoi(row[0].c_str()),        row[1], row[2],
                   "databases/default/" + row[3],    row[4], std::atoi(row[5].c_str()),
                   float(std::atof(row[6].c_str())), row[7]};
      if (row.size() >= 11) {
        team.colour1 = ClubColour(row[9], team.colour1);
        team.colour2 = ClubColour(row[10], team.colour2);
      }
      marketTeams.push_back(team);
      if (std::atoi(row[8].c_str()) >= 11)
        teams.push_back(team);
    }
}
std::string MoneyText(std::int64_t amount) {
  char text[48];
  if (amount >= 1000000)
    std::snprintf(text, sizeof text, "€ %.1f млн", amount / 1000000.0);
  else if (amount >= 1000)
    std::snprintf(text, sizeof text, "€ %.0f тыс.", amount / 1000.0);
  else
    std::snprintf(text, sizeof text, "€ %lld", static_cast<long long>(amount));
  return text;
}
bool HasTeam(int id) {
  return std::any_of(teams.begin(), teams.end(), [id](const TeamRow& t) { return t.id == id; });
}
const TeamRow* FindTeam(int id) {
  auto team =
      std::find_if(teams.begin(), teams.end(), [id](const TeamRow& t) { return t.id == id; });
  return team == teams.end() ? nullptr : &*team;
}
const std::map<std::string, std::array<int, 6>>& CardDisplayStats() {
  static const auto values = []() {
    std::map<std::string, std::array<int, 6>> result;
    std::istringstream file(blunted::file_to_string("media/donor/card_stats.tsv"));
    std::string line;
    while (std::getline(file, line)) {
      std::istringstream row(line);
      std::string id;
      std::array<int, 6> stats{};
      bool valid = bool(row >> id);
      for (int& v : stats)
        valid = valid && bool(row >> v) && v >= 1 && v <= 99;
      if (valid)
        result.emplace(id, stats);
    }
    return result;
  }();
  return values;
}
void CardMetadata(std::ostringstream& out, const DonorCard& c, bool owned, int owner,
                  bool released = false) {
  const TeamRow* club = nullptr;
  for (const auto& t : marketTeams)
    if (owned ? t.id == owner : !released && t.code == c.clubCode && !c.clubCode.empty()) {
      club = &t;
      break;
    }
  out << ",\"clubID\":" << (club ? club->id : 0) << ",\"clubCode\":" << Q(club ? club->code : "")
      << ",\"clubName\":" << Q(club ? club->name : "")
      << ",\"clubLogo\":" << Q(club ? club->logo : "")
      << ",\"leagueID\":" << (club ? club->leagueID : 0)
      << ",\"ratingSource\":" << Q(c.ratingSource) << ",\"alternateRoles\":" << Q(c.alternateRoles)
      << ",\"height\":" << c.height << ",\"weight\":" << c.weight << ",\"detailStats\":[";
  const auto& values = CardDisplayStats();
  auto found = values.find(c.sourceID);
  if (found != values.end())
    for (int i = 0; i < 6; i++) {
      if (i)
        out << ',';
      out << found->second[i];
    }
  out << ']';
}
std::string LeagueName(int league) {
  for (const auto& t : marketTeams)
    if (t.leagueID == league)
      return t.league;
  return "Лига";
}
// The division the "My league" save is currently playing in (it can be the
// second division after a relegation).
int competitionDivision = 0;
bool IsNationalTeam(const TeamRow& t) { return t.leagueID == kNationsLeague; }
std::string CompetitionName() {
  if (competitionType == "champions")
    return "Лига чемпионов";
  if (competitionType == "nations")
    return "Кубок Наций UFG";
  const int league =
      competitionType == "league" && competitionDivision ? competitionDivision : competitionLeague;
  for (const auto& t : teams)
    if (t.leagueID == league)
      return competitionType == "cup" ? "Кубок · " + t.league : t.league;
  return competitionType == "league" ? LeagueName(league) : "Лига";
}
std::vector<competition::Club> CompetitionUniverse() {
  std::vector<competition::Club> all;
  for (const auto& t : teams)
    all.push_back({t.id, t.leagueID, t.name, t.logo, t.strength});
  return all;
}
bool EnterCompetition(int user) {
  if (!HasTeam(user))
    return false;
  auto* chosen = FindTeam(user);
  if (competitionType != "champions" && chosen->leagueID != competitionLeague)
    return false;
  if (competitionType == "champions" && IsNationalTeam(*chosen))
    return false;
  auto sorted = teams;
  std::stable_sort(sorted.begin(), sorted.end(),
                   [](const auto& a, const auto& b) { return a.strength > b.strength; });
  std::vector<competition::Club> pool;
  pool.push_back({chosen->id, chosen->leagueID, chosen->name, chosen->logo, chosen->strength});
  for (const auto& t : sorted)
    if (t.id != user &&
        (competitionType == "champions" ? !IsNationalTeam(t) : t.leagueID == competitionLeague) &&
        pool.size() < 128)
      pool.push_back({t.id, t.leagueID, t.name, t.logo, t.strength});
  if (!tournamentStore.Open("user/competitions.sqlite") ||
      !tournamentStore.Enter(competitionType, competitionLeague, user, pool)) {
    notice = tournamentStore.Error();
    return false;
  }
  competitionUser = user;
  competitionScreen = 4;
  GetConfiguration()->Set(
      ("mobile_tournament_club_" + competitionType + "_" + std::to_string(competitionLeague))
          .c_str(),
      user);
  GetConfiguration()->SaveFile(GetConfigFilename());
  return true;
}
void PickCompetitionClub() {
  int user = GetConfiguration()->GetInt(
      ("mobile_tournament_club_" + competitionType + "_" + std::to_string(competitionLeague))
          .c_str(),
      0);
  if (!user || !EnterCompetition(user))
    competitionScreen = 3;
}
std::string MatchStatistics(Match* match) {
  auto* data = match->GetMatchData();
  const double total = double(data->GetPossessionTime_ms(0)) + data->GetPossessionTime_ms(1);
  int possession = total > 0 ? int(std::round(data->GetPossessionTime_ms(0) * 100.0 / total)) : 50;
  std::ostringstream out;
  out << '[';
  auto row = [&](const char* label, std::string a, std::string b, bool comma) {
    if (comma)
      out << ',';
    out << "{\"label\":" << Q(label) << ",\"home\":" << Q(a) << ",\"away\":" << Q(b) << '}';
  };
  row("Владение", std::to_string(possession) + "%", std::to_string(100 - possession) + "%",
      false);
  row("Удары по воротам", std::to_string(data->GetShots(0)), std::to_string(data->GetShots(1)), true);
  row("Удары в створ", std::to_string(data->GetShotsOnTarget(0)),
      std::to_string(data->GetShotsOnTarget(1)), true);
  // 2027.33: the full-time table of a broadcast - every row the counters keep.
  const auto& c = data->GetCounters();
  auto pair = [&](const std::array<int, 2>& v, const char* label) {
    row(label, std::to_string(v[0]), std::to_string(v[1]), true);
  };
  pair(c.fouls, "Нарушения");
  pair(c.offsides, "Офсайды");
  pair(c.corners, "Угловые");
  pair(c.freeKicks, "Штрафные удары");
  row("Передачи", std::to_string(data->GetPassAttempts(0)), std::to_string(data->GetPassAttempts(1)), true);
  row("Точные передачи", std::to_string(data->GetPassesCompleted(0)), std::to_string(data->GetPassesCompleted(1)), true);
  pair(c.crosses, "Навесы");
  pair(c.interceptions, "Перехваты");
  pair(c.tackles, "Отборы");
  pair(c.saves, "Сейвы");
  pair(c.yellows, "Жёлтые карточки");
  pair(c.reds, "Красные карточки");
  out << ']';
  return out.str();
}
// 2027.54: friendlies and career matches: every fourth one is a big match.
int NextSeriesImportance() {
  const int number = GetConfiguration()->GetInt("mobile_series_match", 0) + 1;
  GetConfiguration()->Set("mobile_series_match", number);
  return SeriesImportance(number);
}
// 2027.54: what is at stake in the next fixture of the tournament (mobiletifo.hpp).
int FixtureImportance(const competition::View& v) {
  if (!v.next.id) return 0;
  int inRound = 0, played = 0, own = 0;
  for (const auto& f : v.fixtures) {
    inRound += f.round == v.next.round;
    if (f.home != v.user && f.away != v.user) continue;
    ++own;
    played += f.played ? 1 : 0;
  }
  return CompetitionImportance(v.type, v.next.round, inRound, played + 1,
                               v.type == "league" && played + 1 == own);
}
// 2027.55: what the match on the pitch is played for, and what it brought. The statistics screen
// only knew the tournament while its own section was open, so a final of the nations
// championship ended under the title "friendly".
struct MatchEvent {
  std::string name, stage, progress;
  int importance = 0, points = -1, bonus = 0, total = 0;
  bool good = false, begun = false, counts = false;
} matchEvent;
std::string FixtureStage(const std::string& type, int round, int roundMatches) {
  const bool knockout = type == "cup" || ((type == "champions" || type == "nations") && round >= 9);
  if (!knockout)
    return (type == "nations" ? "Групповой этап · тур " : "Тур ") + std::to_string(round);
  if (type == "champions" && round == 9)
    return "Стыковые матчи";
  return roundMatches <= 1   ? "Финал"
         : roundMatches == 2 ? "Полуфинал"
         : roundMatches <= 4 ? "1/4 финала"
         : roundMatches <= 8 ? "1/8 финала"
                             : "1/16 финала";
}
int RoundMatches(const competition::View& v, int round) {
  return int(std::count_if(v.fixtures.begin(), v.fixtures.end(),
                           [round](const competition::Fixture& f) { return f.round == round; }));
}
void BeginMatchEvent(Match* match) {
  matchEvent = {};
  matchEvent.begun = true;
  // Not the training cards, the trailer, or a room (one match would count on two phones).
  matchEvent.counts = !trailerRun && !match->IsTrailer() && !room::Active() &&
                      !ufg::training::IsTrainingActive();
  matchEvent.importance = match->GetMatchImportance();
  if (competitionMatch) {
    const auto v = tournamentStore.Read();
    matchEvent.name = CompetitionName();
    for (const auto& f : v.fixtures)
      if (f.id == competitionMatch)
        matchEvent.stage = FixtureStage(v.type, f.round, RoundMatches(v, f.round));
  } else if (careerMatch) {
    matchEvent.name = "Карьера";
  } else if (room::Active()) {
    matchEvent.name = "Матч в комнате";
  } else {
    matchEvent.name = "Товарищеский матч";
  }
}
// The match has a result: points for the player, and where it leaves them in the tournament.
void SettleMatchEvent(int own, int other, bool forfeit) {
  if (matchEvent.points >= 0)
    return;
  int outcome = forfeit || own < other ? -1 : own > other ? 1 : 0;
  bool trophy = false;
  matchEvent.progress.clear();
  matchEvent.good = false;
  if (competitionMatch) {
    const auto v = tournamentStore.Read();
    const auto f = std::find_if(v.fixtures.begin(), v.fixtures.end(),
                                [](const auto& x) { return x.id == competitionMatch; });
    if (f == v.fixtures.end())
      return;
    if (f->winner)
      outcome = f->winner == v.user ? 1 : -1;
    const bool group = matchEvent.importance <= kBigMatch;
    if (!group || v.type == "cup") {
      const bool last = matchEvent.importance == kFinal;
      trophy = last && outcome > 0;
      matchEvent.good = outcome > 0;
      matchEvent.progress =
          outcome <= 0 ? (last ? "Второе место в турнире" : "Команда выбывает из турнира")
          : last       ? "Турнир выигран!"
          : v.next.id  ? "Выход дальше: " + FixtureStage(v.type, v.next.round,
                                                   RoundMatches(v, v.next.round))
                       : "Выход в следующий раунд";
    } else if (v.stage > 0 && v.type != "league") {  // the last match of the group stage
      matchEvent.good = v.next.id != 0;
      matchEvent.progress = v.next.id ? "Группа пройдена! Дальше: " +
                                            FixtureStage(v.type, v.next.round,
                                                         RoundMatches(v, v.next.round))
                                      : "Группа не пройдена";
    } else {
      for (size_t i = 0; i < v.table.size(); ++i)
        if (v.table[i].team == v.user) {
          matchEvent.progress = std::to_string(i + 1) + " место · очков в таблице: " +
                                std::to_string(v.table[i].points);
          matchEvent.good = outcome >= 0;
          trophy = v.type == "league" && v.complete && i == 0;
        }
      if (trophy)
        matchEvent.progress = "Чемпион! " + matchEvent.progress;
    }
  }
  if (!tournamentStore.Open("user/competitions.sqlite"))
    return;
  const int points = tournamentStore.Award(outcome, own, other, matchEvent.importance, trophy);
  if (points < 0)
    return;  // tried again with the next frame of the result screen
  matchEvent.points = points;
  matchEvent.bonus = points - competition::MatchPoints(outcome, 0);
  matchEvent.total = tournamentStore.ReadManager().points;
  ++epoch;
}
void CompetitionSnapshot(std::ostringstream& out) {
  auto v = competitionScreen == 4 ? tournamentStore.Read() : competition::View{};
  competitionDivision = v.league;
  const int partner = competition::PartnerDivision(v.league);
  out << ",\"competitionDivision\":" << v.league << ",\"divisionLevel\":"
      << (competition::IsSecondDivision(v.league) ? 2 : 1)
      << ",\"partnerDivision\":" << Q(partner && v.type == "league" ? LeagueName(partner) : "")
      << ",\"divisionSwaps\":" << (partner && v.type == "league" ? competition::kDivisionSwaps : 0);
  out << ",\"competitionScreen\":" << competitionScreen
      << ",\"competitionType\":" << Q(competitionType)
      << ",\"competitionName\":" << Q(CompetitionName())
      << ",\"competitionLeague\":" << competitionLeague << ",\"season\":" << v.number
      << ",\"competitionUser\":" << v.user
      << ",\"seasonComplete\":" << (v.complete ? "true" : "false")
      << ",\"competitionStage\":" << v.stage << ",\"nextFixture\":" << v.next.id
      << ",\"nextHome\":" << v.next.home << ",\"nextAway\":" << v.next.away
      << ",\"nextRound\":" << v.next.round
      << ",\"nextImportance\":" << FixtureImportance(v);
  out << ",\"standings\":[";
  bool first = true;
  for (const auto& r : v.table) {
    if (!first)
      out << ',';
    first = false;
    out << "{\"team\":" << r.team << ",\"played\":" << r.played << ",\"w\":" << r.w
        << ",\"d\":" << r.d << ",\"l\":" << r.l << ",\"gf\":" << r.gf << ",\"ga\":" << r.ga
        << ",\"points\":" << r.points << '}';
  }
  out << ']';
  out << ",\"fixtures\":[";
  first = true;
  for (const auto& f : v.fixtures) {
    if (!first)
      out << ',';
    first = false;
    out << "{\"id\":" << f.id << ",\"round\":" << f.round << ",\"home\":" << f.home
        << ",\"away\":" << f.away << ",\"hg\":" << f.hg << ",\"ag\":" << f.ag << ",\"ph\":" << f.ph
        << ",\"pa\":" << f.pa << ",\"played\":" << (f.played ? "true" : "false") << '}';
  }
  out << ']';
  out << ",\"seasons\":[";
  first = true;
  for (const auto& r : v.history) {
    if (!first)
      out << ',';
    first = false;
    out << "{\"season\":" << r.season << ",\"position\":" << r.position
        << ",\"points\":" << r.points << ",\"played\":" << r.played << ",\"gf\":" << r.gf
        << ",\"ga\":" << r.ga << ",\"outcome\":" << Q(r.outcome) << '}';
  }
  out << ']';
}
// 2027.55: the player's own record for the main menu (read again only after a change).
void ManagerSnapshot(std::ostringstream& out) {
  static unsigned long read = 0;
  static competition::Manager m;
  if (read != epoch + 1) {
    read = epoch + 1;
    if (tournamentStore.Open("user/competitions.sqlite"))
      m = tournamentStore.ReadManager();
  }
  out << ",\"manager\":{\"points\":" << m.points << ",\"played\":" << m.played
      << ",\"w\":" << m.w << ",\"d\":" << m.d << ",\"l\":" << m.l << ",\"gf\":" << m.gf
      << ",\"ga\":" << m.ga << ",\"trophies\":" << m.trophies << ",\"streak\":" << m.streak
      << '}';
}
std::vector<int> SavedOrder(int teamID) {
  std::vector<int> ids;
  std::istringstream in(
      GetConfiguration()->Get(("mobile_lineup_" + std::to_string(teamID)).c_str()));
  int id;
  while (in >> id)
    if (ids.size() < 64 && std::find(ids.begin(), ids.end(), id) == ids.end())
      ids.push_back(id);
  return ids;
}
// UFG_ROOM_CLUB_BEGIN
club::Profile PersonalClub(int id) {
  club::Profile empty;
  if (!HasTeam(id) || !personalStore.Open("user/personal_clubs.sqlite")) {
    if (std::getenv("UFG_ROOM_DEBUG")) { std::printf("[room-debug] PersonalClub %d: has team %d, store error '%s'\n", id, int(HasTeam(id)), personalStore.Error().c_str()); std::fflush(stdout); }
    return empty;
  }
  auto existing = personalStore.Read(id);
  if (existing.ready() && !personalStore.NeedsRefresh(id))
    return existing;
  std::vector<int> ids;
  auto rows = GetDB()->Query("select id from players where team_id=" + std::to_string(id) +
                             " order by formationorder,id");
  for (const auto& r : rows->data)
    if (!r.empty() && ids.size() < 40)
      ids.push_back(std::atoi(r[0].c_str()));
  if (existing.ready()) {
    std::set<int> previous, keepers;
    auto prior = GetDB()->Query("SELECT player_id FROM ufg_roster_previous WHERE team_id=" +
                                std::to_string(id));
    for (const auto& r : prior->data)
      previous.insert(std::atoi(r[0].c_str()));
    auto goalies = GetDB()->Query("SELECT id FROM players WHERE role='GK'");
    for (const auto& r : goalies->data)
      keepers.insert(std::atoi(r[0].c_str()));
    std::set<int> factoryAgents;
    for (const auto& c : DonorCatalog())
      if (c.sourceID.rfind("CUSTOM_", 0) == 0 && c.clubCode.empty())
        factoryAgents.insert(c.databaseID);
    if (!personalStore.RefreshBase(id, ids, previous, keepers, factoryAgents))
      return existing;
    return personalStore.Read(id);
  }
  auto saved = SavedOrder(id);
  for (size_t i = 0; i < saved.size() && i < ids.size(); i++) {
    auto it = std::find(ids.begin() + i, ids.end(), saved[i]);
    if (it != ids.end())
      std::iter_swap(ids.begin() + i, it);
  }
  long long balance = 10000000;
  auto& careerDatabase = CareerDatabase::GetInstance();
  auto* career = careerDatabase.GetActiveSave();
  // Read an existing matching career without changing the active save or fixture.
  CareerSave importedCareer;
  std::string importStamp;
  if (!career || career->club.clubID != id) {
    careerDatabase.Initialize("user/career");
    for (int slot : {-1, 0, 1, 2, 3}) {
      CareerPersistence::CareerSaveSummary summary;
      CareerSave loaded;
      std::vector<TransferBid> bids;
      if (careerDatabase.GetSlotSummary(slot, summary) && summary.isValid &&
          summary.timestamp >= importStamp &&
          CareerPersistence::Load(loaded, bids, careerDatabase.GetSlotPath(slot)) &&
          loaded.club.clubID == id) {
        importedCareer = std::move(loaded);
        importStamp = summary.timestamp;
        career = &importedCareer;
      }
    }
  }
  if (career && career->club.clubID == id) {
    auto imported = DonorMatchRoster(*career);
    if (imported.size() >= 11 && imported.size() <= 40) {
      ids = imported;
      balance = career->transferBudget;
    }
  }
  if (std::getenv("UFG_ROOM_DEBUG")) {
    std::printf("[room-debug] PersonalClub %d: base ids %zu career %d\n", id, ids.size(), career ? career->club.clubID : -1);
    std::fflush(stdout);
  }
  if (!personalStore.Ensure(id, ids, balance))
    return empty;
  return personalStore.Read(id);
}
void ExportPersonalClub(int id) {
  auto profile = PersonalClub(id);
  room::Roster r;
  r.team = id;
  r.ids = profile.roster;
  for (int player : r.ids) {
    auto* c = FindDonorCard(player);
    r.sources.push_back(c ? c->sourceID : "");
  }
  if (std::getenv("UFG_ROOM_DEBUG")) {
    std::set<int> unique(r.ids.begin(), r.ids.end());
    std::printf("[room-debug] export team %d: profile team %d ready %d roster %zu unique %zu sources %zu valid %d\n", id,
                profile.team, int(profile.ready()), r.ids.size(), unique.size(), r.sources.size(), int(r.valid()));
    std::fflush(stdout);
  }
  room::SetLocalRoster(std::move(r));
}
bool KeeperSlot(int player, int slot) {
  if (slot >= 11)
    return true;
  auto q = GetDB()->Query("select role from players where id=" + std::to_string(player));
  return !q->data.empty() && ((slot == 0) == (q->data[0][0].find("GK") != std::string::npos));
}
void LeaveRoom() {
  const bool notify = room::role.load() != 0;
  room::Close();
  if (notify)
    room::Send(room::Leave);
  roomOpen = false;
  matchSquadOpen = false;
  marketOpen = false;
  matchTransition = 0;
  competitionMatch = 0;
  if (auto* remote = TouchGamepad::GetRemote())
    remote->Reset();
  GetMenuTask()->SetMenuAction(e_MenuAction_Menu);
  ++epoch;
}
void StartRoom(Gui2Page* page) {
  if (!page || !room::connected || room::lost || !room::homeRoster.valid() ||
      !room::awayRoster.valid())
    return;
  room::inMatch = true;
  room::localLoaded = false;
  room::peerReady = false;
  roomOpen = false;
  competitionScreen = 0;
  competitionMatch = 0;
  forfeitConfirm = false;
  CareerDatabase::GetInstance().ClearPendingFixture();
  LeagueClearPendingFixture();
  mobileTeamSide = room::Guest() ? 1 : 0;
  std::vector<SideSelection> setup;
  for (size_t i = 0; i < GetControllers().size(); i++) {
    SideSelection v;
    v.controllerID = i;
    v.side = 0;
    if (GetControllers()[i] == TouchGamepad::GetInstance())
      v.side = room::Guest() ? 1 : -1;
    if (room::Host() && GetControllers()[i] == TouchGamepad::GetRemote())
      v.side = 1;
    setup.push_back(v);
  }
  GetMenuTask()->SetControllerSetup(setup);
  GetMenuTask()->SetTeamIDs(std::to_string(room::homeRoster.team),
                            std::to_string(room::awayRoster.team));
  AssignMatchKits(room::homeRoster.team, room::awayRoster.team);
  GetConfiguration()->Set("match_weather", std::string("auto"));
  GetConfiguration()->Set("match_lighting", std::string("auto"));
  GetConfiguration()->SetBool("career_resume_hub", false);
  GetConfiguration()->SetBool("league_resume_hub", false);
  GetConfiguration()->Set("match_duration_minutes", float(room::durationMinutes));
  GetConfiguration()->Set("match_difficulty", .5f);
  GetConfiguration()->SetBool("mobile_knockout_match", false);
  GetConfiguration()->Set("mobile_match_importance", 0);
  worldFrames = 0;
  renderError = 0;
  page->CreatePage(e_PageID_LoadingMatch);
}
room::Bytes RoomStartBytes() {
  room::Writer w;
  auto h = room::EncodeRoster(room::homeRoster), a = room::EncodeRoster(room::awayRoster);
  w.u32(room::durationMinutes);
  w.u32(h.size());
  w.data.insert(w.data.end(), h.begin(), h.end());
  w.u32(a.size());
  w.data.insert(w.data.end(), a.begin(), a.end());
  return w.data;
}
bool ReadRoomStart(const room::Bytes& b) {
  room::Reader r{b};
  int minutes = r.u32();
  auto read = [&](room::Roster& p) {
    size_t n = r.u32();
    if (n > 4096 || r.p + n > b.size())
      return false;
    room::Bytes part(b.begin() + r.p, b.begin() + r.p + n);
    r.p += n;
    return room::DecodeRoster(part, p) && room::NormalizeRoster(p);
  };
  room::Roster h, a;
  if (minutes < 5 || minutes > 20 || !read(h) || !read(a) || !r.done())
    return false;
  // The guest must see exactly the club/XI it offered, not a replacement roster.
  if (a.team != room::localRoster.team || a.ids != room::localRoster.ids)
    return false;
  room::homeRoster = std::move(h);
  room::awayRoster = std::move(a);
  room::durationMinutes = minutes;
  return true;
}
void RoomEvents(Gui2Page* page) {
  for (auto& e : room::DrainEvents()) {
    if (e.type == room::Status && roomOpen) {
      room::statusText = e.text;
      ++epoch;
      continue;
    }
    if (e.type == room::Addresses && roomOpen) {
      room::addressText = e.text;
      ++epoch;
      continue;
    }
    if (!room::role.load())
      continue;
    if (e.type == room::BeginEvent) {
      if (e.bytes.size() == 1 && (e.bytes[0] == 1 || e.bytes[0] == 2)) {
        room::Begin(e.bytes[0], false);
        ++epoch;
      }
      continue;
    }
    if (e.type == room::Peer) {
      room::Roster r;
      if (!room::DecodeRoster(e.bytes, r) || !room::NormalizeRoster(r)) {
        room::lost = true;
        room::connected = false;
        room::statusText = "Tarkib mos emas. Ikkala telefonda bir xil versiya kerak.";
      } else {
        room::peerRoster = std::move(r);
        room::connected = true;
        room::statusText = "Do'stingiz ulandi. Mezbon o'yinni boshlashi mumkin.";
      }
      ++epoch;
    } else if (e.type == room::Lost) {
      room::statusText = e.text;
      room::lost = true;
      room::connected = false;
      ++epoch;
    } else if (e.type == room::Status) {
      room::statusText = e.text;
      ++epoch;
    } else if (e.type == room::Addresses) {
      room::addressText = e.text;
      ++epoch;
    } else if (e.type == room::Start && room::Guest() && !room::inMatch) {
      if (ReadRoomStart(e.bytes))
        StartRoom(page);
      else {
        room::lost = true;
        room::statusText = "Xona tarkibini yuklab bo'lmadi";
        ++epoch;
      }
    } else if (e.type == room::Action && room::Host()) {
      std::string id(e.bytes.begin(), e.bytes.end());
      if (room::AllowAction(id))
        Command(-1, id, "");
    } else if (e.type == room::Leave) {
      LeaveRoom();
      break;
    }
  }
}
// UFG_ROOM_CLUB_END
int PreviewRating(const std::vector<std::string>& player) {
  if (player.size() < 7)
    return 1;
  static const char* stats[] = {"physical_balance",
                                "physical_reaction",
                                "physical_acceleration",
                                "physical_velocity",
                                "physical_stamina",
                                "physical_agility",
                                "physical_shotpower",
                                "technical_standingtackle",
                                "technical_slidingtackle",
                                "technical_ballcontrol",
                                "technical_dribble",
                                "technical_shortpass",
                                "technical_highpass",
                                "technical_header",
                                "technical_shot",
                                "technical_volley",
                                "mental_calmness",
                                "mental_workrate",
                                "mental_resilience",
                                "mental_defensivepositioning",
                                "mental_offensivepositioning",
                                "mental_vision"};
  const int databaseID = std::atoi(player[0].c_str()), age = std::atoi(player[6].c_str());
  const float base = std::atof(player[4].c_str());
  const int conditionValue = std::abs(databaseID * 37) % 100;
  const float condition = conditionValue < 15   ? .91f
                          : conditionValue < 35 ? .96f
                          : conditionValue < 65 ? 1.f
                          : conditionValue < 85 ? 1.04f
                                                : 1.09f;
  XMLLoader loader;
  const auto profile = loader.Load(player[5]);
  float sum = 0;
  int count = 0;
  for (const char* key : stats) {
    auto found = profile.children.find(key);
    if (found == profile.children.end())
      continue;
    sum += std::clamp(CalculateStat(base, std::atof(found->second.value.c_str()), age,
                                    e_DevelopmentCurveType_Normal) *
                          condition,
                      .01f, 1.f);
    ++count;
  }
  return std::clamp(int(std::round((count ? sum / count : base) * 100)), 1, 99);
}
void InspectTeam(int id) {
  if (!HasTeam(id))
    return;
  // Querying the menu roster must not construct PlayerData or consume match RNG.
  auto query = GetDB()->Query(
      "select id,firstname,lastname,role,base_stat,profile_xml,age from players where team_id=" +
      std::to_string(id) + " or nationalteam_id=" + std::to_string(id) +
      " order by formationorder,id");
  auto players = query->data;
  auto saved = SavedOrder(id);
  // UFG_ROOM_INSPECT_BEGIN
  auto personal = PersonalClub(id);
  if (personal.ready()) {
    players.clear();
    for (int player : personal.roster) {
      auto q = GetDB()->Query(
          "select id,firstname,lastname,role,base_stat,profile_xml,age from players where id=" +
          std::to_string(player));
      if (!q->data.empty())
        players.push_back(q->data[0]);
    }
    saved = personal.roster;
  }
  // UFG_ROOM_INSPECT_END
  for (size_t i = 0; i < saved.size() && i < players.size(); ++i) {
    auto it = std::find_if(players.begin() + i, players.end(),
                           [&](const auto& p) { return std::atoi(p[0].c_str()) == saved[i]; });
    if (it != players.end())
      std::iter_swap(players.begin() + i, it);
  }
  auto team =
      GetDB()->Query("select tactics_xml,formation_xml from teams where id=" + std::to_string(id));
  std::map<std::string, float> tactics;
  Vector3 positions[11];
  std::string slotRoles[11] = {"GK", "RB", "CB", "CB", "LB", "DM", "CM", "AM", "RM", "CF", "LM"};
  for (int i = 0; i < 11; ++i)
    positions[i] = Vector3(i == 0  ? -.92f
                           : i < 5 ? -.5f
                           : i < 9 ? 0
                                   : .6f,
                           i == 0 ? 0 : ((i - 1) % 4 - 1.5f) * .4f, 0);
  if (!team->data.empty() && team->data[0].size() >= 2) {
    XMLLoader loader;
    const auto tree = loader.Load(team->data[0][0]);
    for (const auto& e : tree.children)
      tactics[e.first] = std::atof(e.second.value.c_str());
    const auto formation = loader.Load(team->data[0][1]);
    for (int i = 0; i < 11; i++) {
      auto p = formation.children.find("p" + std::to_string(i + 1));
      if (p != formation.children.end()) {
        auto v = p->second.children.find("position");
        if (v != p->second.children.end())
          positions[i] = GetVectorFromString(v->second.value);
        auto role = p->second.children.find("role");
        if (role != p->second.children.end())
          slotRoles[i] = role->second.value;
      }
    }
  }
  std::ostringstream out;
  out << ",\"clubID\":" << id << ",\"liveLineup\":false,\"roster\":[";
  bool first = true;
  int slot = 0;
  for (const auto& p : players) {
    if (p.size() < 5)
      continue;
    if (!first)
      out << ',';
    first = false;
    Vector3 pos = slot < 11 ? positions[slot] : Vector3(0);
    const auto* card = FindDonorCard(std::atoi(p[0].c_str()));
    out << "{\"id\":" << p[0] << ",\"slot\":" << slot << ",\"name\":" << Q(p[1] + " " + p[2])
        << ",\"role\":" << Q(card ? card->role : p[3])
        << ",\"slotRole\":" << Q(slot < 11 ? slotRoles[slot] : "") << ",\"age\":" << p[6]
        << ",\"avatar\":" << Q(card ? card->avatar : DonorAvatarFor(p[1] + " " + p[2]))
        << ",\"rating\":" << (card ? card->rating : PreviewRating(p))
        << ",\"x\":" << (.5f - pos.coords[1] * .42f) << ",\"y\":" << (.5f - pos.coords[0] * .43f)
        << ",\"energy\":1,\"active\":" << (slot < 11 ? "true" : "false");
    if (card)
      CardMetadata(out, *card, true, id);
    out << '}';
    ++slot;
  }
  out << "],\"tactics\":[";
  first = true;
  for (const auto* key : {"counter_attack", "support_distance", "team_pressure"})
    if (!tactics.count(key))
      tactics[key] = .5f;
  for (const auto& property : tactics) {
    if (!first)
      out << ',';
    first = false;
    out << "{\"id\":" << Q(property.first) << ",\"value\":" << std::clamp(property.second, 0.f, 1.f)
        << '}';
  }
  out << ']';
  inspectedData = out.str();
  inspectedTeam = id;
  ++epoch;
}
std::string LiveRoster(Match* match, int side) {
  Team* team = match->GetTeam(side);
  std::ostringstream out;
  out << ",\"clubID\":" << team->GetTeamData()->GetDatabaseID()
      << ",\"liveLineup\":true,\"substitutions\":" << team->GetMobileSubstitutions()
      << ",\"roster\":[";
  bool first = true;
  int slot = 0;
  for (const auto& p : team->GetAllPlayers()) {
    if (!first)
      out << ',';
    first = false;
    auto* data = p->GetPlayerData();
    const auto* card = FindDonorCard(data->GetDatabaseID());
    Vector3 pos = slot < 11 ? team->GetFormationEntry(p->GetID()).position : Vector3(0);
    const std::string role =
        p->IsActive() ? GetRoleName(team->GetFormationEntry(p->GetID()).role) : data->GetRoleName();
    out << "{\"id\":" << data->GetDatabaseID() << ",\"slot\":" << slot
        << ",\"name\":" << Q(data->GetFirstName() + " " + data->GetLastName())
        << ",\"role\":" << Q(card ? card->role : data->GetRoleName())
        << ",\"slotRole\":" << Q(slot < 11 ? role : "") << ",\"age\":" << (card ? card->age : 0)
        << ",\"avatar\":"
        << Q(card ? card->avatar : DonorAvatarFor(data->GetFirstName() + " " + data->GetLastName()))
        << ",\"rating\":"
        << (card ? card->rating : std::clamp(int(std::round(p->GetAverageStat() * 100)), 1, 99))
        << ",\"x\":" << (.5f - pos.coords[1] * .42f) << ",\"y\":" << (.5f - pos.coords[0] * .43f)
        << ",\"energy\":" << p->GetFatigueFactorInv()
        << ",\"active\":" << (p->IsActive() ? "true" : "false")
        << ",\"blocked\":" << (team->MobilePlayerRetired(data->GetDatabaseID()) ? "true" : "false");
    if (card)
      CardMetadata(out, *card, true, team->GetTeamData()->GetDatabaseID());
    out << '}';
    ++slot;
  }
  out << ']';
  return out.str();
}
std::string IntroRoster(Match* match, int side) {
  Team* team = match->GetTeam(side);
  std::ostringstream out;
  out << '[';
  bool first = true;
  int slot = 0;
  for (const auto& p : team->GetAllPlayers()) {
    if (!p->IsActive())
      continue;
    if (slot >= 11)
      break;
    auto* data = p->GetPlayerData();
    const auto& formation = team->GetFormationEntry(p->GetID());
    const auto* card = FindDonorCard(data->GetDatabaseID());
    if (!first)
      out << ',';
    first = false;
    out << "{\"id\":" << data->GetDatabaseID() << ",\"slot\":" << slot++
        << ",\"name\":" << Q(data->GetFirstName() + " " + data->GetLastName())
        << ",\"role\":" << Q(card ? card->role : data->GetRoleName())
        << ",\"slotRole\":" << Q(GetRoleName(formation.role)) << ",\"avatar\":"
        << Q(card ? card->avatar : DonorAvatarFor(data->GetFirstName() + " " + data->GetLastName()))
        << ",\"rating\":"
        << (card ? card->rating : std::clamp(int(std::round(p->GetAverageStat() * 100)), 1, 99))
        << ",\"x\":" << (.5f - formation.position.coords[1] * .42f)
        << ",\"y\":" << (.5f - formation.position.coords[0] * .43f);
    if (card)
      CardMetadata(out, *card, true, team->GetTeamData()->GetDatabaseID());
    out << '}';
  }
  out << ']';
  return out.str();
}
std::vector<DonorCard> MarketCards() {
  auto result = DonorCatalog();
  auto* save = CareerDatabase::GetInstance().GetActiveSave();
  if (save)
    for (const auto* pool : {&save->roster, &save->freeAgents})
      for (const auto& p : *pool) {
        if (p.databaseID <= 0 || std::any_of(result.begin(), result.end(), [&](const auto& c) {
              return c.databaseID == p.databaseID;
            }))
          continue;
        DonorCard c;
        c.ratingSource = "UNRATED";
        c.databaseID = p.databaseID;
        c.sourceID = "NATIVE_" + std::to_string(p.databaseID);
        c.name = p.name;
        c.role = p.position;
        c.age = p.age;
        c.rating = p.ovr;
        c.price = std::max(50000LL, p.value);
        c.model = DonorModelFor(p.name);
        c.avatar = DonorAvatarFor(p.name);
        c.stats.fill(p.ovr);
        result.push_back(c);
      }
  // UFG_ROOM_MARKET_CARDS_BEGIN
  if (marketOpen) {
    auto profile = PersonalClub(personalTeam);
    for (int id : profile.roster) {
      if (std::any_of(result.begin(), result.end(),
                      [&](const auto& c) { return c.databaseID == id; }))
        continue;
      auto q =
          GetDB()->Query("select firstname,lastname,role,age,base_stat from players where id=" +
                         std::to_string(id));
      if (q->data.empty())
        continue;
      auto p = q->data[0];
      DonorCard c;
      c.ratingSource = "UNRATED";
      c.databaseID = id;
      c.name = p[0] + " " + p[1];
      c.role = p[2];
      c.age = std::atoi(p[3].c_str());
      c.rating = std::clamp(int(std::round(std::atof(p[4].c_str()) * 100)), 1, 99);
      c.price = std::max(50000LL, static_cast<long long>(c.rating) * c.rating * 350);
      c.avatar = DonorAvatarFor(c.name);
      c.stats.fill(c.rating);
      result.push_back(c);
    }
  }
  // UFG_ROOM_MARKET_CARDS_END
  return result;
}
void BuildMarketSnapshot(std::ostringstream& out) {
  out << ",\"marketClubs\":[";
  bool firstClub = true;
  for (const auto& t : marketTeams) {
    if (IsNationalTeam(t))
      continue;  // national teams are not transfer-market clubs
    if (!firstClub)
      out << ',';
    firstClub = false;
    out << "{\"id\":" << t.id << ",\"code\":" << Q(t.code) << ",\"name\":" << Q(t.name)
        << ",\"short\":" << Q(t.shortName) << ",\"logo\":" << Q(t.logo)
        << ",\"league\":" << Q(t.league) << ",\"leagueID\":" << t.leagueID
        << ",\"colour1\":" << t.colour1 << ",\"colour2\":" << t.colour2
        << ",\"rating\":" << int(std::lround(t.strength * 100))
        << ",\"playable\":" << (HasTeam(t.id) ? "true" : "false") << '}';
  }
  out << ']';
  // UFG_ROOM_MARKET_BEGIN
  if (marketOpen) {
    auto p = PersonalClub(personalTeam);
    auto released = personalStore.Released(personalTeam);
    auto* t = FindTeam(personalTeam);
    out << ",\"transferBudget\":" << p.balance
        << ",\"wageBudget\":0,\"marketClub\":" << Q(t ? t->name : "")
        << ",\"marketActive\":" << (p.ready() ? "true" : "false") << ",\"market\":[";
    bool first = true;
    for (const auto& c : MarketCards()) {
      auto it = std::find(p.roster.begin(), p.roster.end(), c.databaseID);
      bool owned = it != p.roster.end();
      int slot = owned && it - p.roster.begin() < 11 ? int(it - p.roster.begin()) : -1;
      bool canBuy = p.ready() && !owned && p.roster.size() < club::MaxSquad;
      if (!first)
        out << ',';
      first = false;
      out << "{\"id\":" << c.databaseID << ",\"sourceID\":" << Q(c.sourceID)
          << ",\"name\":" << Q(c.name) << ",\"role\":" << Q(c.role) << ",\"age\":" << c.age
          << ",\"rating\":" << c.rating << ",\"price\":" << c.price << ",\"avatar\":" << Q(c.avatar)
          << ",\"model\":" << Q(c.model) << ",\"owned\":" << (owned ? "true" : "false")
          << ",\"slot\":" << slot << ",\"canBuy\":" << (canBuy ? "true" : "false") << ",\"reason\":"
          << Q(owned                   ? "Futbolchi klubda"
               : p.roster.size() >= club::MaxSquad ? "Состав полный (50): продайте игрока"
               : p.balance < c.price   ? "Mablag' yetmasa, klub qarzga kiradi"
                                       : "")
          << ",\"stats\":[";
      for (int i = 0; i < 9; i++) {
        if (i)
          out << ',';
        out << c.stats[i];
      }
      out << ']';
      CardMetadata(out, c, owned, personalTeam, released.count(c.databaseID) != 0);
      out << '}';
    }
    out << ']';
    return;
  }
  // UFG_ROOM_MARKET_END
  auto* save = CareerDatabase::GetInstance().GetActiveSave();
  out << ",\"transferBudget\":" << (save ? save->transferBudget : 0)
      << ",\"wageBudget\":" << (save ? save->wageBudget : 0)
      << ",\"marketClub\":" << Q(save ? save->club.clubName : "")
      << ",\"marketActive\":" << (save && CanManageClub(*save) ? "true" : "false")
      << ",\"market\":[";
  bool first = true;
  for (const auto& c : MarketCards()) {
    bool owned = false;
    int starter = -1;
    if (save)
      for (const auto& p : save->roster)
        if (p.databaseID == c.databaseID) {
          owned = true;
          if (save->squad.startingXIPlayerIDs.empty()) {
            int index = int(&p - save->roster.data());
            if (index < 11)
              starter = index;
          } else {
            auto it = std::find(save->squad.startingXIPlayerIDs.begin(),
                                save->squad.startingXIPlayerIDs.end(), p.playerID);
            if (it != save->squad.startingXIPlayerIDs.end())
              starter = int(it - save->squad.startingXIPlayerIDs.begin());
          }
        }
    std::string error =
        save ? ValidateDonorTrade(*save, c, false) : "Avval karyera yarating yoki davom ettiring.";
    if (!first)
      out << ',';
    first = false;
    out << "{\"id\":" << c.databaseID << ",\"sourceID\":" << Q(c.sourceID)
        << ",\"name\":" << Q(c.name) << ",\"role\":" << Q(c.role) << ",\"age\":" << c.age
        << ",\"rating\":" << c.rating << ",\"price\":" << c.price << ",\"avatar\":" << Q(c.avatar)
        << ",\"model\":" << Q(c.model) << ",\"owned\":" << (owned ? "true" : "false")
        << ",\"slot\":" << starter << ",\"canBuy\":" << (error.empty() ? "true" : "false")
        << ",\"reason\":" << Q(error) << ",\"stats\":[";
    for (int i = 0; i < 9; i++) {
      if (i)
        out << ',';
      out << c.stats[i];
    }
    out << ']';
    bool released =
        save && std::any_of(save->freeAgents.begin(), save->freeAgents.end(),
                            [&](const auto& p) { return p.databaseID == c.databaseID; });
    CardMetadata(out, c, owned, save ? save->club.clubID : 0, released);
    out << '}';
  }
  out << ']';
}
void MarketSnapshot(std::ostringstream& out) {
  static int cachedEpoch = -1, cachedTeam = -1;
  static bool cachedPersonal = false;
  static const CareerSave* cachedSave = nullptr;
  static std::string cached;
  const auto* save = CareerDatabase::GetInstance().GetActiveSave();
  if (cachedEpoch != epoch || cachedTeam != personalTeam || cachedPersonal != marketOpen ||
      cachedSave != save) {
    std::ostringstream built;
    BuildMarketSnapshot(built);
    cached = built.str();
    cachedEpoch = epoch;
    cachedTeam = personalTeam;
    cachedPersonal = marketOpen;
    cachedSave = save;
  }
  out << cached;
}
Gui2View* Find(Gui2View* parent, const std::string& id) {
  if (!parent)
    return nullptr;
  if (parent->GetName() == id)
    return parent;
  for (auto* child : parent->GetChildren())
    if (auto* found = Find(child, id))
      return found;
  return nullptr;
}
bool Exclude(const std::string& id) {
  return id.find("keyboard") != std::string::npos || id.find("gamepad") != std::string::npos ||
         id.find("controller") != std::string::npos || id.find("hint") != std::string::npos ||
         id.find("betasign") != std::string::npos || id == "button_controls" ||
         id == "button_graphics";
}
std::string Title(int id) {
  switch (id) {
    case e_PageID_MainMenu:
    case e_PageID_Intro:
      return "Bosh sahifa";
    case e_PageID_TeamSelect:
    case e_PageID_ControllerSelect:
      return "Jamoalarni tanlang";
    case e_PageID_Settings:
      return "Sozlamalar";
    case e_PageID_Audio:
      return "Ovoz";
    case e_PageID_Graphics:
      return "Grafika";
    case e_PageID_VisualOptions:
      return "Libos va yoritish";
    case e_PageID_Gameplay:
      return "O'yin sozlamalari";
    case e_PageID_Language:
      return "Til";
    case e_PageID_CareerMenu:
    case e_PageID_CareerNewGame:
      return "Karyera";
    case e_PageID_CareerHub:
    case e_PageID_OwnerHub:
      return "Klub markazi";
    case e_PageID_Ingame:
      return "PAUZA";
    case e_PageID_League_Start:
    case e_PageID_League:
      return "Liga";
    case e_PageID_MatchOptions:
      return "Uchrashuv sozlamalari";
    case e_PageID_PreQuit:
      return "Uchrashuvni tugatish";
    case e_PageID_GameOver:
      return "Uchrashuv natijasi";
    case e_PageID_Replay:
      return "Takroriy lavha";
    case e_PageID_Camera:
      return "Kamera";
    case e_PageID_GamePlan:
      return "Jamoa rejasi";
    case e_PageID_Credits:
      return "UFG haqida";
    case e_PageID_League_Start_Load:
      return "Musobaqani yuklash";
    case e_PageID_League_Start_New:
      return "Yangi musobaqa";
    case e_PageID_League_Forward:
      return "Klub markazi";
    case e_PageID_League_Inbox:
      return "Xabarlar";
    case e_PageID_League_Team:
    case e_PageID_League_Team_Setup:
      return "Jamoa";
    case e_PageID_League_Team_Formation:
      return "Joylashuv";
    case e_PageID_League_Team_PlayerSelection:
      return "Tarkib";
    case e_PageID_League_Team_Tactics:
      return "Taktika";
    case e_PageID_League_Team_PlayerOverview:
      return "Futbolchilar";
    case e_PageID_League_Team_PlayerDevelopment:
      return "Rivojlanish";
    case e_PageID_League_Calendar:
      return "Taqvim";
    case e_PageID_League_Standings:
    case e_PageID_League_Standings_League_Table:
      return "Turnir jadvali";
    case e_PageID_League_Standings_League_Stats:
      return "Statistika";
    case e_PageID_League_Management:
      return "Klub boshqaruvi";
    case e_PageID_League_Management_Contracts:
      return "Shartnomalar";
    case e_PageID_League_Management_Transfers:
    case e_PageID_CareerTransferMarket:
      return "Transfer bozori";
    case e_PageID_League_System:
    case e_PageID_League_System_Settings:
      return "Sozlamalar";
    case e_PageID_League_System_Save:
    case e_PageID_CareerSave:
      return "Saqlash va yuklash";
    case e_PageID_League_PreMatch:
    case e_PageID_CareerMatchday:
      return "Uchrashuv";
    case e_PageID_League_Matchday:
      return "Tur natijalari";
    case e_PageID_MatchHistory:
      return "Uchrashuvlar tarixi";
    case e_PageID_SetPieceEditor:
      return "Standart vaziyatlar";
    case e_PageID_CareerTransferBids:
    case e_PageID_CareerTransferBidDetail:
      return "Transfer takliflari";
    case e_PageID_CareerPressConference:
      return "Matbuot anjumani";
    case e_PageID_CareerLeagueExpansion:
      return "Liga tuzilmasi";
    case e_PageID_CareerCustomLeague:
      return "Musobaqa yaratish";
    case e_PageID_CareerFreeAgency:
      return "Erkin futbolchilar";
    case e_PageID_CareerTraining:
      return "Mashg'ulot";
    case e_PageID_CareerStrategy:
      return "Taktika";
    case e_PageID_CareerYouthAcademy:
      return "Yoshlar akademiyasi";
    case e_PageID_CareerSquadRoster:
      return "Jamoa";
    case e_PageID_CareerSeason:
      return "Mavsum";
    case e_PageID_CareerStandings:
      return "Turnir jadvali";
    case e_PageID_OwnerStadium:
      return "Stadion";
    case e_PageID_OwnerFinances:
      return "Moliya";
    case e_PageID_OwnerStaff:
    case e_PageID_OwnerStaffHire:
      return "Xodimlar";
    case e_PageID_OwnerSponsors:
      return "Homiylar";
    case e_PageID_OwnerBoardRoom:
      return "Rahbariyat";
    default:
      return "UFG klub markazi";
  }
}
std::string UiText(const std::string& value) {
  static const std::map<std::string, std::string> labels = {
      {"Back", "Orqaga"},
      {"Save", "Saqlash"},
      {"Load", "Yuklash"},
      {"Apply", "Qo'llash"},
      {"Cancel", "Bekor qilish"},
      {"Confirm", "Tasdiqlash"},
      {"Default", "Asl holat"},
      {"Balanced", "Muvozanatli"},
      {"Attacking", "Hujumkor"},
      {"Defensive", "Himoyaviy"},
      {"High Pressing", "Yuqori bosim"},
      {"Possession", "To'p nazorati"},
      {"Counter Attack", "Qarshi hujum"},
      {"Pending", "Kutilmoqda"},
      {"Accepted", "Qabul qilingan"},
      {"Rejected", "Rad etilgan"},
      {"Coach", "Murabbiy"},
      {"Manager", "Menejer"},
      {"Player", "Futbolchi"},
      {"Owner", "Klub egasi"},
      {"None", "Yo'q"},
      {"Enabled", "Yoqilgan"},
      {"Disabled", "O'chirilgan"},
      {"attacking: team depth", "Hujum chuqurligi"},
      {"defending: team depth", "Himoya chuqurligi"},
      {"attacking: team width", "Hujum kengligi"},
      {"defending: team width", "Himoya kengligi"},
      {"attacking: midfield joins attack", "Yarim himoyaning hujumga qo'shilishi"},
      {"defending: midfield stays high up", "Yarim himoyaning oldinda qolishi"},
      {"attacking: forward drive", "Oldinga harakat"},
      {"defending: backward drive", "Ortga qaytish"},
      {"attacking: compactness around ball", "Hujumda to'p atrofida zichlik"},
      {"defending: compactness around ball", "Himoyada to'p atrofida zichlik"},
      {"CPU player on the ball: offensiveness", "Hujumkor dribling"},
      {"CPU player on the ball: prefer center", "Markaz orqali dribling"},
      {"Attack: Counter attack", "Qarshi hujum"},
      {"Attack: Support distance", "Yordam masofasi"},
      {"Defense: Zone pressure", "Hududiy bosim"}};
  const auto found = labels.find(value);
  return found == labels.end() ? value : found->second;
}
void Controls(Gui2View* view, std::ostringstream& out, bool& first, std::vector<std::string>& notes,
              bool logicalRow = false) {
  if (!view || (!logicalRow && !view->IsVisible()) || Exclude(view->GetName()))
    return;
  auto begin = [&](const char* type, const std::string& text) {
    if (!first)
      out << ',';
    first = false;
    out << "{\"id\":" << Q(view->GetName()) << ",\"type\":" << Q(type)
        << ",\"label\":" << Q(UiText(text));
    allowedControls.insert(view->GetName());
  };
  if (auto* button = dynamic_cast<Gui2Button*>(view)) {
    if (!button->IsActive())
      return;
    begin("button", button->GetCaption());
    out << ",\"enabled\":" << (button->IsActive() ? "true" : "false") << '}';
    return;
  }
  if (auto* slider = dynamic_cast<Gui2Slider*>(view)) {
    begin("slider", slider->GetCaption());
    out << ",\"value\":" << slider->GetValue() << '}';
    return;
  }
  if (auto* edit = dynamic_cast<Gui2EditLine*>(view)) {
    begin("edit", edit->GetMobileLabel());
    out << ",\"value\":" << Q(edit->GetText()) << '}';
    return;
  }
  if (auto* selector = dynamic_cast<Gui2IconSelector*>(view)) {
    begin("choice", selector->GetMobileCaption());
    out << ",\"selected\":" << Q(selector->GetSelectedEntryID()) << ",\"options\":[";
    bool firstOption = true;
    for (const auto& entry : selector->GetMobileEntries()) {
      if (!firstOption)
        out << ',';
      firstOption = false;
      out << "{\"id\":" << Q(entry.id) << ",\"label\":" << Q(UiText(entry.caption)) << '}';
    }
    out << "]}";
    return;
  }
  if (auto* caption = dynamic_cast<Gui2Caption*>(view)) {
    const std::string text = UiText(caption->GetCaption());
    if (!text.empty() && notes.size() < 70 &&
        std::find(notes.begin(), notes.end(), text) == notes.end())
      notes.push_back(text);
    return;
  }
  // Desktop grids hide rows outside their keyboard viewport. Canvas scrolls the entire list.
  const bool allRows = logicalRow || dynamic_cast<Gui2Grid*>(view) != nullptr;
  for (auto* child : view->GetChildren())
    Controls(child, out, first, notes, allRows);
}
// UFG_CAREER_2027_BEGIN
#include "mobile_career_bridge.inc"
// UFG_CAREER_2027_END
void Activate(Gui2View* view) {
  if (!view)
    return;
  view->SetFocus();
  WindowingEvent event;
  event.SetActivate();
  view->ProcessEvent(&event);
}
}

std::string Read() {
  std::lock_guard<std::mutex> lock(bridgeMutex);
  return snapshot;
}
// 2027.19: every club used to play the same shape (one formation_xml copied to all 300 clubs).
// Each club now has its own formation - 4-3-3, 4-2-3-1, 4-4-2, 3-5-2 or 5-3-2, stable per
// club - with its best player for every slot by role (the coach career's picker).
int ClubFormation(int clubID, const std::string& name = "") {
  // Clubs known for a shape play it (0 4-3-3, 1 4-4-2, 2 4-2-3-1, 3 3-5-2, 4 5-3-2).
  static const std::pair<const char*, int> known[] = {
      {"Real Madrid", 0},  {"Barcelona", 0},       {"Arsenal", 0},       {"Ajax", 0},
      {"PSV", 0},          {"Liverpool", 0},       {"Manchester City", 0}, {"Paris", 0},
      {"Napoli", 0},       {"Chelsea", 2},         {"Bayern", 2},        {"Dortmund", 2},
      {"Manchester United", 2}, {"Leverkusen", 3}, {"Inter", 3},         {"Juventus", 3},
      {"Atletico", 1},     {"Atlético", 1},        {"Tottenham", 2},     {"Milan", 2},
      {"Newcastle", 0},    {"Aston Villa", 2},     {"Al Nassr", 0},      {"Al Hilal", 2}};
  // Whole words only ("Inter" is not Internacional, "Arsenal" not Arsenal Tula).
  for (const auto& k : known) {
    const auto at = name.find(k.first);
    if (at == std::string::npos)
      continue;
    const auto end = at + std::strlen(k.first);
    const bool startOk = at == 0 || name[at - 1] == ' ';
    const bool endOk = end == name.size() || name[end] == ' ';
    const std::string rest = endOk && end < name.size() ? name.substr(end + 1) : "";
    // "Inter" also must not be "Inter Turku": a club word after the match is another club,
    // except the usual suffixes.
    if (std::strcmp(k.first, "Paris") == 0 && rest != "Saint-Germain")
      continue;
    if (startOk && endOk && (rest.empty() || rest == "FC" || rest == "CF" || rest == "Milan" ||
                             rest == "Munich" || rest == "Munchen" || rest == "Saint-Germain" ||
                             rest == "City" || rest == "United" || rest == "Hotspur" ||
                             rest == "Madrid" || rest == "Eindhoven" || rest == "Villa"))
      return k.second;
  }
  unsigned h = unsigned(clubID) * 2654435761u;
  h ^= h >> 15;
  const unsigned roll = h % 100;
  return roll < 30 ? 0 : roll < 60 ? 2 : roll < 78 ? 1 : roll < 90 ? 3 : 4;
}
void ApplyClubFormation(TeamData* team) {
  if (!team || trailerRun || room::Active())
    return;
  const int formation = ClubFormation(team->GetDatabaseID(), team->GetName());
  // Only the players the match already has (transfers, retirements and the market stay as
  // the club's roster says): reorder them for the formation.
  std::vector<int> ids;
  for (const auto& player : team->GetPlayerData())
    ids.push_back(player->GetDatabaseID());
  const auto squad = DatabaseSquad(ids);
  if (squad.size() != ids.size())  // never drop a player the match already has
    return;
  const auto order = squad.size() < 11 ? std::vector<int>() : LineupForFormation(squad, formation);
  if (order.size() < 11 || !team->ReplaceCareerRoster(order)) {
    Log(e_Notice, "MobileLineup", "Formation",
        std::to_string(team->GetDatabaseID()) + " keeps its shape: " +
            std::to_string(squad.size()) + " of " + std::to_string(team->GetPlayerNum()) +
            " players in the database squad");
    return;
  }
  const auto& slots = CareerFormations()[formation];
  for (int i = 0; i < 11; i++) {
    FormationEntry e;
    e.role = GetRoleFromString(slots[i].role);
    e.databasePosition = Vector3(slots[i].x, slots[i].y, 0);
    e.position = e.databasePosition * .6f + GetDefaultRolePosition(e.role) * .4f;
    team->SetFormationEntry(i, e);
  }
  static const char* names[] = {"4-3-3", "4-4-2", "4-2-3-1", "3-5-2", "5-3-2"};
  Log(e_Notice, "MobileLineup", "Formation",
      std::to_string(team->GetDatabaseID()) + " plays " + names[formation]);
}
// The trailer: the stars of the film play for the home side, for this match only (nothing is
// written to the database). Each takes the place of a man of his own line.
void ApplyTrailerSquad(TeamData* team) {
  using namespace ufg::trailer;
  const bool home = team->GetDatabaseID() == HomeTeam || team->GetDatabaseID() == FallbackHome;
  auto known = [](int id) {
    return !GetDB()->Query("select id from players where id=" + std::to_string(id))->data.empty();
  };
  std::vector<int> stars(StarIds, StarIds + StarCount), order;
  if (!known(stars[Neymar]))
    stars[Neymar] = NeymarFallback;
  for (const auto& player : team->GetPlayerData())
    if (StarOf(player->GetDatabaseID()) < 0)  // nobody plays for both sides
      order.push_back(player->GetDatabaseID());
  if (home) {
    const e_PlayerRole roles[StarCount] = {e_PlayerRole_DM, e_PlayerRole_LM, e_PlayerRole_RM,
                                           e_PlayerRole_AM, e_PlayerRole_CF};
    std::vector<bool> taken(11, false);
    for (int star = StarCount - 1; star >= 0; star--) {
      if (!known(stars[star]) || order.size() < 11)
        continue;
      int place = -1;
      for (int pass = 0; pass < 2 && place < 0; pass++)
        for (int i = 10; i > 0 && place < 0; i--) {  // the front men are the last in the order
          const auto role = team->GetFormationEntry(i).role;
          if (!taken[i] && role != e_PlayerRole_GK && (pass || role == roles[star]))
            place = i;
        }
      if (place < 0)
        continue;
      taken[place] = true;
      order.push_back(order[place]);
      order[place] = stars[star];
    }
  }
  if (!team->ReplaceCareerRoster(order))
    Log(e_Warning, "MobileLineup", "Trailer", "the squad of the film could not be put together");
}
void ApplyMobileLineup(TeamData* team) {
  if (team && GetConfiguration()->GetBool("mobile_trailer", false)) {
    ApplyTrailerSquad(team);
    return;
  }
  // UFG_ROOM_LINEUP_BEGIN
  const int user = GetConfiguration()->GetInt("mobile_custom_lineup_team", 0);
  // UFG 2027 coach career: his formation, tactics and best XI for his club only.
  if (GetConfiguration()->GetBool("mobile_career_coach_lineup", false) && user &&
      team->GetDatabaseID() == user) {
    GetConfiguration()->SetBool("mobile_career_coach_lineup", false);
    GetConfiguration()->SetBool("mobile_custom_lineup_match", false);
    ApplyCareerCoach(team, careerStore.Read());
    return;
  }
  // 2027.61: his opponent plays its own football (touchline.rival).
  if (careerMatch && careerLiveMode == career::kCoach && touchline.active &&
      team->GetDatabaseID() == touchline.rival.club) {
    ApplyClubFormation(team);
    ApplyCareerRival(team);
    return;
  }
  if (GetConfiguration()->GetBool("mobile_custom_lineup_match", false) &&
      (!user || team->GetDatabaseID() == user)) {
    auto profile = PersonalClub(team->GetDatabaseID());
    if (profile.ready() && team->ReplaceCareerRoster(profile.roster)) {
      GetConfiguration()->SetBool("mobile_custom_lineup_match", false);
      // The user's club plays its formation too, unless the user set the line-up himself or it
      // is a career match (the career player must stay in the XI).
      if (careerMatch == 0 && SavedOrder(team->GetDatabaseID()).empty())
        ApplyClubFormation(team);
      return;
    }
  }
  // UFG_ROOM_LINEUP_END
  if (!GetConfiguration()->GetBool("mobile_custom_lineup_match", false)) {
    ApplyClubFormation(team);
    return;
  }
  int owner = GetConfiguration()->GetInt("mobile_custom_lineup_team", 0);
  if (owner && team->GetDatabaseID() != owner) {
    ApplyClubFormation(team);
    return;
  }
  GetConfiguration()->SetBool("mobile_custom_lineup_match", false);
  const auto ids = SavedOrder(team->GetDatabaseID());
  if (ids.empty() && careerMatch == 0) {  // no line-up of the user's own: the club's formation
    ApplyClubFormation(team);
    return;
  }
  for (size_t i = 0; i < ids.size() && i < size_t(team->GetPlayerNum()); ++i) {
    const auto& players = team->GetPlayerData();
    auto it = std::find_if(players.begin() + i, players.end(),
                           [&](const auto& p) { return p->GetDatabaseID() == ids[i]; });
    if (it != players.end() && it != players.begin() + i)
      team->SwitchPlayers(players[i]->GetDatabaseID(), ids[i]);
  }
}
void Command(int generation, const std::string& id, const std::string& value) {
  if (id.size() > 200 || value.size() > 2048)
    return;
  std::lock_guard<std::mutex> lock(bridgeMutex);
  if (actions.size() < 32)
    actions.push_back({generation, id, value});
}
void Process(Gui2WindowManager* manager) {
  std::deque<Action> batch;
  {
    std::lock_guard<std::mutex> lock(bridgeMutex);
    batch.swap(actions);
  }
  LoadTeams();
  auto* currentPage = Page(manager);
  Observe(currentPage);
  int currentID = PageID(currentPage);
  RoomEvents(currentPage);
  auto* activeMatch = GetGameTask()->GetMatch();
  if (activeMatch)
    activeMatch->SetMobileBreakCamera(activeMatch->GetPause() && currentID != e_PageID_Replay &&
                                      !(matchTransition == 1 && transitionCommitted));
  if (activeMatch)
    activeMatch->SetMobileBreakPresentation(
        currentID == e_PageID_GameOver                                                       ? 2
        : currentID == e_PageID_MatchPhase && !(matchTransition == 1 && transitionCommitted) ? 1
                                                                                             : 0);
  if (activeMatch && currentID == e_PageID_GameOver && competitionMatch &&
      !competitionResultSaved && SDL_GetTicks() - lastResultAttempt >= 1000) {
    lastResultAttempt = SDL_GetTicks();
    competitionResultSaved =
        tournamentStore.Finish(activeMatch->GetScore(0), activeMatch->GetScore(1),
                               MatchStatistics(activeMatch), forfeitResult);
    notice = competitionResultSaved
                 ? ""
                 : ("Не удалось сохранить результат: " + tournamentStore.Error());
    ++epoch;
  }
  CareerLive(activeMatch, currentID);
  CareerResult(activeMatch, currentID);
  // 2027.55: every finished match counts for the player's points.
  if (!activeMatch)
    matchEvent.begun = false;
  else if (!matchEvent.begun && currentID == e_PageID_Game)
    BeginMatchEvent(activeMatch);
  if (activeMatch && currentID == e_PageID_GameOver && matchEvent.begun && matchEvent.counts &&
      matchEvent.points < 0 && (!competitionMatch || competitionResultSaved)) {
    static Uint32 lastAward = 0;
    if (!lastAward || SDL_GetTicks() - lastAward > 1000) {
      lastAward = SDL_GetTicks();
      const int side = mobileTeamSide == 1 ? 1 : 0;
      SettleMatchEvent(activeMatch->GetScore(side), activeMatch->GetScore(1 - side), forfeitResult);
    }
  }
  if (!activeMatch && currentID != e_PageID_LoadingMatch && currentID >= 0)
    trailerRun = false;
  // A trailer left through the pause menu also returns to the menu by itself (under black).
  if (trailerRun && activeMatch && currentID == e_PageID_GameOver && !matchTransition) {
    matchTransition = 2;
    transitionStarted = SDL_GetTicks();
    transitionCommitted = false;
    ++epoch;
  }
  // 2027.31 check on the PC preview: UFG_END_MATCH_AFTER=<s> ends a match that long after it
  // starts (the result screen without playing 5 minutes), through the same path as the trailer.
  {
    static const char* endAfter = std::getenv("UFG_END_MATCH_AFTER");
    static Uint32 playingSince = 0;
    if (!endAfter || !activeMatch || currentID != e_PageID_Game)
      playingSince = 0;
    else if (!playingSince)
      playingSince = SDL_GetTicks();
    else if (currentPage && SDL_GetTicks() - playingSince > Uint32(std::atoi(endAfter)) * 1000u) {
      playingSince = 0;
      // UFG_END_MATCH_SCORE="2:0" also sets the result (tournament table checks).
      int home = 0, away = 0;
      if (const char* score = std::getenv("UFG_END_MATCH_SCORE"))
        if (std::sscanf(score, "%d:%d", &home, &away) == 2) {
          activeMatch->GetMatchData()->SetGoalCount(0, home);
          activeMatch->GetMatchData()->SetGoalCount(1, away);
        }
      activeMatch->GameOver();
      currentPage->CreatePage(e_PageID_GameOver);
      ++epoch;
    }
  }
  {
    // 2027.53 check on the PC preview: UFG_PAUSE_AT_FINAL=<h:a> sets the score and opens the pause
    // menu right after the final whistle, before the result screen (leaving then keeps the result).
    static const char* pauseAtFinal = std::getenv("UFG_PAUSE_AT_FINAL");
    static bool pausedAtFinal = false;
    if (pauseAtFinal && !pausedAtFinal && activeMatch && currentPage &&
        currentID == e_PageID_Game && activeMatch->GetReferee() &&
        activeMatch->GetReferee()->IsResultFinal()) {
      pausedAtFinal = true;
      int home = 0, away = 0;
      std::sscanf(pauseAtFinal, "%d:%d", &home, &away);
      activeMatch->GetMatchData()->SetGoalCount(0, home);
      activeMatch->GetMatchData()->SetGoalCount(1, away);
      Properties properties;
      properties.Set("teamID", mobileTeamSide);
      currentPage->CreatePage(e_PageID_Ingame, properties);
    }
  }
  if (activeMatch && activeMatch->IsTrailer() && activeMatch->TrailerFinished() &&
      currentID == e_PageID_Game && !matchTransition && currentPage) {
    activeMatch->GameOver();
    currentPage->CreatePage(e_PageID_GameOver);
    matchTransition = 2;
    transitionStarted = SDL_GetTicks();
    transitionCommitted = false;
    ++epoch;
  }
  filmShown = activeMatch && currentID == e_PageID_Game && !matchTransition;
  if (!trailerRun)
    filmRecording = false;
  if (matchTransition) {
    Uint32 elapsed = SDL_GetTicks() - transitionStarted;
    if (!transitionCommitted && elapsed >= 550) {
      transitionCommitted = true;
      if (matchTransition == 1 && currentID == e_PageID_MatchPhase) {
        Activate(Find(currentPage, "button_next"));
        if (activeMatch)
          activeMatch->SetMobileBreakCamera(false);
      } else if (matchTransition == 2 && currentID == e_PageID_GameOver) {
        if ((competitionMatch && !competitionResultSaved) || (careerMatch && !careerResultSaved)) {
          matchTransition = 0;
          notice = "Сначала необходимо сохранить результат";
        } else {
          // 2027.54: a tournament match ends where it was started - in its own table (the
          // league, the cup or the nations championship), not in the main menu.
          competitionScreen = competitionMatch ? 4 : 0;
          if (competitionMatch) {
            inspectedTeam = 0;
            marketOpen = false;
          }
          Activate(Find(currentPage, "button_gameover_ok"));
          competitionMatch = 0;
          if (careerMatch) {  // back to the career hub, not the main menu
            careerReturn = true;
            careerMatch = 0;
            careerLiveMode = 0;
          }
        }
      } else
        matchTransition = 0;
    }
    if (matchTransition && elapsed >= 1250) {
      if (matchTransition == 1 && activeMatch) {
        GetMenuTask()->ReleaseAllButtons();
        activeMatch->Pause(false);
      }
      matchTransition = 0;
      ++epoch;
    }
  }
  for (const auto& command : batch) {
    auto* page = Page(manager);
    Observe(page);
    if (std::getenv("UFG_ROOM_DEBUG")) {
      std::printf("[room-debug] command %s=%s epoch %d/%d page %d\n", command.id.c_str(), command.value.c_str(), command.epoch, int(epoch), page ? PageID(page) : -1);
      std::fflush(stdout);
    }
    if (command.id == "swipe_shot") {
      float ax = 0.f, ay = 0.5f, cv = 0.f, pw = 0.75f;
      if (std::sscanf(command.value.c_str(), "%f:%f:%f:%f", &ax, &ay, &cv, &pw) >= 4) {
        ufg::training::SubmitSwipeShot(ax, ay, cv, pw);
      }
      continue;
    }
    // 2027.48 live aim while the finger is down: "active:aimX:aimY:curve:power" (the wave).
    if (command.id == "shot_aim") {
      int active = 0;
      float ax = 0.f, ay = 0.3f, cv = 0.f, pw = 0.3f;
      if (std::sscanf(command.value.c_str(), "%d:%f:%f:%f:%f", &active, &ax, &ay, &cv, &pw) == 5)
        ufg::training::SetLiveAim(active != 0, ax, ay, cv, pw);
      continue;
    }
    if (command.id == "training_view") {  // "Смена вида" in the set-piece drills
      ufg::training::gViewHigh.store(!ufg::training::gViewHigh.load());
      continue;
    }
    if (command.id == "training_corner_side") {  // corner drill: the other flag
      ufg::training::gCornerSide.store(-ufg::training::gCornerSide.load());
      ufg::training::gRepositionRequest.store(true);
      continue;
    }
    // 2027.47 training overlay (UFGTrainingOverlay.java): live drill controls, no page epoch.
    if (command.id == "training_place") {
      float dx = 0.f, dy = 0.f;
      if (std::sscanf(command.value.c_str(), "%f:%f", &dx, &dy) == 2)
        ufg::training::AddPlacementDrag(dx, dy);
      continue;
    }
    if (command.id == "training_place_done") {
      ufg::training::gPlacementConfirm.store(true);
      continue;
    }
    if (command.id == "training_reposition") {
      ufg::training::gRepositionRequest.store(true);
      continue;
    }
    if (command.id == "training_taker") {
      int taker = -1;
      if (std::sscanf(command.value.c_str(), "%d", &taker) == 1)
        ufg::training::gTakerId.store(taker);
      continue;
    }
    if (!page || (command.epoch != epoch && !(command.epoch == -1 && room::Host() &&
                                              room::connected && room::AllowAction(command.id))))
      continue;  // Never activate a control from a stale screen.
    const int id = PageID(page);
    if (command.id == "room_leave" || (command.id == "back" && roomOpen) ||
        (command.id == "result_continue" && room::Active())) {
      LeaveRoom();
      continue;
    }
    if (room::lost)
      continue;
    if (matchTransition)
      continue;
    auto* match = GetGameTask()->GetMatch();
    // UFG_ROOM_ACTIONS_BEGIN
    if (command.id == "room" && !match) {
      personalTeam = std::atoi(command.value.c_str());
      if (!HasTeam(personalTeam) && !teams.empty())
        personalTeam = teams.front().id;
      PersonalClub(personalTeam);
      ExportPersonalClub(personalTeam);
      roomOpen = true;
      marketOpen = false;
      inspectedTeam = 0;
      competitionScreen = 0;
      ++epoch;
      continue;
    }
    if (command.id == "room_club" && roomOpen && !room::role.load()) {
      int selected = std::atoi(command.value.c_str());
      if (HasTeam(selected)) {
        personalTeam = selected;
        ExportPersonalClub(selected);
        ++epoch;
      }
      continue;
    }
    if (command.id == "room_start" && roomOpen && room::Host() && room::connected && !match) {
      ufg::training::SetMode(ufg::training::Mode::None);
      room::homeRoster = room::localRoster;
      room::awayRoster = room::peerRoster;
      room::Send(room::Start, RoomStartBytes());
      StartRoom(page);
      continue;
    }
    if (room::Active() &&
        (command.id == "match_squad" || command.id == "button_quit" || command.id == "forfeit")) {
      notice = "Xonadan chiqish uchun Chiqish tugmasini bosing.";
      ++epoch;
      continue;
    }
    if (room::Active() && !room::AllowAction(command.id) &&
        !(command.id == "test_finish" && ufg::metrics::Enabled()))
      continue;
    // UFG_ROOM_ACTIONS_END
    if (command.id == "break_continue" && id == e_PageID_MatchPhase) {
      breakHub = true;
      ++epoch;
      continue;
    }
    if (command.id == "break_stats" && id == e_PageID_MatchPhase) {
      breakHub = false;
      ++epoch;
      continue;
    }
    if (command.id == "break_resume" && id == e_PageID_MatchPhase) {
      matchTransition = 1;
      transitionStarted = SDL_GetTicks();
      transitionCommitted = false;
      ++epoch;
      continue;
    }
    if (command.id == "result_continue" && id == e_PageID_GameOver) {
      ufg::training::SetMode(ufg::training::Mode::None);
      if ((competitionMatch && !competitionResultSaved) || (careerMatch && !careerResultSaved)) {
        notice = "Результат ещё не сохранён";
        continue;
      }
      matchTransition = 2;
      transitionStarted = SDL_GetTicks();
      transitionCommitted = false;
      ++epoch;
      continue;
    }
    if ((command.id == "forfeit" || command.id == "button_quit") && match &&
        (id == e_PageID_MatchPhase || id == e_PageID_Ingame)) {
      forfeitConfirm = true;
      ++epoch;
      continue;
    }
    if (command.id == "forfeit_cancel" && forfeitConfirm) {
      forfeitConfirm = false;
      ++epoch;
      continue;
    }
    if (command.id == "forfeit_confirm" && forfeitConfirm && match &&
        (id == e_PageID_MatchPhase || id == e_PageID_Ingame)) {
      // 2027.47: leaving a training card is not a forfeit - no 0:3, straight back to the menu.
      const bool training = ufg::training::IsTrainingActive();
      ufg::training::SetMode(ufg::training::Mode::None);
      forfeitConfirm = false;
      // 2027.53: after the final whistle there is nothing left to forfeit. Leaving in the seconds
      // before the result screen turned a won match into a 0:3 defeat - a win without points.
      const bool played = !training && match->GetReferee() && match->GetReferee()->IsResultFinal();
      forfeitResult = !training && !played;
      int own = mobileTeamSide, other = 1 - own;
      if (forfeitResult && match->GetScore(other) - match->GetScore(own) < 3) {
        match->GetMatchData()->SetGoalCount(own, 0);
        match->GetMatchData()->SetGoalCount(other, 3);
      }
      match->GameOver();
      page->CreatePage(e_PageID_GameOver);
      if (training) {
        matchTransition = 2;
        transitionStarted = SDL_GetTicks();
        transitionCommitted = false;
        ++epoch;
      }
      continue;
    }
    if (forfeitConfirm)
      continue;
    if (command.id == "broadcast_skip_goal" && id == e_PageID_Game && match) {
      match->SkipMobileGoalPresentation();
      continue;
    }
    if (command.id == "broadcast_skip" && id == e_PageID_Replay) {
      if (auto* replay = dynamic_cast<ReplayPage*>(page))
        replay->SkipBroadcast();
      continue;
    }
    const bool home = id == e_PageID_MainMenu || id == e_PageID_Intro;
    const bool market = marketOpen || id == e_PageID_CareerTransferMarket;
    if (CareerCommand(command, page, home, match))
      continue;
    if (command.id == "market" && home && !GetGameTask()->GetMatch()) {
      auto& career = CareerDatabase::GetInstance();
      career.Initialize("user/career");
      if (!career.GetActiveSave() && career.HasSaveSlot(0))
        career.LoadCareerSlot(0);
      personalTeam = std::atoi(command.value.c_str());
      if (!HasTeam(personalTeam) && !teams.empty())
        personalTeam = teams.front().id;
      PersonalClub(personalTeam);
      marketOpen = true;
      roomOpen = false;
      inspectedTeam = 0;
      notice.clear();
      ++epoch;
      continue;
    }
    if (command.id == "market_career" && market && !GetGameTask()->GetMatch()) {
      page->CreatePage(e_PageID_CareerMenu);
      continue;
    }
    if ((command.id == "market_buy" || command.id == "market_sell") && market &&
        !GetGameTask()->GetMatch()) {
      int selected = 0;
      try {
        selected = std::stoi(command.value);
      } catch (...) {
      }
      auto cards = MarketCards();
      auto c = std::find_if(cards.begin(), cards.end(),
                            [&](const auto& p) { return p.databaseID == selected; });
      if (c == cards.end())
        continue;
      bool sell = command.id == "market_sell";
      std::string error;
      int replacement = 0;
      if (sell && marketOpen) {
        // Starter sold: the strongest bench player of the same line takes the place.
        auto roster = personalStore.Read(personalTeam).roster;
        auto at = std::find(roster.begin(), roster.end(), c->databaseID);
        if (at != roster.end() && at - roster.begin() < 11) {
          const int line = ufg::PositionLine(c->role);
          int best = -1;
          for (int pass = 0; pass < 2 && replacement == 0; pass++)
            for (size_t i = 11; i < roster.size(); i++) {
              auto card = std::find_if(cards.begin(), cards.end(),
                                       [&](const auto& p) { return p.databaseID == roster[i]; });
              if (card == cards.end())
                continue;
              const int l = ufg::PositionLine(card->role);
              if (pass == 0 ? l != line : (l == 0) != (line == 0))
                continue;
              if (card->rating > best) {
                best = card->rating;
                replacement = roster[i];
              }
            }
          if (replacement == 0) {
            notice = line == 0 ? "Нельзя продать единственного вратаря."
                               : "На скамейке нет замены для этого игрока.";
            ++epoch;
            continue;
          }
        }
      }
      bool ok = marketOpen ? (sell ? personalStore.Sell(personalTeam, c->databaseID, c->price,
                                                        replacement)
                                   : personalStore.Buy(personalTeam, c->databaseID, c->price))
                           : CareerDatabase::GetInstance().TradeDonorPlayer(*c, sell, error);
      if (marketOpen && !ok)
        error = personalStore.Error();
      if (ok && !sell) {
        purchasedPlayer = selected;
        ++purchaseEvent;
      }
      notice = ok ? (sell ? c->name + " продан. +" + MoneyText(c->price) + " в бюджет."
                          : c->name + " куплен и добавлен в запас.")
                  : error;
      ++epoch;
      continue;
    }
    if (command.id == "market_starter" && market && !GetGameTask()->GetMatch()) {
      int player = 0, slot = -1;
      std::istringstream in(command.value);
      in >> player >> slot;
      bool changed = marketOpen ? (KeeperSlot(player, slot) &&
                                   personalStore.Starter(personalTeam, player, slot))
                                : CareerDatabase::GetInstance().SetMarketStarter(player, slot);
      notice =
          changed ? "Asosiy tarkib saqlandi." : "Joylashuv mos emas yoki saqlash amalga oshmadi.";
      ++epoch;
      continue;
    }
    if (command.id == "quick_match" && home && !match) {
      ufg::training::SetMode(ufg::training::Mode::None);
      competitionScreen = 0;
      inspectedTeam = 0;
      marketOpen = false;
      page->CreatePage(e_PageID_TeamSelect);
      continue;
    }
    // UFG_TRAILER_START: a CPU-vs-CPU match that the director (mobiletrailer.hpp) turns into a film.
    if (command.id == "trailer" && (id == e_PageID_Settings || home) && !match) {
      CareerDatabase::GetInstance().ClearPendingFixture();
      LeagueClearPendingFixture();
      competitionMatch = 0;
      competitionResultSaved = false;
      forfeitResult = false;
      careerMatch = 0;
      careerLiveMode = 0;
      competitionScreen = 0;
      mobileTeamSide = 0;
      std::vector<SideSelection> setup;
      for (size_t i = 0; i < GetControllers().size(); ++i) {
        SideSelection side;
        side.controllerID = static_cast<int>(i);
        side.side = 0;  // nobody plays: the director scripts the film
        setup.push_back(side);
      }
      GetMenuTask()->SetControllerSetup(setup);
      // Uzbekistan - Spain; two clubs in a database without national teams.
      int trailerHome = ufg::trailer::HomeTeam, trailerAway = ufg::trailer::AwayTeam;
      if (!HasTeam(trailerHome) || !HasTeam(trailerAway)) {
        trailerHome = ufg::trailer::FallbackHome;
        trailerAway = ufg::trailer::FallbackAway;
      }
      GetMenuTask()->SetTeamIDs(std::to_string(trailerHome), std::to_string(trailerAway));
      AssignMatchKits(trailerHome, trailerAway);
      GetConfiguration()->Set("match_duration_minutes", 10.f);
      GetConfiguration()->Set("match_weather", std::string("clear"));
      GetConfiguration()->Set("match_lighting", std::string("night"));
      GetConfiguration()->Set("match_difficulty", .5f);
      GetConfiguration()->SetBool("mobile_knockout_match", false);
      GetConfiguration()->SetBool("mobile_custom_lineup_match", false);
      GetConfiguration()->SetBool("mobile_trailer", true);
      GetConfiguration()->Set("mobile_match_importance", 0);
      trailerRun = true;
      filmFrame = -1;
      filmWritten = 0;
      filmRecording = command.value == "record";  // frame by frame: tools/film on the PC preview
      worldFrames = 0;
      renderError = 0;
      page->CreatePage(e_PageID_LoadingMatch);
      continue;
    }
    if (command.id == "sentoff_skip" && match) {
      match->SkipSentOff();
      continue;
    }
    if (command.id == "trailer_skip" && match && match->IsTrailer()) {
      match->SkipTrailer();
      continue;
    }
    if (command.id == "start" && id == e_PageID_TeamSelect && !match) {
      ufg::training::SetMode(ufg::training::Mode::None);
      MobileMatchSettings settings;
      if (!ParseMobileMatchSettings(command.value, settings) || !HasTeam(settings.home) ||
          !HasTeam(settings.away)) {
        notice = "Выберите две разные команды и настройки матча.";
        ++epoch;
        continue;
      }
      CareerDatabase::GetInstance().ClearPendingFixture();
      LeagueClearPendingFixture();
      competitionMatch = 0;
      competitionResultSaved = false;
      forfeitResult = false;
      lastResultAttempt = 0;
      competitionScreen = 0;
      mobileTeamSide = 0;
      std::vector<SideSelection> setup;
      for (size_t i = 0; i < GetControllers().size(); ++i) {
        SideSelection side;
        side.controllerID = static_cast<int>(i);
        side.side = GetControllers()[i] == TouchGamepad::GetInstance() &&
                            !std::getenv("UFG_HOST_CPU")
                        ? -1
                        : 0;
        setup.push_back(side);
      }
      GetMenuTask()->SetControllerSetup(setup);
      GetMenuTask()->SetTeamIDs(std::to_string(settings.home), std::to_string(settings.away));
      AssignMatchKits(settings.home, settings.away);
      GetConfiguration()->Set("match_duration_minutes", float(settings.minutes));
      GetConfiguration()->Set("match_weather", std::string(settings.weather == 2   ? "rain"
                                                           : settings.weather == 1 ? "clear"
                                                                                   : "auto"));
      GetConfiguration()->Set("match_lighting", std::string(settings.lighting == 2   ? "night"
                                                            : settings.lighting == 1 ? "day"
                                                                                     : "auto"));
      GetConfiguration()->Set("match_difficulty", settings.difficulty);
      GetConfiguration()->SetBool("mobile_knockout_match", false);
      GetConfiguration()->SetBool("mobile_custom_lineup_match", true);
      GetConfiguration()->Set("mobile_custom_lineup_team", settings.home);
      GetConfiguration()->Set("mobile_match_importance", NextSeriesImportance());
      GetConfiguration()->SaveFile(GetConfigFilename());
      worldFrames = 0;
      renderError = 0;
      page->CreatePage(e_PageID_LoadingMatch);
      continue;
    }
    if (command.id == "competitions" && home && !match) {
      competitionScreen = 1;
      inspectedTeam = 0;
      marketOpen = false;
      ++epoch;
      continue;
    }
    // 2027.51: the main menu opens the nations cup directly.
    const bool nationsShortcut = command.id == "nations_cup" && home && !match;
    if (nationsShortcut) {
      competitionScreen = 1;
      inspectedTeam = 0;
      marketOpen = false;
    }
    if ((command.id == "competition_type" && home && competitionScreen == 1) || nationsShortcut) {
      const std::string type = nationsShortcut ? std::string("nations") : command.value;
      if (type != "champions" && type != "league" && type != "cup" && type != "nations")
        continue;
      competitionType = type;
      competitionLeague = 0;
      bool resumed = false;
      if (tournamentStore.Open("user/competitions.sqlite")) {
        auto selected = tournamentStore.LastSelection(competitionType);
        competitionLeague = selected.league;
        if (competitionType == "nations")
          competitionLeague = kNationsLeague;
        if (selected.user)
          resumed = EnterCompetition(selected.user);
      }
      if (competitionType == "nations")
        competitionLeague = kNationsLeague;
      if (!resumed) {
        if (competitionType == "champions" || competitionType == "nations")
          PickCompetitionClub();
        else
          competitionScreen = 2;
      }
      ++epoch;
      continue;
    }
    if (command.id == "competition_change" && home && competitionScreen == 4) {
      competitionScreen = competitionType == "champions" || competitionType == "nations" ? 3 : 2;
      ++epoch;
      continue;
    }
    if (command.id == "competition_change_club" && home && competitionScreen == 4) {
      competitionScreen = 3;
      ++epoch;
      continue;
    }
    if (command.id == "competition_league" && home && competitionScreen == 2) {
      int chosen = std::atoi(command.value.c_str());
      if (chosen == kNationsLeague ||
          std::none_of(teams.begin(), teams.end(),
                       [&](const auto& t) { return t.leagueID == chosen; }))
        continue;
      competitionLeague = chosen;
      PickCompetitionClub();
      ++epoch;
      continue;
    }
    if (command.id == "competition_club" && home && competitionScreen == 3) {
      EnterCompetition(std::atoi(command.value.c_str()));
      ++epoch;
      continue;
    }
    if (command.id == "competition_next_season" && home && competitionScreen == 4) {
      if (!tournamentStore.NextSeason(CompetitionUniverse()))
        notice = tournamentStore.Error();
      ++epoch;
      continue;
    }
    if (command.id == "career" && home) {
      CareerDatabase::GetInstance().Initialize("user/career");
      page->CreatePage(e_PageID_CareerMenu);
      continue;
    }
    if (command.id == "league-new" && id == e_PageID_League_Start) {
      page->CreatePage(e_PageID_League_Start_New);
      continue;
    }
    if (command.id == "league-load" && id == e_PageID_League_Start) {
      page->CreatePage(e_PageID_League_Start_Load);
      continue;
    }
    if (command.id == "training") {
      int m = 0; int bibs = 1;
      if (std::sscanf(command.value.c_str(), "%d:%d", &m, &bibs) >= 1) {
        ufg::training::SetMode(static_cast<ufg::training::Mode>(std::clamp(m, 0, 8)));  // 8 = corners (2027.48)
        ufg::training::gSubsWearBibs.store(bibs != 0, std::memory_order_relaxed);
      }
      continue;
    }
    if (command.id == "training_start" && !match) {
      int m = 1; int bibs = 1; int reqHome = 0;
      std::sscanf(command.value.c_str(), "%d:%d:%d", &m, &bibs, &reqHome);
      m = std::clamp(m, 1, 8);
      ufg::training::SetMode(static_cast<ufg::training::Mode>(m));
      ufg::training::gSubsWearBibs.store(bibs != 0, std::memory_order_relaxed);
      int cfgTeam = GetConfiguration()->GetInt("mobile_custom_lineup_team", 0);
      int homeID = HasTeam(reqHome) ? reqHome : (HasTeam(cfgTeam) ? cfgTeam : (HasTeam(personalTeam) ? personalTeam : (!teams.empty() ? teams.front().id : 0)));
      int awayID = homeID;
      for (const auto& t : teams) {
        if (HasTeam(t.id) && t.id != homeID) { awayID = t.id; break; }
      }
      if (HasTeam(homeID) && HasTeam(awayID)) {
        CareerDatabase::GetInstance().ClearPendingFixture();
        LeagueClearPendingFixture();
        competitionMatch = 0;
        competitionResultSaved = false;
        forfeitResult = false;
        lastResultAttempt = 0;
        competitionScreen = 0;
        mobileTeamSide = 0;
        std::vector<SideSelection> setup;
        for (size_t i = 0; i < GetControllers().size(); ++i) {
          SideSelection side;
          side.controllerID = static_cast<int>(i);
          side.side = GetControllers()[i] == TouchGamepad::GetInstance() ? -1 : 0;
          setup.push_back(side);
        }
        GetMenuTask()->SetControllerSetup(setup);
        GetMenuTask()->SetTeamIDs(std::to_string(homeID), std::to_string(awayID));
        AssignMatchKits(homeID, awayID);
        GetConfiguration()->Set("match_duration_minutes", 5.0f);
        GetConfiguration()->Set("match_weather", std::string("clear"));
        GetConfiguration()->Set("match_lighting", std::string("day"));
        GetConfiguration()->Set("match_difficulty", 0.5f);
        GetConfiguration()->SetBool("mobile_knockout_match", false);
        GetConfiguration()->SetBool("mobile_custom_lineup_match", true);
        GetConfiguration()->Set("mobile_custom_lineup_team", homeID);
        GetConfiguration()->Set("mobile_match_importance", 0);
        GetConfiguration()->SaveFile(GetConfigFilename());
        worldFrames = 0;
        renderError = 0;
        page->CreatePage(e_PageID_LoadingMatch);
      }
      continue;
    }
    if (command.id == "team" && home) {
      int selected = 0;
      try {
        selected = std::stoi(command.value);
      } catch (...) {
      }
      if (HasTeam(selected))
        InspectTeam(selected);
      else if (!teams.empty())
        InspectTeam(teams.front().id);
      continue;
    }
    if (command.id == "roster" && home) {
      try {
        InspectTeam(std::stoi(command.value));
      } catch (...) {
      }
      continue;
    }
    if (command.id == "settings" && home) {
      page->CreatePage(e_PageID_Settings);
      continue;
    }
    if (command.id == "credits" && (home || id == e_PageID_Settings) &&
        !GetGameTask()->GetMatch()) {
      page->CreatePage(e_PageID_Credits);
      continue;
    }
    if (command.id == "quit" && id == e_PageID_Settings && !GetGameTask()->GetMatch()) {
      GetMenuTask()->QuitGame();
      continue;
    }
    if (command.id == "home" && !GetGameTask()->GetMatch()) {
      ufg::training::SetMode(ufg::training::Mode::None);
      page->CreatePage(e_PageID_MainMenu);
      continue;
    }
    if (command.id == "back") {
      if (competitionScreen && home) {
        competitionScreen = competitionScreen == 4   ? 1
                            : competitionScreen == 3
                                ? (competitionType == "champions" || competitionType == "nations" ? 1 : 2)
                            : competitionScreen == 2 ? 1
                                                     : 0;
        ++epoch;
        continue;
      }
      if (id == e_PageID_MatchPhase && !matchSquadOpen) {
        breakHub = true;
        ++epoch;
        continue;
      }
      if (id == e_PageID_GameOver)
        continue;
      if (marketOpen) {
        marketOpen = false;
        if (careerReturn) {  // the coach's transfers return to the career hub
          careerOpen = true;
          careerReturn = false;
        }
        notice.clear();
        ++epoch;
        continue;
      }
      if (careerOpen) {
        careerOpen = false;
        notice.clear();
        ++epoch;
        continue;
      }
      if (matchSquadOpen) {
        matchSquadOpen = false;
        ++epoch;
        continue;
      }
      if (home && inspectedTeam) {
        inspectedTeam = 0;
        inspectedData.clear();
        ++epoch;
        continue;
      }
      if (home)
        continue;
      WindowingEvent back;
      back.SetEscape();
      page->ProcessEvent(&back);
      continue;
    }
    if (command.id == "match_squad" && (id == e_PageID_Ingame || id == e_PageID_MatchPhase) &&
        GetGameTask()->GetMatch()) {
      matchSquadOpen = true;
      ++epoch;
      continue;
    }
    if (command.id == "lineup_tactics" && matchSquadOpen &&
        (id == e_PageID_Ingame || id == e_PageID_MatchPhase)) {
      matchSquadOpen = false;
      Properties properties;
      properties.Set("teamID", mobileTeamSide);
      page->CreatePage(e_PageID_GamePlan, properties);
      continue;
    }
    if (command.id == "lineup_resume" && matchSquadOpen &&
        (id == e_PageID_Ingame || id == e_PageID_MatchPhase)) {
      matchSquadOpen = false;
      if (id == e_PageID_Ingame)
        Activate(Find(page, "button_resume"));
      else {
        breakHub = true;
        ++epoch;
      }
      continue;
    }
    if (command.id == "lineup_swap" && (matchSquadOpen || (home && inspectedTeam))) {
      int a = 0, b = 0;
      std::istringstream in(command.value);
      in >> a >> b;
      if (a <= 0 || b <= 0 || a == b)
        continue;
      if (matchSquadOpen) {
        std::lock_guard<std::mutex> graphics(GetGraphicsSystem()->getPhaseMutex);
        std::lock_guard<std::mutex> lifetime(GetGameTask()->matchLifetimeMutex);
        auto* match = GetGameTask()->GetMatch();
        bool changed = match && match->GetPause() && match->SwapMobileLineup(mobileTeamSide, a, b);
        notice = changed ? "" : "Almashtirib bo'lmadi. Zahira va limitni tekshiring.";
        ++epoch;
      } else {
        auto rows = GetDB()->Query(
            "select id from players where team_id=" + std::to_string(inspectedTeam) +
            " or nationalteam_id=" + std::to_string(inspectedTeam) + " order by formationorder,id");
        std::vector<int> ids;
        for (const auto& row : rows->data)
          if (!row.empty())
            ids.push_back(std::atoi(row[0].c_str()));
        auto personal = PersonalClub(inspectedTeam);
        if (personal.ready())
          ids = personal.roster;
        auto saved = personal.ready() ? personal.roster : SavedOrder(inspectedTeam);
        for (size_t i = 0; i < saved.size() && i < ids.size(); ++i) {
          auto it = std::find(ids.begin() + i, ids.end(), saved[i]);
          if (it != ids.end())
            std::iter_swap(ids.begin() + i, it);
        }
        auto ia = std::find(ids.begin(), ids.end(), a), ib = std::find(ids.begin(), ids.end(), b);
        if (ia == ids.end() || ib == ids.end() || !KeeperSlot(a, int(ib - ids.begin())) ||
            !KeeperSlot(b, int(ia - ids.begin())))
          continue;
        std::iter_swap(ia, ib);
        if (!personalStore.SaveOrder(inspectedTeam, ids)) {
          notice = personalStore.Error();
          ++epoch;
          continue;
        }
        std::ostringstream order;
        for (int player : ids)
          order << player << ' ';
        GetConfiguration()->Set(("mobile_lineup_" + std::to_string(inspectedTeam)).c_str(),
                                order.str());
        GetConfiguration()->SaveFile(GetConfigFilename());
        InspectTeam(inspectedTeam);
      }
      continue;
    }
    if (command.id == "competition_start" && home && competitionScreen == 4) {
      int homeID = 0, awayID = 0, minutes = 10;
      // 2027.48: "difficulty [minutes weather lighting]" from the pre-match flow (older callers
      // send the level alone).
      int matchWeather = 0, matchLighting = 0;
      std::string levelText = command.value;
      {
        std::istringstream extra(command.value);
        std::string level;
        int m = 0, wth = 0, lit = 0;
        if (extra >> level) {
          levelText = level;
          if (extra >> m >> wth >> lit) {
            minutes = m;
            matchWeather = std::clamp(wth, 0, 2);
            matchLighting = std::clamp(lit, 0, 2);
          }
        }
      }
      const float difficulty = ParseMobileDifficulty(
          levelText, GetConfiguration()->GetReal("match_difficulty", 0.25f));
      auto view = tournamentStore.Read();
      if (!view.next.id || !tournamentStore.Arm(view.next.id)) {
        notice = tournamentStore.Error();
        ++epoch;
        continue;
      }
      homeID = view.next.home;
      awayID = view.next.away;
      if (!HasTeam(homeID) || !HasTeam(awayID) || homeID == awayID) {
        notice = "Ikkita turli jamoani tanlang.";
        continue;
      }
      CareerDatabase::GetInstance()
          .ClearPendingFixture();  // Quick match never inherits a career roster.
      LeagueClearPendingFixture();
      competitionMatch = view.next.id;
      competitionResultSaved = false;
      forfeitResult = false;
      lastResultAttempt = 0;
      competitionScreen = 0;
      mobileTeamSide = homeID == view.user ? 0 : 1;
      std::vector<SideSelection> setup;
      for (size_t i = 0; i < GetControllers().size(); ++i) {
        SideSelection side;
        side.controllerID = static_cast<int>(i);
        side.side =
            GetControllers()[i] == TouchGamepad::GetInstance() ? (mobileTeamSide == 0 ? -1 : 1) : 0;
        if (std::getenv("UFG_HOST_CPU"))
          side.side = 0;  // preview check: the computer plays the whole tournament match
        setup.push_back(side);
      }
      GetMenuTask()->SetControllerSetup(setup);
      GetMenuTask()->SetTeamIDs(std::to_string(homeID), std::to_string(awayID));
      AssignMatchKits(homeID, awayID);
      GetConfiguration()->Set("match_weather", std::string(matchWeather == 2   ? "rain"
                                                           : matchWeather == 1 ? "clear"
                                                                               : "auto"));
      GetConfiguration()->Set("match_lighting", std::string(matchLighting == 2 ? "night" : "day"));
      GetConfiguration()->Set("match_duration_minutes", float(std::clamp(minutes, 5, 20)));
      GetConfiguration()->Set("match_difficulty", std::clamp(difficulty, 0.0f, 1.0f));
      GetConfiguration()->Set("mobile_match_importance", FixtureImportance(view));
      GetConfiguration()->SetBool(
          "mobile_knockout_match",
          view.type == "cup" ||
              ((view.type == "champions" || view.type == "nations") && view.next.round >= 9));
      GetConfiguration()->SetBool("mobile_custom_lineup_match", true);
      GetConfiguration()->Set("mobile_custom_lineup_team", view.user);
      GetConfiguration()->SaveFile(GetConfigFilename());
      worldFrames = 0;
      renderError = 0;
      page->CreatePage(e_PageID_LoadingMatch);
      continue;
    }
    if (match && !room::Active() && CareerLiveCommand(command))
      continue;
    if (command.id == "career_call" && match && !room::Active()) {
      CoachTeam() = careerLiveMode == career::kCoach ? -1 : mobileTeamSide;
      CoachInstruction() = std::clamp(std::atoi(command.value.c_str()), 0, 2);
      notice = command.value == "0" ? "Тренер: все в оборону!"
             : command.value == "2" ? "Тренер: вперёд, в атаку!"
                                    : "Тренер: играем спокойно";
      ++epoch;
      continue;
    }
    if (command.id == "turf") {
      // 2027.37: settings choice, read when the next match builds its pitch.
      GetConfiguration()->Set("ufg_turf", std::string(command.value == "ufg" ? "ufg" : "original"));
      GetConfiguration()->SaveFile(GetConfigFilename());
      continue;
    }
    if (command.id == "corner_view") {
      // 2027.33 "Смена вида" during an aimed corner: flag camera <-> broadcast view.
      ufg::cornerViewWide.store(!ufg::cornerViewWide.load());
      continue;
    }
    if (command.id == "pause" && id == e_PageID_Game) {
      Properties properties;
      properties.Set("teamID", mobileTeamSide);
      page->CreatePage(e_PageID_Ingame, properties);
      continue;
    }
    if (command.id == "presentation_skip" && id == e_PageID_Game) {
      if (auto* active = GetGameTask()->GetMatch())
        active->SkipMobilePreMatchPresentation();
      continue;
    }
    // UFG_FULL_GOAL_TEST_BEGIN: the separate metrics test app kicks a real ball
    // over the goal line; normal scoring, scorer selection, celebration and replay run unchanged.
    if (command.id == "test_goal" && ufg::metrics::Enabled() && id == e_PageID_Game && match &&
        !match->GetPause() && !match->IsGoalScored()) {
      std::vector<Player*> players;
      match->GetActiveTeamPlayers(0, players);
      match->GetActiveTeamPlayers(1, players);
      for (auto* player : players) {
        const auto* card = ufg::FindDonorCard(player->GetPlayerData()->GetDatabaseID());
        if (!card || card->sourceID != command.value)
          continue;
        auto* team = player->GetTeam();
        const int side = -team->GetSide();
        team->SetLastTouchPlayer(player);
        match->SetLastTouchTeamID(team->GetID());
        match->GetBall()->SetPosition(Vector3(side * (pitchHalfW - .5f), 0, .4f));
        match->GetBall()->SetMomentum(Vector3(side * 20.f, 0, 0));
        break;
      }
      continue;
    }
    // UFG_FULL_GOAL_TEST_END
    // Only the separately installed diagnostic app enables metrics. End the
    // real match through its normal signal to verify the result UI and saves.
    if (command.id == "test_finish" && ufg::metrics::Enabled() && id == e_PageID_Game) {
      if (auto* active = GetGameTask()->GetMatch())
        active->GameOver();
      continue;
    }
    auto* control = Find(page, command.id);
    if (!control || !allowedControls.count(command.id) || Exclude(command.id))
      continue;
    if (auto* slider = dynamic_cast<Gui2Slider*>(control)) {
      try {
        slider->SetValue(std::clamp(std::stof(command.value), 0.0f, 1.0f));
        slider->sig_OnChange(slider);
      } catch (...) {
      }
    } else if (auto* edit = dynamic_cast<Gui2EditLine*>(control)) {
      edit->SetMobileText(command.value);
    } else if (auto* selector = dynamic_cast<Gui2IconSelector*>(control)) {
      const auto entries = selector->GetMobileEntries();
      for (size_t i = 0; i < entries.size(); ++i)
        if (entries[i].id == command.value) {
          selector->SetSelectedEntryIndex(static_cast<int>(i));
          break;
        }
    } else
      Activate(control);
  }
}
// 2027.55: the goals of the running match for the pause and the statistics screens. The score is
// watched where the screens are published, so the match code does not have to know about them.
struct GoalLine {
  int side, minute, added;
  bool own;
  std::string name;
};
std::vector<GoalLine> goalLines;
void WatchGoals(Match* match) {
  static int logged[2] = {0, 0};
  if (!match || match->GetMatchTime_ms() == 0) {
    goalLines.clear();
    logged[0] = logged[1] = 0;
    if (!match)
      return;
  }
  for (int side = 0; side < 2; ++side) {
    const int score = match->GetScore(side);
    if (score < logged[side]) {
      goalLines.clear();  // another match, or a score set by hand (walkover)
      logged[0] = logged[1] = 0;
    }
    for (; logged[side] < score; ++logged[side]) {
      const int now = int(match->GetMatchTime_ms() / 1000);
      const int end = int(match->GetPeriodEnd_ms() / 1000);
      const bool added = end > 0 && now >= end;
      auto* scorer = match->GetLastGoalScorer();
      goalLines.push_back({side, added ? end / 60 : now / 60 + 1,
                           added ? (now - end) / 60 + 1 : 0, match->LastGoalWasOwnGoal(),
                           scorer ? scorer->GetPlayerData()->GetLastName() : ""});
    }
  }
}
void Publish(Gui2WindowManager* manager) {
  auto* page = Page(manager);
  Observe(page);
  const int id = PageID(page);
  Match* match = GetGameTask()->GetMatch();
  resourceMaintenanceAllowed.store(!match || (match->GetPause() && id != e_PageID_Replay));
  const bool playing = id == e_PageID_Game && match && !match->GetPause() && worldFrames.load() > 1;
  WatchGoals(match);
  if (!match) {
    broadcastPhase = 0;
    broadcastStarted = 0;
    broadcastGoalStamp = 0;
  }
  if (match && id == e_PageID_Game && match->IsGoalScored() && broadcastPhase.load() == 0 &&
      broadcastGoalStamp != match->GetGoalReplayTime_ms()) {
    broadcastGoalStamp = match->GetGoalReplayTime_ms();
    broadcastPhase = 1;
    broadcastStarted = SDL_GetTicks() - match->GetGoalPresentationTime_ms();
  }
  if (broadcastPhase.load() == 5 && SDL_GetTicks() - broadcastStarted.load() >= 380)
    broadcastPhase = 0;
  // 2027.56: the controls come when the picture has opened again after the presentation.
  const long introOut = match ? match->GetIntroOut_ms() : -1;
  const bool interactive = playing && !match->IsMobilePreMatchPresentationActive() &&
                           (introOut < 0 || introOut > long(kIntroFade_ms + kIntroBlack_ms + 350)) &&
                           !match->IsGoalScored() && broadcastPhase.load() == 0 &&
                           !match->IsTrailer() && !match->GetSentOffPlayer();
  mobilePlaying = interactive && !matchTransition;
  mobileLiveScene = match && (id == e_PageID_Game || id == e_PageID_Replay || trailerRun);
  static HumanGamer* touchGamer = nullptr;
  static int controlledSide = 0;
  if (!interactive)
    touchGamer = nullptr;
  if (interactive && !touchGamer)
    for (int side = 0; side < 2; ++side)
      for (auto* gamer : match->GetTeam(side)->GetHumanGamers())
        if (gamer->GetHIDevice() == TouchGamepad::GetInstance()) {
          touchGamer = gamer;
          controlledSide = side;
          mobileTeamSide = side;
        }
  float gauge = 0;
  if (interactive && touchGamer)
    gauge = touchGamer->GetHumanController()->GetGaugeFactor();
  shotPower = gauge;
  markerPlayer = interactive && touchGamer ? touchGamer->GetSelectedPlayerID() : -1;
  const Vector3 markerDirection =
      interactive && touchGamer ? touchGamer->GetHIDevice()->GetDirection().Get2D() : Vector3(0);
  markerStick = PackMarkerStick(markerDirection.coords[0], markerDirection.coords[1]);
  pressurePlayer = -1;
  pressureHelper = -1;
  pressureMode = 0;
  nextDefender = -1;
  tackleReady = slideReady = false;
  markerBreath = 1.f;
  if (interactive) {
    const int possession = match->GetBestPossessionTeamID();
    if (possession >= 0 && possession < 2)
      mobileDefending = possession != controlledSide;
    auto* selected = touchGamer ? touchGamer->GetSelectedPlayer() : nullptr;
    if (selected && AI_HasRecentRecoveryContact(selected))
      mobileDefending = false;
    if (selected && match->GetTeam(controlledSide)->GetMobileIncomingPlayer() == selected)
      mobileDefending = false;
    if (selected && touchGamer) {
      const int mode = touchGamer->GetHumanController()->GetMobileDefenceMode();
      pressureMode = mode;
      if (mode)
        pressurePlayer = selected->GetID();
      auto* controller = match->GetTeam(controlledSide)->GetController();
      auto* helper = controller->GetTeamPressurePlayer();
      if (helper && helper != selected && helper->IsActive() && mobileDefending.load() &&
          controller->GetEndApplyTeamPressure_ms() > match->GetActualTime_ms())
        pressureHelper = helper->GetID();
      if (mobileDefending.load() && match->IsInPlay() && !match->IsInSetPiece()) {
        nextDefender = controller->GetPressPicture().next;
        tackleReady = touchGamer->GetHumanController()->TackleInReach();
        slideReady = !tackleReady && touchGamer->GetHumanController()->SlideInReach();
      }
      markerBreath = selected->GetBreath();
    }
    const float ownHalf =
        (selected ? selected->GetPosition() : match->GetBall()->Predict(0)).coords[0] *
        match->GetTeam(controlledSide)->GetSide();
    // Same X-axis half-plane as the native clearance/cross velocity calculation.
    mobileClearance = !mobileDefending.load() && ownHalf >= 0.f;
  } else {
    mobileClearance = false;
  }
  if (auto* touch = TouchGamepad::GetInstance())
    touch->SetGameplayMode(interactive && !matchTransition);
  // UFG_ROOM_GUEST_CONTEXT_BEGIN
  std::string peerName;
  int peerContext = 0, peerSelected = 0;
  float peerGauge = 0;
  if (room::Host() && room::Active() && match) {
    HumanGamer* remote = nullptr;
    for (auto* g : match->GetTeam(1)->GetHumanGamers())
      if (g->GetHIDevice() == TouchGamepad::GetRemote())
        remote = g;
    if (interactive && remote) {
      auto* p = remote->GetSelectedPlayer();
      bool defending = match->GetBestPossessionTeamID() == 0;
      if (p &&
          (AI_HasRecentRecoveryContact(p) || match->GetTeam(1)->GetMobileIncomingPlayer() == p))
        defending = false;
      const auto position = p ? p->GetPosition() : match->GetBall()->Predict(0);
      bool clearance = !defending && position.coords[0] * match->GetTeam(1)->GetSide() >= 0;
      peerContext = 1 | (defending ? 2 : 0) | (clearance ? 4 : 0);
      peerGauge = remote->GetHumanController()->GetGaugeFactor();
      if (p) {
        peerName = p->GetPlayerData()->GetLastName();
        std::vector<Player*> ps;
        match->GetTeam(1)->GetAllPlayers(ps);
        auto it = std::find(ps.begin(), ps.end(), p);
        if (it != ps.end())
          peerSelected = int(it - ps.begin()) + 1;
      }
    }
    room::guestContext = peerContext;
    room::guestSelected = peerSelected;
    room::guestPower = peerGauge;
  }
  if (room::Guest() && room::Active()) {
    mobilePlaying = (room::guestContext.load() & 1) && !room::lost;
    mobileDefending = room::guestContext.load() & 2;
    mobileClearance = room::guestContext.load() & 4;
    if (auto* touch = TouchGamepad::GetInstance())
      touch->SetGameplayMode(mobilePlaying);
  }
  // UFG_ROOM_GUEST_CONTEXT_END
  const Uint32 now = SDL_GetTicks();
  static int lastEpoch = -1;
  static bool wasPlaying = false;
  const bool live = interactive && !matchTransition && !ufg::metrics::Enabled() && !room::Active();
  const Uint32 publishEvery = live ? 250u : 100u;
  if (now - lastPublish < publishEvery && epoch == lastEpoch && playing == wasPlaying)
    return;
  lastPublish = now;
  lastEpoch = epoch;
  wasPlaying = playing;
  auto* visibleMessage =
      match ? dynamic_cast<Gui2Caption*>(Find(manager->GetRoot(), "game_messages")) : nullptr;
  std::string currentMatchMessage =
      visibleMessage && visibleMessage->IsVisible() ? visibleMessage->GetCaption() : "";
  // 2027.28: a banner lives at most 4 s of real time. The engine hides it by match time, which
  // stops at the final whistle and in pauses - "Yellow card" stayed over the end of the match.
  {
    static std::string shownMessage;
    static Uint32 shownSince = 0;
    if (currentMatchMessage != shownMessage) {
      shownMessage = currentMatchMessage;
      shownSince = now;
    }
    if (!currentMatchMessage.empty() && now - shownSince > 4000)
      currentMatchMessage.clear();
  }
  static LiveSnapshotGate liveGate;
  if (live) {
    LiveSnapshotKey key;
    key.epoch = epoch;
    key.seconds = match->GetMatchTime_ms() / 1000;
    key.home = match->GetScore(0);
    key.away = match->GetScore(1);
    key.added = match->GetAddedMinutes();
    key.selected = markerPlayer.load();
    key.phase = int(match->GetMatchPhase());
    key.periodEnd = match->GetPeriodEnd_ms() / 1000;
    key.defending = mobileDefending.load();
    key.clearance = mobileClearance.load();
    key.message = currentMatchMessage;
    key.training = ufg::training::GetMode() == ufg::training::Mode::None
                       ? 0
                       : int(ufg::training::GetMode()) * 16 + ufg::training::gPhase.load();
    if (!liveGate.Publish(key, now))
      return;
  } else
    liveGate.Reset();
  std::string kind = "menu";
  if (id < 0)
    kind = "boot";
  else if (id == e_PageID_MainMenu || id == e_PageID_Intro)
    kind = "home";
  else if (id == e_PageID_League_Start)
    kind = "leagueStart";
  else if (id == e_PageID_TeamSelect || id == e_PageID_ControllerSelect)
    kind = "teams";
  else if (id == e_PageID_LoadingMatch || (id == e_PageID_Game && !playing))
    kind = "loading";
  else if (playing)
    kind = "playing";
  else if (id == e_PageID_Ingame)
    kind = "pause";
  else if (id == e_PageID_MatchPhase && match)
    kind = breakHub ? "breakHub" : "breakStats";
  else if (id == e_PageID_GameOver && match)
    kind = "result";
  if (kind == "home" && inspectedTeam)
    kind = "squad";
  if (kind == "home" && competitionScreen)
    kind = "competitions";
  if (id == e_PageID_Credits)
    kind = "legal";
  if ((id == e_PageID_Ingame || id == e_PageID_MatchPhase) && match && matchSquadOpen)
    kind = "lineup";
  if (!match && (marketOpen || id == e_PageID_CareerTransferMarket))
    kind = "market";
  if (!match && careerOpen && kind == "home")
    kind = "career";
  if (match && broadcastPhase.load() > 0 && (id == e_PageID_Game || id == e_PageID_Replay))
    kind = "broadcast";
  if (matchTransition == 1 && transitionCommitted)
    kind = "transition";
  if (trailerRun && match && id != e_PageID_Ingame)  // the pause menu stays usable
    kind = "trailer";  // black, titles and the skip button only - no HUD, no goal graphics
  if (roomOpen && !match) {
    kind = "room";
    // 2027.25: the room roster was built once, when the room screen opened; if the club store
    // or the catalogue was not ready at that moment (just after launch) it stayed empty and the
    // host/join buttons said "squad not ready" for good. Before a connection, rebuild it while
    // it is missing or the club changed (at most twice a second).
    static Uint32 lastExport = 0;
    const Uint32 nowTicks = SDL_GetTicks();
    if (!room::role.load() && nowTicks - lastExport > 500 &&
        (!room::localRoster.valid() || room::localRoster.team != personalTeam)) {
      lastExport = nowTicks;
      if (!HasTeam(personalTeam) && !teams.empty())
        personalTeam = teams.front().id;
      ExportPersonalClub(personalTeam);
    }
  }
  if (room::lost && room::role.load())
    kind = "roomLost";
  mobileOpaqueMenu.store(!match && kind != "boot" && kind != "loading" && kind != "transition");
  // 2027.39: freeze the stadium frame under the paused-match menus (not in a LAN room, where the
  // match keeps running).
  mobileFreezeFrame.store(match && !room::Active() &&
                          (kind == "pause" || kind == "lineup" || kind == "menu"));
  std::ostringstream out;
  const auto offsideCall = ufg::offside::Current();
  out << "{\"kind\":" << Q(kind) << ",\"epoch\":" << epoch << ",\"title\":" << Q(Title(id))
      << ",\"purchaseEvent\":" << purchaseEvent << ",\"purchasedPlayer\":" << purchasedPlayer
      << ",\"section\":"
      << Q(id == e_PageID_CareerMenu                               ? "careerSelect"
           : (id == e_PageID_CareerHub || id == e_PageID_OwnerHub) ? "careerHub"
                                                                   : "")
      << ",\"broadcastPhase\":" << broadcastPhase.load() << ",\"broadcastElapsed\":"
      << (broadcastPhase.load() == 1 && match ? match->GetGoalPresentationTime_ms()
          : broadcastPhase.load()             ? SDL_GetTicks() - broadcastStarted.load()
                                              : 0)
      // 2027.52 offside replay: 1 slow-motion run, 2 freeze frame with the lines.
      << ",\"offsideReplay\":" << (match && id == e_PageID_Replay ? ufg::offside::replayStage.load() : 0)
      << ",\"offsideName\":" << Q(match ? offsideCall.attackerName : std::string())
      << ",\"offsideDist\":" << (match ? offsideCall.distanceM : 0.f)
      << ",\"offsideReveal\":" << (match ? ufg::offside::lineReveal.load() : 0.f)
      // 2027.57 a sent-off player leaves: who, his number and how far the scene is.
      << ",\"sentOffMs\":" << (match && id == e_PageID_Game ? match->GetSentOffTime_ms() : -1)
      << ",\"sentOffName\":"
      << Q(match && match->GetSentOffPlayer() ? match->GetSentOffPlayer()->GetPlayerData()->GetLastName()
                                              : std::string())
      << ",\"mobileSettings\":" << (id == e_PageID_Settings ? "true" : "false")
      << ",\"menuMusic\":" << (!match && id >= 0 && id != e_PageID_LoadingMatch ? "true" : "false")
      << ",\"musicVolume\":"
      << std::clamp(GetConfiguration()->GetReal("audio_volume", .5f), 0.f, 1.f)
      << ",\"showAbout\":" << (!match && id == e_PageID_Settings ? "true" : "false")
      << ",\"notice\":" << Q(notice) << ",\"renderError\":" << renderError.load() << ",\"items\":[";
  bool first = true;
  std::vector<std::string> notes;
  allowedControls.clear();
  if (kind == "menu" || kind == "pause" || kind == "result")
    Controls(page, out, first, notes);
  if (kind == "pause")
    notes.clear();
  if (kind == "legal") {
    static const std::string credits = file_to_string("licenses/CREDITS_RU.txt");
    std::istringstream lines(credits);
    std::string line;
    while (std::getline(lines, line))
      notes.push_back(line);
  }
  out << "],\"notes\":[";
  first = true;
  for (const auto& text : notes) {
    if (!first)
      out << ',';
    first = false;
    out << Q(text);
  }
  out << ']';
  out << ",\"forfeitConfirm\":" << (forfeitConfirm ? "true" : "false")
      << ",\"resultSaved\":" << (!competitionMatch || competitionResultSaved ? "true" : "false")
      << ",\"transition\":" << (matchTransition ? "true" : "false")
      << ",\"transitionElapsed\":" << (matchTransition ? SDL_GetTicks() - transitionStarted : 0);
  // UFG_ROOM_SNAPSHOT_BEGIN
  if (roomOpen || room::Active() || room::lost) {
    auto* own = FindTeam(personalTeam);
    auto* peer = FindTeam(room::peerRoster.team);
    out << ",\"roomRole\":" << room::role.load()
        << ",\"roomConnected\":" << (room::connected ? "true" : "false")
        << ",\"roomActive\":" << (room::Active() ? "true" : "false")
        << ",\"roomClub\":" << Q(own ? own->name : "")
        << ",\"roomPeer\":" << Q(peer ? peer->name : "")
        << ",\"roomStatus\":" << Q(room::statusText) << ",\"roomAddress\":" << Q(room::addressText)
        << ",\"roomGuestPlayerName\":" << Q(peerName)
        << ",\"roomGuestDefending\":" << ((peerContext & 2) ? "true" : "false")
        << ",\"roomGuestClearance\":" << ((peerContext & 4) ? "true" : "false");
  }
  // UFG_ROOM_SNAPSHOT_END
  if (kind == "competitions")
    CompetitionSnapshot(out);
  if (!match && (kind == "home" || kind == "competitions"))
    ManagerSnapshot(out);
  if (kind == "career") {
    // Built only when something changed (every career command bumps the epoch).
    static int careerJsonEpoch = -1;
    static std::string careerJsonCache;
    if (careerJsonEpoch != epoch) {
      std::ostringstream career;
      CareerJson(career);
      careerJsonCache = career.str();
      careerJsonEpoch = epoch;
    }
    out << careerJsonCache;
  }
  if (careerMatch && match)
    CareerLiveJson(out);
  if (kind == "room" || kind == "teams" || kind == "home" || kind == "squad" || kind == "lineup" ||
      kind == "competitions" || kind == "career" || id == e_PageID_Settings) {
    out << ",\"teams\":[";
    first = true;
    for (const auto& team : teams) {
      if (!first)
        out << ',';
      first = false;
      out << "{\"id\":" << team.id << ",\"name\":" << Q(team.name)
          << ",\"short\":" << Q(team.shortName) << ",\"logo\":" << Q(team.logo)
          << ",\"league\":" << Q(team.league) << ",\"leagueID\":" << team.leagueID << '}';
    }
    out << ']';
  }
  if (kind == "squad")
    out << inspectedData;
  if (kind == "lineup")
    out << LiveRoster(match, mobileTeamSide);
  if (kind == "market")
    MarketSnapshot(out);
  if (match || kind == "loading") {
    for (int side = 0; side < 2; ++side) {
      auto* data = match ? match->GetTeam(side)->GetTeamData() : nullptr;
      const auto* team = FindTeam(data ? data->GetDatabaseID() : GetMenuTask()->GetTeamID(side));
      const std::string prefix = side == 0 ? "home" : "away";
      out << ",\"" << prefix << "Title\":" << Q(data ? data->GetName() : (team ? team->name : ""))
          << ",\"" << prefix
          << "Logo\":" << Q(team ? team->logo : (data ? data->GetLogoUrl() : ""));
      if (!match)
        out << ",\"" << prefix << "Name\":" << Q(team ? team->shortName : "");
    }
  }
  if (match) {
    if (match->IsMobilePreMatchPresentationActive())
      out << ",\"introHome\":" << IntroRoster(match, 0)
          << ",\"introAway\":" << IntroRoster(match, 1);
    if (auto* scorer = match->GetLastGoalScorer()) {
      auto color = scorer->GetTeam()->GetTeamData()->GetColor1();
      float scale =
          std::max({color.coords[0], color.coords[1], color.coords[2]}) > 1.f ? 1.f : 255.f;
      const auto component = [&](int n) {
        return unsigned(std::clamp(color.coords[n] * scale, 0.f, 255.f));
      };
      const unsigned accent =
          0xff000000u | (component(0) << 16) | (component(1) << 8) | component(2);
      out << ",\"scorerName\":" << Q(scorer->GetPlayerData()->GetLastName())
          << ",\"scorerClub\":" << Q(scorer->GetTeam()->GetTeamData()->GetName())
          << ",\"scorerGoals\":" << match->GetLastScorerGoalCount()
          << ",\"scorerAccent\":" << accent
          << ",\"scorerOwnGoal\":" << (match->LastGoalWasOwnGoal() ? "true" : "false");
    }
    out << ",\"celebrationWipeStart\":" << match->GetGoalPresentationWipe_ms();
    out << ",\"celebrationSkippable\":"
        << (match->CanSkipMobileGoalPresentation() &&
                    match->GetGoalPresentationTime_ms() < match->GetGoalPresentationWipe_ms()
                ? "true"
                : "false");
    auto* selected = interactive && touchGamer ? touchGamer->GetSelectedPlayer() : nullptr;
    out << ",\"playerName\":" << Q(selected ? selected->GetPlayerData()->GetLastName() : "");
    if (ufg::metrics::Enabled())
      out << ",\"debugActualMs\":" << match->GetActualTime_ms()
          << ",\"debugInPlay\":" << (match->IsInPlay() ? "true" : "false");
    if (ufg::metrics::Enabled()) {
      const auto vector = [&](const char* name, const Vector3& v) {
        out << ",\"" << name << "\":[" << v.coords[0] << ',' << v.coords[1] << ',' << v.coords[2]
            << ']';
      };
      vector("debugBall", match->GetBall()->Predict(0));
      vector("debugBallVelocity", match->GetBall()->GetMovement());
      if (selected) {
        out << ",\"debugSelectedID\":" << selected->GetID();
        vector("debugPlayer", selected->GetPosition());
        vector("debugPlayerVelocity", selected->GetMovement());
      }
      auto* carrier = match->GetDesignatedPossessionPlayer();
      if (carrier) {
        out << ",\"debugCarrierID\":" << carrier->GetID();
        vector("debugCarrier", carrier->GetPosition());
        vector("debugCarrierVelocity", carrier->GetMovement());
      }
    }
    // Read the engine's existing notification and visibility deadline. Never
    // change referee decisions, the message timer, or any match state here.
    const std::string& matchMessage = currentMatchMessage;
    const std::string offsideLabel = Localization::GetInstance().Translate("ingame_offside");
    out << ",\"matchMessage\":" << Q(matchMessage) << ",\"offside\":"
        << (!matchMessage.empty() && matchMessage.find(offsideLabel) == 0 ? "true" : "false");
    out << ",\"homeName\":" << Q(match->GetTeam(0)->GetTeamData()->GetShortName())
        << ",\"awayName\":" << Q(match->GetTeam(1)->GetTeamData()->GetShortName())
        << ",\"homeScore\":" << match->GetScore(0) << ",\"awayScore\":" << match->GetScore(1)
        << ",\"seconds\":" << (match->GetMatchTime_ms() / 1000)
        << ",\"defending\":" << (mobileDefending.load() ? "true" : "false")
        << ",\"clearance\":" << (mobileClearance.load() ? "true" : "false")
        << ",\"actualMs\":" << match->GetMobilePresentationTime_ms()
        << ",\"matchImportance\":" << match->GetMatchImportance()
        << ",\"introMs\":" << match->MobilePresentationDuration_ms()
        << ",\"introOut\":" << match->GetIntroOut_ms();
    if (match->IsMobilePreMatchPresentationActive()) {
      const IntroPlan plan = match->GetIntroPlan();
      out << ",\"introPlan\":[" << plan.cardStart << ',' << plan.cardEnd << ',' << plan.tifo << ','
          << plan.heroes << ',' << plan.homeLineUp << ',' << plan.awayLineUp << ',' << plan.fade
          << ']';
    }
    {
      unsigned long heroTime = 0;
      int heroSide = 0;
      if (Player* hero = match->GetIntroHero(heroTime, heroSide))
        out << ",\"heroId\":" << hero->GetPlayerData()->GetDatabaseID()
            << ",\"heroSide\":" << heroSide << ",\"heroMs\":" << heroTime
            << ",\"heroLength\":" << kHeroShot_ms;
    }
    if (match->IsTrailer() || trailerRun) {
      // The UI draws the title, the names and the emblem itself, from the time of the film.
      out << ",\"trailerMs\":" << int(match->TrailerMs())
          << ",\"trailerRuns\":"
          << (match->IsTrailer() && !match->TrailerFinished() && id == e_PageID_Game ? "true" : "false")
          << ",\"trailerPlan\":[";
      const auto plan = match->TrailerPlan();
      for (size_t i = 0; i < plan.size(); ++i)
        out << (i ? "," : "") << plan[i];
      out << "],\"trailerNames\":[";
      for (int i = 0; i < trailer::StarCount; ++i)
        out << (i ? "," : "") << Q(match->TrailerName(i));
      out << "]";
    }
    out << ",\"addedMinutes\":" << match->GetAddedMinutes()
        << ",\"periodEnd\":" << match->GetPeriodEnd_ms() / 1000
        << ",\"matchPhase\":" << int(match->GetMatchPhase());
    // 2027.47: the training card being played (0 = a real match); drills draw no scoreboard.
    out << ",\"training\":" << int(ufg::training::GetMode())
        << ",\"trainingDrill\":" << (ufg::training::IsDrill() ? "true" : "false");
    // Team colours (0..255 RGB) for the broadcast scoreboard.
    auto rgb = [](const Vector3& c) {
      auto ch = [](float v) { return std::clamp(static_cast<int>(std::lround(v)), 0, 255); };
      return (ch(c.coords[0]) << 16) | (ch(c.coords[1]) << 8) | ch(c.coords[2]);
    };
    out << ",\"homeColor\":" << rgb(match->GetTeam(0)->GetTeamData()->GetColor1())
        << ",\"awayColor\":"
        << rgb(GetMenuTask()->GetTeamKitNum(1) == 2 ? match->GetTeam(1)->GetTeamData()->GetColor2()
                                                    : match->GetTeam(1)->GetTeamData()->GetColor1());
    if (kind == "result" || kind == "breakStats" || kind == "breakHub" || kind == "pause") {
      out << ",\"stats\":" << MatchStatistics(match);
      out << ",\"goals\":[";
      for (size_t i = 0; i < goalLines.size() && i < 24; ++i) {
        const GoalLine& g = goalLines[i];
        out << (i ? "," : "") << "{\"side\":" << g.side << ",\"minute\":" << g.minute
            << ",\"added\":" << g.added << ",\"own\":" << (g.own ? "true" : "false")
            << ",\"name\":" << Q(g.name) << '}';
      }
      out << ']';
      if (matchEvent.begun) {
        out << ",\"eventName\":" << Q(matchEvent.name) << ",\"eventStage\":" << Q(matchEvent.stage);
        if (kind == "result" && matchEvent.points >= 0)
          out << ",\"eventProgress\":" << Q(matchEvent.progress)
              << ",\"eventGood\":" << (matchEvent.good ? "true" : "false")
              << ",\"pointsEarned\":" << matchEvent.points
              << ",\"pointsBonus\":" << matchEvent.bonus
              << ",\"pointsTotal\":" << matchEvent.total;
      }
      if (kind == "result" && competitionMatch && competitionResultSaved) {
        auto v = tournamentStore.Read();
        for (const auto& f : v.fixtures)
          if (f.id == competitionMatch)
            out << ",\"penHome\":" << f.ph << ",\"penAway\":" << f.pa;
      }
      /* Kept below as source history; current board reads the same live stats at halftime too.
      auto* data=match->GetMatchData();
      const double total=double(data->GetPossessionTime_ms(0))+data->GetPossessionTime_ms(1);
      const int possession=total>0?int(std::round(data->GetPossessionTime_ms(0)*100.0/total)):50;
      out<<",\"stats\":[";
      auto row=[&](const char* label,const std::string& a,const std::string& b,bool comma){
        if(comma)out<<',';out<<"{\"label\":"<<Q(label)<<",\"home\":"<<Q(a)<<",\"away\":"<<Q(b)<<'}';
      };
      row("To'p nazorati",std::to_string(possession)+"%",std::to_string(100-possession)+"%",false);
      row("Zarbalar",std::to_string(data->GetShots(0)),std::to_string(data->GetShots(1)),true);
      row("Darvozaga zarbalar",std::to_string(data->GetShotsOnTarget(0)),std::to_string(data->GetShotsOnTarget(1)),true);
      auto passes=[&](int side){const int a=data->GetPassAttempts(side),c=data->GetPassesCompleted(side);return std::to_string(a?int(std::round(c*100.0/a)):0)+"% ("+std::to_string(c)+"/"+std::to_string(a)+")";};
      row("Aniq paslar",passes(0),passes(1),true);
      row("Qoidabuzarlik",std::to_string(data->GetFouls(0)),std::to_string(data->GetFouls(1)),true);
      out<<']';
      */
    }
  }
  out << '}';
  room::PublishUi(out.str());
  std::lock_guard<std::mutex> lock(bridgeMutex);
  snapshot = out.str();
}
}

// Called after Match::Put on its render thread, while the match lifetime lock
// is held. Project rendered geometry, never the simulation's moving positions.
extern "C" void UFG_PublishPlayerMarker() {
  auto* match = GetGameTask()->GetMatch();
  const int id = ufg::markerPlayer.load();
  auto* player = ufg::room::Guest() && ufg::room::Active() ? ufg::room::GuestPlayer(match)
                 : match && id >= 0                        ? match->GetPlayer(id)
                                                           : nullptr;
  if (ufg::room::Guest() && ufg::room::Active() && player) {
    ufg::markerPlayer = player->GetID();
    if (auto* touch = TouchGamepad::GetInstance()) {
      auto d = touch->GetDirection().Get2D();
      ufg::markerStick = ufg::PackMarkerStick(d.coords[0], d.coords[1]);
      int mode = ufg::mobileDefending.load() ? (touch->GetButton(e_ButtonFunction_Pressure)  ? 1
                                                : touch->GetButton(e_ButtonFunction_Dribble) ? 2
                                                                                             : 0)
                                             : 0;
      ufg::pressureMode = mode;
      ufg::pressurePlayer = mode ? player->GetID() : -1;
    }
  }
  // 2027.11 radar: every active player and the ball, for the minimap.
  if (match) {
    std::array<float, 3 + 3 * 26> r{};
    int n = 0;
    const Vector3 b = match->GetBall()->Predict(0);
    r[1] = b.coords[0];
    r[2] = b.coords[1];
    for (int side = 0; side < 2; side++)
      for (const auto& entry : match->GetTeam(side)->GetAllPlayers()) {
        auto* p = entry.get();
        if (!p->IsActive() || n >= 26)
          continue;
        const Vector3 at = p->GetPosition();
        r[3 + n * 3] = at.coords[0];
        r[4 + n * 3] = at.coords[1];
        r[5 + n * 3] = player == p ? 2.f : float(side);
        n++;
      }
    r[0] = float(n);
    std::lock_guard<std::mutex> lock(ufg::radarMutex);
    ufg::radar = r;
  }
  if (!player || !player->IsActive() || !ufg::mobilePlaying.load() ||
      ufg::training::gHideActors.load() || ufg::training::UsesSwipeShooting()) {
    ufg::markerX = -1;
    return;
  }
  const Vector3 foot = GetProjectedCoord(player->GetGeomPosition(), match->GetCamera());
  const Vector3 head =
      GetProjectedCoord(player->GetGeomPosition() + Vector3(0, 0, 2.3f), match->GetCamera());
  const Vector3 edge =
      GetProjectedCoord(player->GetGeomPosition() + Vector3(.8f, 0, 0), match->GetCamera());
  ufg::markerY = foot.coords[1];
  ufg::markerHeadY = head.coords[1];
  ufg::markerRadius = std::clamp(std::abs(edge.coords[0] - foot.coords[0]), .5f, 1.6f);
  ufg::markerX = foot.coords[0];
}
