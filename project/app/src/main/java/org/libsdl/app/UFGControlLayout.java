// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

/** Safe-area coordinates shared by the live Canvas and the layout checks. */
final class UFGControlLayout {
  final float[] x = new float[4], y = new float[4], radius = new float[4];
  float unit, stickRadius, stickX, stickY, pauseX, pauseY, pauseRadius;
  // Classic mobile diamond, measured from the native mobile references.
  // 2027.11: eFootball-like cluster - a little bigger and further in from the edge (measured
  // on an eFootball frame), so thumbs reach every button without stretching.
  private static final float[] PX = {.480f, .190f, .405f, .195f};
  // Lift Shoot by one percent of the control unit to keep the enlarged
  // Sprint's invisible touch padding separate, including simultaneous taps.
  private static final float[] PY = {.180f, .480f, .400f, .195f};
  private static final float[] PR = {.097f, .098f, .094f, .112f};
  private float lastWidth = -1, lastHeight = -1;
  private int style = -1;
  void size(float w, float h) {
    if (w == lastWidth && h == lastHeight && style == UFGControlStyle.version)
      return;
    style = UFGControlStyle.version;
    lastWidth = w;
    lastHeight = h;
    unit = Math.max(1, Math.min(h, w / 1.78f));
    // 2027.60: the player's own size and place (UFGControlStyle). The cluster grows from its corner,
    // so the buttons keep their distances and never leave the screen.
    float k = UFGControlStyle.size(), in = UFGControlStyle.inset();
    stickRadius = .125f * unit * (.5f + .5f * k);
    stickX = (.31f + in) * unit;   // 2027.11: in from the edge, where the thumb rests (eFootball)
    stickY = h - .235f * unit;
    pauseRadius = .056f * unit;
    pauseX = w - .083f * unit;
    pauseY = .083f * unit;
    for (int i = 0; i < x.length; i++) {
      x[i] = w - (PX[i] * k + in) * unit;
      y[i] = h - (PY[i] * k + Math.max(0, in) * .5f) * unit;
      radius[i] = PR[i] * k * unit;
    }
  }
  int hit(float px, float py) {
    // Nearest normalized target wins in the invisible touch padding.
    int best = -1;
    float nearest = 1.32f * 1.32f;
    for (int i = 0; i < x.length; i++) {
      float dx = px - x[i], dy = py - y[i],
            distance = (dx * dx + dy * dy) / (radius[i] * radius[i]);
      if (distance <= nearest) {
        nearest = distance;
        best = i;
      }
    }
    return best;
  }
  static int action(int slot, boolean defending) {
    return action(slot, defending, false);
  }
  static int action(int slot, boolean defending, boolean clearance) {
    if (slot < 0 || slot > 3)
      return -1;
    if (defending)
      return slot == 0 ? UFGGestureState.SWITCH
          : slot == 1  ? UFGGestureState.SLIDE
          : slot == 2  ? UFGGestureState.MATCHUP
                       : UFGGestureState.DASH_PRESS;
    // Shoot stays Shoot everywhere. Pass flick is the zone-sensitive
    // clearance/cross input, so a long-range shot never becomes a clearance.
    return slot;
  }
  boolean pauseHit(float px, float py) {
    return Math.abs(px - pauseX) <= pauseRadius * 1.25f
        && Math.abs(py - pauseY) <= pauseRadius * 1.25f;
  }
  // 2027.6 tactics: a small "..." button left of pause opens three rows
  // (defend, balance, attack) under it, in the top-right corner.
  float tacticsX() {
    return pauseX - pauseRadius * 2.6f;
  }
  boolean tacticsHit(float px, float py) {
    return Math.abs(px - tacticsX()) <= pauseRadius * 1.25f
        && Math.abs(py - pauseY) <= pauseRadius * 1.25f;
  }
  float rowWidth() {
    return .34f * unit;
  }
  float rowHeight() {
    return .072f * unit;
  }
  float rowX() {
    return pauseX + pauseRadius - rowWidth();
  }
  float rowY(int i) {
    return pauseY + pauseRadius * 1.7f + i * (rowHeight() + .014f * unit);
  }
  int tacticsRow(float px, float py) {
    if (px < rowX() || px > rowX() + rowWidth())
      return -1;
    for (int i = 0; i < 3; i++)
      if (py >= rowY(i) && py <= rowY(i) + rowHeight())
        return i;
    return -1;
  }
  // 2027.33 "Смена вида" pill under the top-right tiles while the player aims a corner.
  boolean viewHit(float px, float py) {
    return px >= rowX() - .02f * unit && px <= rowX() + rowWidth() + .02f * unit
        && py >= rowY(0) - .02f * unit && py <= rowY(0) + rowHeight() + .02f * unit;
  }
  boolean stickHit(float px, float py, float w, float h) {
    // 2027.19: the whole left half below the top bar (was the lower 70 % of the left 48 %).
    return px >= 0 && px < w * .50f && py > h * .18f && py <= h;
  }
  /** A stick that stays in its place is taken by a thumb that comes down near it. */
  boolean fixedStickHit(float px, float py) {
    return Math.hypot(px - stickX, py - stickY) < stickRadius * 2.1f;
  }
  float stickOriginX(float px, float w) {
    return clamp(px, stickRadius * 1.08f, w * .48f - stickRadius);
  }
  float stickOriginY(float py, float h) {
    return clamp(py, h * .30f + stickRadius, h - stickRadius * 1.08f);
  }
  private static float clamp(float value, float min, float max) {
    return Math.max(min, Math.min(max, value));
  }
}
