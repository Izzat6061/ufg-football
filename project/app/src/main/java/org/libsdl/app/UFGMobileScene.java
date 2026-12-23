// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/** Shared production Canvas renderer: touch targets are independent of desktop widgets. */
final class UFGMobileScene {
  static final float BASE_WIDTH = 1080, BASE_HEIGHT = 600;
  interface Surface {
    void rect(float x, float y, float w, float h, float radius, int color);
    void stroke(float x, float y, float w, float h, float radius, int color, float weight);
    default void oval(float x, float y, float w, float h, int color, float weight) {
      stroke(x, y, w, h, h / 2, color, weight);
    }
    void circle(float x, float y, float r, int color);
    void arc(float x, float y, float r, float sweep, int color, float weight);
    default void arcFrom(
        float x, float y, float r, float start, float sweep, int color, float weight) {
      arc(x, y, r, sweep, color, weight);
    }
    void line(float x, float y, float x2, float y2, int color, float weight);
    void text(String text, float x, float baseline, float size, int color, boolean bold);
    default void italicText(String text, float x, float baseline, float size, int color) {
      text(text, x, baseline, size, color, true);
    }
    float measure(String text, float size, boolean bold);
    boolean image(String path, float x, float y, float w, float h);
    default boolean imageCover(String path, float x, float y, float w, float h) {
      return image(path, x, y, w, h);
    }

    void clip(float x, float y, float w, float h);
    void unclip();
    default void pushLayer(float cx, float cy, float scale, float dy, float alpha) {}
    default void popLayer() {}
    /** Linear gradient fill, start colour at the left (or top when vertical). */
    default void gradient(float x, float y, float w, float h, float radius, int from, int to,
        boolean vertical) {
      final int steps = 16;
      for (int i = 0; i < steps; i++) {
        int c = mix(from, to, (i + .5f) / steps);
        if (vertical)
          rect(x, y + h * i / steps, w, h / steps, 0, c);
        else
          rect(x + w * i / steps, y, w / steps, h, 0, c);
      }
    }
    /** 2027.55 headline face of the menus: heavy, condensed, italic (media/fonts/ufg). */
    default void display(String text, float x, float baseline, float size, int color) {
      text(text, x, baseline, size, color, true);
    }
    /** 2027.57 the same letters shaded from top to foot (titles of the trailer). */
    default void displayShade(String text, float x, float baseline, float size, int from, int to) {
      display(text, x, baseline, size, from);
    }
    default float displayWidth(String text, float size) {
      return measure(text, size, true);
    }
    /** Picture filling a convex outline; zoom 1 just covers it, fx / fy say what stays in view. */
    default boolean photo(String path, float[] xs, float[] ys, float zoom, float fx, float fy) {
      float x0 = Math.min(xs[0], xs[3]), x1 = Math.max(xs[1], xs[2]);
      return imageCover(path, x0, ys[0], x1 - x0, ys[2] - ys[0]);
    }
    /** Convex outline filled with a linear gradient across its bounding box. */
    default void shade(float[] xs, float[] ys, int from, int to, boolean vertical) {
      polygon(xs, ys, mix(from, to, .5f));
    }
    /** Filled polygon (TV-style slanted panels); falls back to its bounding box. */
    default void polygon(float[] xs, float[] ys, int color) {
      float x0 = xs[0], x1 = xs[0], y0 = ys[0], y1 = ys[0];
      for (int i = 1; i < xs.length; i++) {
        x0 = Math.min(x0, xs[i]);
        x1 = Math.max(x1, xs[i]);
        y0 = Math.min(y0, ys[i]);
        y1 = Math.max(y1, ys[i]);
      }
      rect(x0, y0, x1 - x0, y1 - y0, 0, color);
    }
  }
  static int mix(int a, int b, float t) {
    t = Math.max(0, Math.min(1, t));
    int out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
      int ca = (a >>> shift) & 255, cb = (b >>> shift) & 255;
      out |= (Math.round(ca + (cb - ca) * t) & 255) << shift;
    }
    return out;
  }
  static int alpha(int color, float a) {
    return (Math.round(Math.max(0, Math.min(1, a)) * 255) << 24) | (color & 0xffffff);
  }
  static final class Hit {
    final String id, value;
    final float x, y, w, h;
    Hit(String id, String value, float x, float y, float w, float h) {
      this.id = id;
      this.value = value;
      this.x = x;
      this.y = y;
      this.w = w;
      this.h = h;
    }
    boolean contains(float px, float py) {
      return px >= x && px <= x + w && py >= y && py <= y + h;
    }
  }
  // 2027.55: the colours of the game's logo (UFGMenuKit). MINT marks values, BLUE the choice.
  static final int BG = UFGMenuKit.INK, PANEL = 0xf0141419, SOFT = 0xf024242c,
                   WHITE = UFGMenuKit.WHITE, MUTED = UFGMenuKit.GREY, LIME = UFGMenuKit.RED,
                   MINT = UFGMenuKit.GOLD, BLUE = UFGMenuKit.RED;
  final UFGMenuKit kit = new UFGMenuKit();
  private String entranceKey = "";
  final List<Hit> hits = new ArrayList<>();
  int home = 3, away = 8, step, picking, minutes = 10, fps = 60, quality = 2;
  boolean trainingHubOpen = false;
  int trainingMode = 0; // 0=none, 1..7=pass/dribble/shots/freekick/penalty/freeplay/match
  boolean trainingSubsBibs = true;
  private boolean cameFromTraining;
  /** 2027.54: a finished drill returns to the list of drills it was started from. */
  void trainingReturn(UFGMobileModel next) {
    if (next.training > 0) {
      cameFromTraining = true;
    } else if ("playing".equals(next.kind)) {
      cameFromTraining = false;
    } else if (cameFromTraining && "home".equals(next.kind)) {
      cameFromTraining = false;
      trainingHubOpen = true;
      trainingMode = 0;
    }
  }
  int turf;  // 2027.37: 0 = original League Soccer turf, 1 = UFG turf
  int weather, lighting;  // 0 auto, 1 clear/day, 2 rain/night (2026.21.14)
  // 2027.48 pre-match flow (quick match and tournament): 1 opponent level dialog, 2 preparing,
  // 3 the match screen (both clubs, the stadium, "Параметры матча", "Начать матч"),
  // 4 the parameter list, 5 the choice dialog for one parameter (prematchRow).
  int prematch, prematchHome, prematchAway, prematchRow, prematchChoice;
  boolean prematchCompetition;
  long prematchAt;
  String prematchTitle = "";
  static final int[] PREMATCH_MINUTES = {5, 10, 15, 20};
  int squadTab, squadSelection;
  int competitionTab;
  int pickerLeague;      // club picker league filter, 0 = all leagues
  boolean leagueMenu;    // league filter overlay open
  int marketTab, marketSelection;
  UFGMobileModel.PlayerCard revealPlayer;
  UFGRevealTimeline revealTimeline;
  int marketFilterStage, marketFilterLeague, marketSort;
  String marketClubCode = "";
  private final UFGMarketQuery marketQuery = new UFGMarketQuery();
  int primaryTeam;
  String draggingId = "";
  float dragX, dragY;
  private final float[] cardX = new float[64], cardY = new float[64];
  float difficulty = .25f, scroll, maxScroll;
  long timeMs;
  private String goalEvent = "";
  private int goalSeconds;
  String pressedId = "", pressedValue = "";
  boolean help, graphics, benchOpen;
  String tip = "";  // in-match control hint (first matches)
  String filter = "";
  private Surface s;
  private float w, h;
  private UFGMobileModel model;
  private void box(float x, float y, float width, float height, int color) {
    s.rect(x, y, width, height, 6, color);
    s.rect(x, y, width, 1.2f, 0, 0x24ffffff);
  }
  private void txt(String text, float x, float y, float size, int color, boolean bold) {
    s.text(UFGRussian.text(text), x, y, size, color, bold);
  }
  private String trim(String text, float size, boolean bold, float max) {
    text = UFGRussian.text(text);
    if (s.measure(text, size, bold) <= max)
      return text;
    int end = text.length();
    while (end > 0 && s.measure(text.substring(0, end) + "...", size, bold) > max) end--;
    return text.substring(0, end) + "...";
  }
  private void fit(String text, float x, float y, float size, int color, boolean bold, float max) {
    txt(trim(text, size, bold, max), x, y, size, color, bold);
  }
  private void center(
      String text, float x, float y, float size, int color, boolean bold, float max) {
    text = trim(text, size, bold, max);
    txt(text, x - s.measure(text, size, bold) / 2, y, size, color, bold);
  }
  private void hit(String id, String value, float x, float y, float width, float height) {
    hits.add(new Hit(id, value, x, y, width, height));
  }
  private void arrow(float x, float y, int color, boolean back) {
    kit.chevron(x, y, 11, color, back);
  }
  private void button(String id, String value, String label, float x, float y, float width,
      float height, boolean primary) {
    boolean down = id.equals(pressedId);
    float d = height * UFGMenuKit.LEAN / 2, bx = x + d, bw = width - 2 * d;
    if (primary) {
      kit.leanShade(bx, y, bw, height, down ? 0xffff4257 : 0xfff01f39, down ? 0xffc8102a : 0xffb80c22, true);
      kit.glint(bx, y, bw, height);
    } else {
      kit.leanShade(bx, y, bw, height, down ? 0xff4a4a57 : 0xf230303a, down ? 0xff363641 : 0xf21d1d24, true);
      s.polygon(UFGMenuKit.leanX(bx, 4, height), UFGMenuKit.leanY(y, height), primary ? WHITE : 0xffe5142e);
    }
    String text = UFGMenuKit.up(label);
    float size = Math.min(34, height * .56f);
    kit.headline(text, x + d + 20, y + height / 2 + size * .33f, size, WHITE, width - 2 * d - 58);
    kit.chevron(x + width - d - 24, y + height / 2, Math.min(12, height * .2f), WHITE, false);
    hit(id, value, x, y, width, height);
  }
  void render(Surface surface, UFGMobileModel data, float width, float height) {
    renderContent(surface, data, width, height);
    if (prematch > 0 && ("teams".equals(data.kind) || "competitions".equals(data.kind)))
      prematchLayer();
    if (trailerAsk)
      trailerQuestion();
    if (data.forfeitConfirm) {
      hits.clear();
      s.rect(0, 0, w, h, 0, 0xb80a0a0c);
      float x = w * .22f, bw = w * .56f, y = h * .31f;
      box(x, y, bw, 206, 0xff202025);
      center(data.training > 0 ? "ЗАВЕРШИТЬ ТРЕНИРОВКУ?" : "ТЕХНИЧЕСКОЕ ПОРАЖЕНИЕ?", w / 2, y + 53,
          21, WHITE, true, bw - 40);
      if (data.training == 0)  // 2027.53: say what it costs, also while leading
        center("Матч будет засчитан как поражение 0:3 — без очков", w / 2, y + 84, 14, 0xffffb4a8,
            false, bw - 40);
      float b = (bw - 60) / 2;
      button("forfeit_cancel", "", "ОТМЕНА", x + 20, y + 117, b, 58, false);
      button("forfeit_confirm", "", "ПОДТВЕРДИТЬ", x + 40 + b, y + 117, b, 58, true);
    }
    if (data.transition) {
      float elapsed = data.transitionElapsed
          + (data.snapshotTime == 0 ? 0 : Math.max(0, timeMs - data.snapshotTime));
      float cover = elapsed < 550 ? UFGIntroState.smooth(elapsed / 550f)
                                  : 1 - UFGIntroState.smooth((elapsed - 650) / 600f);
      s.rect(0, 0, w, h, 0, ((int) (255 * cover) << 24));
      hits.clear();
    }
  }
  private void renderContent(Surface surface, UFGMobileModel data, float width, float height) {
    s = surface;
    model = data;
    w = width;
    h = height;
    hits.clear();
    maxScroll = 0;
    kit.begin(surface, width, height, timeMs);
    String key = data.kind + data.competitionScreen + ':' + competitionTab + help + graphics + picking
        + step + squadTab + careerTab + careerStep + trainingHubOpen + ':' + prematch + ':' + marketTab + data.career.mode + data.matchPhase;
    if (!key.equals(entranceKey)) {
      entranceKey = key;
      kit.entered = timeMs;
    }
    if (revealPlayer != null) {
      reveal();
      return;
    }
    if (!"squad".equals(data.kind) && !"lineup".equals(data.kind))
      squadSelection = 0;
    if (!"broadcast".equals(data.kind))
      goalEvent = "";
    if ("broadcast".equals(data.kind)) {
      broadcast();
      return;
    }
    if ("trailer".equals(data.kind))
      return;  // the live trailer: UFGTrailerFilm draws its titles
    if ("playing".equals(data.kind)) {
      if (data.trainingDrill)
        return;  // 2027.47: a training drill has no teams, score or clock (UFGTrainingOverlay)
      if (data.introRunning() && !data.introOver())
        presentation();
      else if (data.sentOffMs >= 0)
        sentOff();
      else {
        score();
        if (data.careerLive == 2)
          coachCalls();
      }
      return;
    }
    if ("transition".equals(data.kind))
      return;
    if ("result".equals(data.kind) || "breakStats".equals(data.kind)
        || "breakHub".equals(data.kind)) {
      matchBreak();
      return;
    }
    if ("pause".equals(data.kind) && !help && !graphics && !data.settings) {
      pauseMenu();
      return;
    }
    menuBackdrop();
    if ("boot".equals(data.kind) || "loading".equals(data.kind)) {
      loading();
      return;
    }
    if (("squad".equals(data.kind) || "lineup".equals(data.kind)) && !help && !graphics
        && picking == 0 && !model.cards.isEmpty() && !(squadTab == 1 && !model.liveLineup)) {
      squad();
      return;
    }
    header();
    if (model.roomActive && !("room".equals(model.kind) || "roomLost".equals(model.kind)))
      button("room_leave", "", "ПОКИНУТЬ КОМНАТУ", w - 294, 102, 266, 44, false);
    if (graphics) {
      graphics();
      return;
    }
    if (help) {
      help();
      return;
    }
    if (picking != 0) {
      picker();
      return;
    }
    if ("room".equals(data.kind) || "roomLost".equals(data.kind)) {
      room();
      return;
    }
    if ("market".equals(data.kind)) {
      market();
      return;
    }
    if ("competitions".equals(data.kind)) {
      competitions();
      return;
    }
    if ("legal".equals(data.kind)) {
      legal();
      return;
    }
    if ("career".equals(data.kind)) {
      career();
      return;
    }
    if ("careerSelect".equals(model.section)) {
      careerSelect();
      return;
    }
    switch (data.kind) {
      case "home":
        home();
        break;
      case "teams":
        teams();
        break;
      case "boot":
      case "loading":
        loading();
        break;
      case "squad":
      case "lineup":
        squad();
        break;
      case "leagueStart":
        leagueStart();
        break;
      default:
        menu();
        break;
    }
  }
  private String title() {
    if ("room".equals(model.kind) || "roomLost".equals(model.kind))
      return "ИГРА В КОМНАТЕ";
    if ("legal".equals(model.kind))
      return "АВТОРЫ И ЛИЦЕНЗИИ";
    if (graphics)
      return "ГРАФИКА";
    if (help)
      return "УПРАВЛЕНИЕ";
    if (picking == 5)
      return "ВЫБЕРИТЕ КЛУБ";
    if ("career".equals(model.kind))
      return model.career.mode == 1 ? "КАРЬЕРА ФУТБОЛИСТА"
          : model.career.mode == 2  ? "КАРЬЕРА ТРЕНЕРА"
          : careerStep == 1         ? "НОВЫЙ ФУТБОЛИСТ"
                                    : "КАРЬЕРА";
    if (picking != 0)
      return picking == 4 ? "ОСНОВНОЙ КЛУБ"
          : picking == 3  ? "ВЫБОР КЛУБА"
          : picking == 1  ? "ХОЗЯЕВА"
                          : "СОПЕРНИК";
    if ("squad".equals(model.kind) || "lineup".equals(model.kind))
      return "СОСТАВ";
    if ("market".equals(model.kind))
      return "ТРАНСФЕРНЫЙ РЫНОК";
    if ("competitions".equals(model.kind))
      return model.competitionScreen == 1 ? "ЧЕМПИОНАТЫ"
          : model.competitionScreen == 2  ? "ЛИГИ"
          : model.competitionScreen == 3  ? (nationsCup() ? "ВЫБОР СБОРНОЙ" : "ВЫБОР КЛУБА")
                                          : model.competitionName;
    if ("teams".equals(model.kind))
      return step == 0 ? "КОМАНДЫ" : "НАСТРОЙКИ МАТЧА";
    if ("pause".equals(model.kind))
      return "ПАУЗА";
    if ("leagueStart".equals(model.kind))
      return "ТУРНИРЫ";
    return "home".equals(model.kind) ? "ГЛАВНОЕ МЕНЮ" : model.title;
  }
  /** 2027.31: kinds drawn over menuBackdrop() (opaque), as in renderContent. */
  static boolean fullScreenMenu(String kind) {
    return kind != null && !kind.isEmpty() && !"broadcast".equals(kind) && !"trailer".equals(kind)
        && !"playing".equals(kind) && !"transition".equals(kind) && !overStadium(kind);
  }
  /** Pause, break and full-time statistics: a dark sheet over the frozen stadium. */
  static boolean overStadium(String kind) {
    return "result".equals(kind) || "breakStats".equals(kind) || "breakHub".equals(kind)
        || "pause".equals(kind);
  }
  /** 2027.55: every section stands in front of its own picture of the game. */
  private String sectionPhoto() {
    switch (model.kind) {
      case "competitions":
        return nationsCup() && model.competitionScreen > 1 ? "media/ui/menu_nations.jpg" : "media/ui/menu_match.jpg";
      case "career":
        return "media/ui/menu_career.jpg";
      case "market":
      case "squad":
      case "lineup":
        return "media/ui/menu_squad.jpg";
      case "room":
      case "roomLost":
        return "media/ui/menu_room.jpg";
      default:
        return "media/ui/menu_stadium.jpg";
    }
  }
  private void menuBackdrop() {
    s.rect(0, 0, w, h, 0, UFGMenuKit.INK);
    boolean home = "home".equals(model.kind);
    float[] full = {0, w, w, 0}, tall = {0, 0, h, h};
    if (!s.photo(home ? "media/ui/menu_stadium.jpg" : sectionPhoto(), full, tall,
            1.04f + .05f * kit.drift(0), .5f, .45f))
      s.imageCover("ufg_splash.png", 0, 0, w, h);
    // The picture stays a mood: black falls over it from the left, where the text stands.
    s.gradient(0, 0, w, h, 0, 0xf6070709, home ? 0x90070709 : 0xc4070709, false);
    s.gradient(0, h * .45f, w, h * .55f, 0, 0x00070709, 0xf0070709, true);
    kit.slash(w * .80f + (1 - kit.enter(0, 700)) * w * .3f, 54, home ? .55f : .24f);
    if (!home && !"boot".equals(model.kind) && !"loading".equals(model.kind)) {
      // The name of the section once more, as large as the screen and barely visible.
      String ghost = UFGMenuKit.up(title());
      s.display(ghost, 20 - (1 - kit.enter(1, 900)) * 120, h - 14, 250, 0x07ffffff);
    }
  }
  private void legal() {
    List<String> lines = new ArrayList<>();
    for (String paragraph : model.notes) {
      if (paragraph.isEmpty())
        lines.add("");
      else
        lines.addAll(wrap(paragraph, 17, w - 112));
    }
    float top = 174, bottom = h - 28;
    maxScroll = Math.max(0, lines.size() * 26 - (bottom - top));
    scroll = Math.max(0, Math.min(scroll, maxScroll));
    s.clip(42, top, w - 84, bottom - top);
    float y = top + 20 - scroll;
    for (String line : lines) {
      if (y >= top && y <= bottom + 24)
        txt(line, 56, y, 17, MUTED, false);
      y += 26;
    }
    s.unclip();
  }
  private void header() {
    boolean home = "home".equals(model.kind) && !graphics && !help && picking == 0;
    if (!s.image(UFGMenuKit.LOGO, 26, 18, 142, 40))
      s.display("UFG", 28, 54, 48, WHITE);
    s.display("FOOTBALL 2027", 184, 51, 25, 0xffd9d9e0);
    if ("boot".equals(model.kind) || "loading".equals(model.kind))
      return;
    if ("market".equals(model.kind) && !help && !graphics && picking == 0) {
      kit.headlineRight("ТРАНСФЕРНЫЙ РЫНОК", w - 34, 58, 44, WHITE, w * .5f);
      return;
    }
    if (home)
      return;
    boolean down = "local.back".equals(pressedId);
    kit.lean(28 + 5, 98, 50, 46, down ? 0xffff4257 : BLUE);
    kit.chevron(57, 121, 13, WHITE, true);
    hit("local.back", "", 28, 98, 60, 46);
    float a = kit.enter(0);
    kit.headline(UFGMenuKit.up(title()), 106 - (1 - a) * 70, 141, 52, alpha(0xffffff, a), w - 140);
  }
  private void wordmark(float x, float baseline, float size) {
    s.display("FOOTBALL 2027", x, baseline, size * 1.6f, 0xffd9d9e0);
  }
  private void modeIcon(int kind, float x, float y, int color) {
    if (kind == 0) {
      s.line(x - 6, y - 11, x + 11, y, color, 2);
      s.line(x + 11, y, x - 6, y + 11, color, 2);
      s.line(x - 6, y + 11, x - 6, y - 11, color, 2);
    } else if (kind == 1) {
      s.stroke(x - 13, y - 8, 26, 19, 2, color, 2);
      s.stroke(x - 7, y - 14, 14, 6, 1, color, 2);
      s.line(x - 13, y - 1, x + 13, y - 1, color, 2);
    } else if (kind == 2) {
      s.stroke(x - 9, y - 14, 18, 23, 3, color, 2);
      s.line(x, y + 9, x, y + 16, color, 2);
      s.line(x - 8, y + 16, x + 8, y + 16, color, 2);
      s.stroke(x - 15, y - 10, 6, 13, 3, color, 2);
      s.stroke(x + 9, y - 10, 6, 13, 3, color, 2);
    } else if (kind == 3) {
      s.circle(x - 7, y - 6, 5, color);
      s.circle(x + 8, y - 5, 4, color);
      s.stroke(x - 16, y + 2, 20, 13, 4, color, 2);
      s.stroke(x + 5, y + 3, 12, 11, 4, color, 2);
    } else {
      s.circle(x, y, 5, color);
      s.stroke(x - 12, y - 12, 24, 24, 4, color, 2);
      for (int i = 0; i < 8; i++) {
        double a = i * Math.PI / 4;
        s.line(x + (float) Math.cos(a) * 13, y + (float) Math.sin(a) * 13,
            x + (float) Math.cos(a) * 17, y + (float) Math.sin(a) * 17, color, 2);
      }
    }
  }
  /** Stylised match ball: white sphere, dark centre panel and five seams, studio lighting. */

  /** 2027.55: the start screen is one poster of leaning pictures; nothing on it is a plain box. */
  private void home() {
    if (trainingHubOpen) {
      trainingHubOverlay(w, h);
      return;
    }
    final float pad = 26, gap = 9, right = w - pad;
    homeProfile(right);
    // --- the three ways to play ---------------------------------------------------------------
    float top = 88, tall = Math.min(286, h - 314), lean = tall * UFGMenuKit.LEAN / 2;
    float all = w - pad * 2, w1 = all * .40f, w2 = all * .30f, w3 = all - w1 - w2;
    homePoster("competitions", "ЧЕМПИОНАТЫ", "Лиги и кубки, сезон за сезоном", "media/ui/menu_match.jpg", pad, top,
        w1 - gap / 2, tall, false, true, 0, BLUE, 62);
    homePoster("nations_cup", "КУБОК НАЦИЙ", "16 сборных, флаги своих стран", "media/ui/menu_nations.jpg",
        pad + w1 + gap / 2, top, w2 - gap, tall, true, true, 1, UFGMenuKit.GOLD, 50);
    homePoster("career", "КАРЬЕРА", "Игрок или тренер", "media/ui/menu_career.jpg", pad + w1 + w2 + gap / 2, top,
        w3 - gap / 2, tall, true, false, 2, WHITE, 56);
    // The gold emblem of the cup sits on its picture (the project owner's art).
    float em = Math.min(96, tall * .34f), e1 = kit.enter(3);
    if (e1 > 0)
      s.image(NATIONS_EMBLEM, pad + w1 + lean + 22, top + 12 - (1 - e1) * 20, em * e1, em * e1);

    // --- the club ----------------------------------------------------------------------------
    String[] ids = {"team", "market", "local.trainingHub", "room"};
    String[] names = {"СОСТАВ", "ТРАНСФЕРЫ", "ТРЕНИРОВКА", "КОМНАТА 1 НА 1"};
    String[] notes = {"Схема и тактика", "Покупай звёзд", "Удары и дриблинг", "Матч с другом по Wi-Fi"};
    int[] icons = {5, 6, 7, 3};
    float y2 = top + tall + 12, low = 88, tw = (all - gap * 3) / 4;
    for (int i = 0; i < 4; i++) {
      float a = kit.enter(3 + i), x = pad + i * (tw + gap), dx = (1 - a) * 90;
      boolean down = ids[i].equals(pressedId);
      float[] xs = UFGMenuKit.cutX(x + dx, tw, low, i > 0, i < 3), ys = UFGMenuKit.leanY(y2, low);
      s.shade(xs, ys, UFGMenuKit.mixA(down ? 0xffff4257 : 0xf5303039, a),
          UFGMenuKit.mixA(down ? 0xffb80c22 : 0xf517171c, a), true);
      float[] edge = UFGMenuKit.cutX(x + dx, 5, low, i > 0, i > 0);
      s.polygon(edge, ys, UFGMenuKit.mixA(BLUE, a));
      homeIcon(icons[i], x + dx + 42, y2 + low / 2, down ? WHITE : UFGMenuKit.mixA(0xffffffff, a));
      kit.headline(names[i], x + dx + 78, y2 + 46, 33, alpha(0xffffff, a), tw - 92);
      fit(notes[i], x + dx + 78, y2 + 68, 14, alpha(down ? 0xffffff : 0xa9a9b6, a), false, tw - 96);
      hit(ids[i], "", x, y2, tw, low);
    }

    // --- kick-off -----------------------------------------------------------------------------
    float y3 = y2 + low + 12, bar = Math.max(64, Math.min(84, h - 22 - y3)), split = all * .50f;
    homeRecord(pad, y3, split - gap, bar);
    float a = kit.enter(7), qx = pad + split, qw = all - split, dx = (1 - a) * 160;
    boolean down = "quick_match".equals(pressedId);
    float[] xs = UFGMenuKit.cutX(qx + dx, qw, bar, true, false), ys = UFGMenuKit.leanY(y3, bar);
    s.shade(xs, ys, down ? 0xffff4a5e : 0xfff5223c, down ? 0xffc8102a : 0xffa80b20, false);
    kit.glint(qx + 20, y3, qw - 40, bar);
    UFGMobileModel.Team ht = model.teams.isEmpty() ? null : model.team(home);
    UFGMobileModel.Team at = model.teams.isEmpty() ? null : model.team(away);
    float cs = Math.min(54, bar - 20), cx = qx + dx + 26, nameX = cx;
    if (ht != null && at != null) {
      crest(ht, cx, y3 + (bar - cs) / 2, cs);
      crest(at, cx + cs * 1.05f, y3 + (bar - cs) / 2, cs);
      nameX = cx + cs * 2.05f + 18;
    }
    kit.headline("БЫСТРЫЙ МАТЧ", nameX, y3 + bar / 2 + 15, 46, WHITE, right - nameX - 48);
    kit.chevron(right - 26 + dx, y3 + bar / 2, 17, WHITE, false);
    hit("quick_match", "", qx, y3, qw, bar);

    float gearX = w - 52, gearY = 38;
    s.circle(gearX, gearY, 21, "settings".equals(pressedId) ? BLUE : 0xf0202025);
    modeIcon(4, gearX, gearY, WHITE);
    hit("settings", "", w - 96, 6, 88, 66);
  }
  /** One leaning picture of the start screen with its headline. */
  private void homePoster(String id, String name, String note, String photo, float x, float y,
      float width, float height, boolean leftLean, boolean rightLean, int order, int accent, float size) {
    float a = kit.enter(order, 520), slide = (1 - a) * (140 + order * 40);
    boolean down = id.equals(pressedId);
    float[] xs = UFGMenuKit.cutX(x + slide, width, height, leftLean, rightLean), ys = UFGMenuKit.leanY(y, height);
    s.polygon(xs, ys, UFGMenuKit.STEEL);
    s.photo(photo, xs, ys, 1.03f + .07f * kit.drift(order + 1) + (1 - a) * .18f, .5f, .4f);
    s.shade(xs, ys, 0x10000000, 0xe8000000, true);
    if (down)
      s.polygon(xs, ys, 0x46e5142e);
    float d = height * UFGMenuKit.LEAN / 2, foot = leftLean ? x + slide - d : x + slide;
    float tx = foot + 24 + (leftLean ? 14 : 0), base = y + height - 44;
    kit.lean(tx + 3, base - size * .80f - 12, 46, 6, accent);
    float max = width - 46 - (rightLean ? d * .6f : 0);
    kit.headline(name, tx + 1, base + 2, size, 0x90000000, max);
    kit.headline(name, tx, base, size, WHITE, max);
    fit(note, tx, y + height - 20, 15, 0xffd6d6de, false, max);
    if (a < 1)
      s.polygon(xs, ys, alpha(0x09090c, 1 - a));
    hit(id, "", leftLean ? x + d * .3f : x, y, width - (leftLean ? d * .3f : 0), height);
  }
  /** Points and rank of the player, top right. */
  private void homeProfile(float right) {
    int[] m = model.manager;
    int points = m == null ? 0 : m[0];
    UFGMobileModel.Team club = model.teams.isEmpty() ? null : model.team(primaryTeam > 0 ? primaryTeam : home);
    float x = right - 74, a = kit.enter(1);
    if (club == null)
      return;
    String rank = managerRank(points), name = club.name;
    float rw = Math.max(s.displayWidth(rank, 25), Math.min(230, s.measure(name, 15, true)));
    float left = x - rw - 66;
    crest(club, x - 48, 14, 46);
    kit.headlineRight(rank, x - 62, 38, 25, alpha(0xffc642, a), 260);
    String shown = trim(name, 15, true, 230);
    txt(shown, x - 62 - s.measure(shown, 15, true), 58, 15, alpha(0xd6d6de, a), true);
    s.polygon(UFGMenuKit.leanX(left - 6, 4, 44), UFGMenuKit.leanY(16, 44), alpha(0xe5142e, a));
  }
  /** 2027.55: every finished match brings points; they lift the player's title. */
  static final int[] RANK_POINTS = {0, 15, 45, 90, 160, 260, 400, 600};
  static final String[] RANKS = {"НОВИЧОК", "ДВОРОВЫЙ ИГРОК", "ЛЮБИТЕЛЬ", "ПОЛУПРОФИ", "ПРОФЕССИОНАЛ",
      "МАСТЕР", "ЧЕМПИОН", "ЛЕГЕНДА"};
  static int rankIndex(int points) {
    int i = 0;
    while (i + 1 < RANKS.length && points >= RANK_POINTS[i + 1]) i++;
    return i;
  }
  static String managerRank(int points) {
    return RANKS[rankIndex(points)];
  }
  /** The player's own record: points towards the next title, results, trophies. */
  private void homeRecord(float x, float y, float width, float height) {
    int[] m = model.manager == null ? new int[9] : model.manager;
    float a = kit.enter(6), dx = (1 - a) * -120;
    float[] xs = UFGMenuKit.cutX(x + dx, width, height, false, true), ys = UFGMenuKit.leanY(y, height);
    s.shade(xs, ys, 0xf519191d, 0xf50f0f11, true);
    int rank = rankIndex(m[0]);
    boolean last = rank + 1 >= RANKS.length;
    int from = RANK_POINTS[rank], to = last ? Math.max(m[0], from + 1) : RANK_POINTS[rank + 1];
    float full = Math.max(0, Math.min(1, (m[0] - from) / (float) (to - from)));
    float first = width * .40f, px = x + dx + 20;
    String points = Integer.toString(Math.round(m[0] * (kit.animate ? kit.enter(8, 900) : 1)));
    float pw = kit.headline(points, px, y + height * .5f + 14, 48, UFGMenuKit.GOLD, first * .5f);
    txt("ОЧКИ", px + pw + 12, y + height * .5f - 6, 13, WHITE, true);
    fit(last ? "высшее звание" : "до звания: " + (to - m[0]), px + pw + 12, y + height * .5f + 12, 13, MUTED,
        false, first - pw - 26);
    s.rect(px, y + height - 14, first - 24, 4, 0, 0x30ffffff);
    s.rect(px, y + height - 14, (first - 24) * full * a, 4, 0, UFGMenuKit.GOLD);
    String[] names = {"МАТЧИ", "ПОБЕДЫ", "ГОЛЫ", "ТРОФЕИ"};
    int[] values = {m[1], m[2], m[5], m[7]};
    float cell = (width - first - 26) / 4;
    for (int i = 0; i < 4; i++) {
      float cx = x + dx + first + 10 + cell * (i + .5f);
      kit.headlineCenter(Integer.toString(values[i]), cx, y + height * .5f + 6, 36, WHITE, cell - 6);
      center(names[i], cx, y + height * .5f + 26, 12, MUTED, true, cell - 4);
    }
  }
  private void homeIcon(int kind, float x, float y, int c) {
    if (kind == 5) {  // the board with the eleven
      s.stroke(x - 17, y - 14, 34, 28, 2, c, 2.2f);
      s.line(x, y - 14, x, y + 14, c, 1.6f);
      s.circle(x, y, 3.4f, c);
      s.circle(x - 10, y - 6, 2.6f, c);
      s.circle(x - 10, y + 6, 2.6f, c);
      s.circle(x + 10, y - 6, 2.6f, c);
      s.circle(x + 10, y + 6, 2.6f, c);
    } else if (kind == 6) {  // two ways across the market
      s.line(x - 15, y - 7, x + 12, y - 7, c, 3);
      s.polygon(new float[] {x + 9, x + 19, x + 9}, new float[] {y - 14, y - 7, y}, c);
      s.line(x + 15, y + 8, x - 12, y + 8, c, 3);
      s.polygon(new float[] {x - 9, x - 19, x - 9}, new float[] {y + 1, y + 8, y + 15}, c);
    } else if (kind == 7) {  // cone and ball
      s.polygon(new float[] {x - 14, x - 6, x - 3, x + 5}, new float[] {y + 13, y - 14, y - 14, y + 13}, c);
      s.rect(x - 18, y + 11, 27, 4, 0, c);
      s.circle(x + 14, y + 8, 7, c);
    } else
      modeIcon(kind, x, y, c);
  }
  private void room() {
    boolean lost = "roomLost".equals(model.kind);
    float x = 28, y = 175, width = w - 56;
    s.gradient(x, y, width, 82, 3, 0xf03c1a22, 0xc0151519, false);
    s.rect(x, y, 6, 82, 0, UFGMenuKit.RED);
    kit.headline(lost ? "СОЕДИНЕНИЕ ПРЕРВАНО" : "МАТЧ С ДРУГОМ, 1 НА 1", x + 26, y + 42, 36, WHITE,
        width - 48);
    fit("Оба телефона должны быть в одном Wi-Fi / точке доступа", x + 22, y + 67, 16, 0xffd6d6de, false,
        width - 48);
    fit(model.roomStatus.isEmpty() ? "Откройте комнату или подключитесь к другу" : model.roomStatus,
        x, y + 116, 18, MINT, true, width);
    if (lost) {
      button("room_leave", "", "В МЕНЮ", x, y + 157, width, 58, true);
      return;
    }
    float half = (width - 18) / 2;
    box(x, y + 139, half, 72, SOFT);
    fit("Ваш клуб: " + model.roomClub, x + 16, y + 168, 18, WHITE, true, half - 32);
    fit("Сохранённый состав и трансферы", x + 16, y + 194, 14, MUTED, false, half - 32);
    if (model.roomRole == 0)
      hit("local.primaryTeam", "", x, y + 139, half, 72);
    box(x + half + 18, y + 139, half, 72, SOFT);
    fit(model.roomPeer.isEmpty() ? "Ожидание соперника" : model.roomPeer, x + half + 34, y + 181,
        18, WHITE, true, half - 32);
    if (model.roomRole == 0) {
      float third = (width - 24) / 3;
      button("room_host", "", "СОЗДАТЬ", x, y + 231, third, 58, true);
      button("room_join", "", "ВВЕСТИ IP", x + third + 12, y + 231, third, 58, false);
      button("room_search", "", "НАЙТИ", x + 2 * (third + 12), y + 231, third, 58, false);
    } else if (model.roomRole == 1 && model.roomConnected)
      button("room_start", "", "НАЧАТЬ МАТЧ", x, y + 231, width, 58, true);
    else
      fit(model.roomRole == 1 ? "IP комнаты: " + model.roomAddress
                              : "Ожидаем начало матча от хозяина",
          x, y + 263, 19, WHITE, true, width);
    if (model.roomRole == 1 && model.roomConnected)
      fit("IP: " + model.roomAddress, x, y + 318, 15, MUTED, false, width);
    button("room_leave", "", "ВЫЙТИ", w - 208, h - 70, 180, 44, false);
  }
  // ===== 2027 career: footballer and coach =====================================================
  int careerStep, careerMode, careerTab;
  String careerRole = "CF";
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
  private void bar(float x, float y, float width, String label, int value, int color) {
    txt(label, x, y, 13, MUTED, true);
    String v = value + "%";
    txt(v, x + width - s.measure(v, 13, true), y, 13, WHITE, true);
    s.rect(x, y + 8, width, 7, 3.5f, 0x30ffffff);
    s.rect(x, y + 8, width * Math.max(0, Math.min(100, value)) / 100f, 7, 3.5f, color);
  }
  private void card(float x, float y, float width, float height) {
    kit.sheet(x, y, width, height);
  }
  /** Card tinted with the club's colours: a coloured band on top fading into the dark card. */
  private void clubCard(UFGMobileModel.Team club, float x, float y, float width, float height) {
    int c1 = club != null ? club.colour1 : BLUE, c2 = club != null ? club.colour2 : MINT;
    s.gradient(x, y, width, height, 4, alpha(c1, .55f), 0xf017171b, true);
    s.gradient(x, y + height * .35f, width, height * .65f, 0, 0x00000000, 0xc00f0f11, true);
    s.stroke(x, y, width, height, 4, alpha(c1, .7f), 1.2f);
    s.rect(x + 14, y, width - 28, 5, 2.5f, c1);
    s.rect(x + 14, y + 5, width - 28, 2, 1, c2);
  }
  private int toneFor(int value) {
    return value >= 70 ? 0xff52d99b : value >= 40 ? 0xffffc65a : 0xffff6b6b;
  }
  private void career() {
    UFGMobileModel.Career c = model.career;
    if (!model.notice.isEmpty())
      fit(model.notice, 28, h - 12, 15, 0xffffd19a, true, w - 56);
    if (c.mode == 0) {
      careerCreate();
      return;
    }
    String[] tabs = c.mode == 1
        ? new String[] {"ГЛАВНАЯ", "ТРЕНИРОВКА", "ЦЕЛИ", "КАЛЕНДАРЬ", "ТРАНСФЕРЫ"}
        : new String[] {"ГЛАВНАЯ", "ТАКТИКА", "ТРЕНИРОВКА", "КАЛЕНДАРЬ", "ТРАНСФЕРЫ"};
    careerTab = Math.max(0, Math.min(tabs.length - 1, careerTab));
    float segY = 158, segH = 44;
    tabs("local.careerTab", tabs, careerTab, 28, segY, Math.min(w - 56 - 230, 820), segH);
    // Day strip on the right of the tabs.
    float dx = w - 28 - 214;
    kit.leanShade(dx + 5, segY, 204, segH, c.daysToMatch == 0 ? 0xff27a35e : 0xf02d2d36, c.daysToMatch == 0 ? 0xff146238 : 0xf017171c, true);
    kit.headlineCenter(c.daysToMatch == 0 ? "СЕГОДНЯ МАТЧ"
            : c.daysToMatch == 1 ? "МАТЧ ЗАВТРА"
            : "МАТЧ ЧЕРЕЗ " + c.daysToMatch + " " + UFGMobileText.form(c.daysToMatch, "ДЕНЬ", "ДНЯ", "ДНЕЙ"),
        dx + 107, segY + segH / 2 + 8, 24, WHITE, 180);
    float qw = s.measure(UFGRussian.text("Завершить карьеру"), 15, true) + 36;
    kit.lean(w - 28 - qw + 4, 104, qw - 8, 36, "local.careerQuit".equals(pressedId) ? 0xff8f0a1c : 0xc02b2b34);
    center("Завершить карьеру", w - 28 - qw / 2, 127, 15, 0xffffb3bc, true, qw - 10);
    hit("local.careerQuit", "", w - 28 - qw, 100, qw, 44);
    float top = 218, bottom = h - 34;
    if (c.mode == 1) {
      if (careerTab == 0)
        careerPlayerHome(c, top, bottom);
      else if (careerTab == 1)
        careerTraining(c, top, bottom);
      else if (careerTab == 2)
        careerGoals(c, top, bottom);
      else if (careerTab == 3)
        careerCalendar(c, top, bottom);
      else
        careerOffers(c, top, bottom);
    } else {
      if (careerTab == 0)
        careerCoachHome(c, top, bottom);
      else if (careerTab == 1)
        careerTactics(c, top, bottom);
      else if (careerTab == 2)
        careerTeamTraining(c, top, bottom);
      else if (careerTab == 3)
        careerCalendar(c, top, bottom);
      else
        careerCoachTransfers(c, top, bottom);
    }
  }
  private void careerCreate() {
    float top = 170, bottom = h - 40;
    if (careerStep == 0) {
      String[] titles = {"ФУТБОЛИСТ", "ТРЕНЕР"};
      String[] notes = {"Создайте своего игрока. Тренируйтесь каждый день, играйте за него с камерой "
              + "за спиной — команду ведёт ИИ, а вы управляете только собой",
          "Тактика, тренировки и трансферы. В матче команда играет сама по вашей тактике — "
              + "вы подсказываете с бровки"};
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
  private void careerNextMatch(UFGMobileModel.Career c, float x, float y, float width, float height,
      boolean coach) {
    card(x, y, width, height);
    if (coach && c.sacked == 1) {
      careerJobs(c, x, y, width, height);
      return;
    }
    if (!c.eventTitle.isEmpty()) {
      careerEvent(c, x, y, width, height);
      return;
    }
    if (c.seasonComplete) {
      trophy(x + width / 2, y + height * .30f, 40, c.place == 1 ? 0xffffd66b : 0xffdedee1);
      center(c.place == 1 ? "ЧЕМПИОНЫ!" : "Сезон окончен", x + width / 2, y + height * .55f, 24, WHITE,
          true, width - 40);
      if (c.place > 0)
        center(c.place + "-е место", x + width / 2, y + height * .55f + 30, 17, MINT, true, width - 40);
      button("career_next_season", "", "НОВЫЙ СЕЗОН", x + 20, y + height - 74, width - 40, 56, true);
      return;
    }
    UFGMobileModel.Team a = model.team(c.nextHome), b = model.team(c.nextAway);
    boolean today = c.daysToMatch == 0;
    String when = today ? "СЕГОДНЯ" : c.daysToMatch == 1 ? "ЗАВТРА" : "ЧЕРЕЗ " + c.daysToMatch + " ДНЯ";
    txt(when, x + 18, y + 30, 13, today ? 0xff52d99b : MINT, true);
    if (c.nextRound > 0) {
      String round = "тур " + c.nextRound;
      txt(round, x + width - 18 - s.measure(UFGRussian.text(round), 13, false), y + 30, 13, MUTED, false);
    }
    float cx = x + width / 2, off = width * .27f, cy = y + 76, cs = 54;
    if (a != null && b != null) {
      crest(a, cx - off - cs / 2, cy - cs / 2, cs);
      crest(b, cx + off - cs / 2, cy - cs / 2, cs);
      center(a.shortName != null && !a.shortName.isEmpty() && width < 420 ? a.shortName : a.name, cx - off,
          cy + cs / 2 + 20, 15, WHITE, true, off * 1.6f);
      center(b.shortName != null && !b.shortName.isEmpty() && width < 420 ? b.shortName : b.name, cx + off,
          cy + cs / 2 + 20, 15, WHITE, true, off * 1.6f);
    }
    center("—", cx, cy + 8, 22, MUTED, true, 30);
    // Scouting line: their last results, place and their best player.
    float sy = cy + cs / 2 + 34;
    s.line(x + 18, sy, x + width - 18, sy, 0x18ffffff, 1);
    txt("СОПЕРНИК", x + 18, sy + 22, 11, MUTED, true);
    float fx = x + 18 + s.measure(UFGRussian.text("СОПЕРНИК"), 11, true) + 12;
    for (int i = 0; i < c.scoutForm.length(); i++) {
      char r = c.scoutForm.charAt(i);
      int tone = r == 'W' ? 0xff2f9e63 : r == 'L' ? 0xffc2414e : 0xff8a8a8c;
      s.rect(fx + i * 22, sy + 9, 18, 18, 4, tone);
      center(r == 'W' ? "В" : r == 'L' ? "П" : "Н", fx + i * 22 + 9, sy + 23, 11, WHITE, true, 16);
    }
    String meta = (c.scoutPlace > 0 ? c.scoutPlace + "-е место" : "") + (c.scoutRating > 0 ? "  ·  сила " + c.scoutRating : "");
    txt(meta, x + width - 18 - s.measure(UFGRussian.text(meta), 12, false), sy + 22, 12, 0xffe2e2e6, false);
    if (!c.scoutStar.isEmpty() && !(coach && today))
      fit("Опасен: " + c.scoutStar, x + 18, sy + 44, 13, 0xffffc65a, false, width - 36);
    float by = y + height - 66;
    if (today) {
      if (coach) {
        // Team talk before the match.
        String[] talks = {"Спокойно", "За фанатов!", "Жёстко"};
        float tw = (width - 36 - 12) / 3, ty = by - 104;
        txt("УСТАНОВКА", x + 18, ty - 6, 11, MUTED, true);
        for (int i = 0; i < 3; i++) {
          boolean on = c.talk == i;
          float tx = x + 18 + i * (tw + 6);
          s.rect(tx, ty, tw, 34, 4, on ? 0xffeff7ff : 0x24ffffff);
          center(talks[i], tx + tw / 2, ty + 23, 14, on ? BG : WHITE, true, tw - 8);
          hit("career_talk", "" + i, tx, ty, tw, 34);
        }
        button("career_play", "", "НА МАТЧ", x + 18, by - 58, width - 36, 52, true);
        float sw = width - 36;
        s.rect(x + 18, by + 4, sw, 40, 4, "career_sim".equals(pressedId) ? 0x40ffffff : 0x1effffff);
        center("Узнать только счёт", x + 18 + sw / 2, by + 30, 15, 0xffe2e2e6, true, sw - 20);
        hit("career_sim", "", x + 18, by + 4, sw, 40);
      } else
        button("career_play", "", c.injury > 0 ? "МАТЧ (ТРАВМА)" : c.trust < 25 ? "МАТЧ (ЗАПАС)" : "НА МАТЧ",
            x + 18, by, width - 36, 52, true);
    } else
      button("career_day", "", "СЛЕДУЮЩИЙ ДЕНЬ", x + 18, by, width - 36, 52, true);
  }
  private void careerEvent(UFGMobileModel.Career c, float x, float y, float width, float height) {
    s.rect(x, y, width, 4, 2, 0xffffc65a);
    txt("СОБЫТИЕ", x + 18, y + 30, 12, 0xffffc65a, true);
    fit(c.eventTitle, x + 18, y + 62, 22, WHITE, true, width - 36);
    List<String> lines = wrap(c.eventText, 16, width - 36);
    for (int i = 0; i < Math.min(5, lines.size()); i++)
      txt(lines.get(i), x + 18, y + 96 + i * 23, 16, 0xffe7e7eb, false);
    float bh = 48, gap = 10, by = y + height - 18 - c.eventChoices.size() * (bh + gap) + gap;
    for (int i = 0; i < c.eventChoices.size(); i++) {
      float yy = by + i * (bh + gap);
      boolean first = i == 0;
      s.rect(x + 18, yy, width - 36, bh, 4, first ? 0xffe5142e : 0x26ffffff);
      s.stroke(x + 18, yy, width - 36, bh, 4, first ? 0x80ffc642 : 0x30ffffff, 1);
      fit(c.eventChoices.get(i), x + 34, yy + bh / 2 + 6, 16, WHITE, true, width - 68);
      hit("career_event", "" + i, x + 18, yy, width - 36, bh);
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
  private void careerNews(UFGMobileModel.Career c, float x, float y, float width, float height) {
    card(x, y, width, height);
    txt("НОВОСТИ", x + 18, y + 30, 14, MINT, true);
    float ly = y + 58;
    for (String n : c.news) {
      List<String> lines = wrap(n, 14, width - 36);
      if (ly + lines.size() * 19 > y + height - 10)
        break;
      for (String l : lines) {
        txt(l, x + 18, ly, 14, 0xffe7e7eb, false);
        ly += 19;
      }
      s.line(x + 18, ly - 6, x + width - 18, ly - 6, 0x18ffffff, 1);
      ly += 8;
    }
    if (c.news.isEmpty())
      txt("Пока тихо", x + 18, ly, 14, MUTED, false);
  }
  private void careerPlayerHome(UFGMobileModel.Career c, float top, float bottom) {
    float gap = 16, colA = (w - 56) * .30f, colB = (w - 56) * .36f, colC = w - 56 - colA - colB - gap * 2;
    float x = 28, hgt = bottom - top;
    clubCard(model.team(c.club), x, top, colA, hgt);
    int tier = c.overall >= 80 ? 0xffe0bf62 : c.overall >= 70 ? 0xffc9c9cc : 0xffc58a55;
    s.gradient(x + 16, top + 16, 104, 120, 4, alpha(tier, .45f), 0xff1b1b20, true);
    s.stroke(x + 16, top + 16, 104, 120, 4, tier, 1.5f);
    center("" + c.overall, x + 68, top + 82, 46, WHITE, true, 96);
    center(careerRoleName(c.role).toUpperCase(Locale.ROOT), x + 68, top + 116, 11, tier, true, 96);
    fit(c.name, x + 134, top + 46, 22, WHITE, true, colA - 150);
    UFGMobileModel.Team club = model.team(c.club);
    if (club != null)
      crest(club, x + 134, top + 62, 28);
    fit(c.clubName, x + 170, top + 82, 15, 0xffe2e2e6, false, colA - 186);
    fit(c.age + " лет · №" + (c.role.equals("CF") ? 9 : c.role.equals("CB") ? 4 : c.role.equals("CM") ? 8 : 7),
        x + 134, top + 112, 14, 0xffe2e2e6, false, colA - 150);
    if (c.injury > 0)
      pill(x + colA - 120, top + 18, 104, 26, 0xffc2414e, "ТРАВМА " + c.injury + "д", 12, WHITE);
    float bw = colA - 32, by = top + 160;
    bar(x + 16, by, bw, "ЭНЕРГИЯ", c.energy, toneFor(c.energy));
    bar(x + 16, by + 40, bw, "НАСТРОЕНИЕ", c.morale, toneFor(c.morale));
    bar(x + 16, by + 80, bw, "ДОВЕРИЕ ТРЕНЕРА", c.trust, toneFor(c.trust));
    float sy = by + 106;
    String[] labels = {"МАТЧИ", "ГОЛЫ", "ПЕРЕДАЧИ", "ОЦЕНКА"};
    String[] values = {"" + c.apps, "" + c.goals, "" + c.assists, c.avg};
    float tw = (bw - 18) / 4;
    for (int i = 0; i < 4; i++) {
      float tx = x + 16 + i * (tw + 6);
      if (sy + 52 > top + hgt - 6)
        break;
      s.rect(tx, sy, tw, 52, 4, 0x22ffffff);
      center(values[i], tx + tw / 2, sy + 26, 19, WHITE, true, tw - 6);
      center(labels[i], tx + tw / 2, sy + 44, 10, MUTED, true, tw - 6);
    }
    careerNextMatch(c, x + colA + gap, top, colB, hgt, false);
    careerNews(c, x + colA + colB + gap * 2, top, colC, hgt);
  }
  private void careerTraining(UFGMobileModel.Career c, float top, float bottom) {
    boolean matchDay = c.daysToMatch == 0, full = c.sessions >= c.maxSessions;
    bar(28, top + 8, Math.min(360, w * .3f), "ЭНЕРГИЯ", c.energy, toneFor(c.energy));
    txt("Тренировок сегодня: " + c.sessions + " из " + c.maxSessions, Math.min(360, w * .3f) + 60,
        top + 24, 16, full ? 0xffffc65a : WHITE, true);
    if (matchDay)
      txt("Сегодня матч — тренировок нет", w - 400, top + 24, 16, 0xff52d99b, true);
    float gy = top + 46, gap = 14, cols = 4, cw = (w - 56 - gap * (cols - 1)) / cols;
    float ch = (bottom - gy - gap) / 2;
    for (int i = 0; i < 7; i++) {
      float x = 28 + (i % 4) * (cw + gap), y = gy + (i / 4) * (ch + gap);
      boolean rest = i == 6;
      boolean can = !matchDay && !full && (rest || c.energy >= (i == 5 ? 25 : 20));
      card(x, y, cw, ch);
      if (!can)
        s.rect(x, y, cw, ch, 4, 0x600f0f11);
      if (rest) {
        txt("ОТДЫХ", x + 18, y + 34, 18, WHITE, true);
        txt("+30 энергии, +настроение", x + 18, y + 58, 14, MUTED, false);
        s.circle(x + cw - 40, y + 36, 18, 0x2052d99b);
        center("Z", x + cw - 40, y + 43, 18, 0xff52d99b, true, 30);
      } else {
        txt(ATTR_NAMES[i], x + 18, y + 34, 15, MUTED, true);
        String v = "" + c.attr[i];
        txt(v, x + cw - 18 - s.measure(v, 30, true), y + 44, 30, WHITE, true);
        txt(ATTR_NOTES[i], x + 18, y + 58, 13, MUTED, false);
        float bw = cw - 36;
        s.rect(x + 18, y + ch - 52, bw, 6, 3, 0x30ffffff);
        s.rect(x + 18, y + ch - 52, bw * c.xp[i] / 100f, 6, 3, MINT);
        txt("до +1: " + (100 - c.xp[i]) + "%", x + 18, y + ch - 30, 12, MUTED, false);
        txt("−" + (i == 5 ? 25 : 20) + " ⚡", x + cw - 70, y + ch - 30, 12, 0xffffc65a, true);
      }
      if (can)
        hit(rest ? "career_rest" : "career_train", rest ? "" : "" + i, x, y, cw, ch);
    }
    if (!matchDay && full)
      button("career_day", "", "ЗАВЕРШИТЬ ДЕНЬ", w - 28 - 300, gy + ch + gap + ch - 60, 300, 56, true);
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
  private void careerCalendar(UFGMobileModel.Career c, float top, float bottom) {
    float lw = (w - 56) * .52f, gap = 16, hgt = bottom - top;
    card(28, top, lw, hgt);
    txt("МОИ МАТЧИ", 46, top + 30, 14, MINT, true);
    float rowH = 44, listTop = top + 44, listBottom = top + hgt - 8;
    maxScroll = Math.max(0, c.fixtures.size() * rowH - (listBottom - listTop));
    scroll = Math.max(0, Math.min(scroll, maxScroll));
    s.clip(28, listTop, lw, listBottom - listTop);
    for (int i = 0; i < c.fixtures.size(); i++) {
      int[] f = c.fixtures.get(i);
      float y = listTop + i * rowH - scroll;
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
      txt("Пока тихо", 50, top + 50, 20, WHITE, true);
      fit("Пара ярких матчей — и агенту начнут звонить.", 50, top + 86, 16, MUTED, false, w - 100);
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
  private void careerCoachHome(UFGMobileModel.Career c, float top, float bottom) {
    float gap = 16, colA = (w - 56) * .30f, colB = (w - 56) * .36f, colC = w - 56 - colA - colB - gap * 2;
    float x = 28, hgt = bottom - top;
    UFGMobileModel.Team club = model.team(c.club);
    clubCard(club, x, top, colA, hgt);
    crest(club, x + 18, top + 18, 72);
    fit(c.clubName, x + 104, top + 48, 21, WHITE, true, colA - 120);
    fit(c.league + (c.trophies > 0 ? " · трофеев: " + c.trophies : ""), x + 104, top + 76, 14,
        0xffe2e2e6, false, colA - 120);
    s.rect(x + 18, top + 106, colA - 36, 50, 4, 0x22ffffff);
    fit("Задача клуба: " + (c.placeTarget == 1 ? "чемпионство" : "топ-" + c.placeTarget)
            + (c.place > 0 ? "  ·  сейчас " + c.place + "-е" : ""),
        x + 32, top + 128, 14, 0xffffd66b, true, colA - 64);
    fit(c.wins + " поб. · " + c.draws + " нич. · " + c.losses + " пор.", x + 32, top + 148, 13,
        WHITE, false, colA - 64);
    float bw = colA - 36, by = top + 190;
    bar(x + 18, by, bw, "ФОРМА КОМАНДЫ", c.sharpness, toneFor(c.sharpness));
    bar(x + 18, by + 46, bw, "СВЕЖЕСТЬ ИГРОКОВ", c.fitness, toneFor(c.fitness));
    bar(x + 18, by + 92, bw, "НАСТРОЕНИЕ", c.morale, toneFor(c.morale));
    bar(x + 18, by + 138, bw, "ДОВЕРИЕ ПРЕЗИДЕНТА", c.trust, toneFor(c.trust));
    if (by + 190 < top + hgt)
      fit("Схема " + FORMATIONS[Math.max(0, Math.min(4, c.formation))] + " · "
              + new String[] {"оборона", "баланс", "атака"}[Math.max(0, Math.min(2, c.mentality))],
          x + 18, by + 188, 15, MINT, true, bw);
    careerNextMatch(c, x + colA + gap, top, colB, hgt, true);
    careerNews(c, x + colA + colB + gap * 2, top, colC, hgt);
  }
  private void careerTactics(UFGMobileModel.Career c, float top, float bottom) {
    float hgt = bottom - top, pw = Math.min((w - 56) * .42f, hgt * 1.45f), ph = hgt;
    // Pitch with the formation: own goal at the bottom.
    s.gradient(28, top, pw, ph, 4, 0xff1d6b45, 0xff134a30, true);
    for (int k = 0; k < 6; k++)
      s.rect(28, top + k * ph / 6, pw, ph / 12, 0, 0x10ffffff);
    s.stroke(40, top + 12, pw - 24, ph - 24, 6, 0x80ffffff, 1.5f);
    s.line(40, top + ph / 2, 28 + pw - 12, top + ph / 2, 0x80ffffff, 1.5f);
    s.oval(28 + pw / 2 - 34, top + ph / 2 - 34, 68, 68, 0x80ffffff, 1.5f);
    int f = Math.max(0, Math.min(4, c.formation));
    for (int i = 0; i < 11; i++) {
      float fx = FORMATION_DOTS[f][i][0], fy = FORMATION_DOTS[f][i][1];
      // Keeper on his own row at the bottom; outfield lines spread above him.
      float dx = 28 + pw / 2 - fy * (pw / 2 - 46),
            dy = i == 0 ? top + ph - 34 : top + ph - 92 - (fx + 1) / 2 * (ph - 150);
      s.circle(dx, dy, 17, i == 0 ? 0xffffc65a : 0xffeff7ff);
      s.circle(dx, dy, 14, i == 0 ? 0xff3a2808 : 0xffe5142e);
      String name = i < c.squad.size() ? c.squad.get(i)[0] : "";
      if (!name.isEmpty() && i > 0) {
        int sp = name.lastIndexOf(' ');
        center(sp > 0 ? name.substring(sp + 1) : name, dx, dy + 34, 12, WHITE, true, 96);
      }
      if (i < c.squad.size())
        center(c.squad.get(i)[2], dx, dy + 5, 12, WHITE, true, 26);
    }
    float x = 28 + pw + 20, cw = w - 28 - x;
    String[][] options = {FORMATIONS, {"Оборона", "Баланс", "Атака"}, {"Низкий", "Средний", "Высокий"},
        {"Медленный", "Средний", "Быстрый"}, {"Узко", "Средне", "Широко"}};
    String[] labels = {"СХЕМА", "НАСТРОЙ", "ПРЕССИНГ", "ТЕМП АТАК", "ШИРИНА"};
    String[] fields = {"formation", "mentality", "pressing", "tempo", "width"};
    int[] values = {c.formation, c.mentality, c.pressing, c.tempo, c.width};
    float rowH = Math.min(84, (hgt - 40) / 5);
    for (int r = 0; r < 5; r++) {
      float y = top + r * rowH;
      txt(labels[r], x, y + 18, 13, MUTED, true);
      int n = options[r].length;
      float g = 8, bw = (cw - g * (n - 1)) / n;
      for (int i = 0; i < n; i++)
        chip("career_tactic", fields[r] + " " + i, options[r][i], x + i * (bw + g), y + 26, bw,
            Math.min(46, rowH - 32), values[r] == i);
    }

  }
  private void careerTeamTraining(UFGMobileModel.Career c, float top, float bottom) {
    String[] names = {"АТАКА", "ОБОРОНА", "ФИЗПОДГОТОВКА", "ТАКТИКА", "ОТДЫХ"};
    String[] notes = {"Комбинации и удары. Команда в форме, но устаёт",
        "Отбор и игра без мяча. Команда в форме, но устаёт", "Бег и выносливость. Игроки свежее",
        "Схема и стандарты. Команда в форме, но устаёт", "Восстановление. Свежесть и настроение"};
    int[] accents = {0xffff8a5b, 0xffffc642, 0xff52d99b, 0xffffc65a, 0xffb9a3ff};
    float gap = 14, cw = (w - 56 - gap * 4) / 5, ch = (bottom - top) * .55f;
    for (int i = 0; i < 5; i++) {
      float x = 28 + i * (cw + gap);
      boolean on = c.focus == i;
      s.gradient(x, top, cw, ch, 4, on ? alpha(accents[i], .55f) : 0xf232323b, 0xf017171b, true);
      s.stroke(x, top, cw, ch, 4, on ? accents[i] : 0x30ffffff, on ? 2 : 1);
      s.rect(x + 14, top, cw - 28, 4, 2, accents[i]);
      fit(names[i], x + 16, top + 40, 18, WHITE, true, cw - 32);
      List<String> lines = wrap(notes[i], 14, cw - 32);
      for (int k = 0; k < Math.min(3, lines.size()); k++)
        txt(lines.get(k), x + 16, top + 70 + k * 20, 14, 0xffe2e2e6, false);
      if (on)
        pill(x + 16, top + ch - 44, 110, 28, accents[i], "ВЫБРАНО", 12, 0xff121216);
      hit("career_focus", "" + i, x, top, cw, ch);
    }
    float y = top + ch + 24, bw = (w - 56) * .45f;
    bar(28, y, bw, "ФОРМА КОМАНДЫ", c.sharpness, toneFor(c.sharpness));
    bar(28, y + 46, bw, "СВЕЖЕСТЬ ИГРОКОВ", c.fitness, toneFor(c.fitness));
    boolean done = c.sessions >= 1, matchDay = c.daysToMatch == 0;
    float bx = w - 28 - 380;
    if (matchDay)
      fit("Сегодня матч — тренировки нет", bx, y + 30, 17, 0xff52d99b, true, 380);
    else if (done)
      button("career_day", "", "ЗАВЕРШИТЬ ДЕНЬ", bx, y, 380, 60, true);
    else
      button("career_train_team", "", "ПРОВЕСТИ ТРЕНИРОВКУ", bx, y, 380, 60, true);
  }
  private void careerCoachTransfers(UFGMobileModel.Career c, float top, float bottom) {
    float lw = (w - 56) * .42f, hgt = bottom - top;
    card(28, top, lw, hgt);
    txt(c.budget < 0 ? "ДОЛГ КЛУБА" : "БЮДЖЕТ", 46, top + 36, 13, MUTED, true);
    txt(money(Math.abs(c.budget)), 46, top + 82, 40, c.budget < 0 ? 0xffff6b6b : WHITE, true);
    fit("Сила состава: " + c.clubRating, 46, top + 120, 16, 0xffe2e2e6, false, lw - 36);
    // Other clubs that want this coach (after a good season).
    float oy = top + 150;
    if (!c.offers.isEmpty())
      txt("ВАС ЗОВУТ", 46, oy, 12, 0xffffc65a, true);
    for (String[] o : c.offers) {
      oy += 12;
      if (oy + 50 > top + hgt - 90)
        break;
      UFGMobileModel.Team t = model.team(Integer.parseInt(o[0]));
      crest(t, 46, oy, 34);
      fit(o[1], 90, oy + 23, 15, WHITE, true, lw - 200);
      s.gradient(28 + lw - 104, oy + 2, 80, 32, 4, 0xffffc642, 0xffe5142e, true);
      center("ВЗЯТЬ", 28 + lw - 64, oy + 23, 13, WHITE, true, 76);
      hit("career_offer_accept", o[0], 28 + lw - 104, oy, 80, 38);
      oy += 40;
    }
    button("career_market", "", "ОТКРЫТЬ РЫНОК", 46, top + hgt - 80, lw - 36, 60, true);
    float x = 28 + lw + 16, cw = w - 28 - x;
    card(x, top, cw, hgt);
    txt("СОСТАВ НА МАТЧ", x + 18, top + 30, 14, MINT, true);
    float rowH = 30, ly = top + 46;
    int cols = cw > 640 ? 2 : 1;
    float colW = (cw - 36) / cols;
    int perCol = (int) ((hgt - 56) / rowH);
    for (int i = 0; i < c.squad.size() && i < perCol * cols; i++) {
      String[] p = c.squad.get(i);
      float rx = x + 18 + (i / perCol) * colW, ry = ly + (i % perCol) * rowH;
      boolean starter = "1".equals(p[3]);
      s.rect(rx, ry, colW - 10, rowH - 4, 6, starter ? 0x3040404c : 0x10ffffff);
      txt(p[2], rx + 8, ry + 19, 13, starter ? MINT : MUTED, true);
      txt(UFGPositions.shortLabel(p[1]), rx + 40, ry + 19, 12, MUTED, true);
      fit(p[0], rx + 84, ry + 19, 14, starter ? WHITE : 0xffe2e2e6, starter, colW - 104);
    }
  }
  /** Live match (coach): a small "..." button in the corner opens the touchline calls. */
  boolean coachMenu;
  int coachCall = 1;
  long coachCallAt;
  private void coachCalls() {
    // Pause (top right) and the "..." button just left of it.
    s.circle(w - 50, 48, 24, 0xd02c2c35);
    s.rect(w - 58, 38, 5, 20, 1, WHITE);
    s.rect(w - 47, 38, 5, 20, 1, WHITE);
    hit("pause", "", w - 82, 14, 64, 72);
    float mx = w - 114, my = 48;
    s.circle(mx, my, 24, coachMenu ? 0xffeff7ff : 0xd02c2c35);
    for (int i = -1; i <= 1; i++)
      s.circle(mx + i * 8, my, 3.2f, coachMenu ? BG : WHITE);
    hit("local.coachMenu", "", mx - 30, 14, 60, 72);
    String[] labels = {"Оборона", "Баланс", "Атака"};
    int[] tones = {0xffe5142e, 0xff8a8a8c, 0xffd9483b};
    if (coachMenu) {
      float bw = 190, bh = 48, x = w - 28 - bw, y = 84;
      s.rect(x - 8, y - 8, bw + 16, 3 * (bh + 8) + 8, 4, 0xe0131317);
      for (int i = 0; i < 3; i++) {
        float by = y + i * (bh + 8);
        boolean on = coachCall == i;
        s.rect(x, by, bw, bh, 4, on ? tones[i] : 0x22ffffff);
        s.circle(x + 22, by + bh / 2, 6, on ? WHITE : tones[i]);
        txt(labels[i], x + 40, by + bh / 2 + 7, 18, WHITE, on);
        hit("career_call", "" + i, x, by, bw, bh);
      }
    }
    // Short confirmation of the current call under the score.
    if (timeMs - coachCallAt < 2500 && coachCallAt > 0) {
      String text = "Указание: " + labels[coachCall];
      float tw = s.measure(UFGRussian.text(text), 16, true) + 40;
      s.rect((w - tw) / 2, 78, tw, 36, 4, alpha(tones[coachCall], .92f));
      center(text, w / 2, 102, 16, WHITE, true, tw - 10);
    }
  }
  private void careerSelect() {
    String[] ids = {"btn_ownercareer", "btn_mycoach", "btn_playercareer"};
    String[] titles = {"КЛУБ", "ТРЕНЕР", "ФУТБОЛИСТ"};
    String[] notes = {"Владелец: бюджет, трансферы, стадион", "Тактика, состав и результаты",
        "Один игрок: от новичка до звезды"};
    int[] accents = {0xffffc24a, 0xffffc642, 0xff2fd27a};
    int[] icons = {1, 2, 3};
    float cw = (w - 88) / 3, ty = 170, th = 240;
    for (int i = 0; i < 3; i++) {
      float x = 28 + i * (cw + 16);
      boolean enabled = false;
      for (UFGMobileModel.Item item : model.items)
        if (item.id.equals(ids[i]) && item.enabled)
          enabled = true;
      boolean down = ("item:" + ids[i]).equals(pressedId);
      s.gradient(x, ty, cw, th, 4, down ? 0xf2e5142e : 0xf233333c, 0xf0151518, true);
      s.stroke(x, ty, cw, th, 4, down ? MINT : 0x2affffff, 1);
      s.rect(x + 16, ty, cw - 32, 4, 2, enabled ? accents[i] : 0x40ffffff);
      s.circle(x + 54, ty + 66, 32, alpha(accents[i], .16f));
      modeIcon(icons[i], x + 54, ty + 66, enabled ? accents[i] : MUTED);
      fit(titles[i], x + 24, ty + 146, 28, enabled ? WHITE : MUTED, true, cw - 48);
      List<String> lines = wrap(notes[i], 15, cw - 48);
      for (int k = 0; k < Math.min(2, lines.size()); k++)
        txt(lines.get(k), x + 24, ty + 178 + k * 20, 15, MUTED, false);
      if (enabled) {
        hit("item:" + ids[i], "", x, ty, cw, th);
        arrow(x + cw - 28, ty + th - 26, accents[i], false);
      }
    }
    int i = 0;
    for (UFGMobileModel.Item item : model.items)
      if (item.id.equals("btn_continue") || item.id.equals("btn_career_load_slots")) {
        float x = 28 + i * ((w - 72) / 2 + 16), bw = (w - 72) / 2;
        String label = item.id.equals("btn_continue") ? "ПРОДОЛЖИТЬ КАРЬЕРУ" : "ЗАГРУЗИТЬ СОХРАНЕНИЕ";
        if (item.enabled)
          button("item:" + item.id, "", label, x, 432, bw, 68, item.id.equals("btn_continue"));
        else {
          s.rect(x, 432, bw, 68, 4, 0x701e1e24);
          fit(label, x + 22, 474, 21, MUTED, true, bw - 45);
        }
        i++;
      }
  }
  // 2026.21.15 competitions, redesigned: themed tournament cards, league/club grids and a hub
  // with a next-match card, mini table, zoned standings, round-grouped calendar and honours.
  // Hit ids and values are unchanged (native routing).
  private void pill(float x, float y, float w_, float h_, int fill, String text, float size, int ink) {
    float d = h_ * UFGMenuKit.LEAN / 2;
    kit.lean(x + d, y, w_ - 2 * d, h_, fill);
    kit.headlineCenter(UFGMenuKit.up(text), x + w_ / 2, y + h_ / 2 + size * .46f, size * 1.32f, ink, w_ - 10);
  }
  /** Marks of the tournaments: a crown of stars, the pitch, the cup. */
  private void tournamentMark(int kind, float cx, float cy, float k, int c) {
    if (kind == 1) {
      for (int i = 0; i < 12; i++) {
        double a = i * Math.PI / 6;
        star(cx + (float) Math.cos(a) * k, cy + (float) Math.sin(a) * k, k * .15f, c);
      }
      star(cx, cy, k * .42f, WHITE);
    } else if (kind == 2) {
      float x = cx - k * 1.15f, y = cy - k * .78f, ww = k * 2.3f, hh = k * 1.56f;
      s.stroke(x, y, ww, hh, 3, c, 3);
      s.line(cx, y, cx, y + hh, c, 2.4f);
      s.oval(cx - k * .32f, cy - k * .32f, k * .64f, k * .64f, c, 2.4f);
      s.stroke(x, cy - k * .4f, k * .38f, k * .8f, 0, c, 2.4f);
      s.stroke(x + ww - k * .38f, cy - k * .4f, k * .38f, k * .8f, 0, c, 2.4f);
    } else
      trophy(cx, cy, k * .92f, c);
  }
  private void star(float cx, float cy, float r, int c) {
    float[] xs = new float[10], ys = new float[10];
    for (int i = 0; i < 10; i++) {
      double a = -Math.PI / 2 + i * Math.PI / 5;
      float q = i % 2 == 0 ? r : r * .42f;
      xs[i] = cx + (float) Math.cos(a) * q;
      ys[i] = cy + (float) Math.sin(a) * q;
    }
    s.polygon(xs, ys, c);
  }
  private void trophy(float cx, float cy, float k, int c) {
    float wt = Math.max(1.5f, k * .14f);
    s.arcFrom(cx - k * .52f, cy - k * .42f, k * .34f, 60, 210, c, wt);
    s.arcFrom(cx + k * .52f, cy - k * .42f, k * .34f, -90, 210, c, wt);
    s.polygon(new float[] {cx - k * .62f, cx + k * .62f, cx + k * .50f, cx + k * .20f, cx - k * .20f, cx - k * .50f},
        new float[] {cy - k * .85f, cy - k * .85f, cy - k * .10f, cy + k * .24f, cy + k * .24f, cy - k * .10f}, c);
    s.polygon(new float[] {cx - k * .10f, cx + k * .10f, cx + k * .16f, cx - k * .16f},
        new float[] {cy + k * .20f, cy + k * .20f, cy + k * .56f, cy + k * .56f}, c);
    s.rect(cx - k * .46f, cy + k * .54f, k * .92f, k * .24f, k * .05f, c);
  }
  /** 2027.51: league of the national teams (native kNationsLeague). */
  static final int NATIONS_LEAGUE = 90;
  private static final int NATIONS_GOLD = 0xffffb547;
  /** 2027.52: the cup's emblem, supplied by the project owner (cup over a globe, «UFG»). */
  static final String NATIONS_EMBLEM = "databases/default/images_competitions/ufg_nations.png";
  private boolean nationsCup() { return "nations".equals(model.competitionType); }
  /** Draw-based competitions: the draw tab and "change team" instead of "change league". */
  private boolean drawCup() { return nationsCup() || "champions".equals(model.competitionType); }
  /** Round title; the nations cup has a group stage and a bracket. */
  private String roundTitle(int round) {
    if (!nationsCup())
      return "ТУР " + round;
    return round <= 8 ? "ГРУППОВОЙ ЭТАП · ТУР " + round
        : round == 10 ? "1/4 ФИНАЛА"
        : round == 11 ? "ПОЛУФИНАЛ"
                      : "ФИНАЛ";
  }
  private UFGMobileModel.Team nation(String code) {
    for (UFGMobileModel.Team t : model.teams)
      if (t.leagueID == NATIONS_LEAGUE && code.equals(t.shortName))
        return t;
    return null;
  }
  /** Fan of national crests (UFG shields around public-domain flags). */
  private void nationsFan(float cx, float cy, float size, String[] codes) {
    int n = codes.length;
    float step = size * .62f;
    // back crests first, the centre one last so it sits on top
    for (int pass = 0; pass < 2; pass++)
      for (int i = 0; i < n; i++) {
        boolean centre = i == n / 2;
        if (centre != (pass == 1))
          continue;
        float k = centre ? 1f : .80f, sz = size * k;
        float x = cx + (i - n / 2) * step - sz / 2, y = cy - sz / 2 + (centre ? 0 : size * .10f);
        UFGMobileModel.Team t = nation(codes[i]);
        if (t == null || !s.image(t.logo, x, y, sz, sz))
          s.circle(x + sz / 2, y + sz / 2, sz * .40f, 0x30ffffff);
      }
  }
  private static final int[] LEAGUE_HUES = {0xff3d7be0, 0xff2fb36a, 0xffe0553d, 0xffd9a72b,
      0xff8a5be0, 0xffffc642, 0xffe07a2b, 0xffc94b8a};
  private void competitions() {
    int screen = model.competitionScreen;
    if (screen == 1) {
      // 2027.55: four posters, each with its own picture of the game and its colour.
      String[] ids = {"nations", "champions", "league", "cup"};
      String[] names = {"КУБОК НАЦИЙ", "ЛИГА ЧЕМПИОНОВ", "МОЯ ЛИГА", "КУБОК"};
      String[] notes = {"16 сборных мира", "Лучшие клубы Европы", "Чемпионат вашей страны", "Играй до финала"};
      String[] photos = {"media/ui/menu_nations.jpg", "media/ui/menu_stadium.jpg", "media/ui/menu_match.jpg",
          "media/ui/menu_squad.jpg"};
      int[] tints = {0x66b8243c, 0x7a1c2f9c, 0x661c8a4a, 0x66a87412};
      int[] accents = {NATIONS_GOLD, 0xff8fb2ff, 0xff52d99b, 0xffffd66b};
      float all = w - 52, cw = (all - 27) / 4, top = 164, ch = h - top - 26;
      for (int i = 0; i < 4; i++) {
        float a = kit.enter(i, 480), x = 26 + i * (cw + 9) + (1 - a) * (120 + i * 30);
        boolean down = ids[i].equals(pressedValue) && "competition_type".equals(pressedId);
        float d = ch * UFGMenuKit.LEAN / 2;
        float[] xs = UFGMenuKit.cutX(x, cw, ch, i > 0, i < 3), ys = UFGMenuKit.leanY(top, ch);
        s.polygon(xs, ys, UFGMenuKit.STEEL);
        s.photo(photos[i], xs, ys, 1.03f + .06f * kit.drift(i), i == 2 ? .55f : .42f, .4f);
        s.polygon(xs, ys, tints[i]);
        s.shade(xs, ys, 0x20000000, 0xee050507, true);
        if (down)
          s.polygon(xs, ys, 0x50e5142e);
        float cx = x + cw / 2 + ch * UFGMenuKit.LEAN * .18f, em = Math.min(cw * .56f, ch * .36f), cy = top + ch * .30f;
        if (i == 0) {
          if (!s.image(NATIONS_EMBLEM, cx - em / 2, cy - em / 2, em, em))
            nationsFan(cx, cy, em * .6f, new String[] {"BRA", "UZB", "FRA"});
        } else
          tournamentMark(i, cx, cy, em * .36f, accents[i]);
        float foot = i > 0 ? x - d + ch * UFGMenuKit.LEAN * .12f : x, tx = foot + 22 + (i > 0 ? 8 : 0), base = top + ch - 52;
        kit.lean(tx + 3, base - 56, 40, 5, accents[i]);
        kit.headline(names[i], tx, base, 44, WHITE, cw - 40 - (i < 3 ? 10 : 0));
        fit(notes[i], tx, base + 26, 14, 0xffd6d6de, false, cw - 44);
        if (a < 1)
          s.polygon(xs, ys, alpha(0x09090c, 1 - a));
        hit("competition_type", ids[i], x < 26 ? 26 : Math.min(x, w - cw - 26), top, cw, ch);
      }
      return;
    }
    if (screen == 2) {
      java.util.LinkedHashMap<Integer, String> leagues = new java.util.LinkedHashMap<>();
      java.util.HashMap<Integer, Integer> clubs = new java.util.HashMap<>();
      for (UFGMobileModel.Team t : model.teams)
        if (t.leagueID > 0 && t.leagueID != NATIONS_LEAGUE) {
          leagues.put(t.leagueID, t.league);
          clubs.merge(t.leagueID, 1, Integer::sum);
        }
      float top = 168, bottom = h - 24, cw = (w - 74) / 2, rowH = 92;
      maxScroll = Math.max(0, ((leagues.size() + 1) / 2) * rowH - (bottom - top));
      scroll = Math.min(scroll, maxScroll);
      int i = 0;
      s.clip(28, top, w - 56, bottom - top);
      for (java.util.Map.Entry<Integer, String> e : leagues.entrySet()) {
        float x = 28 + (i % 2) * (cw + 18), y = top + (i / 2) * rowH - scroll;
        int hue = LEAGUE_HUES[Math.floorMod(e.getKey(), LEAGUE_HUES.length)];
        i++;
        if (y + rowH < top || y > bottom)
          continue;
        float d = (rowH - 14) * UFGMenuKit.LEAN / 2;
        boolean down = "competition_league".equals(pressedId) && pressedValue.equals("" + e.getKey());
        kit.leanShade(x + d, y, cw - 2 * d, rowH - 14, down ? 0xffff4257 : alpha(mix(hue, 0xff17171c, .45f), .95f), 0xf0131318, false);
        kit.lean(x + d, y, 6, rowH - 14, hue);
        kit.headline(UFGMenuKit.up(e.getValue()), x + 2 * d + 26, y + 41, 32, WHITE, cw - 110);
        fit(UFGMobileText.clubs(clubs.get(e.getKey())), x + 2 * d + 20, y + 63, 14, 0xffc9c9d1, false, cw - 110);
        kit.chevron(x + cw - 2 * d - 18, y + (rowH - 14) / 2, 11, WHITE, false);
        hit("competition_league", "" + e.getKey(), x, Math.max(top, y), cw,
            Math.min(bottom, y + rowH - 14) - Math.max(top, y));
      }
      s.unclip();
      scrollbar(top, bottom);
      return;
    }
    if (screen == 3) {
      if (!model.notice.isEmpty())
        fit(model.notice, 28, h - 14, 14, 0xffffbd90, false, w - 56);
      float top = 168, bottom = h - (model.notice.isEmpty() ? 24 : 44), cw = (w - 92) / 3, rowH = 128;
      String q = filter.toLowerCase(Locale.ROOT);
      int count = 0;
      for (UFGMobileModel.Team t : model.teams)
        if ((model.competitionType.equals("champions") ? t.leagueID != NATIONS_LEAGUE
                                                       : t.leagueID == model.competitionLeague)
            && matches(t, q))
          count++;
      maxScroll = Math.max(0, ((count + 2) / 3) * rowH - (bottom - top));
      scroll = Math.min(scroll, maxScroll);
      s.clip(28, top, w - 56, bottom - top);
      int i = 0;
      for (UFGMobileModel.Team t : model.teams) {
        if ((model.competitionType.equals("champions") ? t.leagueID == NATIONS_LEAGUE
                                                       : t.leagueID != model.competitionLeague)
            || !matches(t, q))
          continue;
        float x = 28 + (i % 3) * (cw + 18), y = top + (i / 3) * rowH - scroll;
        i++;
        if (y + rowH < top || y > bottom)
          continue;
        boolean down = "competition_club".equals(pressedId) && pressedValue.equals("" + t.id);
        float d = (rowH - 14) * UFGMenuKit.LEAN / 2;
        kit.leanShade(x + d, y, cw - 2 * d, rowH - 14, down ? 0xffff4257 : 0xf0303039, down ? 0xffb80c22 : 0xf0151519, true);
        kit.lean(x + d, y, 5, rowH - 14, t.colour1 | 0xff000000);
        crest(t, x + 2 * d + 12, y + (rowH - 14) / 2 - 31, 62);
        kit.headline(UFGMenuKit.up(t.name), x + 2 * d + 92, y + 55, 28, WHITE, cw - 3 * d - 104);
        fit(t.league == null ? "" : t.league, x + 2 * d + 87, y + 78, 14, MUTED, false, cw - 3 * d - 104);
        hit("competition_club", "" + t.id, x, Math.max(top, y), cw,
            Math.min(bottom, y + rowH - 14) - Math.max(top, y));
      }
      s.unclip();
      scrollbar(top, bottom);
      return;
    }
    // --- hub ---------------------------------------------------------------------------
    String[] tabs = {"ОБЗОР", "ТАБЛИЦА", "КАЛЕНДАРЬ", "ИСТОРИЯ"};
    if (drawCup() && !model.fixtures.isEmpty()
        && model.fixtures.stream().noneMatch(f -> f[8] == 1))
      tabs[2] = "ЖЕРЕБЬЁВКА";
    tabs("local.competitionTab", tabs, competitionTab, 28, 158, Math.min(w - 56, 700), 44);
    if (!model.notice.isEmpty())
      fit(model.notice, 28, h - 14, 14, 0xffffbd90, false, w - 56);
    if (competitionTab == 0) {
      chip("competition_change", "",
          nationsCup() ? "СМЕНИТЬ СБОРНУЮ"
              : model.competitionType.equals("champions") ? "СМЕНИТЬ КЛУБ" : "СМЕНИТЬ ЛИГУ",
          nationsCup() ? w - 268 : w - 236, 100, nationsCup() ? 240 : 208, 40, false);
      if (!drawCup())
        chip("competition_change_club", "", "СМЕНИТЬ КЛУБ", w - 456, 100, 208, 40, false);
      // 2027.55: the next match is a poster of its own; the table stands beside it.
      float leftW = model.standings.isEmpty() ? w - 56 : (w - 56) * .63f, top = 216, cardH = h - top - 22;
      float[] xs = UFGMenuKit.cutX(28, leftW, cardH, false, !model.standings.isEmpty()), ys = UFGMenuKit.leanY(top, cardH);
      s.polygon(xs, ys, UFGMenuKit.STEEL);
      s.photo(nationsCup() ? "media/ui/menu_room.jpg" : "media/ui/menu_stadium.jpg", xs, ys, 1.04f + .06f * kit.drift(1), .5f, .35f);
      s.shade(xs, ys, 0x9a08080b, 0xf408080b, true);
      float right = 28 + leftW - (model.standings.isEmpty() ? 0 : cardH * UFGMenuKit.LEAN / 2), cx = (28 + right) / 2;
      if (model.nextFixture > 0) {
        UFGMobileModel.Team a = model.team(model.nextHome), b = model.team(model.nextAway);
        // 2027.54: an important match is announced (its supporters bring the UFG banner).
        String stage = UFGMobileModel.importanceTitle(model.nextImportance);
        String round = model.nextRound > 0 ? roundTitle(model.nextRound) : "СЛЕДУЮЩИЙ МАТЧ";
        String title = stage.isEmpty() || round.contains(stage) ? round
            : model.nextImportance == 1 ? round + " · " + stage : stage;
        kit.headline(UFGMenuKit.up(title), 52, top + 50, 40, stage.isEmpty() ? WHITE : MINT, right - 140);
        kit.lean(56, top + 62, 60, 5, UFGMenuKit.RED);
        if (nationsCup())  // 2027.52: the cup's emblem in the corner of the overview card
          s.image(NATIONS_EMBLEM, 28 + leftW - 44, top + 12, 62, 62);
        float off = leftW * .25f, size = Math.min(104, cardH * .28f), cy = top + 74 + (cardH - 74 - 82) * .40f;
        for (int i = 0; i < 2; i++) {
          float mx = i == 0 ? cx - off : cx + off;
          UFGMobileModel.Team t = i == 0 ? a : b;
          kit.crestDisc(mx, cy, size * .60f, 0xd014141a);
          crest(t, mx - size * .44f, cy - size * .44f, size * .88f);
          kit.headlineCenter(UFGMenuKit.up(t.name), mx, cy + size * .60f + 38, 34, WHITE, off * 1.8f);
        }
        kit.leanShade(cx - 20, cy - 42, 40, 84, 0xfff01f39, 0xffa80a1e, true);
        kit.headlineCenter("VS", cx, cy + 12, 32, WHITE, 44);
        // 2027.48: the level, time of day, weather and length are chosen in the pre-match flow.
        button("local.prematchCup", "", "К МАТЧУ", 40, top + cardH - 76, right - 62, 62, true);
      } else if (model.seasonComplete) {
        String place = model.seasons.isEmpty() ? "" : model.seasons.get(0)[1];
        boolean champion = place.equals("1");
        trophy(cx, top + cardH * .28f, 50, champion ? 0xffffd66b : 0xf0dedee1);
        kit.headlineCenter(champion ? "ВЫ ЧЕМПИОН!" : "ТУРНИР ОКОНЧЕН", cx, top + cardH * .60f, 52, champion ? MINT : WHITE, leftW - 90);
        if (!place.isEmpty() && !place.equals("0") && !champion)
          center(place + "-е место", cx, top + cardH * .60f + 30, 18, MINT, true, leftW - 60);
        button("competition_next_season", "", "ИГРАТЬ ДАЛЬШЕ", 40, top + cardH - 76, right - 62, 62, true);
      }
      if (!model.standings.isEmpty()) {
        float tx = 28 + leftW + 10, tw = w - 28 - tx;
        float[] bx = UFGMenuKit.cutX(tx, tw, cardH, true, false), by = UFGMenuKit.leanY(top, cardH);
        s.shade(bx, by, 0xf0292932, 0xf0121216, true);
        tx += cardH * UFGMenuKit.LEAN / 2 + 6;
        tw = w - 28 - tx - 8;
        kit.headline("ТАБЛИЦА", tx + 12, top + 40, 30, MINT, tw - 24);
        int userIndex = -1;
        for (int i = 0; i < model.standings.size(); i++)
          if (model.standings.get(i)[0] == model.competitionUser)
            userIndex = i;
        int shown = 0;
        float rowH = Math.min(46, (cardH - 62) / 6);
        for (int i = 0; i < model.standings.size() && shown < 6; i++) {
          if (i >= 5 && i != userIndex && !(userIndex < 5 && i == 5))
            continue;
          int[] r = model.standings.get(i);
          float y = top + 52 + shown++ * rowH;
          boolean me = r[0] == model.competitionUser;
          if (me)
            kit.leanShade(tx + 6, y, tw - 10, rowH - 4, 0xffd11a32, 0xff8f0a1c, true);
          int zone = tableZone(i, model.standings.size());
          if (zone != 0)
            s.rect(tx + 8, y + 6, 3, rowH - 16, 1.5f, zone);
          txt("" + (i + 1), tx + 18, y + rowH * .60f, 16, me ? WHITE : MUTED, true);
          UFGMobileModel.Team t = model.team(r[0]);
          crest(t, tx + 44, y + rowH * .5f - 11, 22);
          fit(t.name, tx + 74, y + rowH * .60f, 17, WHITE, me, tw - 132);
          kit.headlineRight("" + r[7], tx + tw - 18, y + rowH * .66f, 26, me ? WHITE : MINT, 44);
        }
      }
      return;
    }
    float top = 236, bottom = h - (competitionTab == 1 ? 46 : 24);
    int rows = competitionTab == 1 ? model.standings.size()
        : competitionTab == 2      ? model.fixtures.size()
                                   : model.seasons.size();
    float step = competitionTab == 2 ? 50 : 46;
    // Calendar rows get a header per round.
    int headers = 0;
    if (competitionTab == 2)
      for (int i = 0; i < rows; i++)
        if (i == 0 || model.fixtures.get(i)[1] != model.fixtures.get(i - 1)[1])
          headers++;
    maxScroll = Math.max(0, rows * step + headers * 34 - (bottom - top));
    scroll = Math.min(scroll, maxScroll);
    if (competitionTab == 1) {
      txt("#", 44, 226, 13, MUTED, true);
      txt("КЛУБ", 104, 226, 13, MUTED, true);
      String[] headersT = {"И", "В", "Н", "П", "МЯЧИ", "ОЧКИ"};
      for (int i = 0; i < 6; i++)
        center(headersT[i], w * (.51f + i * .075f), 226, 13, MUTED, true, w * .073f);
    }
    if (competitionTab == 3) {
      txt("ГОД", 48, 226, 13, MUTED, true);
      txt("МЕСТО", w * .26f, 226, 13, MUTED, true);
      txt("ОЧКИ", w * .41f, 226, 13, MUTED, true);
      txt("МЯЧИ", w * .55f, 226, 13, MUTED, true);
      txt("ТРОФЕЙ", w * .71f, 226, 13, MUTED, true);
    }
    s.clip(28, top, w - 56, bottom - top);
    float y = top - scroll;
    for (int i = 0; i < rows; i++) {
      if (competitionTab == 2 && (i == 0 || model.fixtures.get(i)[1] != model.fixtures.get(i - 1)[1])) {
        if (y + 34 >= top && y <= bottom) {
          String rt = roundTitle(model.fixtures.get(i)[1]);
          float tw = kit.headline(UFGMenuKit.up(rt), 32, y + 26, 25, MINT, w * .5f);
          s.rect(48 + tw, y + 17, w - 76 - tw, 1.2f, 0, 0x30ffc642);
        }
        y += 34;
      }
      float ry = y;
      y += step;
      if (ry + step < top || ry > bottom)
        continue;
      if (competitionTab == 1) {
        int[] r = model.standings.get(i);
        int n = model.standings.size();
        boolean me = r[0] == model.competitionUser;
        line(28, ry, w - 56, step - 4, me, false);
        int zone = tableZone(i, n);
        if (zone != 0)
          s.rect(28, ry + 6, 4, step - 16, 2, zone);
        txt("" + (i + 1), 44, ry + 28, 16, me ? WHITE : MUTED, true);
        UFGMobileModel.Team t = model.team(r[0]);
        crest(t, 72, ry + 7, 28);
        fit(t.name, 108, ry + 28, 17, WHITE, true, w * .35f - 100);
        String[] v = {"" + r[1], "" + r[2], "" + r[3], "" + r[4], r[5] + ":" + r[6]};
        for (int j = 0; j < 5; j++)
          center(v[j], w * (.51f + j * .075f), ry + 28, 16, WHITE, false, w * .073f);
        kit.headlineCenter("" + r[7], w * (.51f + 5 * .075f), ry + 31, 28, MINT, 60);
      } else if (competitionTab == 2) {
        int[] r = model.fixtures.get(i);
        UFGMobileModel.Team a = model.team(r[2]), b = model.team(r[3]);
        boolean me = r[2] == model.competitionUser || r[3] == model.competitionUser;
        line(28, ry, w - 56, step - 6, me, false);
        float mid = w / 2;
        fit(a.name, 60, ry + 28, 17, WHITE, me, mid - 150);
        crest(a, mid - 92, ry + 8, 28);
        pill(mid - 46, ry + 9, 92, step - 24, r[8] == 1 ? 0xffeff7ff : 0x30ffffff,
            r[8] == 1 ? r[4] + " : " + r[5] : "—", 16, r[8] == 1 ? 0xff131317 : MUTED);
        crest(b, mid + 64, ry + 8, 28);
        fit(b.name, mid + 104, ry + 28, 17, WHITE, me, mid - 150);
        if (r[6] + r[7] > 0)
          center("пен. " + r[6] + ":" + r[7], mid, ry + step - 8, 10, MUTED, false, 130);
      } else {
        String[] r = model.seasons.get(i);
        boolean champion = r[1].equals("1");
        s.gradient(28, ry, w - 56, step - 4, 3, champion ? 0xf0513c0c : 0xe626262e, 0xe6151519, false);
        if (champion)
          trophy(36 + 4, ry + 21, 9, 0xffffd66b);
        txt(seasonYear(r[0]), 58, ry + 28, 19, WHITE, true);
        txt(r[1].equals("0") ? "—" : r[1], w * .26f, ry + 28, 19, champion ? 0xffffd66b : MINT, true);
        txt(r[2], w * .41f, ry + 28, 19, WHITE, true);
        txt(r[4] + ":" + r[5], w * .55f, ry + 28, 17, WHITE, true);
        fit(champion ? "Чемпион" : "—", w * .71f, ry + 28, 16, champion ? 0xffffd66b : MUTED, champion,
            w * .25f);
      }
    }
    s.unclip();
    scrollbar(top, bottom);
    if (rows == 0)
      center(competitionTab == 3 ? "НЕТ ЗАВЕРШЁННЫХ СЕЗОНОВ" : "НЕТ МАТЧЕЙ", w / 2, h * .62f, 20,
          MUTED, false, w - 100);
  }
  /** Season 1 is the 2027 campaign: show calendar years, not ordinal season numbers. */
  private static String seasonYear(String season) {
    try {
      return Integer.toString(2026 + Integer.parseInt(season.trim()));
    } catch (NumberFormatException e) {
      return season;
    }
  }
  // --- 2027.55: the match told in one look: pause, half-time and full-time -------------------
  /** Both sides' colours for bars on black; two alike teams are told apart by silver. */
  private int sideColor(boolean home) {
    int a = UFGMenuKit.visible(model.homeColor), b = UFGMenuKit.visible(model.awayColor);
    if (home)
      return a;
    int d = Math.abs(((a >> 16) & 255) - ((b >> 16) & 255)) + Math.abs(((a >> 8) & 255) - ((b >> 8) & 255))
        + Math.abs((a & 255) - (b & 255));
    return d >= 120 ? b : light(a) ? UFGMenuKit.RED : 0xffe9e9ee;
  }
  /** "Кубок наций UFG · Финал": what the match is played for. */
  private String eventLine() {
    String name = !model.eventName.isEmpty() ? model.eventName
        : model.training > 0 ? "Тренировка"
        : model.competitionName.isEmpty() ? "Товарищеский матч" : model.competitionName;
    return model.eventStage.isEmpty() ? name : name + "  ·  " + model.eventStage;
  }
  /** Goals of one side, one line per scorer: "Шомуродов 23', 67'". */
  private List<String> scorers(int side) {
    java.util.LinkedHashMap<String, String> by = new java.util.LinkedHashMap<>();
    for (String[] g : model.goals) {
      if (!g[0].equals("" + side))
        continue;
      String name = (g[2].isEmpty() ? "Гол" : g[2]) + (g[3].isEmpty() ? "" : " (автогол)");
      String at = by.get(name);
      by.put(name, at == null ? g[1] : at + ", " + g[1]);
    }
    List<String> lines = new ArrayList<>();
    for (java.util.Map.Entry<String, String> e : by.entrySet()) lines.add(e.getKey() + "  " + e.getValue());
    return lines;
  }
  /** Score of the match between two crests: the numbers of the evening, as large as they deserve. */
  private void matchScore(float x, float y, float width, float size, int goalLines) {
    float cx = x + width / 2, a = kit.enter(1, 520), half = size * .86f, crest = size * 1.02f;
    String hs = "" + model.homeScore, as = "" + model.awayScore;
    float base = y + size * .80f, side = width / 2 - half - crest - 26;
    kit.lean(cx - size * .055f, y + size * .06f, size * .11f, size * .78f, UFGMenuKit.RED);
    s.display(hs, cx - size * .20f - s.displayWidth(hs, size), base, size, alpha(0xffffff, a));
    s.display(as, cx + size * .16f, base, size, alpha(0xffffff, a));
    for (int i = 0; i < 2; i++) {
      boolean home = i == 0;
      float slide = (1 - a) * 60 * (home ? -1 : 1);
      float kx = home ? cx - half - crest - 8 + slide : cx + half + 8 + slide;
      kit.crestDisc(kx + crest / 2, y + size * .46f, crest / 2, 0xe61d1d24);
      crest(matchTeam(home), kx + crest * .13f, y + size * .46f - crest * .37f, crest * .74f);
      String name = UFGMenuKit.up(home ? model.homeTitle : model.awayTitle);
      float edge = home ? kx - 16 : kx + crest + 16, ns = size * .42f;
      if (home)
        kit.headlineRight(name, edge, y + size * .50f, ns, WHITE, side);
      else
        kit.headline(name, edge, y + size * .50f, ns, WHITE, side);
      kit.lean(home ? edge - 56 : edge, y + size * .60f, 56, 5, sideColor(home));
      List<String> goals = scorers(i);
      for (int g = 0; g < Math.min(goalLines, goals.size()); g++) {
        String line = trim(g == goalLines - 1 && goals.size() > goalLines
                ? "и ещё " + (goals.size() - g) : goals.get(g), 14, false, side);
        txt(line, home ? edge - s.measure(line, 14, false) : edge, y + size * .60f + 25 + g * 18, 14,
            0xffd6d6de, false);
      }
    }
    if (model.penHome + model.penAway > 0)
      center("по пенальти " + model.penHome + " : " + model.penAway, cx, base + 22, 14, MINT, true, 200);
  }
  /** One statistic: both values large, the name between them, the bars growing from the middle. */
  private void duelRow(String[] row, float x, float y, float width, float height, int n) {
    float a = leadingNumber(row[1]), b = leadingNumber(row[2]), size = Math.min(25, height * .58f);
    boolean fewer = row[0].equals("Нарушения") || row[0].equals("Офсайды") || row[0].contains("карточк");
    boolean homeLeads = fewer ? a < b : a > b, awayLeads = fewer ? b < a : b > a;
    float base = y + height * .54f, cx = x + width / 2;
    kit.headline(row[1], x, base, size, homeLeads ? WHITE : MUTED, width * .28f);
    kit.headlineRight(row[2], x + width, base, size, awayLeads ? WHITE : MUTED, width * .28f);
    center(row[0], cx, base - 2, Math.min(15, height * .36f), 0xffd6d6de, false, width * .46f);
    kit.duel(cx, y + height * .72f, width / 2 - 5, a, b, sideColor(true), sideColor(false),
        kit.enter(n + 2, 700), a >= b, b >= a);
  }
  /** Statistics worth a line, the telling ones first; cards that were never shown stay out. */
  private List<String[]> matchRows() {
    String[] order = {"Владение", "Удары по воротам", "Удары в створ", "Передачи", "Точные передачи", "Угловые",
        "Сейвы", "Отборы", "Перехваты", "Навесы", "Нарушения", "Офсайды", "Штрафные удары"};
    List<String[]> rows = new ArrayList<>(), rest = new ArrayList<>(model.stats);
    for (String name : order)
      for (String[] row : model.stats)
        if (row.length > 2 && row[0].equals(name)) {
          rows.add(row);
          rest.remove(row);
        }
    for (String[] row : rest)
      if (row.length > 2 && !(row[0].contains("карточк") && leadingNumber(row[1]) + leadingNumber(row[2]) == 0))
        rows.add(row);
    return rows;
  }
  /** The stadium stays visible: black falls over it from above and below. */
  private void matchVeil(float strength) {
    int deep = alpha(0x060608, strength), soft = alpha(0x060608, strength * .80f);
    s.gradient(0, 0, w, h * .5f, 0, deep, soft, true);
    s.gradient(0, h * .5f, w, h * .5f, 0, soft, deep, true);
  }
  private void matchBreak() {
    boolean hub = model.kind.equals("breakHub"), finished = model.kind.equals("result");
    if (!hub) {
      fullTimeTable(finished);
      return;
    }
    matchVeil(.80f);
    kit.slash(w * .80f + (1 - kit.enter(0, 700)) * w * .3f, 54, .30f);
    matchTitle(model.matchPhase == 2 ? "ПЕРВЫЙ ТАЙМ" : "ПЕРЕРЫВ");
    matchScore(28, 108, w - 56, 104, 3);
    List<String[]> rows = matchRows();
    float cw = (w - 56 - 60) / 2, rh = 46, top = 262;
    for (int i = 0; i < Math.min(6, rows.size()); i++)
      duelRow(rows.get(i), 28 + (i % 2) * (cw + 60), top + (i / 2) * rh, cw, rh, i);
    float th = 74, y = h - th - 26, bw = 330;
    if (model.roomActive)
      choice("room_leave", "ВЫЙТИ", "Покинуть комнату", 28, y, 250, th, false, 3);
    else
      choice("match_squad", "СОСТАВ", "Замены и тактика", 28, y, 250, th, true, 3);
    choice("break_stats", "СТАТИСТИКА", "Весь тайм в цифрах", 28 + 262, y, 250, th, true, 4);
    if (!model.roomActive)
      choice("forfeit", "СДАТЬСЯ", "Поражение 0:3", 28 + 524, y, Math.min(190, w - 56 - 524 - bw - 14), th, false, 5);
    button("break_resume", "", "ПРОДОЛЖИТЬ", w - 28 - bw, y, bw, th, true);
  }
  /** Title of a match screen on the left, what is being played on the right. */
  private void matchTitle(String title) {
    float a = kit.enter(0);
    kit.headline(title, 34 - (1 - a) * 90, 74, 60, alpha(0xffffff, a), w * .46f);
    String line = eventLine();
    boolean cup = model.eventName.contains("наций") || model.eventName.contains("Наций");
    float x = w - 30;
    if (cup && s.image(NATIONS_EMBLEM, w - 88, 20, 62, 62))
      x = w - 100;
    line = trim(line, 19, true, w * .42f);
    txt(line, x - s.measure(line, 19, true), 52, 19, MINT, true);
    kit.lean(x - 46, 63, 42, 4, UFGMenuKit.RED);
  }
  /** Dark leaning choice with a headline and a short note. */
  private void choice(String id, String title, String note, float x, float y, float width, float height,
      boolean calm, int n) {
    if (width < 60)
      return;
    float a = kit.enter(n), sx = x + (1 - a) * -60, d = height * UFGMenuKit.LEAN / 2;
    boolean down = id.equals(pressedId);
    kit.leanShade(sx + d, y, width - 2 * d, height, down ? 0xff5a5a68 : 0xee2d2d36, down ? 0xff3a3a45 : 0xee17171c, true);
    kit.lean(sx + d, y, 4, height, calm ? UFGMenuKit.RED : 0xff6b6b78);
    kit.headline(title, sx + 2 * d + 14, y + height * .52f, height * .42f, calm ? WHITE : 0xffff8a94, width - 3 * d - 22);
    fit(note, sx + 2 * d + 8, y + height * .80f, 13, MUTED, false, width - 3 * d - 22);
    hit(id, "", x, y, width, height);
  }
  /**
   * 2027.33: the full-time / half-time statistics screen of a broadcast. A header band with the
   * competition and the stage, both teams on their colours with the score in two boxes, the crests
   * on large colour tiles at the sides and a striped table between them; the better side of every
   * row is bright, the other muted. Rows the match never produced (cards 0 - 0) are left out.
   */
  private void fullTimeTable(boolean finished) {
    matchVeil(.86f);
    kit.slash(w * .80f + (1 - kit.enter(0, 700)) * w * .3f, 54, .30f);
    matchTitle(finished ? "ИТОГ МАТЧА" : model.matchPhase == 2 ? "ПЕРВЫЙ ТАЙМ" : "ПЕРЕРЫВ");
    matchScore(28, 100, w - 56, 108, 3);
    List<String[]> rows = matchRows();
    float foot = h - 26 - 74, top = 250, gap = 60, cw = (w - 56 - gap) / 2;
    int column = (rows.size() + 1) / 2;
    float rh = Math.min(46, (foot - 14 - top) / Math.max(1, column));
    for (int i = 0; i < rows.size(); i++) {
      boolean right = i >= column;
      duelRow(rows.get(i), right ? 28 + cw + gap : 28, top + (right ? i - column : i) * rh, cw, rh,
          right ? i - column : i);
    }
    if (finished && model.pointsEarned >= 0)
      pointsPanel(28, foot, w - 56 - 344, 74);
    else if (!model.notice.isEmpty())
      fit(model.notice, 34, h - 52, 15, 0xffffbd90, false, w - 400);
    if (!finished || model.resultSaved)
      button(finished ? "result_continue" : "break_continue", "", "ПРОДОЛЖИТЬ", w - 28 - 330, foot, 330, 74, true);
  }
  /** What the match brought: points, the bonus of the stage, the way to the next rank. */
  private void pointsPanel(float x, float y, float width, float height) {
    float a = kit.enter(6, 900);
    s.shade(UFGMenuKit.cutX(x, width, height, false, true), UFGMenuKit.leanY(y, height), 0xf0272216, 0xf0131318, false);
    s.rect(x, y, 5, height, 0, MINT);
    String plus = "+" + Math.round(model.pointsEarned * a);
    float pw = kit.headline(plus, x + 22, y + height * .72f, 58, MINT, 130), tx = x + 22 + pw + 16;
    txt(UFGMobileText.points(model.pointsEarned), tx, y + 31, 17, WHITE, true);
    fit(model.pointsBonus > 0 ? "за этап +" + model.pointsBonus + "  ·  всего " + model.pointsTotal
                              : "всего " + model.pointsTotal,
        tx, y + 54, 14, MUTED, false, 190);
    float px = tx + 206, pwide = x + width - px - 34;
    if (pwide < 120)
      return;
    if (!model.eventProgress.isEmpty())
      fit(model.eventProgress, px, y + 31, 16, model.eventGood ? UFGMenuKit.GREEN : 0xffffb09a, true, pwide);
    int rank = rankIndex(model.pointsTotal);
    boolean last = rank + 1 >= RANK_POINTS.length;
    float from = RANK_POINTS[rank], to = last ? model.pointsTotal : RANK_POINTS[rank + 1];
    float part = last ? 1 : (model.pointsTotal - from) / Math.max(1, to - from);
    s.rect(px, y + 44, pwide, 5, 0, 0x30ffffff);
    s.rect(px, y + 44, pwide * part * a, 5, 0, MINT);
    fit(last ? managerRank(model.pointsTotal)
             : managerRank(model.pointsTotal) + "  →  " + RANKS[rank + 1] + ": ещё " + Math.round(to - model.pointsTotal),
        px, y + 65, 13, MUTED, false, pwide);
  }
  /** First number in a stat cell such as "56%", "83% (25/30)" or "25 / 30". */
  static float leadingNumber(String text) {
    int i = 0, n = text.length();
    while (i < n && !Character.isDigit(text.charAt(i))) i++;
    int j = i;
    while (j < n && (Character.isDigit(text.charAt(j)) || text.charAt(j) == '.')) j++;
    try {
      return i < j ? Float.parseFloat(text.substring(i, j)) : 0;
    } catch (NumberFormatException e) {
      return 0;
    }
  }
  static final int OFFSIDE_RED = 0xffff3b4a;
  private int scorerColor() {
    return model.scorerClub.equals(model.awayTitle) ? model.awayColor | 0xff000000 : model.homeColor | 0xff000000;
  }
  private void skipMark(float x, float y, String text) {
    float width = 24 + s.displayWidth(text, 21) + 34;
    kit.lean(x, y, width, 34, 0xc80c0c10);
    kit.headline(text, x + 16, y + 25, 21, WHITE, width);
    kit.chevron(x + width - 14, y + 17, 9, UFGMenuKit.RED, false);
  }
  private void broadcast() {
    float elapsed = model.broadcastElapsed
        + (model.snapshotTime == 0 ? 0 : Math.max(0, timeMs - model.snapshotTime));
    int phase = model.broadcastPhase;
    if (phase == 1) {
      String event =
          model.homeScore + ":" + model.awayScore + "/" + model.scorerName + "/" + model.scorerClub;
      if (!event.equals(goalEvent)) {
        goalEvent = event;
        goalSeconds = model.seconds;
      }
      score(false, goalSeconds);
      // One brief lower third. Leave the scorer and the central pitch clear.
      float reveal = UFGIntroState.smooth((elapsed - 650) / 220f)
          * (1 - UFGIntroState.smooth((elapsed - 3800) / 260f));
      if (reveal > 0 && !model.scorerName.isEmpty()) {
        float width = Math.min(480, w * .46f), x = 32 - 16 * (1 - reveal), y = h - 112;
        s.clip(x - 14, y, (width + 24) * reveal, 78);
        kit.leanShade(x, y, width, 78, 0xf4222229, 0xf40c0c10, true);
        kit.leanShade(x + width - 92, y, 92, 78, 0xffef1f38, 0xffb90c22, true);
        kit.lean(x, y, 7, 78, scorerColor());
        String logo = model.scorerClub.equals(model.homeTitle) ? model.homeLogo
            : model.scorerClub.equals(model.awayTitle)         ? model.awayLogo
                                                               : "";
        if (!logo.isEmpty())
          s.image(logo, x + 24, y + 13, 52, 52);
        kit.headline(UFGMenuKit.up(model.scorerName), x + 94, y + 44, 42, WHITE, width - 210);
        String minute = Math.max(1, (goalSeconds + 59) / 60) + "'";
        kit.headlineCenter(minute, x + width - 47, y + 54, 44, WHITE, 76);
        String deed = model.scorerOwnGoal ? "Автогол" : model.scorerGoals == 3 ? "Хет-трик"
            : model.scorerGoals > 1 ? model.scorerGoals + "-й гол в матче" : "Гол";
        fit(deed + "  ·  " + model.scorerClub, x + 90, y + 65, 14, model.scorerGoals == 3 ? MINT : 0xffd6d6de,
            false, width - 206);
        s.unclip();
      }
      if (model.celebrationSkippable) {
        float x = w - 218;
        skipMark(x, 22, "ПРОПУСТИТЬ");
        hit("broadcast_skip_goal", "", x, 18, 194, 48);
      }
    } else if (phase == 2 || phase == 3 || phase == 4) {
      goalEvent = "";
      boolean offside = model.offsideReplay > 0;
      kit.lean(30, 22, offside ? 196 : 112, 34, offside ? 0xe6c81030 : 0xd90c0c10);
      kit.lean(30, 22, 5, 34, WHITE);
      kit.headline(offside ? "ПОВТОР · ОФСАЙД" : "ПОВТОР", 50, 47, 24, WHITE, 170);
      if (model.offsideReplay == 2 && model.offsideReveal > 0) {
        // Freeze frame: lower third with the verdict, sliding in with the lines.
        float reveal = Math.min(1f, model.offsideReveal * 1.3f);
        float width = Math.min(480, w * .46f), x = 32 - 18 * (1 - reveal), y = h - 112;
        s.clip(x - 14, y, (width + 24) * reveal, 78);
        kit.leanShade(x, y, width, 78, 0xf4222229, 0xf40c0c10, true);
        kit.lean(x, y, 7, 78, OFFSIDE_RED);
        kit.headline("ОФСАЙД", x + 28, y + 44, 40, WHITE, width - 190);
        String dist = String.format(java.util.Locale.US, "+%.2f м", model.offsideDist);
        kit.headlineRight(dist, x + width - 20, y + 48, 36, OFFSIDE_RED, 150);
        fit(model.offsideName.isEmpty() ? "Положение вне игры" : model.offsideName, x + 24, y + 65,
            14, 0xffd6d6de, false, width - 190);
        s.unclip();
      }
      skipMark(w - 254, h - 58, "ПРОПУСТИТЬ ПОВТОР");
      hit("broadcast_skip", "", 0, 0, w, h);
    } else
      goalEvent = "";
    float cover = phase == 1 ? UFGIntroState.smooth((elapsed - model.celebrationWipeStart) / 380f)
        : phase == 2 || phase == 5 ? 1 - UFGIntroState.smooth(elapsed / 380f)
        : phase == 4               ? UFGIntroState.smooth(elapsed / 380f)
                                   : 0;
    if (cover > 0) {
      // 2027.55: ink and red sweep in from both sides in the lean of the logo and meet behind it.
      float reach = w * .62f, d = h * UFGMenuKit.LEAN, shift = (1 - cover) * (reach + d + 40);
      s.polygon(new float[] {-shift - d, w * .5f + d - shift, w * .5f - shift, -shift - d}, new float[] {0, 0, h, h}, 0xff0c0c10);
      s.polygon(new float[] {w * .5f + d + shift, w + d + shift, w + d + shift, w * .5f + shift}, new float[] {0, 0, h, h}, 0xff0c0c10);
      s.polygon(new float[] {w * .5f + d - shift - 60, w * .5f + d - shift, w * .5f - shift, w * .5f - shift - 60},
          new float[] {0, 0, h, h}, UFGMenuKit.RED);
      s.polygon(new float[] {w * .5f + d + shift, w * .5f + d + shift + 14, w * .5f + shift + 14, w * .5f + shift},
          new float[] {0, 0, h, h}, 0xffff5a66);
      if (cover > .55f) {
        float a = UFGIntroState.smooth((cover - .55f) / .35f), lw = Math.min(520, w * .5f), lh = lw * 129 / 477;
        s.pushLayer(w / 2, h / 2, .92f + .08f * a, 0, a);
        kit.lean(w / 2 - lw * .62f, h / 2 - lh * .85f, lw * 1.24f, lh * 1.7f, 0xf50c0c10);
        if (!s.image(UFGMenuKit.LOGO, w / 2 - lw / 2, h / 2 - lh / 2, lw, lh))
          kit.headlineCenter("UFG", w / 2, h / 2 + 40, 110, WHITE, lw);
        s.popLayer();
      }
    }
  }
  // Dedicated touch-first league entry screen. The underlying League Soccer
  // league/career pages are still the real engine and remain responsible for fixtures.
  private void leagueStart() {
    float top = 184, width = w - 56;
    String[][] rows = {{"league-new", "НОВАЯ ЛИГА", "Выберите клуб и начните сезон с нуля"},
        {"league-load", "ПРОДОЛЖИТЬ", "Вернуться к сохранённому сезону"}};
    for (int i = 0; i < 2; i++) {
      float y = top + i * 126;
      boolean down = rows[i][0].equals(pressedId);
      s.gradient(28, y, width, 108, 4, down ? 0xf2e5142e : 0xf233333c, 0xf0151518, false);
      s.stroke(28, y, width, 108, 4, down ? MINT : 0x2affffff, 1);
      s.circle(80, y + 54, 32, 0x26ffc642);
      modeIcon(i == 0 ? 2 : 0, 80, y + 54, MINT);
      txt(rows[i][1], 132, y + 50, 25, WHITE, true);
      fit(rows[i][2], 132, y + 78, 15, MUTED, false, width - 180);
      arrow(w - 59, y + 54, MINT, false);
      hit(rows[i][0], "", 28, y, width, 108);
    }
  }
  static final int PROMOTION_ZONE = 0xff2fd27a;
  /** Colour stripe of a table row: European places / relegation, or promotion in a second tier. */
  private int tableZone(int i, int n) {
    if (model.divisionLevel == 2)
      return i < Math.max(1, model.divisionSwaps) && n > 6 ? PROMOTION_ZONE : 0;
    if (n >= 8 && i < 4)
      return 0xff2f8cff;
    if (n >= 10 && i < 6)
      return 0xffff9f43;
    int swaps = model.divisionSwaps;
    return swaps > 0 && n > 2 * swaps && i >= n - swaps ? 0xffff4d5a : 0;
  }
  private void crest(UFGMobileModel.Team team, float x, float y, float size) {
    s.circle(x + size / 2, y + size / 2, size * .55f, SOFT);
    if (team != null && s.image(team.logo, x, y, size, size))
      return;
    if (team == null) {
      center("UFG", x + size / 2, y + size * .62f, size * .25f, WHITE, true, size * .90f);
      return;
    }
    shield(team, x, y, size);
  }
  /** Club badge for clubs without a logo: a shield in the club colours with its short name. */
  private void shield(UFGMobileModel.Team team, float x, float y, float size) {
    float cx = x + size / 2, top = y + size * .08f, sw = size * .72f, sh = size * .84f;
    float[] xs = {cx - sw / 2, cx + sw / 2, cx + sw / 2, cx + sw * .30f, cx, cx - sw * .30f, cx - sw / 2};
    float[] ys = {top, top, top + sh * .55f, top + sh * .86f, top + sh, top + sh * .86f, top + sh * .55f};
    s.polygon(xs, ys, team.colour2);
    float k = .86f, ix = sw * k / 2, ih = sh * k, it = top + sh * (1 - k) / 2;
    float[] xi = {cx - ix, cx + ix, cx + ix, cx + ix * .60f, cx, cx - ix * .60f, cx - ix};
    float[] yi = {it, it, it + ih * .55f, it + ih * .86f, it + ih, it + ih * .86f, it + ih * .55f};
    s.polygon(xi, yi, team.colour1);
    // Diagonal sash in the second colour gives each badge a club identity.
    float[] xb = {cx - ix, cx - ix * .45f, cx + ix, cx + ix};
    float[] yb = {it + ih * .30f, it, it + ih * .48f, it + ih * .76f};
    s.polygon(xb, yb, (team.colour2 & 0x00ffffff) | 0x66000000);
    int lum = ((team.colour1 >> 16 & 255) * 3 + (team.colour1 >> 8 & 255) * 6 + (team.colour1 & 255)) / 10;
    center(team.shortName, cx, top + sh * .56f, size * .22f, lum > 160 ? 0xff131317 : WHITE, true,
        sw * .9f);
  }
  static String money(long amount) {
    if (amount >= 1000000)
      return String.format(Locale.ROOT, "€ %.1f mln", amount / 1000000.0);
    if (amount >= 1000)
      return String.format(Locale.ROOT, "€ %.0f ming", amount / 1000.0);
    return "€ " + amount;
  }
  private void portrait(UFGMobileModel.PlayerCard p, float x, float y, float width, float height) {
    s.rect(x, y, width, height, 5, 0xff35353f);
    if (p.avatar.isEmpty() || !s.image(p.avatar, x + 2, y + 2, width - 4, height - 4))
      center("" + p.rating, x + width / 2, y + height * .60f, 38, MINT, true, width - 8);
  }
  // Display-only card typography; stored player positions remain unchanged.
  private void cardPosition(
      String role, float x, float baseline, float size, int color, float max) {
    positionLabel(UFGPositions.shortLabel(role), x, baseline, size, color, max);
  }
  private void positionLabel(
      String label, float x, float baseline, float size, int color, float max) {
    String display = label.startsWith("ЛН") ? "лн" + label.substring(2) : label;
    fit(display, x, baseline, size, color, true, max);
  }
  private boolean hasVerifiedBiography(UFGMobileModel.PlayerCard p) {
    return !p.sourceID.startsWith("CUSTOM_");
  }
  private void market() {
    // Budget pill on the search row: green when in credit, red when the club is in debt.
    boolean debt = model.transferBudget < 0;
    float budgetW = Math.min(300, w * .22f), budgetX = w - 28 - budgetW, searchW = budgetX - 392;
    kit.leanShade(budgetX + 4, 120, budgetW - 8, 36, debt ? 0xff6a1e2a : 0xff14593c, debt ? 0xff3a0f18 : 0xff0b3020, true);
    txt(debt ? "ДОЛГ" : "БЮДЖЕТ", budgetX + 20, 143, 12, debt ? 0xffffb3bc : 0xffa4dfb1, true);
    float labelW = s.measure(debt ? "ДОЛГ" : "БЮДЖЕТ", 12, true) + 32;
    kit.headline(money(Math.abs(model.transferBudget)), budgetX + labelW, 147, 26, WHITE, budgetW - labelW - 14);
    chip("local.marketTab", "0", "РЫНОК", 28, 120, 150, 36, marketTab == 0);
    chip("local.marketTab", "1", "МОЙ КЛУБ", 190, 120, 175, 36, marketTab == 1);
    s.rect(380, 120, searchW, 36, 3, 0xf0202027);
    s.rect(380, 154, searchW, 2, 0, UFGMenuKit.RED);
    s.oval(392, 130, 14, 14, MUTED, 1.6f);
    s.line(404, 142, 409, 147, MUTED, 1.6f);
    fit(filter.isEmpty() ? "Поиск: имя, позиция, клуб" : filter, 418, 144, 15, MUTED, false,
        searchW - 50);
    hit("local.search", "", 380, 120, searchW, 36);
    java.util.List<UFGMobileModel.PlayerCard> rows =
        marketQuery.select(model, filter, marketClubCode, marketTab, marketSort);
    float top = 192, bottom = h - 83, cw = w - 56, rowStep = 112;
    fit(marketFilterName(), 28, 179, 13, MINT, true, w * .64f);
    fit("Игроки: " + rows.size(), w - 180, 179, 13, MUTED, false, 152);
    maxScroll = Math.max(0, rows.size() * rowStep - (bottom - top));
    scroll = Math.max(0, Math.min(maxScroll, scroll));
    s.clip(28, top, cw, bottom - top);
    int start = Math.max(0, (int) (scroll / rowStep));
    int end = Math.min(rows.size(), start + (int) Math.ceil((bottom - top) / rowStep) + 1);
    for (int index = start; index < end; index++) {
      UFGMobileModel.PlayerCard p = rows.get(index);
      float x = 28, y = top + index * rowStep - scroll;
      if (y + 102 <= top || y >= bottom)
        continue;
      boolean down = ("local.marketDetails").equals(pressedId);
      line(x, y, cw, 102, false, down && pressedValue.equals("" + p.id));
      s.rect(x, y, 5, 102, 0, p.owned ? UFGMenuKit.GREEN : UFGMenuKit.RED);
      int tier = p.rating >= 80 ? 0xffe0bf62 : p.rating >= 70 ? 0xffc9c9cc : 0xffc58a55;
      s.gradient(x + 12, y + 8, 128, 86, 4, alpha(tier, .30f), 0xff1c1c21, true);
      s.stroke(x + 12, y + 8, 128, 86, 4, alpha(tier, .85f), 1.2f);
      if (!p.avatar.isEmpty())
        s.image(p.avatar, x + 64, y + 10, 72, 82);
      else {
        s.circle(x + 101, y + 39, 14, 0xffc7c7ca);
        s.rect(x + 78, y + 55, 46, 32, 4, 0xff99999b);
      }
      s.rect(x + 14, y + 11, 39, 45, 3, 0xf21c1c21);
      cardPosition(p.role, x + 17, y + 27, 14, WHITE, 41);
      kit.headline(marketRating(p), x + 19, y + 52, 32, WHITE, 38);
      if (!p.clubLogo.isEmpty()) {
        s.circle(x + 31, y + 78, 17, 0xff16161a);
        s.image(p.clubLogo, x + 16, y + 63, 30, 30);
      }
      kit.headline(UFGMenuKit.up(p.name), x + 164, y + 38, 33, WHITE, cw - 400);
      if (!p.clubLogo.isEmpty())
        s.image(p.clubLogo, x + 161, y + 41, 28, 28);
      fit(p.clubName.isEmpty() ? "Свободный агент" : p.clubName,
          x + (p.clubLogo.isEmpty() ? 161 : 197), y + 61, 15, MUTED, false, cw - 414);
      positionLabel(UFGPositions.shortLabel(p.role)
              + (hasVerifiedBiography(p) ? "  ·  " + p.age + " лет" : "")
              + (p.owned ? (p.slot >= 0 ? "  ·  Основа" : "  ·  Запас") : ""),
          x + 161, y + 85, 13, p.owned ? 0xffa4dfb1 : MUTED, cw - 394);
      kit.headlineRight(money(p.price), x + cw - 24, y + 55, 38, p.owned ? 0xffc9c9d1 : UFGMenuKit.GREEN, 210);
      String deal = p.owned ? "Ваш игрок" : "Купить";
      txt(deal, x + cw - 24 - s.measure(deal, 14, false), y + 80, 14, MUTED, false);
      hit("local.marketDetails", "" + p.id, x, Math.max(top, y), cw,
          Math.min(bottom, y + 102) - Math.max(top, y));
    }
    s.unclip();
    scrollbar(top, bottom);
    if (rows.isEmpty())
      center(
          marketClubCode.equals("UBOY") ? "В Unwanted Boys пока нет игроков" : "Игроки не найдены",
          w / 2, top + 91, 22, MUTED, false, w - 80);
    if (!model.notice.isEmpty())
      fit(model.notice, 28, h - 65, 12, 0xffffd19a, false, w - 56);
    float gap = 12, bw = (w - 80) / 3, by = h - 57;
    navButton("local.back", "НАЗАД", 28, by, bw, 42, false);
    button("local.marketSort", "", "СОРТИРОВКА", 40 + bw, by, bw, 42, false);
    button("local.marketFilter", "", "ФИЛЬТР", 52 + bw * 2, by, bw, 42, !marketClubCode.isEmpty());
    if (marketSelection > 0)
      for (UFGMobileModel.PlayerCard p : model.market)
        if (p.id == marketSelection) {
          marketDetails(p);
          break;
        }
    if (marketFilterStage > 0)
      marketFilter();
  }
  private String marketRating(UFGMobileModel.PlayerCard p) {
    return p.ratingSource.equals("UNRATED") ? "—" : Integer.toString(p.rating);
  }
  private String marketFilterName() {
    if (UFGMarketQuery.FREE.equals(marketClubCode))
      return "Свободные агенты";
    for (UFGMobileModel.Team t : model.marketClubs)
      if (t.code.equals(marketClubCode))
        return t.league + "  /  " + t.name;
    return "Все клубы";
  }
  private void marketFilter() {
    hits.clear();
    s.rect(0, 0, w, h, 0, 0xda0c0c0e);
    float pw = Math.min(760, w - 56), x = (w - pw) / 2, y = 76, ph = h - 112;
    s.rect(x, y, pw, ph, 4, 0xff202026);
    s.stroke(x, y, pw, ph, 4, 0xffe5142e, 1);
    fit(marketFilterStage == 1       ? "ФИЛЬТР"
            : marketFilterStage == 2 ? "КЛУБНЫЕ КОМАНДЫ"
                                     : "ВЫБОР КЛУБА",
        x + 22, y + 35, 21, WHITE, true, pw - 44);
    if (marketFilterStage == 1) {
      maxScroll = 0;
      button("local.marketClubTeams", "", "КЛУБНЫЕ КОМАНДЫ", x + 22, y + 64, pw - 44, 62, false);
      button("local.marketFree", "", "СВОБОДНЫЕ АГЕНТЫ", x + 22, y + 143, pw - 44, 62,
          UFGMarketQuery.FREE.equals(marketClubCode));
      button("local.marketAll", "", "СБРОСИТЬ ФИЛЬТР", x + 22, y + 222, pw - 44, 50, false);
    } else {
      float top = y + 57, bottom = y + ph - 68;
      java.util.List<UFGMobileModel.Team> clubs = new java.util.ArrayList<>();
      java.util.LinkedHashMap<Integer, String> leagues = new java.util.LinkedHashMap<>();
      for (UFGMobileModel.Team t : model.marketClubs) {
        leagues.put(t.leagueID, t.league);
        if (t.leagueID == marketFilterLeague)
          clubs.add(t);
      }
      int count = marketFilterStage == 2 ? leagues.size() : clubs.size();
      float step = 62;
      maxScroll = Math.max(0, count * step - (bottom - top));
      scroll = Math.max(0, Math.min(maxScroll, scroll));
      s.clip(x + 20, top, pw - 40, bottom - top);
      int index = 0;
      if (marketFilterStage == 2) {
        for (java.util.Map.Entry<Integer, String> league : leagues.entrySet()) {
          float ry = top + index++ * step - scroll;
          if (ry + 54 <= top || ry >= bottom)
            continue;
          s.rect(x + 22, ry, pw - 44, 54, 4, SOFT);
          fit(league.getValue(), x + 40, ry + 34, 19, WHITE, true, pw - 100);
          arrow(x + pw - 45, ry + 27, MINT, false);
          hit("local.marketLeague", "" + league.getKey(), x + 22, Math.max(top, ry), pw - 44,
              Math.min(bottom, ry + 54) - Math.max(top, ry));
        }
      } else {
        for (UFGMobileModel.Team t : clubs) {
          float ry = top + index++ * step - scroll;
          if (ry + 54 <= top || ry >= bottom)
            continue;
          s.rect(x + 22, ry, pw - 44, 54, 4, t.code.equals(marketClubCode) ? 0xff41414d : SOFT);
          crest(t, x + 34, ry + 7, 40);
          fit(t.name, x + 88, ry + 25, 18, WHITE, true, pw - 210);
          int n = 0;
          for (UFGMobileModel.PlayerCard p : model.market)
            if (p.clubCode.equals(t.code))
              n++;
          fit(n == 0 ? "Пока нет игроков" : "Игроки: " + n, x + 88, ry + 44, 12, MUTED, false,
              pw - 210);
          hit("local.marketClub", t.code, x + 22, Math.max(top, ry), pw - 44,
              Math.min(bottom, ry + 54) - Math.max(top, ry));
        }
      }
      s.unclip();
    }
    button("local.marketFilterBack", "", "НАЗАД", x + 22, y + ph - 54, (pw - 56) / 2, 38, false);
    button("local.marketFilterClose", "", "ЗАКРЫТЬ", x + 34 + (pw - 56) / 2, y + ph - 54,
        (pw - 56) / 2, 38, false);
  }
  private void marketDetails(UFGMobileModel.PlayerCard p) {
    playerDetails(p, true);
  }
  // Transparent during the live 3D stage; the native match remains untouched.
  private void reveal() {
    UFGRevealTimeline line = revealTimeline;
    int t = line == null ? 0 : line.elapsed(timeMs);
    if (line == null || t < UFGRevealTimeline.STAGE) {
      s.rect(0, 0, w, h, 0, 0xff040405);
      float dive = UFGRevealTimeline.ease(0, 740, t), a = line == null ? 0 : line.crestAlpha(t);
      for (int i = 0; i < 5; i++) {
        float radius = 82 + i * 62 + (1 - dive) * 140;
        s.stroke(
            w / 2 - radius, h / 2 - radius * .55f, radius * 2, radius * 1.1f, 4, 0x1435353f, 1);
      }
      if (a > 0) {
        float size = 156 + 24 * UFGRevealTimeline.ease(720, 2200, t),
              drop = 150 * UFGRevealTimeline.ease(UFGRevealTimeline.CREST_OUT, 2880, t);
        for (int i = 5; i > 0; i--)
          s.circle(w / 2, h * .43f + drop, size * .60f + i * 9, 0x05ffc642);
        s.pushLayer(w / 2, h * .43f, 1, drop, a);
        if (!revealPlayer.clubLogo.isEmpty())
          s.image(revealPlayer.clubLogo, w / 2 - size / 2, h * .43f - size / 2, size, size);
        else
          center("UFG", w / 2, h * .43f + 22, 62, WHITE, true, 220);
        s.popLayer();
      }
      if (line == null) {
        float pulse = .5f + .5f * (float) Math.sin(timeMs * .003);
        s.circle(w / 2, h * .50f, 2.2f + pulse, 0xffb6b6b9);
      }
    }
    float bars = h * .065f;
    if (line != null && t < line.card) {
      bars = bars + (h * .5f - bars) * line.shutter(t);
      s.rect(0, 0, w, bars, 0, 0xff000000);
      s.rect(0, h - bars, w, bars, 0, 0xff000000);
    }
    if (line != null && t >= line.card) {
      s.rect(0, 0, w, h, 0, 0xff070709);
      float p = line.cardProgress(t);
      for (int i = 7; i > 0; i--) s.circle(w / 2, h * .49f, 70 + i * 18, 0x04ffc642);
      s.pushLayer(w / 2, h / 2, .84f + .16f * p, 40 * (1 - p), p);
      float cw = Math.min(236, h * .45f), ch = cw * 1.39f, x = (w - cw) / 2, y = (h - ch) / 2;
      s.rect(x, y, cw, ch, 4, 0xff1a1a1f);
      s.stroke(x, y, cw, ch, 4, 0xffc6c6c9, 1.3f);
      s.stroke(x + 5, y + 5, cw - 10, ch - 10, 4, 0x60bebec1, 1);
      s.line(x + cw * .15f, y + 1, x + cw * .85f, y + 1, 0xffe4d3a2, 2);
      if (!revealPlayer.avatar.isEmpty())
        s.image(revealPlayer.avatar, x + cw * .31f, y + 25, cw * .65f, ch * .66f);
      cardPosition(revealPlayer.role, x + 16, y + 31, 17, WHITE, 55);
      fit(marketRating(revealPlayer), x + 16, y + 64, 29, WHITE, true, 60);
      if (!revealPlayer.clubLogo.isEmpty())
        s.image(revealPlayer.clubLogo, x + 16, y + 79, 35, 35);
      s.rect(x + 8, y + ch * .70f, cw - 16, ch * .25f, 4, 0xf0151518);
      center(revealPlayer.name, w / 2, y + ch * .79f, 21, WHITE, true, cw - 20);
      center(revealPlayer.clubName.isEmpty() ? "Свободный агент" : revealPlayer.clubName, w / 2,
          y + ch * .87f, 12, MINT, false, cw - 22);
      s.popLayer();
    }
    hits.clear(); // The sequence has no skip, backdrop or transfer actions.
  }
  private void playerDetails(UFGMobileModel.PlayerCard p, boolean trading) {
    hits.clear();
    maxScroll = 0;
    s.rect(0, 0, w, h, 0, 0xe4101013);
    float width = Math.min(760, w - 64), height = Math.min(510, h - 64), x = (w - width) / 2,
          y = (h - height) / 2;
    s.gradient(x, y, width, height, 4, 0xff26262e, 0xff101014, true);
    s.rect(x, y, width, 5, 0, UFGMenuKit.RED);
    portrait(p, x + 24, y + 25, 124, 154);
    kit.headline(UFGMenuKit.up(p.name), x + 178, y + 55, 42, WHITE, width - 204);
    positionLabel(UFGPositions.shortLabel(p.role) + "  ·  " + marketRating(p), x + 176, y + 81, 21,
        MINT, width - 204);
    if (!p.clubLogo.isEmpty())
      s.image(p.clubLogo, x + 176, y + 101, 25, 25);
    fit(p.clubName.isEmpty() ? "Свободный агент" : p.clubName,
        x + (p.clubLogo.isEmpty() ? 176 : 211), y + 120, 16, WHITE, false, width - 240);
    fit(UFGPositions.fullLabel(p.role), x + 176, y + 151, 15, MUTED, false, width - 204);
    if (!p.alternateRoles.isEmpty())
      fit("Другие позиции: " + UFGPositions.alternatives(p.alternateRoles), x + 176, y + 175, 12,
          MUTED, false, width - 204);
    fit(hasVerifiedBiography(p) ? "ИНФОРМАЦИЯ ОБ ИГРОКЕ" : "ХАРАКТЕРИСТИКИ ИГРОКА", x + 24, y + 210,
        13, MINT, true, width - 48);
    String info = hasVerifiedBiography(p) ? (p.age > 0 ? p.age + " лет" : "")
            + (p.height > 0 ? String.format(Locale.ROOT, "   ·   %.0f см", p.height * 100) : "")
            + (p.weight > 0 ? "   ·   " + p.weight + " кг" : "")
                                          : "";
    fit(info, x + 24, y + 235, 15, WHITE, false, width - 48);
    boolean keeper = "ВР".equals(UFGPositions.shortLabel(p.role));
    String[] labels = keeper
        ? new String[] {"ПРЫЖКИ", "ИГРА РУКАМИ", "ИГРА НОГАМИ", "РЕАКЦИЯ", "СКОРОСТЬ", "ПОЗИЦИЯ"}
        : new String[] {"СКОРОСТЬ", "УДАРЫ", "ПАС", "ДРИБЛИНГ", "ЗАЩИТА", "ФИЗИКА"};
    float cell = (width - 64) / 3;
    for (int i = 0; i < 6; i++) {
      float sx = x + 24 + (i % 3) * (cell + 8),
            sy = y + (hasVerifiedBiography(p) ? 260 : 230) + (i / 3) * 62;
      s.rect(sx, sy, cell, 53, 4, SOFT);
      fit(labels[i], sx + 12, sy + 19, 11, MUTED, true, cell - 58);
      int v = p.detailStats[i];
      kit.headlineRight(v > 0 && !p.ratingSource.equals("UNRATED") ? "" + v : "—", sx + cell - 14, sy + 32, 32,
          WHITE, 44);
      s.rect(sx + 12, sy + 40, cell - 24, 3, 1, 0xff393944);
      if (v > 0 && !p.ratingSource.equals("UNRATED"))
        s.rect(sx + 12, sy + 40, (cell - 24) * v / 99f, 3, 1, MINT);
    }
    if (trading) {
      txt("СТОИМОСТЬ", x + 24, y + height - 96, 11, MUTED, true);
      kit.headline(money(p.price), x + 25, y + height - 68, 32, UFGMenuKit.GREEN, width * .4f);
    }
    float by = y + height - 62, bw = (width - 72) / 3;
    if (p.owned || !trading)
      button("local.trainPlayer", "" + p.id, "ТРЕНИРОВАТЬ", x + width - 316, y + height - 108, 292,
          38, true);
    if (!trading) {
      button("local.squadClose", "", "ЗАКРЫТЬ", x + 24, by, width - 48, 44, false);
      return;
    }
    button("local.marketClose", "", "ЗАКРЫТЬ", x + 18, by, bw, 44, false);
    if (p.owned) {
      if (p.slot >= 0) {
        s.rect(x + 36 + bw, by, bw, 44, 4, 0x302fd27a);
        center("В ОСНОВЕ", x + 36 + bw + bw / 2, by + 29, 17, 0xffa4dfb1, true, bw - 20);
      } else
        button("market_starter", "" + p.id, "В ОСНОВУ", x + 36 + bw, by, bw, 44, true);
      button("market_sell", "" + p.id, "ПРОДАТЬ", x + 54 + bw * 2, by, bw, 44, false);
    } else if (p.canBuy)
      button("market_buy", "" + p.id, "КУПИТЬ ЗА " + money(p.price), x + 36 + bw, by, bw * 2 + 18,
          44, true);
  }
  private void difficultyChips(float x, float y, float width, float height) {
    String[] labels = {"Новичок", "Любитель", "Обычный", "Профи", "Топ"};
    float gap = 8, chipWidth = (width - gap * 4) / 5;
    for (int i = 0; i < 5; i++)
      chip("local.difficulty", "" + i, labels[i], x + i * (chipWidth + gap), y, chipWidth, height,
          Math.round(difficulty * 4) == i);
  }
  private void teams() {
    UFGMobileModel.Team a = model.team(home), b = model.team(away);
    if (step == 0) {
      float cw = (w - 56 - 10) / 2, top = 164, ch = h - top - 106;
      teamCard(a, 28, top, cw, ch, 0);
      teamCard(b, 38 + cw, top, cw, ch, 1);
      kit.leanShade(w / 2 - 24, top + ch * .5f - 60, 48, 120, 0xfff01f39, 0xffa80a1e, true);
      kit.headlineCenter("VS", w / 2, top + ch * .5f + 14, 42, WHITE, 60);
      button("local.next", "", "DAVOM ETISH", w - 370, h - 91, 342, 64, true);
    } else {
      box(28, 177, w - 56, 100, PANEL);
      crest(a, 48, 197, 59);
      crest(b, w - 107, 197, 59);
      fit(a == null ? "Uy jamoasi" : a.name, 131, 237, 23, WHITE, true, (w - 330) / 2);
      center("VS", w / 2, 237, 19, MINT, true, 50);
      fit(b == null ? "Raqib" : b.name, w / 2 + 43, 237, 23, WHITE, true, (w - 330) / 2);
      hit("local.pickAway", "", w / 2 + 25, 177, w / 2 - 53, 100);
      txt("UCHRASHUV VAQTI", 30, 300, 15, MUTED, true);
      float gap = 12, chipw = (w - 80) / 3;
      for (int i = 0; i < 3; i++)
        chip("local.minutes", "" + (5 + i * 5), (5 + i * 5) + " daqiqa", 28 + i * (chipw + gap),
            310, chipw, 42, minutes == 5 + i * 5);
      txt("СЛОЖНОСТЬ", 30, 370, 15, MUTED, true);
      difficultyChips(28, 380, w - 56, 42);
      // 2026.21.14 weather, chosen before kick-off. 2027.33: the time-of-day choice is gone -
      // every match is played in one tuned daylight look (the evening grade read as a cartoon).
      float third = (w - 56 - 24) / 3;
      txt("ПОГОДА", 30, 440, 15, MUTED, true);
      String[] weathers = {"Авто", "Ясно", "Дождь"};
      for (int i = 0; i < 3; i++)
        chip("local.weather", "" + i, weathers[i], 28 + i * (third + 12), 450, third, 40, weather == i);
      button("start", home + " " + away + " " + minutes + " " + difficulty + " " + weather + " " + lighting,
          "BOSHLASH", w - 410, h - 91, 382, 64, true);
    }
    if (!model.notice.isEmpty())
      fit(model.notice, 30, h - 115, 18, 0xffffb395, true, w - 60);
  }
  // 2026.21.15 club face-off card: league-coloured glow, large crest, change pill.
  private void teamCard(UFGMobileModel.Team team, float x, float y, float width, float height, int side) {
    boolean left = side == 0, down = (left ? "local.pickHome" : "local.pickAway").equals(pressedId);
    int hue = team == null ? UFGMenuKit.IRON : team.colour1 | 0xff000000;
    float a = kit.enter(side + 1), move = (1 - a) * (left ? -120 : 120);
    float[] xs = UFGMenuKit.cutX(x + move, width, height, !left, left), ys = UFGMenuKit.leanY(y, height);
    s.polygon(xs, ys, 0xf0141418);
    s.shade(xs, ys, left ? alpha(hue, .10f) : alpha(hue, .80f), left ? alpha(hue, .80f) : alpha(hue, .10f), false);
    s.shade(xs, ys, down ? 0x60ffffff : 0x20ffffff, 0xd008080b, true);
    float size = Math.min(170, height * .46f), cx = x + width / 2 + move, cy = y + height * .42f;
    kit.headline(left ? "ВАША КОМАНДА" : "СОПЕРНИК", left ? x + 22 + move : x + height * UFGMenuKit.LEAN / 2 + 30 + move, y + 38, 26,
        left ? MINT : 0xffd6d6de, width * .5f);
    kit.crestDisc(cx, cy, size * .60f, 0xb814141a);
    crest(team, cx - size * .44f, cy - size * .44f, size * .88f);
    kit.headlineCenter(UFGMenuKit.up(team == null ? "Клуб" : team.name), cx, y + height - 66, 46, WHITE, width - 90);
    String note = team == null ? "" : team.rating > 0 ? team.league + "  ·  рейтинг " + team.rating : team.league;
    center(note, cx, y + height - 42, 15, 0xffd6d6de, false, width - 90);
    center("Нажмите, чтобы сменить", cx, y + height - 18, 14, MINT, true, width - 90);
    hit(left ? "local.pickHome" : "local.pickAway", "", x, y, width, height);
  }

  private void chip(String id, String value, String label, float x, float y, float width,
      float height, boolean selected) {
    float d = height * UFGMenuKit.LEAN / 2, bx = x + d, bw = width - 2 * d;
    boolean down = id.equals(pressedId);
    if (selected)
      kit.leanShade(bx, y, bw, height, 0xffffffff, 0xffdcdce2, true);
    else
      kit.leanShade(bx, y, bw, height, down ? 0xff44444f : 0xf02b2b34, down ? 0xff33333d : 0xf01b1b22, true);
    if (selected)
      s.polygon(UFGMenuKit.leanX(bx, 5, height), UFGMenuKit.leanY(y, height), BLUE);
    float size = Math.min(26, height * .54f);
    kit.headlineCenter(UFGMenuKit.up(label), x + width / 2, y + height / 2 + size * .33f, size,
        selected ? BG : WHITE, bw - 18);
    hit(id, value, x, y, width, height);
  }
  private void scrollbar(float top, float bottom) {
    if (maxScroll <= 0)
      return;
    float visible = bottom - top, thumb = Math.max(35, visible * visible / (visible + maxScroll));
    s.rect(w - 16, top, 3, visible, 0, 0x26ffffff);
    s.rect(w - 16, top + (visible - thumb) * scroll / maxScroll, 3, thumb, 0, BLUE);
  }
  private void picker() {
    float top = 242, bottom = h - 24, cw = (w - 76) / 2;
    float lw = Math.min(300, w * .30f), sw = w - 56 - lw - 14;
    s.rect(28, 177, sw, 52, 3, 0xf0202027);
    s.rect(28, 227, sw, 2, 0, UFGMenuKit.RED);
    fit(filter.isEmpty() ? "Jamoa yoki liga bo'yicha qidirish" : filter, 70, 211, 18,
        filter.isEmpty() ? MUTED : WHITE, false, sw - 70);
    s.oval(42, 194, 16, 16, MINT, 2);
    s.line(56, 208, 62, 214, MINT, 2);
    hit("local.search", "", 28, 177, sw, 52);
    // League filter: with ~300 clubs a flat list is too long.
    String leagueName = "Все лиги";
    for (UFGMobileModel.Team t : model.teams)
      if (t.leagueID == pickerLeague && pickerLeague != 0) {
        leagueName = t.league;
        break;
      }
    float lx = 28 + sw + 14;
    float ld = 52 * UFGMenuKit.LEAN / 2;
    kit.leanShade(lx + ld, 177, lw - 2 * ld, 52, pickerLeague != 0 ? 0xfff01f39 : 0xf0303039,
        pickerLeague != 0 ? 0xffb80c22 : 0xf017171c, true);
    kit.headline(UFGMenuKit.up(leagueName), lx + 2 * ld + 14, 212, 27, WHITE, lw - 80);
    s.line(lx + lw - 34, 199, lx + lw - 27, 206, WHITE, 2);
    s.line(lx + lw - 27, 206, lx + lw - 20, 199, WHITE, 2);
    hit("local.leagueMenu", "", lx, 177, lw, 52);
    String query = filter.toLowerCase(Locale.ROOT);
    int count = 0;
    for (UFGMobileModel.Team t : model.teams)
      if (matches(t, query))
        count++;
    maxScroll = Math.max(0, ((count + 1) / 2) * 98 - (bottom - top));
    scroll = Math.max(0, Math.min(scroll, maxScroll));
    s.clip(28, top, w - 56, bottom - top);
    int i = 0;
    for (UFGMobileModel.Team team : model.teams) {
      if (!matches(team, query))
        continue;
      float x = 28 + (i % 2) * (cw + 20), y = top + (i / 2) * 98 - scroll;
      i++;
      if (y + 84 <= top || y >= bottom)
        continue; // Invisible teams never draw or decode their crests.
      boolean selected = (picking == 4          ? primaryTeam
                                 : picking == 3 ? model.clubID
                                 : picking == 1 ? home
                                                : away)
          == team.id;
      boolean down = "local.selectTeam".equals(pressedId) && pressedValue.equals("" + team.id);
      line(x, y, cw, 84, selected, down);
      if (!selected)
        s.rect(x, y, 5, 84, 0, team.colour1 | 0xff000000);
      crest(team, x + 18, y + 14, 56);
      float tx = cw - 114 - (team.rating > 0 ? 74 : 0);
      kit.headline(UFGMenuKit.up(team.name), x + 94, y + 43, 31, WHITE, tx);
      fit(team.league, x + 90, y + 66, 14, MUTED, false, tx);
      if (team.rating > 0) {
        int tier = team.rating >= 80 ? 0xffe0bf62 : team.rating >= 70 ? 0xffd9d9de : 0xffc58a55;
        kit.headlineRight("" + team.rating, x + cw - 22, y + 56, 42, tier, 64);
      }
      hit("local.selectTeam", "" + team.id, x, Math.max(top, y), cw,
          Math.min(bottom, y + 84) - Math.max(top, y));
    }
    s.unclip();
    scrollbar(top, bottom);
    if (count == 0)
      txt("Mos jamoa topilmadi. Qidiruvni o'zgartiring.", 32, 285, 20, MUTED, false);
    if (leagueMenu)
      leagueMenuOverlay();
  }
  /** League filter overlay: one tile per league with its club count. */
  private void leagueMenuOverlay() {
    hits.clear();
    s.rect(0, 0, w, h, 0, 0xd80c0c0e);
    List<int[]> leagues = new ArrayList<>();  // id, clubs
    List<String> names = new ArrayList<>();
    int total = 0;
    for (UFGMobileModel.Team t : model.teams) {
      if (picking == 5 && t.leagueID == NATIONS_LEAGUE)
        continue;
      total++;
      int found = -1;
      for (int i = 0; i < leagues.size(); i++)
        if (leagues.get(i)[0] == t.leagueID)
          found = i;
      if (found < 0) {
        leagues.add(new int[] {t.leagueID, 1});
        names.add(t.league == null ? "" : t.league);
      } else
        leagues.get(found)[1]++;
    }
    leagues.add(0, new int[] {0, total});
    names.add(0, "Все лиги");
    float pw = Math.min(w - 56, 1000), px = (w - pw) / 2, py = 60, ph = h - 90;
    s.gradient(px, py, pw, ph, 4, 0xff1d1d24, 0xff0d0d11, true);
    s.rect(px, py, pw, 5, 0, UFGMenuKit.RED);
    kit.headline("ВЫБОР ЛИГИ", px + 28, py + 52, 40, WHITE, pw - 120);
    s.circle(px + pw - 40, py + 36, 18, 0x20ffffff);
    s.line(px + pw - 47, py + 29, px + pw - 33, py + 43, WHITE, 2);
    s.line(px + pw - 33, py + 29, px + pw - 47, py + 43, WHITE, 2);
    hit("local.leagueMenu", "", px + pw - 64, py + 12, 50, 50);
    int cols = pw > 760 ? 3 : 2, rows = (leagues.size() + cols - 1) / cols;
    float gap = 10, gx = px + 24, gy = py + 70, tw = (pw - 48 - gap * (cols - 1)) / cols;
    float th = Math.max(40, Math.min(62, (ph - 90 - gap * (rows - 1)) / rows));
    for (int i = 0; i < leagues.size(); i++) {
      float x = gx + (i % cols) * (tw + gap), y = gy + (i / cols) * (th + gap);
      boolean on = leagues.get(i)[0] == pickerLeague;
      float d = th * UFGMenuKit.LEAN / 2;
      kit.leanShade(x + d, y, tw - 2 * d, th, on ? 0xfff01f39 : 0xff30303a, on ? 0xffb80c22 : 0xff1b1b21, true);
      kit.headline(UFGMenuKit.up(names.get(i)), x + 2 * d + 14, y + th / 2 + 8, 24, WHITE, tw - 4 * d - 66);
      kit.headlineRight("" + leagues.get(i)[1], x + tw - 2 * d - 14, y + th / 2 + 8, 22, on ? WHITE : MINT, 50);
      hit("local.pickerLeague", "" + leagues.get(i)[0], x, y, tw, th);
    }
  }
  private boolean matches(UFGMobileModel.Team t, String query) {
    if (picking != 0 && pickerLeague != 0 && t.leagueID != pickerLeague)
      return false;
    if (picking == 5 && t.leagueID == NATIONS_LEAGUE)
      return false;  // a career starts at a club, not a national team
    return query.isEmpty() || t.name.toLowerCase(Locale.ROOT).contains(query)
        || t.league.toLowerCase(Locale.ROOT).contains(query);
  }
  private void playerCard(UFGMobileModel.PlayerCard p, float x, float y, boolean target) {
    // Card tier like the big football games: gold 80+, silver 70-79, bronze below.
    int tierTop = p.rating >= 80 ? 0xff5a4a1c : p.rating >= 70 ? 0xff34343e : 0xff4a301c;
    int tierBottom = p.rating >= 80 ? 0xff16110a : p.rating >= 70 ? 0xff111114 : 0xff140c07;
    int tierEdge = p.rating >= 80 ? 0xffe0bf62 : p.rating >= 70 ? 0xffc9c9cc : 0xffc58a55;
    int edge = target ? MINT : p.blocked ? 0xff4c4c5a : tierEdge;
    if (p.blocked)
      s.rect(x, y, 76, 90, 4, 0xf3212127);
    else
      s.gradient(x, y, 76, 90, 4, tierTop, tierBottom, true);
    s.stroke(x, y, 76, 90, 4, edge, target ? 2 : 1.3f);
    s.line(x + 49, y + 4, x + 66, y + 25, p.blocked ? 0xff3d3d49 : 0xffa93242, 6);
    int silhouette = p.blocked ? 0xff4f4f5d : 0xffd9d9dc;
    if (p.avatar.isEmpty() || !s.image(p.avatar, x + 24, y + 25, 43, 36)) {
      s.circle(x + 45, y + 36, 9, silhouette);
      s.rect(x + 28, y + 47, 34, 13, 4, silhouette);
    }
    // Header and portrait occupy separate rectangles; face pixels never cover rating/role.
    s.rect(x + 3, y + 3, 70, 20, 4, 0x70141418);
    cardPosition(
        !target && p.slot >= 0 && p.slot < 11 && !p.slotRole.isEmpty() ? p.slotRole : p.role, x + 6,
        y + 17, 12, MINT, 40);
    kit.headlineRight(marketRating(p), x + 70, y + 21, 22, WHITE, 24);
    if (!p.clubLogo.isEmpty())
      s.image(p.clubLogo, x + 5, y + 44, 17, 17);
    String name = p.name.trim();
    int split = name.indexOf(' ');
    String first = split > 0 ? name.substring(0, split) : "",
           last = split > 0 ? name.substring(split + 1) : name;
    center(first, x + 38, y + 68, 9.5f, p.blocked ? MUTED : WHITE, false, 68);
    center(last, x + 38, y + 80, 10.5f, p.blocked ? MUTED : WHITE, true, 68);
    s.rect(x + 4, y + 86, 68, 3, 0, 0xff393944);
    s.rect(x + 4, y + 86, 68 * Math.max(0, Math.min(1, p.energy)), 3, 0,
        p.blocked ? 0xff4c4c5a : 0xff52d99b);
  }
  private void squad() {
    if (model.cards.isEmpty() || squadTab == 1 && !model.liveLineup) {
      squadList();
      return;
    }
    UFGMobileModel.Team team = model.team(model.clubID);
    float px = w * .275f, py = 80, pw = w * .465f, ph = h - 112;
    tacticalPitch(px, py, pw, ph);
    kit.headline("СОСТАВ", px, 50, 38, WHITE, pw);
    float side = w * .17f;
    float logoW = Math.min(side - 10, 150);
    if (!s.image(UFGMenuKit.LOGO, 28, 26, logoW, logoW * 129 / 477))
      s.display("UFG", 28, 60, 46, WHITE);
    wordmark(30, 26 + logoW * 129 / 477 + 26, 13);
    chip("local.squadTab", "0", "СОСТАВ", 28, 134, side, 56, true);
    chip("local.bench", "", "ЗАПАС", 28, 202, side, 56, benchOpen);
    chip(model.liveLineup ? "lineup_tactics" : "local.squadTab", model.liveLineup ? "" : "1",
        "ТАКТИКА", 28, 270, side, 56, false);
    if (!model.liveLineup)
      chip("local.primaryTeam", "", "СМЕНИТЬ КЛУБ", 28, 338, side, 56, false);
    button("local.back", "", "НАЗАД", 28, h - 78, side, 50, false);
    float rx = px + pw + 38, rw = w - rx - 28;
    float panelBottom = model.liveLineup ? h - 96 : h - 28;
    kit.sheet(rx, 80, rw, panelBottom - 80);
    s.rect(rx, 80, rw, 5, 0, team == null ? UFGMenuKit.RED : team.colour1 | 0xff000000);
    crest(team, rx + rw / 2 - 36, 124, 72);
    kit.headlineCenter(UFGMenuKit.up(team == null ? model.homeTitle : team.name), rx + rw / 2, 236, 30, WHITE, rw - 20);
    int sum = 0, starters = 0;
    for (UFGMobileModel.PlayerCard p : model.cards)
      if (p.slot < 11) {
        sum += p.rating;
        starters++;
      }
    float sy = 262;
    if (starters > 0) {
      center("СРЕДНИЙ РЕЙТИНГ", rx + rw / 2, sy, 11, MUTED, true, rw - 16);
      kit.headlineCenter("" + Math.round(sum / (float) starters), rx + rw / 2, sy + 48, 58, MINT, rw);
      sy += 78;
    }
    if (model.liveLineup) {
      center("ЗАМЕНЫ", rx + rw / 2, sy, 11, MUTED, true, rw - 16);
      center(model.substitutions + " / 5", rx + rw / 2, sy + 30, 22, WHITE, true, rw);
    }
    if (!model.notice.isEmpty())
      fit(model.notice, rx, 330, 13, 0xffffbd90, true, rw);
    if (model.liveLineup)
      button("lineup_resume", "", "НАЗАД", rx, h - 78, rw, 50, true);
    int activeCount = 0;
    for (UFGMobileModel.PlayerCard p : model.cards)
      if (p.slot < 11 && activeCount < cardX.length) {
        cardX[activeCount] = px + Math.max(0, Math.min(1, p.x)) * (pw - 76);
        cardY[activeCount] = py + Math.max(0, Math.min(1, p.y)) * (ph - 90);
        activeCount++;
      }
    for (int pass = 0; pass < 12; pass++)
      for (int i = 0; i < activeCount; i++)
        for (int j = 0; j < i; j++) {
          float dx = cardX[i] - cardX[j], dy = cardY[i] - cardY[j];
          if (Math.abs(dx) < 82 && Math.abs(dy) < 94) {
            if (Math.abs(dx) / 82 > Math.abs(dy) / 94) {
              float shift = (82 - Math.abs(dx)) * .51f * (dx >= 0 ? 1 : -1);
              cardX[i] += shift;
              cardX[j] -= shift;
            } else {
              float shift = (94 - Math.abs(dy)) * .51f * (dy >= 0 ? 1 : -1);
              cardY[i] += shift;
              cardY[j] -= shift;
            }
            cardX[i] = Math.max(px, Math.min(px + pw - 76, cardX[i]));
            cardX[j] = Math.max(px, Math.min(px + pw - 76, cardX[j]));
            cardY[i] = Math.max(py, Math.min(py + ph - 90, cardY[i]));
            cardY[j] = Math.max(py, Math.min(py + ph - 90, cardY[j]));
          }
        }
    int activeSlot = 0;
    for (UFGMobileModel.PlayerCard p : model.cards)
      if (p.slot < 11) {
        float x = cardX[activeSlot], y = cardY[activeSlot++];
        playerCard(p, x, y, false);
        if (!p.blocked)
          hit("player:" + p.id, "", x - 2, y - 2, 80, 94);
      }
    if (benchOpen) {
      float bx = 18, bw = px - 42, top = 128, bottom = h - 96;
      s.gradient(bx, 88, bw, h - 174, 4, 0xff26262e, 0xff101014, true);
      s.rect(bx, 88, bw, 4, 0, UFGMenuKit.RED);
      kit.headline("ЗАПАС", bx + 14, 118, 28, WHITE, bw - 60);
      s.line(bx + bw - 29, 103, bx + bw - 17, 115, WHITE, 2.4f);
      s.line(bx + bw - 17, 103, bx + bw - 29, 115, WHITE, 2.4f);
      hit("local.bench", "", bx + bw - 42, 89, 40, 34);
      int bench = 0;
      for (UFGMobileModel.PlayerCard p : model.cards)
        if (p.slot >= 11)
          bench++;
      maxScroll = Math.max(0, ((bench + 1) / 2) * 100 - (bottom - top));
      scroll = Math.max(0, Math.min(scroll, maxScroll));
      int slot = 0;
      s.clip(bx, top, bw, bottom - top);
      for (UFGMobileModel.PlayerCard p : model.cards)
        if (p.slot >= 11) {
          float x = bx + (slot % 2) * (bw / 2) + (bw / 2 - 76) / 2,
                y = top + (slot / 2) * 100 - scroll;
          slot++;
          if (y + 90 <= top || y >= bottom)
            continue;
          playerCard(p, x, y, false);
          if (!p.blocked)
            hit("player:" + p.id, "", x, Math.max(top, y), 76,
                Math.min(bottom, y + 90) - Math.max(top, y));
        }
      s.unclip();
    }
    if (!draggingId.isEmpty())
      for (UFGMobileModel.PlayerCard p : model.cards)
        if (draggingId.equals("player:" + p.id))
          playerCard(p, dragX - 38, dragY - 45, true);
    if (squadSelection > 0)
      for (UFGMobileModel.PlayerCard p : model.cards)
        if (p.id == squadSelection) {
          playerDetails(p, false);
          break;
        }
  }
  /** Broadcast-style vertical pitch: mown stripes, chalk lines, goals and a soft vignette. */
  private void tacticalPitch(float px, float py, float pw, float ph) {
    s.rect(px - 12, py - 24, pw + 24, ph + 38, 4, 0xea07150f);
    s.gradient(px, py, pw, ph, 4, 0xff22633c, 0xff134027, true);
    int stripes = 12;
    for (int i = 0; i < stripes; i += 2)
      s.rect(px, py + i * ph / stripes, pw, ph / stripes, 0, 0x12ffffff);
    s.gradient(px, py, pw, ph * .22f, 4, 0x50000000, 0x00000000, true);
    s.gradient(px, py + ph * .78f, pw, ph * .22f, 4, 0x00000000, 0x50000000, true);
    int line = 0xa0ffffff;
    float m = 8, l = px + m, t = py + m, r = px + pw - m, b = py + ph - m, cx = px + pw / 2;
    s.stroke(l, t, r - l, b - t, 2, line, 1.6f);
    s.line(l, py + ph / 2, r, py + ph / 2, line, 1.6f);
    float cr = Math.min(pw, ph) * .12f;
    s.oval(cx - cr, py + ph / 2 - cr, cr * 2, cr * 2, line, 1.6f);
    s.circle(cx, py + ph / 2, 3, line);
    float bw = pw * .56f, bh = ph * .15f, gw = pw * .26f, gh = ph * .055f;
    s.stroke(cx - bw / 2, t, bw, bh, 0, line, 1.6f);
    s.stroke(cx - gw / 2, t, gw, gh, 0, line, 1.6f);
    s.stroke(cx - bw / 2, b - bh, bw, bh, 0, line, 1.6f);
    s.stroke(cx - gw / 2, b - gh, gw, gh, 0, line, 1.6f);
    s.circle(cx, t + bh * .72f, 2.5f, line);
    s.circle(cx, b - bh * .72f, 2.5f, line);
    s.rect(cx - pw * .07f, t - 6, pw * .14f, 6, 1, 0xd0ffffff);
    s.rect(cx - pw * .07f, b, pw * .14f, 6, 1, 0xd0ffffff);
  }
  private void squadList() {
    UFGMobileModel.Team team = model.team(model.clubID);
    crest(team, 41, 176, 58);
    fit(team == null ? "КЛУБ" : team.name, 116, 214, 24, WHITE, true, w - 420);
    if (!model.liveLineup)
      button("local.primaryTeam", "", "СМЕНИТЬ КЛУБ", w - 258, 180, 230, 50, false);
    float cw = (w - 76) / 2;
    chip("local.squadTab", "0", "СОСТАВ", 28, 252, cw, 56, squadTab == 0);
    chip("local.squadTab", "1", "ТАКТИКА", 48 + cw, 252, cw, 56, squadTab == 1);
    int count = squadTab == 0 ? model.roster.size() : model.tactics.size();
    float top = 326, bottom = h - 24;
    maxScroll = Math.max(0, ((count + 1) / 2) * 78 - (bottom - top));
    scroll = Math.max(0, Math.min(scroll, maxScroll));
    s.clip(28, top, w - 56, bottom - top);
    for (int i = 0; i < count; i++) {
      float x = 28 + (i % 2) * (cw + 20), y = top + (i / 2) * 78 - scroll;
      if (y + 66 <= top || y >= bottom)
        continue;
      s.gradient(x, y, cw, 66, 4, 0xf2292931, 0xf216161a, true);
      s.stroke(x, y, cw, 66, 4, 0x2cffffff, 1f);
      if (squadTab == 0) {
        String[] player = model.roster.get(i);
        s.circle(x + 30, y + 33, 18, 0x26ffc642);
        center("" + (i + 1), x + 30, y + 39, 15, MINT, true, 30);
        fit(player[0], x + 58, y + 29, 18, WHITE, true, cw - 76);
        fit(roleName(player[1]), x + 58, y + 51, 13, MUTED, false, cw - 76);
      } else {
        UFGMobileModel.Item tactic = model.tactics.get(i);
        int pct = Math.round(Math.max(0f, Math.min(1f, tactic.value)) * 100f);
        int tCol = toneFor(pct);
        fit(tacticName(tactic.id), x + 18, y + 28, 16, WHITE, true, cw - 84);
        String pv = pct + "%";
        txt(pv, x + cw - 18 - s.measure(pv, 15, true), y + 28, 15, tCol, true);
        s.rect(x + 18, y + 44, cw - 36, 7, 3.5f, 0x30ffffff);
        s.rect(x + 18, y + 44, (cw - 36) * (pct / 100f), 7, 3.5f, tCol);
      }
    }
    s.unclip();
    scrollbar(top, bottom);
  }
  private String roleName(String role) {
    return UFGPositions.fullLabel(role);
  }
  private String tacticName(String id) {
    switch (id) {
      case "position_offense_depth_factor":
        return "Hujum chuqurligi";
      case "position_defense_depth_factor":
        return "Himoya chuqurligi";
      case "position_offense_width_factor":
        return "Hujum kengligi";
      case "position_defense_width_factor":
        return "Himoya kengligi";
      case "position_offense_midfieldfocus":
        return "Yarim himoyaning hujumga qo'shilishi";
      case "position_defense_midfieldfocus":
        return "Yarim himoyaning oldinda qolishi";
      case "position_offense_sidefocus_strength":
        return "Oldinga harakat";
      case "position_defense_sidefocus_strength":
        return "Ortga qaytish";
      case "position_offense_microfocus_strength":
        return "Hujumda to'p atrofida zichlik";
      case "position_defense_microfocus_strength":
        return "Himoyada to'p atrofida zichlik";
      case "dribble_offensiveness":
        return "Hujumkor dribling";
      case "dribble_centermagnet":
        return "Markaz orqali dribling";
      case "counter_attack":
        return "Qarshi hujum";
      case "support_distance":
        return "Yordam masofasi";
      case "team_pressure":
        return "Hududiy bosim";
      default:
        return "Jamoa uslubi";
    }
  }
  private void loading() {
    s.photo("media/ui/menu_stadium.jpg", new float[] {0, w, w, 0}, new float[] {0, 0, h, h}, 1.06f, .5f, .4f);
    s.gradient(0, 0, w, h, 0, 0x90060608, 0xf4060608, true);
    float lw = 170;
    s.image(UFGMenuKit.LOGO, 28, 22, lw, lw * 129 / 477);
    float cx = w / 2, sy = h - 104;
    if (!model.homeTitle.isEmpty())
      matchCard(1, 0, h * .24f, false);
    s.stroke(cx - 22, sy - 22, 44, 44, 4, 0x40ffffff, 3);
    float angle = (timeMs % 1200) * .3f;
    s.arcFrom(cx, sy, 22, angle - 90, 92, LIME, 4);
    kit.headlineCenter("ЗАГРУЗКА", cx, h - 44, 24, WHITE, w - 90);
  }
  /** TV-style match card: slanted team-colour panels meeting at a VS ring. */
  private void matchCard(float a, float slide, float py, boolean sweep) {
    // 2027.55: two leaning halves in the kit colours, the names as headlines, a red cut between.
    float ph = Math.min(216, h * .38f), d = ph * UFGMenuKit.LEAN / 2, mid = w / 2;
    for (int side = 0; side < 2; side++) {
      boolean home = side == 0;
      int colour = (home ? model.homeColor : model.awayColor) | 0xff000000;
      float move = home ? -slide : slide;
      float[] xs = home ? new float[] {-20 + move, mid + d + move, mid - d + move, -20 + move}
                        : new float[] {mid + d + move, w + 20 + move, w + 20 + move, mid - d + move};
      float[] ys = {py, py, py + ph, py + ph};
      s.polygon(xs, ys, alpha(0x0b0b0e, .94f * a));
      s.shade(xs, ys, alpha(home ? 0x0b0b0e : colour, home ? 0 : .92f * a), alpha(home ? colour : 0x0b0b0e, home ? .92f * a : 0), false);
      s.shade(xs, ys, alpha(0xffffff, .12f * a), alpha(0x000000, .42f * a), true);
      float size = ph * .62f, kx = home ? mid - 74 - size + move : mid + 74 + move, ky = py + (ph - size) / 2;
      crest(matchTeam(home), kx, ky, size);
      String name = UFGMenuKit.up(home ? model.homeTitle : model.awayTitle);
      float edge = home ? kx - 26 : kx + size + 26, room = home ? edge - 34 : w - 34 - edge;
      if (home)
        kit.headlineRight(name, edge, py + ph / 2 + 17, 52, alpha(0xffffff, a), room);
      else
        kit.headline(name, edge, py + ph / 2 + 17, 52, alpha(0xffffff, a), room);
      s.polygon(new float[] {xs[0], xs[1], xs[1] - 4 * UFGMenuKit.LEAN, xs[0]}, new float[] {py, py, py + 4, py + 4},
          alpha(0xffffff, .5f * a));
    }
    if (sweep && a > 0 && a < 1) {
      float sx = -160 + (w + 320) * a;
      kit.lean(sx, py, 70, ph, 0x2affffff);
    }
    float cut = 54 * a;
    kit.leanShade(mid - cut / 2, py - 12, cut, ph + 24, alpha(0xf6203a, a), alpha(0xa80a1e, a), true);
    if (a > .4f)
      kit.headlineCenter("VS", mid, py + ph / 2 + 14, 40, alpha(0xffffff, a), 60);
  }
  private void backdrop() {
    s.rect(0, 0, w, h, 0, 0xff18181c);
    s.circle(w * .92f, h * .05f, h * .8f, 0xff2d2d35);
    s.circle(w * .05f, h * .95f, h * .56f, 0xff23232a);
    for (int i = 0; i < 5; i++)
      s.line(w * (.45f + i * .13f), h * .72f, w * (.12f + i * .28f), h, 0x18ffc642, 1);
    s.line(0, h * .72f, w, h * .72f, 0x45a1a1a4, 1);
    s.stroke(w * .35f, h * .79f, w * .30f, h * .13f, h * .065f, 0x30a1a1a4, 1);
  }
  // --- the trailer ------------------------------------------------------------------------------
  /** The question before the trailer: watch it or keep it as a video. */
  boolean trailerAsk;
  private void trailerQuestion() {
    hits.clear();
    s.rect(0, 0, w, h, 0, 0xc4060608);
    final float dw = Math.min(w * .72f, 720), dh = 356, dx = (w - dw) / 2, dy = Math.max(10, (h - dh) / 2);
    s.gradient(dx, dy, dw, dh, 6, 0xff1d1d24, 0xff0d0d11, true);
    s.rect(dx, dy, dw, 5, 0, UFGMenuKit.RED);
    kit.headline("ТРЕЙЛЕР", dx + 34, dy + 62, 44, WHITE, dw - 68);
    txt("Узбекистан — Испания. 1 минута 10 секунд, 60 кадров в секунду, со звуком", dx + 36, dy + 92, 15, MUTED, false);
    String[][] options = {{"watch", "СМОТРЕТЬ", "На весь экран"}, {"save", "СОХРАНИТЬ В ГАЛЕРЕЮ", "Готовое видео, сразу"}};
    for (int i = 0; i < options.length; i++) {
      final float y = dy + 112 + i * 76, rh = 68, d = rh * UFGMenuKit.LEAN / 2, x = dx + 30 + d, bw = dw - 60 - 2 * d;
      final boolean down = "local.trailer".equals(pressedId) && options[i][0].equals(pressedValue);
      if (i == 0)
        kit.leanShade(x, y, bw, rh, down ? 0xffff4257 : 0xfff01f39, down ? 0xffc8102a : 0xffb80c22, true);
      else
        kit.lean(x, y, bw, rh, down ? 0xff45454f : 0xff26262e);
      kit.headline(options[i][1], x + 28, y + rh / 2 + 11, 31, WHITE, bw * .64f);
      txt(options[i][2], x + bw - 26 - s.measure(options[i][2], 15, false), y + rh / 2 + 5, 15,
          i == 0 ? 0xffffdfe2 : MUTED, false);
      hit("local.trailer", options[i][0], dx + 30, y, dw - 60, rh);
    }
    navButton("local.trailer", "Отмена", dx + 30, dy + dh - 72, dw - 60, 50, false);
  }
  /** 2027.56 black (0..1) over the whole view at the end of the presentation: the picture goes,
   *  the teams take their places behind it, it opens again. UFGMobileView draws it. */
  float introBlack(UFGMobileModel m) {
    if (!"playing".equals(m.kind) || !m.introRunning() || m.trainingDrill)
      return 0;
    float since = m.snapshotTime == 0 ? 0 : Math.max(0, Math.min(400, timeMs - m.snapshotTime));
    // black opens at the start; a slow phone may show the first frames late
    float open = 1 - UFGIntroState.smooth((m.actualMs + since - 150) / 1000f);
    if (m.introOut < 0)
      return Math.max(open, UFGIntroState.smooth((m.actualMs + since - m.introPlan[6]) / UFGMobileModel.INTRO_FADE));
    float out = m.introOut + since;
    return Math.min(UFGIntroState.smooth(out / UFGMobileModel.INTRO_FADE),
        1 - UFGIntroState.smooth((out - UFGMobileModel.INTRO_FADE - UFGMobileModel.INTRO_BLACK)
                / UFGMobileModel.INTRO_OPEN));
  }
  private void presentation() {
    final float ms = Math.min(model.introMs,
        model.actualMs + (model.snapshotTime == 0 ? 0 : Math.max(0, timeMs - model.snapshotTime)));
    final int[] plan = model.introPlan;
    // 2027.56: the match card is short and lies over the flight above the empty ground; then the
    // supporters, the banner of an important match, the star of each team, the two line-ups.
    float card = UFGIntroState.smooth((ms - plan[0]) / 500f) * UFGIntroState.smooth((plan[1] - ms) / 450f);
    if (card > 0)
      matchCard(card, (1 - card) * w * .22f, h * .27f, ms < (plan[0] + plan[1]) / 2f);
    // Nothing lies over the banner but a small caption with the stage.
    float banner = plan[3] > plan[2]
        ? UFGIntroState.smooth((ms - plan[2] - 700) / 900f) * UFGIntroState.smooth((plan[3] - ms) / 700f)
        : 0;
    stageCaption(Math.max(card, banner), banner > 0 ? h - 92 : h * .27f - 62);
    if (ms >= plan[3] && ms < plan[4] && model.heroLength > 0)
      heroCaption((ms - plan[3]) % model.heroLength, model.heroLength);
    int side = ms < plan[5] ? 0 : 1;
    float start = plan[4 + side], end = plan[5 + side];
    float slate = UFGIntroState.smooth((ms - start - 60) / 450f)
        * (side == 1 ? 1 : UFGIntroState.smooth((end - ms) / 350f));
    if (slate > 0)
      introLineup(side, slate, ms - start);
    if (model.introOut >= 0)
      return;  // skipped: going to the match
    skipMark(w - 184, 38, "ПРОПУСТИТЬ");
    hit("presentation_skip", "", w - 200, 36, 172, 44);
  }
  /** 2027.57 a sent-off player leaves the pitch: no score and no buttons, one quiet caption. */
  private void sentOff() {
    float ms = model.sentOffMs + (model.snapshotTime == 0 ? 0 : Math.max(0, Math.min(400, timeMs - model.snapshotTime)));
    float a = UFGIntroState.smooth((ms - 3700) / 500f) * UFGIntroState.smooth((7000 - ms) / 450f);
    if (a > .01f && !model.sentOffName.isEmpty()) {
      float x = 44 - (1 - a) * 60, y = h - 118;
      String name = trim(UFGMenuKit.up(model.sentOffName), 44, true, w * .5f);
      float width = Math.max(250, s.displayWidth(name, 44) + 112);
      kit.leanShade(x, y, width, 74, alpha(0x222229, .92f * a), alpha(0x0a0a0d, .92f * a), true);
      s.rect(x + 26, y + 15, 30, 43, 5, alpha(0xffe11c38, a));  // the card
      kit.headline(name, x + 76, y + 42, 38, alpha(0xffffff, a), width - 96);
      fit("удалён с поля", x + 74, y + 62, 15, alpha(0xc9c9d2, a), false, width - 96);
    }
    if (ms > 1000 && ms < 9400)
      hit("sentoff_skip", "", 0, 0, w, h);  // a tap anywhere: back to the match
  }
  /** 2027.54: "ФИНАЛ", "1/4 ФИНАЛА" ... in gold, over the match card and under the banner. */
  private void stageCaption(float a, float y) {
    String title = UFGMobileModel.importanceTitle(model.matchImportance);
    if (a <= 0 || title.isEmpty())
      return;
    float tw = s.displayWidth(title, 40), bw = tw + 76, x = (w - bw) / 2;
    kit.leanShade(x, y - 6, bw, 54, alpha(0x1a1a20, .94f * a), alpha(0x08080b, .94f * a), true);
    kit.lean(x, y - 6, 7, 54, alpha(0xffc642, a));
    kit.lean(x + bw - 7, y - 6, 7, 54, alpha(0xffc642, a));
    s.display(title, x + 38, y + 36, 40, alpha(0xffe2a8, a));
  }
  /** Name of the player shown in close-up before the line-ups. */
  private void heroCaption(float in, float length) {
    float a = UFGIntroState.smooth((in - 250) / 450f) * UFGIntroState.smooth((length - 80 - in) / 350f);
    if (a <= 0 || model.heroId == 0)
      return;
    boolean home = model.heroSide == 0;
    UFGMobileModel.PlayerCard hero = null;
    for (UFGMobileModel.PlayerCard p : home ? model.introHome : model.introAway)
      if (p.id == model.heroId)
        hero = p;
    if (hero == null)
      return;
    float width = Math.min(520, w * .5f), hh = 92, x = 40 - (1 - a) * 120, y = h - hh - 44;
    int colour = (home ? model.homeColor : model.awayColor) | 0xff000000;
    kit.leanShade(x, y, width, hh, alpha(0x222229, .95f * a), alpha(0x0a0a0d, .95f * a), true);
    kit.lean(x, y, 9, hh, alpha(colour, a));
    s.pushLayer(x + width / 2, y + hh / 2, 1, 0, a);
    crest(matchTeam(home), x + 28, y + 16, 60);
    s.popLayer();
    kit.headline(UFGMenuKit.up(hero.name), x + 108, y + 52, 46, alpha(0xffffff, a), width - 200);
    String role = UFGPositions.shortLabel(hero.slotRole.isEmpty() ? hero.role : hero.slotRole);
    fit(role + "  ·  " + (home ? model.homeTitle : model.awayTitle), x + 102, y + 76, 16, alpha(0xd6d6de, a), false, width - 200);
    String rating = marketRating(hero);
    kit.headlineRight(rating, x + width - 24, y + 62, 48, alpha(0xffc642, a), 76);
  }
  private static float ease(float t) {
    t = Math.max(0, Math.min(1, t));
    return t * t * (3 - 2 * t);
  }
  private static boolean light(int color) {
    int r = (color >> 16) & 255, g = (color >> 8) & 255, b = color & 255;
    return r * .299f + g * .587f + b * .114f > 165;
  }
  /** Formation from the card positions (y = 0 attack .. 1 own goal), e.g. "4-3-3". */
  static String formation(List<UFGMobileModel.PlayerCard> cards) {
    List<Float> ys = new ArrayList<>();
    int n = Math.min(11, cards.size()), keeper = 0;
    for (int i = 1; i < n; i++)
      if (cards.get(i).y > cards.get(keeper).y)
        keeper = i;
    for (int i = 0; i < n; i++)
      if (i != keeper)
        ys.add(cards.get(i).y);
    if (ys.size() != 10)
      return "";
    java.util.Collections.sort(ys, java.util.Collections.reverseOrder());
    // 2026.21.6: lines by merging the closest neighbours until at most four remain (and three
    // when the last split is shallow). Gap thresholds alone produced five-line strings such as
    // 4-1-1-2-3 from slightly staggered midfielders.
    List<float[]> lines = new ArrayList<>(); // {count, top y, bottom y}
    for (float y : ys) lines.add(new float[] {1, y, y});
    while (lines.size() > 3) {
      int best = 0;
      float gap = Float.MAX_VALUE;
      for (int i = 0; i + 1 < lines.size(); i++) {
        float g = lines.get(i)[2] - lines.get(i + 1)[1];
        if (g < gap) {
          gap = g;
          best = i;
        }
      }
      if (lines.size() == 4 && gap > .10f)
        break;
      float[] a = lines.get(best), b = lines.remove(best + 1);
      a[0] += b[0];
      a[2] = b[2];
    }
    StringBuilder out = new StringBuilder();
    for (float[] line : lines) {
      if (out.length() > 0)
        out.append('-');
      out.append((int) line[0]);
    }
    return out.toString();
  }
  private void introLineup(int side, float reveal, float elapsed) {
    // 2026.21.4 broadcast line-up: team column with formation and the XI as a list, next to a
    // tactical pitch (mown stripes, full markings) with team-colour tokens. Rows and tokens
    // arrive one after another. The corner camera keeps moving behind the translucent slate.
    List<UFGMobileModel.PlayerCard> cards = side == 0 ? model.introHome : model.introAway;
    int colour = (side == 0 ? model.homeColor : model.awayColor) | 0xff000000;
    int onColour = light(colour) ? 0xff141418 : WHITE;
    float a = reveal;
    float pw = Math.min(w * .88f, 1080), ph = h - 104, px = (w - pw) / 2,
          py = 70 + (1 - reveal) * 24;
    s.rect(px - 1, py - 1, pw + 2, ph + 2, 4, alpha(0xffffff, .14f * a));
    s.rect(px, py, pw, ph, 4, alpha(0x08080b, .90f * a));
    float iw = Math.min(340, pw * .36f);
    s.gradient(px, py, iw, ph, 4, alpha(colour, (light(colour) ? .22f : .50f) * a), alpha(colour, 0),
        false);
    s.gradient(px, py, iw, 150, 0, alpha(0xffffff, .08f * a), alpha(0xffffff, 0), true);
    s.rect(px, py, pw, 4, 0, alpha(colour, a));
    crest(matchTeam(side == 0), px + 20, py + 20, 60);
    kit.headline(UFGMenuKit.up(side == 0 ? model.homeTitle : model.awayTitle), px + 98, py + 54, 38, WHITE, iw - 108);
    fit("Стартовый состав", px + 95, py + 75, 14, MINT, true, iw - 108);
    int n = Math.min(11, cards.size());
    String shape = formation(cards);
    if (!shape.isEmpty()) {
      s.display(shape, px + 22, py + 138, 46, WHITE);
    }
    Integer[] order = new Integer[n];
    for (int i = 0; i < n; i++) order[i] = i;
    java.util.Arrays.sort(order, (l, r) -> Float.compare(cards.get(r).y, cards.get(l).y));
    float listTop = py + 158, rowH = Math.min(30, (ph - 172) / Math.max(1, n));
    for (int k = 0; k < n; k++) {
      UFGMobileModel.PlayerCard p = cards.get(order[k]);
      float t = ease((elapsed - 150 - 55 * k) / 260f) * a, y = listTop + k * rowH;
      if (t <= 0)
        continue;
      float x = px + 18 + (1 - t) * 30;
      s.rect(x, y + 3, 40, rowH - 6, 3, alpha(colour, .92f * t));
      String role = UFGPositions.shortLabel(
          p.slot >= 0 && p.slot < 11 && !p.slotRole.isEmpty() ? p.slotRole : p.role);
      center(role, x + 20, y + rowH / 2 + 5, 12, alpha(onColour, t), true, 36);
      fit(p.name, x + 50, y + rowH / 2 + 6, 15, alpha(0xffffff, t), false, iw - 120);
      String rating = marketRating(p);
      txt(rating, px + iw - 22 - s.measure(rating, 15, true), y + rowH / 2 + 6, 15, alpha(MINT, t),
          true);
      s.line(px + 18, y + rowH, px + iw - 18, y + rowH, alpha(0xffffff, .06f * t), 1);
    }

    float fx = px + iw + 18, fy = py + 16, fw = pw - iw - 34, fh = ph - 32;
    int stripes = 12;
    for (int i = 0; i < stripes; i++)
      s.rect(fx, fy + fh * i / stripes, fw, fh / stripes + .5f, 0,
          alpha(i % 2 == 0 ? 0x1d6b3b : 0x237a45, .95f * a));
    s.gradient(fx, fy, fw, fh * .35f, 0, alpha(0x000000, .28f * a), alpha(0x000000, 0), true);
    s.gradient(fx, fy + fh * .7f, fw, fh * .3f, 0, alpha(0x000000, 0), alpha(0x000000, .22f * a),
        true);
    int line = alpha(0xffffff, .62f * a);
    float m = 12, lx = fx + m, ly = fy + m, lw = fw - 2 * m, lh = fh - 2 * m;
    s.stroke(lx, ly, lw, lh, 0, line, 1.6f);
    s.line(lx, ly + lh / 2, lx + lw, ly + lh / 2, line, 1.6f);
    float cr = Math.min(lw, lh) * .13f;
    s.oval(lx + lw / 2 - cr, ly + lh / 2 - cr, cr * 2, cr * 2, line, 1.6f);
    s.circle(lx + lw / 2, ly + lh / 2, 2.5f, line);
    for (int end = 0; end < 2; end++) {
      float bw = lw * .46f, bh = lh * .16f, gw = lw * .22f, gh = lh * .06f;
      float by = end == 0 ? ly : ly + lh - bh, gy = end == 0 ? ly : ly + lh - gh;
      s.stroke(lx + (lw - bw) / 2, by, bw, bh, 0, line, 1.6f);
      s.stroke(lx + (lw - gw) / 2, gy, gw, gh, 0, line, 1.6f);
      s.circle(lx + lw / 2, end == 0 ? ly + lh * .11f : ly + lh * .89f, 2.2f, line);
      s.rect(lx + lw / 2 - lw * .06f, end == 0 ? ly - 5 : ly + lh, lw * .12f, 5, 0,
          alpha(0xffffff, .35f * a));
    }
    float tokenR = Math.min(17, lh / 26);
    for (int i = 0; i < n; i++) {
      UFGMobileModel.PlayerCard p = cards.get(i);
      cardX[i] = lx + 30 + Math.max(0, Math.min(1, p.x)) * (lw - 60);
      cardY[i] = ly + tokenR + 4 + Math.max(0, Math.min(1, p.y)) * (lh - tokenR * 2 - 30);
    }
    for (int pass = 0; pass < 30; pass++)
      for (int i = 0; i < n; i++)
        for (int j = 0; j < i; j++) {
          float dx = cardX[i] - cardX[j], dy = cardY[i] - cardY[j], gx = 92, gy = tokenR * 2 + 24;
          if (Math.abs(dx) < gx && Math.abs(dy) < gy) {
            float shift = (gx - Math.abs(dx)) * .51f * (dx >= 0 ? 1 : -1);
            cardX[i] = Math.max(lx + 30, Math.min(lx + lw - 30, cardX[i] + shift));
            cardX[j] = Math.max(lx + 30, Math.min(lx + lw - 30, cardX[j] - shift));
          }
        }
    for (int k = 0; k < n; k++) {
      int i = order[k];
      UFGMobileModel.PlayerCard p = cards.get(i);
      float t = ease((elapsed - 250 - 55 * k) / 300f) * a;
      if (t <= 0)
        continue;
      float r = tokenR * (.6f + .4f * t), x = cardX[i], y = cardY[i];
      s.circle(x + 1.5f, y + 2.5f, r + 2, alpha(0x000000, .40f * t));
      s.circle(x, y, r + 2, alpha(light(colour) ? 0x101014 : 0xffffff, .95f * t));
      s.circle(x, y, r, alpha(colour, t));
      String role = UFGPositions.shortLabel(
          p.slot >= 0 && p.slot < 11 && !p.slotRole.isEmpty() ? p.slotRole : p.role);
      center(role, x, y + 4.5f, 11.5f, alpha(onColour, t), true, r * 2);
      String name = p.name.trim();
      int split = name.lastIndexOf(' ');
      String last = split > 0 ? name.substring(split + 1) : name;
      center(last, x + 1, y + r + 17, 13, alpha(0x000000, .75f * t), true, 96);
      center(last, x, y + r + 16, 13, alpha(0xffffff, t), true, 96);
    }
  }

  private boolean settingsMenu() {
    return model.settings;
  }
  static String localNote(String note) {
    return UFGRussian.text(note);
  }
  private void menu() {
    if (settingsMenu() && model.items.stream().allMatch(i -> "button".equals(i.type) || i.type == null
        || i.type.isEmpty())) {
      settingsHub();
      return;
    }
    float top = 174, bottom = h - 27;
    int row = 0;
    List<String> notes = new ArrayList<>();
    for (String note : model.notes)
      if (note.trim().length() > 2 && !note.equals(model.title))
        notes.addAll(wrap(localNote(note), 16, w * .32f));
    float width = notes.isEmpty() ? w - 56 : w * .59f - 28;
    int rows = model.items.size() + (settingsMenu() ? 3 : 0) + (model.showAbout ? 2 : 0)
        + ("pause".equals(model.kind) ? 1 : 0);
    if (model.roomActive && "pause".equals(model.kind))
      rows = 1;
    maxScroll = Math.max(0, Math.max(rows * 68, notes.size() * 26 + 34) - (bottom - top));
    scroll = Math.max(0, Math.min(scroll, maxScroll));
    s.clip(28, top, width, bottom - top);
    if ("pause".equals(model.kind)) {
      for (UFGMobileModel.Item item : model.items)
        if (item.id.equals("button_resume"))
          menuCard("item:" + item.id, "ПРОДОЛЖИТЬ", "", item.enabled, row++, top, width);
      if (!model.roomActive)
        menuCard("match_squad", "СОСТАВ", "", true, row++, top, width);
    }
    if (settingsMenu()) {
      menuCard(
          "local.graphics", "ГРАФИКА", fps + " FPS / " + qualityName(), true, row++, top, width);
      menuCard("local.help", "УПРАВЛЕНИЕ", "", true, row++, top, width);
    }
    for (UFGMobileModel.Item item : model.items) {
      if ("pause".equals(model.kind) && item.id.equals("button_resume"))
        continue;
      if (model.roomActive)
        continue;
      String value = "";
      if ("edit".equals(item.type))
        value = item.text;
      else if ("choice".equals(item.type)) {
        value = item.selected;
        for (String[] option : item.options)
          if (option[0].equals(value)) {
            value = option[1];
            break;
          }
      } else if ("slider".equals(item.type))
        value = Math.round(item.value * 100) + "%";
      menuCard("item:" + item.id, mobileLabel(item.id, item.label), value, item.enabled, row, top,
          width);
      if ("slider".equals(item.type)) {
        float y = top + row * 68 - scroll;
        if (y + 64 > top && y < bottom) {
          s.rect(50, y + 53, width - 66, 3, 0, SOFT);
          s.rect(50, y + 53, (width - 66) * Math.max(0, Math.min(1, item.value)), 3, 0, MINT);
        }
      }
      row++;
    }
    if (model.showAbout) {
      menuCard("credits", "O'yin haqida", "", true, row++, top, width);
      menuCard("quit", "Chiqish", "", true, row++, top, width);
    }
    s.unclip();
    scrollbar(top, bottom);
    if (!notes.isEmpty()) {
      float x = w * .63f, y = top + 17 - scroll;
      s.line(x - 20, top, x - 20, bottom, 0x60ffc642, 1);
      s.clip(x, top, w - x - 28, bottom - top);
      for (String line : notes) {
        if (y + 20 > bottom)
          break;
        if (y + 26 > top)
          fit(line, x, y + 18, 16, MUTED, false, w - x - 34);
        y += 26;
      }
      s.unclip();
    }
    if (rows == 0 && notes.isEmpty())
      txt("Yuklanmoqda...", 32, 222, 23, MUTED, false);
  }
  /** In-match pause: TV score card on the left, action tiles on the right. */
  private void pauseMenu() {
    // The frozen stadium stays in view on the right; the choices stand on black at the left.
    s.gradient(0, 0, w * .62f, h, 0, 0xf4060608, 0xb4060608, false);
    s.gradient(w * .62f, 0, w * .38f, h, 0, 0xb4060608, 0x90060608, false);
    kit.slash(w * .455f + (1 - kit.enter(0, 700)) * w * .3f, 18, .85f);
    List<String[]> rows = new ArrayList<>();
    UFGMobileModel.Item resume = null, quit = null;
    for (UFGMobileModel.Item item : model.items)
      if (item.id.equals("button_resume"))
        resume = item;
      else if (item.id.equals("button_quit"))
        quit = item;
    if (resume != null)
      rows.add(new String[] {"item:" + resume.id, "ПРОДОЛЖИТЬ"});
    if (model.roomActive)
      rows.add(new String[] {"room_leave", "ПОКИНУТЬ КОМНАТУ"});
    else {
      rows.add(new String[] {"match_squad", "СОСТАВ"});
      for (UFGMobileModel.Item item : model.items)
        if (item != resume && item != quit)
          rows.add(new String[] {"item:" + item.id, mobileLabel(item.id, item.label)});
      if (quit != null)
        rows.add(new String[] {"item:" + quit.id, mobileLabel(quit.id, quit.label)});
    }
    float a = kit.enter(0);
    kit.headline("ПАУЗА", 34 - (1 - a) * 90, 78, 66, alpha(0xffffff, a), w * .4f);
    float top = 104, bottom = h - 22, lw = w * .40f, gap = 6;
    float rh = Math.max(44, Math.min(62, (bottom - top + gap) / Math.max(1, rows.size()) - gap));
    maxScroll = Math.max(0, rows.size() * (rh + gap) - gap - (bottom - top));
    scroll = Math.max(0, Math.min(scroll, maxScroll));
    s.clip(0, top, w * .5f, bottom - top);
    for (int i = 0; i < rows.size(); i++) {
      float e = kit.enter(i + 1, 380), y = top + i * (rh + gap) - scroll, x = 28 - (1 - e) * 220;
      if (y + rh < top || y > bottom)
        continue;
      String id = rows.get(i)[0];
      boolean main = i == 0 && resume != null, danger = quit != null && id.endsWith(quit.id), down = id.equals(pressedId);
      float d = rh * UFGMenuKit.LEAN / 2, bx = x + d, bw = lw - 2 * d;
      if (main || down)
        kit.leanShade(bx, y, bw, rh, main && !down ? 0xfff01f39 : 0xffff4257, main && !down ? 0xffb80c22 : 0xffc8102a, true);
      else
        kit.leanShade(bx, y, bw, rh, 0xe62b2b34, 0x9017171c, false);
      if (main)
        kit.glint(bx, y, bw, rh);
      else
        kit.lean(bx, y, 4, rh, danger ? 0xffff5a66 : UFGMenuKit.RED);
      menuIcon(id, bx + d + 30, y + rh / 2, main || down ? WHITE : danger ? 0xffff7a85 : MINT, rh / 74f);
      float size = rh * .60f;
      kit.headline(UFGMenuKit.up(rows.get(i)[1]), bx + d + 60, y + rh / 2 + size * .34f, size,
          danger && !down ? 0xffff9aa2 : WHITE, bw - d - 96);
      if (main)
        kit.chevron(bx + bw - d - 18, y + rh / 2, 11, WHITE, false);
      hit(id, "", 28, Math.max(top, y), lw, Math.min(bottom, y + rh) - Math.max(top, y));
    }
    s.unclip();
    if (maxScroll > 0)
      scrollbar(top, bottom);
    // right: what is being played, the score, the goals and the story of the match so far
    float rx = w * .53f, rw = w - rx - 30;
    String line = trim(eventLine(), 18, true, rw - 90);
    txt(line, rx, 60, 18, MINT, true);
    String minute = Math.max(0, model.seconds) / 60 + "'";
    kit.headlineRight(minute, rx + rw, 66, 44, WHITE, 90);
    s.rect(rx, 80, rw, 1.2f, 0, 0x38ffffff);
    pauseScore(rx, 96, rw);
    List<String[]> stats = matchRows();
    float sy = 272, room = h - 26 - sy;
    int n = Math.min(stats.size(), (int) (room / 42));
    float sh = n == 0 ? 0 : Math.min(50, room / n);
    for (int i = 0; i < n; i++) duelRow(stats.get(i), rx, sy + i * sh, rw, sh, i);
  }
  private void pauseScore(float x, float y, float width) {
    float cx = x + width / 2, cr = 84, a = kit.enter(1, 520);
    String hs = "" + model.homeScore, as = "" + model.awayScore;
    kit.lean(cx - 5, y + 6, 10, 74, UFGMenuKit.RED);
    s.display(hs, cx - 20 - s.displayWidth(hs, 96), y + 76, 96, alpha(0xffffff, a));
    s.display(as, cx + 16, y + 76, 96, alpha(0xffffff, a));
    for (int i = 0; i < 2; i++) {
      boolean home = i == 0;
      float mx = home ? x + width * .15f : x + width * .85f;
      kit.crestDisc(mx, y + 42, cr / 2, 0xe61d1d24);
      crest(matchTeam(home), mx - cr * .37f, y + 42 - cr * .37f, cr * .74f);
      kit.headlineCenter(UFGMenuKit.up(home ? model.homeTitle : model.awayTitle), mx, y + 112, 25, WHITE, width * .30f);
      kit.lean(mx - 22, y + 119, 44, 4, sideColor(home));
      List<String> goals = scorers(i);
      for (int g = 0; g < Math.min(2, goals.size()); g++) {
        String line = trim(g == 1 && goals.size() > 2 ? "и ещё " + (goals.size() - 1) : goals.get(g), 13, false, width * .46f);
        txt(line, home ? x : x + width - s.measure(line, 13, false), y + 142 + g * 17, 13, 0xffd6d6de, false);
      }
    }
  }
  /** Bold label centred on cy; wraps to two smaller lines instead of truncating. */
  private void label2(String text, float x, float cy, float size, float max) {
    String t = UFGRussian.text(text);
    if (s.measure(t, size, true) <= max) {
      txt(t, x, cy + size * .38f, size, WHITE, true);
      return;
    }
    float small = size * .85f;
    List<String> lines = new ArrayList<>();
    String current = "";
    for (String word : t.split("\\s+")) {
      if (!current.isEmpty() && s.measure(current + " " + word, small, true) > max
          && lines.isEmpty()) {
        lines.add(current);
        current = word;
      } else
        current += (current.isEmpty() ? "" : " ") + word;
    }
    lines.add(current);
    if (lines.size() == 1) {
      fit(t, x, cy + small * .38f, small, WHITE, true, max);
      return;
    }
    fit(lines.get(0), x, cy - small * .2f, small, WHITE, true, max);
    fit(lines.get(1), x, cy + small * 1.0f, small, WHITE, true, max);
  }
  /** Settings hub: large tiles with an icon, a title and the current value. */
  private void settingsHub() {
    List<String[]> tiles = new ArrayList<>();  // id, label, value
    tiles.add(new String[] {"local.graphics", "ГРАФИКА", fps + " FPS · " + UFGRussian.text(qualityName())});
    tiles.add(new String[] {"local.help", "УПРАВЛЕНИЕ", "Кнопки и жесты"});
    for (UFGMobileModel.Item item : model.items)
      if (!model.roomActive)
        tiles.add(new String[] {"item:" + item.id, mobileLabel(item.id, item.label), settingNote(item.id)});
    if (!model.roomActive) {
      if (model.showAbout) {  // main menu only: never in the middle of a match
        tiles.add(new String[] {"save_copy", "СОХРАНИТЬ КОПИЮ", "Прогресс — в отдельный файл"});
        tiles.add(new String[] {"save_restore", "ЗАГРУЗИТЬ КОПИЮ", "Вернуть прогресс из файла"});
      }
      tiles.add(new String[] {"trailer", "ТРЕЙЛЕР", "Смотреть или сохранить видео"});
    }
    if (model.showAbout) {
      tiles.add(new String[] {"credits", "О ПРОГРАММЕ", "Авторы и лицензии"});
      tiles.add(new String[] {"quit", "ВЫХОД", "Закрыть игру"});
    }
    tileGrid(tiles, 172, 3);
  }
  private static String settingNote(String id) {
    return id.equals("button_gameplay") ? "Правила и помощь"
        : id.equals("button_audio") ? "Музыка, трибуны, комментарий"
        : id.equals("button_language") ? "Язык интерфейса" : "";
  }
  /** Leaning tiles in rows: icon, headline, a short note. The outer edges of the grid are straight. */
  private void tileGrid(List<String[]> tiles, float top, int most) {
    float bottom = h - 24, gap = 10, gw = w - 56;
    int cols = Math.min(most, gw > 900 ? 3 : 2), rows = (tiles.size() + cols - 1) / cols;
    float tw = (gw - gap * (cols - 1)) / cols, th = Math.max(92, Math.min(124, (bottom - top + gap) / Math.max(1, rows) - gap));
    maxScroll = Math.max(0, rows * (th + gap) - gap - (bottom - top));
    scroll = Math.max(0, Math.min(scroll, maxScroll));
    s.clip(0, top, w, bottom - top);
    for (int i = 0; i < tiles.size(); i++) {
      int col = i % cols;
      float e = kit.enter(i, 380), x = 28 + col * (tw + gap) + (1 - e) * 140, y = top + (i / cols) * (th + gap) - scroll;
      if (y + th < top || y > bottom)
        continue;
      String id = tiles.get(i)[0];
      boolean down = id.equals(pressedId), danger = id.equals("quit"), left = col > 0, right = col < cols - 1;
      float[] xs = UFGMenuKit.cutX(x, tw, th, left, right), ys = UFGMenuKit.leanY(y, th);
      s.shade(xs, ys, down ? 0xffff4257 : danger ? 0xf0401820 : 0xf0303039, down ? 0xffb80c22 : danger ? 0xf01d0b10 : 0xf017171c, true);
      float d = th * UFGMenuKit.LEAN / 2;
      s.polygon(new float[] {xs[0], xs[0] + 5, xs[3] + 5, xs[3]}, ys, danger ? 0xffff5a66 : UFGMenuKit.RED);
      float ix = x + 50;
      menuIcon(id, ix, y + th / 2, down ? WHITE : danger ? 0xffff7a85 : MINT, 1.15f);
      String note = tiles.get(i)[2];
      float tx = x + 94, max = tw - 94 - 26 - (right ? d : 0);
      kit.headline(UFGMenuKit.up(tiles.get(i)[1]), tx, y + th / 2 + (note.isEmpty() ? 11 : 1), 32, WHITE, max);
      if (!note.isEmpty())
        fit(note, tx, y + th / 2 + 24, 14, down ? 0xffffd9dd : MUTED, false, max);
      hit(id, "", Math.min(x, w - 28 - tw), Math.max(top, y), tw, Math.min(bottom, y + th) - Math.max(top, y));
    }
    s.unclip();
    scrollbar(top, bottom);
  }
  /** Line icons for menu actions, drawn around (x, y) at the given scale. */
  private void menuIcon(String id, float x, float y, int c, float k) {
    String key = id.startsWith("item:") ? id.substring(5) : id;
    float u = 10 * k, wgt = Math.max(1.6f, 2f * k);
    switch (key) {
      case "button_resume":
        s.polygon(new float[] {x - u * .6f, x + u, x - u * .6f}, new float[] {y - u, y, y + u}, c);
        break;
      case "match_squad":
        for (int i = 0; i < 2; i++) {
          s.circle(x + (i == 0 ? -u * .5f : u * .6f), y - u * .55f, u * (i == 0 ? .45f : .36f), c);
          s.stroke(x + (i == 0 ? -u * 1.2f : u * .25f), y + u * .15f, u * (i == 0 ? 1.4f : 1f), u * .8f, u * .3f, c, wgt * .9f);
        }
        break;
      case "button_gameplan":
        s.stroke(x - u * 1.2f, y - u, u * 2.4f, u * 2, 3, c, wgt);
        s.line(x, y - u, x, y + u, c, wgt * .7f);
        s.circle(x - u * .6f, y - u * .3f, u * .22f, c);
        s.circle(x + u * .6f, y + u * .4f, u * .22f, c);
        s.line(x - u * .6f, y + u * .5f, x + u * .5f, y - u * .5f, c, wgt * .7f);
        break;
      case "button_setpieces":
        s.line(x - u * .6f, y + u * 1.1f, x - u * .6f, y - u * 1.1f, c, wgt);
        s.polygon(new float[] {x - u * .6f, x + u, x - u * .6f},
            new float[] {y - u * 1.1f, y - u * .6f, y - u * .1f}, c);
        break;
      case "button_camera":
      case "button_camerasettings":
        s.stroke(x - u * 1.1f, y - u * .6f, u * 1.6f, u * 1.3f, 3, c, wgt);
        s.polygon(new float[] {x + u * .5f, x + u * 1.2f, x + u * 1.2f, x + u * .5f},
            new float[] {y - u * .1f, y - u * .6f, y + u * .7f, y + u * .3f}, c);
        break;
      case "button_visualoptions":
        s.circle(x, y, u * .45f, c);
        for (int i = 0; i < 8; i++) {
          double a = i * Math.PI / 4;
          s.line(x + (float) Math.cos(a) * u * .75f, y + (float) Math.sin(a) * u * .75f,
              x + (float) Math.cos(a) * u * 1.1f, y + (float) Math.sin(a) * u * 1.1f, c, wgt * .8f);
        }
        break;
      case "button_replay":
        s.arcFrom(x, y, u, 40, 280, c, wgt);
        s.polygon(new float[] {x + u * .55f, x + u * 1.25f, x + u * 1.15f},
            new float[] {y - u * .95f, y - u * .9f, y - u * .2f}, c);
        break;
      case "save_copy":
      case "save_restore": {
        float to = key.equals("save_copy") ? 1 : -1, ay = y - u * .35f;
        s.line(x - u * 1.1f, y + u * .5f, x - u * 1.1f, y + u, c, wgt);
        s.line(x - u * 1.1f, y + u, x + u * 1.1f, y + u, c, wgt);
        s.line(x + u * 1.1f, y + u, x + u * 1.1f, y + u * .5f, c, wgt);
        s.line(x, ay - u * .85f, x, ay + u * .85f, c, wgt);
        s.line(x - u * .5f, ay + to * u * .35f, x, ay + to * u * .85f, c, wgt);
        s.line(x + u * .5f, ay + to * u * .35f, x, ay + to * u * .85f, c, wgt);
        break;
      }
      case "room_leave":
      case "button_quit":
      case "quit":
        s.stroke(x - u, y - u, u * 1.3f, u * 2, 2, c, wgt);
        s.line(x - u * .1f, y, x + u * 1.2f, y, c, wgt);
        s.line(x + u * .75f, y - u * .45f, x + u * 1.2f, y, c, wgt);
        s.line(x + u * .75f, y + u * .45f, x + u * 1.2f, y, c, wgt);
        break;
      case "button_audio":
        s.polygon(new float[] {x - u, x - u * .4f, x + u * .2f, x + u * .2f, x - u * .4f, x - u},
            new float[] {y - u * .35f, y - u * .35f, y - u, y + u, y + u * .35f, y + u * .35f}, c);
        s.arcFrom(x + u * .2f, y, u * .7f, -45, 90, c, wgt * .8f);
        break;
      case "button_language":
        s.oval(x - u, y - u, u * 2, u * 2, c, wgt);
        s.oval(x - u * .45f, y - u, u * .9f, u * 2, c, wgt * .7f);
        s.line(x - u, y, x + u, y, c, wgt * .7f);
        break;
      case "local.graphics":
        s.stroke(x - u * 1.2f, y - u * .8f, u * 2.4f, u * 1.5f, 3, c, wgt);
        s.line(x, y + u * .7f, x, y + u * 1.1f, c, wgt);
        s.line(x - u * .6f, y + u * 1.1f, x + u * .6f, y + u * 1.1f, c, wgt);
        break;
      case "button_gameplay": {  // match ball: game rules and match options
        s.oval(x - u, y - u, u * 2, u * 2, c, wgt);
        float[] px = new float[5], py = new float[5];
        for (int i = 0; i < 5; i++) {
          double a = -Math.PI / 2 + i * 2 * Math.PI / 5;
          px[i] = x + (float) Math.cos(a) * u * .42f;
          py[i] = y + (float) Math.sin(a) * u * .42f;
          s.line(px[i], py[i], x + (float) Math.cos(a) * u, y + (float) Math.sin(a) * u, c,
              wgt * .6f);
        }
        s.polygon(px, py, c);
        break;
      }
      case "local.help":
        s.stroke(x - u * 1.2f, y - u * .6f, u * 2.4f, u * 1.3f, u * .6f, c, wgt);
        s.line(x - u * .75f, y, x - u * .25f, y, c, wgt * .8f);
        s.line(x - u * .5f, y - u * .25f, x - u * .5f, y + u * .25f, c, wgt * .8f);
        s.circle(x + u * .45f, y - u * .1f, u * .16f, c);
        s.circle(x + u * .75f, y + u * .2f, u * .16f, c);
        break;
      case "local.primaryTeam":
        s.polygon(new float[] {x - u * .8f, x + u * .8f, x + u * .8f, x, x - u * .8f},
            new float[] {y - u, y - u, y + u * .2f, y + u * 1.1f, y + u * .2f}, alpha(c, .9f));
        break;
      case "trailer":  // a clapperboard
        s.stroke(x - u * 1.1f, y - u * .35f, u * 2.2f, u * 1.35f, 3, c, wgt);
        s.polygon(new float[] {x - u * 1.1f, x + u * 1.0f, x + u * 1.15f, x - u * .95f},
            new float[] {y - u * .55f, y - u * 1.05f, y - u * .7f, y - u * .2f}, alpha(c, .85f));
        s.polygon(new float[] {x - u * .25f, x - u * .25f, x + u * .45f},
            new float[] {y + .05f * u, y + u * .75f, y + u * .4f}, c);
        break;
      case "credits":
        s.oval(x - u, y - u, u * 2, u * 2, c, wgt);
        s.rect(x - wgt / 2, y - u * .15f, wgt, u * .8f, 1, c);
        s.circle(x, y - u * .5f, wgt * .7f, c);
        break;
      default:  // generic option: three sliders
        for (int i = 0; i < 3; i++) {
          float ly = y - u * .7f + i * u * .7f, kx = x + u * (i == 1 ? .35f : -.4f + i * .2f);
          s.line(x - u, ly, x + u, ly, alpha(c, .55f), wgt * .7f);
          s.circle(kx, ly, u * .26f, c);
        }
        break;
    }
  }
  private void menuCard(
      String id, String label, String value, boolean enabled, int row, float top, float cw) {
    float x = 28, y = top + row * 68 - scroll, bottom = h - 27;
    if (y + 60 <= top || y >= bottom)
      return;
    boolean down = id.equals(pressedId);
    line(x, y, cw, 60, false, down);
    s.rect(x, y, 5, 60, 0, enabled ? UFGMenuKit.RED : UFGMenuKit.IRON);
    menuIcon(id, x + 34, y + 30, enabled ? MINT : MUTED, .8f);
    float labelWidth = value.isEmpty() ? cw - 110 : cw * .58f - 70;
    kit.headline(UFGMenuKit.up(label), x + 68, y + 40, 28, enabled ? WHITE : MUTED, labelWidth);
    if (!value.isEmpty()) {
      kit.headlineRight(UFGMenuKit.up(value), x + cw - 48, y + 39, 26, MINT, cw * .34f);
    }
    arrow(x + cw - 24, y + 30, enabled ? MINT : MUTED, false);
    if (enabled)
      hit(id, "", x, Math.max(top, y), cw, Math.min(bottom, y + 62) - Math.max(top, y));
  }
  private List<String> wrap(String value, float size, float max) {
    List<String> lines = new ArrayList<>();
    for (String paragraph : value.split("\n")) {
      String current = "";
      for (String word : paragraph.trim().split("\\s+")) {
        if (s.measure(current + " " + word, size, false) > max && !current.isEmpty()) {
          lines.add(current);
          current = "";
        }
        current += (current.isEmpty() ? "" : " ") + word;
      }
      if (!current.isEmpty())
        lines.add(current);
    }
    return lines;
  }
  private String mobileLabel(String id, String fallback) {
    switch (id) {
      case "button_gameplay":
        return "O'yin sozlamalari";
      case "button_audio":
        return "ЗВУК";
      case "button_language":
        return "ЯЗЫК";
      case "button_back":
        return "НАЗАД";
      case "button_resume":
        return "ПРОДОЛЖИТЬ";
      case "button_quit":
        return model != null && model.training > 0 ? "ЗАВЕРШИТЬ ТРЕНИРОВКУ" : "ЗАВЕРШИТЬ МАТЧ";
      case "button_gameplan":
        return "ТАКТИКА";
      case "button_replay":
        return "ПОВТОР";
      case "button_camera":
      case "button_camerasettings":
        return "КАМЕРА";
      case "button_visualoptions":
        return "ФОРМА И СВЕТ";
      case "button_systemsettings":
        return "НАСТРОЙКИ";
      case "button_setpieces":
        return "СТАНДАРТЫ";
      default:
        return fallback;
    }
  }
  String qualityName() {
    return quality == 2 ? "Высокое" : quality == 1 ? "Среднее" : "Низкое";
  }
  private void graphics() {
    kit.headline("ЧАСТОТА КАДРОВ", 32, 195, 25, MINT, w - 60);
    float half = (w - 70) / 2;
    String[][] rates = {{"30", "30 FPS", "Экономия батареи и нагрева"},
        {"60", "60 FPS", "Плавная картинка как на ТВ"}};
    for (int i = 0; i < 2; i++) {
      float x = 28 + i * (half + 14);
      boolean on = fps == Integer.parseInt(rates[i][0]);
      optionCard("local.fps", rates[i][0], rates[i][1], rates[i][2], x, 206, half, 84, on);
    }
    kit.headline("КАЧЕСТВО ГРАФИКИ · SSAA СО СЛЕДУЮЩЕГО ЗАПУСКА ИГРЫ", 32, 337, 25, MINT, w - 60);
    float cw = (w - 84) / 3;
    String[] notes = {"Простые тени · меньше болельщиков", "SSAA 2× · тени и складки формы",
        "SSAA 4× · FullHD · все эффекты"};
    for (int i = 0; i < 3; i++) {
      float x = 28 + i * (cw + 14);
      optionCard("local.quality", "" + i, new String[] {"Низкое", "Среднее", "Высокое"}[i],
          notes[i], x, 348, cw, 110, quality == i);
      for (int b = 0; b <= i; b++)  // quality meter
        kit.lean(x + 28 + b * 24, 348 + 86, 18, 7, quality == i ? WHITE : 0x60ffc642);
    }
    kit.headline("ГАЗОН · СО СЛЕДУЮЩЕГО МАТЧА", 32, 495, 25, MINT, w - 60);
    String[][] turfs = {{"0", "Классика", "Оригинальный газон League Soccer"},
        {"1", "UFG 2027", "Улучшенный газон (полосы, свет)"}};
    for (int i = 0; i < 2; i++)
      optionCard("local.turf", turfs[i][0], turfs[i][1], turfs[i][2], 28 + i * (half + 14), 506,
          half, 84, turf == i);
  }
  private void optionCard(String id, String value, String title, String note, float x, float y,
      float width, float height, boolean on) {
    float d = height * UFGMenuKit.LEAN / 2;
    boolean down = id.equals(pressedId) && value.equals(pressedValue);
    kit.leanShade(x + d, y, width - 2 * d, height, on ? 0xfff01f39 : down ? 0xff5a5a68 : 0xf02d2d36,
        on ? 0xffa60a1e : down ? 0xff3a3a45 : 0xf017171c, true);
    if (on)
      kit.lean(x + d, y, 5, height, WHITE);
    kit.headline(UFGMenuKit.up(title), x + 2 * d + 20, y + 40, 33, WHITE, width - 4 * d - 40);
    fit(note, x + 2 * d + 12, y + 64, 14, on ? 0xffffdfe2 : MUTED, false, width - 4 * d - 34);
    hit(id, value, x, y, width, height);
  }
  private void score() {
    score(true);
  }
  private void score(boolean messages) {
    score(messages, model.seconds);
  }
  private void score(boolean messages, int clockSeconds) {
    // Logical coordinates start inside Android's safe insets. Keep the
    // broadcast score at the left edge, away from the central play area.
    float x = 24, y = 16;
    scoreboard(x, y, clockSeconds);
    if (!tip.isEmpty()) {
      float tw = Math.min(w - 120, s.measure(UFGRussian.text(tip), 17, true) + 70), tx = (w - tw) / 2,
            ty = 70;
      s.rect(tx, ty, tw, 44, 4, 0xd816161a);
      s.stroke(tx, ty, tw, 44, 4, 0x60ffc642, 1.2f);
      s.circle(tx + 24, ty + 22, 10, BLUE);
      center("?", tx + 24, ty + 28, 15, WHITE, true, 16);
      fit(tip, tx + 44, ty + 28, 17, WHITE, true, tw - 60);
    }
    y -= 6; // messages keep their spacing below the slimmer bar
    if (messages && !model.matchMessage.isEmpty()) {
      float top = y + 58;
      if (model.offside) {
        kit.leanShade(x + 6, top, 236, 54, 0xf4222229, 0xf40c0c10, true);
        kit.lean(x + 6, top, 6, 54, OFFSIDE_RED);
        s.line(x + 32, top + 13, x + 32, top + 41, WHITE, 2);
        s.polygon(new float[] {x + 33, x + 52, x + 52, x + 33}, new float[] {top + 13, top + 13, top + 26, top + 26}, OFFSIDE_RED);
        kit.headline("ОФСАЙД", x + 66, top + 27, 25, WHITE, 160);
        txt("Положение вне игры", x + 64, top + 44, 13, MUTED, false);
      } else {
        // 2027.60: as wide as the referee's words need (they give the reason of a call too).
        float room = Math.min(w * .5f, Math.max(308, s.measure(model.matchMessage, 18, true) + 4));
        kit.leanShade(x + 5, top, room + 40, 44, 0xf0222229, 0xf00c0c10, true);
        kit.lean(x + 5, top, 6, 44, UFGMenuKit.RED);
        fit(model.matchMessage, x + 26, top + 28, 18, WHITE, true, room);
      }
    }
  }
  // 2027.11 scoreboard in the eFootball idiom: a deep blue bar, a team-colour edge, white
  // short names, the two scores in yellow cells and the clock in a yellow cell on the right.
  // [| HOME][0][0][AWAY][12:34] (+added)
  private void scoreboard(float x, float y, int clockSeconds) {
    // 2027.55: clock on red, names in the headline face, the score black on white; everything leans.
    final float h = 38, clockW = 78, teamW = 82, cellW = 36;
    final int ink = 0xff0d0d10;
    float d = h * UFGMenuKit.LEAN / 2, cx = x + d;
    float total = clockW + 7 + teamW + cellW * 2 + 2 + teamW + 7;
    kit.lean(cx + 2, y + 3, total, h, 0x66000000);
    kit.leanShade(cx, y, total, h, 0xf6222229, 0xf60c0c10, true);
    kit.leanShade(cx, y, clockW, h, 0xffef1f38, 0xffb90c22, true);
    kit.headlineCenter(String.format(Locale.ROOT, "%02d:%02d", clockSeconds / 60, clockSeconds % 60),
        cx + clockW / 2, y + 29, 28, WHITE, clockW - 8);
    cx += clockW;
    kit.lean(cx, y, 7, h, model.homeColor | 0xff000000);
    cx += 7;
    kit.headlineCenter(model.homeName, cx + teamW / 2, y + 29, 27, WHITE, teamW - 14);
    cx += teamW;
    kit.lean(cx, y, cellW, h, 0xfff7f7f8);
    kit.headlineCenter("" + model.homeScore, cx + cellW / 2, y + 30, 31, ink, cellW - 6);
    cx += cellW + 2;
    kit.lean(cx, y, cellW, h, 0xfff7f7f8);
    kit.headlineCenter("" + model.awayScore, cx + cellW / 2, y + 30, 31, ink, cellW - 6);
    cx += cellW;
    kit.headlineCenter(model.awayName, cx + teamW / 2, y + 29, 27, WHITE, teamW - 14);
    cx += teamW;
    kit.lean(cx, y, 7, h, model.awayColor | 0xff000000);
    if (model.addedMinutes > 0) {
      kit.lean(cx + 11, y + 5, 42, h - 10, MINT);
      kit.headlineCenter("+" + model.addedMinutes, cx + 32, y + 27, 23, ink, 38);
    }
  }
  private UFGMobileModel.Team matchTeam(boolean side) {
    return new UFGMobileModel.Team(0, side ? model.homeTitle : model.awayTitle,
        side ? model.homeName : model.awayName, side ? model.homeLogo : model.awayLogo, "");
  }
  int helpTab;
  /** 2027.60: the controls as the player likes them, with a small picture of the screen. */
  private void controlStyle() {
    float left = w * .55f - 28, top = 170, bottom = h - 24, rowH = Math.min(70, (bottom - top - 52) / UFGControlStyle.ROWS);
    for (int i = 0; i < UFGControlStyle.ROWS; i++) {
      float y = top + i * rowH, rh = rowH - 8;
      int v = UFGControlStyle.get(i), n = UFGControlStyle.NAMES[i].length;
      line(28, y, left, rh, false, false);
      s.rect(28, y, 5, rh, 0, UFGMenuKit.RED);
      kit.headline(UFGControlStyle.TITLES[i], 50, y + rh / 2 + 9, 25, WHITE, left * .44f - 24);
      float bw = 54, bx = 28 + left * .44f, vw = left - left * .44f - 2 * bw - 6;
      for (int side = 0; side < 2; side++) {
        float x = side == 0 ? bx : bx + bw + vw;
        boolean can = side == 0 ? v > 0 : v < n - 1;
        String to = i + " " + (v + (side == 0 ? -1 : 1));
        boolean down = "local.pad".equals(pressedId) && to.equals(pressedValue);
        kit.lean(x + 6, y + 5, bw - 12, rh - 10, !can ? 0x30ffffff : down ? 0xffff4257 : UFGMenuKit.RED);
        kit.chevron(x + bw / 2, y + rh / 2, 9, can ? WHITE : 0x50ffffff, side == 0);
        if (can)
          hit("local.pad", to, x, y, bw, rh);
      }
      kit.headlineCenter(UFGControlStyle.NAMES[i][v], bx + bw + vw / 2, y + rh / 2 + 9, 25, MINT, vw - 10);
    }
    if (!UFGControlStyle.isUsual())
      navButton("local.padUsual", "Вернуть как было", 28, bottom - 44, Math.min(330, left), 44, false);
    // The picture: a phone screen with the stick and the buttons where they will be.
    float px = w * .55f + 18, pw = w - px - 28, ph = Math.min(pw * .5f, bottom - top - 40), py = top + 34;
    pw = Math.min(pw, ph * 2.1f);
    kit.headline("ТАК БУДЕТ В МАТЧЕ", px, top + 20, 22, MINT, pw);
    s.gradient(px, py, pw, ph, 0, 0xff2f7a3a, 0xff1f5a2b, true);
    for (int i = 0; i < 4; i++)
      s.rect(px + pw * i / 4, py, pw / 8, ph, 0, 0x12ffffff);
    s.line(px + pw / 2, py, px + pw / 2, py + ph, 0x50ffffff, 1.5f);
    s.arcFrom(px + pw / 2, py + ph / 2, ph * .2f, 0, 360, 0x50ffffff, 1.5f);
    UFGControlLayout l = new UFGControlLayout();
    l.size(pw, ph);
    float k = UFGControlStyle.solid();
    int glass = (int) (0xd0 * k) << 24, ring = (int) (0xc0 * k) << 24;
    s.circle(px + l.stickX, py + l.stickY, l.stickRadius, (int) (0x70 * k) << 24);
    s.circle(px + l.stickX, py + l.stickY, l.stickRadius * .58f, (int) (0xff * k) << 24 | 0xf4f6f8);
    if (!UFGControlStyle.fixedStick())  // it comes to the thumb, anywhere on this half
      s.stroke(px + 5, py + ph * .2f, pw * .46f, ph * .8f - 5, 8, 0x60ffffff, 1.5f);
    String[] names = {"ПАС", "УДАР", "РАЗРЕЗ", "РЫВОК"};
    for (int i = 0; i < 4; i++) {
      s.circle(px + l.x[i], py + l.y[i], l.radius[i], ring | 0x285e32);
      s.circle(px + l.x[i], py + l.y[i], l.radius[i] * .9f, glass | 0x4f9c5b);
      kit.headlineCenter(names[i], px + l.x[i], py + l.y[i] + l.radius[i] * .16f, l.radius[i] * .5f, WHITE, l.radius[i] * 1.6f);
    }
    s.stroke(px, py, pw, ph, 0, 0x90ffffff, 2);
    String note = UFGControlStyle.fixedStick() ? "Джойстик всегда на одном месте." : "Джойстик появляется под пальцем.";
    fit(note, px, py + ph + 24, 15, 0xffc9c9d1, false, pw);
    fit("Короткий ход — полный бег раньше, длинный — точнее шаг.", px, py + ph + 46, 15, MUTED, false, pw);
  }
  private void help() {
    tabs("local.helpTab", new String[] {"ЖЕСТЫ", "МОИ КНОПКИ"}, helpTab, w - 28 - Math.min(440, w * .44f), 98, Math.min(440, w * .44f), 46);
    if (helpTab == 1) {
      controlStyle();
      return;
    }
    String[][] lines = {{"ДЖОЙСТИК", "Ведение за пальцем. Отпустить — остановка."},
        {"ПАС / НАВЕС", "Касание — низом. Свайп вверх/вниз — высокий пас."},
        {"УДАР", "Держи — сильнее и выше. Вбок — «Пушка», вверх — «Парашют»."},
        {"ЗАКРУТКА", "Удар вниз. Вниз-влево или вниз-вправо — куда закрутить."},
        {"РЫВОК", "Удержание — бег. 3 нажатия — проброс. Свайп — финт."},
        {"РАЗРЕЗ", "Пас на ход: мяч летит в зону перед бегущим."},
        {"ПРЕССИНГ", "Держи — давление, вверх — вдвоём. Вбок — опека."},
        {"ОТБОР", "Кнопка стала оранжевой — коснись «Прессинг»."},
        {"ПОДКАТ / СМЕНА", "Коснись, когда кнопка оранжевая. «Смена» — игрок с пунктиром."},
        {"СТАНДАРТЫ", "Пенальти/штрафной: рисуй дугу пальцем по экрану."}};
    float cw = (w - 76) / 2;
    for (int i = 0; i < lines.length; i++) {
      float x = 28 + (i % 2) * (cw + 20), y = 178 + (i / 2) * 86;
      line(x, y, cw, 74, false, false);
      s.rect(x, y, 5, 74, 0, UFGMenuKit.RED);
      kit.headline(lines[i][0], x + 22, y + 34, 28, WHITE, cw - 34);
      fit(lines[i][1], x + 20, y + 58, 15, 0xffc9c9d1, false, cw - 34);
    }
  }
  Hit at(float x, float y) {
    for (int i = hits.size() - 1; i >= 0; i--)
      if (hits.get(i).contains(x, y))
        return hits.get(i);
    return null;
  }

  // ------------------------------------------------------------------------------------------
  // 2027.48 pre-match flow. One calm look: white dialogs with blue text, a dark navy match
  // screen with both clubs and a picture of our own stadium at the chosen time of day.
  static final String[] PREMATCH_LEVELS = {"Новичок", "Любитель", "Обычный", "Профи", "Топ"};
  private static final int PM_INK = 0xff1a1a1f, PM_GREY = 0xff848486, PM_BLUE = 0xffe5142e;

  static String prematchMinutes(int m) {
    return m + " мин";
  }
  String prematchLight() {
    return lighting == 2 ? "Вечер" : "День";
  }
  String prematchWeather() {
    return weather == 2 ? "Дождь" : weather == 1 ? "Ясно" : "Авто";
  }
  String[] prematchOptions(int row) {
    if (row == 0) {
      String[] o = new String[PREMATCH_MINUTES.length];
      for (int i = 0; i < o.length; i++) o[i] = prematchMinutes(PREMATCH_MINUTES[i]);
      return o;
    }
    return row == 1 ? new String[] {"День", "Вечер"} : new String[] {"Авто", "Ясно", "Дождь"};
  }
  int prematchCurrent(int row) {
    if (row == 0) {
      for (int i = 0; i < PREMATCH_MINUTES.length; i++)
        if (PREMATCH_MINUTES[i] == minutes)
          return i;
      return 1;
    }
    return row == 1 ? (lighting == 2 ? 1 : 0) : Math.max(0, Math.min(2, weather));
  }
  void prematchApply(int row, int choice) {
    if (row == 0)
      minutes = PREMATCH_MINUTES[Math.max(0, Math.min(PREMATCH_MINUTES.length - 1, choice))];
    else if (row == 1)
      lighting = choice == 1 ? 2 : 1;
    else
      weather = Math.max(0, Math.min(2, choice));
  }
  /** The command that starts the match (id, value) for the current pre-match choices. */
  String[] prematchStartCommand() {
    if (prematchCompetition)
      return new String[] {"competition_start",
          difficulty + " " + minutes + " " + weather + " " + Math.max(1, lighting)};
    return new String[] {"start", prematchHome + " " + prematchAway + " " + minutes + " "
        + difficulty + " " + weather + " " + Math.max(1, lighting)};
  }

  private void prematchLayer() {
    hits.clear();
    if (prematch == 1) {
      s.rect(0, 0, w, h, 0, 0xb3000000);
      choiceDialog("УРОВЕНЬ СОПЕРНИКА", PREMATCH_LEVELS, PREMATCH_LEVEL_NOTES, prematchChoice);
    } else if (prematch == 2) {
      prematchPreparing();
    } else if (prematch == 3) {
      prematchScreen();
    } else if (prematch == 4) {
      prematchParams();
    } else if (prematch == 5) {
      prematchParams();
      hits.clear();
      s.rect(0, 0, w, h, 0, 0xb3000000);
      String[] titles = {"ДЛИТЕЛЬНОСТЬ МАТЧА", "ВРЕМЯ СУТОК", "ПОГОДА"};
      choiceDialog(titles[prematchRow], prematchOptions(prematchRow), null, prematchChoice);
    }
  }

  /** A white dialog: title, one grey line, options with a blue tick, "Отмена" / "Готово". */
  static final String[] PREMATCH_LEVEL_NOTES = {"Даёт спокойно играть", "Ошибается, атакует редко",
      "Играет на равных", "Быстрый пас, частые удары", "Прессинг и атака весь матч"};
  private void choiceDialog(String title, String[] options, String[] notes, int selected) {
    int n = options.length;
    float dw = Math.min(w * .60f, 640), rowH = Math.min(66, (h - 230) / Math.max(4, n)), gap = 6;
    float dh = 96 + rowH * n + 92, dx = (w - dw) / 2, dy = Math.max(12, (h - dh) / 2), d = rowH * UFGMenuKit.LEAN / 2;
    s.gradient(dx, dy, dw, dh, 6, 0xff1d1d24, 0xff0d0d11, true);
    s.rect(dx, dy, dw, 5, 0, UFGMenuKit.RED);
    kit.headline(title, dx + 34, dy + 66, 44, WHITE, dw - 68);
    float ry = dy + 90;
    for (int i = 0; i < n; i++) {
      float y = ry + i * rowH, rh = rowH - gap, x = dx + 30 + d, bw = dw - 60 - 2 * d;
      boolean on = i == selected, down = "pm.opt".equals(pressedId) && pressedValue.equals("" + i);
      if (on)
        kit.leanShade(x, y, bw, rh, 0xfff01f39, 0xffb80c22, true);
      else
        kit.lean(x, y, bw, rh, down ? 0xff45454f : 0xff26262e);
      float size = Math.min(31, rh * .6f), base = y + rh / 2 + size * .34f;
      kit.headline(UFGMenuKit.up(options[i]), x + 28, base, size, WHITE, bw * .45f);
      if (notes != null && i < notes.length) {
        String note = trim(notes[i], 15, false, bw * .5f);
        txt(note, x + bw - 24 - s.measure(note, 15, false), y + rh / 2 + 5, 15, on ? 0xffffdfe2 : MUTED, false);
      }
      hit("pm.opt", "" + i, dx + 30, y, dw - 60, rh);
    }
    float by = dy + dh - 76, half = (dw - 60 - 10) / 2;
    navButton("pm.cancel", "Отмена", dx + 30, by, half, 54, false);
    navButton("pm.ok", "Готово", dx + 40 + half, by, half, 54, true);
  }


  private void prematchBackdrop() {
    // our stadium at the chosen time of day, rendered by the game itself (tools/mobile_preview)
    String photo = weather == 2 ? "media/ui/prematch_rain.jpg"
        : lighting == 2         ? "media/ui/prematch_evening.jpg"
                                : "media/ui/prematch_day.jpg";
    s.rect(0, 0, w, h, 0, UFGMenuKit.INK);
    s.photo(photo, new float[] {0, w, w, 0}, new float[] {0, 0, h, h}, 1.04f + .05f * kit.drift(0), .5f, .5f);
    s.gradient(0, 0, w, h * .5f, 0, 0xd8060608, 0x50060608, true);
    s.gradient(0, h * .5f, w, h * .5f, 0, 0x50060608, 0xf2060608, true);
  }
  static final long PREMATCH_PREPARE_MS = 3000;
  private void prematchPreparing() {
    prematchBackdrop();
    // 2027.50: both clubs face each other while the match is prepared, a slim bar fills in 3 s
    float t = Math.min(1f, (timeMs - prematchAt) / (float) PREMATCH_PREPARE_MS), ease = UFGMenuKit.land(t * 3f);
    prematchDuel(ease, h * .5f - 20);
    float cx = w / 2, bw = Math.min(460, w * .44f), by = h - 104;
    s.rect(cx - bw / 2, by, bw, 5, 0, 0x30ffffff);
    s.rect(cx - bw / 2, by, Math.max(4, bw * t), 5, 0, UFGMenuKit.RED);
    kit.headlineCenter("ПОДГОТОВКА МАТЧА", cx, by - 18, 30, WHITE, w - 80);
    center(prematchLight() + "  ·  " + prematchWeather() + "  ·  " + prematchMinutes(minutes),
        cx, by + 34, 15, 0xffc9c9d1, false, w - 80);
  }
  /** Both clubs on the leaning halves of the match card, before the engine knows the match. */
  private void prematchDuel(float a, float cy) {
    UFGMobileModel.Team[] teams = {model.team(prematchHome), model.team(prematchAway)};
    float mid = w / 2, size = Math.min(170, h * .28f), slide = (1 - a) * 140;
    for (int i = 0; i < 2; i++) {
      boolean home = i == 0;
      UFGMobileModel.Team team = teams[i];
      float kx = home ? mid - w * .20f - size / 2 - slide : mid + w * .20f - size / 2 + slide;
      kit.crestDisc(kx + size / 2, cy, size * .60f, 0xb814141a);
      crest(team, kx + size * .06f, cy - size * .44f, size * .88f);
      kit.headlineCenter(UFGMenuKit.up(team == null ? home ? "Хозяева" : "Гости" : team.name), kx + size / 2,
          cy + size * .60f + 52, 46, alpha(0xffffff, a), w * .38f);
    }
    kit.leanShade(mid - 30, cy - 62, 60, 124, alpha(0xf6203a, a), alpha(0xa80a1e, a), true);
    kit.headlineCenter("VS", mid, cy + 16, 46, alpha(0xffffff, a), 64);
  }

  private void conditionIcon(float x, float y, int c) {
    if (lighting == 2) {  // crescent
      s.circle(x, y, 9, c);
      s.circle(x + 5, y - 4, 8, 0xff1d1d23);
    } else {
      s.circle(x, y, 5.5f, c);
      for (int i = 0; i < 8; i++) {
        double a = i * Math.PI / 4;
        s.line(x + (float) Math.cos(a) * 8.5f, y + (float) Math.sin(a) * 8.5f,
            x + (float) Math.cos(a) * 12f, y + (float) Math.sin(a) * 12f, c, 1.8f);
      }
    }
    if (weather == 2)  // rain drops
      for (int i = 0; i < 3; i++) s.line(x - 6 + i * 6, y + 13, x - 8 + i * 6, y + 19, c, 1.6f);
  }
  private void prematchScreen() {
    prematchBackdrop();
    if (prematchCompetition && prematchTitle.contains("аций"))
      s.image(NATIONS_EMBLEM, w / 2 - 33, 14, 66, 66);
    kit.headlineCenter(UFGMenuKit.up(prematchTitle), w / 2, prematchCompetition && prematchTitle.contains("аций") ? 118 : 74, 44, MINT, w * .7f);
    prematchDuel(1, h * .47f);
    // "Параметры матча" says what is set, "Назад", "Начать матч"
    String info = prematchLight() + "  ·  " + prematchWeather() + "  ·  " + prematchMinutes(minutes);
    float bh = 66, by = h - bh - 26, left = 28, side = 200, start = Math.min(330, w * .30f);
    navButton("pm.back", "Назад", left, by, side, bh, false);
    navButton("pm.start", "Начать матч", w - 28 - start, by, start, bh, true);
    float px = left + side + 8, pw = w - 28 - start - 8 - px, d = bh * UFGMenuKit.LEAN / 2;
    boolean down = "pm.params".equals(pressedId);
    kit.leanShade(px + d, by, pw - 2 * d, bh, down ? 0xff5a5a68 : 0xf02d2d36, down ? 0xff3a3a45 : 0xf017171c, true);
    kit.headline("ПАРАМЕТРЫ МАТЧА", px + 2 * d + 24, by + 32, 26, WHITE, pw - 4 * d - 60);
    conditionIcon(px + 2 * d + 30, by + 48, MINT);
    fit(info, px + 2 * d + 50, by + 53, 15, 0xffd6d6de, false, pw - 4 * d - 90);
    kit.chevron(px + pw - 2 * d - 20, by + bh / 2, 11, WHITE, false);
    hit("pm.params", "", px, by, pw, bh);
  }
  private void navButton(String id, String label, float x, float y, float bw, float bh,
      boolean forward) {
    boolean down = id.equals(pressedId);
    float d = bh * UFGMenuKit.LEAN / 2, size = Math.min(34, bh * .54f), base = y + bh / 2 + size * .33f;
    if (forward) {
      kit.leanShade(x + d, y, bw - 2 * d, bh, down ? 0xffff4257 : 0xfff01f39, down ? 0xffc8102a : 0xffb80c22, true);
      kit.glint(x + d, y, bw - 2 * d, bh);
      kit.headline(UFGMenuKit.up(label), x + 2 * d + 18, base, size, WHITE, bw - 4 * d - 56);
      kit.chevron(x + bw - 2 * d - 18, y + bh / 2, Math.min(12, bh * .2f), WHITE, false);
    } else {
      kit.leanShade(x + d, y, bw - 2 * d, bh, down ? 0xff5a5a68 : 0xf02d2d36, down ? 0xff3a3a45 : 0xf017171c, true);
      kit.chevron(x + 2 * d + 20, y + bh / 2, Math.min(12, bh * .2f), UFGMenuKit.RED, true);
      kit.headline(UFGMenuKit.up(label), x + 2 * d + 42, base, size, WHITE, bw - 4 * d - 56);
    }
    hit(id, "", x, y, bw, bh);
  }
  /** Tabs of a section: headlines on one line, the open one on red. */
  private void tabs(String id, String[] names, int on, float x, float y, float width, float height) {
    float tw = width / names.length, d = height * UFGMenuKit.LEAN / 2;
    kit.lean(x + d, y, width - 2 * d, height, 0xe017171c);
    for (int i = 0; i < names.length; i++) {
      float tx = x + i * tw;
      boolean down = id.equals(pressedId) && pressedValue.equals("" + i);
      if (i == on)
        kit.leanShade(tx + d, y, tw - 2 * d, height, 0xfff01f39, 0xffb80c22, true);
      else if (down)
        kit.lean(tx + d, y, tw - 2 * d, height, 0xff3a3a45);
      kit.headlineCenter(names[i], tx + tw / 2, y + height / 2 + 8, 24, i == on ? WHITE : 0xffb9b9c4, tw - 2 * d - 14);
      hit(id, "" + i, tx, y, tw, height);
    }
  }
  /** Row of a list: flat black sheet, a red mark when it is about the player's own side. */
  private void line(float x, float y, float width, float height, boolean mine, boolean down) {
    s.gradient(x, y, width, height, 3, down ? 0xffe5142e : mine ? 0xf03c1a22 : 0xe626262e, down ? 0xff8f0a1c : mine ? 0xe61b1518 : 0xe6151519, false);
    if (mine)
      s.rect(x, y, 5, height, 0, UFGMenuKit.RED);
  }
  private void prematchParams() {
    prematchBackdrop();
    s.rect(0, 0, w, h, 0, 0x9a060608);
    kit.headline("ПАРАМЕТРЫ МАТЧА", 34, 82, 60, WHITE, w - 80);
    String[] labels = {"Длительность", "Время суток", "Погода"};
    String[] values = {prematchMinutes(minutes), prematchLight(), prematchWeather()};
    float top = 124, rowH = Math.min(96, (h - top - 116) / 3), rw = w - 56, d = (rowH - 10) * UFGMenuKit.LEAN / 2;
    for (int i = 0; i < labels.length; i++) {
      float y = top + i * rowH, rh = rowH - 10;
      boolean down = "pm.row".equals(pressedId) && pressedValue.equals("" + i);
      kit.leanShade(28 + d, y, rw - 2 * d, rh, down ? 0xff5a5a68 : 0xf02d2d36, down ? 0xff3a3a45 : 0xf017171c, true);
      kit.lean(28 + d, y, 5, rh, UFGMenuKit.RED);
      kit.headline(UFGMenuKit.up(labels[i]), 28 + 2 * d + 26, y + rh / 2 + 12, 36, WHITE, rw * .5f);
      kit.headlineRight(UFGMenuKit.up(values[i]), w - 28 - 2 * d - 46, y + rh / 2 + 12, 36, MINT, rw * .36f);
      kit.chevron(w - 28 - 2 * d - 20, y + rh / 2, 11, WHITE, false);
      hit("pm.row", "" + i, 28, y, rw, rh);
    }
    navButton("pm.back", "Назад", 28, h - 92, 230, 66, false);
  }

  private void trainingHubOverlay(float W, float H) {
    hits.clear();
    // 2027.55: the drills on leaning cards in front of the training pitch, each with its mark.
    s.rect(0, 0, W, H, 0, UFGMenuKit.INK);
    s.photo("media/ui/menu_match.jpg", new float[] {0, W, W, 0}, new float[] {0, 0, H, H}, 1.05f + .05f * kit.drift(2), .5f, .3f);
    s.gradient(0, 0, W, H, 0, 0xe6060608, 0xb0060608, false);
    boolean backDown = "local.trainingHubClose".equals(pressedId);
    kit.lean(33, 26, 50, 46, backDown ? 0xffff4257 : UFGMenuKit.RED);
    kit.chevron(57, 49, 13, WHITE, true);
    hit("local.trainingHubClose", "", 22, 20, 70, 58);
    kit.headline("ТРЕНИРОВКА", 106, 70, 56, WHITE, W * .5f);

    // Substitutes in bibs (the training match): one quiet switch on the right.
    float sw = 52, sh = 26, sx = W - 34 - sw, sy = 36;
    kit.lean(sx, sy, sw, sh, trainingSubsBibs ? UFGMenuKit.RED : 0xff3a3a45);
    kit.lean(trainingSubsBibs ? sx + sw - 24 : sx + 4, sy + 4, 20, sh - 8, WHITE);
    String bibs = "Манишки у запасных";
    float bw = s.measure(bibs, 15, false);
    txt(bibs, sx - 16 - bw, sy + 18, 15, 0xffd6d6de, false);
    hit("local.trainingBibs", "", sx - 22 - bw, sy - 10, bw + sw + 28, sh + 20);

    // mode ids: ufg::training::Mode (1 pass, 2 dribble, 3 shots, 4 FK, 5 penalty, 8 corner,
    // 6 attack practice = our team against the keeper, 7 match)
    final int[] modes = {1, 2, 3, 4, 5, 8, 6, 7};
    final String[] names = {"ПАСЫ", "ДРИБЛИНГ", "УДАРЫ", "ШТРАФНЫЕ", "ПЕНАЛЬТИ", "УГЛОВЫЕ", "АТАКА", "МАТЧ"};
    final String[] subs = {"Передачи по фишкам", "Обводка конусов", "Один на один с вратарём",
        "Выбор места и удар", "Удар с точки", "Подачи в штрафную", "Вся команда против вратаря",
        "Основа против запасных"};
    float top = 106, gap = 10, gw = W - 56, bottom = H - 26;
    int cols = W >= 720 ? 4 : 2, rows = (modes.length + cols - 1) / cols;
    float cw = (gw - gap * (cols - 1)) / cols, ch = Math.min(260, (bottom - top - gap * (rows - 1)) / rows);
    for (int i = 0; i < modes.length; i++) {
      int col = i % cols;
      float e = kit.enter(i, 380), x = 28 + col * (cw + gap) + (1 - e) * 140, y = top + (i / cols) * (ch + gap);
      String hid = "train:" + modes[i];
      boolean down = hid.equals(pressedId), left = col > 0, right = col < cols - 1;
      float d = ch * UFGMenuKit.LEAN / 2;
      float[] xs = UFGMenuKit.cutX(x, cw, ch, left, right), ys = UFGMenuKit.leanY(y, ch);
      s.shade(xs, ys, down ? 0xffff4257 : 0xe8303039, down ? 0xffb80c22 : 0xe8121217, true);
      s.polygon(new float[] {xs[0], xs[0] + 5, xs[3] + 5, xs[3]}, ys, UFGMenuKit.RED);
      float ik = Math.min(74, ch * .38f);
      drillIcon(i, x + (left ? d : 0) + 26, y + 22, ik, down ? WHITE : MINT);
      float tx = x - (left ? d : 0) + (left ? 24 : 26) + (left ? ch * UFGMenuKit.LEAN * .28f : 0), max = cw - 44;
      kit.headline(names[i], tx, y + ch - 46, 40, WHITE, max);
      fit(subs[i], tx - 4, y + ch - 20, 15, down ? 0xffffdfe2 : 0xffc9c9d1, false, max);
      hit(hid, "", Math.min(x, W - 28 - cw), y, cw, ch);
    }
  }

  /** Thin single-colour line icons for the training cards. */
  private void drillIcon(int i, float x, float y, float size, int c) {
    float k = size / 40f, cx = x + size / 2, cy = y + size / 2, wt = Math.max(1.6f, 2.2f * k);
    switch (i) {
      case 0:  // two players and the pass between them
        s.circle(x + 7 * k, cy + 8 * k, 4.5f * k, c);
        s.circle(x + 33 * k, cy - 8 * k, 4.5f * k, c);
        s.line(x + 12 * k, cy + 5 * k, x + 28 * k, cy - 5 * k, c, wt);
        break;
      case 1:  // slalom
        for (int j = 0; j < 3; j++) {
          float px = x + (6 + 14 * j) * k;
          s.line(px - 4 * k, cy + 9 * k, px, cy - 7 * k, c, wt);
          s.line(px, cy - 7 * k, px + 4 * k, cy + 9 * k, c, wt);
        }
        break;
      case 2:  // target
        s.oval(cx - 16 * k, cy - 16 * k, 32 * k, 32 * k, c, wt);
        s.circle(cx, cy, 4 * k, c);
        break;
      case 3:  // wall and the curling arc
        for (int j = 0; j < 3; j++) s.rect(x + (6 + 10 * j) * k, cy + 2 * k, 6 * k, 14 * k, 2 * k, c);
        s.arc(cx, cy + 2 * k, 18 * k, 180, c, wt);
        break;
      case 4:  // goal and spot
        s.stroke(x + 2 * k, y + 4 * k, 36 * k, 20 * k, 1, c, wt);
        s.circle(cx, y + 34 * k, 3.5f * k, c);
        break;
      case 5:  // corner flag
        s.line(x + 8 * k, y + 38 * k, x + 8 * k, y + 2 * k, c, wt);
        s.line(x + 8 * k, y + 2 * k, x + 26 * k, y + 9 * k, c, wt);
        s.line(x + 26 * k, y + 9 * k, x + 8 * k, y + 16 * k, c, wt);
        s.arc(x + 8 * k, y + 38 * k, 14 * k, 90, c, wt);
        break;
      case 6:  // arrow into the goal
        s.stroke(x + 22 * k, y + 6 * k, 16 * k, 28 * k, 1, c, wt);
        s.line(x + 2 * k, cy, x + 18 * k, cy, c, wt);
        s.line(x + 12 * k, cy - 6 * k, x + 18 * k, cy, c, wt);
        s.line(x + 12 * k, cy + 6 * k, x + 18 * k, cy, c, wt);
        break;
      default:  // pitch
        s.stroke(x + 2 * k, y + 6 * k, 36 * k, 28 * k, 2 * k, c, wt);
        s.line(cx, y + 6 * k, cx, y + 34 * k, c, wt);
        s.oval(cx - 6 * k, cy - 6 * k, 12 * k, 12 * k, c, wt);
        break;
    }
  }
}
