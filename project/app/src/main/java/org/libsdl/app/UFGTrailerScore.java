// UFG_MODIFIED_NOTICE: UFG Football 2027 trailer music, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

/** Which of the trailer's three pieces sounds and how loud (2027.56), independent of Android. */
final class UFGTrailerScore {
  /** Cue 1..3 of ufg::Match::TrailerMusic(); the pieces of tools/audio/make_trailer_music.py. */
  static final String[] TRACKS = {"media/trailer/trailer_opening.ogg", "media/trailer/trailer_attack.ogg",
      "media/trailer/trailer_goal.ogg"};
  private static final float FADE_S = .30f;  // the old piece goes under the hit of the new one
  final float[] volume = new float[TRACKS.length];
  /** -1: silence. */
  int playing = -1;
  /** Returns true when a new piece has to start now. */
  boolean step(int cue, float master, float seconds) {
    final int next = cue < 1 || cue > TRACKS.length ? -1 : cue - 1;
    final boolean start = next != playing && next >= 0;
    playing = next;
    final float top = level(master);
    final float fade = top * Math.max(0, Math.min(.2f, seconds)) / FADE_S;
    for (int i = 0; i < volume.length; i++)
      volume[i] = i == playing ? top : Math.max(0, volume[i] - fade);
    return start;
  }
  boolean silent() {
    if (playing >= 0)
      return false;
    for (float v : volume)
      if (v > 0)
        return false;
    return true;
  }
  /** The music setting of the menu is a background level; the film is louder, silence stays silence. */
  static float level(float master) {
    return Math.max(0, Math.min(1, master * 1.5f));
  }
  /** Where to begin a piece whose picture is already `ms` old: the opening follows the clock. */
  static int seek(int cue, long ms) {
    return cue == 1 && ms > 350 ? (int) Math.min(ms, 31000) : 0;
  }
}
