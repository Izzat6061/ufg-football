package org.libsdl.app;
public final class UFGTouchStateTest {
  static void check(boolean value, String message) {
    if (!value)
      throw new AssertionError(message);
  }
  public static void main(String[] args) {
    UFGTouchState s = new UFGTouchState();
    check(s.claimStick(23), "first stick pointer");
    check(!s.claimStick(99), "second pointer cannot steal stick");
    s.moveStick(23, 200, -200, 100);
    check(Math.abs(s.x * s.x + s.y * s.y - 1) < .0001, "diagonal speed is clamped");
    check(s.x > 0 && s.y < 0, "screen direction");
    s.button(41, 16);
    s.button(73, 2);
    check(s.mask() == 18, "run and shoot simultaneously");
    s.release(73);
    check(s.mask() == 16 && s.x != 0, "releasing shoot preserves run and movement");
    s.button(74, 16);
    s.release(41);
    check(s.mask() == 16, "two fingers on same action");
    s.release(23);
    check(s.x == 0 && s.y == 0 && s.mask() == 16, "stick release preserves action");
    s.release(999);
    check(s.mask() == 16, "unknown pointer does not cancel other actions");
    s.clear();
    check(s.mask() == 0 && s.x == 0 && s.y == 0, "cancel and lifecycle reset");
    s.claimStick(1);
    s.moveStick(1, 1, 1, 100);
    check(s.x == 0 && s.y == 0, "dead zone prevents jitter");
    s.moveStick(2, 500, 500, 100);
    check(s.x == 0, "non-owner movement ignored");
    System.out.println("PASS: 11 pointer, multitouch, direction and lifecycle checks");
  }
}
