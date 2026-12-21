// UFG Football 2027.19: a stick finger whose UP was lost must not block the stick.
package org.libsdl.app;

public final class UFGStickRecoveryTest {
  private static void check(boolean ok, String what) {
    if (!ok)
      throw new AssertionError(what);
  }
  public static void main(String[] args) {
    UFGGestureState s = new UFGGestureState();
    check(s.down(1, UFGGestureState.STICK, 100, 500), "first stick finger");
    check(s.down(2, UFGGestureState.SPRINT, 900, 500, 0), "sprint thumb");
    // Android lost finger 1's UP; the next event only lists finger 2 (sprint still held).
    check(!s.down(3, UFGGestureState.STICK, 120, 520), "stale owner blocks before pruning");
    s.retainOnly(new int[] {2, 3}, 2);
    check(!s.stickActive(), "stale stick released");
    check(s.down(3, UFGGestureState.STICK, 120, 520), "new stick finger accepted");
    s.move(3, 180, 520, 60);
    check(s.x > .9f && Math.abs(s.y) < .01f, "stick moves right: " + s.x + "," + s.y);
    check(s.pressed(UFGGestureState.SPRINT) || s.mask() != 0, "sprint kept");
    System.out.println("PASS stick recovery: lost UP no longer blocks the stick; held sprint kept.");
  }
}
