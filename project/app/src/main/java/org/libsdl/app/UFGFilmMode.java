// UFG_MODIFIED_NOTICE: UFG Football 2027 trailer picture quality, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

/**
 * The trailer is drawn one quality step above the player's own setting (2027.56): the light tier
 * gets the balanced one, balanced gets FullHD, high gets the display's own resolution up to 1440
 * lines. From the press of the button (the match is built for that quality) until the menu is back.
 */
final class UFGFilmMode {
  static final int DISPLAY = 3;  // UFGRenderBudget tier of the film on the highest setting
  private static final long TIMEOUT_MS = 90000;  // the press never led to a film
  private boolean on, seen;
  private long since;
  /** Both return true when the quality has to be applied again. */
  boolean start(long nowMs) {
    final boolean change = !on;
    on = true;
    seen = false;
    since = nowMs;
    return change;
  }
  boolean screen(String kind, long nowMs) {
    if (!on)
      return false;
    if ("trailer".equals(kind)) {
      seen = true;
      return false;
    }
    if (!seen && nowMs - since < TIMEOUT_MS)
      return false;
    if (seen && "loading".equals(kind))
      return false;
    on = false;
    return true;
  }
  boolean on() {
    return on;
  }
  int surface(int quality) {
    return on ? Math.min(DISPLAY, quality + 1) : quality;
  }
  int engine(int quality) {
    return Math.min(2, surface(quality));
  }
}
