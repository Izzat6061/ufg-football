// UFG_MODIFIED_NOTICE: Career screens of UFG Football 2027 (moved out of UFGMobileScene, reworked for
// 2027.61), 2026-12-23; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.util.List;
import java.util.Locale;

/**
 * Footballer and coach careers: the hub, the week, the plan against the opponent, the squad, the
 * quick match with its decisions, the analysis of a match and the board of a live match.
 */
final class UFGCareerScreens {
  private static final int BG = UFGMobileScene.BG, WHITE = UFGMobileScene.WHITE, MUTED = UFGMobileScene.MUTED,
                           MINT = UFGMobileScene.MINT, BLUE = UFGMobileScene.BLUE;
  private static final int GOOD = 0xff52d99b, WARN = 0xffffc65a, BAD = 0xffff6b6b, SOFT = 0xffe2e2e6;
  private final UFGMobileScene v;
  private final UFGMenuKit kit;
  private UFGMobileScene.Surface s;
  private UFGMobileModel model;
  private float w, h;
  private String pressedId = "", pressedValue = "";
  UFGCareerScreens(UFGMobileScene scene) {
    v = scene;
    kit = scene.kit;
  }
  private void bind() {
    s = v.s;
    model = v.model;
    w = v.w;
    h = v.h;
    pressedId = v.pressedId;
    pressedValue = v.pressedValue;
  }
  private void txt(String t, float x, float y, float size, int color, boolean bold) {
    v.txt(t, x, y, size, color, bold);
  }
  private void fit(String t, float x, float y, float size, int color, boolean bold, float max) {
    v.fit(t, x, y, size, color, bold, max);
  }
  private void center(String t, float x, float y, float size, int color, boolean bold, float max) {
    v.center(t, x, y, size, color, bold, max);
  }
  private void right(String t, float x, float y, float size, int color, boolean bold) {
    txt(t, x - s.measure(UFGRussian.text(t), size, bold), y, size, color, bold);
  }
  private void hit(String id, String value, float x, float y, float width, float height) {
    v.hit(id, value, x, y, width, height);
  }
  private void button(String id, String value, String label, float x, float y, float width, float height,
      boolean primary) {
    v.button(id, value, label, x, y, width, height, primary);
  }
  private void chip(String id, String value, String label, float x, float y, float width, float height,
      boolean on) {
    v.chip(id, value, label, x, y, width, height, on);
  }
  private void pill(float x, float y, float width, float height, int fill, String t, float size, int ink) {
    v.pill(x, y, width, height, fill, t, size, ink);
  }
  private void crest(UFGMobileModel.Team team, float x, float y, float size) {
    v.crest(team, x, y, size);
  }
  private void trophy(float cx, float cy, float k, int color) {
    v.trophy(cx, cy, k, color);
  }
  private List<String> wrap(String t, float size, float max) {
    return v.wrap(t, size, max);
  }
  private static String money(long amount) {
    return UFGMobileScene.money(amount);
  }
  private static int alpha(int color, float a) {
    return UFGMobileScene.alpha(color, a);
  }
  private static int toneFor(int value) {
    return UFGMobileScene.toneFor(value);
  }
  private void card(float x, float y, float width, float height) {
    kit.sheet(x, y, width, height);
  }
  /** Wrapped text, at most n lines; returns the y after the last one. */
  private float para(String t, float x, float y, float size, int color, float max, int n) {
    List<String> lines = wrap(t, size, max);
    for (int i = 0; i < Math.min(n, lines.size()); i++) {
      String line = lines.get(i);
      if (i == n - 1 && lines.size() > n)
        line = v.trim(line + " …", size, false, max);
      txt(line, x, y, size, color, false);
      y += size * 1.36f;
    }
    return y;
  }
  /** Small gauge: name and value on one line, the bar under it. */
  private void gauge(float x, float y, float width, String label, int value, int color) {
    fit(label, x, y, 12, MUTED, true, width - 40);
    right("" + value, x + width, y, 12, WHITE, true);
    s.rect(x, y + 5, width, 5, 2.5f, 0x30ffffff);
    s.rect(x, y + 5, width * Math.max(0, Math.min(100, value)) / 100f, 5, 2.5f, color);
  }
  private void gauge(float x, float y, float width, String label, int value) {
    gauge(x, y, width, label, value, toneFor(value));
  }
  private static final String[] CAREER_ROLES = {"CF", "RW", "CM", "CB"};
  private static final String[] CAREER_ROLE_NAMES = {"НАПАДАЮЩИЙ", "ВИНГЕР", "ПОЛУЗАЩИТНИК", "ЗАЩИТНИК"};
  private static final String[] CAREER_ROLE_NOTES = {"Забивает голы. Удар и скорость",
      "Обводит по флангу. Дриблинг и скорость", "Ведёт игру. Пас и видение поля",
      "Надёжная оборона. Отбор и сила"};
  private static final String[] ATTR_NAMES = {"СКОРОСТЬ", "УДАР", "ПАС", "ДРИБЛИНГ", "ЗАЩИТА", "ФИЗИКА"};
  private static final String[] ATTR_NOTES = {"Спринты и рывки", "Удары по воротам", "Короткий и длинный пас",
      "Обводка с мячом", "Отбор и позиция", "Выносливость и сила"};
  private static final String[] FORMATIONS = {"4-3-3", "4-4-2", "4-2-3-1", "3-5-2", "5-3-2"};
  // Same coordinates as the native presets (x: own goal -1 .. opponent goal 1, y: left +).
  private static final float[][][] FORMATION_DOTS = {
      {{-1, 0}, {-.7f, .8f}, {-1, .28f}, {-1, -.28f}, {-.7f, -.8f}, {-.3f, .45f}, {-.45f, 0},
          {-.3f, -.45f}, {.7f, .7f}, {.95f, 0}, {.7f, -.7f}},
      {{-1, 0}, {-.7f, .75f}, {-1, .25f}, {-1, -.25f}, {-.7f, -.75f}, {-.2f, .75f}, {-.2f, .25f},
          {-.2f, -.25f}, {-.2f, -.75f}, {.8f, .3f}, {.8f, -.3f}},
      {{-1, 0}, {-.7f, .8f}, {-1, .28f}, {-1, -.28f}, {-.7f, -.8f}, {-.35f, .25f}, {-.35f, -.25f},
          {.15f, .7f}, {.25f, 0}, {.15f, -.7f}, {.9f, 0}},
      {{-1, 0}, {-1, .4f}, {-1, 0}, {-1, -.4f}, {-.4f, .9f}, {-.3f, .4f}, {-.5f, 0}, {-.3f, -.4f},
          {-.4f, -.9f}, {.85f, .25f}, {.85f, -.25f}},
      {{-1, 0}, {-.65f, .9f}, {-1, .45f}, {-1, 0}, {-1, -.45f}, {-.65f, -.9f}, {-.25f, .4f},
          {-.4f, 0}, {-.25f, -.4f}, {.85f, .25f}, {.85f, -.25f}}};
  static String careerRoleName(String role) {
    switch (role) {
      case "CF":
        return "Нападающий";
      case "RW":
      case "LW":
        return "Вингер";
      case "CB":
      case "LB":
      case "RB":
        return "Защитник";
      default:
        return "Полузащитник";
    }
  }


  private void clubCard(UFGMobileModel.Team club, float x, float y, float width, float height) {
    int c1 = club != null ? club.colour1 : BLUE, c2 = club != null ? club.colour2 : MINT;
    s.gradient(x, y, width, height, 4, alpha(c1, .55f), 0xf017171b, true);
    s.gradient(x, y + height * .35f, width, height * .65f, 0, 0x00000000, 0xc00f0f11, true);
    s.stroke(x, y, width, height, 4, alpha(c1, .7f), 1.2f);
    s.rect(x + 14, y, width - 28, 5, 2.5f, c1);
    s.rect(x + 14, y + 5, width - 28, 2, 1, c2);
  }


  private void careerCreate() {
    float top = 170, bottom = h - 40;
    if (v.careerStep == 0) {
      String[] titles = {"ФУТБОЛИСТ", "ТРЕНЕР"};
      String[] notes = {"Свой игрок с 18 лет: тренировки, место в основе, контракт, сборная. "
              + "В матче вы управляете только им",
          "Разбор соперника, план на матч, состав и решения с бровки. "
              + "По ним и решается счёт"};
      String[] photos = {"media/ui/menu_career.jpg", "media/ui/menu_stadium.jpg"};
      int[] accents = {UFGMenuKit.RED, UFGMenuKit.GOLD};
      float cw = (w - 56 - 10) / 2, ch = bottom - top - 60;
      for (int i = 0; i < 2; i++) {
        float x = 28 + i * (cw + 10), a = kit.enter(i, 480), move = (1 - a) * (i == 0 ? -140 : 140);
        boolean down = "local.careerMode".equals(pressedId) && pressedValue.equals("" + (i + 1));
        float[] xs = UFGMenuKit.cutX(x + move, cw, ch, i == 1, i == 0), ys = UFGMenuKit.leanY(top, ch);
        s.polygon(xs, ys, UFGMenuKit.STEEL);
        s.photo(photos[i], xs, ys, 1.04f + .06f * kit.drift(i), .5f, .3f);
        s.shade(xs, ys, 0x20060608, 0xf4060608, true);
        if (down)
          s.polygon(xs, ys, 0x50e5142e);
        float tx = x + move + 26 + (i == 1 ? 4 : 0), max = cw - 60 - (i == 0 ? ch * UFGMenuKit.LEAN / 2 : 0);
        List<String> lines = wrap(notes[i], 16, max);
        int n = Math.min(4, lines.size());
        float base = top + ch - 28 - n * 22;
        kit.lean(tx + 3, base - 58, 56, 6, accents[i]);
        kit.headline(titles[i], tx, base, 56, WHITE, max);
        for (int k = 0; k < n; k++)
          txt(lines.get(k), tx - 3, base + 26 + k * 22, 16, 0xffd6d6de, false);
        hit("local.careerMode", "" + (i + 1), x, top, cw, ch);
      }
      chip("career_owner", "", "Карьера владельца клуба", 28, bottom - 40, 330, 42, false);
      return;
    }
    // Footballer position.
    kit.headline("ВЫБЕРИТЕ ПОЗИЦИЮ", 30, top + 12, 30, MINT, w - 60);
    float cw = (w - 56 - 3 * 16) / 4, ch = bottom - top - 40;
    int[] accents = {0xffff8a5b, 0xffffc65a, 0xffffc642, 0xff52d99b};
    for (int i = 0; i < 4; i++) {
      float x = 28 + i * (cw + 16), y = top + 26;
      card(x, y, cw, ch);
      s.rect(x + 16, y, cw - 32, 4, 2, accents[i]);
      // Small pitch with the position dot.
      float px = x + 22, py = y + 30, pw = cw - 44, ph = Math.min(150, ch * .4f);
      s.rect(px, py, pw, ph, 4, 0xff17583a);
      s.stroke(px, py, pw, ph, 4, 0x60ffffff, 1.2f);
      s.line(px + pw / 2, py, px + pw / 2, py + ph, 0x60ffffff, 1.2f);
      float[][] dots = {{.85f, .5f}, {.75f, .18f}, {.55f, .5f}, {.2f, .5f}};
      s.circle(px + pw * dots[i][0], py + ph * dots[i][1], 11, accents[i]);
      kit.headline(UFGMenuKit.up(CAREER_ROLE_NAMES[i]), x + 23, py + ph + 48, 34, WHITE, cw - 44);
      List<String> lines = wrap(CAREER_ROLE_NOTES[i], 15, cw - 44);
      for (int k = 0; k < Math.min(3, lines.size()); k++)
        txt(lines.get(k), x + 22, py + ph + 72 + k * 21, 15, MUTED, false);
      hit("local.careerRole", CAREER_ROLES[i], x, y, cw, ch);
    }
  }

  private void careerCalendar(UFGMobileModel.Career c, float top, float bottom) {
    float lw = (w - 56) * .52f, gap = 16, hgt = bottom - top;
    card(28, top, lw, hgt);
    txt("МОИ МАТЧИ", 46, top + 30, 14, MINT, true);
    float rowH = 44, listTop = top + 44, listBottom = top + hgt - 8;
    v.maxScroll = Math.max(0, c.fixtures.size() * rowH - (listBottom - listTop));
    v.scroll = Math.max(0, Math.min(v.scroll, v.maxScroll));
    s.clip(28, listTop, lw, listBottom - listTop);
    for (int i = 0; i < c.fixtures.size(); i++) {
      int[] f = c.fixtures.get(i);
      float y = listTop + i * rowH - v.scroll;
      if (y + rowH < listTop || y > listBottom)
        continue;
      boolean next = f[5] == 0 && (i == 0 || c.fixtures.get(i - 1)[5] == 1);
      s.rect(38, y + 3, lw - 20, rowH - 6, 4, next ? 0xc0484856 : (i % 2 == 0 ? 0x18ffffff : 0x10ffffff));
      txt("" + f[0], 50, y + 28, 13, MUTED, true);
      UFGMobileModel.Team a = model.team(f[1]), b = model.team(f[2]);
      float mid = 28 + lw / 2;
      fit(a == null ? "" : a.name, 80, y + 28, 15, f[1] == c.club ? WHITE : 0xffe2e2e6, f[1] == c.club,
          mid - 130);
      crest(a, mid - 72, y + 9, 26);
      String score = f[5] == 1 ? f[3] + " : " + f[4] : "—";
      int res = f[5] == 0 ? 0 : (f[1] == c.club ? f[3] - f[4] : f[4] - f[3]);
      int tone = f[5] == 0 ? 0x30ffffff : res > 0 ? 0xff2f9e63 : res < 0 ? 0xffc2414e : 0xff8a8a8c;
      pill(mid - 38, y + 9, 76, 26, tone, score, 14, WHITE);
      crest(b, mid + 46, y + 9, 26);
      fit(b == null ? "" : b.name, mid + 80, y + 28, 15, f[2] == c.club ? WHITE : 0xffe2e2e6, f[2] == c.club,
          lw / 2 - 100);
    }
    s.unclip();
    float tx = 28 + lw + gap, tw = w - 28 - tx;
    card(tx, top, tw, hgt);
    txt("ТАБЛИЦА · " + c.league, tx + 18, top + 30, 14, MINT, true);
    txt("О", tx + tw - 40, top + 30, 13, MUTED, true);
    float th = Math.min(34, (hgt - 50) / Math.max(1, c.table.size()));
    for (int i = 0; i < c.table.size(); i++) {
      int[] r = c.table.get(i);
      float y = top + 44 + i * th;
      if (y + th > top + hgt)
        break;
      boolean me = r[0] == c.club;
      if (me)
        s.rect(tx + 8, y, tw - 16, th - 2, 6, 0x6040404c);
      txt("" + (i + 1), tx + 18, y + th * .68f, 13, me ? WHITE : MUTED, true);
      UFGMobileModel.Team t = model.team(r[0]);
      fit(t == null ? "" : t.name, tx + 48, y + th * .68f, 14, WHITE, me, tw - 110);
      txt("" + r[7], tx + tw - 40, y + th * .68f, 14, MINT, true);
    }
  }

  private void careerOffers(UFGMobileModel.Career c, float top, float bottom) {
    if (c.offers.isEmpty()) {
      card(28, top, w - 56, 180);
      txt("Предложений нет", 50, top + 50, 20, WHITE, true);
      fit(c.apps < 2 ? "Клубы смотрят на игроков, у которых есть хотя бы два матча"
              : "Клубы зовут при средней оценке от 7.0" + (c.avg.equals("—") ? "" : ". Ваша — " + c.avg), 50, top + 86, 16,
          MUTED, false, w - 100);
      fit("Текущая стоимость: " + money(c.value) + " · зарплата " + money(c.salary) + " в неделю", 50,
          top + 130, 16, MINT, true, w - 100);
      return;
    }
    for (int i = 0; i < c.offers.size(); i++) {
      String[] o = c.offers.get(i);
      float y = top + i * 118;
      if (y + 104 > bottom)
        break;
      card(28, y, w - 56, 104);
      UFGMobileModel.Team t = model.team(Integer.parseInt(o[0]));
      crest(t, 46, y + 20, 64);
      fit(o[1], 128, y + 44, 22, WHITE, true, w - 720);
      fit((t == null ? "" : t.league) + " · контракт " + o[3] + " г. · ответ ещё " + o[4] + " дн.", 128,
          y + 76, 15, MUTED, false, w - 720);
      pill(w - 580, y + 30, 180, 40, 0x302fd27a, money(Long.parseLong(o[2])) + "/нед", 15, 0xff9fe2ce);
      button("career_offer_accept", o[0], "ПРИНЯТЬ", w - 386, y + 24, 200, 54, true);
      button("career_offer_decline", o[0], "НЕТ", w - 174, y + 24, 128, 54, false);
    }
  }

  private void careerGoals(UFGMobileModel.Career c, float top, float bottom) {
    float half = (w - 56 - 16) / 2, hgt = bottom - top;
    card(28, top, half, hgt);
    txt("ЦЕЛИ СЕЗОНА", 46, top + 32, 15, MINT, true);
    int goalPct = c.goalTarget > 0 ? Math.min(100, c.seasonGoals * 100 / c.goalTarget) : 100;
    int appsPct = c.appsTarget > 0 ? Math.min(100, c.seasonApps * 100 / c.appsTarget) : 100;
    float bw = half - 36;
    fit("Забить голов: " + c.seasonGoals + " из " + c.goalTarget, 46, top + 74, 18, WHITE, true, bw);
    s.rect(46, top + 86, bw, 10, 5, 0x30ffffff);
    s.rect(46, top + 86, bw * goalPct / 100f, 10, 5, goalPct >= 100 ? 0xff52d99b : MINT);
    fit("Сыграть матчей: " + c.seasonApps + " из " + c.appsTarget, 46, top + 134, 18, WHITE, true, bw);
    s.rect(46, top + 146, bw, 10, 5, 0x30ffffff);
    s.rect(46, top + 146, bw * appsPct / 100f, 10, 5, appsPct >= 100 ? 0xff52d99b : MINT);
    fit("Голевые передачи в сезоне: " + c.seasonAssists, 46, top + 194, 17, 0xffe2e2e6, false, bw);
    fit("Последняя оценка: " + (c.lastRating > 0 ? (c.lastRating / 10) + "." + (c.lastRating % 10) : "—"),
        46, top + 226, 17, 0xffe2e2e6, false, bw);
    if (c.trophies > 0) {
      trophy(62, top + 290, 14, 0xffffd66b);
      txt("Трофеев: " + c.trophies, 84, top + 296, 17, 0xffffd66b, true);
    }
    float x2 = 28 + half + 16;
    card(x2, top, half, hgt);
    txt("КАРЬЕРА И КОНТРАКТ", x2 + 18, top + 32, 15, MINT, true);
    String[][] rows = {{"Матчи", "" + c.apps}, {"Голы", "" + c.goals}, {"Голевые передачи", "" + c.assists},
        {"Средняя оценка", c.avg}, {"Зарплата в неделю", money(c.salary)},
        {"Контракт", c.contract + " г."}, {"Стоимость", money(c.value)}, {"Возраст", c.age + " лет"}};
    for (int i = 0; i < rows.length; i++) {
      float ry = top + 70 + i * 40;
      if (ry > top + hgt - 10)
        break;
      txt(rows[i][0], x2 + 18, ry, 17, 0xffe2e2e6, false);
      String v = UFGRussian.text(rows[i][1]);
      txt(v, x2 + half - 18 - s.measure(v, 17, true), ry, 17, WHITE, true);
      s.line(x2 + 18, ry + 14, x2 + half - 18, ry + 14, 0x14ffffff, 1);
    }
  }

  private void careerJobs(UFGMobileModel.Career c, float x, float y, float width, float height) {
    s.rect(x, y, width, 4, 2, 0xffff6b6b);
    txt("ВЫ БЕЗ РАБОТЫ", x + 18, y + 34, 20, WHITE, true);
    fit("Есть варианты. Выбирайте с умом.", x + 18, y + 60, 15, MUTED, false, width - 36);
    float ry = y + 80;
    for (String[] o : c.offers) {
      if (ry + 64 > y + height - 10)
        break;
      UFGMobileModel.Team t = model.team(Integer.parseInt(o[0]));
      s.rect(x + 14, ry, width - 28, 60, 4, 0x1effffff);
      crest(t, x + 24, ry + 10, 40);
      fit(o[1], x + 74, ry + 26, 16, WHITE, true, width - 200);
      fit(t == null ? "" : t.league, x + 74, ry + 46, 12, MUTED, false, width - 200);
      s.gradient(x + width - 110, ry + 12, 86, 36, 4, 0xffffc642, 0xffe5142e, true);
      center("ВЗЯТЬ", x + width - 67, ry + 36, 14, WHITE, true, 80);
      hit("career_offer_accept", o[0], x + width - 110, ry + 8, 86, 44);
      ry += 68;
    }
    if (c.offers.isEmpty())
      fit("Пока никто не звонит. Попробуйте позже.", x + 18, y + 100, 15, MUTED, false, width - 36);
  }
  // ---- the hub -------------------------------------------------------------------------------
  void draw() {
    bind();
    UFGMobileModel.Career c = model.career;
    if (c.quick != null) {
      quick(c);
      return;
    }
    if (c.report != null && c.reportOpen) {
      report(c);
      return;
    }
    if (!model.notice.isEmpty())
      fit(model.notice, 28, h - 12, 15, 0xffffd19a, true, w - 56);
    if (c.mode == 0) {
      careerCreate();
      return;
    }
    boolean player = c.mode == 1;
    String[] tabs = player ? new String[] {"ГЛАВНАЯ", "ТРЕНИРОВКА", "НАВЫКИ", "ЦЕЛИ", "КАЛЕНДАРЬ", "ТРАНСФЕРЫ"}
                           : new String[] {"ГЛАВНАЯ", "НЕДЕЛЯ", "ТАКТИКА", "СОСТАВ", "КАЛЕНДАРЬ", "КЛУБ"};
    v.careerTab = Math.max(0, Math.min(tabs.length - 1, v.careerTab));
    float segY = 158, segH = 44;
    v.tabs("local.careerTab", tabs, v.careerTab, 28, segY, Math.min(w - 56 - 230, 880), segH);
    // Day strip on the right of the tabs.
    float dx = w - 28 - 214;
    kit.leanShade(dx + 5, segY, 204, segH, c.daysToMatch == 0 ? 0xff27a35e : 0xf02d2d36,
        c.daysToMatch == 0 ? 0xff146238 : 0xf017171c, true);
    kit.headlineCenter(c.daysToMatch == 0 ? "СЕГОДНЯ МАТЧ"
            : c.daysToMatch == 1 ? "МАТЧ ЗАВТРА"
            : "МАТЧ ЧЕРЕЗ " + c.daysToMatch + " " + UFGMobileText.form(c.daysToMatch, "ДЕНЬ", "ДНЯ", "ДНЕЙ"),
        dx + 107, segY + segH / 2 + 8, 24, WHITE, 180);
    float qw = s.measure(UFGRussian.text("Завершить карьеру"), 15, true) + 36;
    kit.lean(w - 28 - qw + 4, 104, qw - 8, 36, "local.careerQuit".equals(pressedId) ? 0xff8f0a1c : 0xc02b2b34);
    center("Завершить карьеру", w - 28 - qw / 2, 127, 15, 0xffffb3bc, true, qw - 10);
    hit("local.careerQuit", "", w - 28 - qw, 100, qw, 44);
    float top = 214, bottom = h - 34;
    switch (v.careerTab) {
      case 0:
        if (player)
          playerHome(c, top, bottom);
        else
          coachHome(c, top, bottom);
        break;
      case 1:
        if (player)
          training(c, top, bottom);
        else
          week(c, top, bottom);
        break;
      case 2:
        if (player)
          skills(c, top, bottom);
        else
          tactics(c, top, bottom);
        break;
      case 3:
        if (player)
          careerGoals(c, top, bottom);
        else
          squad(c, top, bottom);
        break;
      case 4:
        careerCalendar(c, top, bottom);
        break;
      default:
        if (player)
          careerOffers(c, top, bottom);
        else
          club(c, top, bottom);
    }
  }
  private void playerHome(UFGMobileModel.Career c, float top, float bottom) {
    float gap = 14, colA = (w - 56) * .30f, colB = (w - 56) * .37f, colC = w - 56 - colA - colB - gap * 2;
    float x = 28, hgt = bottom - top;
    UFGMobileModel.Team club = model.team(c.club);
    clubCard(club, x, top, colA, hgt);
    int tier = c.overall >= 80 ? 0xffe0bf62 : c.overall >= 70 ? 0xffc9c9cc : 0xffc58a55;
    s.gradient(x + 14, top + 14, 78, 86, 4, alpha(tier, .45f), 0xff1b1b20, true);
    s.stroke(x + 14, top + 14, 78, 86, 4, tier, 1.5f);
    center("" + c.overall, x + 53, top + 62, 36, WHITE, true, 74);
    center(UFGPositions.shortLabel(c.role), x + 53, top + 87, 13, tier, true, 72);
    fit(c.name, x + 104, top + 34, 20, WHITE, true, colA - 118);
    if (club != null)
      crest(club, x + 104, top + 43, 22);
    fit(c.clubName, x + 134, top + 60, 14, SOFT, false, colA - 148);
    fit("№" + c.number + " · " + c.age + " " + UFGMobileText.form(c.age, "год", "года", "лет")
            + (c.captain ? " · капитан" : "") + (c.caps > 0 ? " · сборная: " + c.caps : ""),
        x + 104, top + 84, 13, SOFT, false, colA - 118);
    int[] tones = {0xff8a8a8c, 0xffc58a55, 0xffffc65a, 0xff52d99b, 0xffe0bf62};
    float bw = colA - 28, by = top + 112;
    s.rect(x + 14, by, bw, 26, 4, 0x26ffffff);
    s.rect(x + 14, by, 4, 26, 0, tones[Math.max(0, Math.min(4, c.status))]);
    fit(c.injury > 0 ? "Травма: дней без мяча — " + c.injury : "Статус: " + c.statusName, x + 26, by + 18, 14,
        c.injury > 0 ? BAD : WHITE, true, bw - 24);
    by += 46;
    String[] names = {"ЭНЕРГИЯ", "НАСТРОЕНИЕ", "ДОВЕРИЕ ТРЕНЕРА", "ПАРТНЁРЫ", "БОЛЕЛЬЩИКИ"};
    int[] values = {c.energy, c.morale, c.trust, c.team, c.fans};
    float step = Math.min(27, (top + hgt - 58 - by) / 5);
    for (int i = 0; i < 5; i++)
      gauge(x + 14, by + i * step, bw, names[i], values[i], i == 4 ? 0xffb9a3ff : toneFor(values[i]));
    String[] labels = {"МАТЧИ", "ГОЛЫ", "ПЕРЕДАЧИ", "ОЦЕНКА"}, stats = {"" + c.apps, "" + c.goals, "" + c.assists, c.avg};
    float tw = (bw - 18) / 4, sy = top + hgt - 48;
    for (int i = 0; i < 4; i++) {
      float tx = x + 14 + i * (tw + 6);
      s.rect(tx, sy, tw, 40, 4, 0x22ffffff);
      center(stats[i], tx + tw / 2, sy + 19, 16, WHITE, true, tw - 6);
      center(labels[i], tx + tw / 2, sy + 33, 9, MUTED, true, tw - 6);
    }
    nextMatch(c, x + colA + gap, top, colB, hgt, false);
    float nx = x + colA + colB + gap * 2;
    boolean hint = !c.statusHint.isEmpty();
    float used = hint ? 76 : 0;
    if (hint) {
      card(nx, top, colC, 68);
      para(c.statusHint, nx + 14, top + 24, 14, SOFT, colC - 28, 3);
    }
    news(c, nx, top + used, colC, hgt - used);
  }
  private void coachHome(UFGMobileModel.Career c, float top, float bottom) {
    float gap = 14, colA = (w - 56) * .30f, colB = (w - 56) * .37f, colC = w - 56 - colA - colB - gap * 2;
    float x = 28, hgt = bottom - top, bw = colA - 28;
    UFGMobileModel.Team club = model.team(c.club);
    clubCard(club, x, top, colA, hgt);
    crest(club, x + 14, top + 14, 54);
    fit(c.clubName, x + 80, top + 38, 19, WHITE, true, colA - 94);
    fit(c.league + (c.trophies > 0 ? " · трофеев: " + c.trophies : ""), x + 80, top + 60, 13, SOFT, false, colA - 94);
    s.rect(x + 14, top + 80, bw, 44, 4, 0x26ffffff);
    fit("Задача: " + (c.placeTarget == 1 ? "чемпионство" : c.placeTarget + "-е место или выше")
            + (c.place > 0 ? " · сейчас " + c.place + "-е" : ""), x + 24, top + 99, 13, 0xffffd66b, true, bw - 20);
    fit(c.wins + " поб. · " + c.draws + " нич. · " + c.losses + " пор."
            + (c.coachAvg > 0 ? " · ваша оценка " + c.coachAvg / 10 + "." + c.coachAvg % 10 : ""),
        x + 24, top + 117, 12, WHITE, false, bw - 20);
    String[] names = {"ДОВЕРИЕ ПРЕЗИДЕНТА", "НАСТРОЕНИЕ", "СВЕЖЕСТЬ СОСТАВА", "АТАКА ОТРАБОТАНА",
        "ОБОРОНА ОТРАБОТАНА", "СЫГРАННОСТЬ В СХЕМЕ " + FORMATIONS[Math.max(0, Math.min(4, c.formation))]};
    int[] values = {c.trust, c.morale, c.fitness, c.prepAttack, c.prepDefence, c.known[Math.max(0, Math.min(4, c.formation))]};
    float by = top + 146, step = Math.min(34, (top + hgt - 14 - by) / 6);
    for (int i = 0; i < 6; i++)
      gauge(x + 14, by + i * step, bw, names[i], values[i]);
    nextMatch(c, x + colA + gap, top, colB, hgt, true);
    news(c, x + colA + colB + gap * 2, top, colC, hgt);
  }
  /** The next opponent and what can be done today. */
  private void nextMatch(UFGMobileModel.Career c, float x, float y, float width, float height, boolean coach) {
    card(x, y, width, height);
    if (coach && c.sacked == 1) {
      careerJobs(c, x, y, width, height);
      return;
    }
    if (!c.eventTitle.isEmpty()) {
      event(c.eventTitle, c.eventText, c.eventChoices, null, "career_event", x, y, width, height, 0xffffc65a, "СОБЫТИЕ");
      return;
    }
    float in = x + 16, iw = width - 32, by = y + height - 60;
    if (c.seasonComplete) {
      trophy(x + width / 2, y + height * .28f, 34, c.place == 1 ? 0xffffd66b : 0xffdedee1);
      center(c.place == 1 ? "ЧЕМПИОНЫ" : "Сезон окончен", x + width / 2, y + height * .54f, 24, WHITE, true, iw);
      if (c.place > 0)
        center(c.place + "-е место", x + width / 2, y + height * .54f + 28, 17, MINT, true, iw);
      button("career_next_season", "", "НОВЫЙ СЕЗОН", in, by, iw, 48, true);
      return;
    }
    UFGMobileModel.Team a = model.team(c.nextHome), b = model.team(c.nextAway);
    boolean today = c.daysToMatch == 0;
    String when = today ? "СЕГОДНЯ" : c.daysToMatch == 1 ? "ЗАВТРА"
        : "ЧЕРЕЗ " + c.daysToMatch + " " + UFGMobileText.form(c.daysToMatch, "ДЕНЬ", "ДНЯ", "ДНЕЙ");
    txt(when, in, y + 26, 13, today ? GOOD : MINT, true);
    if (c.nextRound > 0)
      right("тур " + c.nextRound, x + width - 16, y + 26, 13, MUTED, false);
    float cx = x + width / 2, off = width * .27f, cy = y + 62, cs = 46;
    if (a != null && b != null) {
      crest(a, cx - off - cs / 2, cy - cs / 2, cs);
      crest(b, cx + off - cs / 2, cy - cs / 2, cs);
      center(a.shortName != null && !a.shortName.isEmpty() && width < 420 ? a.shortName : a.name, cx - off,
          cy + cs / 2 + 17, 14, WHITE, true, off * 1.6f);
      center(b.shortName != null && !b.shortName.isEmpty() && width < 420 ? b.shortName : b.name, cx + off,
          cy + cs / 2 + 17, 14, WHITE, true, off * 1.6f);
    }
    center("—", cx, cy + 8, 22, MUTED, true, 30);
    float sy = cy + cs / 2 + 26;
    s.line(in, sy, x + width - 16, sy, 0x18ffffff, 1);
    txt("СОПЕРНИК", in, sy + 20, 11, MUTED, true);
    float fx = in + s.measure(UFGRussian.text("СОПЕРНИК"), 11, true) + 10;
    for (int i = 0; i < c.scoutForm.length(); i++) {
      char r = c.scoutForm.charAt(i);
      s.rect(fx + i * 20, sy + 7, 17, 17, 4, r == 'W' ? 0xff2f9e63 : r == 'L' ? 0xffc2414e : 0xff8a8a8c);
      center(r == 'W' ? "В" : r == 'L' ? "П" : "Н", fx + i * 20 + 8.5f, sy + 20, 11, WHITE, true, 16);
    }
    right((c.scoutPlace > 0 ? c.scoutPlace + "-е место" : "") + (c.scoutRating > 0 ? "  ·  сила " + c.scoutRating : ""),
        x + width - 16, sy + 20, 12, SOFT, false);
    float ty = sy + 44, room = by - 10 - ty;
    if (coach) {
      if (!today) {
        ty = para(c.rivalClue, in, ty, 14, SOFT, iw, 3) + 4;
        if (c.rivalStudied && ty + 40 < by - 26) {
          ty = para("Слабое место: " + c.rivalWeak, in, ty, 14, 0xff9fe2ce, iw, 2);
        } else if (c.rivalStarRating > 0)
          fit("Сильнейший у них: " + c.rivalStar + " (" + c.rivalStarRating + ")", in, ty, 14, SOFT, false, iw);
        String undone = (c.sessions < 1 ? "тренировка" : "")
            + (c.office == 0 ? (c.sessions < 1 ? ", " : "") + "дело тренера" : "");
        if (!undone.isEmpty() && ty < by - 6) {
          fit("Сегодня не сделано: " + undone, in, by - 10, 13, 0xffffc65a, true, iw);
          hit("local.careerTab", "1", in, by - 28, iw, 26);
        }
        button("career_day", "", "СЛЕДУЮЩИЙ ДЕНЬ", in, by, iw, 48, true);
        return;
      }
      txt("УСТАНОВКА", in, ty, 11, MUTED, true);
      para(c.mood, in, ty + 21, 14, SOFT, iw, 2);
      String[] talks = {"Спокойно", "За болельщиков", "Жёстко"};
      float tw = (iw - 12) / 3, py = by - 44;
      for (int i = 0; i < 3; i++)
        chip("career_talk", "" + i, talks[i], in + i * (tw + 6), py, tw, 36, c.talk == i);
      float half = (iw - 8) / 2;
      button("career_play", "", "НА МАТЧ", in, by, half, 48, true);
      button("career_quick", "", "БЫСТРЫЙ МАТЧ", in + half + 8, by, half, 48, false);
      return;
    }
    if (!c.scoutStar.isEmpty())
      fit("Сильнейший у них: " + c.scoutStar, in, ty, 13, SOFT, false, iw);
    if (!c.task.isEmpty() && c.injury == 0 && c.status > 0)
      fit("Задача тренера: " + c.task, in, ty + 24, 14, 0xffffc65a, true, iw);
    if (!today) {
      if (room > 60 && c.injury == 0 && c.sessions == 0)
        fit("Сегодня вы ещё не тренировались", in, ty + 48, 13, MUTED, false, iw);
      button("career_day", "", "СЛЕДУЮЩИЙ ДЕНЬ", in, by, iw, 48, true);
    } else if (c.injury > 0 || c.status == 0) {
      fit(c.injury > 0 ? "Вы травмированы: команда играет без вас" : "Вас нет в заявке: доверие тренера ниже 15",
          in, ty + 24, 14, BAD, true, iw);
      button("career_play", "", "МАТЧ БЕЗ ВАС", in, by, iw, 48, true);
    } else if (c.status == 1) {
      fit("Вы на скамейке. Выйдете во втором тайме", in, ty + 48, 13, MUTED, false, iw);
      button("career_quick", "", "ВЫЙТИ НА ЗАМЕНУ", in, by, iw, 48, true);
    } else {
      float half = (iw - 8) / 2;
      button("career_play", "", "НА МАТЧ", in, by, half, 48, true);
      button("career_quick", "", "ТОЛЬКО МОМЕНТЫ", in + half + 8, by, half, 48, false);
    }
  }
  /** A case: what happened and the answers, the last ones at the bottom of the card. */
  private void event(String title, String text, List<String> choices, List<String> hints, String id, float x,
      float y, float width, float height, int tone, String label) {
    s.rect(x, y, width, 4, 2, tone);
    float in = x + 16, iw = width - 32, bh = hints != null && !hints.isEmpty() ? 50 : 42, gap = 7;
    float by = y + height - 12 - choices.size() * (bh + gap) + gap, ty = y + 26;
    if (!label.isEmpty()) {
      txt(label, in, ty, 11, tone, true);
      ty += 26;
    } else
      ty += 6;
    fit(title, in, ty, 20, WHITE, true, iw);
    int lines = Math.max(1, (int) ((by - 8 - ty - 4) / (15 * 1.36f)));
    para(text, in, ty + 26, 15, 0xffe7e7eb, iw, lines);
    for (int i = 0; i < choices.size(); i++) {
      float yy = by + i * (bh + gap);
      boolean down = id.equals(pressedId) && pressedValue.equals("" + i);
      s.rect(in, yy, iw, bh, 4, down ? 0xffe5142e : 0x26ffffff);
      s.rect(in, yy, 4, bh, 0, 0xffe5142e);
      boolean hint = hints != null && i < hints.size();
      fit(choices.get(i), in + 16, yy + (hint ? 21 : bh / 2 + 6), 16, WHITE, true, iw - 28);
      if (hint)
        fit(hints.get(i), in + 16, yy + 40, 12, 0xffffc65a, true, iw - 28);
      hit(id, "" + i, in, yy - 3, iw, bh + 6);
    }
  }
  private void news(UFGMobileModel.Career c, float x, float y, float width, float height) {
    card(x, y, width, height);
    txt("НОВОСТИ", x + 14, y + 26, 13, MINT, true);
    if (c.report != null) {
      String label = "РАЗБОР МАТЧА";
      float bw = s.measure(UFGRussian.text(label), 12, true) + 24;
      kit.lean(x + width - bw - 8, y + 9, bw, 25, "career_report".equals(pressedId) ? 0xff8f0a1c : 0xff3a3a45);
      center(label, x + width - bw / 2 - 8, y + 26, 12, WHITE, true, bw - 8);
      hit("career_report", "1", x + width - bw - 12, y, bw + 12, 44);
    }
    float ly = y + 52;
    for (String n : c.news) {
      List<String> lines = wrap(n, 13, width - 28);
      if (ly + lines.size() * 17 > y + height - 4)
        break;
      for (String l : lines) {
        txt(l, x + 14, ly, 13, 0xffe7e7eb, false);
        ly += 17;
      }
      s.line(x + 14, ly - 8, x + width - 14, ly - 8, 0x18ffffff, 1);
      ly += 7;
    }
    if (c.news.isEmpty())
      txt("Пока тихо", x + 14, ly, 14, MUTED, false);
  }
  // ---- footballer --------------------------------------------------------------------------------
  private void training(UFGMobileModel.Career c, float top, float bottom) {
    boolean matchDay = c.daysToMatch == 0, full = c.sessions >= c.maxSessions;
    int load = Math.max(0, Math.min(2, v.careerLoad));
    gauge(28, top + 12, Math.min(230, w * .2f), "ЭНЕРГИЯ", c.energy);
    float tx = 28 + Math.min(230, w * .2f) + 24;
    txt(matchDay ? "Сегодня матч: тренировок нет" : c.injury > 0 ? "Травма: только отдых"
            : "Сегодня: " + c.sessions + " из " + c.maxSessions,
        tx, top + 20, 15, matchDay ? GOOD : full || c.injury > 0 ? WARN : WHITE, true);
    String[] loads = {"ЛЕГКО", "ОБЫЧНО", "НА ПРЕДЕЛЕ"};
    float lw = Math.min(138, w * .11f), lx = w - 28 - lw * 3 - 12;
    int risk = c.risk[load];
    right(risk > 0 ? "риск травмы " + risk + "%" : "без риска травмы", lx - 14, top + 20, 14,
        risk >= 10 ? BAD : risk > 0 ? WARN : GOOD, true);
    for (int i = 0; i < 3; i++)
      chip("local.careerLoad", "" + i, loads[i], lx + i * (lw + 6), top - 4, lw, 36, load == i);
    int[] cost = {12, 20, 32};
    float gy = top + 40, gap = 12, cw = (w - 56 - gap * 3) / 4, ch = (bottom - gy - gap) / 2;
    for (int i = 0; i < 7; i++) {
      float x = 28 + (i % 4) * (cw + gap), y = gy + (i / 4) * (ch + gap);
      boolean rest = i == 6;
      int need = cost[load] + (i == 5 ? 5 : 0);
      boolean can = !matchDay && !full && (rest || c.energy >= need && c.injury == 0);
      card(x, y, cw, ch);
      if (rest) {
        txt("ОТДЫХ", x + 16, y + 32, 17, WHITE, true);
        txt("Энергия +30, настроение +2", x + 16, y + 56, 13, MUTED, false);
      } else {
        txt(ATTR_NAMES[i], x + 16, y + 28, 14, MUTED, true);
        right("" + c.attr[i], x + cw - 16, y + 38, 28, WHITE, true);
        fit(ATTR_NOTES[i], x + 16, y + 48, 13, MUTED, false, cw - 80);
        float bw = cw - 32;
        s.rect(x + 16, y + ch - 42, bw, 5, 2.5f, 0x30ffffff);
        s.rect(x + 16, y + ch - 42, bw * c.xp[i] / 100f, 5, 2.5f, MINT);
        txt("до +1: " + (100 - c.xp[i]) + "%", x + 16, y + ch - 18, 12, MUTED, false);
        right("−" + need + " энергии", x + cw - 16, y + ch - 18, 12, WARN, true);
      }
      if (!can)
        s.rect(x, y, cw, ch, 4, 0x700f0f11);
      else
        hit(rest ? "career_rest" : "career_train", rest ? "" : i + " " + load, x, y, cw, ch);
    }
    float ex = 28 + 3 * (cw + gap), ey = gy + ch + gap;
    if (matchDay)
      button("local.careerTab", "0", "К МАТЧУ", ex, ey + ch / 2 - 26, cw, 52, true);
    else {
      boolean done = full || c.injury > 0 || c.sessions > 0;
      if (!done)
        fit("Без тренировки доверие падает", ex + 8, ey + ch / 2 - 36, 13, MUTED, false, cw - 10);
      button("career_day", "", "СЛЕДУЮЩИЙ ДЕНЬ", ex, ey + ch / 2 - 26, cw, 52, done);
    }
  }
  private void skills(UFGMobileModel.Career c, float top, float bottom) {
    float gap = 10, lw = (w - 56) * .64f, rw = w - 56 - lw - 16, x2 = 28 + lw + 16;
    txt("НАВЫКИ", 30, top + 12, 14, MINT, true);
    right(c.perkPoints > 0 ? "Свободных очков: " + c.perkPoints + ". Нажмите на навык"
                           : "Очко — за каждые 3 пункта рейтинга, начиная с 72",
        28 + lw, top + 12, 13, c.perkPoints > 0 ? GOOD : MUTED, c.perkPoints > 0);
    float gy = top + 24, cw = (lw - gap * 2) / 3, ch = (bottom - gy - gap * 2) / 3;
    for (int i = 0; i < c.perks.size() && i < 9; i++) {
      String[] p = c.perks.get(i);
      float x = 28 + (i % 3) * (cw + gap), y = gy + (i / 3) * (ch + gap);
      boolean on = "1".equals(p[2]);
      s.gradient(x, y, cw, ch, 4, on ? 0xf0244b38 : 0xf0282831, 0xf0151519, true);
      s.stroke(x, y, cw, ch, 4, on ? GOOD : c.perkPoints > 0 ? 0x90ffc642 : 0x24ffffff, on ? 1.6f : 1);
      fit(p[0], x + 14, y + 28, 16, on ? WHITE : SOFT, true, cw - 28);
      para(p[1], x + 14, y + 50, 13, MUTED, cw - 28, 2);
      if (on)
        right("есть", x + cw - 12, y + ch - 10, 12, GOOD, true);
      else if (c.perkPoints > 0)
        hit("career_perk", "" + i, x, y, cw, ch);
    }
    txt("СВОИ СПЕЦИАЛИСТЫ", x2 + 2, top + 12, 14, MINT, true);
    right(money(c.money), x2 + rw, top + 12, 15, WHITE, true);
    for (int i = 0; i < c.staff.size() && i < 3; i++) {
      String[] p = c.staff.get(i);  // name, note, level, fee now, fee of the next level
      float y = gy + i * (ch + gap);
      card(x2, y, rw, ch);
      int level = Integer.parseInt(p[2]);
      fit(p[0], x2 + 14, y + 26, 16, WHITE, true, rw - 100);
      for (int k = 0; k < 3; k++)
        s.rect(x2 + rw - 74 + k * 20, y + 16, 16, 8, 2, k < level ? GOOD : 0x30ffffff);
      fit(p[1], x2 + 14, y + 46, 12, MUTED, false, rw - 28);
      String label = level >= 3 ? "Отпустить" : level == 0 ? "Нанять" : "Повысить";
      txt(level > 0 ? money(Long.parseLong(p[3])) + " за матч" : "", x2 + 14, y + ch - 18, 12, SOFT, false);
      float bw = Math.min(190, rw * .55f);
      kit.lean(x2 + rw - bw - 8, y + ch - 38, bw, 30,
          "career_staff".equals(pressedId) && pressedValue.equals("" + i) ? 0xff8f0a1c : level >= 3 ? 0xff3a3a45 : 0xffc8102a);
      center(label + (level < 3 ? " · " + money(Long.parseLong(p[4])) : ""), x2 + rw - bw / 2 - 8, y + ch - 18, 13,
          WHITE, true, bw - 12);
      hit("career_staff", "" + i, x2 + rw - bw - 12, y + ch - 46, bw + 12, 46);
    }
  }
  // ---- coach ----------------------------------------------------------------------------------------
  private static final String[] FOCUS = {"АТАКА", "ОБОРОНА", "ФИЗПОДГОТОВКА", "ТАКТИКА", "ОТДЫХ"};
  private static final String[] FOCUS_NOTES = {"Против контратак, прессинга и глухой обороны",
      "Против владения, флангов и длинного паса", "Силы тратятся медленнее", "Сыгранность в выбранной схеме",
      "Силы и настроение возвращаются"};
  private void week(UFGMobileModel.Career c, float top, float bottom) {
    int[] accents = {0xffff8a5b, 0xffffc642, 0xff52d99b, 0xffffc65a, 0xffb9a3ff};
    int f = Math.max(0, Math.min(4, c.formation));
    int[] now = {c.prepAttack, c.prepDefence, c.stamina, c.known[f], c.fitness};
    String[] labels = {"ОТРАБОТАНА", "ОТРАБОТАНА", "ВЫНОСЛИВОСТЬ", "СХЕМА " + FORMATIONS[f], "СВЕЖЕСТЬ"};
    boolean matchDay = c.daysToMatch == 0, done = c.sessions >= 1;
    float gap = 12, cw = (w - 56 - gap * 4) / 5, ch = (bottom - top) * .46f;
    txt("ТРЕНИРОВКА КОМАНДЫ" + (done ? " · проведена" : ""), 30, top + 10, 13, done ? GOOD : MINT, true);
    float y = top + 20;
    ch -= 20;
    for (int i = 0; i < 5; i++) {
      float x = 28 + i * (cw + gap);
      boolean on = c.focus == i;
      s.gradient(x, y, cw, ch, 4, on ? alpha(accents[i], .5f) : 0xf032323b, 0xf017171b, true);
      s.stroke(x, y, cw, ch, 4, on ? accents[i] : 0x30ffffff, on ? 2 : 1);
      s.rect(x + 12, y, cw - 24, 4, 2, accents[i]);
      fit(FOCUS[i], x + 14, y + 30, 16, WHITE, true, cw - 28);
      para(FOCUS_NOTES[i], x + 14, y + 52, 12.5f, SOFT, cw - 28, 3);
      gauge(x + 14, y + ch - 20, cw - 28, labels[i], now[i], accents[i]);
      hit("career_focus", "" + i, x, y, cw, ch);
    }
    float oy = y + ch + 30, oh = bottom - oy, ow = (w - 56) * .64f, bx = 28 + ow + 18, bw = w - 28 - bx;
    txt("ДЕЛО ТРЕНЕРА: ОДНО В ДЕНЬ" + (c.office > 0 ? " · сделано" : ""), 30, oy - 10, 13, c.office > 0 ? GOOD : MINT, true);
    float tw = (ow - gap * 2) / 3;
    for (int i = 0; i < c.offices.size() && i < 3; i++) {
      float x = 28 + i * (tw + gap);
      boolean on = c.office == i + 1, can = c.office == 0 && !matchDay && !(i == 0 && c.rivalStudied);
      card(x, oy, tw, oh);
      if (on)
        s.stroke(x, oy, tw, oh, 4, GOOD, 1.6f);
      fit(c.offices.get(i)[0], x + 14, oy + 28, 15, WHITE, true, tw - 28);
      para(i == 0 && c.rivalStudied ? "Соперник разобран. Смотрите «Тактику»" : c.offices.get(i)[1], x + 14, oy + 50, 13,
          MUTED, tw - 28, 3);
      if (can)
        hit("career_office", "" + i, x, oy, tw, oh);
      else if (!on)
        s.rect(x, oy, tw, oh, 4, 0x600f0f11);
    }
    if (matchDay) {
      fit("Сегодня матч", bx, oy + 30, 17, GOOD, true, bw);
      button("local.careerTab", "0", "К МАТЧУ", bx, oy + oh - 54, bw, 52, true);
    } else {
      button("career_train_team", "", done ? "ТРЕНИРОВКА ПРОВЕДЕНА" : "ПРОВЕСТИ ТРЕНИРОВКУ", bx, oy, bw,
          Math.min(54, oh * .46f), !done);
      button("career_day", "", "СЛЕДУЮЩИЙ ДЕНЬ", bx, oy + oh - Math.min(54, oh * .46f), bw, Math.min(54, oh * .46f), done);
    }
  }
  private void tactics(UFGMobileModel.Career c, float top, float bottom) {
    float hgt = bottom - top, pw = Math.min((w - 56) * .34f, hgt * 1.15f);
    pitch(c, 28, top, pw, hgt);
    float x = 28 + pw + 16, cw = w - 28 - x, oh = Math.min(122, hgt * .35f);
    card(x, top, cw, oh);
    String head = "СОПЕРНИК" + (c.rivalStyle.isEmpty() ? "" : ": " + c.rivalStyle)
        + (c.rivalFormation.isEmpty() ? "" : " · " + c.rivalFormation);
    fit(head, x + 14, top + 24, 14, MINT, true, cw - 260);
    float ty = para(c.rivalClue, x + 14, top + 46, 13, SOFT, cw - 28, 2);
    if (c.rivalStudied) {
      fit("Опасность: " + c.rivalDanger, x + 14, ty + 2, 13, 0xffffb3bc, false, cw - 28);
      fit("Слабое место: " + c.rivalWeak, x + 14, ty + 21, 13, 0xff9fe2ce, false, cw - 28);
    } else
      fit("Разбор соперника («Неделя») покажет его слабое место", x + 14, ty + 4, 13, MUTED, false, cw - 28);
    if (c.rivalStarRating > 0) {
      String star = surname(c.rivalStar) + " " + c.rivalStarRating;
      chip("career_mark", "", "ОПЕКАТЬ: " + star, x + cw - 238, top + 6, 230, 30, c.mark);
    }
    String[][] options = {FORMATIONS, {"Оборона", "Баланс", "Атака"}, {"Низкий", "Средний", "Высокий"},
        {"Медленный", "Средний", "Быстрый"}, {"Узко", "Средне", "Широко"}};
    String[] labels = {"СХЕМА", "НАСТРОЙ", "ПРЕССИНГ", "ТЕМП", "ШИРИНА"};
    String[] fields = {"formation", "mentality", "pressing", "tempo", "width"};
    int[] values = {c.formation, c.mentality, c.pressing, c.tempo, c.width};
    float ry = top + oh + 10, rowH = (bottom - ry) / 5, lab = Math.min(110, cw * .17f);
    for (int r = 0; r < 5; r++) {
      float y = ry + r * rowH, bh = Math.min(38, rowH - 6);
      txt(labels[r], x + 2, y + bh / 2 + 5, 13, MUTED, true);
      int n = options[r].length;
      float g = 6, bw = (cw - lab - g * (n - 1)) / n;
      for (int i = 0; i < n; i++)
        chip("career_tactic", fields[r] + " " + i, options[r][i] + (r == 0 ? " · " + c.known[i] + "%" : ""),
            x + lab + i * (bw + g), y, bw, bh, values[r] == i);
    }
  }
  /** "Vini Jr." stays whole, "Kylian Mbappé" becomes "Mbappé". */
  static String surname(String name) {
    int at = name.lastIndexOf(' ');
    return at < 0 || name.length() - at <= 4 ? name : name.substring(at + 1);
  }
  private void pitch(UFGMobileModel.Career c, float x, float top, float pw, float ph) {
    s.gradient(x, top, pw, ph, 4, 0xff1d6b45, 0xff134a30, true);
    for (int k = 0; k < 6; k++)
      s.rect(x, top + k * ph / 6, pw, ph / 12, 0, 0x10ffffff);
    s.stroke(x + 10, top + 10, pw - 20, ph - 20, 6, 0x80ffffff, 1.5f);
    s.line(x + 10, top + ph / 2, x + pw - 10, top + ph / 2, 0x80ffffff, 1.5f);
    s.oval(x + pw / 2 - 28, top + ph / 2 - 28, 56, 56, 0x80ffffff, 1.5f);
    int f = Math.max(0, Math.min(4, c.formation));
    for (int i = 0; i < 11; i++) {
      float fx = FORMATION_DOTS[f][i][0], fy = FORMATION_DOTS[f][i][1];
      // Keeper on his own row at the bottom; outfield lines spread above him.
      float dx = x + pw / 2 - fy * (pw / 2 - 40),
            dy = i == 0 ? top + ph - 36 : top + ph - 88 - (fx + 1) / 2 * (ph - 126);
      String[] p = i < c.squad.size() ? c.squad.get(i) : null;
      boolean tired = p != null && Integer.parseInt(p[5]) < 60;
      s.circle(dx, dy, 14, i == 0 ? 0xffffc65a : 0xffeff7ff);
      s.circle(dx, dy, 11.5f, i == 0 ? 0xff3a2808 : tired ? 0xffa36a12 : 0xffe5142e);
      if (p == null)
        continue;
      center(p[2], dx, dy + 4, 10, WHITE, true, 22);
      String name = surname(p[0]);
      center(name, dx, dy + 25, 10, WHITE, true, 76);
    }
  }
  private void squad(UFGMobileModel.Career c, float top, float bottom) {
    float gap = 16, lw = (w - 56 - gap) * .54f, rw = w - 56 - gap - lw, x2 = 28 + lw + gap;
    boolean picked = false;
    for (String[] p : c.squad)
      picked |= p[4].equals("" + v.careerPick);
    txt("ОСНОВА", 30, top + 14, 14, MINT, true);
    fit(picked ? "Теперь нажмите, с кем поменять" : "Нажмите на двух игроков, чтобы поменять их местами",
        110, top + 14, 13, picked ? WARN : MUTED, picked, lw - 90);
    txt("ЗАПАСНЫЕ", x2 + 2, top + 14, 14, MINT, true);
    float bw = Math.min(210, rw * .5f);
    chip("career_best", "", "СОБРАТЬ ЛУЧШИХ", x2 + rw - bw, top - 8, bw, 30, false);
    float gy = top + 26, rowH = (bottom - gy) / 11;
    int bench = Math.max(0, c.squad.size() - 11);
    v.maxScroll = Math.max(0, bench * rowH - (bottom - gy));
    v.scroll = Math.max(0, Math.min(v.scroll, v.maxScroll));
    for (int i = 0; i < Math.min(11, c.squad.size()); i++)
      squadRow(c.squad.get(i), 28, gy + i * rowH, lw, rowH - 3, picked);
    s.clip(x2, gy, rw, bottom - gy);
    for (int i = 11; i < c.squad.size(); i++) {
      float y = gy + (i - 11) * rowH - v.scroll;
      if (y + rowH > gy && y < bottom)
        squadRow(c.squad.get(i), x2, y, rw, rowH - 3, picked);
    }
    s.unclip();
  }
  private void squadRow(String[] p, float x, float y, float width, float height, boolean picked) {
    boolean me = p[4].equals("" + v.careerPick), starter = "1".equals(p[3]), out = "1".equals(p[7]);
    int energy = Integer.parseInt(p[5]);
    s.rect(x, y, width, height, 3, me ? 0xffb80c22 : starter ? 0xe626262e : 0xc01d1d23);
    float b = y + height / 2 + 5;
    if (starter)
      txt(UFGPositions.shortLabel(p[6]), x + 10, b, 12, out ? BAD : MINT, true);
    txt(UFGPositions.shortLabel(p[1]), x + (starter ? 58 : 10), b, 12, out ? BAD : MUTED, true);
    float nx = x + (starter ? 106 : 58);
    fit(p[0], nx, b, 14, WHITE, starter, x + width - 178 - nx);
    txt(p[2], x + width - 166, b, 14, WHITE, true);
    s.rect(x + width - 132, y + height / 2 - 3, 82, 6, 3, 0x30ffffff);
    s.rect(x + width - 132, y + height / 2 - 3, 82 * energy / 100f, 6, 3, toneFor(energy));
    right(energy + "%", x + width - 8, b, 12, toneFor(energy), true);
    hit(picked && !me ? "career_swap" : "local.careerPick", picked && !me ? v.careerPick + " " + p[4] : p[4], x, y,
        width, height + 3);
  }
  private void club(UFGMobileModel.Career c, float top, float bottom) {
    float lw = (w - 56) * .42f, hgt = bottom - top;
    card(28, top, lw, hgt);
    txt(c.budget < 0 ? "ДОЛГ КЛУБА" : "БЮДЖЕТ НА ИГРОКОВ", 44, top + 28, 13, MUTED, true);
    txt(money(Math.abs(c.budget)), 44, top + 66, 34, c.budget < 0 ? BAD : WHITE, true);
    fit("Сила состава: " + c.clubRating, 44, top + 94, 15, SOFT, false, lw - 32);
    float oy = top + 122;
    if (!c.offers.isEmpty())
      txt("ВАС ЗОВУТ ДРУГИЕ КЛУБЫ", 44, oy, 12, WARN, true);
    for (String[] o : c.offers) {
      oy += 10;
      if (oy + 40 > top + hgt - 72)
        break;
      crest(model.team(Integer.parseInt(o[0])), 44, oy, 32);
      fit(o[1], 88, oy + 22, 15, WHITE, true, lw - 190);
      s.gradient(28 + lw - 104, oy + 1, 84, 32, 4, 0xfff01f39, 0xffb80c22, true);
      center("ПРИНЯТЬ", 28 + lw - 62, oy + 22, 12, WHITE, true, 76);
      hit("career_offer_accept", o[0], 28 + lw - 104, oy - 4, 84, 42);
      oy += 34;
    }
    button("career_market", "", "РЫНОК ИГРОКОВ", 44, top + hgt - 60, lw - 32, 48, true);
    float x = 28 + lw + 16, cw = w - 28 - x, gap = 10, ch = (hgt - 22 - gap * 3) / 4;
    txt("ВАШИ НАВЫКИ РАСТУТ ОТ ТОГО, ЧТО ВЫ ДЕЛАЕТЕ", x + 2, top + 12, 13, MINT, true);
    for (int i = 0; i < c.skills.size() && i < 4; i++) {
      String[] p = c.skills.get(i);  // name, note, level, percent to the next one
      float y = top + 22 + i * (ch + gap);
      card(x, y, cw, ch);
      fit(p[0], x + 16, y + 26, 16, WHITE, true, cw * .4f);
      fit(p[1], x + 16, y + 47, 13, MUTED, false, cw - 110);
      right(p[2] + " / 10", x + cw - 16, y + 30, 19, WHITE, true);
      s.rect(x + 16, y + ch - 13, cw - 32, 5, 2.5f, 0x30ffffff);
      s.rect(x + 16, y + ch - 13, (cw - 32) * Integer.parseInt(p[3]) / 100f, 5, 2.5f, MINT);
    }
  }
  // ---- the quick match and the analysis -----------------------------------------------------------------
  private void scoreBand(int home, int away, int hg, int ag, String under, float y) {
    UFGMobileModel.Team a = model.team(home), b = model.team(away);
    s.gradient(28, y, w - 56, 62, 4, 0xf0282831, 0xf0141418, true);
    float cx = w / 2, name = (w - 56) / 2 - 150;
    crest(a, 40, y + 9, 44);
    crest(b, w - 84, y + 9, 44);
    fit(a == null ? "" : a.name, 98, y + 38, 20, WHITE, true, name);
    String right = v.trim(b == null ? "" : b.name, 20, true, name);
    txt(right, w - 98 - s.measure(right, 20, true), y + 38, 20, WHITE, true);
    kit.lean(cx - 66, y + 4, 132, 38, 0xffb80c22);
    kit.headlineCenter(hg + " : " + ag, cx, y + 34, 36, WHITE, 120);
    center(under, cx, y + 57, 12, SOFT, true, 200);
  }
  private void quick(UFGMobileModel.Career c) {
    UFGMobileModel.Quick q = c.quick;
    float y = 80, top = y + 74, bottom = h - 26, lw = (w - 56 - 16) * .48f, x2 = 28 + lw + 16, rw = w - 28 - x2;
    scoreBand(q.home, q.away, q.homeGoals, q.awayGoals,
        q.finished ? "МАТЧ ОКОНЧЕН" : q.minute == 45 && q.mode == 2 ? "ПЕРЕРЫВ" : q.minute + "-я минута", y);
    card(28, top, lw, bottom - top);
    txt("ХОД МАТЧА", 44, top + 26, 13, MINT, true);
    // The latest lines stay in view.
    int[] tones = {SOFT, GOOD, BAD, 0xff9fe2ce, 0xffffc09a};
    float room = bottom - top - 44, used = 0;
    int first = q.feed.size();
    while (first > 0) {
      float need = wrap(q.feed.get(first - 1)[2], 14, lw - 90).size() * 19 + 7;
      if (used + need > room)
        break;
      used += need;
      first--;
    }
    float ly = top + 52;
    for (int i = first; i < q.feed.size(); i++) {
      String[] f = q.feed.get(i);
      int kind = Math.max(0, Math.min(4, Integer.parseInt(f[1])));
      if (kind == 1 || kind == 2)
        s.rect(36, ly - 16, lw - 16, wrap(f[2], 14, lw - 90).size() * 19 + 3, 3, kind == 1 ? 0x3052d99b : 0x30ff6b6b);
      txt(f[0] + "'", 44, ly, 13, tones[kind], true);
      for (String l : wrap(f[2], 14, lw - 90)) {
        txt(l, 86, ly, 14, kind == 0 ? SOFT : kind == 1 || kind == 2 ? WHITE : tones[kind], kind == 1 || kind == 2);
        ly += 19;
      }
      ly += 7;
    }
    if (q.feed.isEmpty())
      txt("Пока без опасных моментов", 44, ly, 14, MUTED, false);
    card(x2, top, rw, bottom - top);
    if (!q.finished) {
      event(q.title, q.text, q.choices, q.hints, "career_answer", x2, top, rw, bottom - top, 0xffffc65a,
          q.minute + "-я МИНУТА");
      return;
    }
    int mine = q.home == c.club ? q.homeGoals - q.awayGoals : q.awayGoals - q.homeGoals;
    center(mine > 0 ? "ПОБЕДА" : mine < 0 ? "ПОРАЖЕНИЕ" : "НИЧЬЯ", x2 + rw / 2, top + (bottom - top) * .42f, 40,
        mine > 0 ? GOOD : mine < 0 ? BAD : WHITE, true, rw - 40);
    button("career_continue", "", "РАЗБОР МАТЧА", x2 + 16, bottom - 66, rw - 32, 52, true);
  }
  private void report(UFGMobileModel.Career c) {
    UFGMobileModel.Report r = c.report;
    float y = 80, top = y + 74, bottom = h - 26, lw = (w - 56 - 16) * .36f, x2 = 28 + lw + 16, rw = w - 28 - x2;
    scoreBand(r.home, r.away, r.homeGoals, r.awayGoals, "РАЗБОР МАТЧА", y);
    card(28, top, lw, bottom - top);
    int tone = r.rating >= 70 ? GOOD : r.rating >= 58 ? WARN : BAD;
    s.gradient(44, top + 14, 84, 66, 4, r.rating > 0 ? alpha(tone, .5f) : 0xff33333b, 0xff1b1b20, true);
    center(r.mark, 86, top + 58, 32, WHITE, true, 80);
    txt(c.mode == 2 ? "ОЦЕНКА ТРЕНЕРУ" : "ВАША ОЦЕНКА", 142, top + 30, 12, MUTED, true);
    para(r.note, 142, top + 50, 13, SOFT, lw - 130, 2);
    float cy = top + 106;
    float step = Math.min(27, (bottom - 72 - cy) / Math.max(1, r.changes.size()));
    for (String[] p : r.changes) {
      long a = Long.parseLong(p[1]), b = Long.parseLong(p[2]);
      fit(p[0], 44, cy, 14, SOFT, false, lw - 160);
      right(a + " → " + b, 28 + lw - 16, cy, 14, b > a ? GOOD : BAD, true);
      cy += step;
    }
    button("career_report", "0", "ДАЛЬШЕ", 44, bottom - 60, lw - 32, 48, true);
    card(x2, top, rw, bottom - top);
    txt(c.mode == 2 ? "ЧТО РЕШИЛО МАТЧ" : "ИЗ ЧЕГО СЛОЖИЛАСЬ ОЦЕНКА", x2 + 16, top + 26, 13, MINT, true);
    float gy = top + 38, rowH = Math.min(46, (bottom - gy - 6) / Math.max(1, r.factors.size()));
    for (String[] f : r.factors) {
      int value = Integer.parseInt(f[0]);
      boolean two = !f[2].isEmpty() && rowH >= 37;
      int ink = value > 0 ? GOOD : value < 0 ? BAD : WARN;
      s.rect(x2 + 12, gy, rw - 24, rowH - 4, 3, 0x14ffffff);
      s.rect(x2 + 12, gy, 4, rowH - 4, 0, ink);
      String shown = value == 0 ? "!" : c.mode == 2 ? (value > 0 ? "+" : "−") + Math.abs(value)
          : (value > 0 ? "+" : "−") + Math.abs(value) / 10 + "." + Math.abs(value) % 10;
      center(shown, x2 + 44, gy + rowH / 2 + 4, 17, ink, true, 50);
      if (two) {
        fit(f[1], x2 + 76, gy + rowH / 2 - 5, 14, WHITE, true, rw - 100);
        fit(f[2], x2 + 76, gy + rowH / 2 + 12, 13, SOFT, false, rw - 100);
      } else
        fit(f[1] + (f[2].isEmpty() ? "" : ": " + f[2]), x2 + 76, gy + rowH / 2 + 4, 14, WHITE, false, rw - 100);
      gy += rowH;
    }
    if (r.factors.isEmpty())
      txt(c.mode == 2 ? "Команды сыграли на равных" : "Вы не играли", x2 + 16, gy + 20, 15, MUTED, false);
  }
  // ---- the live match of a coach ----------------------------------------------------------------------------
  private static final String[] ORDER_NAMES = {"НАСТРОЙ", "ПРЕССИНГ", "ТЕМП", "ШИРИНА"};
  private static final String[][] ORDERS = {{"Оборона", "Баланс", "Атака"}, {"Низкий", "Средний", "Высокий"},
      {"Медленный", "Средний", "Быстрый"}, {"Узко", "Средне", "Широко"}};
  void live() {
    bind();
    // Pause (top right) and the "..." button just left of it.
    s.circle(w - 50, 48, 24, 0xd02c2c35);
    s.rect(w - 58, 38, 5, 20, 1, WHITE);
    s.rect(w - 47, 38, 5, 20, 1, WHITE);
    hit("pause", "", w - 82, 14, 64, 72);
    float mx = w - 114, my = 48;
    s.circle(mx, my, 24, v.coachMenu ? 0xffeff7ff : 0xd02c2c35);
    for (int i = -1; i <= 1; i++)
      s.circle(mx + i * 8, my, 3.2f, v.coachMenu ? BG : WHITE);
    hit("local.coachMenu", "", mx - 30, 14, 60, 72);
    if (v.coachMenu) {
      float bw = 104, bh = 42, lab = 92, bx = w - 28 - lab - 3 * (bw + 4), by = 86;
      s.rect(bx - 12, by - 10, lab + 3 * (bw + 4) + 20, 4 * (bh + 6) + 14, 4, 0xe6131317);
      for (int r = 0; r < 4; r++) {
        float y = by + r * (bh + 6);
        txt(ORDER_NAMES[r], bx, y + bh / 2 + 5, 13, MUTED, true);
        for (int i = 0; i < 3; i++)
          chip("career_order", (r + 1) + " " + i, ORDERS[r][i], bx + lab + i * (bw + 4), y, bw, bh,
              model.coachPlan[r + 1] == i);
      }
    }
    if (model.coachCase != null) {
      float cw = Math.min(430, w * .36f), ch = 74 + 42 + model.coachCase.choices.size() * 49 + 20;
      float x = 24, y = h - ch - 20;
      s.rect(x, y, cw, ch, 4, 0xe6131317);
      event(model.coachCase.title, model.coachCase.text, model.coachCase.choices, null, "career_case", x, y, cw, ch,
          0xffffc65a, "ПОМОЩНИК · " + model.coachCase.minute + "-я МИНУТА");
    } else if (!model.notice.isEmpty()) {
      float tw = Math.min(w * .6f, s.measure(UFGRussian.text(model.notice), 15, true) + 36);
      s.rect((w - tw) / 2, h - 54, tw, 34, 4, 0xd0131317);
      center(model.notice, w / 2, h - 31, 15, WHITE, true, tw - 16);
    }
  }
  /** The talk at half time, in the place of the statistics rows. */
  boolean breakTalk(float top, float bottom) {
    if (v.model.careerLive != 2 || v.model.coachCase == null)
      return false;
    bind();
    UFGMobileModel.Quick q = model.coachCase;
    float half = (w - 56) * .44f, x = 28 + half + 20, bw = w - 28 - x, n = Math.max(1, q.choices.size()),
          bh = Math.min(62, (bottom - top - (n - 1) * 8) / n);
    s.rect(28, top, half, bottom - top, 4, 0xd01b1b22);
    s.rect(28, top, 4, bottom - top, 0, 0xffffc65a);
    txt("РАЗДЕВАЛКА", 48, top + 28, 13, 0xffffc65a, true);
    para(q.text, 48, top + 56, 17, WHITE, half - 36, 5);
    for (int i = 0; i < q.choices.size(); i++)
      chip("career_case", "" + i, q.choices.get(i), x, top + i * (bh + 8), bw, bh, false);
    return true;
  }
}
