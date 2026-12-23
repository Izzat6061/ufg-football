// UFG_MODIFIED_NOTICE: UFG Football 2027 footballer career rules, 2026-12-23.
#include "career_player.hpp"
#include <array>
#include <cmath>
#include "career_internal.hpp"

namespace ufg::career {
using namespace detail;
Status SquadStatus(const Profile& p) {
  return p.trust < 15 ? kOutside : p.trust < 35 ? kBench : p.trust < 55 ? kRotation
         : p.trust < 90 ? kStarter : kLeader;
}
const char* StatusName(Status s) {
  static const char* n[5] = {"Вне заявки", "Запасной", "Ротация", "Основа", "Лидер команды"};
  return n[Clamp(int(s), 0, 4)];
}
std::string StatusHint(const Profile& p, const std::string& rivalName, int rivalRating) {
  static const int next[4] = {15, 35, 55, 90};
  const Status s = SquadStatus(p);
  if (s == kLeader)
    return "";
  std::string text = "До статуса «" + std::string(StatusName(Status(s + 1))) + "»: доверие " +
                     std::to_string(p.trust) + " из " + std::to_string(next[s]);
  if (!rivalName.empty() && s < kStarter)
    text += ". Ваше место занимает " + rivalName + " (" + std::to_string(rivalRating) + ")";
  return text;
}
// ---- training ----------------------------------------------------------------------------------
const char* LoadName(int load) {
  static const char* n[kLoads] = {"Легко", "Обычно", "На пределе"};
  return n[Clamp(load, 0, kLoads - 1)];
}
int LoadEnergy(int load, int attribute) {
  static const int e[kLoads] = {12, kTrainingEnergy, 32};
  return e[Clamp(load, 0, kLoads - 1)] + (attribute == kPhysical ? 5 : 0);
}
int InjuryRisk(const Profile& p, int load) {
  if (load == kLight)
    return 0;
  const int tired = std::max(0, 55 - p.energy);
  const int risk = load == kHard ? 4 + tired / 2 : tired / 6;
  return Clamp(HasPerk(p, kPerkIron) ? risk / 2 : risk, 0, 35);
}
// ---- skills --------------------------------------------------------------------------------------
const char* PerkName(int perk) {
  static const char* n[kPerks] = {"Добивание", "Дальний удар", "Первое касание",
                                  "Рывок", "Видение поля", "Железное здоровье",
                                  "Игра головой", "Отбор", "Хладнокровие"};
  return n[Clamp(perk, 0, kPerks - 1)];
}
const char* PerkNote(int perk) {
  static const char* n[kPerks] = {
      "Удар точнее в штрафной", "Удар сильнее издали", "Мяч ближе к ноге после паса",
      "Быстрее первые десять метров", "Точнее длинный пас и пас в разрез",
      "Меньше травм, силы до конца матча", "Чаще выигрывает верховые мячи",
      "Чаще отбирает мяч без фола", "Не теряется в важный момент и на пенальти"};
  return n[Clamp(perk, 0, kPerks - 1)];
}
bool HasPerk(const Profile& p, int perk) { return p.perks & (1 << perk); }
int PerkPoints(const Profile& p) {
  int taken = 0;
  for (int i = 0; i < kPerks; i++)
    taken += HasPerk(p, i);
  return std::max(0, (Overall(p) - 69) / 3 - taken);
}
bool TakePerk(Profile& p, int perk, std::string& message) {
  if (perk < 0 || perk >= kPerks || HasPerk(p, perk))
    return false;
  if (PerkPoints(p) <= 0) {
    message = "Нет свободных очков. Следующее — на рейтинге " +
              std::to_string(72 + 3 * std::max(0, (Overall(p) - 69) / 3));
    return false;
  }
  p.perks |= 1 << perk;
  message = std::string("Новый навык: ") + PerkName(perk);
  return true;
}
int PerkBonus(int perks, const std::string& stat) {
  static const struct {
    int perk;
    const char* stat;
    int points;
  } table[] = {{kPerkFinisher, "technical_shot", 7},       {kPerkFinisher, "technical_volley", 7},
               {kPerkLongShot, "physical_shotpower", 9},   {kPerkLongShot, "technical_shot", 3},
               {kPerkFirstTouch, "technical_ballcontrol", 9}, {kPerkFirstTouch, "technical_dribble", 3},
               {kPerkBurst, "physical_acceleration", 9},   {kPerkBurst, "physical_agility", 4},
               {kPerkVision, "mental_vision", 9},          {kPerkVision, "technical_highpass", 6},
               {kPerkIron, "physical_stamina", 12},        {kPerkHeader, "technical_header", 12},
               {kPerkTackler, "technical_standingtackle", 8}, {kPerkTackler, "technical_slidingtackle", 8},
               {kPerkCold, "mental_calmness", 12},         {kPerkCold, "mental_offensivepositioning", 4}};
  int sum = 0;
  for (const auto& t : table)
    if ((perks & (1 << t.perk)) && stat == t.stat)
      sum += t.points;
  return sum;
}
// ---- staff ----------------------------------------------------------------------------------------
const char* StaffName(int who) {
  static const char* n[kStaff] = {"Личный тренер", "Физиотерапевт", "Психолог"};
  return n[Clamp(who, 0, kStaff - 1)];
}
const char* StaffNote(int who) {
  static const char* n[kStaff] = {"Опыт на тренировках: +12% за уровень",
                                  "Энергия за ночь: +5 за уровень, травмы короче",
                                  "Плохой матч меньше бьёт по настроению"};
  return n[Clamp(who, 0, kStaff - 1)];
}
std::int64_t StaffFee(const Profile& p, int who, int level) {
  if (level <= 0)
    return 0;
  static const int percent[4] = {0, 10, 22, 38};
  const std::int64_t base = std::max<std::int64_t>(2000, p.salary);
  return base * percent[Clamp(level, 0, 3)] / 100 * (who == kPsychologist ? 7 : 10) / 10;
}
bool HireStaff(Profile& p, int who, std::string& message) {
  if (who < 0 || who >= kStaff)
    return false;
  if (p.staff[who] >= 3) {
    p.staff[who] = 0;
    message = std::string(StaffName(who)) + ": договор закончен";
    return true;
  }
  const std::int64_t fee = StaffFee(p, who, p.staff[who] + 1);
  if (p.money < fee * 2) {
    message = "Не хватает денег: нужен запас на две недели";
    return false;
  }
  ++p.staff[who];
  message = std::string(StaffName(who)) + ": уровень " + std::to_string(p.staff[who]);
  return true;
}
// ---- the key moments -------------------------------------------------------------------------------
namespace {
enum Win { kNothing = 0, kScore, kCreate, kKeep, kStop, kWonFoul };
enum Lose { kMissed = 0, kLostBall, kCounterGoal, kBooked };
struct Option {
  const char* text;
  int attribute, hard;  // hard: the attribute that makes it an even chance
  int win, lose, perk;
  const char *good, *bad;
};
struct Scene {
  int group;  // 0 attack, 1 midfield, 2 defence
  const char* title;
  Option options[3];
};
constexpr Scene kScenes[] = {
    {0, "Вы убежали от защитника и выходите на вратаря.",
     {{"Бить в дальний угол", kShooting, 68, kScore, kMissed, kPerkFinisher,
       "Мяч прошёл под рукой вратаря в дальний угол", "Вратарь достал мяч кончиками пальцев"},
      {"Обвести вратаря", kDribbling, 74, kScore, kLostBall, kPerkFirstTouch,
       "Убрали вратаря и закатили в пустые ворота", "Вратарь лёг в ноги и забрал мяч"},
      {"Отдать партнёру рядом", kPassing, 60, kCreate, kLostBall, kPerkVision,
       "Партнёр один перед пустыми воротами", "Защитник вернулся и перехватил пас"}}},
    {0, "Мяч у вас на углу штрафной, перед вами двое.",
     {{"Пройти между ними", kDribbling, 80, kScore, kLostBall, kPerkFirstTouch,
       "Прошли обоих и пробили низом", "Второй защитник выбил мяч"},
      {"Подкрутить в дальнюю девятку", kShooting, 82, kScore, kMissed, kPerkLongShot,
       "Мяч обогнул вратаря и вошёл под перекладину", "Чуть выше перекладины"},
      {"Вернуть мяч назад", kPassing, 48, kKeep, kLostBall, -1,
       "Атака продолжается, мяч у ваших", "Пас неточный, соперник убегает"}}},
    {0, "Подача с фланга, вы между двумя центральными.",
     {{"Бить головой", kPhysical, 74, kScore, kMissed, kPerkHeader,
       "Выпрыгнули выше всех и пробили в угол", "Мяч ушёл рядом со штангой"},
      {"Скинуть партнёру под удар", kPassing, 68, kCreate, kLostBall, kPerkHeader,
       "Скидка точно на ногу партнёру", "Скидка попала к защитнику"},
      {"Уйти на ближнюю штангу", kPace, 72, kScore, kMissed, kPerkBurst,
       "Опередили защитника и подставили ногу", "Не хватило полшага"}}},
    {0, "Контратака, вас двое против двоих.",
     {{"Бежать самому", kPace, 76, kScore, kLostBall, kPerkBurst,
       "Убежали от обоих и пробили в ближний угол", "Защитник догнал и подставил корпус"},
      {"Пас в разрез партнёру", kPassing, 70, kCreate, kLostBall, kPerkVision,
       "Партнёр выскочил один на один", "Пас прочитали"},
      {"Подождать остальных", kDribbling, 50, kKeep, kLostBall, -1,
       "Сберегли мяч, команда подтянулась", "Пока ждали, мяч отобрали"}}},
    {0, "Мяч отскочил к вам, до ворот двадцать метров.",
     {{"Бить с лёта", kShooting, 80, kScore, kMissed, kPerkLongShot,
       "С лёта, от штанги в сетку", "Мяч улетел на трибуну"},
      {"Принять и сместиться", kDribbling, 66, kWonFoul, kLostBall, kPerkFirstTouch,
       "Вас сбили у штрафной: штрафной удар", "Приняли неудачно, мяч ушёл"},
      {"Пас на фланг", kPassing, 52, kKeep, kLostBall, -1,
       "Перевели на свободный фланг", "Пас слабый, соперник перехватил"}}},
    {0, "Вы спиной к воротам, защитник дышит в затылок.",
     {{"Развернуться и бить", kShooting, 76, kScore, kMissed, kPerkCold,
       "Разворот, удар, гол", "Удар пришёлся в защитника"},
      {"Прикрыть мяч корпусом", kPhysical, 62, kWonFoul, kLostBall, -1,
       "Защитник сфолил, штрафной у ворот", "Защитник оказался крепче"},
      {"Отдать в касание", kPassing, 60, kCreate, kLostBall, kPerkVision,
       "Партнёр вбежал в ваш пас и бьёт", "Никто не побежал, мяч потерян"}}},
    {1, "Вы с мячом в центре, перед вами свободное место.",
     {{"Пас в разрез", kPassing, 72, kCreate, kLostBall, kPerkVision,
       "Пас между двумя защитниками, партнёр один перед вратарём", "Защитник прочитал передачу"},
      {"Бежать с мячом", kDribbling, 68, kWonFoul, kLostBall, kPerkBurst,
       "Прошли двадцать метров и заработали штрафной", "Мяч отпустили далеко"},
      {"Пробить издали", kShooting, 84, kScore, kMissed, kPerkLongShot,
       "Мяч нырнул под перекладину", "Вратарь спокоен: мимо"}}},
    {1, "Вас прессингуют двое у своей штрафной.",
     {{"Развернуться между ними", kDribbling, 76, kKeep, kCounterGoal, kPerkFirstTouch,
       "Ушли от двоих, впереди пустое поле", "Мяч отобрали у вашей штрафной"},
      {"Отдать назад вратарю", kPassing, 50, kKeep, kCounterGoal, kPerkCold,
       "Вратарь начал атаку заново", "Пас короткий, нападающий уже на мяче"},
      {"Длинный пас на нападающего", kPassing, 74, kCreate, kLostBall, kPerkVision,
       "Мяч опустился точно за спину защитникам", "Длинный пас ушёл за боковую"}}},
    {1, "Штрафной, двадцать два метра.",
     {{"Бить через стенку", kShooting, 82, kScore, kMissed, kPerkLongShot,
       "Через стенку, в девятку", "Мяч в стенку"},
      {"Подать на дальнюю штангу", kPassing, 68, kCreate, kMissed, kPerkVision,
       "Подача на голову защитнику", "Вратарь вышел и забрал"},
      {"Разыграть коротко", kPassing, 54, kKeep, kLostBall, -1,
       "Разыграли и подошли ближе", "Соперник был к этому готов"}}},
    {1, "Соперник убегает в контратаку мимо вас.",
     {{"Догнать и отобрать", kPace, 70, kStop, kCounterGoal, kPerkBurst,
       "Догнали и чисто забрали мяч", "Не догнали"},
      {"Сфолить на ноге", kDefending, 44, kStop, kBooked, -1,
       "Атака остановлена, судья ограничился разговором", "Жёлтая карточка"},
      {"Закрыть зону у штрафной", kDefending, 66, kStop, kCounterGoal, kPerkTackler,
       "Встретили удар и заблокировали", "Удар прошёл мимо вас"}}},
    {1, "Партнёр подал угловой, мяч летит к вам на линию штрафной.",
     {{"Бить с лёта", kShooting, 82, kScore, kMissed, kPerkFinisher,
       "Низом через лес ног, гол", "Мяч попал в защитника"},
      {"Навесить ещё раз", kPassing, 66, kCreate, kLostBall, kPerkVision,
       "Второй навес пришёлся на свободного", "Защитник выбил мяч"},
      {"Остановить и начать заново", kDribbling, 46, kKeep, kLostBall, -1,
       "Мяч остался у вас", "Соперник выбежал и накрыл"}}},
    {2, "Вингер соперника бежит на вас один на один.",
     {{"Идти в отбор", kDefending, 74, kStop, kCounterGoal, kPerkTackler,
       "Чистый отбор", "Вингер прокинул мяч и ушёл"},
      {"Отступать и ждать помощи", kDefending, 58, kStop, kCounterGoal, kPerkCold,
       "Партнёр подоспел, вингер остановился", "Вингер успел подать, помощь опоздала"},
      {"Вытеснить корпусом", kPhysical, 70, kStop, kBooked, -1,
       "Вытеснили за линию", "Судья увидел толчок: жёлтая"}}},
    {2, "Навес в вашу штрафную, рядом высокий нападающий.",
     {{"Сыграть на опережение", kPhysical, 70, kStop, kCounterGoal, kPerkHeader,
       "Выбили мяч головой на тридцать метров", "Нападающий оказался выше"},
      {"Не дать ему прыгнуть", kPhysical, 64, kStop, kBooked, -1,
       "Нападающий не смог оторваться от земли", "Судья заметил руки: жёлтая"},
      {"Остаться на дальней штанге", kDefending, 66, kStop, kCounterGoal, kPerkCold,
       "Мяч пришёл туда, где вы стояли", "Мяч опустился перед вами"}}},
    {2, "Вы последний защитник, нападающий убегает.",
     {{"Подкат", kDefending, 78, kStop, kBooked, kPerkTackler,
       "Чистый подкат, стадион встал", "Не попали в мяч: фол и жёлтая"},
      {"Бежать рядом", kPace, 70, kStop, kCounterGoal, kPerkBurst,
       "Догнали и помешали пробить", "Он быстрее"},
      {"Сместить его к флангу", kDefending, 66, kStop, kCounterGoal, kPerkCold,
       "Оттеснили в угол поля", "Он сместился в центр и пробил"}}},
    {2, "Мяч у вас, впереди никто не прессингует.",
     {{"Длинный пас за спину", kPassing, 74, kCreate, kLostBall, kPerkVision,
       "Сорок метров точно на ход", "Мяч ушёл вратарю"},
      {"Пройти с мячом до центра", kDribbling, 66, kKeep, kCounterGoal, -1,
       "Прошли до центра, соперник растерялся", "Мяч отобрали, а сзади пусто"},
      {"Отдать ближнему", kPassing, 44, kKeep, kLostBall, -1,
       "Спокойный пас, мяч у ваших", "Ошибка на ровном месте"}}},
    {2, "Угловой у чужих ворот, вы пришли в штрафную.",
     {{"Рывок на ближнюю штангу", kPace, 76, kScore, kMissed, kPerkBurst,
       "Опередили всех и переправили в сетку", "Мяч пролетел перед вами"},
      {"Бить головой с одиннадцати метров", kPhysical, 78, kScore, kMissed, kPerkHeader,
       "Мощно, под перекладину", "Прямо в руки вратарю"},
      {"Поставить заслон партнёру", kPhysical, 62, kCreate, kMissed, -1,
       "Партнёр остался один и бьёт", "Судья остановил игру: фол"}}},
    {0, "Вратарь отбил удар партнёра, мяч катится к вам.",
     {{"Добить с хода", kShooting, 66, kScore, kMissed, kPerkFinisher,
       "Добили раньше защитников", "Спешка: мяч ушёл мимо"},
      {"Успеть первым и протолкнуть", kPace, 70, kScore, kMissed, kPerkBurst,
       "Опередили вратаря на полшага", "Вратарь накрыл мяч раньше"},
      {"Откатить под удар", kPassing, 58, kCreate, kLostBall, kPerkVision,
       "Партнёр бьёт с восьми метров", "Пас попал в ноги защитнику"}}},
    {0, "Защитник соперника ошибся в передаче, мяч между вами.",
     {{"Рвануть на перехват", kPace, 70, kScore, kLostBall, kPerkBurst,
       "Перехватили и убежали к воротам", "Он успел исправить ошибку"},
      {"Встретить корпусом", kPhysical, 68, kWonFoul, kLostBall, -1,
       "Он держал вас руками: штрафной", "Вы оттолкнули его, судья свистнул"},
      {"Закрыть пас вратарю", kDefending, 48, kKeep, kLostBall, kPerkTackler,
       "Он выбил за боковую, мяч ваш", "Он спокойно отдал вратарю"}}},
    {0, "Пенальти. Мяч у вас в руках.",
     {{"Сильно под перекладину", kShooting, 60, kScore, kMissed, kPerkCold,
       "Вратарь угадал, но не достал", "Выше ворот"},
      {"Низом в угол", kShooting, 56, kScore, kMissed, kPerkCold,
       "Мяч у самой штанги, вратарь в другом углу", "Вратарь прыгнул туда же"},
      {"Подсечь по центру", kDribbling, 72, kScore, kMissed, kPerkCold,
       "Вратарь уже лежал", "Вратарь остался стоять и взял мяч"}}},
    {0, "Партнёр прострелил вдоль ворот, мяч летит низом.",
     {{"Замкнуть в подкате", kPace, 72, kScore, kMissed, kPerkBurst,
       "Дотянулись и переправили в сетку", "Не хватило длины ноги"},
      {"Пропустить на партнёра", kPassing, 62, kCreate, kLostBall, kPerkVision,
       "Обманули всех, партнёр открыт", "За спиной никого не было"},
      {"Бить пяткой", kDribbling, 84, kScore, kMissed, kPerkFinisher,
       "Пяткой между ног вратарю", "Мяч прошёл под ногой"}}},
    {0, "Высокий мяч опускается к вам на линии штрафной, вы один.",
     {{"Принять на грудь и бить", kDribbling, 72, kScore, kLostBall, kPerkFirstTouch,
       "Мяч лёг под ногу, удар в угол", "Мяч отскочил к защитнику"},
      {"Бить с лёта", kShooting, 82, kScore, kMissed, kPerkLongShot,
       "В ближнюю девятку", "Срезали мяч за линию"},
      {"Скинуть головой набегающему", kPhysical, 60, kCreate, kLostBall, kPerkHeader,
       "Партнёр вбежал и бьёт в касание", "Скидка вышла слабой"}}},
    {0, "Защита соперника вышла высоко, партнёр готов отдать пас за спину.",
     {{"Бежать по прямой", kPace, 74, kScore, kLostBall, kPerkBurst,
       "Убежали со своей половины и забили", "Флаг: офсайд на полшага"},
      {"Подождать и рвануть позже", kDribbling, 64, kCreate, kLostBall, kPerkCold,
       "Вовремя: вы у ворот, рядом партнёр", "Пауза затянулась, пас не прошёл"},
      {"Открыться в ноги", kPassing, 50, kKeep, kLostBall, -1,
       "Приняли и удержали мяч", "Защитник сыграл на опережение"}}},
    {0, "Вратарь соперника долго держит мяч и ищет, кому отдать.",
     {{"Бежать на него", kPace, 68, kScore, kLostBall, kPerkBurst,
       "Он попал в вас, мяч отлетел в ворота", "Он успел выбить"},
      {"Перекрыть ближнего защитника", kDefending, 50, kKeep, kLostBall, kPerkTackler,
       "Он выбил в аут, мяч ваш", "Он нашёл другого"},
      {"Сберечь силы", kPhysical, 30, kKeep, kLostBall, -1,
       "Отдышались перед следующей атакой", "Соперник начал быструю атаку"}}},
    {0, "Вы на фланге, крайний защитник остался один.",
     {{"Обыграть на скорости", kPace, 72, kCreate, kLostBall, kPerkBurst,
       "Прошли по линии и прострелили", "Мяч ушёл за лицевую"},
      {"Сместиться и бить", kShooting, 78, kScore, kMissed, kPerkLongShot,
       "Сместились в центр и закрутили в дальний", "Закрутили шире штанги"},
      {"Дождаться забегания", kPassing, 58, kCreate, kLostBall, kPerkVision,
       "Защитник ваш побежал, пас ему на ход", "Пас отрезали"}}},
    {1, "Вы перехватили мяч в центре, соперник раскрыт.",
     {{"Сразу вперёд нападающему", kPassing, 70, kCreate, kLostBall, kPerkVision,
       "Нападающий убежал от последнего защитника", "Мяч перелетел его"},
      {"Тащить самому", kPace, 74, kWonFoul, kLostBall, kPerkBurst,
       "Вас остановили только фолом у штрафной", "Догнали и выбили"},
      {"Успокоить игру", kPassing, 42, kKeep, kLostBall, -1,
       "Команда заняла места, мяч ваш", "Неточный пас назад"}}},
    {1, "До конца тайма минута, мяч у вас.",
     {{"Дальний удар", kShooting, 80, kScore, kMissed, kPerkLongShot,
       "Мяч нырнул перед вратарём", "Мимо, свисток"},
      {"Последняя подача в штрафную", kPassing, 68, kCreate, kMissed, kPerkVision,
       "Подача точно на голову", "Вратарь снял мяч"},
      {"Держать мяч до свистка", kPhysical, 50, kKeep, kLostBall, -1,
       "Дотянули до свистка без риска", "Мяч отобрали за секунды до свистка"}}},
    {1, "Соперник разыгрывает мяч перед вашей штрафной.",
     {{"Прочитать пас и выскочить", kDefending, 68, kStop, kCounterGoal, kPerkTackler,
       "Перехватили, соперник провалился", "Пас прошёл за вашу спину"},
      {"Держать своего игрока", kDefending, 56, kStop, kCounterGoal, kPerkCold,
       "Ему некому отдать, он бьёт издали в вратаря", "Он ушёл от вас одним касанием"},
      {"Толкнуть плечом", kPhysical, 64, kStop, kBooked, -1,
       "Он потерял мяч, судья молчит", "Судья увидел: жёлтая"}}},
    {1, "Партнёр на фланге свободен, но далеко.",
     {{"Перевести мяч через поле", kPassing, 74, kCreate, kLostBall, kPerkVision,
       "Сорок метров точно в ноги, партнёр у штрафной", "Мяч ушёл за боковую"},
      {"Подвести мяч ближе", kDribbling, 62, kKeep, kLostBall, -1,
       "Сблизились и сыграли без риска", "Опекун успел накрыть"},
      {"Стенка с нападающим", kPassing, 70, kCreate, kLostBall, kPerkFirstTouch,
       "Получили обратно за спиной защитника", "Нападающий не попал по мячу"}}},
    {1, "Мяч после углового вылетел к вам, вратарь соперника ещё не встал.",
     {{"Бить сразу", kShooting, 74, kScore, kMissed, kPerkFinisher,
       "Мяч влетел, пока он поднимался", "Попали в спину партнёру"},
      {"Перебросить всех", kDribbling, 80, kScore, kMissed, kPerkCold,
       "Мяч опустился за спиной вратаря", "Мяч опустился на сетку сверху"},
      {"Вернуть на фланг", kPassing, 54, kCreate, kLostBall, kPerkVision,
       "Вторая подача застала защиту на выходе", "Соперник побежал в атаку"}}},
    {1, "Их лучший игрок получил мяч и разворачивается на вас.",
     {{"Идти в отбор сразу", kDefending, 72, kStop, kCounterGoal, kPerkTackler,
       "Забрали мяч, пока он разворачивался", "Он убрал вас одним движением"},
      {"Отступить и сузить угол", kDefending, 60, kStop, kCounterGoal, kPerkCold,
       "Он отдал назад", "Он пробил между ваших ног"},
      {"Придержать за футболку", kPhysical, 52, kStop, kBooked, -1,
       "Он остановился, свистка не было", "Жёлтая: судья был рядом"}}},
    {1, "Нападающий просит мяч, но его держат двое.",
     {{"Отдать ему в ноги", kPassing, 72, kCreate, kLostBall, kPerkVision,
       "Он развернулся между двумя", "Двое забрали мяч"},
      {"Вбежать самому в свободную зону", kPace, 70, kScore, kLostBall, kPerkBurst,
       "Защитники ушли за ним, вы забили из пустой зоны", "Не успели добежать до мяча"},
      {"Сменить фланг", kPassing, 48, kKeep, kLostBall, -1,
       "Соперник снова бегает за мячом", "Пас срезался"}}},
    {1, "Вы бьёте угловой.",
     {{"Крутить на ближнюю штангу", kPassing, 68, kCreate, kMissed, kPerkVision,
       "Партнёр подставил голову", "Первый защитник выбил"},
      {"Подать прямо в ворота", kShooting, 88, kScore, kMissed, kPerkLongShot,
       "Мяч сам завернул в дальний угол", "Вратарь поймал"},
      {"Разыграть накоротке", kDribbling, 56, kKeep, kLostBall, -1,
       "Выманили двоих и сохранили мяч", "Вас зажали у флажка"}}},
    {2, "Нападающий принимает мяч спиной к вам у штрафной.",
     {{"Выбить из-под ног", kDefending, 72, kStop, kBooked, kPerkTackler,
       "Вытащили мяч, не задев ног", "Попали в ногу: фол и жёлтая"},
      {"Не дать развернуться", kPhysical, 62, kStop, kCounterGoal, -1,
       "Он вернул мяч назад", "Он развернулся через плечо"},
      {"Отойти на метр", kDefending, 60, kStop, kCounterGoal, kPerkCold,
       "Он бьёт, вы на линии удара", "Метра ему хватило"}}},
    {2, "Вратарь отдал вам мяч, нападающий бежит на вас.",
     {{"Обыграть его", kDribbling, 74, kKeep, kCounterGoal, kPerkFirstTouch,
       "Он пролетел мимо, впереди свободно", "Он выбил мяч у ваших ворот"},
      {"Отдать на край", kPassing, 52, kKeep, kLostBall, -1,
       "Крайний пошёл вперёд без давления", "Пас ушёл за боковую"},
      {"Выбить подальше", kPhysical, 40, kStop, kLostBall, -1,
       "Опасность ушла на чужую половину", "Мяч сразу вернулся к вам"}}},
    {2, "Мяч отскочил после углового, все стоят, вы ближе всех к воротам.",
     {{"Вынести с линии", kPace, 68, kStop, kCounterGoal, kPerkBurst,
       "Выбили с самой линии", "Опоздали на мгновение"},
      {"Закрыть удар телом", kPhysical, 60, kStop, kCounterGoal, -1,
       "Удар пришёлся в вас", "Мяч прошёл под рукой"},
      {"Принять и выйти", kDribbling, 78, kKeep, kCounterGoal, kPerkFirstTouch,
       "Хладнокровно вышли из толпы", "Мяч забрали в метре от ворот"}}},
    {2, "Двое бегут на вас одного.",
     {{"Идти на того, кто с мячом", kDefending, 74, kStop, kCounterGoal, kPerkTackler,
       "Он не успел отдать пас", "Отдал, и партнёр забил"},
      {"Перекрыть пас", kDefending, 66, kStop, kCounterGoal, kPerkCold,
       "Он бил сам, вратарь взял", "Он дошёл до ворот один"},
      {"Тянуть время до помощи", kPace, 64, kStop, kCounterGoal, -1,
       "Партнёры вернулись, атака погасла", "Помощь не успела"}}},
    {2, "Штрафной у ваших ворот, вы стоите в стенке.",
     {{"Прыгать вместе со всеми", kPhysical, 58, kStop, kCounterGoal, kPerkHeader,
       "Мяч в стенку", "Мяч прошёл под стенкой"},
      {"Остаться на земле", kDefending, 60, kStop, kCounterGoal, kPerkCold,
       "Низовой удар попал в вас", "Мяч перелетел стенку"},
      {"Выбежать на мяч", kPace, 66, kStop, kBooked, kPerkBurst,
       "Накрыли удар", "Выбежали рано: жёлтая"}}},
    {2, "Ваша команда атакует, центр поля пуст.",
     {{"Подняться и поддержать", kPassing, 66, kCreate, kCounterGoal, kPerkVision,
       "Ваш пас вывел партнёра на удар", "Потеря, а вы далеко от своих ворот"},
      {"Держать зону", kDefending, 48, kStop, kLostBall, kPerkCold,
       "Контратака закончилась на вас", "Соперник прошёл стороной, опасности нет"},
      {"Пробить издали", kShooting, 86, kScore, kMissed, kPerkLongShot,
       "Тридцать метров, в угол. Скамейка бежит к вам", "Мяч улетел на трибуну"}}},
    {2, "Форвард соперника падает в вашей штрафной.",
     {{"Поднять руки и отойти", kDefending, 52, kStop, kCounterGoal, kPerkCold,
       "Судья показал: играем", "Пока ждали свистка, мяч добили"},
      {"Сразу вынести мяч", kPhysical, 54, kStop, kLostBall, -1,
       "Мяч уже на чужой половине", "Вынос получился коротким"},
      {"Забрать мяч и отдать вратарю", kPassing, 58, kKeep, kCounterGoal, -1,
       "Вратарь держит мяч, игра успокоилась", "Пас вратарю вышел слабым"}}},
    {2, "Вы первым на мяче у угла своей штрафной, партнёр открыт в центре.",
     {{"Быстрый пас в центр", kPassing, 68, kCreate, kCounterGoal, kPerkVision,
       "Два паса, и вы впятером у чужих ворот", "Пас перехватили у штрафной"},
      {"Заработать аут", kDribbling, 50, kKeep, kLostBall, -1,
       "Мяч от соперника ушёл за линию", "Мяч остался у него"},
      {"Вести вдоль линии", kPace, 66, kWonFoul, kLostBall, kPerkBurst,
       "Вас срубили у центра: штрафной", "Вытеснили за боковую"}}},
};
constexpr int kSceneCount = int(sizeof kScenes / sizeof kScenes[0]);
int GroupOf(const Profile& p) {
  const std::string g = RoleGroup(p.role);
  return g == "ATT" ? 0 : g == "MID" ? 1 : 2;
}
int Chance(const Moments& m, const Profile& p, const Option& o) {
  float c = (o.win == kScore ? 38.f : 52.f) + (p.attr[o.attribute] - o.hard) * 1.7f;
  c += (p.energy - 65) * .18f + (p.morale - 60) * .10f + (m.own - m.other) * 60.f;
  if (o.perk >= 0 && HasPerk(p, o.perk))
    c += 11.f;
  if (m.minute >= 80 && HasPerk(p, kPerkCold))
    c += 5.f;
  return Clamp(int(std::lround(c)), 8, 93);
}
void Tell(Moments& m, int minute, int kind, const std::string& text) {
  m.feed.push_back({minute, kind, text});
}
void Prepare(Moments& m, const Profile& p) {
  const int group = GroupOf(p);
  // A deck of scenes: every one is seen before any comes back, in a new order each time.
  std::vector<int> deck;
  for (int i = 0; i < kSceneCount; i++)
    if (kScenes[i].group == group)
      deck.push_back(i);
  const int size = int(deck.size());
  int id = deck[0];
  for (int at = p.apps * 5 + int(m.used.size());; at++) {
    std::uint32_t order = 2654435761u * std::uint32_t(at / size + 1) ^ std::uint32_t(p.number * 7919 + p.age);
    Next(order);
    std::vector<int> round = deck;
    for (int i = size - 1; i > 0; i--)
      std::swap(round[size_t(i)], round[size_t(Roll(order, 0, i))]);
    id = round[size_t(at % size)];
    if (std::find(m.used.begin(), m.used.end(), id) == m.used.end() || int(m.used.size()) >= size)
      break;
  }
  m.used.push_back(id);
  m.now = Moment{};
  m.now.id = id;
  m.now.minute = m.minute;
  m.now.title = kScenes[id].title;
  for (const auto& o : kScenes[id].options) {
    m.now.choices.push_back(o.text);
    m.now.attribute.push_back(o.attribute);
    m.now.chance.push_back(Chance(m, p, o));
  }
}
}  // namespace
void StartMoments(Moments& m, const Profile& p, float own, float other, bool home) {
  m = Moments{};
  m.active = true;
  m.home = home;
  m.own = own;
  m.other = other;
  m.seed = p.seed ^ std::uint32_t(p.day * 2654435761u + p.club);
  Next(m.seed);
  m.sub = SquadStatus(p) <= kBench;
  m.from = m.sub ? Roll(m.seed, 58, 70) : 0;
  const int count = m.sub ? 3 : SquadStatus(p) == kRotation ? 4 : 5;
  const int span = (88 - m.from) / count;
  for (int i = 0; i < count; i++)
    m.minutes.push_back(m.from + 2 + i * span + Roll(m.seed, 0, std::max(1, span - 3)));
  m.line.played = true;
  // The ordinary work between the moments: more of it with better passing.
  const float share = m.sub ? .3f : 1.f;
  m.line.passes = int(share * Roll(m.seed, 14, 24));
  m.line.completed = int(std::lround(
      m.line.passes * std::clamp(.55f + p.attr[kPassing] / 320.f + (p.energy - 60) / 700.f, .5f, .93f)));
  m.line.touches = m.line.passes + int(share * Roll(m.seed, 6, 12));
  if (m.sub)
    Tell(m, m.from, 0, "Тренер зовёт вас с разминки. Вы выходите на замену");
}
void PlayMoments(Moments& m, const Profile& p) {
  if (!m.active || m.finished || m.now.id >= 0)
    return;
  const bool last = m.next >= int(m.minutes.size());
  const int to = last ? 90 : m.minutes[size_t(m.next)];
  const float d = m.own - m.other + (m.home ? .015f : -.015f);
  const float ours = std::clamp(1.0f + d * 4.4f, .15f, 3.8f), theirs = std::clamp(1.1f - d * 4.4f, .15f, 3.8f);
  for (int minute = m.minute + 1; minute <= to; minute++) {
    if (Roll(m.seed, 0, 9999) < int(ours * 100.f / .9f)) {
      ++m.line.teamGoals;
      Tell(m, minute, 1, "Гол вашей команды");
    }
    if (Roll(m.seed, 0, 9999) < int(theirs * 100.f / .9f)) {
      ++m.line.opponentGoals;
      Tell(m, minute, 2, "Соперник забивает");
    }
  }
  m.minute = to;
  if (last)
    m.finished = true;
  else
    Prepare(m, p);
}
std::string Act(Moments& m, const Profile& p, int choice) {
  if (m.now.id < 0 || choice < 0 || choice > 2)
    return "";
  const Option& o = kScenes[m.now.id].options[choice];
  const int minute = m.now.minute;
  const bool won = Roll(m.seed, 0, 99) < Chance(m, p, o);
  m.now = Moment{};
  ++m.next;
  ++m.line.touches;
  if (o.attribute == kPassing) {
    ++m.line.passes;
    m.line.completed += won;
  }
  if (o.win == kScore)
    ++m.line.shots;
  std::string text = won ? o.good : o.bad;
  int kind = won ? 3 : 4;
  won ? ++m.good : ++m.bad;
  if (won) {
    if (o.win == kScore) {
      ++m.line.goals;
      ++m.line.teamGoals;
      kind = 1;
      text = "Гол! " + text;
    } else if (o.win == kCreate) {
      if (Roll(m.seed, 0, 99) < 30 + int((m.own - .6f) * 60.f)) {
        ++m.line.assists;
        ++m.line.teamGoals;
        kind = 1;
        text += ". Гол, передача ваша!";
      } else
        text += ". Вратарь спас";
    }
    m.line.duels += o.win == kStop || o.win == kKeep || o.win == kWonFoul;
  } else if (o.lose == kCounterGoal) {
    ++m.line.errors;
    if (Roll(m.seed, 0, 99) < 42) {
      ++m.line.opponentGoals;
      kind = 2;
      text += ". Соперник забил";
    } else
      text += ". Вратарь выручил";
  } else if (o.lose == kBooked) {
    ++m.line.cards;
  } else if (o.lose == kLostBall)
    ++m.line.errors;
  Tell(m, minute, kind, text);
  return text;
}
// ---- the mark ----------------------------------------------------------------------------------------
std::vector<MarkPart> MarkParts(const PlayerMatch& m) {
  std::vector<MarkPart> parts;
  if (!m.played)
    return parts;
  auto add = [&](int value, const std::string& why) {
    if (value)
      parts.push_back({value, why});
  };
  add(m.goals * 10, m.goals == 1 ? "Гол" : "Голы: " + std::to_string(m.goals));
  add(m.assists * 6, m.assists == 1 ? "Голевая передача" : "Голевые передачи: " + std::to_string(m.assists));
  add(std::min(m.shots, 4) * 2, "Удары по воротам: " + std::to_string(m.shots));
  add(std::min(m.touches, 40) / 8, "Участие в игре: касаний " + std::to_string(m.touches));
  if (m.passes >= 3) {
    const int percent = m.completed * 100 / m.passes;
    add((m.completed * 10 / m.passes - 7) * 2, "Точность передач " + std::to_string(percent) + "%");
  }
  add(m.duels * 2, "Выигранные эпизоды: " + std::to_string(m.duels));
  add(-m.errors * 3, "Потери и ошибки: " + std::to_string(m.errors));
  add(-m.cards * 4, "Жёлтая карточка");
  add(m.teamGoals > m.opponentGoals ? 4 : m.teamGoals < m.opponentGoals ? -4 : 0,
      m.teamGoals > m.opponentGoals ? "Команда победила" : "Команда проиграла");
  std::stable_sort(parts.begin(), parts.end(), [](const MarkPart& a, const MarkPart& b) {
    return std::abs(a.value) > std::abs(b.value);
  });
  return parts;
}
}  // namespace ufg::career
