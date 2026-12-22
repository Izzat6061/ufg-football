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
  static final int BG = 0xff050a14, PANEL = 0xeb0b1526, SOFT = 0xe6112038, WHITE = 0xfff4f8ff,
                   MUTED = 0xff8fa8c4, LIME = 0xff00e5ff, MINT = 0xff00d4ff, BLUE = 0xff1976ff;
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
    s.rect(x, y, width, height, 4, color);
    s.stroke(x, y, width, height, 4, 0x254f91ba, 1);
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
    float d = back ? -1 : 1;
    s.line(x - d * 5, y - 8, x + d * 3, y, color, 2.5f);
    s.line(x + d * 3, y, x - d * 5, y + 8, color, 2.5f);
  }
  private void button(String id, String value, String label, float x, float y, float width,
      float height, boolean primary) {
    float r = Math.min(12, height / 2);
    if (primary) {
      s.rect(x - 1, y - 1, width + 2, height + 2, r + 1, 0x5579d7fa);
      s.gradient(x, y, width, height, r, 0xff3fb0ec, 0xff1d6fae, true);
      s.rect(x + 6, y + 3, width - 12, height * .38f, r, 0x22ffffff);
    } else {
      s.gradient(x, y, width, height, r, 0xf21a3654, 0xf00b1a2c, true);
      s.stroke(x, y, width, height, r, 0x38ffffff, 1);
    }
    if (id.equals(pressedId))
      s.rect(x, y, width, height, r, 0x5048c5ff);
    fit(label, x + 22, y + height / 2 + 8, 22, WHITE, true, width - 64);
    arrow(x + width - 26, y + height / 2, WHITE, false);
    hit(id, value, x, y, width, height);
  }
  void render(Surface surface, UFGMobileModel data, float width, float height) {
    renderContent(surface, data, width, height);
    if (prematch > 0 && ("teams".equals(data.kind) || "competitions".equals(data.kind)))
      prematchLayer();
    if (data.forfeitConfirm) {
      hits.clear();
      s.rect(0, 0, w, h, 0, 0xb8000710);
      float x = w * .22f, bw = w * .56f, y = h * .31f;
      box(x, y, bw, 206, 0xff0c2034);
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
    if ("trailer".equals(data.kind)) {
      trailer();
      return;
    }
    if ("playing".equals(data.kind)) {
      if (data.trainingDrill)
        return;  // 2027.47: a training drill has no teams, score or clock (UFGTrainingOverlay)
      if (data.introRunning())
        presentation();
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
        && !"playing".equals(kind) && !"transition".equals(kind) && !"result".equals(kind)
        && !"breakStats".equals(kind) && !"breakHub".equals(kind);
  }
  private void menuBackdrop() {
    // PES 2018 / eFootball 26 broadcast backdrop: deep obsidian-navy grade, angled ribbons,
    // electric cyan accent line, and a subtle sweeping floodlight sheen.
    boolean home = "home".equals(model.kind);
    s.rect(0, 0, w, h, 0, 0xff050a14);
    s.imageCover("ufg_splash.png", 0, 0, w, h);
    s.gradient(0, 0, w, h, 0, 0xec060f1e, home ? 0x6a091830 : 0xb8081428, false);
    s.gradient(0, 0, w, h * .42f, 0, 0x440072ff, 0x00000000, true);
    // Bold geometric broadcast ribbons (eFootball signature)
    s.polygon(new float[] {w * .52f, w * .68f, w * .44f, w * .28f},
        new float[] {0, 0, h, h}, 0x0d00d4ff);
    s.polygon(new float[] {w * .74f, w * .84f, w * .66f, w * .56f},
        new float[] {0, 0, h, h}, 0x0b1976ff);
    float sweep = ((timeMs % 7000L) / 7000f) * (w + 260) - 130;
    s.polygon(new float[] {sweep, sweep + 70, sweep - 100, sweep - 170},
        new float[] {0, 0, h, h}, 0x08ffffff);
    s.gradient(0, h * .58f, w, h * .42f, 0, 0x00040812, 0xe8040812, true);
    s.gradient(0, 0, w, 96, 0, 0xc8040812, 0x00040812, true);
    // Razor-sharp top navigation divider
    s.rect(0, 76, w, 1, 0, 0x2200d4ff);
    s.gradient(28, 75, Math.min(340, w * .38f), 2.5f, 1, 0xff00e5ff, 0x000072ff, false);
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
    // Sleek angled accent + broadcast brand lockup
    s.polygon(new float[] {28, 34, 28, 22}, new float[] {22, 22, 54, 54}, MINT);
    txt("UFG", 42, 51, 34, WHITE, true);
    s.polygon(new float[] {124, 128, 122, 118}, new float[] {26, 26, 52, 52}, 0x9000d4ff);
    wordmark(140, 47, 14);
    if ("market".equals(model.kind) && !help && !graphics && picking == 0) {
      fit("ТРАНСФЕРНЫЙ РЫНОК", w - 410, 50, 22, WHITE, true, 382);
      return;
    }
    if (!"boot".equals(model.kind) && !"loading".equals(model.kind)) {
      boolean back = graphics || help || picking != 0 || !"home".equals(model.kind);
      if (back) {
        s.gradient(28, 98, 60, 46, 10, 0xf0132440, 0xf0091426, true);
        s.stroke(28, 98, 60, 46, 10, 0x5500d4ff, 1.1f);
        arrow(59, 121, WHITE, true);
        hit("local.back", "", 28, 98, 60, 46);
      }
      if (graphics || help || !"home".equals(model.kind)) {
        fit(title(), back ? 108 : 28, 130, 26, WHITE, true, w - 160);
        s.rect(back ? 108 : 28, 139, Math.min(180, w * .2f), 2.5f, 1, MINT);
      }
    }
  }
  private void wordmark(float x, float baseline, float size) {
    // "FOOTBALL" in spaced capitals with a mint underline, then a gold "2027" badge.
    String name = "FOOTBALL";
    float start = x;
    for (int i = 0; i < name.length(); i++) {
      String letter = name.substring(i, i + 1);
      txt(letter, x, baseline, size, WHITE, true);
      x += s.measure(letter, size, true) + size * .14f;
    }
    s.gradient(start, baseline + size * .32f, x - start, Math.max(1.5f, size * .1f), 0, MINT,
        0x0079d7fa, false);
    float bw = s.measure("2027", size, true) + size * .9f, bh = size * 1.45f;
    float bx = x + size * .5f, by = baseline - size * 1.05f;
    s.gradient(bx, by, bw, bh, bh * .3f, 0xffffd66b, 0xffe0a32b, true);
    center("2027", bx + bw / 2, baseline, size, 0xff1a1204, true, bw);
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
      s.stroke(x - 12, y - 12, 24, 24, 12, color, 2);
      for (int i = 0; i < 8; i++) {
        double a = i * Math.PI / 4;
        s.line(x + (float) Math.cos(a) * 13, y + (float) Math.sin(a) * 13,
            x + (float) Math.cos(a) * 17, y + (float) Math.sin(a) * 17, color, 2);
      }
    }
  }
  /** Stylised match ball: white sphere, dark centre panel and five seams, studio lighting. */
  private void heroBall(float cx, float cy, float r) {
    s.circle(cx + r * .06f, cy + r * 1.08f, r * .78f, 0x30000000);  // floor shadow
    s.circle(cx, cy, r * 1.04f, 0x5079d7fa);
    s.circle(cx, cy, r, 0xffe9eef3);
    s.circle(cx - r * .12f, cy - r * .14f, r * .86f, 0xfff7f9fb);
    float[] px = new float[5], py = new float[5];
    for (int i = 0; i < 5; i++) {
      double a = -Math.PI / 2 + i * 2 * Math.PI / 5;
      px[i] = cx + (float) Math.cos(a) * r * .30f;
      py[i] = cy + (float) Math.sin(a) * r * .30f;
    }
    s.polygon(px, py, 0xff0d1a2a);
    for (int i = 0; i < 5; i++) {
      double a = -Math.PI / 2 + i * 2 * Math.PI / 5;
      float ex = cx + (float) Math.cos(a) * r * .62f, ey = cy + (float) Math.sin(a) * r * .62f;
      s.line(px[i], py[i], ex, ey, 0xff27384a, Math.max(2, r * .03f));
      float[] qx = new float[5], qy = new float[5];
      for (int k = 0; k < 5; k++) {
        double b = a + Math.PI + k * 2 * Math.PI / 5;
        float d = r * .18f;
        qx[k] = cx + (float) Math.cos(a) * r * .86f + (float) Math.cos(b) * d;
        qy[k] = cy + (float) Math.sin(a) * r * .86f + (float) Math.sin(b) * d;
      }
      s.polygon(qx, qy, 0xff0d1a2a);
    }
    s.circle(cx - r * .38f, cy - r * .42f, r * .16f, 0x60ffffff);  // specular
    s.oval(cx - r, cy - r, r * 2, r * 2, 0x9079d7fa, Math.max(2, r * .02f));
  }
  private void home() {
    // PES 2018 / eFootball 26 Championship Hub: left primary match/modes deck + right training card.
    if (trainingHubOpen) {
      trainingHubOverlay(w, h);
      return;
    }
    float pad = 26, top = 92, gap = 12;
    float colW = Math.min(w * .58f, 706);
    float rx = pad + colW + 16, rw = w - rx - pad;

    // Subtle atmospheric glows
    s.circle(rx + rw * .5f, h * .36f, Math.min(rw, h) * .45f, 0x1000d4ff);
    s.circle(pad + colW * .30f, top + 110, 190, 0x0d1976ff);

    // === HERO CARD: МАТЧ (competitions) ===
    float heroH = 198;
    boolean heroDown = "competitions".equals(pressedId);
    s.rect(pad - 1, top - 1, colW + 2, heroH + 2, 14, heroDown ? 0xc000e5ff : 0x5500d4ff);
    s.gradient(pad, top, colW, heroH, 13, heroDown ? 0xfa12498a : 0xfa091c38, 0xf8040a16, false);
    // Bold angled eFootball broadcast slashes
    s.polygon(new float[] {pad + colW * .54f, pad + colW, pad + colW, pad + colW * .42f},
        new float[] {top, top, top + heroH, top + heroH}, 0x220068ff);
    s.polygon(new float[] {pad + colW * .48f, pad + colW * .52f, pad + colW * .40f, pad + colW * .36f},
        new float[] {top, top, top + heroH, top + heroH}, 0x2800e5ff);
    s.rect(pad, top, Math.min(220, colW * .36f), 4, 2, MINT);
    // Tactical blueprint pitch on right side
    float px = pad + colW * .56f, py = top + 28, pw = colW * .38f, ph = heroH - 56;
    int pitchLine = 0x3800e5ff;
    s.stroke(px, py, pw, ph, 5, pitchLine, 1.4f);
    s.line(px + pw / 2, py, px + pw / 2, py + ph, pitchLine, 1.4f);
    s.oval(px + pw / 2 - ph * .18f, py + ph * .32f, ph * .36f, ph * .36f, pitchLine, 1.4f);
    s.stroke(px, py + ph * .27f, pw * .16f, ph * .46f, 0, pitchLine, 1.3f);
    s.stroke(px + pw * .84f, py + ph * .27f, pw * .16f, ph * .46f, 0, pitchLine, 1.3f);
    // Crisp championship tag
    pill(pad + 22, top + 20, 126, 22, 0x3800e5ff, "СЕЗОН 2027", 11, 0xffffd54f);
    fit("МАТЧ", pad + 22, top + 114, 58, WHITE, true, colW * .52f);
    fit("Лиги · кубки · турниры · 1v1", pad + 24, top + 148, 15, 0xffa8c8e8, false, colW * .53f);
    float bx = pad + colW - 42, by = top + heroH - 40;
    s.circle(bx, by, 23, BLUE);
    s.oval(bx - 23, by - 23, 46, 46, 0x9000e5ff, 1.4f);
    arrow(bx + 1, by, WHITE, false);
    hit("competitions", "", pad, top, colW, heroH);

    // === 3 MODE CARDS: КАРЬЕРА, ТРАНСФЕРЫ, КОМНАТА ===
    // 2027.51: «КУБОК НАЦИЙ» opens the national-teams cup directly.
    String[] ids = {"nations_cup", "career", "market", "room"};
    String[] labels = {"КУБОК НАЦИЙ", "КАРЬЕРА", "ТРАНСФЕРЫ", "КОМНАТА"};
    String[] subs = {"16 сборных", "Игрок и тренер", "Покупка звёзд", "Wi-Fi 1 vs 1"};
    String[] tags = {"NEW", "ПУТЬ", "РЫНОК", "LAN"};
    int[] accents = {NATIONS_GOLD, 0xffffd54f, 0xff00e676, 0xff00e5ff};
    int[] icons = {-1, 1, 0, 3};
    float ty = top + heroH + gap, tileH = 148, tileW = (colW - gap * 3) / 4;
    for (int i = 0; i < 4; i++) {
      float x = pad + i * (tileW + gap);
      boolean down = ids[i].equals(pressedId);
      s.gradient(x, ty, tileW, tileH, 12, down ? 0xf8153358 : 0xf20b182c, 0xf4050b16, true);
      s.stroke(x, ty, tileW, tileH, 12, down ? accents[i] : alpha(accents[i], .40f), 1.2f);
      s.rect(x + 14, ty, tileW - 28, 3.5f, 1.5f, accents[i]);
      s.polygon(new float[] {x + tileW * .66f, x + tileW, x + tileW, x + tileW * .48f},
          new float[] {ty, ty, ty + tileH, ty + tileH}, alpha(accents[i], .06f));
      if (icons[i] < 0) {
        s.gradient(x + 1, ty + 1, tileW - 2, tileH * .62f, 11, 0x40b8243c, 0x00000000, true);
        float em = Math.min(84, tileH * .58f);
        if (!s.image(NATIONS_EMBLEM, x + tileW / 2 - em / 2, ty + 54 - em / 2, em, em))
          nationsFan(x + tileW / 2, ty + 56, Math.min(58, tileW * .36f), new String[] {"ARG", "UZB", "ESP"});
        pill(x + tileW - 50, ty + 10, 40, 18, accents[i], tags[i], 9.5f, 0xff1a0c00);
      } else {
        s.circle(x + 34, ty + 42, 22, alpha(accents[i], .16f));
        s.oval(x + 12, ty + 20, 44, 44, alpha(accents[i], .42f), 1.1f);
        modeIcon(icons[i], x + 34, ty + 42, accents[i]);
        float tagW = Math.max(46, tags[i].length() * 8.5f + 18);
        pill(x + tileW - 14 - tagW, ty + 16, tagW, 20, alpha(accents[i], .18f), tags[i], 10, accents[i]);
      }
      fit(labels[i], x + 15, ty + tileH - 36, labels[i].length() > 10 ? 15 : 17, WHITE, true, tileW - 24);
      fit(subs[i], x + 15, ty + tileH - 16, 12, MUTED, false, tileW - 28);
      hit(ids[i], "", x, ty, tileW, tileH);
    }

    // === BOTTOM ACTION BAR: БЫСТРЫЙ МАТЧ + СОСТАВ ===
    float by2 = ty + tileH + gap, barH = Math.max(60, Math.min(78, h - 22 - by2));
    float quickW = colW * .65f;
    boolean quickDown = "quick_match".equals(pressedId);
    s.gradient(pad, by2, quickW, barH, 12, quickDown ? 0xff00b8ff : 0xff0072ff, 0xff003a99, false);
    s.stroke(pad, by2, quickW, barH, 12, 0x9000e5ff, 1.3f);
    s.rect(pad, by2 + 12, 4, barH - 24, 2, 0xffffd54f);
    UFGMobileModel.Team ht = model.teams.isEmpty() ? null : model.team(home);
    UFGMobileModel.Team at = model.teams.isEmpty() ? null : model.team(away);
    float cs = Math.max(26, barH - 28), cx = pad + quickW - 36 - cs * 2 - 28;
    if (ht != null && at != null) {
      crest(ht, cx, by2 + (barH - cs) / 2, cs);
      center("VS", cx + cs + 14, by2 + barH / 2 + 5, 12, 0xffffd54f, true, 28);
      crest(at, cx + cs + 28, by2 + (barH - cs) / 2, cs);
    }
    fit("БЫСТРЫЙ МАТЧ", pad + 20, by2 + barH / 2 + 7, 20, WHITE, true,
        (ht != null && at != null ? cx : pad + quickW - 30) - pad - 30);
    arrow(pad + quickW - 20, by2 + barH / 2, WHITE, false);
    hit("quick_match", "", pad, by2, quickW, barH);

    float teamX = pad + quickW + gap, teamW = colW - quickW - gap;
    boolean teamDown = "team".equals(pressedId);
    s.gradient(teamX, by2, teamW, barH, 12, teamDown ? 0xf8194066 : 0xf20d1d34, 0xf2050c18, true);
    s.stroke(teamX, by2, teamW, barH, 12, 0x5500e5ff, 1.2f);
    fit("СОСТАВ", teamX + 18, by2 + barH / 2 + 7, 19, WHITE, true, teamW - 50);
    arrow(teamX + teamW - 20, by2 + barH / 2, MINT, false);
    hit("team", "", teamX, by2, teamW, barH);

    // === RIGHT HUB: чистая карточка «ТРЕНИРОВКА» в стиле eFootball ===
    if (rw >= 240) {
      float panelH = (by2 + barH) - top;
      boolean trDown = "local.trainingHub".equals(pressedId);
      s.gradient(rx, top, rw, panelH, 14, trDown ? 0xf811314d : 0xf40a182d, 0xf4040a14, true);
      s.stroke(rx, top, rw, panelH, 14, alpha(MINT, trDown ? .95f : .58f), 1.4f);
      s.rect(rx + 18, top, rw - 36, 4, 2, MINT);
      s.polygon(new float[] {rx + rw * .42f, rx + rw, rx + rw, rx + rw * .22f},
          new float[] {top, top, top + panelH, top + panelH}, 0x0c00e5ff);
      heroBall(rx + rw * .50f, top + panelH * .27f, Math.min(44, rw * .14f));
      center("ТРЕНИРОВКА", rx + rw / 2, top + panelH * 0.54f, 26, WHITE, true, rw - 32);
      center("Стандарты · дриблинг · пас", rx + rw / 2, top + panelH * 0.62f, 13, MUTED, false, rw - 32);
      float btnY = top + panelH - 72;
      s.gradient(rx + 22, btnY, rw - 44, 48, 10, 0xff00e5ff, 0xff0095ff, false);
      s.stroke(rx + 22, btnY, rw - 44, 48, 10, 0x80ffffff, 1f);
      center("ОТКРЫТЬ", rx + rw / 2 - 8, btnY + 30, 15, 0xff040c18, true, rw - 84);
      arrow(rx + rw / 2 + 44, btnY + 24, 0xff040c18, false);
      hit("local.trainingHub", "", rx, top, rw, panelH);
    }

    // Settings gear button (top-right, exact original hit zone)
    float gearX = w - 52, gearY = 44;
    s.circle(gearX, gearY, 21, "settings".equals(pressedId) ? 0xff164470 : 0xe60c1b32);
    s.oval(gearX - 21, gearY - 21, 42, 42, 0x5500e5ff, 1.2f);
    modeIcon(4, gearX, gearY, WHITE);
    hit("settings", "", w - 96, 10, 88, 70);
  }
  private void room() {
    boolean lost = "roomLost".equals(model.kind);
    float x = 28, y = 175, width = w - 56;
    box(x, y, width, 82, PANEL);
    fit(lost ? "СОЕДИНЕНИЕ ПРЕРВАНО" : "1 VS 1 · ДРУЖЕСКИЙ МАТЧ", x + 24, y + 33, 24, WHITE, true,
        width - 48);
    fit("Оба телефона должны быть в одном Wi-Fi / точке доступа", x + 24, y + 62, 16, MUTED, false,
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
    s.gradient(x, y, width, height, 14, 0xf2163252, 0xf00a1626, true);
    s.stroke(x, y, width, height, 14, 0x30ffffff, 1);
  }
  /** Card tinted with the club's colours: a coloured band on top fading into the dark card. */
  private void clubCard(UFGMobileModel.Team club, float x, float y, float width, float height) {
    int c1 = club != null ? club.colour1 : BLUE, c2 = club != null ? club.colour2 : MINT;
    s.gradient(x, y, width, height, 14, alpha(c1, .55f), 0xf00a1626, true);
    s.gradient(x, y + height * .35f, width, height * .65f, 0, 0x00000000, 0xc0050c18, true);
    s.stroke(x, y, width, height, 14, alpha(c1, .7f), 1.2f);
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
    float segX = 28, segW = Math.min(w - 56 - 230, 820), segY = 158, segH = 44, tabW = segW / tabs.length;
    s.rect(segX, segY, segW, segH, segH / 2, 0xd00a1626);
    s.stroke(segX, segY, segW, segH, segH / 2, 0x30ffffff, 1);
    for (int i = 0; i < tabs.length; i++) {
      boolean on = careerTab == i;
      if (on)
        s.rect(segX + i * tabW + 3, segY + 3, tabW - 6, segH - 6, (segH - 6) / 2, BLUE);
      center(tabs[i], segX + i * tabW + tabW / 2, segY + segH / 2 + 5, 13.5f, on ? WHITE : MUTED, true,
          tabW - 10);
      hit("local.careerTab", "" + i, segX + i * tabW, segY, tabW, segH);
    }
    // Day strip on the right of the tabs.
    float dx = w - 28 - 210;
    s.rect(dx, segY, 210, segH, segH / 2, c.daysToMatch == 0 ? 0xff1f7a46 : 0xd00a1626);
    s.stroke(dx, segY, 210, segH, segH / 2, 0x30ffffff, 1);
    center(c.daysToMatch == 0 ? "СЕГОДНЯ МАТЧ"
            : c.daysToMatch == 1 ? "МАТЧ ЗАВТРА" : "МАТЧ ЧЕРЕЗ " + c.daysToMatch + " ДНЯ",
        dx + 105, segY + segH / 2 + 5, 13.5f, WHITE, true, 196);
    float qw = s.measure(UFGRussian.text("Завершить карьеру"), 15, true) + 36;
    s.rect(w - 28 - qw, 104, qw, 36, 18, "local.careerQuit".equals(pressedId) ? 0xff6a1e2a : 0x30ffffff);
    s.stroke(w - 28 - qw, 104, qw, 36, 18, 0x50ff8a95, 1);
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
      int[] accents = {0xff2fd27a, 0xff79d7fa};
      int[] icons = {3, 2};
      float cw = (w - 74) / 2, ch = bottom - top - 60;
      for (int i = 0; i < 2; i++) {
        float x = 28 + i * (cw + 18);
        boolean down = "local.careerMode".equals(pressedId);
        s.gradient(x, top, cw, ch, 16, i == 0 ? 0xf21c5a3c : 0xf2183c64, 0xf0081322, true);
        s.stroke(x, top, cw, ch, 16, down ? MINT : 0x3affffff, 1);
        s.rect(x + 18, top, cw - 36, 4, 2, accents[i]);
        s.circle(x + 70, top + 80, 42, alpha(accents[i], .18f));
        modeIcon(icons[i], x + 70, top + 80, accents[i]);
        fit(titles[i], x + 30, top + 175, 34, WHITE, true, cw - 60);
        List<String> lines = wrap(notes[i], 17, cw - 60);
        for (int k = 0; k < Math.min(4, lines.size()); k++)
          txt(lines.get(k), x + 30, top + 212 + k * 25, 17, 0xffc9dced, false);
        pill(x + 30, top + ch - 56, 150, 34, accents[i], "НАЧАТЬ", 15, 0xff07101e);
        hit("local.careerMode", "" + (i + 1), x, top, cw, ch);
      }
      chip("career_owner", "", "Карьера владельца клуба", 28, bottom - 40, 330, 42, false);
      return;
    }
    // Footballer position.
    txt("ВЫБЕРИТЕ ПОЗИЦИЮ", 28, top + 8, 16, MINT, true);
    float cw = (w - 56 - 3 * 16) / 4, ch = bottom - top - 40;
    int[] accents = {0xffff8a5b, 0xffffc65a, 0xff79d7fa, 0xff52d99b};
    for (int i = 0; i < 4; i++) {
      float x = 28 + i * (cw + 16), y = top + 26;
      card(x, y, cw, ch);
      s.rect(x + 16, y, cw - 32, 4, 2, accents[i]);
      // Small pitch with the position dot.
      float px = x + 22, py = y + 30, pw = cw - 44, ph = Math.min(150, ch * .4f);
      s.rect(px, py, pw, ph, 8, 0xff17583a);
      s.stroke(px, py, pw, ph, 8, 0x60ffffff, 1.2f);
      s.line(px + pw / 2, py, px + pw / 2, py + ph, 0x60ffffff, 1.2f);
      float[][] dots = {{.85f, .5f}, {.75f, .18f}, {.55f, .5f}, {.2f, .5f}};
      s.circle(px + pw * dots[i][0], py + ph * dots[i][1], 11, accents[i]);
      fit(CAREER_ROLE_NAMES[i], x + 22, py + ph + 44, 22, WHITE, true, cw - 44);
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
      trophy(x + width / 2, y + height * .30f, 40, c.place == 1 ? 0xffffd66b : 0xffc9d8e8);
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
      int tone = r == 'W' ? 0xff2f9e63 : r == 'L' ? 0xffc2414e : 0xff6f7f90;
      s.rect(fx + i * 22, sy + 9, 18, 18, 4, tone);
      center(r == 'W' ? "В" : r == 'L' ? "П" : "Н", fx + i * 22 + 9, sy + 23, 11, WHITE, true, 16);
    }
    String meta = (c.scoutPlace > 0 ? c.scoutPlace + "-е место" : "") + (c.scoutRating > 0 ? "  ·  сила " + c.scoutRating : "");
    txt(meta, x + width - 18 - s.measure(UFGRussian.text(meta), 12, false), sy + 22, 12, 0xffc9dced, false);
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
          s.rect(tx, ty, tw, 34, 17, on ? 0xffeff7ff : 0x24ffffff);
          center(talks[i], tx + tw / 2, ty + 23, 14, on ? BG : WHITE, true, tw - 8);
          hit("career_talk", "" + i, tx, ty, tw, 34);
        }
        button("career_play", "", "НА МАТЧ", x + 18, by - 58, width - 36, 52, true);
        float sw = width - 36;
        s.rect(x + 18, by + 4, sw, 40, 20, "career_sim".equals(pressedId) ? 0x40ffffff : 0x1effffff);
        center("Узнать только счёт", x + 18 + sw / 2, by + 30, 15, 0xffc9dced, true, sw - 20);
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
      txt(lines.get(i), x + 18, y + 96 + i * 23, 16, 0xffd5e4f2, false);
    float bh = 48, gap = 10, by = y + height - 18 - c.eventChoices.size() * (bh + gap) + gap;
    for (int i = 0; i < c.eventChoices.size(); i++) {
      float yy = by + i * (bh + gap);
      boolean first = i == 0;
      s.rect(x + 18, yy, width - 36, bh, 12, first ? 0xff245f8a : 0x26ffffff);
      s.stroke(x + 18, yy, width - 36, bh, 12, first ? 0x8079d7fa : 0x30ffffff, 1);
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
      s.rect(x + 14, ry, width - 28, 60, 10, 0x1effffff);
      crest(t, x + 24, ry + 10, 40);
      fit(o[1], x + 74, ry + 26, 16, WHITE, true, width - 200);
      fit(t == null ? "" : t.league, x + 74, ry + 46, 12, MUTED, false, width - 200);
      s.gradient(x + width - 110, ry + 12, 86, 36, 18, 0xff3fb0ec, 0xff1d6fae, true);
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
        txt(l, x + 18, ly, 14, 0xffd5e4f2, false);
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
    int tier = c.overall >= 80 ? 0xffe0bf62 : c.overall >= 70 ? 0xffb9c6d2 : 0xffc58a55;
    s.gradient(x + 16, top + 16, 104, 120, 10, alpha(tier, .45f), 0xff0a1a2c, true);
    s.stroke(x + 16, top + 16, 104, 120, 10, tier, 1.5f);
    center("" + c.overall, x + 68, top + 82, 46, WHITE, true, 96);
    center(careerRoleName(c.role).toUpperCase(Locale.ROOT), x + 68, top + 116, 11, tier, true, 96);
    fit(c.name, x + 134, top + 46, 22, WHITE, true, colA - 150);
    UFGMobileModel.Team club = model.team(c.club);
    if (club != null)
      crest(club, x + 134, top + 62, 28);
    fit(c.clubName, x + 170, top + 82, 15, 0xffc9dced, false, colA - 186);
    fit(c.age + " лет · №" + (c.role.equals("CF") ? 9 : c.role.equals("CB") ? 4 : c.role.equals("CM") ? 8 : 7),
        x + 134, top + 112, 14, 0xffc9dced, false, colA - 150);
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
      s.rect(tx, sy, tw, 52, 10, 0x22ffffff);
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
        s.rect(x, y, cw, ch, 14, 0x60050c18);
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
    fit("Голевые передачи в сезоне: " + c.seasonAssists, 46, top + 194, 17, 0xffc9dced, false, bw);
    fit("Последняя оценка: " + (c.lastRating > 0 ? (c.lastRating / 10) + "." + (c.lastRating % 10) : "—"),
        46, top + 226, 17, 0xffc9dced, false, bw);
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
      txt(rows[i][0], x2 + 18, ry, 17, 0xffc9dced, false);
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
      s.rect(38, y + 3, lw - 20, rowH - 6, 8, next ? 0xc0245677 : (i % 2 == 0 ? 0x18ffffff : 0x10ffffff));
      txt("" + f[0], 50, y + 28, 13, MUTED, true);
      UFGMobileModel.Team a = model.team(f[1]), b = model.team(f[2]);
      float mid = 28 + lw / 2;
      fit(a == null ? "" : a.name, 80, y + 28, 15, f[1] == c.club ? WHITE : 0xffc9dced, f[1] == c.club,
          mid - 130);
      crest(a, mid - 72, y + 9, 26);
      String score = f[5] == 1 ? f[3] + " : " + f[4] : "—";
      int res = f[5] == 0 ? 0 : (f[1] == c.club ? f[3] - f[4] : f[4] - f[3]);
      int tone = f[5] == 0 ? 0x30ffffff : res > 0 ? 0xff2f9e63 : res < 0 ? 0xffc2414e : 0xff6f7f90;
      pill(mid - 38, y + 9, 76, 26, tone, score, 14, WHITE);
      crest(b, mid + 46, y + 9, 26);
      fit(b == null ? "" : b.name, mid + 80, y + 28, 15, f[2] == c.club ? WHITE : 0xffc9dced, f[2] == c.club,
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
        s.rect(tx + 8, y, tw - 16, th - 2, 6, 0x6024536a);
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
        0xffc9dced, false, colA - 120);
    s.rect(x + 18, top + 106, colA - 36, 50, 10, 0x22ffffff);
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
    s.gradient(28, top, pw, ph, 14, 0xff1d6b45, 0xff134a30, true);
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
      s.circle(dx, dy, 14, i == 0 ? 0xff3a2808 : 0xff16538a);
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
    int[] accents = {0xffff8a5b, 0xff79d7fa, 0xff52d99b, 0xffffc65a, 0xffb9a3ff};
    float gap = 14, cw = (w - 56 - gap * 4) / 5, ch = (bottom - top) * .55f;
    for (int i = 0; i < 5; i++) {
      float x = 28 + i * (cw + gap);
      boolean on = c.focus == i;
      s.gradient(x, top, cw, ch, 14, on ? alpha(accents[i], .55f) : 0xf2163252, 0xf00a1626, true);
      s.stroke(x, top, cw, ch, 14, on ? accents[i] : 0x30ffffff, on ? 2 : 1);
      s.rect(x + 14, top, cw - 28, 4, 2, accents[i]);
      fit(names[i], x + 16, top + 40, 18, WHITE, true, cw - 32);
      List<String> lines = wrap(notes[i], 14, cw - 32);
      for (int k = 0; k < Math.min(3, lines.size()); k++)
        txt(lines.get(k), x + 16, top + 70 + k * 20, 14, 0xffc9dced, false);
      if (on)
        pill(x + 16, top + ch - 44, 110, 28, accents[i], "ВЫБРАНО", 12, 0xff07101e);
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
    fit("Сила состава: " + c.clubRating, 46, top + 120, 16, 0xffc9dced, false, lw - 36);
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
      s.gradient(28 + lw - 104, oy + 2, 80, 32, 16, 0xff3fb0ec, 0xff1d6fae, true);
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
      s.rect(rx, ry, colW - 10, rowH - 4, 6, starter ? 0x3024536a : 0x10ffffff);
      txt(p[2], rx + 8, ry + 19, 13, starter ? MINT : MUTED, true);
      txt(UFGPositions.shortLabel(p[1]), rx + 40, ry + 19, 12, MUTED, true);
      fit(p[0], rx + 84, ry + 19, 14, starter ? WHITE : 0xffc9dced, starter, colW - 104);
    }
  }
  /** Live match (coach): a small "..." button in the corner opens the touchline calls. */
  boolean coachMenu;
  int coachCall = 1;
  long coachCallAt;
  private void coachCalls() {
    // Pause (top right) and the "..." button just left of it.
    s.circle(w - 50, 48, 24, 0xd0172f49);
    s.rect(w - 58, 38, 5, 20, 1, WHITE);
    s.rect(w - 47, 38, 5, 20, 1, WHITE);
    hit("pause", "", w - 82, 14, 64, 72);
    float mx = w - 114, my = 48;
    s.circle(mx, my, 24, coachMenu ? 0xffeff7ff : 0xd0172f49);
    for (int i = -1; i <= 1; i++)
      s.circle(mx + i * 8, my, 3.2f, coachMenu ? BG : WHITE);
    hit("local.coachMenu", "", mx - 30, 14, 60, 72);
    String[] labels = {"Оборона", "Баланс", "Атака"};
    int[] tones = {0xff2f6fd6, 0xff6f7f90, 0xffd9483b};
    if (coachMenu) {
      float bw = 190, bh = 48, x = w - 28 - bw, y = 84;
      s.rect(x - 8, y - 8, bw + 16, 3 * (bh + 8) + 8, 14, 0xe0071120);
      for (int i = 0; i < 3; i++) {
        float by = y + i * (bh + 8);
        boolean on = coachCall == i;
        s.rect(x, by, bw, bh, 12, on ? tones[i] : 0x22ffffff);
        s.circle(x + 22, by + bh / 2, 6, on ? WHITE : tones[i]);
        txt(labels[i], x + 40, by + bh / 2 + 7, 18, WHITE, on);
        hit("career_call", "" + i, x, by, bw, bh);
      }
    }
    // Short confirmation of the current call under the score.
    if (timeMs - coachCallAt < 2500 && coachCallAt > 0) {
      String text = "Указание: " + labels[coachCall];
      float tw = s.measure(UFGRussian.text(text), 16, true) + 40;
      s.rect((w - tw) / 2, 78, tw, 36, 18, alpha(tones[coachCall], .92f));
      center(text, w / 2, 102, 16, WHITE, true, tw - 10);
    }
  }
  private void careerSelect() {
    String[] ids = {"btn_ownercareer", "btn_mycoach", "btn_playercareer"};
    String[] titles = {"КЛУБ", "ТРЕНЕР", "ФУТБОЛИСТ"};
    String[] notes = {"Владелец: бюджет, трансферы, стадион", "Тактика, состав и результаты",
        "Один игрок: от новичка до звезды"};
    int[] accents = {0xffffc24a, 0xff79d7fa, 0xff2fd27a};
    int[] icons = {1, 2, 3};
    float cw = (w - 88) / 3, ty = 170, th = 240;
    for (int i = 0; i < 3; i++) {
      float x = 28 + i * (cw + 16);
      boolean enabled = false;
      for (UFGMobileModel.Item item : model.items)
        if (item.id.equals(ids[i]) && item.enabled)
          enabled = true;
      boolean down = ("item:" + ids[i]).equals(pressedId);
      s.gradient(x, ty, cw, th, 16, down ? 0xf2286f9e : 0xf2183454, 0xf0081322, true);
      s.stroke(x, ty, cw, th, 16, down ? MINT : 0x2affffff, 1);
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
          s.rect(x, 432, bw, 68, 12, 0x700c1d32);
          fit(label, x + 22, 474, 21, MUTED, true, bw - 45);
        }
        i++;
      }
  }
  // 2026.21.15 competitions, redesigned: themed tournament cards, league/club grids and a hub
  // with a next-match card, mini table, zoned standings, round-grouped calendar and honours.
  // Hit ids and values are unchanged (native routing).
  private void pill(float x, float y, float w_, float h_, int fill, String text, float size, int ink) {
    s.rect(x, y, w_, h_, h_ / 2, fill);
    center(text, x + w_ / 2, y + h_ / 2 + size * .36f, size, ink, true, w_ - 12);
  }
  private void trophy(float cx, float cy, float k, int c) {
    s.rect(cx - k * .55f, cy - k * .7f, k * 1.1f, k * .75f, k * .3f, c);
    s.stroke(cx - k * .95f, cy - k * .62f, k * .5f, k * .45f, k * .22f, c, Math.max(1.5f, k * .1f));
    s.stroke(cx + k * .45f, cy - k * .62f, k * .5f, k * .45f, k * .22f, c, Math.max(1.5f, k * .1f));
    s.rect(cx - k * .12f, cy + k * .05f, k * .24f, k * .4f, 0, c);
    s.rect(cx - k * .45f, cy + k * .45f, k * .9f, k * .18f, k * .06f, c);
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
      0xff8a5be0, 0xff2bb8c9, 0xffe07a2b, 0xffc94b8a};
  private void competitions() {
    int screen = model.competitionScreen;
    if (screen == 1) {
      String[] ids = {"nations", "champions", "league", "cup"};
      String[] names = {"КУБОК НАЦИЙ UFG", "ЛИГА ЧЕМПИОНОВ", "МОЯ ЛИГА", "КУБОК"};
      String[] notes = {"16 сборных мира", "Лучшие клубы Европы", "Чемпионат вашей страны",
          "Играй до финала"};
      int[][] colours = {{0xff7a1c2c, 0xff1c0710}, {0xff1a2a6c, 0xff0a1030}, {0xff1f7a46, 0xff0b2a1a},
          {0xffb8862a, 0xff3a2808}};
      float cw = (w - 56 - 18 * 3) / 4, top = 168, ch = h - top - 34;
      for (int i = 0; i < 4; i++) {
        float x = 28 + i * (cw + 18);
        boolean down = ids[i].equals(pressedId);
        s.rect(x - 1, top - 1, cw + 2, ch + 2, 14, 0x40ffffff);
        s.gradient(x, top, cw, ch, 13, colours[i][0], colours[i][1], true);
        if (i == 0) {  // the cup's emblem (2027.52), crests as a fallback
          s.circle(x + cw / 2, top + ch * .30f, cw * .40f, 0x18ffd27a);
          float em = Math.min(cw * .78f, ch * .46f);
          if (!s.image(NATIONS_EMBLEM, x + cw / 2 - em / 2, top + ch * .30f - em / 2, em, em))
            nationsFan(x + cw / 2, top + ch * .30f, Math.min(cw * .42f, ch * .30f),
                new String[] {"BRA", "UZB", "FRA"});
          s.rect(x, top, cw, 4, 2, NATIONS_GOLD);
        } else if (i == 1) {  // star ring
          for (int k = 0; k < 8; k++) {
            double a = k * Math.PI / 4;
            s.circle(x + cw / 2 + (float) Math.cos(a) * cw * .22f, top + ch * .34f + (float) Math.sin(a) * cw * .22f,
                4, 0xd0ffffff);
          }
          s.oval(x + cw / 2 - cw * .16f, top + ch * .34f - cw * .16f, cw * .32f, cw * .32f, 0x60ffffff, 2);
        } else if (i == 2) {  // mown pitch
          for (int k = 0; k < 6; k++)
            s.rect(x + 18, top + 28 + k * (ch * .55f / 6), cw - 36, ch * .55f / 12, 0, 0x12ffffff);
          s.stroke(x + 18, top + 28, cw - 36, ch * .55f, 4, 0x70ffffff, 1.5f);
          s.line(x + cw / 2, top + 28, x + cw / 2, top + 28 + ch * .55f, 0x70ffffff, 1.5f);
          s.oval(x + cw / 2 - 22, top + 28 + ch * .275f - 22, 44, 44, 0x70ffffff, 1.5f);
        } else
          trophy(x + cw / 2, top + ch * .30f, cw * .18f, 0xf0ffe3a0);
        s.gradient(x, top + ch * .55f, cw, ch * .45f, 0, 0x00000000, 0xb0000000, true);
        fit(names[i], x + 22, top + ch - 74, names[i].length() > 12 ? 20 : 25, WHITE, true, cw - 36);
        fit(notes[i], x + 22, top + ch - 46, 14, 0xd8ffffff, false, cw - 44);
        pill(x + 22, top + ch - 34 + 6, 104, 24, down ? WHITE : 0x40ffffff, "ИГРАТЬ", 12,
            down ? 0xff0b1420 : WHITE);
        hit("competition_type", ids[i], x, top, cw, ch);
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
        s.gradient(x, y, cw, rowH - 14, 10, alpha(hue, .40f), 0xe60c1d32, false);
        s.stroke(x, y, cw, rowH - 14, 10, 0x30ffffff, 1);
        s.rect(x, y + 10, 4, rowH - 34, 2, hue);
        fit(e.getValue(), x + 24, y + 36, 22, WHITE, true, cw - 90);
        fit(clubs.get(e.getKey()) + " клубов", x + 24, y + 60, 14, MUTED, false, cw - 90);
        arrow(x + cw - 30, y + (rowH - 14) / 2, WHITE, false);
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
        boolean down = ("competition_club").equals(pressedId);
        s.gradient(x, y, cw, rowH - 14, 12, 0xf2172f49, 0xf00a1626, true);
        s.stroke(x, y, cw, rowH - 14, 12, down ? MINT : 0x30ffffff, 1);
        s.circle(x + 52, y + (rowH - 14) / 2, 38, 0x14ffffff);
        crest(t, x + 22, y + (rowH - 14) / 2 - 30, 60);
        fit(t.name, x + 104, y + 50, 19, WHITE, true, cw - 120);
        fit(t.league == null ? "" : t.league, x + 104, y + 74, 13, MUTED, false, cw - 120);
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
    float segX = 28, segW = Math.min(w - 56, 640), segY = 158, segH = 42, tabW = segW / 4;
    s.rect(segX, segY, segW, segH, segH / 2, 0xd00a1626);
    s.stroke(segX, segY, segW, segH, segH / 2, 0x30ffffff, 1);
    for (int i = 0; i < 4; i++) {
      boolean on = competitionTab == i;
      if (on)
        s.rect(segX + i * tabW + 3, segY + 3, tabW - 6, segH - 6, (segH - 6) / 2, BLUE);
      center(tabs[i], segX + i * tabW + tabW / 2, segY + segH / 2 + 5, 13.5f, on ? WHITE : MUTED, true,
          tabW - 12);
      hit("local.competitionTab", "" + i, segX + i * tabW, segY, tabW, segH);
    }
    if (!model.notice.isEmpty())
      fit(model.notice, 28, h - 14, 14, 0xffffbd90, false, w - 56);
    if (competitionTab == 0) {
      chip("competition_change", "",
          nationsCup() ? "СМЕНИТЬ СБОРНУЮ"
              : model.competitionType.equals("champions") ? "СМЕНИТЬ КЛУБ" : "СМЕНИТЬ ЛИГУ",
          nationsCup() ? w - 268 : w - 236, 100, nationsCup() ? 240 : 208, 40, false);
      if (!drawCup())
        chip("competition_change_club", "", "СМЕНИТЬ КЛУБ", w - 456, 100, 208, 40, false);
      float leftW = model.standings.isEmpty() ? w - 56 : (w - 74) * .60f, top = 218;
      float cardH = h - top - 22;
      s.gradient(28, top, leftW, cardH, 14, 0xf2142b48, 0xf0091526, true);
      s.stroke(28, top, leftW, cardH, 14, 0x30ffffff, 1);
      if (nationsCup())  // 2027.52: the cup's emblem in the corner of the overview card
        s.image(NATIONS_EMBLEM, 28 + leftW - 62, top + 8, 54, 54);
      if (model.nextFixture > 0) {
        UFGMobileModel.Team a = model.team(model.nextHome), b = model.team(model.nextAway);
        // 2027.54: an important match is announced (its supporters bring the UFG banner).
        String stage = UFGMobileModel.importanceTitle(model.nextImportance);
        String round = model.nextRound > 0 ? roundTitle(model.nextRound) : "СЛЕДУЮЩИЙ МАТЧ";
        center(stage.isEmpty() || round.contains(stage) ? round
                : model.nextImportance == 1 ? round + " · " + stage : stage,
            28 + leftW / 2, top + 30, 14, stage.isEmpty() ? MINT : 0xffffd66b, true, leftW - 40);
        float cx = 28 + leftW / 2, off = leftW * .27f, cy = top + 92;
        s.circle(cx - off, cy, 46, 0x16ffffff);
        s.circle(cx + off, cy, 46, 0x16ffffff);
        crest(a, cx - off - 36, cy - 36, 72);
        crest(b, cx + off - 36, cy - 36, 72);
        s.circle(cx, cy, 26, 0xff07101c);
        s.oval(cx - 26, cy - 26, 52, 52, 0x90ffffff, 2);
        center("VS", cx, cy + 8, 20, WHITE, true, 46);
        center(a.name, cx - off, cy + 70, 18, WHITE, true, off * 1.6f);
        center(b.name, cx + off, cy + 70, 18, WHITE, true, off * 1.6f);
        // 2027.48: the level, time of day, weather and length are chosen in the pre-match flow.
        button("local.prematchCup", "", "К МАТЧУ", 48, top + cardH - 74, leftW - 40, 56, true);
      } else if (model.seasonComplete) {
        String place = model.seasons.isEmpty() ? "" : model.seasons.get(0)[1];
        boolean champion = place.equals("1");
        trophy(28 + leftW / 2, top + cardH * .32f, 46, champion ? 0xffffd66b : 0xf0c9d8e8);
        center(champion ? "ВЫ ЧЕМПИОН!" : "ТУРНИР ОКОНЧЕН", 28 + leftW / 2, top + cardH * .56f, 26,
            WHITE, true, leftW - 60);
        if (!place.isEmpty() && !place.equals("0"))
          center(place + "-е место", 28 + leftW / 2, top + cardH * .56f + 34, 18,
              champion ? 0xffffd66b : MINT, true, leftW - 60);
        button("competition_next_season", "", "ИГРАТЬ ДАЛЬШЕ", 48, top + cardH - 74, leftW - 40, 56,
            true);
      }
      if (!model.standings.isEmpty()) {
        float tx = 28 + leftW + 18, tw = w - 28 - tx;
        s.gradient(tx, top, tw, cardH, 14, 0xf2142b48, 0xf0091526, true);
        s.stroke(tx, top, tw, cardH, 14, 0x30ffffff, 1);
        txt("ТАБЛИЦА", tx + 18, top + 30, 14, MINT, true);
        int userIndex = -1;
        for (int i = 0; i < model.standings.size(); i++)
          if (model.standings.get(i)[0] == model.competitionUser)
            userIndex = i;
        int shown = 0;
        float rowH = Math.min(40, (cardH - 52) / 6);
        for (int i = 0; i < model.standings.size() && shown < 6; i++) {
          if (i >= 5 && i != userIndex && !(userIndex < 5 && i == 5))
            continue;
          int[] r = model.standings.get(i);
          float y = top + 44 + shown++ * rowH;
          boolean me = r[0] == model.competitionUser;
          if (me)
            s.rect(tx + 8, y, tw - 16, rowH - 4, 8, 0x5024536a);
          int zone = tableZone(i, model.standings.size());
          if (zone != 0)
            s.rect(tx + 8, y + 6, 3, rowH - 16, 1.5f, zone);
          txt("" + (i + 1), tx + 18, y + rowH * .62f, 15, MUTED, true);
          UFGMobileModel.Team t = model.team(r[0]);
          crest(t, tx + 44, y + rowH * .5f - 11, 22);
          fit(t.name, tx + 74, y + rowH * .62f, 15, WHITE, me, tw - 140);
          txt("" + r[7], tx + tw - 40, y + rowH * .62f, 16, MINT, true);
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
          txt(rt, 40, y + 24, 14, MINT, true);
          s.line(nationsCup() ? 70 + rt.length() * 9 : 110, y + 19, w - 40, y + 19, 0x2079d7fa, 1);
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
        s.rect(28, ry, w - 56, step - 4, 8, me ? 0xe024536a : (i % 2 == 0 ? 0xc80d1c30 : 0xb80a1626));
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
        pill(w * (.51f + 5 * .075f) - 26, ry + 8, 52, step - 20, 0x3079d7fa, "" + r[7], 15, MINT);
      } else if (competitionTab == 2) {
        int[] r = model.fixtures.get(i);
        UFGMobileModel.Team a = model.team(r[2]), b = model.team(r[3]);
        boolean me = r[2] == model.competitionUser || r[3] == model.competitionUser;
        s.rect(28, ry, w - 56, step - 6, 10, me ? 0xe024536a : 0xc80d1c30);
        float mid = w / 2;
        fit(a.name, 60, ry + 28, 17, WHITE, me, mid - 150);
        crest(a, mid - 92, ry + 8, 28);
        pill(mid - 46, ry + 9, 92, step - 24, r[8] == 1 ? 0xffeff7ff : 0x30ffffff,
            r[8] == 1 ? r[4] + " : " + r[5] : "—", 16, r[8] == 1 ? 0xff0b1420 : MUTED);
        crest(b, mid + 64, ry + 8, 28);
        fit(b.name, mid + 104, ry + 28, 17, WHITE, me, mid - 150);
        if (r[6] + r[7] > 0)
          center("пен. " + r[6] + ":" + r[7], mid, ry + step - 8, 10, MUTED, false, 130);
      } else {
        String[] r = model.seasons.get(i);
        boolean champion = r[1].equals("1");
        s.rect(28, ry, w - 56, step - 4, 8, champion ? 0xe03a2c0c : 0xc80d1c30);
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
  private void matchBreak() {
    boolean hub = model.kind.equals("breakHub"), finished = model.kind.equals("result");
    if (!hub) {
      fullTimeTable(finished);
      return;
    }
    s.rect(0, 0, w, h, 0, 0x48020b14);
    float x = w * .15f, bw = w * .70f, top = 32;
    String title = model.matchPhase == 2 ? "ПЕРВЫЙ ТАЙМ" : "ПЕРЕРЫВ";
    center(title, w / 2, top + 34, 18, MINT, true, bw - 60);
    crest(matchTeam(true), x + 25, top + 57, 66);
    crest(matchTeam(false), x + bw - 91, top + 57, 66);
    fit(model.homeTitle, x + 108, top + 99, 22, WHITE, true, bw * .30f - 30);
    String away = trim(model.awayTitle, 22, true, bw * .30f - 30);
    txt(away, x + bw - 108 - s.measure(away, 22, true), top + 99, 22, WHITE, true);
    center(model.homeScore + " : " + model.awayScore, w / 2, top + 104, 42, WHITE, true, 160);
    if (model.penHome + model.penAway > 0)
      center(
          "пен. " + model.penHome + " : " + model.penAway, w / 2, top + 130, 16, MINT, true, 160);
    float cw = (w - 112) / 3, y = h * .49f;
    button(model.roomActive ? "room_leave" : "forfeit", "",
        model.roomActive ? "ВЫЙТИ ИЗ КОМНАТЫ" : "ТЕХ. ПОРАЖЕНИЕ", 28, y, cw, 84, false);
    if (!model.roomActive)
      button("match_squad", "", "СОСТАВ", 56 + cw, y, cw, 84, false);
    button("break_stats", "", "СТАТИСТИКА", 84 + cw * 2, y, cw, 84, false);
    button("break_resume", "", "ПРОДОЛЖИТЬ", w - 320, h - 94, 292, 62, true);
  }
  /**
   * 2027.33: the full-time / half-time statistics screen of a broadcast. A header band with the
   * competition and the stage, both teams on their colours with the score in two boxes, the crests
   * on large colour tiles at the sides and a striped table between them; the better side of every
   * row is bright, the other muted. Rows the match never produced (cards 0 - 0) are left out.
   */
  private void fullTimeTable(boolean finished) {
    final int ink = 0xff050b16;
    s.rect(0, 0, w, h, 0, 0xc4030812);
    // header band
    float hy = 18, hh = 86;
    s.gradient(0, hy, w, hh, 0, 0xf2102748, 0xf20a1730, true);
    s.rect(0, hy + hh, w, 3, 0, MINT);
    String stage = finished ? "ИТОГ МАТЧА"
        : model.matchPhase == 2 ? "ПЕРВЫЙ ТАЙМ" : "ПЕРЕРЫВ";
    String competition = model.competitionName.isEmpty() ? "ТОВАРИЩЕСКИЙ МАТЧ"
                                                        : model.competitionName.toUpperCase();
    center(competition, w / 2, hy + 18, 12, MUTED, true, w * .5f);
    // score boxes on the team colours
    float box = 58, gap = 10, cx = w / 2, sy = hy + 26;
    s.rect(cx - gap / 2 - box, sy, box, 52, 6, model.homeColor | 0xff000000);
    s.rect(cx + gap / 2, sy, box, 52, 6, model.awayColor | 0xff000000);
    int homeText = light(model.homeColor) ? ink : WHITE, awayText = light(model.awayColor) ? ink : WHITE;
    center(String.valueOf(model.homeScore), cx - gap / 2 - box / 2, sy + 40, 36, homeText, true, box);
    center(String.valueOf(model.awayScore), cx + gap / 2 + box / 2, sy + 40, 36, awayText, true, box);
    float nameW = w * .30f;
    String home = trim(model.homeTitle.toUpperCase(), 26, true, nameW);
    txt(home, cx - gap / 2 - box - 18 - s.measure(home, 26, true), sy + 37, 26, WHITE, true);
    fit(model.awayTitle.toUpperCase(), cx + gap / 2 + box + 18, sy + 37, 26, WHITE, true, nameW);
    if (model.penHome + model.penAway > 0)
      center("пенальти " + model.penHome + " : " + model.penAway, cx, hy + hh - 4, 13, MINT, true, 200);
    // stage ribbon
    float ry = hy + hh + 3;
    s.rect(cx - 110, ry, 220, 26, 0, MINT);
    center(stage, cx, ry + 19, 15, ink, true, 210);
    // crests on colour tiles
    float tile = Math.min(150, w * .14f), ty = ry + 70;
    float lx = w * .06f, rx = w - w * .06f - tile;
    s.rect(lx, ty, tile, tile, 14, model.homeColor | 0xff000000);
    s.rect(rx, ty, tile, tile, 14, model.awayColor | 0xff000000);
    s.stroke(lx, ty, tile, tile, 14, 0x40ffffff, 1.5f);
    s.stroke(rx, ty, tile, tile, 14, 0x40ffffff, 1.5f);
    crest(matchTeam(true), lx + tile * .14f, ty + tile * .14f, tile * .72f);
    crest(matchTeam(false), rx + tile * .14f, ty + tile * .14f, tile * .72f);
    // statistics table
    java.util.List<String[]> rows = new java.util.ArrayList<>();
    for (String[] row : model.stats) {
      boolean card = row[0].contains("карточк");
      if (card && leadingNumber(row[1]) == 0 && leadingNumber(row[2]) == 0)
        continue;
      rows.add(row);
    }
    float tx = w * .26f, tw = w * .48f, top = ry + 36;
    float bottom = h - 84, step = Math.min(34, (bottom - top) / Math.max(1, rows.size()));
    s.rect(tx, top - 4, tw, step * rows.size() + 8, 8, 0xe6081426);
    for (int i = 0; i < rows.size(); i++) {
      String[] row = rows.get(i);
      float y = top + i * step;
      if (i % 2 == 0)
        s.rect(tx + 4, y, tw - 8, step, 4, 0x2264a6d8);
      s.rect(tx + 12, y + step - 1, tw - 24, 1, 0, 0x1effffff);
      float a = leadingNumber(row[1]), b = leadingNumber(row[2]);
      boolean fewerBetter = row[0].equals("Нарушения") || row[0].equals("Офсайды")
          || row[0].contains("карточк");
      boolean homeLeads = fewerBetter ? a < b : a > b, awayLeads = fewerBetter ? b < a : b > a;
      float size = Math.min(19, step * .58f), base = y + step * .5f + size * .36f;
      center(row[1], tx + tw * .12f, base, size, homeLeads ? WHITE : MUTED, true, tw * .22f);
      center(row[0], tx + tw / 2, base - 1, size * .86f, 0xffd5e4f2, true, tw * .52f);
      center(row[2], tx + tw * .88f, base, size, awayLeads ? WHITE : MUTED, true, tw * .22f);
      if (homeLeads)
        s.rect(tx + 6, y + step * .2f, 3, step * .6f, 1, model.homeColor | 0xff000000);
      if (awayLeads)
        s.rect(tx + tw - 9, y + step * .2f, 3, step * .6f, 1, model.awayColor | 0xff000000);
    }
    if (!model.notice.isEmpty())
      fit(model.notice, 28, h - 19, 14, 0xffffbd90, false, w - 56);
    if (!finished || model.resultSaved)
      button(finished ? "result_continue" : "break_continue", "", "ПРОДОЛЖИТЬ", w - 320, h - 74,
          292, 56, true);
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
        float width = Math.min(420, w * .40f), x = 32 - 16 * (1 - reveal), y = h - 100;
        s.clip(x, y, width * reveal, 64);
        s.rect(x, y, width, 64, 2, 0xeb0a1521);
        s.rect(x, y, 3, 64, 0, MINT);
        String logo = model.scorerClub.equals(model.homeTitle) ? model.homeLogo
            : model.scorerClub.equals(model.awayTitle)         ? model.awayLogo
                                                               : "";
        if (!logo.isEmpty())
          s.image(logo, x + 14, y + 11, 42, 42);
        s.line(x + 69, y + 15, x + 69, y + 49, 0x607c96aa, 1);
        fit(model.scorerName, x + 82, y + 28, 22, WHITE, true, width - 158);
        String minute = String.valueOf(Math.max(1, (goalSeconds + 59) / 60)) + "′";
        txt(minute, x + width - 15 - s.measure(minute, 24, true), y + 30, 24, MINT, true);
        fit((model.scorerOwnGoal ? "АВТОГОЛ · " : "") + model.scorerClub, x + 82, y + 49, 12, MUTED,
            false, width - 99);
        s.unclip();
      }
      if (model.celebrationSkippable) {
        float x = w - 218;
        s.rect(x, 24, 194, 36, 2, 0x9007121d);
        fit("ПРОПУСТИТЬ", x + 14, 48, 13, WHITE, true, 150);
        arrow(w - 40, 42, WHITE, false);
        hit("broadcast_skip_goal", "", x, 18, 194, 48);
      }
    } else if (phase == 2 || phase == 3 || phase == 4) {
      goalEvent = "";
      boolean offside = model.offsideReplay > 0;
      txt(offside ? "ПОВТОР · ОФСАЙД" : "ПОВТОР", 30, 44, 13, WHITE, true);
      s.circle(20, 39, 3, offside ? OFFSIDE_RED : MINT);
      if (model.offsideReplay == 2 && model.offsideReveal > 0) {
        // Freeze frame: lower third with the verdict, sliding in with the lines.
        float reveal = Math.min(1f, model.offsideReveal * 1.3f);
        float width = Math.min(440, w * .42f), x = 32 - 18 * (1 - reveal), y = h - 104;
        s.clip(x, y, width * reveal, 66);
        s.rect(x, y, width, 66, 2, 0xeb0a1521);
        s.rect(x, y, 4, 66, 0, OFFSIDE_RED);
        txt("ОФСАЙД", x + 18, y + 27, 20, WHITE, true);
        String dist = String.format(java.util.Locale.US, "+%.2f м", model.offsideDist);
        txt(dist, x + width - 16 - s.measure(dist, 20, true), y + 27, 20, OFFSIDE_RED, true);
        fit(model.offsideName.isEmpty() ? "Положение вне игры" : model.offsideName, x + 18, y + 51,
            14, MUTED, false, width - 40);
        s.unclip();
      }
      fit("ПРОПУСТИТЬ ПОВТОР  ›", w - 245, h - 30, 12, WHITE, false, 215);
      hit("broadcast_skip", "", 0, 0, w, h);
    } else
      goalEvent = "";
    float cover = phase == 1 ? UFGIntroState.smooth((elapsed - model.celebrationWipeStart) / 380f)
        : phase == 2 || phase == 5 ? 1 - UFGIntroState.smooth(elapsed / 380f)
        : phase == 4               ? UFGIntroState.smooth(elapsed / 380f)
                                   : 0;
    if (cover > 0) {
      // Same retained two-panel wipe, colours and wordmark as donor UFGMatchBroadcastCanvas.
      float shift = (1 - cover) * w * 1.1f;
      s.rect(-shift, 0, w * .55f, h, 0, 0xff06131e);
      s.rect(w * .55f + shift, 0, w * .45f, h, 0, 0xff09262e);
      if (cover > .55f) {
        int a = (int) (UFGIntroState.smooth((cover - .55f) / .35f) * 255);
        center("UFG", w / 2, h * .55f, 100, (a << 24) | 0x00ffffff, true, w * .6f);
        center("F O O T B A L L", w / 2, h * .63f, 22, (a << 24) | 0x0061efc4, true, w * .6f);
        s.rect(w * .44f, h * .38f, w * .12f, 3, 0, (a << 24) | 0x0061efc4);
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
      s.gradient(28, y, width, 108, 16, down ? 0xf2286f9e : 0xf2183454, 0xf0081322, false);
      s.stroke(28, y, width, 108, 16, down ? MINT : 0x2affffff, 1);
      s.circle(80, y + 54, 32, 0x2679d7fa);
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
    center(team.shortName, cx, top + sh * .56f, size * .22f, lum > 160 ? 0xff0b1420 : WHITE, true,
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
    s.rect(x, y, width, height, 5, 0xff123d58);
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
    s.gradient(budgetX, 120, budgetW, 36, 18, debt ? 0xff6a1e2a : 0xff16563f,
        debt ? 0xff3a0f18 : 0xff0b3326, false);
    s.stroke(budgetX, 120, budgetW, 36, 18, debt ? 0x80ff6b7a : 0x8052d99b, 1);
    txt(debt ? "ДОЛГ" : "БЮДЖЕТ", budgetX + 16, 143, 11, debt ? 0xffffb3bc : 0xffa4dfb1, true);
    float labelW = s.measure(debt ? "ДОЛГ" : "БЮДЖЕТ", 11, true) + 26;
    fit(money(Math.abs(model.transferBudget)), budgetX + labelW, 145, 17, WHITE, true,
        budgetW - labelW - 14);
    chip("local.marketTab", "0", "РЫНОК", 28, 120, 150, 36, marketTab == 0);
    chip("local.marketTab", "1", "МОЙ КЛУБ", 190, 120, 175, 36, marketTab == 1);
    s.rect(380, 120, searchW, 36, 18, 0xe0101f33);
    s.stroke(380, 120, searchW, 36, 18, 0x38ffffff, 1);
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
      s.gradient(x, y, cw, 102, 14, down ? 0xf2245f8a : 0xf2172f49, 0xf00a1626, false);
      s.stroke(x, y, cw, 102, 14, 0x2affffff, 1);
      s.rect(x + 1, y + 18, 3, 66, 2, p.owned ? 0xff9de6a6 : MINT);
      int tier = p.rating >= 80 ? 0xffe0bf62 : p.rating >= 70 ? 0xffb9c6d2 : 0xffc58a55;
      s.gradient(x + 12, y + 8, 128, 86, 10, alpha(tier, .30f), 0xff081b2e, true);
      s.stroke(x + 12, y + 8, 128, 86, 10, alpha(tier, .85f), 1.2f);
      if (!p.avatar.isEmpty())
        s.image(p.avatar, x + 64, y + 10, 72, 82);
      else {
        s.circle(x + 101, y + 39, 14, 0xffa8bfd0);
        s.rect(x + 78, y + 55, 46, 32, 14, 0xff718ba0);
      }
      s.rect(x + 14, y + 11, 39, 45, 3, 0xf2081b2e);
      cardPosition(p.role, x + 17, y + 27, 14, WHITE, 41);
      fit(marketRating(p), x + 17, y + 51, 23, WHITE, true, 41);
      if (!p.clubLogo.isEmpty()) {
        s.circle(x + 31, y + 78, 17, 0xff0a1624);
        s.image(p.clubLogo, x + 16, y + 63, 30, 30);
      }
      fit(p.name, x + 161, y + 32, 23, WHITE, true, cw - 394);
      if (!p.clubLogo.isEmpty())
        s.image(p.clubLogo, x + 161, y + 41, 28, 28);
      fit(p.clubName.isEmpty() ? "Свободный агент" : p.clubName,
          x + (p.clubLogo.isEmpty() ? 161 : 197), y + 61, 15, MUTED, false, cw - 414);
      positionLabel(UFGPositions.shortLabel(p.role)
              + (hasVerifiedBiography(p) ? "  ·  " + p.age + " лет" : "")
              + (p.owned ? (p.slot >= 0 ? "  ·  Основа" : "  ·  Запас") : ""),
          x + 161, y + 85, 13, p.owned ? 0xffa4dfb1 : MUTED, cw - 394);
      s.rect(x + cw - 222, y + 26, 200, 40, 20, p.owned ? 0x20ffffff : 0x2a2fd27a);
      fit(money(p.price), x + cw - 206, y + 53, 21, p.owned ? MUTED : 0xff9fe2ce, true, 172);
      fit(p.owned ? "Ваш игрок · можно продать" : "Нажмите, чтобы купить",
          x + cw - 206, y + 86, 12, p.owned ? 0xffa4dfb1 : MUTED, false, 188);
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
    s.gradient(28, by, bw, 42, 12, 0xf21a3654, 0xf00b1a2c, true);
    s.stroke(28, by, bw, 42, 12, 0x38ffffff, 1);
    arrow(51, by + 21, WHITE, true);
    fit("НАЗАД", 70, by + 29, 22, WHITE, true, bw - 65);
    hit("local.back", "", 28, by, bw, 42);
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
    s.rect(0, 0, w, h, 0, 0xda030a13);
    float pw = Math.min(760, w - 56), x = (w - pw) / 2, y = 76, ph = h - 112;
    s.rect(x, y, pw, ph, 12, 0xff0b2035);
    s.stroke(x, y, pw, ph, 12, 0xff3b6888, 1);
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
          s.rect(x + 22, ry, pw - 44, 54, 7, SOFT);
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
          s.rect(x + 22, ry, pw - 44, 54, 7, t.code.equals(marketClubCode) ? 0xff23516b : SOFT);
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
      s.rect(0, 0, w, h, 0, 0xff020307);
      float dive = UFGRevealTimeline.ease(0, 740, t), a = line == null ? 0 : line.crestAlpha(t);
      for (int i = 0; i < 5; i++) {
        float radius = 82 + i * 62 + (1 - dive) * 140;
        s.stroke(
            w / 2 - radius, h / 2 - radius * .55f, radius * 2, radius * 1.1f, 18, 0x142d4557, 1);
      }
      if (a > 0) {
        float size = 156 + 24 * UFGRevealTimeline.ease(720, 2200, t),
              drop = 150 * UFGRevealTimeline.ease(UFGRevealTimeline.CREST_OUT, 2880, t);
        for (int i = 5; i > 0; i--)
          s.circle(w / 2, h * .43f + drop, size * .60f + i * 9, 0x055eacbb);
        s.pushLayer(w / 2, h * .43f, 1, drop, a);
        if (!revealPlayer.clubLogo.isEmpty())
          s.image(revealPlayer.clubLogo, w / 2 - size / 2, h * .43f - size / 2, size, size);
        else
          center("UFG", w / 2, h * .43f + 22, 62, WHITE, true, 220);
        s.popLayer();
      }
      if (line == null) {
        float pulse = .5f + .5f * (float) Math.sin(timeMs * .003);
        s.circle(w / 2, h * .50f, 2.2f + pulse, 0xff91b6bf);
      }
    }
    float bars = h * .065f;
    if (line != null && t < line.card) {
      bars = bars + (h * .5f - bars) * line.shutter(t);
      s.rect(0, 0, w, bars, 0, 0xff000000);
      s.rect(0, h - bars, w, bars, 0, 0xff000000);
    }
    if (line != null && t >= line.card) {
      s.rect(0, 0, w, h, 0, 0xff03060c);
      float p = line.cardProgress(t);
      for (int i = 7; i > 0; i--) s.circle(w / 2, h * .49f, 70 + i * 18, 0x042d9cba);
      s.pushLayer(w / 2, h / 2, .84f + .16f * p, 40 * (1 - p), p);
      float cw = Math.min(236, h * .45f), ch = cw * 1.39f, x = (w - cw) / 2, y = (h - ch) / 2;
      s.rect(x, y, cw, ch, 15, 0xff0b1c2b);
      s.stroke(x, y, cw, ch, 15, 0xffa9c8cf, 1.3f);
      s.stroke(x + 5, y + 5, cw - 10, ch - 10, 12, 0x606eb3c7, 1);
      s.line(x + cw * .15f, y + 1, x + cw * .85f, y + 1, 0xffe4d3a2, 2);
      if (!revealPlayer.avatar.isEmpty())
        s.image(revealPlayer.avatar, x + cw * .31f, y + 25, cw * .65f, ch * .66f);
      cardPosition(revealPlayer.role, x + 16, y + 31, 17, WHITE, 55);
      fit(marketRating(revealPlayer), x + 16, y + 64, 29, WHITE, true, 60);
      if (!revealPlayer.clubLogo.isEmpty())
        s.image(revealPlayer.clubLogo, x + 16, y + 79, 35, 35);
      s.rect(x + 8, y + ch * .70f, cw - 16, ch * .25f, 8, 0xf0091622);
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
    s.rect(0, 0, w, h, 0, 0xe4030e1a);
    float width = Math.min(760, w - 64), height = Math.min(510, h - 64), x = (w - width) / 2,
          y = (h - height) / 2;
    box(x, y, width, height, 0xff0c2438);
    s.rect(x, y, width, 3, 0, MINT);
    portrait(p, x + 24, y + 25, 124, 154);
    fit(p.name, x + 176, y + 49, 27, WHITE, true, width - 204);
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
      txt(v > 0 && !p.ratingSource.equals("UNRATED") ? "" + v : "—", sx + cell - 43, sy + 29, 23,
          WHITE, true);
      s.rect(sx + 12, sy + 40, cell - 24, 3, 1, 0xff304d5e);
      if (v > 0 && !p.ratingSource.equals("UNRATED"))
        s.rect(sx + 12, sy + 40, (cell - 24) * v / 99f, 3, 1, MINT);
    }
    if (trading) {
      txt("СТОИМОСТЬ", x + 24, y + height - 96, 11, MUTED, true);
      fit(money(p.price), x + 24, y + height - 74, 22, 0xffaeea76, true, width * .4f);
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
        s.rect(x + 36 + bw, by, bw, 44, 12, 0x302fd27a);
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
      float cw = (w - 76) / 2;
      teamCard(a, 28, 177, cw, 0);
      teamCard(b, 48 + cw, 177, cw, 1);
      float vy = 177 + (h - 296) * .36f;
      s.circle(w / 2, vy, 30, 0xff07101c);
      s.oval(w / 2 - 30, vy - 30, 60, 60, 0xb0ffffff, 2);
      center("VS", w / 2, vy + 8, 20, WHITE, true, 50);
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
  private void teamCard(UFGMobileModel.Team team, float x, float y, float width, int side) {
    float height = h - 296;
    int hue = team == null ? BLUE : LEAGUE_HUES[Math.floorMod(team.leagueID, LEAGUE_HUES.length)];
    boolean down = (side == 0 ? "local.pickHome" : "local.pickAway").equals(pressedId);
    s.rect(x - 1, y - 1, width + 2, height + 2, 14, down ? 0x9079d7fa : 0x30ffffff);
    s.gradient(x, y, width, height, 13, 0xf2142b48, 0xf0081322, true);
    s.gradient(x, y, width, height * .6f, 13, alpha(hue, .35f), alpha(hue, 0f), true);
    pill(x + 18, y + 16, 116, 26, side == 0 ? 0x5079d7fa : 0x40ffffff, side == 0 ? "ВАШ КЛУБ" : "СОПЕРНИК",
        12, WHITE);
    float cx = x + width / 2, cy = y + height * .36f, cr = Math.min(56, height * .20f);
    s.circle(cx, cy, cr + 14, 0x14ffffff);
    s.oval(cx - cr - 14, cy - cr - 14, (cr + 14) * 2, (cr + 14) * 2, alpha(hue, .6f), 2);
    crest(team, cx - cr, cy - cr, cr * 2);
    center(team == null ? "Клуб" : team.name, cx, cy + cr + 42, 25, WHITE, true, width - 40);
    center(team == null ? "" : team.league, cx, cy + cr + 64, 14, MUTED, false, width - 40);
    pill(cx - 70, y + height - 50, 140, 32, down ? WHITE : 0x30ffffff, "СМЕНИТЬ", 13,
        down ? 0xff0b1420 : WHITE);
    hit(side == 0 ? "local.pickHome" : "local.pickAway", "", x, y, width, height);
  }

  private void chip(String id, String value, String label, float x, float y, float width,
      float height, boolean selected) {
    float r = Math.min(12, height / 2);
    if (selected) {
      s.gradient(x, y, width, height, r, 0xffeff7ff, 0xffcfe6f5, true);
      s.rect(x + 12, y + height - 4, width - 24, 3, 1.5f, BLUE);
    } else {
      s.gradient(x, y, width, height, r, 0xf21a3654, 0xf00b1a2c, true);
      s.stroke(x, y, width, height, r, id.equals(pressedId) ? MINT : 0x30ffffff, 1);
    }
    center(label, x + width / 2, y + height / 2 + 8, 20, selected ? BG : WHITE, true, width - 18);
    hit(id, value, x, y, width, height);
  }
  private void scrollbar(float top, float bottom) {
    if (maxScroll <= 0)
      return;
    float visible = bottom - top, thumb = Math.max(35, visible * visible / (visible + maxScroll));
    s.rect(w - 17, top, 3, visible, 2, SOFT);
    s.rect(w - 17, top + (visible - thumb) * scroll / maxScroll, 3, thumb, 2, MINT);
  }
  private void picker() {
    float top = 242, bottom = h - 24, cw = (w - 76) / 2;
    float lw = Math.min(300, w * .30f), sw = w - 56 - lw - 14;
    s.rect(28, 177, sw, 52, 26, 0xe0101f33);
    s.stroke(28, 177, sw, 52, 26, 0x38ffffff, 1);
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
    s.gradient(lx, 177, lw, 52, 26, pickerLeague != 0 ? 0xff2a76a8 : 0xf21a3654,
        pickerLeague != 0 ? 0xff1b5079 : 0xf00b1a2c, true);
    s.stroke(lx, 177, lw, 52, 26, leagueMenu ? MINT : 0x38ffffff, 1);
    fit("ЛИГА", lx + 22, 200, 11, MINT, true, 60);
    fit(leagueName, lx + 22, 219, 16, WHITE, true, lw - 60);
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
      s.gradient(x, y, cw, 84, 14, selected ? 0xf2245f8a : 0xf2172f49, 0xf00a1626, false);
      s.stroke(x, y, cw, 84, 14, selected ? MINT : 0x2affffff, selected ? 2 : 1);
      s.rect(x, y + 14, 4, 56, 2, team.colour1);
      crest(team, x + 17, y + 14, 54);
      float tx = cw - 114 - (team.rating > 0 ? 74 : 0);
      fit(team.name, x + 92, y + 34, 21, WHITE, true, tx);
      fit(team.league, x + 92, y + 62, 14, MUTED, false, tx);
      if (team.rating > 0) {
        int tier = team.rating >= 80 ? 0xffe0bf62 : team.rating >= 70 ? 0xffb9c6d2 : 0xffc58a55;
        s.rect(x + cw - 82, y + 20, 62, 44, 10, alpha(tier, .16f));
        s.stroke(x + cw - 82, y + 20, 62, 44, 10, alpha(tier, .8f), 1.2f);
        center("" + team.rating, x + cw - 51, y + 50, 22, tier, true, 56);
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
    s.rect(0, 0, w, h, 0, 0xd8030a13);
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
    s.gradient(px, py, pw, ph, 18, 0xfa13294a, 0xfa081322, true);
    s.stroke(px, py, pw, ph, 18, 0x40ffffff, 1);
    txt("ВЫБОР ЛИГИ", px + 28, py + 44, 20, WHITE, true);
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
      s.gradient(x, y, tw, th, 12, on ? 0xff2a76a8 : 0xf21a3654, on ? 0xff1b5079 : 0xf00b1a2c, true);
      s.stroke(x, y, tw, th, 12, on ? MINT : 0x2affffff, 1);
      fit(names.get(i), x + 16, y + th / 2 + 6, 16, WHITE, true, tw - 80);
      String n = "" + leagues.get(i)[1];
      s.rect(x + tw - 54, y + th / 2 - 13, 40, 26, 13, 0x30ffffff);
      center(n, x + tw - 34, y + th / 2 + 6, 13, MINT, true, 36);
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
    int tierTop = p.rating >= 80 ? 0xff5a4a1c : p.rating >= 70 ? 0xff3c4856 : 0xff4a301c;
    int tierBottom = p.rating >= 80 ? 0xff16110a : p.rating >= 70 ? 0xff10151c : 0xff140c07;
    int tierEdge = p.rating >= 80 ? 0xffe0bf62 : p.rating >= 70 ? 0xffb9c6d2 : 0xffc58a55;
    int edge = target ? MINT : p.blocked ? 0xff65727d : tierEdge;
    if (p.blocked)
      s.rect(x, y, 76, 90, 7, 0xf3232c36);
    else
      s.gradient(x, y, 76, 90, 7, tierTop, tierBottom, true);
    s.stroke(x, y, 76, 90, 7, edge, target ? 2 : 1.3f);
    s.line(x + 49, y + 4, x + 66, y + 25, p.blocked ? 0xff555b65 : 0xffa93242, 6);
    int silhouette = p.blocked ? 0xff6c7882 : 0xffcfdae3;
    if (p.avatar.isEmpty() || !s.image(p.avatar, x + 24, y + 25, 43, 36)) {
      s.circle(x + 45, y + 36, 9, silhouette);
      s.rect(x + 28, y + 47, 34, 13, 7, silhouette);
    }
    // Header and portrait occupy separate rectangles; face pixels never cover rating/role.
    s.rect(x + 3, y + 3, 70, 20, 4, 0x700b1421);
    cardPosition(
        !target && p.slot >= 0 && p.slot < 11 && !p.slotRole.isEmpty() ? p.slotRole : p.role, x + 6,
        y + 17, 12, MINT, 40);
    fit(marketRating(p), x + 51, y + 18, 17, WHITE, true, 21);
    if (!p.clubLogo.isEmpty())
      s.image(p.clubLogo, x + 5, y + 44, 17, 17);
    String name = p.name.trim();
    int split = name.indexOf(' ');
    String first = split > 0 ? name.substring(0, split) : "",
           last = split > 0 ? name.substring(split + 1) : name;
    center(first, x + 38, y + 68, 9.5f, p.blocked ? MUTED : WHITE, false, 68);
    center(last, x + 38, y + 80, 10.5f, p.blocked ? MUTED : WHITE, true, 68);
    s.rect(x + 4, y + 86, 68, 3, 0, 0xff304d5e);
    s.rect(x + 4, y + 86, 68 * Math.max(0, Math.min(1, p.energy)), 3, 0,
        p.blocked ? 0xff65727d : 0xff52d99b);
  }
  private void squad() {
    if (model.cards.isEmpty() || squadTab == 1 && !model.liveLineup) {
      squadList();
      return;
    }
    UFGMobileModel.Team team = model.team(model.clubID);
    float px = w * .275f, py = 80, pw = w * .465f, ph = h - 112;
    tacticalPitch(px, py, pw, ph);
    txt("СОСТАВ", px, 48, 22, WHITE, true);
    float side = w * .17f;
    txt("UFG", 28, 50, 28, WHITE, true);
    wordmark(28, 75, 11);
    chip("local.squadTab", "0", "СОСТАВ", 28, 134, side, 56, true);
    chip("local.bench", "", "ЗАПАС", 28, 202, side, 56, benchOpen);
    chip(model.liveLineup ? "lineup_tactics" : "local.squadTab", model.liveLineup ? "" : "1",
        "ТАКТИКА", 28, 270, side, 56, false);
    if (!model.liveLineup)
      chip("local.primaryTeam", "", "СМЕНИТЬ КЛУБ", 28, 338, side, 56, false);
    button("local.back", "", "НАЗАД", 28, h - 78, side, 50, false);
    float rx = px + pw + 38, rw = w - rx - 28;
    float panelBottom = model.liveLineup ? h - 96 : h - 28;
    s.gradient(rx, 96, rw, panelBottom - 96, 16, 0xf2163252, 0xf0081322, true);
    s.stroke(rx, 96, rw, panelBottom - 96, 16, 0x30ffffff, 1);
    s.circle(rx + rw / 2, 160, 50, 0x1679d7fa);
    crest(team, rx + rw / 2 - 36, 124, 72);
    center(team == null ? model.homeTitle : team.name, rx + rw / 2, 232, 19, WHITE, true, rw - 20);
    int sum = 0, starters = 0;
    for (UFGMobileModel.PlayerCard p : model.cards)
      if (p.slot < 11) {
        sum += p.rating;
        starters++;
      }
    float sy = 262;
    if (starters > 0) {
      center("СРЕДНИЙ РЕЙТИНГ", rx + rw / 2, sy, 11, MUTED, true, rw - 16);
      center("" + Math.round(sum / (float) starters), rx + rw / 2, sy + 36, 32, MINT, true, rw);
      sy += 62;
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
      s.rect(bx, 88, bw, h - 174, 7, 0xffe2e8ee);
      txt("ZAXIRA", bx + 14, 114, 16, BG, true);
      s.line(bx + bw - 29, 103, bx + bw - 17, 115, BG, 2);
      s.line(bx + bw - 17, 103, bx + bw - 29, 115, BG, 2);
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
    s.rect(px - 12, py - 24, pw + 24, ph + 38, 16, 0xea07150f);
    s.gradient(px, py, pw, ph, 10, 0xff22633c, 0xff134027, true);
    int stripes = 12;
    for (int i = 0; i < stripes; i += 2)
      s.rect(px, py + i * ph / stripes, pw, ph / stripes, 0, 0x12ffffff);
    s.gradient(px, py, pw, ph * .22f, 10, 0x50000000, 0x00000000, true);
    s.gradient(px, py + ph * .78f, pw, ph * .22f, 10, 0x00000000, 0x50000000, true);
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
      s.gradient(x, y, cw, 66, 12, 0xf2132944, 0xf2081424, true);
      s.stroke(x, y, cw, 66, 12, 0x2cffffff, 1f);
      if (squadTab == 0) {
        String[] player = model.roster.get(i);
        s.circle(x + 30, y + 33, 18, 0x2679d7fa);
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
    menuBackdrop();
    float cy = h * .44f, cx = w / 2;
    txt("UFG", 28, 49, 25, WHITE, true);
    wordmark(93, 48, 13);
    if (!model.homeTitle.isEmpty())
      matchCard(1, 0, h * .20f, false);
    float sy = h - 112;
    s.stroke(cx - 22, sy - 22, 44, 44, 22, 0x4d8494b5, 3);
    float angle = (timeMs % 1200) * .3f;
    s.arcFrom(cx, sy, 22, angle - 90, 92, LIME, 4);
    s.arcFrom(cx, sy, 22, angle - 128, 26, 0x807ddec1, 3);
    center("UCHRASHUV TAYYORLANMOQDA", cx, h - 56, 15, 0xffb9d4e8, true, w - 90);
  }
  /** TV-style match card: slanted team-colour panels meeting at a VS ring. */
  private void matchCard(float a, float slide, float py, boolean sweep) {
    float pw = Math.min(w * .88f, 1040), ph = Math.min(236, h * .42f), px = (w - pw) / 2;
    float skew = ph * .24f, mid = w / 2;
    s.rect(px - slide - 12, py - 12, pw + slide * 2 + 24, ph + 24, 12, alpha(0x000000, .30f * a * a));
    for (int side = 0; side < 2; side++) {
      boolean homeSide = side == 0;
      int colour = (homeSide ? model.homeColor : model.awayColor) | 0xff000000;
      float outer = homeSide ? px - slide : px + pw + slide;
      float inner = homeSide ? mid - slide - 5 : mid + slide + 5;
      float top = inner + (homeSide ? skew / 2 : skew / 2), bottom = inner - skew / 2;
      float[] xs = homeSide ? new float[] {outer, top, bottom, outer}
                            : new float[] {top, outer, outer, bottom};
      float[] ys = homeSide ? new float[] {py, py, py + ph, py + ph}
                            : new float[] {py, py, py + ph, py + ph};
      s.polygon(xs, ys, alpha(0x07101c, .94f * a));
      s.polygon(xs, ys, alpha(colour, .78f * a));
      float flatL = homeSide ? outer : top, flatR = homeSide ? bottom : outer;
      if (homeSide)
        s.gradient(flatL, py, flatR - flatL, ph, 0, alpha(0x040a14, .70f * a), alpha(0x040a14, 0), false);
      else
        s.gradient(flatL, py, flatR - flatL, ph, 0, alpha(0x040a14, 0), alpha(0x040a14, .70f * a), false);
      s.gradient(flatL, py, flatR - flatL, ph * .5f, 0, alpha(0xffffff, .10f * a), alpha(0xffffff, 0), true);
      float band = py + ph * .68f, slantAtBand = inner + skew / 2 - skew * .68f;
      float[] bx = homeSide ? new float[] {outer, slantAtBand, bottom, outer}
                            : new float[] {slantAtBand, outer, outer, bottom};
      float[] byy = {band, band, py + ph, py + ph};
      s.polygon(bx, byy, alpha(0x040a14, .74f * a));
      float[] ex = homeSide ? new float[] {outer, top, top - 2.5f * skew / ph, outer}
                            : new float[] {top, outer, outer, top - 2.5f * skew / ph};
      s.polygon(ex, new float[] {py, py, py + 3, py + 3}, alpha(colour | 0xff000000, a));
      float contentL = homeSide ? outer : top, contentR = homeSide ? bottom : outer;
      float ccx = (contentL + contentR) / 2 + (homeSide ? -10 : 10);
      float crestSize = Math.min(118, ph * .50f), cy = py + ph * .36f;
      s.circle(ccx, cy, crestSize * .70f, alpha(0xffffff, .10f * a));
      s.oval(ccx - crestSize * .70f, cy - crestSize * .70f, crestSize * 1.4f, crestSize * 1.4f,
          alpha(0xffffff, .28f * a), 1.5f);
      crest(matchTeam(homeSide), ccx - crestSize / 2, cy - crestSize / 2, crestSize);
      String title = (homeSide ? model.homeTitle : model.awayTitle).toUpperCase(Locale.ROOT);
      center(title, ccx, py + ph - 26, 25, alpha(0xffffff, a), true, contentR - contentL - 60);
    }
    if (sweep && a > 0 && a < 1) {
      float sx = px - 120 + (pw + 240) * a;
      s.clip(px - slide, py, pw + slide * 2, ph);
      s.gradient(sx - 50, py, 50, ph, 0, 0x00ffffff, 0x38ffffff, false);
      s.gradient(sx, py, 50, ph, 0, 0x38ffffff, 0x00ffffff, false);
      s.unclip();
    }
    s.gradient(px - slide, py + ph, (pw + slide * 2) / 2, 4, 0, alpha(model.homeColor, 0),
        alpha(model.homeColor | 0xff000000, a), false);
    s.gradient(w / 2, py + ph, (pw + slide * 2) / 2, 4, 0, alpha(model.awayColor | 0xff000000, a),
        alpha(model.awayColor, 0), false);
    float r = 40 * a, vy = py + ph * .40f;
    s.circle(mid, vy, r + 6, alpha(0x000000, .35f * a));
    s.circle(mid, vy, r + 3, alpha(0xffffff, .92f * a));
    s.circle(mid, vy, r, alpha(0x07101c, a));
    if (a > .4f)
      center("VS", mid, vy + 10, 27, alpha(0xffffff, a), true, r * 2);
  }
  private void backdrop() {
    s.rect(0, 0, w, h, 0, 0xff080e27);
    s.circle(w * .92f, h * .05f, h * .8f, 0xff10234a);
    s.circle(w * .05f, h * .95f, h * .56f, 0xff10243a);
    for (int i = 0; i < 5; i++)
      s.line(w * (.45f + i * .13f), h * .72f, w * (.12f + i * .28f), h, 0x183ba8b1, 1);
    s.line(0, h * .72f, w, h * .72f, 0x456399a9, 1);
    s.stroke(w * .35f, h * .79f, w * .30f, h * .13f, h * .065f, 0x306399a9, 1);
  }
  /** 2027.7 cinematic trailer: scope bars, the native director's fades and two title cards. */
  /** The trailer's black (0..1) now; UFGMobileView draws it over the whole view (2027.27). */
  float trailerBlack(UFGMobileModel m) {
    // Native snapshots arrive at 10 Hz; extrapolate the fades in between (at most 150 ms).
    long since = m.snapshotTime == 0 ? 0 : Math.max(0, Math.min(150, timeMs - m.snapshotTime));
    return Math.max(0, Math.min(1, m.trailerBlack + m.trailerBlackRate * since));
  }
  private void trailer() {
    // The black and the scope bars are drawn by UFGMobileView over the whole view (2027.27).
    long since = model.snapshotTime == 0 ? 0 : Math.max(0, Math.min(150, timeMs - model.snapshotTime));
    float a = Math.max(0, Math.min(1, model.trailerCardAlpha + model.trailerCardRate * since));
    final int gold = 0xffffc24a;
    if (model.trailerCard == 1 && a > 0.01f) {
      // Opening title: one slow breath of the logo on black.
      float cy = h / 2 + 12, grow = 1 + .04f * a;
      center("UFG", w / 2, cy - 4, 128 * grow, alpha(WHITE, a), true, w * .8f);
      s.rect(w / 2 - 150 * a, cy + 22, 300 * a, 2, 1, alpha(gold, a));
      center("F O O T B A L L   2 7", w / 2, cy + 64, 26, alpha(gold, a), true, w * .8f);
    } else if (model.trailerCard == 2 && a > 0.01f) {
      float cy = h / 2 - 10;
      center("ПОЧУВСТВУЙ КАЖДЫЙ МОМЕНТ", w / 2, cy - 92, 22, alpha(0xffd8e2ee, a), false, w * .8f);
      center("UFG", w / 2, cy + 20, 112, alpha(WHITE, a), true, w * .8f);
      s.rect(w / 2 - 140 * a, cy + 44, 280 * a, 2, 1, alpha(gold, a));
      center("F O O T B A L L   2 7", w / 2, cy + 84, 24, alpha(gold, a), true, w * .8f);
      center("Android  ·  2027", w / 2, cy + 128, 17, alpha(0xff9fb2c8, a), false, w * .8f);
    }
    // No buttons or captions on screen: the trailer is recorded as a clean film.
  }
  private void presentation() {
    float ms = Math.min(model.introMs,
        model.actualMs + (model.snapshotTime == 0 ? 0 : Math.max(0, timeMs - model.snapshotTime)));
    // 2027.54: the shot of the supporters' banner is inserted into the usual 24 seconds; nothing
    // lies over the banner but a small caption with the stage.
    final int extra = model.introMs - UFGMobileModel.INTRO_MS;
    float bannerShot = 0;
    if (extra > 0 && ms >= model.introBannerMs) {
      float in = ms - model.introBannerMs;
      if (in < extra)
        bannerShot = UFGIntroState.smooth((in - 700) / 900f) * UFGIntroState.smooth((extra - in) / 700f);
      ms = Math.max(model.introBannerMs, ms - extra);
    }
    // 2026.21.6 cinematic entry: slow fade from black (2 s), 2.39:1 letterbox bars that
    // retract over the last 2.5 s, a longer match card and unhurried line-up slates.
    // 2027.31: no letterbox bars - they covered the top and bottom of the screen during the
    // line-up slates (user report); the fade from black stays.
    float reveal = UFGIntroState.smooth(ms / 2000f);
    s.rect(0, 0, w, h, 0, ((int) ((1 - reveal) * 255) << 24) | 0x00040a14);
    float banner =
        UFGIntroState.smooth((ms - 1800) / 1100f) * UFGIntroState.smooth((6900 - ms) / 900f);
    if (banner > 0)
      matchCard(banner, (1 - banner) * w * .22f, h * .27f, ms < 3600);
    stageCaption(Math.max(banner, bannerShot), bannerShot > 0 ? h - 92 : h * .27f - 62);
    int side = ms < 15500 ? 0 : 1;
    float start = side == 0 ? 10300 : 15600, end = side == 0 ? 15300 : 20800;
    float slate =
        UFGIntroState.smooth((ms - start) / 700f) * UFGIntroState.smooth((end - ms) / 700f);
    if (slate > 0)
      introLineup(side, slate, ms - start);
    s.rect(w - 200, 34, 172, 44, 22, 0xb0060d18);
    s.stroke(w - 200, 34, 172, 44, 22, 0x6079d7fa, 1.2f);
    fit("ПРОПУСТИТЬ", w - 180, 63, 16, WHITE, true, 120);
    arrow(w - 46, 56, MINT, false);
    hit("presentation_skip", "", w - 200, 36, 172, 44);
  }
  /** 2027.54: "ФИНАЛ", "1/4 ФИНАЛА" ... in gold, over the match card and under the banner. */
  private void stageCaption(float a, float y) {
    String title = UFGMobileModel.importanceTitle(model.matchImportance);
    if (a <= 0 || title.isEmpty())
      return;
    float bw = Math.min(w * .6f, 60 + title.length() * 19), x = (w - bw) / 2;
    s.gradient(x - 60, y, bw / 2 + 60, 44, 0, 0x00060c16, alpha(0x060c16, .86f * a), false);
    s.gradient(x + bw / 2, y, bw / 2 + 60, 44, 0, alpha(0x060c16, .86f * a), 0x00060c16, false);
    s.gradient(x - 20, y + 42, bw / 2 + 20, 2, 0, 0x00d9a441, alpha(0xd9a441, a), false);
    s.gradient(x + bw / 2, y + 42, bw / 2 + 20, 2, 0, alpha(0xd9a441, a), 0x00d9a441, false);
    center(title, w / 2, y + 31, 25, alpha(0xffe2a8, a), true, bw);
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
    int onColour = light(colour) ? 0xff0b1421 : WHITE;
    float a = reveal;
    float pw = Math.min(w * .88f, 1080), ph = h - 104, px = (w - pw) / 2,
          py = 70 + (1 - reveal) * 24;
    s.rect(px - 1, py - 1, pw + 2, ph + 2, 10, alpha(0xffffff, .14f * a));
    s.rect(px, py, pw, ph, 10, alpha(0x050c18, .90f * a));
    float iw = Math.min(340, pw * .36f);
    s.gradient(px, py, iw, ph, 10, alpha(colour, (light(colour) ? .22f : .50f) * a), alpha(colour, 0),
        false);
    s.gradient(px, py, iw, 150, 0, alpha(0xffffff, .08f * a), alpha(0xffffff, 0), true);
    s.rect(px, py, pw, 3, 0, alpha(colour, a));
    crest(matchTeam(side == 0), px + 20, py + 20, 60);
    fit(side == 0 ? model.homeTitle : model.awayTitle, px + 94, py + 50, 23, WHITE, true, iw - 108);
    fit("СТАРТОВЫЙ СОСТАВ", px + 95, py + 72, 12, MINT, true, iw - 108);
    int n = Math.min(11, cards.size());
    String shape = formation(cards);
    if (!shape.isEmpty()) {
      fit("СХЕМА", px + 22, py + 108, 11, MUTED, true, 100);
      txt(shape, px + 22, py + 140, 32, WHITE, true);
    }
    Integer[] order = new Integer[n];
    for (int i = 0; i < n; i++) order[i] = i;
    java.util.Arrays.sort(order, (l, r) -> Float.compare(cards.get(r).y, cards.get(l).y));
    float listTop = py + 158, rowH = Math.min(30, (ph - 172) / Math.max(1, n));
    for (int k = 0; k < n; k++) {
      UFGMobileModel.PlayerCard p = cards.get(order[k]);
      float t = ease((elapsed - 150 - 70 * k) / 260f) * a, y = listTop + k * rowH;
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
      float t = ease((elapsed - 300 - 70 * k) / 300f) * a;
      if (t <= 0)
        continue;
      float r = tokenR * (.6f + .4f * t), x = cardX[i], y = cardY[i];
      s.circle(x + 1.5f, y + 2.5f, r + 2, alpha(0x000000, .40f * t));
      s.circle(x, y, r + 2, alpha(light(colour) ? 0x0b1421 : 0xffffff, .95f * t));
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
  private void result() {
    // The engine keeps the finished, paused stadium alive until Continue.
    // This panel is transparent outside its own bounds and reads MatchData.
    s.rect(0, 0, w, h, 0, 0x35040d19);
    float x = w * .11f, bw = w * .78f, top = 38;
    box(x, top, bw, h - 76, 0xf2081b30);
    center("UCHRASHUV YAKUNI", w / 2, top + 42, 19, MINT, true, bw - 60);
    crest(matchTeam(true), x + 27, top + 64, 58);
    crest(matchTeam(false), x + bw - 85, top + 64, 58);
    fit(model.homeTitle, x + 104, top + 99, 22, WHITE, true, bw * .33f - 55);
    String away = trim(model.awayTitle, 22, true, bw * .33f - 55);
    txt(away, x + bw - 104 - s.measure(away, 22, true), top + 99, 22, WHITE, true);
    center(model.homeScore + " : " + model.awayScore, w / 2, top + 105, 40, WHITE, true, 140);
    float rowsTop = top + 153, step = Math.min(48, (h - 310) / Math.max(1, model.stats.size()));
    for (int i = 0; i < model.stats.size(); i++) {
      String[] row = model.stats.get(i);
      float y = rowsTop + i * step;
      s.rect(x + 25, y - 19, bw - 50, step - 5, 2, i % 2 == 0 ? 0x701b334a : 0x201b334a);
      center(row[1], x + bw * .16f, y + 6, 20, WHITE, true, bw * .24f);
      center(row[0], w / 2, y + 5, 17, MUTED, false, bw * .43f);
      center(row[2], x + bw * .84f, y + 6, 20, WHITE, true, bw * .24f);
    }
    float y = h - 111, buttonWidth = (bw - 72) / 2;
    for (UFGMobileModel.Item item : model.items) {
      if (!item.enabled)
        continue;
      if (item.id.equals("button_gameover_history"))
        button("item:" + item.id, "", "UCHRASHUVLAR TARIXI", x + 24, y, buttonWidth, 54, false);
      else if (item.id.equals("button_gameover_ok"))
        button(
            "item:" + item.id, "", "DAVOM ETISH", x + 48 + buttonWidth, y, buttonWidth, 54, true);
    }
  }
  private boolean settingsMenu() {
    return model.settings;
  }
  static String localNote(String note) {
    return UFGRussian.text(note);
  }
  private void menu() {
    if ("pause".equals(model.kind)) {
      pauseMenu();
      return;
    }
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
      s.line(x - 20, top, x - 20, bottom, 0x604688ab, 1);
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
    float top = 160, bottom = h - 24, lw = Math.min(w * .43f, 560), lx = 28, ch = bottom - top;
    s.gradient(lx, top, lw, ch, 16, 0xf4163050, 0xf4071220, true);
    s.stroke(lx, top, lw, ch, 16, 0x35ffffff, 1.1f);
    s.rect(lx, top + 12, 5, ch - 24, 2.5f, model.homeColor);
    s.rect(lx + lw - 5, top + 12, 5, ch - 24, 2.5f, model.awayColor);
    center("МАТЧ НА ПАУЗЕ", lx + lw / 2, top + 28, 13, MINT, true, lw - 40);
    int minute = Math.max(0, model.seconds) / 60;
    pill(lx + lw / 2 - 42, top + 38, 84, 26, 0x3279d7fa, minute + "'", 14, WHITE);

    boolean hasStats = !model.stats.isEmpty();
    float cy = top + (hasStats ? 116 : Math.min(ch * .40f, 165));
    float off = lw * .30f, cr = Math.min(hasStats ? 38 : 48, lw * .09f);
    for (int side = 0; side < 2; side++) {
      float cx = lx + lw / 2 + (side == 0 ? -off : off);
      String logo = side == 0 ? model.homeLogo : model.awayLogo;
      String name = side == 0 ? model.homeTitle : model.awayTitle;
      s.circle(cx, cy, cr + 7, alpha(side == 0 ? model.homeColor : model.awayColor, .24f));
      UFGMobileModel.Team t = model.teamByName(name);
      if (t != null)
        crest(t, cx - cr, cy - cr, cr * 2);
      else if (!s.image(logo, cx - cr, cy - cr, cr * 2, cr * 2))
        center(side == 0 ? model.homeName : model.awayName, cx, cy + 7, 18, WHITE, true, cr * 2);
      center(name, cx, cy + cr + 24, 14, WHITE, true, off * 1.45f);
    }
    center(model.homeScore + " : " + model.awayScore, lx + lw / 2, cy + 16, hasStats ? 40 : 46,
        WHITE, true, lw * .30f);

    // Compact live match stats inside the pause card
    if (hasStats) {
      float sy = cy + cr + 42, sBottom = bottom - 90;
      int maxRows = Math.min(4, model.stats.size());
      float rowH = Math.max(22, Math.min(30, (sBottom - sy) / Math.max(1, maxRows)));
      for (int i = 0; i < maxRows; i++) {
        String[] row = model.stats.get(i);
        if (row.length < 3) continue;
        float ry = sy + i * rowH;
        txt(row[0], lx + 24, ry + 14, 13, WHITE, true);
        center(UFGRussian.text(row[1]), lx + lw / 2, ry + 14, 12, MUTED, false, lw * .45f);
        float rw2 = s.measure(row[2], 13, true);
        txt(row[2], lx + lw - 24 - rw2, ry + 14, 13, WHITE, true);
        s.rect(lx + 24, ry + rowH - 5, lw - 48, 2, 1, 0x20ffffff);
      }
    }

    List<UFGMobileModel.Item> rest = new ArrayList<>();
    UFGMobileModel.Item resume = null;
    for (UFGMobileModel.Item item : model.items)
      if (item.id.equals("button_resume"))
        resume = item;
      else
        rest.add(item);
    if (resume != null)
      button("item:" + resume.id, "", "ПРОДОЛЖИТЬ", lx + 20, bottom - 76, lw - 40, 56, true);
    if (model.roomActive)
      return;

    // Right-side action tiles
    List<String[]> tiles = new ArrayList<>();
    tiles.add(new String[] {"match_squad", "СОСТАВ"});
    String quit = null;
    for (UFGMobileModel.Item item : rest) {
      if (item.id.equals("button_quit")) {
        quit = item.id;
        continue;
      }
      tiles.add(new String[] {"item:" + item.id, mobileLabel(item.id, item.label)});
    }
    if (quit != null)
      tiles.add(new String[] {"item:" + quit, mobileLabel(quit, quit)});
    float gx = lx + lw + 16, gw = w - 28 - gx, gap = 12;
    int cols = gw > 500 ? 2 : 1, rows = (tiles.size() + cols - 1) / cols;
    float tw = (gw - gap * (cols - 1)) / cols;
    float th = Math.max(58, Math.min(90, (ch - gap * (rows - 1)) / rows));
    maxScroll = Math.max(0, rows * (th + gap) - gap - ch);
    scroll = Math.max(0, Math.min(scroll, maxScroll));
    s.clip(gx, top, gw, ch);
    for (int i = 0; i < tiles.size(); i++) {
      float x = gx + (i % cols) * (tw + gap), y = top + (i / cols) * (th + gap) - scroll;
      if (y + th < top || y > bottom)
        continue;
      String id = tiles.get(i)[0];
      boolean danger = id.endsWith("button_quit"), down = id.equals(pressedId);
      s.gradient(x, y, tw, th, 14, danger ? 0xf24a1822 : (down ? 0xf2286f9e : 0xf2162e4b),
          danger ? 0xf0200a10 : 0xf0091524, true);
      s.stroke(x, y, tw, th, 14, down ? MINT : danger ? 0x65ff4d5a : 0x30ffffff, 1.1f);
      int ink = danger ? 0xffff7a85 : MINT;
      s.rect(x + 14, y, tw - 28, 2.5f, 1, alpha(ink, danger ? .75f : .55f));
      float ix = x + th / 2 + 4;
      s.circle(ix, y + th / 2, th * .30f, alpha(ink, .16f));
      menuIcon(id, ix, y + th / 2, ink, th / 72f);
      label2(tiles.get(i)[1], x + th + 10, y + th / 2, 19, tw - th - 44);
      arrow(x + tw - 22, y + th / 2, danger ? ink : MUTED, false);
      hit(id, "", x, Math.max(top, y), tw, Math.min(bottom, y + th) - Math.max(top, y));
    }
    s.unclip();
    scrollbar(top, bottom);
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
    tiles.add(new String[] {"local.help", "УПРАВЛЕНИЕ", ""});
    if (!model.roomActive)  // 2027.7: the in-game cinematic trailer
      tiles.add(new String[] {"trailer", "ТРЕЙЛЕР", ""});
    for (UFGMobileModel.Item item : model.items)
      if (!model.roomActive)
        tiles.add(new String[] {"item:" + item.id, mobileLabel(item.id, item.label), ""});
    if (model.showAbout) {
      tiles.add(new String[] {"credits", "О ПРОГРАММЕ", ""});
      tiles.add(new String[] {"quit", "ВЫХОД", ""});
    }
    float top = 174, bottom = h - 24, gap = 14, gw = w - 56;
    int cols = gw > 900 ? 3 : 2, rows = (tiles.size() + cols - 1) / cols;
    float tw = (gw - gap * (cols - 1)) / cols, th = 112;
    maxScroll = Math.max(0, rows * (th + gap) - gap - (bottom - top));
    scroll = Math.max(0, Math.min(scroll, maxScroll));
    s.clip(28, top, gw, bottom - top);
    for (int i = 0; i < tiles.size(); i++) {
      float x = 28 + (i % cols) * (tw + gap), y = top + (i / cols) * (th + gap) - scroll;
      if (y + th < top || y > bottom)
        continue;
      String id = tiles.get(i)[0];
      boolean down = id.equals(pressedId), danger = id.equals("quit");
      s.gradient(x, y, tw, th, 16, down ? 0xf2286f9e : danger ? 0xf23a1822 : 0xf2183454,
          danger ? 0xf0180a10 : 0xf0091526, true);
      int ink = danger ? 0xffff7a85 : (id.equals("local.graphics") ? 0xffffc65a :
          id.equals("local.help") ? 0xff52d99b : MINT);
      s.stroke(x, y, tw, th, 16, down ? ink : alpha(ink, .35f), 1.1f);
      s.rect(x + 18, y, tw - 36, 3, 1.5f, alpha(ink, .75f));
      s.circle(x + 50, y + th / 2, 30, alpha(ink, .15f));
      s.oval(x + 20, y + th / 2 - 30, 60, 60, alpha(ink, .35f), 1.2f);
      menuIcon(id, x + 50, y + th / 2, ink, 1.1f);
      String value = tiles.get(i)[2];
      fit(tiles.get(i)[1], x + 98, y + (value.isEmpty() ? th / 2 + 8 : th / 2 - 4), 21, WHITE, true,
          tw - 140);
      if (!value.isEmpty())
        fit(value, x + 98, y + th / 2 + 22, 15, MINT, false, tw - 140);
      arrow(x + tw - 26, y + th / 2, MUTED, false);
      hit(id, "", x, Math.max(top, y), tw, Math.min(bottom, y + th) - Math.max(top, y));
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
        modeIcon(3, x, y, c);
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
    s.gradient(x, y, cw, 60, 12, down ? 0xf2286f9e : (enabled ? 0xf2172f49 : 0xb00c1d32),
        down ? 0xf0154a70 : 0xf00a1626, false);
    s.stroke(x, y, cw, 60, 12, down ? MINT : 0x2affffff, 1);
    s.circle(x + 34, y + 30, 19, enabled ? 0x2679d7fa : 0x18ffffff);
    menuIcon(id, x + 34, y + 30, enabled ? MINT : MUTED, .8f);
    float labelWidth = value.isEmpty() ? cw - 110 : cw * .58f - 70;
    fit(label, x + 66, y + 37, 20, enabled ? WHITE : MUTED, true, labelWidth);
    if (!value.isEmpty()) {
      String v = trim(value, 15, true, cw * .34f - 40);
      float vw = s.measure(v, 15, true) + 28;
      s.rect(x + cw - 48 - vw, y + 15, vw, 30, 15, 0x2879d7fa);
      txt(v, x + cw - 48 - vw + 14, y + 35, 15, MINT, true);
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
    txt("ЧАСТОТА КАДРОВ", 30, 192, 14, MINT, true);
    float half = (w - 70) / 2;
    String[][] rates = {{"30", "30 FPS", "Экономия батареи и нагрева"},
        {"60", "60 FPS", "Плавная картинка как на ТВ"}};
    for (int i = 0; i < 2; i++) {
      float x = 28 + i * (half + 14);
      boolean on = fps == Integer.parseInt(rates[i][0]);
      optionCard("local.fps", rates[i][0], rates[i][1], rates[i][2], x, 206, half, 84, on);
    }
    txt("КАЧЕСТВО ГРАФИКИ", 30, 334, 14, MINT, true);
    float cw = (w - 84) / 3;
    String[] notes = {"Простые тени · меньше болельщиков", "Тени · полные трибуны · трава",
        "Все эффекты · максимум деталей"};
    for (int i = 0; i < 3; i++) {
      float x = 28 + i * (cw + 14);
      optionCard("local.quality", "" + i, new String[] {"Низкое", "Среднее", "Высокое"}[i],
          notes[i], x, 348, cw, 110, quality == i);
      for (int b = 0; b <= i; b++)  // quality meter
        s.rect(x + 20 + b * 22, 348 + 88, 16, 6, 3, quality == i ? MINT : 0x4500d4ff);
    }
    txt("ГАЗОН · СО СЛЕДУЮЩЕГО МАТЧА", 30, 492, 14, MINT, true);
    String[][] turfs = {{"0", "Классика", "Оригинальный газон League Soccer"},
        {"1", "UFG 2027", "Улучшенный газон (полосы, свет)"}};
    for (int i = 0; i < 2; i++)
      optionCard("local.turf", turfs[i][0], turfs[i][1], turfs[i][2], 28 + i * (half + 14), 506,
          half, 84, turf == i);
  }
  private void optionCard(String id, String value, String title, String note, float x, float y,
      float width, float height, boolean on) {
    if (on) {
      s.rect(x - 1, y - 1, width + 2, height + 2, 15, 0x6079d7fa);
      s.gradient(x, y, width, height, 14, 0xff1f5f8f, 0xff0e2f4d, true);
    } else {
      s.gradient(x, y, width, height, 14, 0xf2172f49, 0xf00a1626, true);
      s.stroke(x, y, width, height, 14, id.equals(pressedId) ? MINT : 0x2affffff, 1);
    }
    s.oval(x + width - 36, y + 16, 20, 20, on ? MINT : 0x60ffffff, 2);
    if (on)
      s.circle(x + width - 26, y + 26, 5, MINT);
    fit(title, x + 20, y + 36, 22, WHITE, true, width - 70);
    fit(note, x + 20, y + 62, 14, on ? 0xffcfe6f5 : MUTED, false, width - 40);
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
      s.rect(tx, ty, tw, 44, 22, 0xd8081524);
      s.stroke(tx, ty, tw, 44, 22, 0x6079d7fa, 1.2f);
      s.circle(tx + 24, ty + 22, 10, BLUE);
      center("?", tx + 24, ty + 28, 15, WHITE, true, 16);
      fit(tip, tx + 44, ty + 28, 17, WHITE, true, tw - 60);
    }
    y -= 6; // messages keep their spacing below the slimmer bar
    if (messages && !model.matchMessage.isEmpty()) {
      float top = y + 58;
      if (model.offside) {
        s.rect(x, top, 236, 54, 9, 0xf011243b);
        s.stroke(x, top, 236, 54, 9, 0x886c9dfa, 1);
        s.line(x + 20, top + 14, x + 20, top + 39, BLUE, 2);
        s.rect(x + 21, top + 14, 17, 11, 2, BLUE);
        s.rect(x + 29, top + 20, 9, 5, 1, 0xffdbe8fa);
        txt("ОФСАЙД", x + 52, top + 25, 18, WHITE, true);
        txt("Положение вне игры", x + 52, top + 43, 13, MUTED, false);
      } else {
        s.rect(x, top, 348, 46, 9, 0xec11243b);
        s.rect(x, top + 10, 3, 26, 1, BLUE);
        fit(model.matchMessage, x + 15, top + 29, 18, WHITE, true, 318);
      }
    }
  }
  // 2027.11 scoreboard in the eFootball idiom: a deep blue bar, a team-colour edge, white
  // short names, the two scores in yellow cells and the clock in a yellow cell on the right.
  // [| HOME][0][0][AWAY][12:34] (+added)
  private void scoreboard(float x, float y, int clockSeconds) {
    final float h = 38, edge = 5, teamW = 86, cellW = 36, clockW = 78, gap = 2;
    final int bar = 0xf2071124, yellow = 0xffffd54f, ink = 0xff060c18;
    final float total = edge + teamW + cellW * 2 + gap * 3 + teamW + edge + clockW;
    s.rect(x + 2, y + 3, total, h, 5, 0x66000000);
    s.gradient(x, y, total, h, 5, 0xf40c1a36, 0xf4050b18, true);
    s.stroke(x, y, total, h, 5, 0x4500d4ff, 1f);
    s.rect(x, y, edge, h, 2, model.homeColor);
    float cx = x + edge;
    center(model.homeName, cx + teamW / 2, y + 26, 20, WHITE, true, teamW - 10);
    cx += teamW + gap;
    s.rect(cx, y + 3, cellW, h - 6, 3, yellow);
    center(Integer.toString(model.homeScore), cx + cellW / 2, y + 27, 22, ink, true, cellW - 4);
    cx += cellW + gap;
    s.rect(cx, y + 3, cellW, h - 6, 3, yellow);
    center(Integer.toString(model.awayScore), cx + cellW / 2, y + 27, 22, ink, true, cellW - 4);
    cx += cellW + gap;
    center(model.awayName, cx + teamW / 2, y + 26, 20, WHITE, true, teamW - 10);
    cx += teamW;
    s.rect(cx, y, edge, h, 1, model.awayColor);
    cx += edge;
    s.rect(cx, y, clockW, h, 4, 0xff00e5ff);
    center(String.format(Locale.ROOT, "%02d:%02d", clockSeconds / 60, clockSeconds % 60),
        cx + clockW / 2, y + 26, 20, ink, true, clockW - 8);
    if (model.addedMinutes > 0) {
      float ex = x + total + 6;
      s.rect(ex, y + 5, 44, h - 10, 4, 0xff00e676);
      center("+" + model.addedMinutes, ex + 22, y + 25, 16, ink, true, 40);
    }
  }
  private UFGMobileModel.Team matchTeam(boolean side) {
    return new UFGMobileModel.Team(0, side ? model.homeTitle : model.awayTitle,
        side ? model.homeName : model.awayName, side ? model.homeLogo : model.awayLogo, "");
  }
  private void help() {
    String[][] lines = {{"ДЖОЙСТИК", "Ведение за пальцем. Отпустить — остановка."},
        {"ПАС / НАВЕС", "Касание — низом. Свайп вверх/вниз — высокий пас."},
        {"СИЛА", "Удержание в сторону — заряд. Отпустить — удар/пас."},
        {"УДАР", "Свайп вверх — подсечка. Вниз — кручёный удар."},
        {"РЫВОК", "Удержание — бег. 3 нажатия — проброс. Свайп — финт."},
        {"ПРЕССИНГ", "Удержание — активный отбор. Свайп вбок — опека."},
        {"ПОДКАТ", "Касание — подкат за мячом."},
        {"СМЕНА ИГРОКА", "Касание — переключение на ближайшего игрока."},
        {"СТАНДАРТЫ", "Пенальти/штрафной: рисуй дугу пальцем по экрану."}};
    float cw = (w - 76) / 2;
    for (int i = 0; i < lines.length; i++) {
      float x = 28 + (i % 2) * (cw + 20), y = 178 + (i / 2) * 86;
      s.gradient(x, y, cw, 74, 10, 0xf20c1a30, 0xf2050b16, true);
      s.stroke(x, y, cw, 74, 10, 0x3500d4ff, 1f);
      s.rect(x, y + 14, 3.5f, 46, 2, MINT);
      txt(lines[i][0], x + 18, y + 28, 17, MINT, true);
      fit(lines[i][1], x + 18, y + 54, 14, WHITE, false, cw - 34);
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
  private static final int PM_INK = 0xff111a2b, PM_GREY = 0xff6b778a, PM_BLUE = 0xff1f7cf2;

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
      whiteDialog("Уровень соперника", "Как сильно будет играть команда соперника.",
          PREMATCH_LEVELS, prematchChoice);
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
      String[] titles = {"Длительность матча", "Время суток", "Погода"};
      String[] subs = {"Сколько минут длится матч.", "Дневной матч или вечерний под прожекторами.",
          "Авто - как повезёт в день матча."};
      whiteDialog(titles[prematchRow], subs[prematchRow], prematchOptions(prematchRow),
          prematchChoice);
    }
  }

  /** A white dialog: title, one grey line, options with a blue tick, "Отмена" / "Готово". */
  private void whiteDialog(String title, String sub, String[] options, int selected) {
    float dw = Math.min(w * .64f, 760), rowH = Math.min(56, (h - 300) / Math.max(4, options.length));
    float dh = 118 + rowH * options.length + 96, dx = (w - dw) / 2, dy = Math.max(16, (h - dh) / 2);
    s.rect(dx, dy + 4, dw, dh, 18, 0x40000000);
    s.rect(dx, dy, dw, dh, 18, 0xffffffff);
    txt(title, dx + 34, dy + 56, 30, PM_INK, true);
    fit(sub, dx + 34, dy + 88, 15, PM_GREY, false, dw - 68);
    float ry = dy + 114;
    s.rect(dx + 34, ry - 1, dw - 68, 1, 0, 0xffe3e7ee);
    for (int i = 0; i < options.length; i++) {
      float y = ry + i * rowH;
      if ("pm.opt".equals(pressedId) && pressedValue.equals("" + i))
        s.rect(dx + 20, y, dw - 40, rowH, 8, 0xfff2f5fa);
      if (i == selected) {
        float cx = dx + 46, cy = y + rowH / 2;
        s.line(cx - 9, cy, cx - 3, cy + 7, PM_BLUE, 3.2f);
        s.line(cx - 3, cy + 7, cx + 10, cy - 8, PM_BLUE, 3.2f);
      }
      txt(options[i], dx + 74, y + rowH / 2 + 8, 21, i == selected ? PM_BLUE : PM_INK, i == selected);
      s.rect(dx + 34, y + rowH - 1, dw - 68, 1, 0, 0xffe3e7ee);
      hit("pm.opt", "" + i, dx + 20, y, dw - 40, rowH);
    }
    float by = dy + dh - 78, bw = (dw - 34 * 2 - 16) / 2;
    lightButton("pm.cancel", "Отмена", dx + 34, by, bw, 56);
    lightButton("pm.ok", "Готово", dx + 34 + bw + 16, by, bw, 56);
  }
  private void lightButton(String id, String label, float x, float y, float bw, float bh) {
    boolean down = id.equals(pressedId);
    s.rect(x, y, bw, bh, 12, down ? 0xffb9d5f3 : 0xffd6e7f8);
    center(label, x + bw / 2, y + bh / 2 + 8, 21, PM_BLUE, true, bw - 20);
    hit(id, "", x, y, bw, bh);
  }

  private void prematchBackdrop() {
    s.gradient(0, 0, w, h, 0, 0xff0d1830, 0xff04070f, true);
    s.polygon(new float[] {w * .10f, w * .34f, w * .20f, -w * .04f},
        new float[] {0, 0, h, h}, 0x0c3d7bff);
    s.polygon(new float[] {w * .78f, w * 1.02f, w * .90f, w * .66f},
        new float[] {0, 0, h, h}, 0x0a3d7bff);
    s.gradient(0, h * .72f, w, h * .28f, 0, 0x00000000, 0x80000000, true);
  }
  static final long PREMATCH_PREPARE_MS = 3000;
  private void prematchPreparing() {
    prematchBackdrop();
    UFGMobileModel.Team a = model.team(prematchHome), b = model.team(prematchAway);
    float cx = w / 2, cy = h / 2 - 30;
    // 2027.50: both clubs face each other while the match is prepared, a slim bar fills in 3 s
    float size = Math.min(120, h * .22f);
    float t = Math.min(1f, (timeMs - prematchAt) / (float) PREMATCH_PREPARE_MS);
    float ease = 1f - (1f - Math.min(1f, t * 3f)) * (1f - Math.min(1f, t * 3f));
    float spread = w * .22f + (1f - ease) * 40;
    crest(a, cx - spread - size / 2, cy - size / 2, size);
    crest(b, cx + spread - size / 2, cy - size / 2, size);
    center(a == null ? "Хозяева" : a.name, cx - spread, cy + size / 2 + 34, 19, WHITE, true, w * .30f);
    center(b == null ? "Гости" : b.name, cx + spread, cy + size / 2 + 34, 19, WHITE, true, w * .30f);
    s.stroke(cx - 22, cy - 22, 44, 44, 22, 0x33ffffff, 3);
    float angle = (timeMs % 1100) * (360f / 1100f);
    s.arcFrom(cx, cy, 22, angle - 90, 100, 0xffffffff, 3.5f);
    float bw = Math.min(420, w * .40f), by = h - 118;
    s.rect(cx - bw / 2, by, bw, 4, 2, 0x26ffffff);
    s.rect(cx - bw / 2, by, Math.max(4, bw * t), 4, 2, 0xff3ea8ff);
    center("Подготовка матча", cx, by - 18, 17, 0xd8ffffff, true, w - 80);
    center(prematchLight() + "  ·  " + prematchWeather() + "  ·  " + prematchMinutes(minutes),
        cx, by + 34, 14, 0xff9fb0c8, false, w - 80);
  }
  private void prematchTeam(UFGMobileModel.Team team, float cx, float cy, String role) {
    float size = Math.min(170, h * .30f);
    s.circle(cx, cy, size * .70f, 0x10ffffff);
    s.circle(cx, cy, size * .56f, 0x0cffffff);
    crest(team, cx - size / 2, cy - size / 2, size);
    center(team == null ? "Клуб" : team.name, cx, cy + size * .5f + 52, 24, WHITE, true, w * .26f);
    center(role, cx, cy + size * .5f + 78, 14, 0xff9fb0c8, false, w * .26f);
  }
  private void conditionIcon(float x, float y, int c) {
    if (lighting == 2) {  // crescent
      s.circle(x, y, 9, c);
      s.circle(x + 5, y - 4, 8, 0xff0d1830);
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
    UFGMobileModel.Team a = model.team(prematchHome), b = model.team(prematchAway);
    center(prematchTitle, w / 2, 46, 21, WHITE, true, w * .5f);
    s.rect(w / 2 - 170, 60, 340, 1, 0, 0x40ffffff);
    String info = prematchLight() + "  ·  " + prematchWeather() + "  ·  " + prematchMinutes(minutes);
    float iw = s.measure(info, 17, true);
    conditionIcon(w / 2 - iw / 2 - 18, 86, 0xffffffff);
    center(info, w / 2 + 12, 92, 17, 0xffe4ebf5, true, w * .5f);
    // our stadium at the chosen time of day, rendered by the game itself (tools/mobile_preview)
    float px = w * .29f, pw = w * .42f, py = 118, ph = h - 118 - 158;
    String photo = weather == 2 ? "media/ui/prematch_rain.jpg"
        : lighting == 2         ? "media/ui/prematch_evening.jpg"
                                : "media/ui/prematch_day.jpg";
    s.rect(px - 2, py - 2, pw + 4, ph + 4, 14, 0x2effffff);
    if (!s.imageCover(photo, px, py, pw, ph))
      s.gradient(px, py, pw, ph, 12, 0xff1d3b62, 0xff0b1a2e, true);
    s.gradient(px, py + ph * .62f, pw, ph * .38f, 0, 0x0004070f, 0xb004070f, true);
    prematchTeam(a, w * .145f, h * .40f, prematchCompetition ? "" : "Хозяева");
    prematchTeam(b, w * .855f, h * .40f, prematchCompetition ? "" : "Гости");
    // "Параметры матча" (outlined), "Назад", "Начать матч"
    float bw = 290, bh = 54, bx = (w - bw) / 2, by = h - 140;
    boolean down = "pm.params".equals(pressedId);
    s.rect(bx, by, bw, bh, bh / 2, down ? 0x33ffffff : 0x14ffffff);
    s.stroke(bx, by, bw, bh, bh / 2, 0xe6ffffff, 2);
    center("Параметры матча", w / 2, by + bh / 2 + 7, 19, WHITE, true, bw - 30);
    hit("pm.params", "", bx, by, bw, bh);
    navButton("pm.back", "Назад", 28, h - 80, 230, 58, false);
    navButton("pm.start", "Начать матч", w - 28 - 300, h - 80, 300, 58, true);
  }
  private void navButton(String id, String label, float x, float y, float bw, float bh,
      boolean forward) {
    boolean down = id.equals(pressedId);
    s.gradient(x, y, bw, bh, 10, down ? 0xff1564d8 : 0xff1f7cf2, down ? 0xff0a9bd0 : 0xff12b6e8,
        false);
    float mid = y + bh / 2;
    if (forward) {
      fit(label, x + 26, mid + 8, 21, WHITE, true, bw - 70);
      s.line(x + bw - 34, mid - 9, x + bw - 25, mid, WHITE, 3);
      s.line(x + bw - 25, mid, x + bw - 34, mid + 9, WHITE, 3);
    } else {
      s.line(x + 32, mid - 9, x + 23, mid, WHITE, 3);
      s.line(x + 23, mid, x + 32, mid + 9, WHITE, 3);
      fit(label, x + 52, mid + 8, 21, WHITE, true, bw - 70);
    }
    hit(id, "", x, y, bw, bh);
  }
  private void prematchParams() {
    s.rect(0, 0, w, h, 0, 0xff05080f);
    s.gradient(0, 0, w, 150, 0, 0xff0d1830, 0xff05080f, true);
    float padX = Math.max(40, w * .08f);
    txt("Параметры матча", padX, 92, 32, WHITE, true);
    s.rect(padX, 106, 56, 3, 1.5f, PM_BLUE);
    String[] labels = {"Длительность", "Время суток", "Погода"};
    String[] values = {prematchMinutes(minutes), prematchLight(), prematchWeather()};
    float top = 140, rowH = 66, rw = w - padX * 2;
    for (int i = 0; i < labels.length; i++) {
      float y = top + i * rowH;
      if ("pm.row".equals(pressedId) && pressedValue.equals("" + i))
        s.rect(padX - 12, y, rw + 24, rowH, 6, 0x12ffffff);
      txt(labels[i], padX, y + rowH / 2 + 8, 21, 0xffc9d2df, false);
      float vw = s.measure(values[i], 21, true);
      txt(values[i], padX + rw - 30 - vw, y + rowH / 2 + 8, 21, WHITE, true);
      float cx = padX + rw - 10, cy = y + rowH / 2;
      s.line(cx - 5, cy - 8, cx + 3, cy, 0xffc9d2df, 2.4f);
      s.line(cx + 3, cy, cx - 5, cy + 8, 0xffc9d2df, 2.4f);
      s.rect(padX, y + rowH - 1, rw, 1, 0, 0x26ffffff);
      hit("pm.row", "" + i, padX - 12, y, rw + 24, rowH);
    }
    navButton("pm.back", "Назад", 28, h - 80, 230, 58, false);
  }

  private void trainingHubOverlay(float W, float H) {
    hits.clear();
    // 2027.48: a calm light page - white cards, one blue accent, short names, no stripes.
    final int bg = 0xfff1f3f6, ink = 0xff121a2a, grey = 0xff7a8597, blue = 0xff1f7cf2;
    s.rect(0, 0, W, H, 0, bg);

    float padX = Math.max(24, W * 0.045f);
    float topY = 22;
    boolean backDown = "local.trainingHubClose".equals(pressedId);
    s.rect(padX, topY, 44, 44, 22, backDown ? 0xffe3edfb : 0xffffffff);
    arrow(padX + 23, topY + 22, ink, true);
    hit("local.trainingHubClose", "", padX - 6, topY - 6, 56, 56);
    txt("Тренировка", padX + 60, topY + 31, 24, ink, true);

    // Substitutes in bibs (the training match): one quiet switch on the right.
    float sw = 40, sh = 22, sx = W - padX - sw, sy = topY + 11;
    s.rect(sx, sy, sw, sh, sh / 2, trainingSubsBibs ? blue : 0xffc9cfd8);
    s.circle(trainingSubsBibs ? sx + sw - sh / 2 : sx + sh / 2, sy + sh / 2, sh / 2 - 3, 0xffffffff);
    String bibs = "Манишки у запасных";
    float bw = s.measure(bibs, 12, false);
    txt(bibs, sx - 10 - bw, sy + 15, 12, grey, false);
    hit("local.trainingBibs", "", sx - 16 - bw, sy - 10, bw + sw + 22, sh + 20);

    // mode ids: ufg::training::Mode (1 pass, 2 dribble, 3 shots, 4 FK, 5 penalty, 8 corner,
    // 6 attack practice = our team against the keeper, 7 match)
    final int[] modes = {1, 2, 3, 4, 5, 8, 6, 7};
    final String[] names = {"Пасы", "Дриблинг", "Удары", "Штрафные", "Пенальти", "Угловые",
        "Отработка атак", "Матч"};
    final String[] subs = {"Передачи по фишкам", "Обводка конусов", "Один на один с вратарём",
        "Выбор места и удар", "Удар с точки", "Подачи в штрафную", "Только вратарь соперника",
        "Основа против запасных"};

    float gridTop = topY + 74;
    float gridW = W - padX * 2;
    float gridH = H - gridTop - 24;
    int cols = W >= 720 ? 4 : 2;
    int rows = (modes.length + cols - 1) / cols;
    float gap = 12;
    float cw = (gridW - gap * (cols - 1)) / cols;
    float ch = Math.min(220, (gridH - gap * (rows - 1)) / rows);

    for (int i = 0; i < modes.length; i++) {
      float x = padX + (i % cols) * (cw + gap);
      float y = gridTop + (i / cols) * (ch + gap);
      String hid = "train:" + modes[i];
      boolean down = hid.equals(pressedId);
      s.rect(x, y + 2, cw, ch, 12, 0x14000000);
      s.rect(x, y, cw, ch, 12, down ? 0xffe8f1fe : 0xffffffff);
      drillIcon(i, x + 22, y + 22, Math.min(46, ch * .3f), blue);
      fit(names[i], x + 22, y + ch - 42, 18, ink, true, cw - 44);
      fit(subs[i], x + 22, y + ch - 20, 12, grey, false, cw - 44);
      hit(hid, "", x, y, cw, ch);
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
