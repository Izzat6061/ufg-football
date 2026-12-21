// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

/** Donor playlist policy, independent of Android and match simulation time. */
final class UFGMenuMusicState {
  float volume;
  static boolean eligible(boolean menu, boolean entered, boolean foreground, boolean loading) {
    return menu && entered && foreground && !loading;
  }
  float step(boolean wants, float master, float seconds) {
    float target = wants ? .34f * Math.max(0, Math.min(1, master)) : 0;
    float delta = .32f * Math.max(0, Math.min(.1f, seconds));
    volume += Math.max(-delta, Math.min(delta, target - volume));
    return volume;
  }
}
