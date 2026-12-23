// UFG_MODIFIED_NOTICE: UFG Football 2027 player of the trailer, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

import android.app.Activity;
import android.content.res.AssetFileDescriptor;
import android.graphics.Canvas;
import android.media.AudioAttributes;
import android.media.AudioManager;
import android.media.MediaPlayer;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Log;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowManager;
import android.widget.FrameLayout;

/**
 * 2027.57.1: the trailer is a film that was shot beforehand by the game itself (tools/film), 60
 * pictures a second with its sound in one file. The phone only plays it: the decoder of its own
 * chip draws the picture, and the game stands still behind this window, so nothing can stutter,
 * run slowly or lose the sound. A touch shows the button that closes the film; back closes it.
 */
public final class UFGFilmActivity extends Activity implements SurfaceHolder.Callback {
  static final String FILM = "media/trailer/ufg_trailer.mp4";
  /** The phone could not play the film: the game shows the trailer live instead. */
  static final int FAILED = RESULT_FIRST_USER;
  private static final String TAG = "UFGFilm";
  private static final int OPEN_MS = 8000, BUTTON_MS = 3200;
  private final Handler main = new Handler(Looper.getMainLooper());
  private final Runnable late = () -> fail("not opened in time", null);
  private SurfaceView picture;
  private Button button;
  private MediaPlayer player;
  private boolean prepared, resumed, shown, over;
  private int position;
  private long began;  // when the film started to run
  @Override
  protected void onCreate(Bundle saved) {
    super.onCreate(saved);
    getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    setVolumeControlStream(AudioManager.STREAM_MUSIC);
    if (saved != null)
      position = saved.getInt("position");
    final FrameLayout room = new FrameLayout(this);
    room.setBackgroundColor(0xff000000);
    setContentView(room);
    UFGScreen.immersive(this);
    picture = new SurfaceView(this);
    picture.getHolder().addCallback(this);
    final FrameLayout.LayoutParams middle = new FrameLayout.LayoutParams(-1, -1);
    middle.gravity = Gravity.CENTER;
    room.addView(picture, middle);
    // the whole width of the screen, the height as the film has it
    room.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> {
      final int[] size = UFGTrailerFilm.fit(r - l, b - t);
      if (size[0] > 0 && (middle.width != size[0] || middle.height != size[1])) {
        middle.width = size[0];
        middle.height = size[1];
        v.post(() -> picture.setLayoutParams(middle));
      }
    });
    button = new Button();
    room.addView(button, new FrameLayout.LayoutParams(-1, -1));
  }
  @Override
  public void surfaceCreated(SurfaceHolder holder) {
    open(holder);
  }
  @Override
  public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
    if (Build.VERSION.SDK_INT >= 30)
      try {
        holder.getSurface().setFrameRate(UFGTrailerFilm.FPS, android.view.Surface.FRAME_RATE_COMPATIBILITY_FIXED_SOURCE);
      } catch (RuntimeException ignored) {
        // the display keeps its own rate
      }
  }
  @Override
  public void surfaceDestroyed(SurfaceHolder holder) {
    release();
  }
  private void open(SurfaceHolder holder) {
    release();
    if (over)
      return;
    final MediaPlayer opened = new MediaPlayer();
    player = opened;
    main.postDelayed(late, OPEN_MS);
    try (AssetFileDescriptor fd = getAssets().openFd(FILM)) {
      opened.setAudioAttributes(new AudioAttributes.Builder()
          .setUsage(AudioAttributes.USAGE_MEDIA)
          .setContentType(AudioAttributes.CONTENT_TYPE_MOVIE)
          .build());
      opened.setDataSource(fd.getFileDescriptor(), fd.getStartOffset(), fd.getLength());
      opened.setDisplay(holder);
      opened.setScreenOnWhilePlaying(true);
      opened.setOnPreparedListener(p -> {
        if (player != p)
          return;
        prepared = true;
        main.removeCallbacks(late);
        play();
      });
      opened.setOnInfoListener((p, what, extra) -> {
        if (what == MediaPlayer.MEDIA_INFO_VIDEO_RENDERING_START)
          shown = true;
        return false;
      });
      opened.setOnCompletionListener(p -> {
        // a decoder that gives up at once also "completes"
        if (!shown && position == 0 && p.getCurrentPosition() < 1000)
          fail("completed without a picture", null);
        else
          leave(RESULT_OK);
      });
      opened.setOnErrorListener((p, what, extra) -> {
        fail("error " + what + " " + extra, null);
        return true;
      });
      opened.prepareAsync();
    } catch (Exception e) {
      fail("cannot open", e);
    }
  }
  private void play() {
    if (player == null || !prepared || !resumed || over)
      return;
    try {
      if (position > 0) {
        if (Build.VERSION.SDK_INT >= 26)
          player.seekTo(position, MediaPlayer.SEEK_CLOSEST);
        else
          player.seekTo(position);
      }
      player.start();
      if (began == 0)
        began = SystemClock.uptimeMillis();
    } catch (IllegalStateException e) {
      fail("start", e);
    }
  }
  private void release() {
    main.removeCallbacks(late);
    if (player != null) {
      remember();
      player.release();
    }
    player = null;
    prepared = false;
  }
  private void remember() {
    try {
      if (player != null && prepared && player.isPlaying())
        position = player.getCurrentPosition();
    } catch (IllegalStateException ignored) {
    }
  }
  @Override
  protected void onResume() {
    super.onResume();
    resumed = true;
    UFGScreen.immersive(this);
    play();
  }
  @Override
  protected void onPause() {
    resumed = false;
    remember();
    try {
      if (player != null && prepared && player.isPlaying())
        player.pause();
    } catch (IllegalStateException ignored) {
    }
    super.onPause();
  }
  @Override
  protected void onSaveInstanceState(Bundle state) {
    super.onSaveInstanceState(state);
    state.putInt("position", position);
  }
  @Override
  public void onWindowFocusChanged(boolean focused) {
    super.onWindowFocusChanged(focused);
    if (focused)
      UFGScreen.immersive(this);
  }
  @Override
  protected void onDestroy() {
    over = true;
    release();
    if (button != null)
      button.surface.close();
    super.onDestroy();
  }
  @Override
  public void onBackPressed() {
    leave(RESULT_OK);
  }
  private void fail(String why, Exception e) {
    Log.w(TAG, "the film: " + why, e);
    // Well into the film it is not started a second time.
    leave(began != 0 && SystemClock.uptimeMillis() - began > 25000 ? RESULT_OK : FAILED);
  }
  private void leave(int result) {
    if (over)
      return;
    over = true;
    release();
    setResult(result);
    finish();
    overridePendingTransition(android.R.anim.fade_in, android.R.anim.fade_out);
  }

  /** Nothing lies over the film until the screen is touched. */
  private final class Button extends View {
    final UFGCanvasSurface surface = new UFGCanvasSurface(getAssets());
    private long touched = -BUTTON_MS;
    private boolean down;
    Button() {
      super(UFGFilmActivity.this);
    }
    private float light() {
      final long age = SystemClock.uptimeMillis() - touched;
      return Math.max(0, Math.min(1, Math.min(age / 160f, (BUTTON_MS - age) / 420f)));
    }
    @Override
    protected void onDraw(Canvas canvas) {
      final float unit = getHeight() / UFGMobileScene.BASE_HEIGHT, light = light();
      if (light <= 0 || unit <= 0)
        return;
      canvas.save();
      canvas.scale(unit, unit);
      surface.c = canvas;
      UFGTrailerFilm.close(surface, getWidth() / unit, light, down);
      canvas.restore();
      postInvalidateOnAnimation();
    }
    @Override
    public boolean onTouchEvent(MotionEvent e) {
      final float unit = Math.max(.01f, getHeight() / UFGMobileScene.BASE_HEIGHT);
      final boolean on = UFGTrailerFilm.closeHit(getWidth() / unit, e.getX() / unit, e.getY() / unit) && light() > 0;
      switch (e.getActionMasked()) {
        case MotionEvent.ACTION_DOWN:
          down = on;
          if (on)
            touched = SystemClock.uptimeMillis() - 200;
          break;
        case MotionEvent.ACTION_UP:
          if (down && on) {
            leave(RESULT_OK);
            return true;
          }
          down = false;
          touched = SystemClock.uptimeMillis() - (light() > 0 ? 200 : 0);
          break;
        case MotionEvent.ACTION_CANCEL:
          down = false;
          break;
      }
      invalidate();
      return true;
    }
  }
}
