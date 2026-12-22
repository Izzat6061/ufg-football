// UFG_MODIFIED_NOTICE: UFG Football 2027 trailer music, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

import android.content.res.AssetFileDescriptor;
import android.media.AudioAttributes;
import android.media.MediaPlayer;
import android.os.SystemClock;
import android.util.Log;

/** Plays the music of the trailer on the native director's cues. UI thread only. */
final class UFGTrailerMusic {
  private final UFGActivity activity;
  private final UFGTrailerScore score = new UFGTrailerScore();
  private final MediaPlayer[] players = new MediaPlayer[UFGTrailerScore.TRACKS.length];
  private final boolean[] prepared = new boolean[UFGTrailerScore.TRACKS.length];
  private boolean loaded, waiting, foreground = true;
  private long last;
  UFGTrailerMusic(UFGActivity activity) {
    this.activity = activity;
  }
  /** Called with every snapshot; cue 0 (no trailer) lets the players go once they are silent. */
  void update(int cue, long cueMs, float master) {
    final long now = SystemClock.uptimeMillis();
    final float seconds = last == 0 ? 0 : (now - last) * .001f;
    last = now;
    if (cue > 0)
      load();
    if (!loaded)
      return;
    waiting |= score.step(cue, master, seconds);
    for (int i = 0; i < players.length; i++) {
      if (players[i] == null || !prepared[i])
        continue;
      try {
        players[i].setVolume(score.volume[i], score.volume[i]);
        if (i == score.playing && waiting && foreground) {
          waiting = false;
          final int from = UFGTrailerScore.seek(cue, cueMs);
          if (from > 0)
            players[i].seekTo(from);
          players[i].start();
        } else if (score.volume[i] <= 0 && players[i].isPlaying()) {
          players[i].pause();
        }
      } catch (IllegalStateException e) {
        Log.w("UFGTrailerMusic", "piece " + i, e);
      }
    }
    if (score.silent())
      release();
  }
  private void load() {
    if (loaded)
      return;
    loaded = true;
    for (int i = 0; i < players.length; i++) {
      final int piece = i;
      final MediaPlayer player = new MediaPlayer();
      players[i] = player;
      try (AssetFileDescriptor fd = activity.getAssets().openFd(UFGTrailerScore.TRACKS[i])) {
        player.setAudioAttributes(new AudioAttributes.Builder()
            .setUsage(AudioAttributes.USAGE_GAME)
            .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
            .build());
        player.setDataSource(fd.getFileDescriptor(), fd.getStartOffset(), fd.getLength());
        player.setOnPreparedListener(p -> prepared[piece] = players[piece] == p);
        player.setOnErrorListener((p, what, extra) -> {
          prepared[piece] = false;
          return true;
        });
        player.prepareAsync();
      } catch (Exception e) {
        Log.w("UFGTrailerMusic", "cannot open piece " + piece, e);
        player.release();
        players[i] = null;
      }
    }
  }
  /** The game leaves the screen: the film stops, so does its music. */
  void foreground(boolean value) {
    foreground = value;
    for (int i = 0; i < players.length; i++)
      if (players[i] != null && prepared[i])
        try {
          if (!value && players[i].isPlaying())
            players[i].pause();
          else if (value && i == score.playing && !waiting)
            players[i].start();
        } catch (IllegalStateException ignored) {
        }
  }
  void release() {
    for (int i = 0; i < players.length; i++) {
      if (players[i] != null)
        players[i].release();
      players[i] = null;
      prepared[i] = false;
      score.volume[i] = 0;
    }
    score.playing = -1;
    loaded = waiting = false;
    last = 0;
  }
}
