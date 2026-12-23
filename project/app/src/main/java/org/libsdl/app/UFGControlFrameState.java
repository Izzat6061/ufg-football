// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
/** Exact visible-state comparison; unchanged controls need no mesh/JNI upload. */
final class UFGControlFrameState {
  private boolean valid, defending, clearance, pause, stick;
  private long buttons;
  private float x, y, ox, oy, shot, clear, through, pass, width, height, left, top;
  void invalidate() {
    valid = false;
  }
  boolean update(UFGGestureState state, boolean nextDefending, boolean nextClearance,
      boolean nextPause, float w, float h, float l, float t, long now) {
    long nextButtons = ((long) state.mask()) << 32;
    if (state.loft())
      nextButtons |= 1L << 30;
    nextButtons ^= ((long) (state.curl() + 1)) << 15;  // the way of the curled shot
    for (int action = 0; action <= UFGGestureState.CLEAR; action++) {
      if (state.pressed(action))
        nextButtons |= 1L << (action * 3);
      nextButtons |= ((long) state.mode(action)) << (action * 3 + 1);
    }
    float nextShot = nextDefending ? 0 : state.power(UFGGestureState.SHOT, now);
    float nextClear = nextDefending ? 0 : state.power(UFGGestureState.CLEAR, now);
    float nextThrough = nextDefending ? 0 : state.power(UFGGestureState.THROUGH, now);
    float nextPass = nextDefending ? 0 : state.power(UFGGestureState.PASS, now);
    boolean changed = !valid || buttons != nextButtons || x != state.x || y != state.y
        || ox != state.originX || oy != state.originY || shot != nextShot || clear != nextClear
        || through != nextThrough || pass != nextPass || defending != nextDefending
        || clearance != nextClearance || pause != nextPause || stick != state.stickActive()
        || width != w || height != h || left != l || top != t;
    if (!changed)
      return false;
    valid = true;
    buttons = nextButtons;
    x = state.x;
    y = state.y;
    ox = state.originX;
    oy = state.originY;
    shot = nextShot;
    clear = nextClear;
    through = nextThrough;
    pass = nextPass;
    defending = nextDefending;
    clearance = nextClearance;
    pause = nextPause;
    stick = state.stickActive();
    width = w;
    height = h;
    left = l;
    top = t;
    return true;
  }
}
