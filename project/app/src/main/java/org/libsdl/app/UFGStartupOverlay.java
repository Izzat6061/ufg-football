// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import android.content.res.AssetFileDescriptor;
import android.graphics.Canvas;
import android.media.MediaPlayer;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;

/** Lifecycle adapter for donor startup; animation is UFGStartupScene/IntroState. */
final class UFGStartupOverlay extends View {
  private final UFGActivity activity;
  private final UFGCanvasSurface surface;
  private final UFGIntroState state = new UFGIntroState(SystemClock.uptimeMillis());
  private MediaPlayer electric;
  private boolean prepared, played, active = true, finished;
  UFGStartupOverlay(UFGActivity activity) {
    super(activity);
    this.activity = activity;
    surface = new UFGCanvasSurface(activity.getAssets(), this::postInvalidateOnAnimation);
    setClickable(true);
    setContentDescription("UFG. Коснитесь экрана, чтобы начать.");
    try (AssetFileDescriptor afd = activity.getAssets().openFd("ufg_electric.mp3")) {
      electric = new MediaPlayer();
      electric.setDataSource(afd.getFileDescriptor(), afd.getStartOffset(), afd.getLength());
      electric.setVolume(.3f, .3f);
      electric.setOnPreparedListener(player -> {
        if (player == electric && !finished) {
          prepared = true;
          postInvalidateOnAnimation();
        }
      });
      electric.prepareAsync();
    } catch (Exception ignored) {
      releaseAudio();
    }
  }
  @Override
  protected void onDraw(Canvas canvas) {
    if (finished)
      return;
    long now = SystemClock.uptimeMillis();
    state.update(now, activity.menuReady());
    if (state.stage == UFGIntroState.DONE) {
      post(this::finish);
      return;
    }
    if (active && prepared && !played && state.stage == UFGIntroState.LOGO
        && state.elapsed(now) >= 450) {
      try {
        electric.start();
        played = true;
      } catch (IllegalStateException ignored) {
      }
    }
    if (state.stage != UFGIntroState.LOGO)
      releaseAudio();
    surface.c = canvas;
    UFGStartupScene.draw(surface, state, now, getWidth(), getHeight());
    if (active)
      postInvalidateDelayed(33);
  }
  int stage() {
    return finished ? UFGIntroState.DONE : state.stage;
  }
  void finish() {
    if (finished)
      return;
    finished = true;
    releaseAudio();
    surface.close();
    if (getParent() instanceof android.view.ViewGroup)
      ((android.view.ViewGroup) getParent()).removeView(this);
  }
  private void releaseAudio() {
    if (electric != null) {
      try {
        electric.stop();
      } catch (Exception ignored) {
      }
      electric.release();
      electric = null;
    }
    prepared = false;
  }
  void suspend() {
    active = false;
    state.pause(SystemClock.uptimeMillis());
    if (electric != null && prepared)
      try {
        electric.pause();
      } catch (IllegalStateException ignored) {
      }
  }
  void resume() {
    if (finished)
      return;
    active = true;
    state.resume(SystemClock.uptimeMillis());
    if (electric != null && prepared && played)
      try {
        electric.start();
      } catch (IllegalStateException ignored) {
      }
    postInvalidateOnAnimation();
  }
  @Override
  protected void onDetachedFromWindow() {
    releaseAudio();
    surface.close();
    super.onDetachedFromWindow();
  }
  @Override
  public boolean onTouchEvent(MotionEvent event) {
    if (event.getActionMasked() == MotionEvent.ACTION_UP)
      performClick();
    return true;
  }
  @Override
  public boolean performClick() {
    super.performClick();
    state.tap(SystemClock.uptimeMillis(), activity.menuReady());
    postInvalidateOnAnimation();
    return true;
  }
}
