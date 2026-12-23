// UFG_MODIFIED_NOTICE: Menu look of UFG Football 2027, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.util.Locale;

/**
 * 2027.55: the look of the menus. Black, silver, red and gold are the colours of the game's own
 * logo; every shape leans like its letters, headlines are set in one heavy italic face, and the
 * pictures are shots of the game itself. The kit only draws; ids and routing stay in the scene.
 */
final class UFGMenuKit {
  static final int INK = 0xff09090c, COAL = 0xff141419, STEEL = 0xff24242c, IRON = 0xff3a3a45,
                   PAPER = 0xfff6f5f2, WHITE = 0xfffafafa, GREY = 0xffa9a9b6, RED = 0xffe5142e,
                   WINE = 0xff8f0a1c, GOLD = 0xffffc642, GREEN = 0xff35c777;
  /** Lean of every edge: how far the top is shifted to the right per unit of height. */
  static final float LEAN = .22f;
  static final String LOGO = "media/ui/logo.png";

  UFGMobileScene.Surface s;
  float w, h;
  long time, entered;
  /** Off in the desktop layout checks: every screen is drawn as it stands after its entrance. */
  boolean animate;
  /** Low graphics quality: entrances stay, pictures and lights stand still. */
  boolean calm;
  /** Something on this screen moves by itself (a drifting picture, a light over a button). */
  boolean alive;

  void begin(UFGMobileScene.Surface surface, float width, float height, long timeMs) {
    s = surface;
    w = width;
    h = height;
    time = timeMs;
    alive = false;
  }
  // --- time -----------------------------------------------------------------------------------
  static float smooth(float t) {
    t = Math.max(0, Math.min(1, t));
    return t * t * (3 - 2 * t);
  }
  /** Quick start, long soft landing. */
  static float land(float t) {
    t = 1 - Math.max(0, Math.min(1, t));
    return 1 - t * t * t;
  }
  /** Entrance of the n-th piece of a screen, 0 (outside) .. 1 (in place). */
  float enter(int n) {
    return enter(n, 420);
  }
  float enter(int n, float length_ms) {
    return animate ? land((time - entered - n * 55) / length_ms) : 1;
  }
  /** Still arriving: the view keeps drawing at full rate. */
  boolean moving() {
    return animate && time - entered < 1500;
  }
  /** Slow breathing of a picture; the phase keeps neighbours from moving together. */
  float drift(int phase) {
    if (!animate || calm)
      return .5f;
    alive = true;
    return .5f + .5f * (float) Math.sin(time / 5200.0 + phase * 1.7);
  }
  // --- type -----------------------------------------------------------------------------------
  static String up(String text) {
    return UFGRussian.text(text).toUpperCase(Locale.ROOT);
  }
  /** Largest size up to `size` at which the headline fits, then the headline itself. */
  float headline(String text, float x, float baseline, float size, int color, float max) {
    text = UFGRussian.text(text);
    float width = s.displayWidth(text, size);
    if (width > max) {
      final float least = size * .62f;
      size = Math.max(least, size * max / width * .995f);
      while (size > least && s.displayWidth(text, size) > max)  // glyph widths are rounded: check again
        size = Math.max(least, size * .97f);
      while (text.length() > 1 && s.displayWidth(text + "…", size) > max
          && s.displayWidth(text, size) > max)
        text = text.substring(0, text.length() - 1);
    }
    s.display(text, x, baseline, size, color);
    return s.displayWidth(text, size);
  }
  void headlineCenter(String text, float cx, float baseline, float size, int color, float max) {
    text = UFGRussian.text(text);
    float width = s.displayWidth(text, size);
    if (width > max)
      size *= max / width;
    s.display(text, cx - s.displayWidth(text, size) / 2, baseline, size, color);
  }
  void headlineRight(String text, float right, float baseline, float size, int color, float max) {
    text = UFGRussian.text(text);
    float width = s.displayWidth(text, size);
    if (width > max)
      size *= max / width;
    s.display(text, right - s.displayWidth(text, size), baseline, size, color);
  }
  // --- shapes --------------------------------------------------------------------------------
  /** Leaning panel whose foot spans x .. x + width; the head is shifted by the lean. */
  static float[] leanX(float x, float width, float height) {
    float d = height * LEAN / 2;
    return new float[] {x + d, x + width + d, x + width - d, x - d};
  }
  static float[] leanY(float y, float height) {
    return new float[] {y, y, y + height, y + height};
  }
  void lean(float x, float y, float width, float height, int color) {
    s.polygon(leanX(x, width, height), leanY(y, height), color);
  }
  void leanShade(float x, float y, float width, float height, int from, int to, boolean vertical) {
    s.shade(leanX(x, width, height), leanY(y, height), from, to, vertical);
  }
  boolean leanPhoto(String path, float x, float y, float width, float height, float zoom, float fx,
      float fy) {
    return s.photo(path, leanX(x, width, height), leanY(y, height), zoom, fx, fy);
  }
  /** Panel with a straight outer edge at the screen's side: left / right say which edges lean. */
  static float[] cutX(float x, float width, float height, boolean left, boolean right) {
    float d = height * LEAN / 2;
    return new float[] {left ? x + d : x, right ? x + width + d : x + width,
        right ? x + width - d : x + width, left ? x - d : x};
  }
  /** The red stroke of the logo's backdrop: a pair of leaning bars across the screen. */
  void slash(float x, float width, float alpha) {
    s.shade(leanX(x, width, h * 1.02f), leanY(-2, h * 1.02f + 4), mixA(0xffff2a3f, alpha),
        mixA(0xff5c0210, alpha), true);
    s.polygon(leanX(x + width + 14, 5, h), leanY(0, h), mixA(0xffff4a58, alpha * .8f));
  }
  static int mixA(int color, float alpha) {
    return UFGMobileScene.alpha(color, alpha * ((color >>> 24) / 255f));
  }
  /** Calm sheet for lists and tables. */
  void sheet(float x, float y, float width, float height) {
    s.gradient(x, y, width, height, 6, 0xf01b1b22, 0xf0101014, true);
    s.rect(x, y, width, 1.2f, 0, 0x2cffffff);
  }
  void crestDisc(float cx, float cy, float r, int color) {
    s.circle(cx, cy + 2, r + 1, 0x40000000);
    s.circle(cx, cy, r, color);
  }
  /** Chevron in the lean of the logo. */
  void chevron(float x, float y, float size, int color, boolean back) {
    float d = back ? -1 : 1, t = size * .34f;
    s.polygon(new float[] {x - d * size * .5f, x - d * size * .5f + d * t * 1.25f, x + d * size * .62f,
                  x - d * size * .5f + d * t * 1.25f, x - d * size * .5f, x + d * size * .62f - d * t * 1.25f},
        new float[] {y - size * .8f, y - size * .8f, y, y + size * .8f, y + size * .8f, y}, color);
  }
  /** Light running once over a red button every few seconds. */
  void glint(float x, float y, float width, float height) {
    if (!animate || calm)
      return;
    alive = true;
    float t = (time % 4200L) / 900f;
    if (t > 1)
      return;
    float gx = x + (width + 60) * t - 30, half = 22;
    float left = Math.max(x + 4, gx - half), right = Math.min(x + width - 4, gx + half);
    if (right > left)
      lean(left, y, right - left, height, UFGMobileScene.alpha(0xffffff, .26f * (float) Math.sin(t * Math.PI)));
  }
  /** One statistic as two bars that grow from the middle, the better side in full colour. */
  void duel(float cx, float y, float half, float a, float b, int home, int away, float grow,
      boolean homeLeads, boolean awayLeads) {
    float max = Math.max(1e-3f, a + b), gap = 5, bar = 7;
    float la = a + b <= 0 ? 0 : half * a / max * grow, lb = a + b <= 0 ? 0 : half * b / max * grow;
    s.rect(cx - gap - half, y, half, bar, 0, 0x26ffffff);
    s.rect(cx + gap, y, half, bar, 0, 0x26ffffff);
    if (la > 1)
      s.rect(cx - gap - la, y, la, bar, 0, homeLeads ? home : UFGMobileScene.alpha(home, .55f));
    if (lb > 1)
      s.rect(cx + gap, y, lb, bar, 0, awayLeads ? away : UFGMobileScene.alpha(away, .55f));
  }
  /** A team colour that can be seen on the black sheets. */
  static int visible(int color) {
    int r = (color >> 16) & 255, g = (color >> 8) & 255, b = color & 255;
    float luma = r * .299f + g * .587f + b * .114f;
    return luma < 70 ? UFGMobileScene.mix(color | 0xff000000, 0xffffffff, .38f) : color | 0xff000000;
  }
}
