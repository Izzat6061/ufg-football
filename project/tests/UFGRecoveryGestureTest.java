// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
public final class UFGRecoveryGestureTest {
  static void check(boolean v, String why) {
    if (!v)
      throw new AssertionError(why);
  }
  public static void main(String[] args) {
    for (int elapsed : new int[] {1, 20, 100, 500, 2000}) {
      UFGGestureState s = new UFGGestureState();
      s.down(1, UFGGestureState.STICK, 100, 100, 0);
      s.move(1, 140, 100, 100);
      s.down(2, UFGGestureState.SWITCH, 900, 500, 1000);
      s.down(3, UFGGestureState.DASH_PRESS, 1000, 500, 1000);
      s.changeContext(false, 1000 + elapsed);
      check(s.pressed(UFGGestureState.PASS) && s.pressed(UFGGestureState.SPRINT),
          "held switch becomes pass; pressure becomes sprint");
      check(s.mask() == 16 && s.x > .99f, "no early pass pulse, movement survives recovery");
      s.up(2, 1100 + elapsed);
      check(s.mask() == 17 && s.actionCharge == .18f,
          "release delivers one fresh short pass, not a charged clearance");
      s.advance(1148 + elapsed);
      check(s.mask() == 16, "pass pulse expires once");
      s.up(2, 1200 + elapsed);
      check(s.mask() == 16, "duplicate release cannot replay");
    }
    for (int action :
        new int[] {UFGGestureState.PASS, UFGGestureState.THROUGH, UFGGestureState.SHOT}) {
      UFGGestureState s = new UFGGestureState();
      s.down(1, action, 900, 500, 1000);
      s.up(1, 1120);
      int mask = s.mask();
      float charge = s.actionCharge;
      s.changeContext(false, 1121);
      check(s.mask() == mask && s.actionCharge == charge && s.nextExpiry(1121) == 47,
          "recovery preserves a released attack pulse and expiry");
      s.advance(1168);
      check(s.mask() == 0, "preserved pulse ends on original deadline");
      s.down(2, action, 900, 500, 1200);
      s.up(2, 1250);
      s.changeContext(true, 1251);
      check(s.mask() == 0 && s.nextExpiry(1251) == -1, "loss of possession clears attack pulse");
    }
    for (int held : new int[] {0, 1, 120, 200, 230, 250, 420, 459, 460, 650, 799, 800, 2000}) {
      UFGGestureState s = new UFGGestureState();
      s.down(1, UFGGestureState.SHOT, 0, 0, 1000);
      float expected = Math.min(1, held / UFGGestureState.SHOT_FULL_MS);
      check(Math.abs(s.power(UFGGestureState.SHOT, 1000 + held) - expected) < .00001,
          "shot gauge follows 800ms");
      s.up(1, 1000 + held);
      check(Math.abs(s.actionCharge - expected) < .00001, "released charge equals gauge");
      UFGGestureState clear = new UFGGestureState();
      clear.down(1, UFGGestureState.CLEAR, 0, 0, 1000);
      clear.up(1, 1000 + held);
      check(Math.abs(clear.actionCharge - Math.min(1, held / 650f)) < .00001,
          "clearance retains independent 650ms timing");
    }
    System.out.println(
        "PASS recovery gestures: held switch -> one fresh pass, live stick/sprint, preserved pulse deadline, turnover cancellation; shot gauge/release 800ms, clearance 650ms.");
  }
}
