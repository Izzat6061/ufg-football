// UFG_MODIFIED_NOTICE: UFG Football 2027 coach career rules, 2026-12-23.
#include "career_coach.hpp"
#include <array>
#include <cmath>
#include <cstdlib>
#include "career_internal.hpp"

namespace ufg::career {
using namespace detail;
namespace {
struct Reply {
  int value;
  const char* why;
};
// Reasons are written in the past tense: they are read during the match and after it.
constexpr Reply kFormationReply[kStyles][5] = {
    {{3, "трое в центре не дали им спокойно играть в пас"},
     {-4, "двое в центре против троих: мяч был у соперника"},
     {4, "двое опорных закрыли передачи в центр"},
     {2, "пятеро в середине быстро возвращали мяч"},
     {-1, "сзади людей хватало, а в середине нет"}},
    {{1, "опорный успевал перехватить первую передачу"},
     {0, "линии держались ровно"},
     {4, "двое опорных гасили контратаки в самом начале"},
     {-4, "за крайними было пусто, туда соперник и убегал"},
     {2, "пятеро сзади встречали быстрые выпады"}},
    {{0, "выходили из-под прессинга через раз"},
     {4, "двое нападающих ждали длинный пас за их спинами"},
     {-1, "одному впереди не за кого было зацепиться"},
     {2, "трое центральных помогали выйти из-под прессинга"},
     {1, "лишний защитник помогал начинать атаки"}},
    {{0, "крайние защитники справлялись без помощи"},
     {3, "каждый фланг закрывали вдвоём"},
     {1, "крайние полузащитники возвращались"},
     {-4, "на каждом фланге один оставался против двоих"},
     {4, "трое центральных выигрывали навесы"}},
    {{3, "трое впереди заняли всю их линию обороны"},
     {0, "двое впереди боролись с пятью"},
     {3, "игрок между линиями находил свободное место"},
     {2, "лишний человек в середине: мяч был у вас"},
     {-4, "пятеро ваших защитников стерегли одного нападающего"}},
    {{-1, "двое центральных проигрывали верховую борьбу"},
     {0, "верховая борьба шла на равных"},
     {1, "опорные собирали часть отскоков"},
     {3, "трое центральных выигрывали верх"},
     {4, "пятеро сзади не дали им ни одного лёгкого мяча"}},
};
constexpr Reply kMentalityReply[kStyles][3] = {
    {{-2, "сидели у своих ворот и отдали им мяч"},
     {2, "не проваливались и ждали ошибку"},
     {0, "атаковали, но и сзади оставляли место"}},
    {{1, "не дали им места для контратак"},
     {4, "атаковали, а сзади всегда оставались люди"},
     {-5, "все ушли вперёд, каждая потеря становилась контратакой"}},
    {{-4, "вас заперли у своих ворот"},
     {2, "у игрока с мячом всегда был свободный рядом"},
     {3, "за их линией оставалось пустое поле, и вы туда бежали"}},
    {{0, "встречали их у своей штрафной"},
     {2, "крайние защитники не убегали от своих"},
     {1, "их крайние защитники не успевали назад"}},
    {{-4, "вперёд почти никто не шёл, и соперник отсиделся"},
     {0, "у чужой штрафной не хватало одного человека"},
     {4, "у штрафной было много людей, оборона не выдержала"}},
    {{-2, "мяч раз за разом прилетал к вашей штрафной"},
     {2, "после длинных передач подбирали мяч первыми"},
     {1, "держали их подальше от своих ворот"}},
};
constexpr Reply kPressingReply[kStyles][3] = {
    {{-4, "их защитники спокойно начинали каждую атаку"},
     {1, "встречали их в середине поля"},
     {5, "накрывали защитников, и они ошибались у своих ворот"}},
    {{1, "стояли низко, бежать за спину было некуда"},
     {2, "отбирали в середине сразу после потери"},
     {-3, "один длинный пас, и весь прессинг оставался позади"}},
    {{1, "берегли силы, пока соперник бегал"},
     {1, "прессинговали по моменту"},
     {-2, "бегали обе команды, на концовку сил не осталось"}},
    {{-2, "навешивали без помех"},
     {3, "накрывали подающего на фланге"},
     {1, "мешали им разогнаться"}},
    {{-2, "давали им спокойно вынести мяч"},
     {0, "после потери возвращались в середину"},
     {3, "возвращали мяч сразу после потери"}},
    {{-3, "дали спокойно целиться длинной передачей"},
     {1, "мешали им через раз"},
     {4, "не дали времени на длинный пас"}},
};
constexpr Reply kTempoReply[kStyles][3] = {
    {{-3, "пока вы разыгрывали, их линия успевала вернуться"},
     {0, "атаковали в обычном темпе"},
     {4, "быстрые передачи шли за спину их высокой линии"}},
    {{3, "терпеливо держали мяч, ловить им было нечего"},
     {1, "теряли мяч нечасто"},
     {-3, "спешили, теряли мяч и бежали назад"}},
    {{-5, "медлили с мячом, и его отбирали у ваших ворот"},
     {0, "успевали отдать пас через раз"},
     {5, "играли в одно касание, прессинг не успевал"}},
    {{-1, "давали им вернуться на свои места"},
     {0, "атаковали в обычном темпе"},
     {3, "быстро выходили в пустые зоны за их крайними"}},
    {{-3, "пока вы катали мяч, все вернулись за мяч"},
     {1, "меняли ритм, и появлялись моменты"},
     {3, "успевали раньше, чем соперник построится"}},
    {{3, "держали мяч на земле, вверху играть не пришлось"},
     {1, "не спешили расставаться с мячом"},
     {-2, "быстро теряли мяч, и он снова летел в штрафную"}},
};
constexpr Reply kWidthReply[kStyles][3] = {
    {{2, "сжали центр, где они играют в пас"},
     {0, "держали обычную ширину"},
     {-2, "растянулись, и в центре появились дыры"}},
    {{-2, "лезли в центр, где их больше всего"},
     {1, "искали место по всему полю"},
     {2, "растянули их ряды"}},
    {{-3, "в тесноте вас быстро накрывали"},
     {0, "выходили из обороны через раз"},
     {3, "уходили от прессинга через фланг"}},
    {{-4, "края остались открытыми для навесов"},
     {1, "крайние успевали к своим"},
     {4, "ваши крайние прижали их фланги"}},
    {{-5, "упирались в центр, где стояло девять человек"},
     {0, "край использовали редко"},
     {5, "растянули оборону по краям"}},
    {{3, "собирали отскоки в центре"},
     {0, "часть отскоков доставалась им"},
     {-2, "в центре некому было подбирать мяч"}},
};
const Reply& Answer3(int style, int control, int value) {
  style = Clamp(style, 0, kStyles - 1);
  value = Clamp(value, 0, ControlValues(control) - 1);
  switch (control) {
    case kFormation: return kFormationReply[style][value];
    case kMentality: return kMentalityReply[style][value];
    case kPressing: return kPressingReply[style][value];
    case kTempo: return kTempoReply[style][value];
    default: return kWidthReply[style][value];
  }
}
constexpr int kReadyToPress = 66;  // freshness a high press needs
std::string Percent(int v) { return std::to_string(v) + "%"; }
void SortFactors(std::vector<Factor>& f) {
  std::stable_sort(f.begin(), f.end(), [](const Factor& a, const Factor& b) {
    return std::abs(a.value) > std::abs(b.value);
  });
}
}  // namespace
const char* StyleName(int style) {
  static const char* names[kStyles] = {"Владение мячом", "Контратаки", "Высокий прессинг",
                                       "Фланги и навесы", "Глухая оборона", "Длинный пас"};
  return names[Clamp(style, 0, kStyles - 1)];
}
const char* StyleClue(int style) {
  static const char* text[kStyles] = {
      "Мяч у них больше половины матча. Атаки начинают от вратаря коротким пасом, защитники стоят у центра поля.",
      "Отдают мяч и ждут. Почти все голы забивают после перехвата.",
      "Накрывают защитников с первых секунд. После 70-й минуты заметно садятся.",
      "Крайние защитники всё время впереди, навес идёт за навесом.",
      "За мячом остаются девять человек. Пропускают мало, но и забивают редко.",
      "Вратарь и защитники сразу бьют на высокого нападающего, остальные ждут отскок."};
  return text[Clamp(style, 0, kStyles - 1)];
}
const char* StyleDanger(int style) {
  static const char* text[kStyles] = {
      "Если дать им мяч и время, вы будете бегать весь матч.",
      "Любая потеря, когда ваши ушли вперёд, — выход к воротам.",
      "Отбирают мяч у чужой штрафной. Медлить с пасом нельзя.",
      "Навесы с двух сторон и двое на дальней штанге.",
      "Стандарты и одна контратака за тайм.",
      "Борьба вверху и второй мяч у вашей штрафной."};
  return text[Clamp(style, 0, kStyles - 1)];
}
const char* StyleWeakness(int style) {
  static const char* text[kStyles] = {
      "Много места за спиной защитников. Под давлением ошибаются.",
      "Сами атаку строить не умеют, если вокруг хватает людей.",
      "За их линией пусто, а края прикрыты слабо.",
      "Пустые зоны за крайними. Навес сложно подать под давлением.",
      "Сбоку людей мало. Не любят, когда мяч сразу отбирают обратно.",
      "Без времени на длинный пас теряются. На земле слабее."};
  return text[Clamp(style, 0, kStyles - 1)];
}
int StyleFormation(int style) {
  static const int f[kStyles] = {0, 1, 2, 0, 4, 1};
  return f[Clamp(style, 0, kStyles - 1)];
}
int StyleFor(int club, float opponentStrength, float ownStrength) {
  std::uint32_t h = std::uint32_t(club) * 2654435761u;
  h ^= h >> 15;
  const float gap = opponentStrength - ownStrength;
  static const int weak[3] = {kDeepBlock, kCounter, kLongBall};
  static const int strong[3] = {kPossession, kHighPress, kWings};
  if (gap <= -.06f)
    return weak[h % 3];
  if (gap >= .06f)
    return strong[h % 3];
  return int(h % kStyles);
}
std::vector<std::pair<std::string, float>> StyleTactics(int style, bool chasing) {
  // mentality, pressing, tempo, width of a club that plays this way.
  static const int plan[kStyles][4] = {{1, 1, 0, 1}, {0, 0, 2, 1}, {2, 2, 2, 1},
                                       {1, 1, 1, 2}, {0, 0, 1, 0}, {1, 1, 2, 1}};
  Profile p;
  const int* v = plan[Clamp(style, 0, kStyles - 1)];
  p.mentality = chasing ? 2 : v[0];
  p.pressing = chasing ? std::max(1, v[1]) : v[1];
  p.tempo = v[2];
  p.width = v[3];
  return TacticValues(p);
}
int Plan::Get(int control) const {
  const int v[kControls] = {formation, mentality, pressing, tempo, width};
  return v[Clamp(control, 0, kControls - 1)];
}
void Plan::Set(int control, int value) {
  int* v[kControls] = {&formation, &mentality, &pressing, &tempo, &width};
  *v[Clamp(control, 0, kControls - 1)] = Clamp(value, 0, ControlValues(control) - 1);
}
const char* ControlName(int control) {
  static const char* names[kControls] = {"Схема", "Настрой", "Прессинг", "Темп", "Ширина"};
  return names[Clamp(control, 0, kControls - 1)];
}
const char* ControlValue(int control, int value) {
  static const char* v[4][3] = {{"оборона", "баланс", "атака"},
                                {"низкий", "средний", "высокий"},
                                {"медленный", "средний", "быстрый"},
                                {"узко", "средне", "широко"}};
  return control == kFormation ? FormationName(value)
                               : v[Clamp(control, 1, 4) - 1][Clamp(value, 0, 2)];
}
int ControlValues(int control) { return control == kFormation ? kFormations : 3; }
Plan PlanOf(const Profile& p) {
  Plan plan;
  plan.formation = p.formation;
  plan.mentality = p.mentality;
  plan.pressing = p.pressing;
  plan.tempo = p.tempo;
  plan.width = p.width;
  plan.mark = p.mark;
  return plan;
}
int AnswerValue(int style, int control, int value) { return Answer3(style, control, value).value; }
const char* AnswerWhy(int style, int control, int value) { return Answer3(style, control, value).why; }
int BestAnswer(int style, int control) {
  int best = 0;
  for (int v = 1; v < ControlValues(control); v++)
    if (AnswerValue(style, control, v) > AnswerValue(style, control, best))
      best = v;
  return best;
}
int WorstAnswer(int style, int control) {
  int worst = 0;
  for (int v = 1; v < ControlValues(control); v++)
    if (AnswerValue(style, control, v) < AnswerValue(style, control, worst))
      worst = v;
  return worst;
}
Verdict Judge(const Profile& p, const Plan& plan, const Rival& rival, const Eleven& e, int talkValue) {
  Verdict v;
  auto add = [&](int value, const std::string& name, const std::string& why) {
    if (value)
      v.factors.push_back({value, name, why});
    v.total += value;
  };
  const float skill = 1.f + .04f * p.coachSkill[kSkillTactics];
  for (int c = 0; c < kControls; c++) {
    int value = AnswerValue(rival.style, c, plan.Get(c));
    std::string why = AnswerWhy(rival.style, c, plan.Get(c));
    if (value > 0)
      value = int(std::lround(value * skill));
    if (c == kPressing && plan.pressing == 2 && e.freshness < kReadyToPress) {
      value = std::min(value, 0) - 1 - (kReadyToPress - e.freshness) / 4;
      why = "на высокий прессинг не хватило сил: свежесть " + Percent(e.freshness);
    }
    add(value, std::string(ControlName(c)) + ": " + ControlValue(c, plan.Get(c)), why);
  }
  // The other bench thinks too, and it reads a plan that never changes.
  add(-Clamp(14 + int(std::lround((rival.strength - .70f) * 30.f)), 10, 18), "План соперника",
      "тренер соперника тоже готовился к вам");
  if (p.samePlan >= 2)
    add(-std::min(7, 2 * (p.samePlan - 1)), "Предсказуемость",
        "так же вы играли прошлые матчи, соперник был готов");
  const int known = p.known[Clamp(plan.formation, 0, kFormations - 1)];
  add(known >= 85 ? 2 : -(85 - known) / 10, "Сыгранность в схеме",
      known >= 85 ? "каждый знал своё место" : "схему отработали на " + Percent(known) + ", люди путали места");
  add(Clamp((e.freshness - 76) / 3, -13, 6), "Свежесть",
      e.freshness >= 76 ? "силы были до последней минуты: " + Percent(e.freshness)
                        : "вышли уставшими: свежесть состава " + Percent(e.freshness));
  add(Clamp((p.morale - 60) / 6, -8, 6), "Настроение",
      p.morale >= 60 ? "команда верила в себя" : "команда играла с опущенными головами");
  add(-std::min(10, std::max(0, e.best - e.rating) * 2 + e.misplaced * 2), "Состав",
      e.misplaced > 0 ? "игроков не на своём месте: " + std::to_string(e.misplaced)
                      : "на скамейке остались те, кто сейчас сильнее");
  static const bool attack[kStyles] = {false, true, true, false, true, false};
  const int prep = attack[Clamp(rival.style, 0, kStyles - 1)] ? p.prepAttack : p.prepDefence;
  add(Clamp((prep - 45) / 7, -5, 7), "Тренировки",
      std::string(attack[Clamp(rival.style, 0, kStyles - 1)] ? "атаку" : "оборону") +
          (prep >= 45 ? " отработали к этому матчу" : " на этой неделе почти не отрабатывали"));
  add(p.setPieces / (rival.style == kDeepBlock ? 14 : 22), "Стандарты",
      "разученные угловые и штрафные принесли моменты");
  if (plan.mark) {
    const bool star = rival.star >= rival.average + 5;
    add(star ? 4 : -2, "Личная опека",
        star ? Surname(rival.starName) + " весь матч играл с опекуном за спиной"
             : "опекать было некого, а своего игрока вы потеряли");
  } else if (rival.star >= rival.average + 8)
    add(-2, "Лидер соперника", Surname(rival.starName) + " играл без опеки");
  add(talkValue, "Слова в раздевалке",
      talkValue > 0 ? "вы нашли нужный тон" : "тон не подошёл к настроению команды");
  SortFactors(v.factors);
  return v;
}
// ---- the dressing room ---------------------------------------------------------------------
Mood MoodBefore(const Profile& p, float own, float rival) {
  if (p.morale < 45 || p.streak <= -2)
    return kDown;
  if (own >= rival + .04f && p.streak >= 1)
    return kRelaxed;
  if (own <= rival - .04f)
    return kNervous;
  return p.streak == -1 ? kDown : kFocused;
}
const char* MoodText(Mood mood) {
  switch (mood) {
    case kRelaxed: return "В раздевалке шутят. Соперник слабее, прошлый матч выиграли.";
    case kNervous: return "В раздевалке тихо. Соперник сильнее, кто-то третий раз перевязывает бутсы.";
    case kDown: return "Головы опущены. Прошлое поражение ещё не забыли.";
    default: return "Команда собрана, каждый занят своим делом.";
  }
}
int TalkValue(Mood mood, int talk) {
  static const int v[4][3] = {{2, 2, -1}, {-1, -2, 5}, {5, 1, -4}, {1, 5, -5}};
  return talk < 0 || talk > 2 ? (mood == kFocused ? 0 : -2) : v[mood][talk];
}
const char* TalkWhy(Mood mood, int talk) {
  static const char* t[4][3] = {
      {"Спокойный разбор. Команда вышла собранной", "Вышли с огнём в глазах",
       "Крик был лишним: все и так были готовы"},
      {"Вас слушали вполуха", "Похлопали и продолжили шутить", "Улыбки пропали. Вышли злыми"},
      {"Вы показали, что соперника можно обыграть. Плечи расправились",
       "Стало чуть легче, но волнение осталось", "Крик добавил страха"},
      {"Выслушали молча", "Вспомнили, ради кого играют. Встали все", "После крика стало совсем тихо"}};
  return talk < 0 || talk > 2 ? "Команда вышла без установки" : t[mood][talk];
}
Mood MoodAtBreak(int diff, float own, float rival, int morale) {
  if (diff > 0)
    return kRelaxed;
  if (diff == 0)
    return own <= rival - .04f ? kNervous : kFocused;
  return own >= rival + .02f && morale >= 45 ? kRelaxed : kDown;
}
const char* BreakText(Mood mood, int diff) {
  if (mood == kRelaxed)
    return diff > 0 ? "Перерыв, вы впереди. Двое уже обсуждают вечер, помощник качает головой."
                    : "Перерыв, вы проигрываете команде слабее. Кто-то пожимает плечами: «Ещё забьём».";
  if (mood == kNervous)
    return "Перерыв, ничья с сильным соперником. Игроки молчат и смотрят на вас.";
  if (mood == kDown)
    return "Перерыв, вы проигрываете. Вратарь сидит, закрыв лицо полотенцем.";
  return "Перерыв, ничья. Команда пьёт воду и ждёт ваших слов.";
}
// ---- the week ------------------------------------------------------------------------------
const char* OfficeName(int office) {
  static const char* n[kOffices] = {"Разбор соперника", "Разговор с командой", "Восстановление"};
  return n[Clamp(office, 0, kOffices - 1)];
}
const char* OfficeNote(int office) {
  static const char* n[kOffices] = {"Откроет стиль, опасность и слабое место соперника",
                                    "Поднимет настроение, если оно упало",
                                    "Вернёт силы самым уставшим"};
  return n[Clamp(office, 0, kOffices - 1)];
}
bool DoOffice(Profile& p, int office, int rivalClub, std::string& message) {
  if (p.mode != kCoach || office < 0 || office >= kOffices)
    return false;
  if (p.daysToMatch == 0) {
    message = "Сегодня матч: время вышло";
    return false;
  }
  if (p.officeToday) {
    message = "Сегодня вы уже заняты. Следующее дело — завтра";
    return false;
  }
  if (office == kStudy) {
    if (p.scouted == rivalClub) {
      message = "Соперник уже разобран";
      return false;
    }
    p.scouted = rivalClub;
    AddCoachXp(p, kSkillAnalysis, 30);
    message = "Соперник разобран: смотрите вкладку «Тактика»";
  } else if (office == kTalkToSquad) {
    const int gain = p.morale < 45 ? 12 : p.morale < 65 ? 7 : 2;
    Add(p.morale, gain + p.coachSkill[kSkillMotivation] / 2);
    AddCoachXp(p, kSkillMotivation, 20);
    message = gain > 2 ? "Поговорили начистоту. Настроение " + Percent(p.morale)
                       : "Говорить было не о чем: команда и так в настроении";
  } else {
    AddCoachXp(p, kSkillFitness, 25);
    message = "Массаж, бассейн и сон. Самые уставшие вернули силы";
  }
  p.officeToday = 1 + office;
  return true;
}
const char* CoachSkillName(int skill) {
  static const char* n[kCoachSkills] = {"Тактика", "Мотивация", "Физподготовка", "Анализ"};
  return n[Clamp(skill, 0, kCoachSkills - 1)];
}
const char* CoachSkillNote(int skill) {
  static const char* n[kCoachSkills] = {
      "Верный план даёт больше", "Нужные слова действуют сильнее",
      "Игроки меньше устают в матче", "Без разбора: схема соперника с 3-го уровня, стиль с 7-го"};
  return n[Clamp(skill, 0, kCoachSkills - 1)];
}
int AddCoachXp(Profile& p, int skill, int amount) {
  if (skill < 0 || skill >= kCoachSkills || amount <= 0 || p.coachSkill[skill] >= 10)
    return 0;
  int levels = 0;
  p.coachXp[skill] += amount;
  while (p.coachSkill[skill] < 10 && p.coachXp[skill] >= 60 + 30 * p.coachSkill[skill]) {
    p.coachXp[skill] -= 60 + 30 * p.coachSkill[skill];
    ++p.coachSkill[skill];
    ++levels;
  }
  if (p.coachSkill[skill] >= 10)
    p.coachXp[skill] = 0;
  return levels;
}
int EnergyAfterDay(const Profile& p, int energy, int focus, bool trained, int office) {
  int gain = 10 + p.coachSkill[kSkillFitness] / 2;
  if (trained)
    gain += focus == kFocusRest ? 9 : focus == kFocusFitness ? -2 : -6;
  if (office == 1 + kRecovery && energy < 75)
    gain += 11;
  return Clamp(energy + gain, 5, 100);
}
int EnergyAfterMatch(const Profile& p, int energy, const Plan& plan, int minutes) {
  const float full = 35.f + 5.f * plan.pressing + 3.f * plan.tempo;
  const float cost = full * (1.f - .02f * p.coachSkill[kSkillFitness] - .0018f * p.stamina) * float(minutes) / 90.f;
  return Clamp(energy - int(std::lround(cost)), 5, 100);
}
// ---- the match from the touchline ------------------------------------------------------------
namespace {
constexpr int kStops[5] = {30, 45, 60, 75, 90};
enum CaseId { kCasePlan = 1, kCaseTalk, kCaseShift, kCaseTired, kCaseCard, kCasePenalty, kCaseInjury,
              kCaseBehind, kCaseLead, kCaseAllIn, kCaseLevel, kCaseCalm };
float Goals(const Touchline& t, const Profile& p, bool ours) {
  const float d = t.own - t.other + (t.home ? .015f : -.015f) + TouchlineEdge(t, p) / 100.f;
  const float open = t.stage >= 4 && t.plan.mentality == 2 && t.goals < t.conceded ? 1.3f : 1.f;
  return open * std::clamp(ours ? 1.35f + d * 3.9f : 1.3f - d * 3.9f, .2f, 4.f);
}
int Shots(const Touchline& t, const Profile& p, bool ours) {
  return std::max(ours ? t.goals : t.conceded,
                  int(std::lround(Goals(t, p, ours) * 7.5f * t.minute / 90.f)));
}
void Say(Touchline& t, int minute, int kind, const std::string& text) {
  t.feed.push_back({minute, kind, text});
}
std::string Name(const Touchline& t, int i) {
  return i >= 0 && i < int(t.names.size()) ? Surname(t.names[i]) : std::string("игрок");
}
int Scorer(Touchline& t) {  // mostly the front of the eleven
  const int n = int(t.names.size());
  if (n < 11)
    return std::max(0, n - 1);
  const int r = Roll(t.seed, 0, 99);
  return r < 62 ? Roll(t.seed, 8, 10) : r < 92 ? Roll(t.seed, 5, 8) : Roll(t.seed, 1, 4);
}
const Factor* Reason(const Verdict& v, bool good, std::uint32_t& seed) {
  std::vector<const Factor*> fit;
  for (const auto& f : v.factors)
    if ((good ? f.value >= 2 : f.value <= -2) && f.name.find(": ") != std::string::npos)
      fit.push_back(&f);
  return fit.empty() ? nullptr : fit[size_t(Roll(seed, 0, std::min(int(fit.size()), 3) - 1))];
}
std::string Capital(std::string s) {  // first Russian letter (two bytes) to upper case
  if (s.size() < 2)
    return s;
  const unsigned char a = s[0], b = s[1];
  if (a == 0xD0 && b >= 0xB0 && b <= 0xBF)
    s[1] = char(b - 0x20);
  else if (a == 0xD1 && b >= 0x80 && b <= 0x8F) {
    s[0] = char(0xD0);
    s[1] = char(b + 0x20);
  }
  return s;
}
void Goal(Touchline& t, const Profile& p, int minute, bool ours) {
  const Verdict v = Judge(p, t.plan, t.rival, t.eleven, t.talk);
  const Factor* f = Reason(v, ours, t.seed);
  if (ours) {
    ++t.goals;
    Say(t, minute, 1, "Гол! " + Name(t, Scorer(t)) + ". " +
                          (f ? Capital(f->why) : "Отскок в штрафной, удар с пяти метров"));
  } else {
    ++t.conceded;
    Say(t, minute, 2, "Пропустили. " + (f ? Capital(f->why) : "Точный удар из-за штрафной"));
  }
}
void Push(Case& c, const std::string& choice, int effect, int action, const std::string& outcome) {
  c.choices.push_back(choice);
  c.effect.push_back(effect);
  c.action.push_back(action);
  c.outcome.push_back(outcome);
}
// The answers come in a random order, so that the first one is not always the right one.
void Shuffle(Case& c, std::uint32_t& seed) {
  const int n = int(c.choices.size());
  for (int i = n - 1; i > 0; i--) {
    const int j = Roll(seed, 0, i);
    std::swap(c.choices[i], c.choices[j]);
    std::swap(c.effect[i], c.effect[j]);
    std::swap(c.action[i], c.action[j]);
    std::swap(c.outcome[i], c.outcome[j]);
  }
}
std::string Setting(int control, int value) {
  return std::string(ControlName(control)) + ": " + ControlValue(control, value);
}
// Control whose change would help most (what: +1) or hurt most (what: -1); live: no formation.
int Lever(const Touchline& t, int what, int except, int& gain) {
  int found = -1;
  gain = 0;
  for (int c = t.live ? int(kMentality) : int(kFormation); c < kControls; c++) {
    if (c == except)
      continue;
    const int now = AnswerValue(t.rival.style, c, t.plan.Get(c));
    const int to = AnswerValue(t.rival.style, c,
                               what > 0 ? BestAnswer(t.rival.style, c) : WorstAnswer(t.rival.style, c));
    const int d = what > 0 ? to - now : now - to;
    if (d > gain) {
      gain = d;
      found = c;
    }
  }
  return found;
}
bool PlanCase(Touchline& t, Case& c) {
  int gain = 0;
  const int at = Lever(t, 1, -1, gain);
  if (at < 0 || gain < 4)
    return false;
  const int now = t.plan.Get(at), best = BestAnswer(t.rival.style, at);
  c.id = kCasePlan;
  c.title = "План не работает";
  c.text = std::string("Помощник показывает записи: ") + AnswerWhy(t.rival.style, at, now) + ".";
  Push(c, Setting(at, best), 0, at * 10 + best, "Перестроились. Игра выровнялась");
  int second = -1;
  for (int v = 0; v < ControlValues(at); v++)
    if (v != now && v != best &&
        (second < 0 || AnswerValue(t.rival.style, at, v) < AnswerValue(t.rival.style, at, second)))
      second = v;
  if (second >= 0)
    Push(c, Setting(at, second), 0, at * 10 + second,
         AnswerValue(t.rival.style, at, second) > AnswerValue(t.rival.style, at, now)
             ? "Стало чуть лучше"
             : "Лучше не стало");
  Push(c, "Ничего не менять", 0, -1, "Играем по плану. Пока без перемен");
  return true;
}
void TalkCase(Touchline& t, const Profile& p, Case& c) {
  const int diff = t.goals - t.conceded;
  const Mood mood = MoodAtBreak(diff, t.own, t.other, p.morale);
  static const char* words[3] = {"Спокойно разобрать ошибки", "«Трибуны верят в вас»",
                                 "Жёстко: «Соберитесь!»"};
  c.id = kCaseTalk;
  c.title = "Перерыв";
  c.text = BreakText(mood, diff);
  for (int i = 0; i < 3; i++)
    Push(c, words[i], TalkValue(mood, i), -1, TalkWhy(mood, i));
}
bool ShiftCase(Touchline& t, Case& c) {
  static const int next[kStyles] = {kWings, kHighPress, kLongBall, kLongBall, kCounter, kHighPress};
  static const char* text[kStyles] = {
      "Соперник выпустил третьего полузащитника и держит мяч.",
      "Соперник отошёл назад и ждёт вашей ошибки.",
      "Соперник поднялся выше и прессингует ваших защитников.",
      "Соперник сменил крайних. Навес за навесом.",
      "Соперник убрал нападающего и поставил пятого защитника.",
      "Соперник выпустил второго высокого нападающего и перешёл на длинный пас."};
  t.rival.style = next[t.rival.style];
  int gain = 0, loss = 0;
  const int good = Lever(t, 1, -1, gain), bad = Lever(t, -1, good, loss);
  if (good < 0 || bad < 0)
    return false;
  const int best = BestAnswer(t.rival.style, good), worst = WorstAnswer(t.rival.style, bad);
  c.id = kCaseShift;
  c.title = "Соперник перестроился";
  c.text = text[t.rival.style];
  Push(c, Setting(good, best), 0, good * 10 + best, "Ответ готов: их новая идея не проходит");
  Push(c, Setting(bad, worst), 0, bad * 10 + worst, "Им только этого и надо было");
  Push(c, "Оставить как есть", 0, -1, "Терпим и держимся своего плана");
  return true;
}
bool TiredCase(Touchline& t, Case& c) {
  if (t.names.size() < 11 || t.energy.size() < 11 || t.bench.size() < 2 || t.subs >= 5)
    return false;
  int who = 1;
  for (int i = 2; i < 11; i++)
    if (t.energy[i] < t.energy[who])
      who = i;
  const int left = Clamp(t.energy[who] - 38, 8, 60);
  if (left > 42)
    return false;
  const int rating = t.ratings.size() >= 11 ? t.ratings[who] : 72;
  // A fresh man who is weaker, and a stronger one who is short of breath himself.
  const int freshRating = rating - Roll(t.seed, 2, 5), freshEnergy = Roll(t.seed, 88, 100);
  const int classRating = rating + Roll(t.seed, 0, 3), classEnergy = Roll(t.seed, 40, 78);
  auto worth = [&](int r, int e) { return (r - rating) / 2 + (e - left) / 12; };
  c.id = kCaseTired;
  c.title = "Замена";
  c.text = Name(t, who) + " показывает на скамейку: силы " + Percent(left) + ". Рейтинг " +
           std::to_string(rating) + ".";
  Push(c, Surname(t.bench[0]) + ": рейтинг " + std::to_string(freshRating) + ", силы " + Percent(freshEnergy),
       worth(freshRating, freshEnergy), -1, Surname(t.bench[0]) + " вышел и сразу прибавил скорости");
  Push(c, Surname(t.bench[1]) + ": рейтинг " + std::to_string(classRating) + ", силы " + Percent(classEnergy),
       worth(classRating, classEnergy), -1, Surname(t.bench[1]) + " вышел: мастер, но не самый свежий");
  Push(c, "Пусть доигрывает", -4, -1, Name(t, who) + " дошёл пешком до своей позиции");
  return true;
}
void CardCase(Touchline& t, Case& c) {
  const int who = Roll(t.seed, 1, 4), fouls = Roll(t.seed, 1, 4);
  const bool hot = fouls >= 3;
  const bool red = Roll(t.seed, 0, 99) < (hot ? 60 : 8);
  c.id = kCaseCard;
  c.title = "Жёлтая карточка";
  c.text = Name(t, who) + " получил жёлтую. Фолов у него: " + std::to_string(fouls) +
           (hot ? ". Судья уже показывал: ещё один — и красная." : ". Играет спокойно.");
  Push(c, "Заменить", -1, -1, "Замена. Риска больше нет");
  Push(c, "Попросить не лезть в отбор", -2, -1, Name(t, who) + " отступает, вингеру стало легче");
  Push(c, "Оставить как есть", red ? -12 : 1, -1,
       red ? "Вторая жёлтая! " + Name(t, who) + " удалён, вас десять"
           : Name(t, who) + " доиграл аккуратно");
}
bool PenaltyCase(Touchline& t, Case& c) {
  if (t.names.size() < 11 || t.energy.size() < 11 || t.ratings.size() < 11)
    return false;
  c.id = kCasePenalty;
  c.title = "Пенальти!";
  c.text = "Защитник сыграл рукой в своей штрафной. К мячу просятся трое.";
  int used[3] = {10, 9, 7};
  for (int i : used) {
    const int left = Clamp(t.energy[i] - t.minute / 3 + Roll(t.seed, -14, 6), 10, 95);
    const int chance = Clamp(46 + (t.ratings[i] - 62) + (left - 55) * 2 / 5, 35, 92);
    const bool goal = Roll(t.seed, 0, 99) < chance;
    Push(c, Name(t, i) + ": удар " + std::to_string(t.ratings[i]) + ", силы " + Percent(left),
         goal ? 100 + chance : -100 + chance, -1,
         goal ? "Гол! " + Name(t, i) + " бьёт в угол, вратарь прыгнул в другой"
              : Name(t, i) + (left < 45 ? " бьёт на тяжёлых ногах. Вратарь тащит"
                                        : " бьёт рядом со штангой. Мимо"));
  }
  return true;
}
bool InjuryCase(Touchline& t, Case& c) {
  if (t.bench.size() < 2 || t.names.size() < 11)
    return false;
  const int who = Roll(t.seed, 1, 4);
  const bool breaks = Roll(t.seed, 0, 99) < 55;
  c.id = kCaseInjury;
  c.title = "Травма защитника";
  c.text = Name(t, who) + " держится за колено. Врач: «Ещё десять минут — максимум».";
  Push(c, Surname(t.bench[0]) + ", защитник, рейтинг пониже", -1, -1, "Каждый остался на своём месте");
  Push(c, Surname(t.bench[1]) + ", полузащитник, рейтинг повыше", -4, -1,
       "Полузащитник в обороне теряется при каждом забросе");
  Push(c, "Оставить на поле", breaks ? -7 : 1, -1,
       breaks ? Name(t, who) + " упал через пять минут, замену делали в спешке"
              : Name(t, who) + " размялся и доиграл");
  return true;
}
void BehindCase(Touchline& t, const Profile& p, Case& c) {
  const int ours = Shots(t, p, true), theirs = Shots(t, p, false);
  const bool works = ours > theirs;
  c.id = kCaseBehind;
  c.title = "Проигрываем";
  c.text = "Счёт " + std::to_string(t.goals) + ":" + std::to_string(t.conceded) +
           (t.live ? std::string()
                   : ", удары " + std::to_string(ours) + ":" + std::to_string(theirs)) +
           ". До конца полчаса.";
  Push(c, "Играть так же, гол придёт", works ? 3 : -3, -1,
       t.live ? (works ? "План верный, время ещё есть" : "План не работает, а время уходит")
       : works ? "Терпение. Моменты идут один за другим"
               : "Время уходит, а моментов нет");
  int gain = 0;
  const int at = Lever(t, 1, -1, gain);
  if (at >= 0) {
    const int best = BestAnswer(t.rival.style, at);
    Push(c, "Изменить план. " + Setting(at, best), works ? -2 : 1, at * 10 + best,
         works    ? "Сломали план, который работал"
         : t.live ? "Новый план бьёт в слабое место соперника"
                  : "Игра перевернулась: теперь давите вы");
  } else if (!t.live)
    Push(c, "Сменить нападающего", works ? 0 : 1, -1, "Свежий нападающий впереди");
  Push(c, "Всем вперёд уже сейчас", -4, t.live ? kMentality * 10 + 2 : -1, "Рано: впереди полчаса, а сзади пусто");
}
void LeadCase(Touchline& t, Case& c) {
  const bool legs = t.eleven.freshness >= 68;
  c.id = kCaseLead;
  c.title = "Удержать победу";
  c.text = "Впереди на один гол, соперник пошёл всеми силами. Свежесть вашей команды " +
           Percent(Clamp(t.eleven.freshness - 32, 5, 100)) + ".";
  Push(c, "Ловить на контратаках", legs ? 6 : -5, t.live ? kTempo * 10 + 2 : -1,
       !legs    ? "Бежать вперёд уже некому"
       : t.live ? "Сил на рывки хватает, за спиной у соперника свободно"
                : "Соперник раскрылся, и вы убегаете втроём");
  Push(c, "Встать впятером у штрафной", legs ? -3 : 5, t.live ? kMentality * 10 : -1,
       legs     ? "Сами отдали мяч и инициативу"
       : t.live ? "Плотно у своей штрафной: на большее сил уже нет"
                : "Плотно, без мест. Соперник бьёт издалека");
  Push(c, "Играть как играли", -1, -1, "Без перемен до последней минуты");
}
void AllInCase(Touchline& t, Case& c) {
  const bool legs = t.eleven.freshness >= 68;
  c.id = kCaseAllIn;
  c.title = "Четверть часа до конца";
  c.text = "Счёт " + std::to_string(t.goals) + ":" + std::to_string(t.conceded) +
           ". Свежесть команды " + Percent(Clamp(t.eleven.freshness - 32, 5, 100)) + ".";
  Push(c, "Навал: все вперёд", legs ? 6 : -3, kMentality * 10 + 2,
       !legs    ? "Сил на навал не осталось"
       : t.live ? "Сил на навал хватает"
                : "Защитники соперника выносят мяч куда попало");
  if (t.live)
    Push(c, "Подавать с флангов", legs ? 3 : 5, kWidth * 10 + 2, "Навесы не требуют сил на рывки");
  else
    Push(c, "Второй нападающий вместо защитника", legs ? 3 : 5, -1, "Впереди теперь двое, подают на каждого");
  Push(c, "Терпеливо искать момент", -4, -1, "Время против вас, а вы не торопитесь");
}
void LevelCase(Touchline& t, const Profile& p, Case& c) {
  const int ours = Shots(t, p, true), theirs = Shots(t, p, false);
  const bool press = ours > theirs;
  c.id = kCaseLevel;
  c.title = "Ничья за 15 минут до конца";
  c.text = (t.live ? "Счёт " + std::to_string(t.goals) + ":" + std::to_string(t.conceded)
                   : "Удары " + std::to_string(ours) + ":" + std::to_string(theirs)) +
           (t.own <= t.other - .04f ? ". Соперник сильнее, но нервничает."
            : t.own >= t.other + .04f ? ". От вас ждут победы."
                                      : ". Любой гол решит матч.");
  Push(c, "Рискнуть: атака", press ? 5 : -4, kMentality * 10 + 2,
       !press   ? "Раскрылись, когда соперник был сильнее"
       : t.live ? "Сил и класса хватает, чтобы дожать"
                : "Дожимаете: угловой за угловым");
  Push(c, "Удержать ничью", press ? -3 : 4, kMentality * 10,
       press    ? "Отдали инициативу, хотя могли победить"
       : t.live ? "Закрылись: в такой игре очко — хороший итог"
                : "Закрылись. Соперник ничего не находит");
  Push(c, "Ничего не менять", 0, -1, "Всё решит один момент");
}
void Ask(Touchline& t, const Profile& p) {
  Case c;
  const int diff = t.goals - t.conceded;
  bool ready = false;
  if (t.stage == 1) {
    ready = PlanCase(t, c);
    if (!ready && !t.live) {
      const int r = Roll(t.seed, 0, 2);
      ready = r == 0 ? PenaltyCase(t, c) : r == 1 ? InjuryCase(t, c) : (CardCase(t, c), true);
    }
    if (!ready && t.live)  // the plan works: the other coach is the first to move
      ready = ShiftCase(t, c);
  } else if (t.stage == 2) {
    TalkCase(t, p, c);
    ready = true;
  } else if (t.stage == 3) {
    const int r = Roll(t.seed, 0, 99);
    if (diff < 0 && r < 65)
      BehindCase(t, p, c), ready = true;
    if (!ready && !t.live && r % 2 == 0)
      ready = TiredCase(t, c);
    if (!ready)
      ready = ShiftCase(t, c);
  } else if (t.stage == 4) {
    if (diff == 1)
      LeadCase(t, c), ready = true;
    else if (diff == 0)
      LevelCase(t, p, c), ready = true;
    else if (diff < 0 && diff >= -2)
      AllInCase(t, c), ready = true;
    else if (!t.live)
      CardCase(t, c), ready = true;
  }
  if (!ready)
    c = Case{};
  c.minute = t.minute;
  if (c.id && c.id != kCaseTalk && c.id != kCasePenalty)
    Shuffle(c, t.seed);
  t.now = c;
}
}  // namespace
int TouchlineEdge(const Touchline& t, const Profile& p) {
  // Every further good decision adds less: the opponent plays football too.
  const float sum = float(Judge(p, t.plan, t.rival, t.eleven, t.talk).total + t.extra);
  return int(std::lround(22.f * std::tanh(sum / 26.f)));
}
void Kickoff(Touchline& t, const Profile& p, const Rival& rival, const Eleven& eleven, float own,
             bool home, int talkValue, bool live) {
  auto names = std::move(t.names), bench = std::move(t.bench);
  auto ratings = std::move(t.ratings), energy = std::move(t.energy);
  t = Touchline{};
  t.names = std::move(names);
  t.bench = std::move(bench);
  t.ratings = std::move(ratings);
  t.energy = std::move(energy);
  t.active = true;
  t.live = live;
  t.home = home;
  t.own = own;
  t.other = rival.strength;
  t.rival = rival;
  t.style = rival.style;
  t.eleven = eleven;
  t.talk = talkValue;
  t.plan = PlanOf(p);
  t.seed = p.seed ^ std::uint32_t(rival.club * 40503u + p.day * 2654435761u);
  Next(t.seed);
}
void PlayOn(Touchline& t, const Profile& p) {
  if (!t.active || t.finished || t.now.id)
    return;
  while (!t.finished && !t.now.id) {
    const int to = kStops[Clamp(t.stage, 0, 4)];
    for (int m = t.minute + 1; m <= to; m++) {
      t.minute = m;
      if (Roll(t.seed, 0, 9999) < int(Goals(t, p, true) / 90.f * 10000.f))
        Goal(t, p, m, true);
      if (Roll(t.seed, 0, 9999) < int(Goals(t, p, false) / 90.f * 10000.f))
        Goal(t, p, m, false);
    }
    ++t.stage;
    if (t.stage >= 5)
      t.finished = true;
    else
      Ask(t, p);
  }
}
void LiveStop(Touchline& t, const Profile& p, int minute, int goals, int conceded, int freshness) {
  if (!t.active || t.stage >= 4)
    return;
  t.minute = minute;
  t.goals = goals;
  t.conceded = conceded;
  if (freshness > 0)
    t.eleven.freshness = Clamp(freshness, 5, 100);
  ++t.stage;
  Ask(t, p);
}
std::string Answer(Touchline& t, Profile& p, int choice) {
  if (!t.now.id || choice < 0 || choice >= int(t.now.choices.size()))
    return "";
  const Case c = t.now;
  t.now = Case{};
  const int before = TouchlineEdge(t, p);
  int effect = c.effect[size_t(choice)];
  const int action = c.action[size_t(choice)];
  std::string line = c.outcome[size_t(choice)];
  int worth = 0;
  if (c.id == kCasePenalty) {
    // The value holds the chance of the taker: the choice is judged by it, not by the shot.
    const bool goal = effect > 0;
    int best = 0;
    for (int e : c.effect)
      best = std::max(best, (e > 0 ? e - 100 : e + 100));
    const int mine = goal ? effect - 100 : effect + 100;
    worth = mine >= best - 4 ? 2 : -2;
    if (goal)
      ++t.goals;
    Say(t, c.minute, goal ? 1 : 4, line);
    effect = 0;
  } else {
    if (action >= 0) {
      const int control = action / 10;
      if (!(t.live && control == kFormation))
        t.plan.Set(control, action % 10);
    }
    if (c.id == kCaseTalk) {
      if (effect > 0) {
        effect += p.coachSkill[kSkillMotivation] / 3;
        AddCoachXp(p, kSkillMotivation, 12);
      }
      Add(p.morale, effect > 2 ? 3 : effect < -2 ? -4 : 0);
    }
    t.extra += effect;
    if ((c.id == kCaseTired || c.id == kCaseInjury) && choice >= 0 && effect > -4)
      ++t.subs;
    if (effect <= -12)
      t.red = 1;
    worth = TouchlineEdge(t, p) - before;
    Say(t, c.minute, worth > 0 ? 3 : worth < 0 ? 4 : 0, line);
  }
  ++t.cases;
  if (worth > 0)
    ++t.good;
  if (worth)
    t.decisions.push_back({worth, std::to_string(c.minute) + "' " + c.title, line});
  return line;
}
// ---- after the match -------------------------------------------------------------------------
Report FinishCoachMatch(Profile& p, const Touchline& t, int gf, int ga) {
  Report r;
  r.gf = gf;
  r.ga = ga;
  const Verdict v = Judge(p, t.plan, t.rival, t.eleven, t.talk);
  const float gap = t.own - t.other;
  r.expected = gap >= .035f ? 2 : gap <= -.035f ? 0 : 1;
  const int result = gf > ga ? 2 : gf == ga ? 1 : 0;
  // The mark is for the decisions; the result itself moves it a little.
  int mine = 0;
  for (const auto& f : v.factors)
    if (f.name != "План соперника" && f.name != "Настроение")
      mine += f.value;
  for (const auto& d : t.decisions)
    mine += d.value / 2;
  r.rating = Clamp(56 + mine * 7 / 10 + (result - r.expected) * 6, 30, 100);
  r.factors = v.factors;
  r.factors.insert(r.factors.end(), t.decisions.begin(), t.decisions.end());
  r.factors.erase(std::remove_if(r.factors.begin(), r.factors.end(),
                                 [](const Factor& f) { return std::abs(f.value) < 2; }),
                  r.factors.end());
  SortFactors(r.factors);
  if (r.factors.size() > 8)
    r.factors.resize(8);
  // The coach's own work first, the other bench last.
  std::stable_partition(r.factors.begin(), r.factors.end(),
                        [](const Factor& f) { return f.name != "План соперника"; });
  // What was missed: the order that would have changed the most.
  int missed = 4, control = -1;
  for (int c = kMentality; c < kControls; c++) {
    const int gain = AnswerValue(t.rival.style, c, BestAnswer(t.rival.style, c)) -
                     AnswerValue(t.rival.style, c, t.plan.Get(c));
    if (gain > missed) {
      missed = gain;
      control = c;
    }
  }
  if (control >= 0) {
    const int best = BestAnswer(t.rival.style, control);
    r.lesson = std::string("Что помогло бы: ") + ControlName(control) + " — " + ControlValue(control, best);
    r.lessonWhy = AnswerWhy(t.rival.style, control, best);
  }
  // ---- consequences
  p.daysToMatch = kDaysBetweenMatches;
  p.sessionsToday = p.officeToday = 0;
  p.scouted = 0;
  (result == 2 ? p.wins : result == 1 ? p.draws : p.losses)++;
  p.streak = result == 2 ? std::max(1, p.streak + 1) : result == 0 ? std::min(-1, p.streak - 1) : 0;
  static const int trust[3][3] = {{-2, 4, 9}, {-5, 0, 5}, {-9, -3, 3}};  // [expected][result]
  Add(p.trust, trust[r.expected][result] + (r.rating >= 78 ? 1 : r.rating < 48 ? -2 : 0));
  Add(p.morale, result == 2 ? 7 : result == 1 ? (r.expected == 0 ? 3 : -1) : r.expected == 0 ? -4 : -8);
  p.coachSum += r.rating;
  ++p.coachGames;
  const int key = t.plan.formation * 81 + t.plan.mentality * 27 + t.plan.pressing * 9 +
                  t.plan.tempo * 3 + t.plan.width + 1;
  p.samePlan = key == p.lastPlan ? p.samePlan + 1 : 1;
  p.lastPlan = key;
  Add(p.known[Clamp(t.plan.formation, 0, kFormations - 1)], 7);
  for (int f = 0; f < kFormations; f++)
    if (f != t.plan.formation && p.known[f] > 25)
      p.known[f] -= 1;
  Add(p.prepAttack, -14);
  Add(p.prepDefence, -14);
  Add(p.setPieces, -8);
  Add(p.stamina, -6);
  int plan = 0;
  for (int c = 0; c < kControls; c++)
    plan += AnswerValue(t.rival.style, c, t.plan.Get(c));
  AddCoachXp(p, kSkillTactics, std::max(0, plan) * 3 + 6);
  if (t.talk > 2)
    AddCoachXp(p, kSkillMotivation, 10);
  p.talk = -1;
  r.line = std::string(result == 2 ? "Победа " : result == 0 ? "Поражение " : "Ничья ") +
           std::to_string(gf) + ":" + std::to_string(ga) + ". Оценка тренеру " + Tenths(r.rating);
  if (p.trust <= 8) {
    p.sacked = 1;
    r.line += ". Президент вызвал вас в кабинет: вы уволены";
  } else if (p.trust < 25)
    r.line += ". Президент недоволен: ещё пара таких матчей, и вас снимут";
  return r;
}
}  // namespace ufg::career
