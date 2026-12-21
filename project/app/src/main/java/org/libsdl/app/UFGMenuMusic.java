// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.media.AudioManager;
import android.media.MediaPlayer;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;

/** Streams the donor's two unchanged OGG tracks; never decodes them into SDL RAM. */
final class UFGMenuMusic {
  private static final String[] TRACKS = {
      "media/music/01_Hot_for_a_Min.ogg", "media/music/02_INJI_The_One.ogg"};
  private final UFGActivity activity;
  private final AudioManager audio;
  private final Handler handler = new Handler(Looper.getMainLooper());
  private final UFGMenuMusicState state = new UFGMenuMusicState();
  private MediaPlayer player;
  private boolean menu, entered, foreground = true, loading, prepared, closed, requestedFocus,
                                 focus;
  private float master = .5f;
  private int index, failedTracks;
  private long last;
  private final AudioManager.OnAudioFocusChangeListener focusListener = change -> {
    focus = change == AudioManager.AUDIOFOCUS_GAIN;
    if (!focus)
      pause();
    schedule();
  };
  UFGMenuMusic(UFGActivity activity) {
    this.activity = activity;
    audio = (AudioManager) activity.getSystemService(Context.AUDIO_SERVICE);
  }
  void update(boolean menu, float master, boolean entered) {
    this.menu = menu;
    this.master = master;
    this.entered = entered;
    schedule();
  }
  void loading() {
    loading = true;
    schedule();
  }
  void loaded() {
    loading = false;
  }
  void foreground(boolean value) {
    foreground = value;
    if (!value) {
      pause();
      state.volume = 0;
      releaseFocus();
    }
    schedule();
  }
  private boolean wants() {
    return UFGMenuMusicState.eligible(menu, entered, foreground, loading);
  }
  private void schedule() {
    if (closed)
      return;
    handler.removeCallbacks(tick);
    handler.post(tick);
  }
  private void load() {
    if (player != null || failedTracks >= TRACKS.length || closed)
      return;
    final MediaPlayer next = new MediaPlayer();
    player = next;
    prepared = false;
    try (AssetFileDescriptor fd = activity.getAssets().openFd(TRACKS[index])) {
      next.setAudioStreamType(AudioManager.STREAM_MUSIC);
      next.setDataSource(fd.getFileDescriptor(), fd.getStartOffset(), fd.getLength());
      next.setVolume(0, 0);
      next.setOnPreparedListener(p -> {
        if (player == p && !closed) {
          prepared = true;
          failedTracks = 0;
          schedule();
        }
      });
      next.setOnCompletionListener(p -> {
        if (player == p) {
          releasePlayer();
          index = (index + 1) % TRACKS.length;
          if (wants())
            load();
        }
      });
      next.setOnErrorListener((p, what, extra) -> {
        if (player == p) {
          releasePlayer();
          failedTracks++;
          index = (index + 1) % TRACKS.length;
          if (wants())
            load();
        }
        return true;
      });
      next.prepareAsync();
    } catch (Exception e) {
      releasePlayer();
      failedTracks++;
      index = (index + 1) % TRACKS.length;
      handler.post(() -> {
        if (wants())
          load();
      });
    }
  }
  private final Runnable tick = new Runnable() {
    public void run() {
      if (closed)
        return;
      long now = SystemClock.uptimeMillis();
      float dt = last == 0 ? 0 : (now - last) * .001f;
      last = now;
      boolean want = wants();
      if (want && !requestedFocus) {
        requestedFocus = true;
        focus = audio != null
            && audio.requestAudioFocus(
                   focusListener, AudioManager.STREAM_MUSIC, AudioManager.AUDIOFOCUS_GAIN)
                == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
      }
      if (want)
        load();
      float volume = state.step(want && focus, master, dt);
      if (player != null && prepared)
        try {
          player.setVolume(volume, volume);
          if (want && focus && volume > 0 && !player.isPlaying())
            player.start();
          if (volume <= .002f && !want)
            pause();
        } catch (IllegalStateException ignored) {
        }
      if (!want && volume <= .002f)
        releaseFocus();
      if (want || volume > .002f)
        handler.postDelayed(this, 50);
    }
  };
  private void pause() {
    if (player != null && prepared)
      try {
        player.pause();
        player.setVolume(0, 0);
      } catch (IllegalStateException ignored) {
      }
  }
  private void releaseFocus() {
    if (requestedFocus && audio != null)
      audio.abandonAudioFocus(focusListener);
    requestedFocus = false;
    focus = false;
  }
  private void releasePlayer() {
    prepared = false;
    if (player != null) {
      player.release();
      player = null;
    }
  }
  void close() {
    closed = true;
    handler.removeCallbacksAndMessages(null);
    releaseFocus();
    releasePlayer();
  }
}
