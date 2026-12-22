// UFG_MODIFIED_NOTICE: UFG Football 2027 trailer picture quality, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

/**
 * How the trailer is drawn, from the press of the button until the menu is back. Watched (2027.57):
 * the player's own quality at 60 frames a second - a sharper picture that stutters is no film.
 * Recorded: the highest quality, however long a frame takes; the video runs at 60 all the same.
 */
final class UFGFilmMode {
  static final int DISPLAY = 3;  // UFGRenderBudget: the display's own pixels, up to 1440 lines
  private static final long TIMEOUT_MS = 90000;  // the press never led to a film
  private boolean on, seen, record;
  private long since;
  /** Both return true when the quality has to be applied again. */
  boolean start(long nowMs, boolean recorded) {
    final boolean change = !on || record != recorded;
    on = true;
    record = recorded;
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
    return on && record ? 2 : quality;
  }
  int engine(int quality) {
    return on && record ? 2 : quality;
  }
  int fps(int chosen) {
    return on ? 60 : chosen;
  }
}
