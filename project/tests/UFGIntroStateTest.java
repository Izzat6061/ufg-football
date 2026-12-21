// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
public final class UFGIntroStateTest {
  static void check(boolean value, String msg) {
    if (!value)
      throw new AssertionError(msg);
  }
  public static void main(String[] args) {
    UFGIntroState s = new UFGIntroState(0);
    s.tap(100, true);
    check(s.stage == UFGIntroState.LOGO, "donor logo cannot be skipped");
    check(s.logoAlpha(0) == 0 && s.logoAlpha(1850) == 1 && s.logoAlpha(5850) == 1
            && s.logoAlpha(6500) == 0,
        "four full readable seconds and donor fades");
    s.update(6550, true);
    check(s.stage == UFGIntroState.BLACK, "donor two-second black hold");
    s.update(8549, true);
    check(s.stage == UFGIntroState.BLACK, "black hold not shortened");
    s.update(8550, true);
    check(s.stage == UFGIntroState.ART && s.artAlpha(8550) == 0, "art begins after black hold");
    s.tap(8800, true);
    check(s.stage == UFGIntroState.ART, "cannot tap through artwork fade");
    s.update(9150, true);
    check(s.artAlpha(9150) == 1, "original artwork is fully shown");
    s.tap(9200, false);
    check(s.stage == UFGIntroState.PANEL, "one artwork tap starts donor loading");
    s.update(15000, true);
    check(s.stage == UFGIntroState.PANEL, "donor loading not skipped early");
    s.update(15250, false);
    check(s.stage == UFGIntroState.PANEL, "also waits for actual engine readiness");
    s.update(16000, true);
    check(s.stage == UFGIntroState.EXIT, "ready starts art-to-black fade");
    s.update(16480, true);
    check(s.stage == UFGIntroState.MENU, "menu reveal separate from artwork exit");
    s.update(16930, true);
    check(s.stage == UFGIntroState.DONE, "donor .48 and .45 second fades finish");
    UFGIntroState paused = new UFGIntroState(0);
    paused.pause(1000);
    paused.update(8000, true);
    check(paused.stage == UFGIntroState.LOGO, "background pause does not consume intro");
    paused.resume(8000);
    paused.update(9000, true);
    check(paused.stage == UFGIntroState.LOGO, "resume preserves remaining logo time");
    System.out.println(
        "PASS donor BootSequence: .45/.75/.65/4/.70/2/.60 seconds, original artwork, one tap, .25+5.6+.2 loader, .48/.45 transitions and lifecycle pause");
  }
}
