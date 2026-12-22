package org.libsdl.app;
import android.content.Context;
import android.util.Log;
import android.view.View;
import android.view.Surface;
import android.view.SurfaceHolder;

/** Render a smaller native surface, then let the Android compositor fit it to
 * the display. Unlike setFixedSize, SDL's EGL format selection cannot discard
 * this pixel budget by resetting native-buffer geometry to its layout size. */
final class UFGSurface extends SDLSurface {
  private int quality, actualW, actualH, displayW, displayH, fps = 60;
  // Adaptive resolution (2026.21.2): scale of the tier budget, learned from the
  // real FPS of live play but NEVER applied during play: resizing the surface
  // re-allocates its buffers and showed as a black flash. Changes wait for a
  // break (pause, half-time, menus) and persist, so later sessions start right.
  private final android.content.SharedPreferences prefs;
  private float dynamicScale = 1f;
  private double fpsSum;
  private int fpsSamples;
  private long gameplaySince;
  private boolean autoThirty;
  private View parent;
  private final View.OnLayoutChangeListener parentLayout = (v, l, t, r, b, ol, ot, or, ob) -> {
    int width = r - l, height = b - t;
    if (width > 0 && height > 0 && (displayW != width || displayH != height)) {
      displayW = width;
      displayH = height;
      requestLayout();
    }
  };
  UFGSurface(Context context) {
    super(context);
    prefs = context.getSharedPreferences("ufg_mobile", 0);
    quality = Math.max(0, Math.min(2, prefs.getInt("quality", 1)));
    fps = prefs.getInt("fps", 60) == 30 ? 30 : 60;
    dynamicScale = savedScale(quality);
    setPivotX(0);
    setPivotY(0);
  }
  @Override
  protected void onMeasure(int widthSpec, int heightSpec) {
    // RelativeLayout measures children twice; its second pass can contain
    // the already reduced width. Keep the parent viewport as the source.
    if (displayW == 0 || displayH == 0) {
      displayW = MeasureSpec.getSize(widthSpec);
      displayH = MeasureSpec.getSize(heightSpec);
    }
    if (displayW <= 0 || displayH <= 0) {
      super.onMeasure(widthSpec, heightSpec);
      return;
    }
    int[] size = UFGRenderBudget.calculate(displayW, displayH, quality, dynamicScale);
    super.onMeasure(MeasureSpec.makeMeasureSpec(size[0], MeasureSpec.EXACTLY),
        MeasureSpec.makeMeasureSpec(size[1], MeasureSpec.EXACTLY));
    setScaleX(displayW / (float) size[0]);
    setScaleY(displayH / (float) size[1]);
    if (actualW != size[0] || actualH != size[1]) {
      actualW = size[0];
      actualH = size[1];
      Log.i("UFGRenderBudget",
          "3D buffer " + actualW + "x" + actualH + " vs display " + displayW + "x" + displayH
              + " tier=" + quality);
    }
  }
  @Override
  protected void onAttachedToWindow() {
    super.onAttachedToWindow();
    if (getParent() instanceof View) {
      parent = (View) getParent();
      parent.addOnLayoutChangeListener(parentLayout);
    }
  }
  @Override
  protected void onDetachedFromWindow() {
    if (parent != null) {
      parent.removeOnLayoutChangeListener(parentLayout);
      parent = null;
    }
    super.onDetachedFromWindow();
  }
  void setQuality(int value) {
    value = Math.max(0, Math.min(UFGFilmMode.DISPLAY, value));  // 3: the trailer on high
    if (quality != value) {
      quality = value;
      dynamicScale = savedScale(quality);
      fpsSum = 0;
      fpsSamples = 0;
      requestLayout();
    }
  }
  private float savedScale(int tier) {
    return Math.max(.75f, Math.min(1f, prefs.getFloat("render_scale_" + tier, 1f)));
  }
  /** Called once per second with the measured 3D frame rate. */
  void adaptResolution(float measuredFps, boolean gameplay) {
    final long now = android.os.SystemClock.uptimeMillis();
    if (gameplay) {
      if (gameplaySince == 0)
        gameplaySince = now;
      // Skip the first 25 s (intro presentation / kick-off) of every stretch.
      if (now - gameplaySince > 25000) {
        fpsSum += measuredFps;
        fpsSamples++;
      }
      return;
    }
    gameplaySince = 0;
    if (fpsSamples < 20)
      return; // not enough live play measured yet
    final float target = fps == 30 ? 30f : 60f;
    final float average = (float) (fpsSum / fpsSamples);
    fpsSum = 0;
    fpsSamples = 0;
    float next = dynamicScale;
    if (average < target * .90f) // GPU time ~ pixels: scale by sqrt of the shortfall
      next = Math.max(.75f, dynamicScale * (float) Math.sqrt(average / target) * .97f);  // 2027: never below 75% (blurry)
    else if (average >= target * .98f && dynamicScale < 1f)
      next = Math.min(1f, dynamicScale + .08f);
    final android.content.SharedPreferences.Editor edit = prefs.edit();
    // Still far from 60 at the floor: a steady 30 reads smoother than an
    // uneven 40-50. Done once per install; the player can pick 60 again.
    if (fps == 60 && average < 52f && next <= .621f && !prefs.getBoolean("auto_fps_checked", false)) {
      autoThirty = true;
      fps = 30;
      next = 1f;
      edit.putInt("fps", 30).putBoolean("auto_fps_checked", true);
      UFGActivity.nativeGraphics(30, quality);
      applyFrameRate();
    }
    edit.putFloat("render_scale_" + quality, next).apply();
    Log.i("UFGRenderBudget", "break: avg " + average + " fps -> scale " + next
        + (autoThirty ? " (auto 30)" : ""));
    if (Math.abs(next - dynamicScale) > .005f) {
      dynamicScale = next;
      requestLayout(); // only between play stretches
    }
  }
  String resolutionInfo() {
    return actualW + "x" + actualH + " (" + Math.round(dynamicScale * 100) + "%"
        + (autoThirty ? ", auto 30 fps" : "") + ")";
  }
  void setContentFps(int value) {
    fps = value == 30 ? 30 : 60;
    applyFrameRate();
  }
  @Override
  public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
    super.surfaceChanged(holder, format, width, height);
    applyFrameRate();
  }
  private void applyFrameRate() {
    if (android.os.Build.VERSION.SDK_INT >= 30) {
      Surface surface = getHolder().getSurface();
      if (surface != null && surface.isValid())
        try {
          // A 60-fps game on a 120-Hz panel otherwise alternates 8/25-ms
          // presentation intervals despite an average near 60 fps.
          surface.setFrameRate(fps, Surface.FRAME_RATE_COMPATIBILITY_FIXED_SOURCE);
        } catch (IllegalStateException ignored) {
        }
    }
  }
}
