// UFG_MODIFIED_NOTICE: UFG Football 2027 career: the cases between matches, 2026-12-23.
// 2027.61: a case comes from the state of the career (a dry spell, a tired squad, an expiring
// contract...), some answers come back days later, and every answer says what it changed.
#include <cstdlib>
#include <functional>
#include "career_coach.hpp"
#include "career_internal.hpp"
#include "career_player.hpp"

namespace ufg::career {
using namespace detail;
namespace {
struct Choice {
  const char* text;
  std::function<std::string(Profile&)> act;
};
struct Story {
  int id;
  const char *title, *text;
  std::vector<Choice> choices;
  // How much this case is due now: 0 never, 1 an ordinary day, more when the career calls for it.
  std::function<int(const Profile&)> due;
};
int Form(const Profile& p) { return p.apps ? p.ratingSum / p.apps : 0; }
void Later(Profile& p, int id, int days) {
  p.later = id;
  p.laterDay = p.day + days;
}
const std::vector<Story>& Stories() {
  static const auto any = [](const Profile&) { return 1; };
  static const std::vector<Story> stories = {
      // ---- footballer ----------------------------------------------------------------------
      {1, "Разговор с тренером", "Тренер: «Без мяча ты стоишь. Мне нужен игрок, который бежит назад».",
       {{"Понял, буду отрабатывать", [](Profile& p) { Add(p.trust, 5); Add(p.energy, -6);
          return "На тренировке вы первым вернулись в оборону"; }},
        {"Моё дело — атака", [](Profile& p) { Add(p.trust, -6); Add(p.morale, 3);
          return "Тренер ничего не ответил. Но запомнил"; }}},
       [](const Profile& p) { return p.trust < 60 ? 2 : 0; }},
      {2, "Журналисты у базы", "«Говорят, тобой интересуются другие клубы. Остаёшься?»",
       {{"Мне здесь хорошо", [](Profile& p) { Add(p.trust, 3); Add(p.fans, 4);
          return "Ответ разошёлся по новостям"; }},
        {"Посмотрим летом", [](Profile& p) { Add(p.fans, -5); p.wantsOut = 1;
          return "Агенты других клубов начали звонить чаще"; }}},
       [](const Profile& p) { return Form(p) >= 68 && p.apps >= 3 ? 2 : 0; }},
      {3, "День рождения", "Команда отмечает день рождения капитана. Завтра тренировка в десять утра.",
       {{"Остаться дома", [](Profile& p) { Add(p.energy, 10); Add(p.team, -4);
          return "Выспались. Капитан спросил, где вы были"; }},
        {"Зайти на час", [](Profile& p) { Add(p.team, 6); Add(p.energy, -8);
          return "Поздравили и уехали в одиннадцать"; }},
        {"Остаться до конца", [](Profile& p) {
          Add(p.team, 8); Add(p.morale, 5); Add(p.energy, -22);
          if (Roll(p, 0, 99) < 35) {
            Add(p.trust, -8);
            return "Фото в пять утра попало в сеть. Тренер его увидел";
          }
          return "Хороший вечер. Утром ноги тяжёлые"; }}},
       any},
      {4, "Полчаса после тренировки", "Помощник тренера готов остаться и поработать с вами над ударом.",
       {{"Остаться", [](Profile& p) { detail::AddXp(p, kShooting, 45); Add(p.energy, -12);
          return "Сто ударов. Удар вырос"; }},
        {"Попросить поработать над пасом", [](Profile& p) { detail::AddXp(p, kPassing, 45); Add(p.energy, -12);
          return "Полсотни длинных передач. Пас вырос"; }},
        {"Идти восстанавливаться", [](Profile& p) { Add(p.energy, 8); return "Лёд и массаж"; }}},
       [](const Profile& p) { return p.energy >= 45 ? 1 : 0; }},
      {5, "Тянет бедро", "После рывка тянет заднюю поверхность бедра.",
       {{"Сказать врачу", [](Profile& p) { p.injury = std::max(1, 2 - (p.staff[kPhysio] > 1));
          return "Врач запретил нагрузку. Мышца цела"; }},
        {"Промолчать", [](Profile& p) {
          if (Roll(p, 0, 99) < 50) {
            p.injury = 5 - p.staff[kPhysio];
            Add(p.morale, -8);
            return "На следующем рывке мышца надорвалась";
          }
          return "Повезло: к вечеру прошло"; }}},
       [](const Profile& p) { return p.injury ? 0 : p.energy < 50 ? 3 : 1; }},
      {6, "Капитан", "Капитан подсел в столовой: «После потери ты машешь руками. Ребята это видят».",
       {{"Ты прав", [](Profile& p) { Add(p.team, 8); Add(p.morale, -2);
          return "Капитан хлопнул по плечу. В игре вас стали искать чаще"; }},
        {"Пусть отдают точнее", [](Profile& p) { Add(p.team, -9); Add(p.morale, 2);
          return "За ваш стол больше никто не сел"; }}},
       [](const Profile& p) { return p.team < 60 ? 2 : 0; }},
      {7, "Болельщики у ворот базы", "Человек тридцать ждут автографы под дождём.",
       {{"Подойти ко всем", [](Profile& p) { Add(p.fans, 8); Add(p.energy, -5);
          return "Промокли, но расписались всем"; }},
        {"Помахать из машины", [](Profile& p) { Add(p.fans, -5);
          return "Видео с тонированным стеклом собрало сотню комментариев"; }}},
       any},
      {8, "Контракт с брендом", "Производитель бутс предлагает личный контракт. Нужен один съёмочный день.",
       {{"Подписать", [](Profile& p) { p.money += int(p.salary * 3); Later(p, 21, Roll(p, 4, 7));
          return "Аванс получен. Дату съёмки пришлют"; }},
        {"Отказаться", [](Profile& p) { Add(p.trust, 3); return "Тренеру понравилось, что вы думаете об игре"; }}},
       [](const Profile& p) { return p.fans >= 40 && !p.later ? 1 : 0; }},
      {9, "Матчи без гола", "Который матч подряд без гола. В газете вопрос: «За что ему платят?»",
       {{"Остаться и бить по воротам", [](Profile& p) { detail::AddXp(p, kShooting, 40); Add(p.energy, -15);
          return "Бросили считать удары после сотни"; }},
        {"Играть проще, помогать другим", [](Profile& p) { Add(p.team, 6); Add(p.morale, 4);
          return "Стали чаще отдавать. Напряжение ушло"; }},
        {"Ответить журналисту", [](Profile& p) {
          if (Roll(p, 0, 99) < 50) {
            Add(p.fans, 7);
            return "Ответили спокойно и по делу. Болельщики на вашей стороне";
          }
          Add(p.trust, -5);
          Add(p.fans, -4);
          return "Заголовок: «Он винит партнёров». Тренер прочитал"; }}},
       [](const Profile& p) { return RoleGroup(p.role) == "ATT" && p.dry >= 3 ? 8 : 0; }},
      {10, "Место в составе", "Тренер: «На твоём месте сейчас играет другой. Что предлагаешь?»",
       {{"Дайте выйти на замену — докажу", [](Profile& p) { Add(p.trust, 5); Add(p.morale, 3);
          return "Тренер: «Будет тебе замена»"; }},
        {"Готов играть там, где нужно", [](Profile& p) { Add(p.trust, 9); Add(p.morale, -5);
          return "Тренер записал это в блокнот"; }},
        {"Тогда отпустите меня", [](Profile& p) { Add(p.trust, -8); p.wantsOut = 1;
          return "Клуб готов слушать предложения"; }}},
       [](const Profile& p) { return p.trust < 35 ? 8 : 0; }},
      {11, "Кто бьёт пенальти", "Штатный пенальтист хочет бить и дальше. Тренер смотрит на вас.",
       {{"Бить буду я", [](Profile& p) { p.penalties = 1; Add(p.team, -5);
          return "Теперь пенальти ваши"; }},
        {"Пусть бьёт он", [](Profile& p) { Add(p.team, 7); p.penalties = -1;
          return "Партнёр запомнит это"; }}},
       [](const Profile& p) { return !p.penalties && p.seasonGoals >= 3 && p.trust >= 50 ? 3 : 0; }},
      {12, "Звонок агента", "«Могу поднять зарплату на треть. Но придётся надавить на клуб».",
       {{"Дави", [](Profile& p) {
          if (p.trust >= 62 && Form(p) >= 70) {
            p.salary = p.salary * 4 / 3;
            Add(p.trust, -5);
            return "Клуб согласился. Осадок остался";
          }
          Add(p.trust, -10);
          return "Клуб отказал: «Сначала играй»"; }},
        {"Не сейчас", [](Profile& p) { Add(p.trust, 3); return "Агент вздохнул. В клубе это оценили"; }}},
       [](const Profile& p) { return p.apps >= 5 && Form(p) >= 69 ? 2 : 0; }},
      {13, "Вам не отдают мяч", "На тренировке вингер третий раз пробил сам, хотя вы были одни.",
       {{"Поговорить с ним", [](Profile& p) { Add(p.team, 9);
          return "Оказалось, он ждал паса от вас неделю назад. Договорились"; }},
        {"Сказать тренеру", [](Profile& p) { Add(p.team, -8); Add(p.trust, 2);
          return "Тренер сделал замечание. Партнёр перестал здороваться"; }},
        {"Тоже не отдавать", [](Profile& p) { Add(p.team, -6); Add(p.morale, 2);
          return "Теперь вы играете каждый за себя"; }}},
       [](const Profile& p) { return p.team < 42 ? 7 : 0; }},
      {14, "Врач просит паузу", "«Показатели на нуле. Ещё одна тренировка сегодня — это риск».",
       {{"Пропустить день", [](Profile& p) { Add(p.energy, 22); Add(p.trust, -2);
          p.sessionsToday = kSessionsPerDay; return "День без мяча. Ноги отошли"; }},
        {"Тренироваться", [](Profile& p) {
          detail::AddXp(p, kPhysical, 35);
          Add(p.energy, -10);
          if (Roll(p, 0, 99) < 38) {
            p.injury = 4 - p.staff[kPhysio] / 2;
            return "Мышца не выдержала";
          }
          Add(p.trust, 3);
          return "Обошлось. Тренер видел, как вы терпели"; }}},
       [](const Profile& p) { return p.energy < 42 && !p.injury ? 8 : 0; }},
      {15, "Вызов в сборную", "Тренер сборной включил вас в список. Два матча за пять дней.",
       {{"Приехать", [](Profile& p) { ++p.caps; p.calledSeason = p.season; Add(p.fans, 12); Add(p.morale, 10);
          Add(p.energy, -26); return "Гимн, полный стадион и полчаса на поле"; }},
        {"Остаться в клубе", [](Profile& p) { p.calledSeason = p.season; Add(p.trust, 6); Add(p.fans, -8);
          Add(p.energy, 10); return "Клуб доволен. Страна — нет"; }}},
       [](const Profile& p) {
         return Overall(p) >= 75 && Form(p) >= 70 && p.apps >= 8 && p.calledSeason != p.season ? 6 : 0;
       }},
      {16, "Капитанская повязка", "Капитан ушёл из клуба. Тренер положил повязку перед вами.",
       {{"Надеть", [](Profile& p) { p.captain = 1; Add(p.team, 7); Add(p.fans, 6);
          return "Теперь за поражения спросят сначала с вас"; }},
        {"Есть кто опытнее", [](Profile& p) { p.captain = -1; Add(p.trust, -4); Add(p.team, 3);
          return "Повязку взял другой"; }}},
       [](const Profile& p) { return !p.captain && p.trust >= 80 && p.team >= 62 && p.apps >= 15 ? 6 : 0; }},
      {17, "Новичок на вашу позицию", "Клуб купил игрока на ваше место. Тренер: «Играть будет сильнейший».",
       {{"Тренироваться больше", [](Profile& p) { Add(p.trust, -4); Later(p, 18, 6);
          return "Через неделю тренер сравнит вас обоих"; }},
        {"Помочь ему освоиться", [](Profile& p) { Add(p.team, 9); Add(p.trust, -6);
          return "В раздевалке это заметили все"; }},
        {"Потребовать гарантий", [](Profile& p) { Add(p.trust, -10); Add(p.morale, 2);
          return "Тренер: «Гарантии даёт поле»"; }}},
       [](const Profile& p) { return p.apps >= 6 && p.trust >= 45 && p.rivalSeason != p.season && !p.later ? 2 : 0; }},
      {18, "Кто сильнее", "Неделя прошла. Тренер держит в руках ваши показатели и показатели новичка.",
       {{"Спросить прямо", [](Profile& p) {
          p.rivalSeason = p.season;
          if (p.lastRating >= 70) {
            Add(p.trust, 12);
            return "Тренер: «Пока ты сильнее. Место твоё»";
          }
          Add(p.trust, -6);
          return "Тренер: «Последний матч ты провёл хуже него»"; }},
        {"Уйти на поле работать", [](Profile& p) { p.rivalSeason = p.season; Add(p.trust, 4); Add(p.energy, -8);
          return "Тренер молча посмотрел вслед"; }}},
       [](const Profile&) { return 0; }},
      {19, "Контракт заканчивается", "Клуб предлагает три года и зарплату выше на 15%.",
       {{"Подписать", [](Profile& p) { p.contractYears = 4; p.salary = p.salary * 115 / 100; Add(p.trust, 5);
          Add(p.fans, 5); return "Подпись, фото с шарфом. Контракт продлён"; }},
        {"Попросить на 40% больше", [](Profile& p) {
          if (p.trust >= 65 && Form(p) >= 70) {
            p.contractYears = 4;
            p.salary = p.salary * 7 / 5;
            return "Клуб поторговался и согласился";
          }
          Add(p.trust, -7);
          return "Клуб забрал предложение"; }},
        {"Ждать другие клубы", [](Profile& p) { p.wantsOut = 1; Add(p.trust, -8); Add(p.fans, -6);
          return "Все поняли, что вы уходите"; }}},
       [](const Profile& p) { return p.contractYears == 1 ? 6 : 0; }},
      {20, "Вас узнают на улице", "В соцсетях ваш хештег. Клуб просит провести встречу с детской школой.",
       {{"Прийти", [](Profile& p) { Add(p.fans, 9); Add(p.energy, -8);
          return "Два часа с детьми и мячом"; }},
        {"Отдохнуть перед матчем", [](Profile& p) { Add(p.energy, 10); Add(p.fans, -4);
          return "Школа поняла. Но расстроилась"; }}},
       [](const Profile& p) { return p.fans >= 60 ? 2 : 0; }},
      {21, "Съёмка для бренда", "Съёмочную группу привезли сегодня. Работы на шесть часов.",
       {{"Сниматься", [](Profile& p) { p.money += int(p.salary * 3); Add(p.energy, -24); Add(p.trust, -3);
          Add(p.fans, 5); return "Сорок дублей одного удара. Вторая часть денег пришла"; }},
        {"Перенести на выходной", [](Profile& p) { p.money += int(p.salary); Add(p.trust, 3);
          return "Бренд срезал гонорар, зато вы свежи"; }}},
       [](const Profile&) { return 0; }},
      // ---- coach ---------------------------------------------------------------------------
      {101, "Недовольный лидер", "Опытный полузащитник закрыл за собой дверь: «Почему я сижу?»",
       {{"Пообещать место", [](Profile& p) { Add(p.morale, 4); Add(p.trust, -2); Later(p, 109, 6);
          return "Игрок ушёл довольным. Обещание он запомнил"; }},
        {"Место надо заслужить", [](Profile& p) { Add(p.morale, -4); Add(p.prepAttack, 5); Add(p.prepDefence, 5);
          return "На следующей тренировке он был лучшим"; }}},
       [](const Profile& p) { return p.later ? 0 : 1; }},
      {102, "Звонок президента", "«Болельщики хотят видеть атаку. Что скажете?»",
       {{"Будем атаковать", [](Profile& p) { p.mentality = 2; Add(p.trust, 5);
          return "Настрой в тактике — «атака». Проверьте, подходит ли он сопернику"; }},
        {"Решаю я", [](Profile& p) { Add(p.trust, -5); Add(p.morale, 2);
          return "Президент положил трубку"; }}},
       [](const Profile& p) { return p.mentality < 2 ? 1 : 0; }},
      {103, "Пресс-конференция", "«Чемпионство — реальная цель для этой команды?»",
       {{"Да", [](Profile& p) { Add(p.morale, 7); p.placeTarget = std::max(1, p.placeTarget - 1);
          return "Клуб услышал и поднял задачу на сезон"; }},
        {"Думаем о следующем матче", [](Profile& p) { Add(p.trust, 1); return "Журналисты закрыли блокноты"; }}},
       [](const Profile& p) { return p.streak >= 1 && p.placeTarget > 1 ? 1 : 0; }},
      {104, "Доклад врача", "Половина состава на пределе. Врач просит день без нагрузки.",
       {{"Дать выходной", [](Profile& p) { p.squadBoost += 14; p.sessionsToday = 1;
          return "Команда дома. Силы возвращаются"; }},
        {"Тренироваться по плану", [](Profile& p) { p.squadBoost -= 6; Add(p.prepAttack, 6); Add(p.prepDefence, 6);
          return "Отработали всё. Ноги тяжёлые"; }}},
       [](const Profile& p) { return p.fitness < 68 && !p.sessionsToday ? 7 : 0; }},
      {105, "Парень из академии", "Семнадцатилетний нападающий обыграл на тренировке всю вашу оборону.",
       {{"Оставить с основой", [](Profile& p) { Add(p.morale, 3); Add(p.prepDefence, 8);
          return "Защитникам пришлось прибавить"; }},
        {"Вернуть в дубль", [](Profile& p) { Add(p.morale, 1); return "Ему сказали: «Продолжай»"; }}},
       any},
      {106, "Драка на тренировке", "Двое сцепились после подката. Остальные разняли.",
       {{"Поговорить с каждым", [](Profile& p) { Add(p.morale, 4); p.officeToday = std::max(1, p.officeToday);
          return "Пожали руки. На это ушёл весь день"; }},
        {"Штраф обоим", [](Profile& p) { Add(p.morale, -4); Add(p.trust, 3);
          return "Тихо стало сразу"; }}},
       [](const Profile& p) { return p.morale < 60 ? 3 : 0; }},
      {107, "Открытая тренировка", "Фан-клуб просит пустить болельщиков на базу.",
       {{"Открыть ворота", [](Profile& p) { Add(p.morale, 6); Add(p.prepAttack, -5); Add(p.prepDefence, -5);
          return "Три тысячи человек. Игроки работали на публику"; }},
        {"Закрыть базу", [](Profile& p) { Add(p.prepAttack, 5); Add(p.prepDefence, 5); Add(p.morale, -2);
          return "Полтора часа без лишних глаз"; }}},
       any},
      {108, "Идея помощника", "«Четверть голов в лиге — после угловых и штрафных. Дайте мне полчаса каждый день».",
       {{"Дать", [](Profile& p) { Add(p.setPieces, 30); Add(p.prepAttack, -4);
          return "Разучили три розыгрыша углового"; }},
        {"Времени нет", [](Profile& p) { Add(p.prepAttack, 3); return "Помощник убрал папку"; }}},
       [](const Profile& p) { return p.setPieces < 60 ? 2 : 0; }},
      {109, "Обещанное место", "Полузащитник снова у двери: «Вы обещали». Прошла неделя.",
       {{"Он выйдет в следующем матче", [](Profile& p) { Add(p.morale, 5); p.squadBoost -= 2;
          return "Команда видит: слово вы держите"; }},
        {"Я передумал", [](Profile& p) { Add(p.morale, -11); return "О вашем слове теперь говорит вся раздевалка"; }}},
       [](const Profile&) { return 0; }},
      {110, "Серия поражений", "Президент: «Объясните, что происходит».",
       {{"Виноват я", [](Profile& p) { Add(p.morale, 10); Add(p.trust, -3);
          return "Игроки узнали об этом первыми"; }},
        {"Не хватает игроков", [](Profile& p) { Add(p.morale, -10); Add(p.trust, 4);
          return "Слова дошли до раздевалки"; }},
        {"Дайте три матча", [](Profile& p) { Add(p.trust, 7); Later(p, 111, 9);
          return "Президент записал дату"; }}},
       [](const Profile& p) { return p.streak <= -3 && !p.later ? 9 : 0; }},
      {111, "Срок вышел", "Президент открыл блокнот: «Вы просили три матча».",
       {{"Показать результаты", [](Profile& p) {
          if (p.streak >= 0) {
            Add(p.trust, 12);
            return "Серия прервана. Президент закрыл блокнот";
          }
          Add(p.trust, -14);
          return "Показывать нечего"; }},
        {"Попросить ещё", [](Profile& p) { Add(p.trust, -7); return "«Последний раз»"; }}},
       [](const Profile&) { return 0; }},
      {112, "Три победы подряд", "Помощник: «Ребята уже считают очки. Боюсь, расслабятся».",
       {{"Тяжёлая тренировка", [](Profile& p) { Add(p.prepAttack, 8); Add(p.prepDefence, 8); p.squadBoost -= 7;
          return "Час без мяча. Шутки кончились"; }},
        {"Пусть порадуются", [](Profile& p) { Add(p.morale, 5); Add(p.prepAttack, -6); Add(p.prepDefence, -6);
          return "Ужин всей командой"; }}},
       [](const Profile& p) { return p.streak >= 3 ? 6 : 0; }},
      {113, "Соперник вас изучил", "Тренер соперника на пресс-конференции: «Они играют одинаково. Мы готовы».",
       {{"Закрыть тренировки и удивить", [](Profile& p) { p.samePlan = std::max(0, p.samePlan - 2); Add(p.morale, -1);
          return "На базе вывесили шторы. Теперь поменяйте хотя бы одну настройку"; }},
        {"Пусть попробуют остановить", [](Profile& p) { Add(p.morale, 5);
          return "Игрокам ответ понравился. Сопернику тоже"; }}},
       [](const Profile& p) { return p.samePlan >= 3 ? 8 : 0; }},
      {114, "Деньги от спонсора", "Президент: «Хватит на что-то одно. Решайте».",
       {{"Медицинский центр", [](Profile& p) { p.sponsorSeason = p.season; AddCoachXp(p, kSkillFitness, 110);
          return "Новые аппараты уже в подвале базы"; }},
        {"Видеоаналитики", [](Profile& p) { p.sponsorSeason = p.season; AddCoachXp(p, kSkillAnalysis, 110);
          return "Два новых человека и шесть экранов"; }},
        {"Премии игрокам", [](Profile& p) { p.sponsorSeason = p.season; Add(p.morale, 14);
          return "В раздевалке аплодисменты"; }}},
       [](const Profile& p) { return p.sponsorSeason != p.season && p.wins >= 2 ? 3 : 0; }},
      {115, "Опоздание", "Основной вингер третий раз опоздал на тренировку.",
       {{"Отправить домой", [](Profile& p) { Add(p.morale, -3); Add(p.trust, 3); Add(p.prepAttack, -3);
          return "Назавтра он приехал первым"; }},
        {"Поговорить наедине", [](Profile& p) { Add(p.morale, 3); AddCoachXp(p, kSkillMotivation, 25);
          return "У него болеет отец. Вы об этом не знали"; }},
        {"Не заметить", [](Profile& p) { Add(p.prepAttack, -6); Add(p.prepDefence, -6);
          return "На следующий день опоздали уже трое"; }}},
       any},
      {116, "Тишина на базе", "На тренировке тишина, никто не просит мяч.",
       {{"Игра пять на пять на ужин", [](Profile& p) { Add(p.morale, 11); Add(p.prepAttack, -4);
          return "Проигравшие жарили мясо победителям"; }},
        {"Собрание без тренеров", [](Profile& p) { Add(p.morale, Roll(p, 0, 99) < 60 ? 14 : -4);
          return "Дверь закрыли изнутри. Говорили час"; }},
        {"Работать дальше", [](Profile& p) { Add(p.prepAttack, 5); Add(p.prepDefence, 5); Add(p.morale, -2);
          return "Тренировка прошла молча"; }}},
       [](const Profile& p) { return p.morale < 45 ? 8 : 0; }},
  };
  return stories;
}
const Story* Find(int id) {
  for (const auto& s : Stories())
    if (s.id == id)
      return &s;
  return nullptr;
}
}  // namespace
Event DescribeEvent(int id) {
  Event e;
  if (const Story* s = Find(id)) {
    e.id = id;
    e.title = s->title;
    e.text = s->text;
    for (const auto& c : s->choices)
      e.choices.push_back(c.text);
  }
  return e;
}
bool MaybeEvent(Profile& p) {
  if (p.event || !p.active() || p.sacked)
    return false;
  const auto start = [&](int id) {
    p.event = p.lastEvent = id;
    for (size_t i = p.recent.size() - 1; i > 0; i--)
      p.recent[i] = p.recent[i - 1];
    p.recent[0] = id;
    return true;
  };
  if (p.later && p.day >= p.laterDay) {  // the consequence of an earlier answer
    const int id = p.later;
    p.later = 0;
    const Story* s = Find(id);
    if (s && (id > 100) == (p.mode == kCoach) && !s->due(p))
      return start(id);
  }
  std::vector<std::pair<int, int>> pool;  // id, weight
  int sum = 0, urgent = 0;
  for (const auto& s : Stories()) {
    if ((s.id > 100) != (p.mode == kCoach) ||
        std::find(p.recent.begin(), p.recent.end(), s.id) != p.recent.end())
      continue;
    if (const int weight = s.due(p); weight > 0) {
      pool.push_back({s.id, weight});
      sum += weight;
      urgent = std::max(urgent, weight);
    }
  }
  // An ordinary case comes about two days in five; one the career calls for hardly waits.
  if (pool.empty() || Roll(p, 0, 99) >= (urgent >= 6 ? 75 : 40))
    return false;
  int at = Roll(p, 0, sum - 1);
  for (const auto& s : pool)
    if ((at -= s.second) < 0)
      return start(s.first);
  return false;
}
std::string ResolveEvent(Profile& p, int c) {
  const Story* s = Find(p.event);
  if (!s || c < 0 || c >= int(s->choices.size()))
    return "";
  const Profile was = p;
  p.event = 0;
  std::string line = s->choices[size_t(c)].act(p);
  // What the answer changed, in numbers.
  std::string changes;
  auto note = [&](const char* name, int before, int after) {
    if (after != before)
      changes += (changes.empty() ? "" : ", ") + std::string(name) + (after > before ? " +" : " −") +
                 std::to_string(std::abs(after - before));
  };
  note("энергия", was.energy, p.energy);
  note("доверие", was.trust, p.trust);
  note("настроение", was.morale, p.morale);
  if (p.mode == kPlayer) {
    note("команда", was.team, p.team);
    note("болельщики", was.fans, p.fans);
    if (p.injury > was.injury)
      changes += (changes.empty() ? "" : ", ") + std::string("травма на дней: ") + std::to_string(p.injury);
    if (p.money > was.money)
      changes += (changes.empty() ? "" : ", ") + std::string("€ +") + std::to_string(p.money - was.money);
    if (p.salary != was.salary)
      changes += (changes.empty() ? "" : ", ") + std::string("зарплата € ") + std::to_string(p.salary);
  } else {
    note("силы команды", 0, p.squadBoost - was.squadBoost);
    note("атака", was.prepAttack, p.prepAttack);
    note("оборона", was.prepDefence, p.prepDefence);
    note("стандарты", was.setPieces, p.setPieces);
  }
  return changes.empty() ? line : line + " (" + changes + ")";
}
}  // namespace ufg::career
