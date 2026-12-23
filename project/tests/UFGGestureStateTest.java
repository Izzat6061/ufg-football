// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
public final class UFGGestureStateTest {
  static void check(boolean ok, String message) {
    if (!ok)
      throw new AssertionError(message);
  }
  static UFGGestureState swipe(int action, float dx, float dy) {
    UFGGestureState s = new UFGGestureState();
    s.down(1, action, 500, 500, 1000);
    s.move(1, 500 + dx, 500 + dy, 100);
    return s;
  }
  /** 2027.60: whatever the player chooses, every button is on the screen, apart from the others and
   *  from the stick, and the usual choice is the layout of before. */
  static void style() {
    float[][] screens = {{2400, 1080}, {1280, 720}, {1600, 1200}};
    for (float[] z : screens)
      for (int size = 0; size < 6; size++)
        for (int place = 0; place < 4; place++) {
          UFGControlStyle.set(UFGControlStyle.SIZE, size);
          UFGControlStyle.set(UFGControlStyle.PLACE, place);
          UFGControlLayout l = new UFGControlLayout();
          l.size(z[0], z[1]);
          for (int i = 0; i < 4; i++) {
            check(l.x[i] + l.radius[i] < z[0] && l.y[i] + l.radius[i] < z[1] && l.y[i] - l.radius[i] > z[1] * .1f,
                "button on the screen");
            check(l.x[i] - l.radius[i] * 1.32f > l.stickX + l.stickRadius, "button clear of the stick");
            check(l.hit(l.x[i], l.y[i]) == i, "button under its own centre");
            for (int j = 0; j < i; j++)
              check(Math.hypot(l.x[i] - l.x[j], l.y[i] - l.y[j]) > l.radius[i] + l.radius[j], "buttons apart");
          }
          check(l.stickX - l.stickRadius > 0 && l.stickY + l.stickRadius < z[1], "stick on the screen");
        }
    UFGControlLayout l = new UFGControlLayout();
    l.size(1280, 720);
    float big = l.radius[1];
    UFGControlStyle.set(UFGControlStyle.SIZE, 2);
    UFGControlStyle.set(UFGControlStyle.PLACE, 1);
    check(UFGControlStyle.isUsual(), "the usual controls");
    l.size(1280, 720);
    check(l.radius[1] < big && Math.abs(l.radius[1] - .098f * 1280 / 1.78f) < .01f, "a new setting is measured at once");
    check(Math.abs(l.x[1] - (1280 - .19f * 1280 / 1.78f)) < .01f, "the usual place is that of before");
    UFGControlStyle.set(UFGControlStyle.STICK, 1);
    UFGGestureState s = new UFGGestureState();
    s.down(1, UFGGestureState.STICK, 200, 500);
    s.move(1, 400, 500, 100);
    check(s.originX == 200 && s.x > .99f, "a stick in its place does not follow the thumb");
    UFGControlStyle.set(UFGControlStyle.STICK, 0);
    UFGControlStyle.set(UFGControlStyle.FEEL, 0);
    s.move(1, 200 + 35, 500, 100);
    float far = s.x;
    UFGControlStyle.set(UFGControlStyle.FEEL, 2);
    s.move(1, 200 + 35, 500, 100);
    check(far < .65f && s.x > .99f, "long and short travel of the stick");
    UFGControlStyle.set(UFGControlStyle.FEEL, 1);
    check(UFGControlStyle.isUsual(), "as before");
  }
  public static void main(String[] args) {
    UFGGestureState s;
    style();
    for (int action : new int[] {UFGGestureState.PASS, UFGGestureState.THROUGH}) {
      s = new UFGGestureState();
      s.down(1, UFGGestureState.STICK, 100, 100, 900);
      s.move(1, 140, 100, 100);
      float direction = s.x;
      check(direction > 0, "stick moves before button touch");
      s.down(2, action, 900, 500, 1000);
      check(s.mask() == 0 && s.x == direction, "tap/flick does not prematurely fire ground pass");
      s.move(2, 900, 480, 100);
      check(s.mode(action) == 0, "normal thumb drift does not turn tap into loft");
      s.up(2, 1150);
      check(s.mask() == (action == 0 ? 1 : 4) && s.stickActive() && s.x == direction,
          "tap fires once on lift with independent joystick");
      check(Math.abs(s.actionCharge - (action == 0 ? .18f : .15f)) < .001f,
          "useful immediate tap intent, no gauge delay");
      s.advance(1249);
      check(s.mask() == 0, "tap never repeats");
      s.up(2, 1300);
      check(s.mask() == 0, "duplicate release cannot repeat pass");
      s.move(1, 100, 140, 100);
      check(s.y > 0, "joystick remains live after button release");
    }
    float previousThrough = -1;
    for (int hold : new int[] {40, 120, 180, 250, 400, 650, 1200}) {
      s = new UFGGestureState();
      s.down(1, UFGGestureState.STICK, 100, 100, 900);
      s.move(1, 170, 100, 100);
      s.down(2, UFGGestureState.THROUGH, 900, 500, 1000);
      check(s.mask() == 0, "held through pass waits for release, not a delayed double action");
      float gauge = s.power(UFGGestureState.THROUGH, 1000 + hold);
      s.up(2, 1000 + hold);
      check(s.mask() == 4 && s.stickActive() && s.x > .99f,
          "held through is a ground through pass with live joystick");
      check(Math.abs(gauge - s.actionCharge) < .001f,
          "visible through gauge exactly matches released intent");
      check(s.actionCharge >= previousThrough && s.actionCharge >= .15f && s.actionCharge <= 1,
          "through hold intent is monotonic and bounded");
      if (hold <= 180)
        check(s.actionCharge == .15f, "short tap does not accidentally choose distant runner");
      if (hold >= 650)
        check(s.actionCharge == 1, "full hold reaches long through intent");
      previousThrough = s.actionCharge;
      s.advance(1049 + hold);
      check(s.mask() == 0, "hold produces one pulse only");
    }
    for (int action : new int[] {UFGGestureState.PASS, UFGGestureState.THROUGH})
      for (int dy : new int[] {-80, 80})
        for (int ms : new int[] {50, 80, 120}) {
          s = swipe(action, 0, dy);
          check(s.mask() == 0, "flick has not already sent a ground pass");
          float gauge = s.power(action, 1000 + ms);
          s.up(1, 1000 + ms);
          int expected = 8 | UFGGestureState.LOFT_FLAG;
          if (action == UFGGestureState.THROUGH)
            expected |= UFGGestureState.THROUGH_FLAG;
          check(s.mask() == expected,
              "V19 both vertical directions request loft; neither is clearance");
          check(s.actionCharge == .62f && s.actionCharge == gauge,
              "a 50-120ms vertical flick is the nearest high ball and matches the visible gauge");
          s.advance(1000 + ms + 49);
          check(s.mask() == 0, "gesture and all routing flags expire together");
        }
    // 2027.62 held, the high ball goes further.
    float nearer = 0;
    for (int ms : new int[] {200, 300, 450, 620}) {
      s = swipe(UFGGestureState.PASS, 0, -80);
      s.up(1, 1000 + ms);
      check(s.actionCharge > nearer && (s.mask() & UFGGestureState.LOFT_FLAG) != 0, "held longer, further");
      nearer = s.actionCharge;
    }
    check(nearer == 1, "the furthest high ball");
    s = new UFGGestureState();
    s.down(1, UFGGestureState.CLEAR, 0, 0, 1000);
    s.up(1, 1300);
    check(s.mask() == 2056, "only explicit clearance requests clearance");
    s = new UFGGestureState();
    s.down(1, UFGGestureState.PASS, 0, 0, 1000);
    s.up(1, 1750);
    check(s.mask() == 1 && s.actionCharge == 1,
        "held pass chooses farther range without becoming a shot or clearance");
    s = swipe(UFGGestureState.PASS, 80, 0);
    s.up(1, 1200);
    check(s.mask() == (8 | UFGGestureState.LOFT_FLAG), "right flick sends loft");
    s = swipe(UFGGestureState.PASS, -80, 0);
    s.up(1, 1200);
    check(s.mask() == 1 && s.actionCharge > .6f, "left flick sends stronger ground pass");
    s = swipe(UFGGestureState.DASH_PRESS, 80, 0);
    check(s.mask() == 128, "press side swipe becomes match-up, not blind sprint");
    s.up(1, 1200);
    check(s.mask() == 0, "match-up releases");
    s = swipe(UFGGestureState.SHOT, 0, 0);
    check(s.mask() == 0, "shot waits for release charge");
    s.up(1, 1120);
    check(s.mask() == 2 && Math.abs(s.actionCharge - 120f / UFGGestureState.SHOT_FULL_MS) < .001f, "shot charge sent once");
    s.advance(1169);
    check(s.mask() == 0, "shot pulse ends");
    // 2027.62: a thumb that rolls while it presses is no gesture: the shot stays an ordinary one.
    for (int[] roll : new int[][] {{55, 0}, {-55, 10}, {30, -50}, {-40, 45}, {60, 50}}) {
      s = swipe(UFGGestureState.SHOT, roll[0], roll[1]);
      s.up(1, 1300);
      check(s.mask() == 2, "a rolling thumb does not make a cannon, a chip or a curl");
    }
    for (int dx : new int[] {-80, 80}) {
      s = swipe(UFGGestureState.SHOT, dx, 0);
      check(s.mode(1) == 3 && s.mask() == 0, "charged shot buffered");
      // 2027.56 the cannon: the gauge fills by itself in about half a second, faster with the pull.
      check(s.shotDragging(), "a pull to the side charges the cannon");
      check(s.power(1, 1000) == UFGGestureState.cannonCharge(dx, 100, 0)
              && s.power(1, 1000) > .35f && s.power(1, 1260) > s.power(1, 1100)
              && s.power(1, 1520) == 1, "the gauge fills while the finger is held");
      float sign = Math.signum(dx);
      s.move(1, 500 + sign * 220, 500, 100, 1010);
      check(s.power(1, 1020) == 1, "a 2.2-radius pull fills the gauge at once");
      s.move(1, 500 + sign * 10, 500, 100, 1100);
      check(!s.shotDragging() && Math.abs(s.power(1, 1300) - 300f / UFGGestureState.SHOT_FULL_MS) < .001f,
          "back on the button it is an ordinary shot");
      s.move(1, 500 + sign * 90, 500, 100, 1400);
      check(s.shotDragging() && s.power(1, 1400) < .7f && s.power(1, 1700) > .7f, "and may be pulled again");
      s.up(1, 1800);
      check(s.mask() == (2 | UFGGestureState.CANNON_FLAG) && s.actionCharge > .84f && s.actionCharge <= 1,
          "the cannon is sent with the shot");
      s.advance(1849);
      check(s.mask() == 0, "charged pulse ends");
    }
    s = swipe(UFGGestureState.SHOT, 0, -80);
    s.up(1, 1200);
    check(s.mask() == 34, "chip shot modifier");
    s.advance(1249);
    check(s.mask() == 32, "chip modifier survives release");
    s.advance(1409);
    check(s.mask() == 0, "chip expires");
    // 2027.60 the curled shot bends to the side the thumb is pulled to, and more the further it is.
    for (int dx : new int[] {-1, 0, 1}) {
      int bend = dx < 0 ? UFGGestureState.BEND_LEFT_FLAG : dx > 0 ? UFGGestureState.BEND_RIGHT_FLAG : 0;
      s = swipe(UFGGestureState.SHOT, 0, 80);
      check(s.curl() == 0 && s.mask() == 0, "the curled shot waits for the release");
      s.move(1, 500 + dx * 60, 580, 100, 1050);
      check(s.curl() == bend, "bend to the side of the thumb");
      s.move(1, 500 + dx * 110, 620, 100, 1100);
      check(s.curl() == (bend | (dx == 0 ? 0 : UFGGestureState.FULL_CURL_FLAG)), "pulled far: all his curl");
      s.move(1, 500 + dx * 80, 640, 100, 1150);
      check(s.curl() == (bend | UFGGestureState.FULL_CURL_FLAG), "far down as well");
      s.up(1, 1250);
      check(s.mask() == (130 | bend | UFGGestureState.FULL_CURL_FLAG), "the bend is sent with the shot");
    }
    s = swipe(UFGGestureState.SHOT, 80, 0);
    s.move(1, 580, 575, 100, 1050);
    check(!s.shotDragging() && s.curl() == UFGGestureState.BEND_RIGHT_FLAG, "from the cannon down into the curl");
    s.move(1, 590, 560, 100, 1080);
    check(!s.shotDragging(), "no flicker between them");
    s.move(1, 600, 540, 100, 1100);
    check(s.shotDragging() && s.power(1, 1100) < .6f, "and back into the cannon, charged anew");
    s = swipe(UFGGestureState.SHOT, 0, 80);
    s.move(1, 500, 510, 100, 1100);
    check(s.curl() == -1, "back on the button the curl is given up");
    s.up(1, 1200);
    check(s.mask() == 2, "and an ordinary shot is sent");
    s = swipe(UFGGestureState.SHOT, 0, 80);
    s.up(1, 1250);
    check(s.mask() == 130, "curl shot modifier");
    s.advance(1299);
    check(s.mask() == 128, "curl survives release");
    s = swipe(UFGGestureState.DASH_PRESS, 0, -80);
    check(s.mask() == 784, "team pressure gesture");
    s.up(1, 1300);
    check(s.mask() == 0, "defensive release clears flags");
    s = new UFGGestureState();
    s.down(1, UFGGestureState.STICK, 100, 100);
    s.move(1, 240, 100, 100);
    check(Math.abs(s.originX - 130) < .001f && s.x > .99f,
        "floating base follows beyond 1.10 ring radii");
    s.move(1, 400, 100, 100);
    check(Math.abs(s.originX - 290) < .001f && s.x > .99f,
        "extreme travel follows without losing full input");
    s.move(1, 400, 200, 100);
    check(s.originY > 100 && s.y > 0, "extreme diagonal follow");
    s.down(2, UFGGestureState.SPRINT, 900, 500);
    s.down(3, UFGGestureState.SHOT, 900, 300, 1000);
    s.up(3, 1500);
    check(s.mask() == 18 && s.x > 0, "shot, movement and sprint independent");
    s.cancelActions();
    check(s.stickActive() && s.x > 0 && s.mask() == 0, "context preserves joystick");
    s.up(1, 2000);
    check(s.x == 0 && s.y == 0, "stick release neutral");
    s.clear();
    s.down(1, UFGGestureState.STICK, 100, 100);
    s.move(1, 101, 101, 100);
    check(s.x == 0 && s.y == 0, "dead zone blocks jitter");
    s.move(1, Float.NaN, 100, 100);
    check(s.x == 0, "invalid input rejected");
    check(!s.down(2, 99, 0, 0), "unknown action rejected");
    check(!s.down(3, UFGGestureState.STICK, 0, 0), "second finger cannot steal joystick");
    s.move(1, 105, 100, 100);
    check(s.x == 0, "exact five percent dead zone");
    s.move(1, 106, 100, 100);
    check(s.x > .05f && s.x < .08f, "no second dead zone");
    s.move(1, 120, 100, 100);
    check(s.x > .45f && s.x < .47f, "analog middle travel");
    s.move(1, 140, 100, 100);
    check(s.x > .99f, "full intent at40percent ring");
    s.move(1, 170, 100, 100);
    check(s.x > .99f, "full intent at comfortable thumb travel");
    s.down(2, UFGGestureState.SPRINT, 900, 500);
    s.changeContext(true);
    check(s.mask() == 528 && s.pressed(UFGGestureState.DASH_PRESS) && s.x > .9f,
        "turnover preserves movement and pressing");
    s.changeContext(false);
    check(s.mask() == 16 && s.pressed(UFGGestureState.SPRINT),
        "regaining possession preserves sprint");
    s.up(2, 2000);
    check(s.mask() == 0, "remapped finger releases");
    s.clear();
    for (int i = 0; i < 32; i++)
      check(s.down(i, UFGGestureState.SPRINT, 0, 0), "bounded pointer slot");
    check(!s.down(33, UFGGestureState.SHOT, 0, 0), "capacity bounded");
    s.clear();
    check(s.mask() == 0, "lifecycle clears state");
    // Direction changes must appear in the same input event, including a 180 degree turn.
    for (int angle = 0; angle < 360; angle += 15) {
      s = new UFGGestureState();
      s.down(1, UFGGestureState.STICK, 500, 500);
      double a = Math.toRadians(angle);
      s.move(1, 500 + (float) Math.cos(a) * 40, 500 + (float) Math.sin(a) * 40, 100);
      check(Math.abs(s.x - Math.cos(a)) < .002 && Math.abs(s.y - Math.sin(a)) < .002,
          "direct 360 degree input");
      s.move(1, 500 - (float) Math.cos(a) * 40, 500 - (float) Math.sin(a) * 40, 100);
      check(Math.abs(s.x + Math.cos(a)) < .002 && Math.abs(s.y + Math.sin(a)) < .002,
          "opposite input has no smoothing delay");
    }
    // 2027.60: the sliding tackle goes off when the thumb comes down, once, and is never a shot.
    s = new UFGGestureState();
    check(s.down(3, UFGGestureState.SLIDE, 600, 300, 1000) && s.mask() == UFGGestureState.SLIDE_FLAG,
        "slide on touch down");
    s.advance(1000 + UFGGestureState.PULSE_MS);
    check(s.mask() == 0, "a held slide button does not repeat");
    s.up(3, 1400);
    check(s.mask() == 0, "nothing happens when the thumb leaves it");
    s.down(3, UFGGestureState.SLIDE, 600, 300, 2000);
    s.up(3, 2010);
    check(s.mask() == UFGGestureState.SLIDE_FLAG, "the shortest tap counts");
    s.changeContext(false, 2020);
    check((s.mask() & 15) == 0, "won ball: no kick from the slide button");
    UFGControlLayout layout = new UFGControlLayout();
    layout.size(1280, 576);
    check(UFGControlLayout.action(1, false, true) == UFGGestureState.SHOT
            && UFGControlLayout.action(1, false, false) == UFGGestureState.SHOT,
        "shoot stays available on both halves; pass flick owns clearance/cross");
    check(layout.hit(layout.x[0] - layout.radius[0] * 1.25f, layout.y[0]) == 0,
        "forgiving padded pass target");
    int[] defense = {UFGGestureState.SWITCH, UFGGestureState.SLIDE, UFGGestureState.MATCHUP,
        UFGGestureState.DASH_PRESS};
    for (int i = 0; i < 4; i++)
      check(UFGControlLayout.action(i, true) == defense[i], "defense layout");
    check(layout.y[1] < layout.y[2] && layout.y[2] < layout.y[0]
            && Math.abs(layout.y[0] - layout.y[3]) < layout.unit * .04f && layout.x[1] > layout.x[2]
            && layout.x[3] > layout.x[0],
        "observed mobile diamond: shot upper right, through upper left, pass/dash lower row");
    System.out.println(
        "PASS: Classic tap/flick pass and loft, no early/double pass, simultaneous joystick, side-swipe matchup, charged shots, stable base and lifecycle");
  }
}
