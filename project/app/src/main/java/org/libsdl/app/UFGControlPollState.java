// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
/** Poll native context often, rebuild controls only when visible values change. */
final class UFGControlPollState {
  private boolean valid, defending, clearance;
  private float shot, clear, through;
  void invalidate() {
    valid = false;
  }
  boolean update(boolean d, boolean c, float s, float cl, float th) {
    boolean changed =
        !valid || d != defending || c != clearance || s != shot || cl != clear || th != through;
    valid = true;
    defending = d;
    clearance = c;
    shot = s;
    clear = cl;
    through = th;
    return changed;
  }
}
