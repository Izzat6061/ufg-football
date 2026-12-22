// UFG_MODIFIED_NOTICE: UFG Football 2027 trailer picture quality, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

/**
 * How the live trailer is drawn, from the press of the button until the menu is back (only on a
 * phone that cannot play the video, UFGFilmActivity): the player's own quality at 60 frames a
 * second - a sharper picture that stutters is no film.
 */
final class UFGFilmMode {
  private static final long TIMEOUT_MS = 90000;  // the press never led to a film
  private boolean on, seen;
  private long since;
  /** Both return true when the frame rate has to be applied again. */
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
  int fps(int chosen) {
    return on ? 60 : chosen;
  }
}
