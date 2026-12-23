// UFG_MODIFIED_NOTICE: UFG Football 2027 titles of the trailer, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

/**
 * Everything drawn over the picture of the trailer - the opening title, the names in the close-ups
 * and the last emblem - as a function of the film's own time. 2027.57.1: the film in the game is a
 * finished video (UFGFilmActivity); these titles are laid over its frames by tools/film, and the
 * live trailer (UFGMobileView), which is only shown when a phone cannot play the video, calls the
 * same function. No words but the name of the game and of the five players. The coloured backdrop
 * belongs to the title and to the last emblem; every other change is a plain cut on a drum.
 */
final class UFGTrailerFilm {
  static final int FPS = 60;
  /** Indices of the JSON array "trailerPlan" (ufg::Match::TrailerPlan), ms of the film. */
  static final int TITLE = 0, STARS = 1, STAR = 2, ATTACK = 3, STRIKE = 4, NET = 5, LAST = 6, END = 7;
  static final int PLAN = 8, NAMES = 5;
  static final float SCOPE = 2.39f;
  static final int WIDTH = 1920, HEIGHT = 800;  // the picture of the video
  static final int CURTAIN_MS = 620;  // from edge to edge
  private static final int NIGHT = 0xff070c26, BLUE = 0xff10276b, CRIMSON = 0xffa30f2b, GOLD = 0xffffc857;

  volatile int[] plan = {3400, 23100, 1700, 33000, 47770, 52080, 64830, 70430};
  volatile String[] names = {"", "", "", "", ""};

  void set(int[] plan, String[] names) {
    if (plan != null && plan.length >= PLAN)
      this.plan = plan;
    if (names != null && names.length >= NAMES)
      this.names = names;
  }
  int frames() {
    return Math.round(plan[END] * FPS / 1000f);
  }
  // --- what moves when ------------------------------------------------------------------------
  /** How far the backdrop has travelled: 0 not yet there, .5 it stands, 1 gone; -1 far from it. */
  private float backdrop(float ms) {
    if (ms < plan[TITLE] + CURTAIN_MS)  // it stands from the first frame
      return .5f + Math.max(0, (ms - plan[TITLE]) / CURTAIN_MS);
    if (ms > plan[LAST])
      return Math.min(.5f, (ms - plan[LAST]) / CURTAIN_MS);
    return -1;
  }
  /** Something is on the picture at this time (the video uploads its layer only then). */
  boolean visible(float ms) {
    return backdrop(ms) > 0 && backdrop(ms) < 1 || star(ms) >= 0;
  }
  /** It changes from frame to frame now: the screen has to be drawn at full rate. */
  boolean moving(float ms) {
    return visible(ms) || visible(ms + 60);
  }
  private int star(float ms) {
    if (ms < plan[STARS] || ms >= plan[ATTACK] || plan[STAR] <= 0)
      return -1;
    return Math.min(NAMES - 1, (int) ((ms - plan[STARS]) / plan[STAR]));  // the last one stays longer
  }
  // --- drawing --------------------------------------------------------------------------------
  /** The whole screen is w x h; the picture of the film is the 2.39 : 1 strip in its middle. */
  void draw(UFGMobileScene.Surface s, float w, float h, float ms) {
    final float ph = Math.min(h, w / SCOPE), top = (h - ph) / 2, k = ph / 640;
    final int star = star(ms);
    if (star >= 0 && names[star] != null && !names[star].isEmpty())
      name(s, w, top, ph, k, names[star], ms - plan[STARS] - star * plan[STAR],
          star < NAMES - 1 ? plan[STAR] : plan[ATTACK] - plan[STARS] - star * plan[STAR]);
    final float back = backdrop(ms);
    if (back > 0 && back < 1) {
      float x = cloth(s, w, top, ph, k, back, ms);
      if (ms < plan[TITLE] + CURTAIN_MS)
        emblem(s, w / 2 + x, top + ph / 2, k, ms - 250);
      else
        emblem(s, w / 2 + x, top + ph / 2, k, ms - plan[LAST] - 330);
    }
    // The first and the last moment: light comes up, light goes out.
    final float dark = Math.max(1 - ms / 420f, (ms - (plan[END] - 620)) / 560f);
    if (dark > 0)
      s.rect(0, top, w, ph, 0, UFGMobileScene.alpha(0xff050816, Math.min(1, dark)));
    if (top > .5f) {
      s.rect(0, 0, w, top, 0, 0xff000000);
      s.rect(0, h - top, w, top, 0, 0xff000000);
    }
  }
  private static float[] xs(float x, float width, float lean) {
    return new float[] {x + lean, x + width + lean, x + width - lean, x - lean};
  }
  /** The backdrop at t; returns how far its middle is from the middle of the screen. */
  private float cloth(UFGMobileScene.Surface s, float w, float top, float ph, float k, float t, float ms) {
    top -= 1;  // under the edges of the bars
    ph += 2;
    final float lean = ph * UFGMenuKit.LEAN / 2 * 1.6f, cover = w * 1.12f + 2 * lean, edge = 26 * k;
    // It comes fast, stands and leaves fast.
    float d = (t - .5f) * 2, a = Math.max(0, Math.abs(d) - .16f) / .84f;
    final float x = Math.signum(d) * (float) Math.pow(a, 1.55) * (cover / 2 + w / 2 + lean + edge * 3);
    final float left = w / 2 + x - cover / 2;
    final float[] ys = {top, top, top + ph, top + ph};
    // golden light runs ahead of both edges
    s.shade(xs(left - edge * 2.6f, edge * 2.6f, lean), ys, 0x00ffc857, 0x66ffc857, false);
    s.shade(xs(left + cover, edge * 2.6f, lean), ys, 0x66ffc857, 0x00ffc857, false);
    s.shade(xs(left, cover * .56f, lean), ys, NIGHT, BLUE, false);
    s.shade(xs(left + cover * .56f - 1, cover * .44f + 1, lean), ys, BLUE, CRIMSON, false);
    // floodlights that cross slowly
    for (int i = 0; i < 6; i++) {
      float phase = ms * (.016f + .004f * (i % 3)) * k * (i % 2 == 0 ? 1 : -.7f);
      float bw = (60 + 46 * (i % 3)) * k, bx = left + cover * (.10f + .155f * i) + phase;
      float x0 = Math.max(left, bx), x1 = Math.min(left + cover, bx + bw);
      if (x1 > x0)
        s.shade(xs(x0, x1 - x0, lean), ys, i % 2 == 0 ? 0x1cffffff : 0x14ffd98a, 0x02ffffff, true);
    }
    // The shade above and below comes and goes softly, and only while the cloth covers the picture.
    final float still = UFGMenuKit.smooth((.27f - Math.abs(d)) / .27f);
    if (still > 0) {
      s.gradient(0, top, w, ph * .30f, 0, UFGMobileScene.alpha(0xff030616, .44f * still), 0x00030616, true);
      s.gradient(0, top + ph * .66f, w, ph * .34f, 0, 0x00030616, UFGMobileScene.alpha(0xff030616, .56f * still), true);
    }
    // sparks of the evening
    for (int i = 0; i < 26; i++) {
      float life = (ms * (.00016f + .00005f * (i % 4)) + i * .37f) % 1f, px = left + cover * ((i * .6180f) % 1f);
      float sway = (float) Math.sin(ms * .0011f + i * 2.1f) * 14 * k;
      float py = top + ph * (1.02f - life * 1.05f), glow = (float) Math.sin(life * Math.PI);
      if (px > left + lean && px < left + cover - lean)
        s.circle(px + sway, py, (1.2f + (i % 3) * .7f) * k, UFGMobileScene.alpha(GOLD, .55f * glow));
    }
    s.polygon(xs(left, 5 * k, lean), ys, GOLD);
    s.polygon(xs(left + cover - 5 * k, 5 * k, lean), ys, GOLD);
    return x;
  }
  /** UFG, a golden line, FOOTBALL 27: the letters arrive one after another, light runs over them. */
  private void emblem(UFGMobileScene.Surface s, float cx, float cy, float k, float age) {
    final String big = "UFG", word = "FOOTBALL", number = "27";
    // the year stands behind it all, huge and hardly seen
    final float ghost = UFGMenuKit.smooth(age / 900f), huge = 720 * k;
    s.display(number, cx + 60 * k + age * .006f * k, cy + 262 * k, huge, UFGMobileScene.alpha(0xffffffff, .055f * ghost));
    final float size = 292 * k, small = 112 * k;
    float total = s.displayWidth(big, size), x = cx - total / 2 - 8 * k;
    final float base = cy + 34 * k;
    for (int i = 0; i < big.length(); i++) {
      String letter = big.substring(i, i + 1);
      float in = UFGMenuKit.land((age - i * 90) / 460f);
      if (in > 0) {
        float dx = (1 - in) * -90 * k, a = Math.min(1, in * 1.4f);
        s.display(letter, x + dx + 7 * k, base + 8 * k, size, UFGMobileScene.alpha(0xff02040f, a * .55f));
        s.displayShade(letter, x + dx, base, size, UFGMobileScene.alpha(0xffffffff, a),
            UFGMobileScene.alpha(0xffa9b4cf, a));
      }
      x += s.displayWidth(big.substring(0, i + 1), size) - s.displayWidth(big.substring(0, i), size);
    }
    final float line = UFGMenuKit.land((age - 330) / 520f), half = 330 * k * line;
    if (line > 0) {
      s.gradient(cx - half, base + 26 * k, half, 3.4f * k, 0, 0x00ffc857, GOLD, false);
      s.gradient(cx, base + 26 * k, half, 3.4f * k, 0, GOLD, 0x00ffc857, false);
    }
    final float gap = 20 * k, ww = s.displayWidth(word, small), nw = s.displayWidth(number, small);
    final float in = UFGMenuKit.land((age - 420) / 520f), row = base + 138 * k;
    if (in > 0) {
      float a = Math.min(1, in * 1.3f), x0 = cx - (ww + gap + nw) / 2, slide = (1 - in) * 70 * k;
      s.displayShade(word, x0 + slide, row, small, UFGMobileScene.alpha(0xffffffff, a),
          UFGMobileScene.alpha(0xffc3cbdd, a));
      s.displayShade(number, x0 + ww + gap + slide * 1.8f, row, small, UFGMobileScene.alpha(0xffffe39a, a),
          UFGMobileScene.alpha(0xfff0a020, a));
    }
    // one light over the big letters
    final float run = (age - 900) / 700f;
    if (run > 0 && run < 1) {
      float gx = cx - total / 2 - 60 * k + (total + 120 * k) * run;
      s.clip(gx - 26 * k, base - size, 52 * k, size * 1.1f);
      s.display(big, cx - total / 2 - 8 * k, base, size, UFGMobileScene.alpha(0xffffe9b0, (float) Math.sin(run * Math.PI)));
      s.unclip();
    }
  }
  /** The surname in a close-up: it slides in on its line and leaves before the cut. */
  private void name(UFGMobileScene.Surface s, float w, float top, float ph, float k, String text, float age,
      float length) {
    final float in = UFGMenuKit.land((age - 120) / 380f), out = UFGMenuKit.smooth((age - (length - 230)) / 200f);
    final float a = Math.min(1, in * 1.3f) * (1 - out);
    if (a <= .01f)
      return;
    float size = 74 * k;
    text = text.toUpperCase(java.util.Locale.ROOT);
    final float max = w * .46f, width = s.displayWidth(text, size);
    if (width > max)
      size *= max / width;
    final float x = w * .075f - (1 - in) * 60 * k + out * 40 * k, y = top + ph * .84f;
    // a soft shade keeps the letters readable on a light shirt
    s.gradient(0, y - size * 1.25f, w * .62f, size * 1.75f, 0, UFGMobileScene.alpha(0xff050816, .52f * a), 0x00050816, false);
    final float bar = size * .92f;
    s.polygon(new float[] {x - 22 * k + bar * .11f, x - 13 * k + bar * .11f, x - 13 * k - bar * .11f, x - 22 * k - bar * .11f},
        new float[] {y - bar * .86f, y - bar * .86f, y + bar * .10f, y + bar * .10f}, UFGMobileScene.alpha(GOLD, a));
    s.displayShade(text, x, y, size, UFGMobileScene.alpha(0xffffffff, a), UFGMobileScene.alpha(0xffcfd6e6, a));
  }

  // --- the player of the video ----------------------------------------------------------------
  /** The size of the picture on a screen of w x h: the whole width, or the whole height. */
  static int[] fit(int w, int h) {
    if (w <= 0 || h <= 0)
      return new int[] {0, 0};
    final float shape = WIDTH / (float) HEIGHT;
    return w <= h * shape ? new int[] {w, Math.round(w / shape)} : new int[] {Math.round(h * shape), h};
  }
  private static final float CLOSE_W = 190, CLOSE_H = 58, CLOSE_TOP = 26;
  private static float closeX(float w) {
    return w * .95f - CLOSE_W;
  }
  /** The button that a touch brings up: it closes the film. */
  static void close(UFGMobileScene.Surface s, float w, float light, boolean down) {
    final float x = closeX(w), y = CLOSE_TOP, d = CLOSE_H * UFGMenuKit.LEAN / 2, c = y + CLOSE_H / 2, u = 8;
    s.polygon(new float[] {x + d, x + CLOSE_W + d, x + CLOSE_W - d, x - d}, new float[] {y, y, y + CLOSE_H, y + CLOSE_H},
        UFGMobileScene.alpha(down ? 0xffc8102a : 0xff101018, .86f * light));
    final int white = UFGMobileScene.alpha(0xffffffff, light);
    for (int i = -1; i < 2; i += 2)
      s.polygon(new float[] {x + 30 - u - 1.6f, x + 30 - u + 1.6f, x + 30 + u + 1.6f, x + 30 + u - 1.6f},
          new float[] {c - i * u, c - i * u, c + i * u, c + i * u}, white);
    s.display("ЗАКРЫТЬ", x + 54, c + 11, 32, white);
  }
  static boolean closeHit(float w, float x, float y) {
    return x > closeX(w) - 24 && y < CLOSE_TOP + CLOSE_H + 24;
  }

  /** The film's time between two snapshots of the native side (10 a second), always forward. */
  static final class Clock {
    private float shown = -1;
    private long last;
    float tick(long now, float snapshotMs, long snapshotAt, boolean runs) {
      final float target = snapshotMs + (runs ? Math.max(0, Math.min(400, now - snapshotAt)) : 0);
      final float dt = last == 0 ? 0 : Math.max(0, Math.min(250, now - last));
      last = now;
      if (shown < 0 || Math.abs(target - shown) > 180)
        shown = target;
      else
        shown += Math.max(0, (runs ? dt : 0) + (target - shown) * .10f);
      return shown;
    }
    void reset() {
      shown = -1;
      last = 0;
    }
  }
}
