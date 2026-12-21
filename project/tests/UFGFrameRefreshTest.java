// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
public final class UFGFrameRefreshTest {
  static void check(boolean ok, String reason) {
    if (!ok)
      throw new AssertionError(reason);
  }
  static boolean update(UFGControlFrameState cache, UFGGestureState state, long now) {
    return cache.update(state, false, false, false, 1280, 720, 0, 0, now);
  }
  public static void main(String[] args) {
    UFGControlFrameState cache = new UFGControlFrameState();
    UFGGestureState state = new UFGGestureState();
    check(update(cache, state, 1000), "initial geometry publishes");
    int idle = 0;
    for (int t = 1016; t < 21000; t += 16)
      if (update(cache, state, t))
        idle++;
    check(idle == 0, "twenty seconds of idle polls never rebuild geometry");
    state.down(1, UFGGestureState.STICK, 100, 100, 22000);
    check(update(cache, state, 22000), "stick ownership changes appearance");
    state.move(1, 140, 100, 100);
    check(update(cache, state, 22001), "movement publishes in the input event");
    check(!update(cache, state, 22002), "stationary held stick is reused");
    state.down(2, UFGGestureState.SHOT, 900, 500, 23000);
    check(update(cache, state, 23000), "held shot is visible before native button pulse");
    for (int t = 23016; t < 23800; t += 16)
      check(update(cache, state, t), "power arc updates during physical hold");
    check(update(cache, state, 23800), "shot reaches full power at 800ms");
    check(!update(cache, state, 23950), "saturated gauge reuses geometry");
    state.up(2, 24000);
    check(update(cache, state, 24000), "release updates immediately");
    check(cache.update(state, true, false, false, 1280, 720, 0, 0, 23701),
        "defensive labels invalidate geometry");
    check(cache.update(state, true, true, false, 1280, 720, 0, 0, 23702),
        "clearance context invalidates geometry");
    check(cache.update(state, true, true, true, 1280, 720, 0, 0, 23703),
        "pause highlight invalidates geometry");
    check(cache.update(state, true, true, true, 1440, 900, 24, 0, 23704),
        "size and safe inset change invalidate geometry");
    cache.invalidate();
    check(cache.update(state, true, true, true, 1440, 900, 24, 0, 23705),
        "resume/context loss forces publication");
    state.clear();
    state.down(1, UFGGestureState.THROUGH, 900, 500, 24000);
    update(cache, state, 25000);
    state.down(2, UFGGestureState.SHOT, 900, 400, 25000);
    update(cache, state, 25000);
    check(update(cache, state, 25016),
        "a saturated through bar cannot hide a simultaneous charging shot bar");
    state.clear();
    state.down(1, UFGGestureState.PASS, 900, 500, 26000);
    update(cache, state, 26000);
    check(update(cache, state, 26200), "pass charge arc invalidates after the tap interval");
    check(update(cache, state, 26750), "pass charge reaches maximum once");
    check(!update(cache, state, 27000), "saturated pass charge reuses geometry");
    UFGMobileModel old = new UFGMobileModel(), next = new UFGMobileModel();
    old.kind = next.kind = "playing";
    next.actualMs = 90000;
    next.playerName = "Other";
    next.defending = true;
    check(
        !UFGUiRefresh.redraw(old, next), "metadata/control changes do not repaint transparent HUD");
    next.seconds = 1;
    check(UFGUiRefresh.redraw(old, next), "scoreboard clock redraws");
    next.seconds = 0;
    next.homeScore = 1;
    check(UFGUiRefresh.redraw(old, next), "goal redraws");
    next.homeScore = 0;
    next.matchMessage = "Offside";
    check(UFGUiRefresh.redraw(old, next), "message redraws");
    next.matchMessage = "";
    next.offside = true;
    check(UFGUiRefresh.redraw(old, next), "offside flag redraws");
    next.offside = false;
    next.kind = "pause";
    check(UFGUiRefresh.redraw(old, next) && UFGUiRefresh.delay(next) == 100,
        "pause leaves live throttle");
    next.kind = "broadcast";
    check(UFGUiRefresh.redraw(old, next) && UFGUiRefresh.delay(next) == 100,
        "replay remains animated");
    next.kind = "playing";
    next.actualMs = 10000;
    check(UFGUiRefresh.redraw(old, next) && UFGUiRefresh.delay(next) == 100,
        "intro remains animated");
    check(UFGUiRefresh.delay(old) == 250, "live scoreboard polls at 4Hz");
    System.out.println(
        "PASS frame refresh: 1250 idle polls -> zero mesh rebuilds, immediate touch/hold/lifecycle updates; HUD visible-field gating and 250/100ms live/menu cadence.");
  }
}
