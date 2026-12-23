// UFG_MODIFIED_NOTICE: UFG Football 2027.61 career screens test, 2026-12-23; see MODIFICATIONS.md.
package org.libsdl.app;
import java.awt.Graphics2D;
import java.awt.RenderingHints;
import java.awt.image.BufferedImage;
import java.io.File;
import javax.imageio.ImageIO;

/** Every career screen at four aspect ratios: actions exist, stay on the screen and do not collide. */
public class UFGCareerUiTest {
  static File assets, out;
  static int shots;
  static void check(boolean ok, String what) {
    if (!ok)
      throw new AssertionError("FAIL career ui: " + what);
  }
  static void draw(UFGMobileScene scene, UFGMobileModel m, int w, String name) throws Exception {
    BufferedImage image = new BufferedImage(w, 600, BufferedImage.TYPE_INT_RGB);
    Graphics2D g = image.createGraphics();
    g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
    UFGMobilePreview.Surface s = new UFGMobilePreview.Surface(g, assets);
    scene.render(s, m, w, 600);
    scene.timeMs += 3000;
    scene.render(s, m, w, 600);
    if (w == 1333)
      ImageIO.write(image, "png", new File(out, String.format("career_%02d_%s.png", shots++, name)));
    for (UFGMobileScene.Hit a : scene.hits) {
      check(a.w > 20 && a.h > 20, name + " " + w + ": target too small " + a.id);
      check(a.x >= -1 && a.y >= -1 && a.x + a.w <= w + 1 && a.y + a.h <= 603,
          name + " " + w + ": outside the screen " + a.id + " " + a.value);
    }
    for (UFGMobileScene.Hit a : scene.hits)
      for (UFGMobileScene.Hit b : scene.hits)
        if (a != b && a.id.startsWith("career") && b.id.startsWith("career")) {
          float ox = Math.min(a.x + a.w, b.x + b.w) - Math.max(a.x, b.x),
                oy = Math.min(a.y + a.h, b.y + b.h) - Math.max(a.y, b.y);
          check(ox < 14 || oy < 14, name + " " + w + ": " + a.id + a.value + " over " + b.id + b.value);
        }
  }
  static boolean has(UFGMobileScene scene, String id) {
    return scene.hits.stream().anyMatch(h -> h.id.equals(id));
  }
  static long count(UFGMobileScene scene, String id) {
    return scene.hits.stream().filter(h -> h.id.equals(id)).count();
  }
  static UFGMobileModel model(int mode) {
    UFGMobileModel m = UFGMobilePreview.model();
    m.kind = "career";
    UFGMobileModel.Career c = m.career;
    c.mode = mode;
    c.name = "Александр Длиннофамильный";
    c.club = 3;
    c.clubName = "Borussia Mönchengladbach";
    c.league = "Бундеслига";
    c.role = "CF";
    c.day = 4;
    c.daysToMatch = 2;
    c.maxSessions = 2;
    c.overall = 74;
    c.age = 18;
    c.energy = 73;
    c.morale = 60;
    c.trust = 55;
    c.team = 48;
    c.fans = 31;
    c.money = 125000;
    c.nextHome = 3;
    c.nextAway = 8;
    c.nextRound = 7;
    c.scoutForm = "WDLWW";
    c.scoutPlace = 5;
    c.scoutRating = 76;
    c.scoutStar = "Péter Gulácsi";
    c.statusName = "Ротация";
    c.statusHint = "До статуса «Основа»: доверие 53 из 55. Ваше место занимает Mbappé (81)";
    c.task = "забить гол";
    c.perkPoints = 1;
    c.risk = new int[] {0, 2, 11};
    for (int i = 0; i < 9; i++)
      c.perks.add(new String[] {"Железное здоровье", "Меньше травм, силы до конца матча", i == 2 ? "1" : "0"});
    for (int i = 0; i < 3; i++)
      c.staff.add(new String[] {"Физиотерапевт", "Энергия за ночь: +5 за уровень, травмы короче", "" + i,
          "" + i * 400, "" + (i + 1) * 900});
    for (int i = 0; i < 22; i++)
      c.squad.add(new String[] {i == 4 ? "Trent Alexander-Arnold" : "Vini Jr.", i % 11 == 0 ? "GK" : "CM", "77",
          i < 11 ? "1" : "0", "" + (100 + i), "" + (40 + i * 2), i < 11 ? "CM" : "", i == 7 ? "1" : "0"});
    c.formation = 2;
    c.known = new int[] {80, 35, 60, 35, 35};
    c.rivalClue = "Крайние защитники всё время впереди. Навес идёт за навесом.";
    c.rivalStudied = true;
    c.rivalStyle = "Фланги и навесы";
    c.rivalFormation = "4-3-3";
    c.rivalDanger = "Навесы с двух сторон и двое на дальней штанге.";
    c.rivalWeak = "Пустые зоны за крайними. Навес сложно подать под давлением.";
    c.rivalStar = "Robert Lewandowski";
    c.rivalStarRating = 91;
    c.mood = "Команда собрана, каждый занят своим делом.";
    for (String[] o : new String[][] {{"Разбор соперника", "Покажет схему и слабое место соперника"},
             {"Разговор с командой", "Поднимет настроение, если оно упало"},
             {"Восстановление", "Вернёт силы самым уставшим"}})
      c.offices.add(o);
    for (String n : new String[] {"Тактика", "Мотивация", "Физподготовка", "Анализ"})
      c.skills.add(new String[] {n, "Верный план даёт больше", "3", "40"});
    c.news.add("Вчера — Победа 2:0. Оценка тренеру 6.5");
    c.budget = 10000000;
    c.placeTarget = 3;
    c.place = 5;
    return m;
  }
  static UFGMobileModel.Quick quick(int mode, boolean finished) {
    UFGMobileModel.Quick q = new UFGMobileModel.Quick();
    q.mode = mode;
    q.minute = finished ? 90 : 60;
    q.home = 3;
    q.away = 8;
    q.homeGoals = 2;
    q.awayGoals = 1;
    q.finished = finished;
    q.title = finished ? "" : "Соперник перестроился";
    q.text = "У них вышел второй нападающий, атаки пошли через центр. Ваши центральные защитники остались "
        + "двое против двоих и просят помощи.";
    if (!finished)
      for (String s : new String[] {"Опустить опорного к защите", "Прессинг: высокий", "Ничего не менять"}) {
        q.choices.add(s);
        if (mode == 1)
          q.hints.add("ПАС 62 · 50 на 50");
      }
    for (int i = 0; i < 14; i++)
      q.feed.add(new String[] {"" + (i * 6 + 3), "" + i % 5, "Гол! Мяч прошёл под рукой вратаря в дальний угол"});
    return q;
  }
  static UFGMobileModel.Report report() {
    UFGMobileModel.Report r = new UFGMobileModel.Report();
    r.home = 3;
    r.away = 8;
    r.homeGoals = 2;
    r.mark = "7.5";
    r.rating = 75;
    r.note = "От вас ждали победы: состав сильнее";
    for (int i = 0; i < 10; i++)
      r.factors.add(new String[] {"" + (9 - i * 2), "Прессинг: высокий", "навес сложно подать под давлением"});
    r.factors.add(new String[] {"0", "Что помогло бы: Ширина — узко", "центр закрыт, навесы снимает вратарь"});
    for (String n : new String[] {"Доверие тренера", "Настроение", "Энергия", "Партнёры", "Болельщики", "Рейтинг", "Счёт, €"})
      r.changes.add(new String[] {n, "50", "57"});
    return r;
  }
  public static void main(String[] a) throws Exception {
    assets = new File(a[0]);
    out = new File(a[1]);
    out.mkdirs();
    for (int w : new int[] {1000, 1067, 1333, 1400}) {
      for (int mode = 1; mode <= 2; mode++) {
        for (int tab = 0; tab < 6; tab++) {
          UFGMobileModel m = model(mode);
          UFGMobileScene scene = new UFGMobileScene();
          scene.careerTab = tab;
          draw(scene, m, w, "mode" + mode + "_tab" + tab);
          check(count(scene, "local.careerTab") >= 6, "six sections");
          if (mode == 1 && tab == 0 || mode == 2 && tab <= 1)
            check(has(scene, "career_day"), "the day can be ended");
          if (mode == 1 && tab == 1)
            check(count(scene, "career_train") == 6 && has(scene, "career_rest")
                    && count(scene, "local.careerLoad") == 3, "six trainings, rest and three loads");
          if (mode == 1 && tab == 2)
            check(count(scene, "career_perk") == 8 && count(scene, "career_staff") == 3, "skills and staff");
          if (mode == 2 && tab == 1)
            check(count(scene, "career_focus") == 5 && has(scene, "career_train_team")
                    && count(scene, "career_office") == 2, "the week of a coach");
          if (mode == 2 && tab == 2)
            check(count(scene, "career_tactic") == 17 && has(scene, "career_mark"), "five orders and the marker");
          if (mode == 2 && tab == 3) {
            check(count(scene, "local.careerPick") >= 20 && has(scene, "career_best"), "players can be picked");
            scene.careerPick = 105;
            draw(scene, m, w, "swap");
            check(scene.hits.stream().anyMatch(h -> h.id.equals("career_swap") && h.value.startsWith("105 ")),
                "the second tap swaps");
          }
          if (mode == 2 && tab == 5)
            check(has(scene, "career_market"), "market");
        }
        UFGMobileModel today = model(mode);
        today.career.daysToMatch = 0;
        UFGMobileScene scene = new UFGMobileScene();
        draw(scene, today, w, "today" + mode);
        check(has(scene, "career_play") && has(scene, "career_quick"), "both ways to play the match");
        check(mode == 1 || count(scene, "career_talk") == 3, "the talk before a match");
        if (mode == 1) {
          today.career.status = 1;
          draw(scene, today, w, "bench");
          check(!has(scene, "career_play") && has(scene, "career_quick"), "from the bench only as a substitute");
          today.career.status = 0;
          draw(scene, today, w, "outside");
          check(has(scene, "career_play") && !has(scene, "career_quick"), "the match without him");
        }
        UFGMobileModel event = model(mode);
        event.career.eventTitle = "Разговор с тренером";
        event.career.eventText = "Тренер: «Без мяча ты стоишь. Мне нужен игрок, который бежит назад».";
        for (String s : new String[] {"Понял, буду отрабатывать", "Моё дело — атака", "Промолчать"})
          event.career.eventChoices.add(s);
        draw(scene, event, w, "event" + mode);
        check(count(scene, "career_event") == 3 && !has(scene, "career_day"), "the case is answered first");
        UFGMobileModel match = model(mode);
        match.career.quick = quick(mode, false);
        draw(scene, match, w, "quick" + mode);
        check(count(scene, "career_answer") == 3 && !has(scene, "local.back"), "three answers, no way around");
        match.career.quick = quick(mode, true);
        draw(scene, match, w, "end" + mode);
        check(has(scene, "career_continue") && !has(scene, "career_answer"), "the match is over");
        match.career.quick = null;
        match.career.report = report();
        match.career.reportOpen = true;
        draw(scene, match, w, "report" + mode);
        check(has(scene, "career_report") && !has(scene, "career_day"), "the analysis closes");
        match.career.reportOpen = false;
        draw(scene, match, w, "news" + mode);
        check(has(scene, "career_report"), "the analysis can be opened again");
      }
      UFGMobileModel live = model(2);
      live.kind = "playing";
      live.careerLive = 2;
      live.coachCase = quick(2, false);
      UFGMobileScene scene = new UFGMobileScene();
      scene.coachMenu = true;
      draw(scene, live, w, "live");
      check(count(scene, "career_order") == 12 && count(scene, "career_case") == 3 && has(scene, "pause"),
          "orders, the case and the pause during a live match");
      live.kind = "breakHub";
      live.coachCase.title = "Перерыв";
      scene = new UFGMobileScene();  // the first career screen of this start may be the break
      draw(scene, live, w, "break");
      check(count(scene, "career_case") == 3 && has(scene, "break_resume"), "the talk at half time");
      UFGMobileModel fresh = UFGMobilePreview.model();
      fresh.kind = "career";
      scene = new UFGMobileScene();
      draw(scene, fresh, w, "create");
      check(count(scene, "local.careerMode") == 2, "footballer or coach");
    }
    System.out.println("PASS career ui: hub, week, plan, squad, quick match, analysis and live board at four ratios");
  }
}
