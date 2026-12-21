// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import android.media.MediaPlayer;
import android.os.Handler;
public final class UFGV20MusicAdapterTest {
  static void check(boolean v, String why) {
    if (!v)
      throw new AssertionError(why);
  }
  static void frames(int n) {
    for (int i = 0; i < n; i++) Handler.advance();
  }
  public static void main(String[] args) {
    UFGActivity a = new UFGActivity();
    UFGMenuMusic music = new UFGMenuMusic(a);
    music.update(true, 1, false);
    frames(30);
    check(MediaPlayer.all.isEmpty(), "startup must not load/play menu music");
    music.update(true, 1, true);
    frames(1);
    check(MediaPlayer.all.size() == 1, "one async player");
    MediaPlayer first = MediaPlayer.all.get(0);
    check(!first.playing, "not before prepare");
    first.finishPrepare();
    frames(30);
    check(first.playing && Math.abs(first.volume - .34f) < 1e-5,
        "donor gain and first ordered track");
    music.loading();
    frames(30);
    check(!first.playing && first.volume == 0, "match loading fades to pause");
    music.loaded();
    music.update(false, 1, true);
    frames(30);
    check(!first.playing, "no music during match / break / result");
    music.update(true, 1, true);
    frames(30);
    check(first.playing && MediaPlayer.all.size() == 1,
        "return resumes same track, not duplicate player");
    a.audio.listener.onAudioFocusChange(-2);
    frames(5);
    check(!first.playing, "focus loss pauses");
    a.audio.listener.onAudioFocusChange(1);
    frames(5);
    check(first.playing, "focus gain resumes");
    first.completed.onCompletion(first);
    check(first.released, "completed player released");
    MediaPlayer second = MediaPlayer.all.get(1);
    second.finishPrepare();
    frames(5);
    check(second.playing && a.assets.opened.get(1).contains("02_INJI"), "playlist second track");
    music.foreground(false);
    check(!second.playing && second.volume == 0, "background pauses immediately");
    frames(5);
    music.foreground(true);
    frames(30);
    check(second.playing, "foreground resumes");
    music.update(true, 0, true);
    frames(30);
    check(second.volume == 0, "master mute live player");
    music.close();
    check(second.released && Handler.pending.isEmpty(), "destroy releases player and callbacks");
    second.preparedListener.onPrepared(second);
    frames(2);
    check(Handler.pending.isEmpty(), "late async completion cannot restart destroyed Activity");
    System.out.println(
        "PASS V20 production MediaPlayer adapter with host Android doubles: asynchronous prepare, ordered playlist, match pause/resume without duplicate player, audio focus, master mute, background, release and stale callback guards");
  }
}
