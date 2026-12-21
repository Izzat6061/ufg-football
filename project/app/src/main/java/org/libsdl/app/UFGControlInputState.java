// UFG_MODIFIED_NOTICE: Held joystick reconciliation for UFG Football, 2026-10-18.
package org.libsdl.app;

/** Input delivery is independent of cached control geometry and display FPS. */
final class UFGControlInputState {
  static final long HELD_REFRESH_MS = 100;
  private boolean valid, playing;
  private int mask;
  private float x, y;
  private long sentAt;
  void invalidate() {
    valid = false;
  }
  boolean due(UFGGestureState state, boolean live, long now) {
    return !valid || playing != live || mask != state.mask() || Math.abs(x - state.x) >= .001f
        || Math.abs(y - state.y) >= .001f
        || (live && (state.stickActive() || state.mask() != 0) && now - sentAt >= HELD_REFRESH_MS);
  }
  boolean update(UFGGestureState state, boolean live, long now) {
    if (!due(state, live, now))
      return false;
    valid = true;
    playing = live;
    mask = state.mask();
    x = state.x;
    y = state.y;
    sentAt = now;
    return true;
  }
}
