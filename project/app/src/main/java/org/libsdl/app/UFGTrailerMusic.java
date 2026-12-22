// UFG_MODIFIED_NOTICE: UFG Football 2027 trailer sound, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

import android.content.res.AssetFileDescriptor;
import android.media.AudioAttributes;
import android.media.MediaPlayer;
import android.util.Log;

/**
 * 2027.57: the sound of the trailer is one track, second for second the film (music, kicks, net,
 * stands: tools/audio/make_trailer_music.py). It is started where the picture is and pulled back to
 * it when the two drift apart. The recorder puts the same track into the video. UI thread only.
 */
final class UFGTrailerMusic {
  static final String TRACK = "media/trailer/trailer_film.m4a";
  /** Apart by more than this, the ear notices: the sound is set to the picture again. */
  static final int DRIFT_MS = 140;
  private final UFGActivity activity;
  private MediaPlayer player;
  private boolean prepared, foreground = true, failed;
  private long corrected;
  UFGTrailerMusic(UFGActivity activity) {
    this.activity = activity;
  }
  /** The menu's music setting is a background level; the film is louder, silence stays silence. */
  static float level(float master) {
    return Math.max(0, Math.min(1, master * 1.6f));
  }
  /** Where the sound has to go (ms), or -1 when it is close enough to the picture. */
  static int correction(int position, float filmMs, long sinceLast) {
    return Math.abs(position - filmMs) > DRIFT_MS && sinceLast > 1500 ? Math.max(0, Math.round(filmMs)) : -1;
  }
  /** Ten times a second: `runs` while the film moves, `shown` while its page is there at all. */
  void update(boolean shown, boolean runs, float filmMs, float master, long now) {
    if (!shown) {
      release();
      failed = false;
      return;
    }
    if (player == null && !failed)
      open();
    if (player == null || !prepared)
      return;
    try {
      final float volume = level(master);
      player.setVolume(volume, volume);
      if (!runs || !foreground) {
        if (player.isPlaying())
          player.pause();
        return;
      }
      if (!player.isPlaying()) {
        if (filmMs + 200 < player.getDuration()) {
          // seeking and starting take a moment; the picture does not wait
          player.seekTo(Math.max(0, Math.round(filmMs) + (filmMs > 300 ? 60 : 0)));
          player.start();
          corrected = now;
        }
        return;
      }
      final int to = correction(player.getCurrentPosition(), filmMs, now - corrected);
      if (to >= 0) {
        corrected = now;
        player.seekTo(to + 60);
      }
    } catch (IllegalStateException e) {
      Log.w("UFGTrailerMusic", "sound of the trailer", e);
      release();
      failed = true;
    }
  }
  private void open() {
    final MediaPlayer opened = new MediaPlayer();
    player = opened;
    try (AssetFileDescriptor fd = activity.getAssets().openFd(TRACK)) {
      opened.setAudioAttributes(new AudioAttributes.Builder()
          .setUsage(AudioAttributes.USAGE_GAME)
          .setContentType(AudioAttributes.CONTENT_TYPE_MOVIE)
          .build());
      opened.setDataSource(fd.getFileDescriptor(), fd.getStartOffset(), fd.getLength());
      opened.setOnPreparedListener(p -> prepared = player == p);
      opened.setOnErrorListener((p, what, extra) -> {
        prepared = false;
        failed = true;
        return true;
      });
      opened.prepareAsync();
    } catch (Exception e) {
      Log.w("UFGTrailerMusic", "cannot open the sound of the trailer", e);
      release();
      failed = true;
    }
  }
  /** The game leaves the screen: the film stops, so does its sound. */
  void foreground(boolean value) {
    foreground = value;
    if (!value && player != null && prepared)
      try {
        if (player.isPlaying())
          player.pause();
      } catch (IllegalStateException ignored) {
      }
  }
  void release() {
    if (player != null)
      player.release();
    player = null;
    prepared = false;
  }
}
