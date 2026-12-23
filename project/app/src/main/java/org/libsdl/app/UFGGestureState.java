// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

/** Bounded pointer ownership and directional gestures; gameplay remains native. */
final class UFGGestureState {
  static final int PASS = 0, SHOT = 1, THROUGH = 2, SPRINT = 3, PRESS = 4, STICK = 5, SWITCH = 6,
                   DASH_PRESS = 7, MATCHUP = 8, CLEAR = 9, SLIDE = 10;
  static final long PULSE_MS = 48;
  static final int THROUGH_FLAG = 1024, CLEAR_FLAG = 2048, DRIVEN_FLAG = 4096, LOFT_FLAG = 16384,
                   CANNON_FLAG = 8192, SLIDE_FLAG = 32768;
  private static final int PASS_FLAGS = THROUGH_FLAG | CLEAR_FLAG | DRIVEN_FLAG | LOFT_FLAG | CANNON_FLAG;
  private static final int[] MASK = {1, 2, 4, 16, 512, 0, 32, 528, 128, 8, 0};
  private static final class Finger {
    int id = -1, action, mask, mode;
    float x, y;
    long downAt;
    boolean loft;
    // 2027.39 shot drag: how far the finger is pulled sideways from where it pressed, and the
    // button radius it is measured in.
    float dragX, dragY, dragRadius;
    long pulledAt;  // when the pull began (2027.56)
  }
  private final Finger[] fingers = new Finger[32];
  private final long[] pulseUntil = new long[16];
  private int stick = -1, pulse;
  float x, y, originX, originY;
  float actionCharge;
  UFGGestureState() {
    for (int i = 0; i < fingers.length; i++) fingers[i] = new Finger();
  }
  private static boolean attack(int action) {
    return action == PASS || action == SHOT || action == THROUGH || action == CLEAR;
  }
  private static boolean quickPass(int action) {
    return action == PASS || action == THROUGH;
  }
  /** 2027.62 a swipe: a flick is a high ball of some 27 m, held it goes further, up to 48 m. */
  static float loftCharge(long held) {
    return .62f + .38f * Math.max(0, Math.min(1, (held - 200) / 420f));
  }
  private static float throughCharge(long held, int mode) {
    if (mode == 1 || mode == 2)
      return loftCharge(held);
    return Math.max(
        mode == 3 ? .65f : .15f, .15f + .85f * Math.max(0, Math.min(1, (held - 180) / 470f)));
  }
  private static float passCharge(long held, int mode) {
    if (mode == 1 || mode == 2)
      return loftCharge(held);
    return Math.max(
        mode == 3 ? .65f : .18f, .18f + .82f * Math.max(0, Math.min(1, (held - 180) / 570f)));
  }
  // 2027.19: the shot gauge fills in 800 ms (was 460): long enough to pick the power on purpose,
  // as in eFootball, for a long-range drive or a placed finish.
  static final float SHOT_FULL_MS = 800f;
  private static float shotCharge(long held) {
    return Math.max(0, Math.min(1, held / SHOT_FULL_MS));
  }
  // 2027.56 the cannon ("Пушка"): "Удар" pulled left or right (0.62 button radii starts it; 2027.62: it
  // was 0.42, no more than a thumb rolls while it presses, and plain shots came out as cannons). The
  // gauge fills by itself in half a second, faster the further the finger is pulled; let go at any
  // moment and he strikes with a full swing. A short flick is a cannon too, a full gauge is his
  // hardest shot and has no "too much". Back on the button it is an ordinary shot again.
  static final float SHOT_DRAG_START = .62f, SHOT_DRAG_BACK = .30f, SHOT_DRAG_FULL = 2.2f;
  static final float SHOT_PULL_START = .55f, SHOT_SIDEWAYS = 1.6f;  // up: the chip, down: the curl
  static final float CANNON_START = .35f, CANNON_FULL_MS = 520f;
  static float cannonCharge(float dragX, float radius, long pulled) {
    if (radius <= 0)
      return 0;
    float far = (Math.abs(dragX) / radius - SHOT_DRAG_START) / (SHOT_DRAG_FULL - SHOT_DRAG_START);
    float time = Math.max(0, pulled) / CANNON_FULL_MS;
    return Math.min(1, CANNON_START + (1 - CANNON_START) * Math.max(0, Math.min(1, Math.max(far, time))));
  }
  private static float shotCharge(Finger f, long now) {
    return f.mode == 3 ? cannonCharge(f.dragX, f.dragRadius, now - f.pulledAt)
                       : shotCharge(Math.max(0, now - f.downAt));
  }
  // 2027.60 the curled shot: "Удар" pulled down. Straight down the ball bends the way the inside of
  // his foot turns it; down and to a side it bends to that side, as the shooter sees it (the side of
  // his weaker technique is the outside of the foot). Pulled further he gives it all his curl.
  static final int BEND_LEFT_FLAG = THROUGH_FLAG, BEND_RIGHT_FLAG = DRIVEN_FLAG,
                   FULL_CURL_FLAG = LOFT_FLAG;
  static final float BEND_START = .40f, FULL_CURL = 1.35f;
  private static int bendFlags(Finger f) {
    if (f.dragRadius <= 0)
      return 0;
    float x = f.dragX / f.dragRadius, y = f.dragY / f.dragRadius;
    int side = Math.abs(x) > BEND_START && Math.abs(x) > .45f * y
        ? (x < 0 ? BEND_LEFT_FLAG : BEND_RIGHT_FLAG)
        : 0;
    return side | (Math.hypot(x, y) > FULL_CURL ? FULL_CURL_FLAG : 0);
  }
  /** The flags of the curled shot under the thumb, -1 when there is none. */
  int curl() {
    for (Finger f : fingers)
      if (f.id != -1 && f.action == SHOT && f.mode == 2)
        return bendFlags(f);
    return -1;
  }
  /** True while the shot button is pulled to the side: a cannon is being charged. */
  boolean shotDragging() {
    for (Finger f : fingers)
      if (f.id != -1 && f.action == SHOT)
        return f.mode == 3;
    return false;
  }
  private Finger find(int id) {
    if (id < 0)
      return null;
    for (Finger f : fingers)
      if (f.id == id)
        return f;
    return null;
  }
  boolean stickActive() {
    return stick != -1;
  }
  void cancelActions() {
    for (Finger f : fingers)
      if (f.id != -1 && f.action != STICK) {
        f.id = -1;
        f.mask = 0;
      }
    pulse = 0;
    java.util.Arrays.fill(pulseUntil, 0);
  }
  void changeContext(boolean defending) {
    changeContext(defending, 0);
  }
  void changeContext(boolean defending, long now) {
    for (Finger f : fingers)
      if (f.id != -1 && f.action != STICK) {
        if (f.action == SPRINT || f.action == DASH_PRESS) {
          f.action = defending ? DASH_PRESS : SPRINT;
          f.mask = MASK[f.action];
          f.mode = 0;
        } else if (!defending && f.action == SWITCH) {
          f.action = PASS;
          f.mask = 0;
          f.mode = 0;
          f.loft = false;
          f.downAt = now;
        } else {
          f.id = -1;
          f.mask = 0;
        }
      }
    if (defending) {
      pulse = 0;
      java.util.Arrays.fill(pulseUntil, 0);
    }
  }
  boolean down(int id, int action, float px, float py) {
    return down(id, action, px, py, 0);
  }
  boolean down(int id, int action, float px, float py, long now) {
    if (id < 0 || action < 0 || action > SLIDE || find(id) != null || !finite(px) || !finite(py)
        || (action == STICK && stick != -1))
      return false;
    for (Finger f : fingers)
      if (f.id == -1) {
        f.id = id;
        f.action = action;
        f.x = px;
        f.y = py;
        f.mode = 0;
        f.loft = false;
        f.downAt = now;
        f.dragX = f.dragY = f.dragRadius = 0;
        f.mask = attack(action) ? 0 : MASK[action];
        if (action == STICK) {
          stick = id;
          originX = px;
          originY = py;
          x = y = 0;
        }
        if (attack(action))
          pulse &= ~(15 | 32 | 128 | PASS_FLAGS);
        // 2027.60: the sliding tackle goes off as the thumb comes down (it waited for the thumb to
        // leave the button), with a bit of its own: never a shot when the ball has just been won.
        if (action == SLIDE)
          addPulse(SLIDE_FLAG, now, PULSE_MS);
        // Classic tap/flick: resolve once on lift, without a charge delay.
        // This prevents a ground pass firing before a loft gesture exists.
        return true;
      }
    return false;
  }
  /** 2027.19: forget fingers Android no longer reports (a lost UP left the stick "owned", and
   *  every new stick touch was refused while any other finger stayed on the screen). */
  void retainOnly(int[] ids, int count) {
    for (Finger f : fingers) {
      if (f.id == -1)
        continue;
      boolean present = false;
      for (int i = 0; i < count && !present; i++)
        present = ids[i] == f.id;
      if (!present) {
        if (f.id == stick) {
          stick = -1;
          x = y = 0;
        }
        f.id = -1;
        f.mask = 0;
      }
    }
  }
  void placeStick(float px, float py) {
    Finger f = find(stick);
    if (f != null) {
      originX = f.x = px;
      originY = f.y = py;
    }
  }
  void shiftOrigin(float dx, float dy) {
    for (Finger f : fingers)
      if (f.id != -1) {
        f.x += dx;
        f.y += dy;
      }
    if (stick != -1) {
      originX += dx;
      originY += dy;
    }
  }
  void move(int id, float px, float py, float radius) {
    Finger f = find(id);
    move(id, px, py, radius, f == null ? 0 : f.downAt);
  }
  void move(int id, float px, float py, float radius, long now) {
    Finger f = find(id);
    if (f == null || radius <= 0 || !finite(px) || !finite(py) || !finite(radius))
      return;
    if (f.action == STICK && id == stick) {
      float rawX = px - f.x, rawY = py - f.y, length = (float) Math.hypot(rawX, rawY);
      if (length > radius * 1.10f && !UFGControlStyle.fixedStick()) {
        float follow = (length - radius * 1.10f) / length;
        originX = f.x += rawX * follow;
        originY = f.y += rawY * follow;
      }
      float dx = (px - f.x) / radius, dy = (py - f.y) / radius, len = (float) Math.hypot(dx, dy);
      if (len <= .05f) {
        x = y = 0;
        return;
      }
      // A short analog range and a nearby floating base keep turns responsive.
      // Native and Canvas share the same five percent dead zone.
      float amount = .051f + Math.min(1, (len - .05f) / UFGControlStyle.travel()) * .949f;
      x = dx / len * amount;
      y = dy / len * amount;
    } else {
      if (f.action == SHOT) {
        f.dragX = px - f.x;
        f.dragY = py - f.y;
        f.dragRadius = radius;
        // Back on the button: an ordinary shot again (2027.60: from the chip and the curl as well).
        if ((f.mode == 1 || f.mode == 2) && Math.hypot(f.dragX, f.dragY) < radius * SHOT_DRAG_BACK)
          f.mode = 0;
        if (f.mode == 3 && Math.max(Math.abs(f.dragX), f.dragY) < radius * SHOT_DRAG_BACK)
          f.mode = 0;
        // The cannon and the curled shot lie next to each other: the thumb may slide from one to the
        // other, with a gap between them so that it does not flicker.
        if (f.mode == 3 && f.dragY > .8f * Math.abs(f.dragX) && f.dragY > radius * SHOT_DRAG_START)
          f.mode = 2;
        else if (f.mode == 2 && Math.abs(f.dragX) > 1.8f * Math.abs(f.dragY)
            && Math.abs(f.dragX) > radius * SHOT_DRAG_START) {
          f.mode = 3;
          f.pulledAt = now;
        }
      }
      if (f.mode != 0)
        return;
      float dx = px - f.x, dy = py - f.y;
      boolean sideways = Math.abs(dx) > Math.abs(dy) * (f.action == SHOT ? SHOT_SIDEWAYS : 1);
      float start = quickPass(f.action) ? .65f
          : f.action != SHOT            ? .42f
          : sideways                    ? SHOT_DRAG_START
                                        : SHOT_PULL_START;
      if ((sideways || f.action != SHOT ? Math.max(Math.abs(dx), Math.abs(dy)) : Math.abs(dy)) > radius * start) {
        f.mode = sideways ? 3 : (dy < 0 ? 1 : 2);
        f.pulledAt = now;
        if (quickPass(f.action))
          f.loft = f.mode == 1 || f.mode == 2 || f.mode == 3 && dx > 0;
        if (f.action == DASH_PRESS || f.action == PRESS) {
          if (f.mode == 1)
            f.mask |= 256;
          else if (f.mode == 3)
            f.mask = 128;
        }
        // 2027 keeper rush: dragging "Сопровождать" (containment) down sends the goalkeeper out
        // towards the ball for as long as the finger stays down (native KeeperRush, bit 4).
        if (f.action == MATCHUP && f.mode == 2)
          f.mask = 4;
        // 2026.21.10 feint: a sideways swipe on Sprint cuts the ball sharply to the side.
        if (f.action == SPRINT && f.mode == 3)
          f.mask |= 64;
      }
    }
  }
  void up(int id, long now) {
    Finger f = find(id);
    if (f == null)
      return;
    if (attack(f.action)) {
      int base = MASK[f.action], modifier = 0;
      if (f.action == SHOT) {
        if (f.mode == 1)
          modifier = 32;
        else if (f.mode == 2)
          modifier = 128 | bendFlags(f);
        else if (f.mode == 3)
          modifier = CANNON_FLAG;
      } else if (quickPass(f.action)) {
        if (f.loft) {
          base = 8;
          modifier |= LOFT_FLAG;
        } else if (f.mode == 2)
          modifier |= DRIVEN_FLAG;
      }
      if (f.action == CLEAR)
        modifier |= CLEAR_FLAG;
      if (f.action == THROUGH && (base == 8 || (modifier & DRIVEN_FLAG) != 0))
        modifier |= THROUGH_FLAG;
      long held = Math.max(0, now - f.downAt);
      actionCharge = f.action == THROUGH ? throughCharge(held, f.mode)
          : f.action == PASS             ? passCharge(held, f.mode)
          : f.action == SHOT             ? shotCharge(f, now)
                                         : Math.max(0, Math.min(1, held / 650f));
      // Deliver the already charged intent once. Replaying the hold here
      // caused a second delay and weak tap shots in the PC power gauge.
      long duration = PULSE_MS;
      addPulse(base | (modifier & PASS_FLAGS), now, duration);
      if ((modifier & ~PASS_FLAGS) != 0)
        addPulse(modifier & ~PASS_FLAGS, now, duration + 160);
    }
    f.id = -1;
    f.mask = 0;
    if (id == stick) {
      stick = -1;
      x = y = 0;
    }
  }
  private void addPulse(int mask, long now, long duration) {
    for (int i = 0; i < 16; i++)
      if ((mask & (1 << i)) != 0) {
        pulse |= 1 << i;
        pulseUntil[i] = now + duration;
      }
  }
  boolean advance(long now) {
    int before = pulse;
    for (int i = 0; i < 16; i++)
      if ((pulse & (1 << i)) != 0 && now >= pulseUntil[i])
        pulse &= ~(1 << i);
    return before != pulse;
  }
  long nextExpiry(long now) {
    long next = Long.MAX_VALUE;
    for (int i = 0; i < 16; i++)
      if ((pulse & (1 << i)) != 0)
        next = Math.min(next, pulseUntil[i]);
    return next == Long.MAX_VALUE ? -1 : Math.max(1, next - now);
  }
  int mask() {
    int result = pulse;
    for (Finger f : fingers)
      if (f.id != -1)
        result |= f.mask;
    // A gesture curl owns R2 briefly; don't turn a held sprint into the
    // original R1+R2 super-cancel while that shot is being prepared.
    if ((pulse & 128) != 0)
      result &= ~16;
    return result;
  }
  boolean pressed(int action) {
    for (Finger f : fingers)
      if (f.id != -1 && f.action == action)
        return true;
    return false;
  }
  int mode(int action) {
    for (Finger f : fingers)
      if (f.id != -1 && f.action == action)
        return f.mode;
    return 0;
  }
  boolean loft() {
    for (Finger f : fingers)
      if (f.id != -1 && f.action == PASS)
        return f.loft;
    return false;
  }
  float power(int action, long now) {
    for (Finger f : fingers)
      if (f.id != -1 && f.action == action)
        return action == THROUGH ? throughCharge(Math.max(0, now - f.downAt), f.mode)
            : action == PASS     ? passCharge(Math.max(0, now - f.downAt), f.mode)
            : action == SHOT     ? shotCharge(f, now)
                                 : Math.max(0, Math.min(1, (now - f.downAt) / 650f));
    return 0;
  }
  void clear() {
    for (Finger f : fingers) {
      f.id = -1;
      f.mask = 0;
      f.mode = 0;
    }
    java.util.Arrays.fill(pulseUntil, 0);
    stick = -1;
    pulse = 0;
    x = y = 0;
  }
  private static boolean finite(float value) {
    return !Float.isNaN(value) && !Float.isInfinite(value);
  }
}
