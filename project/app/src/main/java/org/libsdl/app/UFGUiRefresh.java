// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
final class UFGUiRefresh {
  static boolean live(UFGMobileModel model) {
    return "playing".equals(model.kind) && !model.introRunning() && !model.transition && model.sentOffMs < 0;
  }
  static boolean redraw(UFGMobileModel previous, UFGMobileModel next) {
    if (!live(previous) || !live(next) || previous.epoch != next.epoch)
      return true;
    return previous.seconds != next.seconds || previous.homeScore != next.homeScore
        || previous.awayScore != next.awayScore || previous.addedMinutes != next.addedMinutes
        || previous.periodEnd != next.periodEnd || previous.matchPhase != next.matchPhase
        || previous.offside != next.offside || !previous.matchMessage.equals(next.matchMessage);
  }
  static int delay(UFGMobileModel model) {
    return live(model) ? 250 : 100;
  }
}
