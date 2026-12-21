// UFG_MODIFIED_NOTICE: 2027.23 full screen on every phone shape (notch, punch hole, 18:9-22:9).
package org.libsdl.app;
import android.app.Activity;
import android.os.Build;
import android.view.DisplayCutout;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
/**
 * One place for the game windows' screen mode: the picture goes under the camera notch / punch
 * hole (the old code changed a copy of the window attributes without setAttributes(), so phones
 * with a cutout kept a black bar on that side), the system bars hide (a swipe shows them for a
 * moment), and the UI keeps its buttons out of the cutout through {@link #safe}.
 */
final class UFGScreen {
  private UFGScreen() {}
  static void cutout(Window window) {
    if (window == null || Build.VERSION.SDK_INT < 28)
      return;
    WindowManager.LayoutParams attributes = window.getAttributes();
    int mode = Build.VERSION.SDK_INT >= 30
        ? WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
        : WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
    if (attributes.layoutInDisplayCutoutMode != mode) {
      attributes.layoutInDisplayCutoutMode = mode;
      window.setAttributes(attributes);
    }
  }
  /**
   * 2027.39.1: never lets the screen mode crash a window. On Android 13 (Xiaomi/MIUI, owner's
   * report) {@code PhoneWindow.getInsetsController()} before the decor view exists threw a
   * NullPointerException in onCreate of the transfer-market stage - "the game closes as soon as
   * I buy a player". The decor view is now created first, and any failure leaves the window as
   * it is (it is made full screen again on the next focus change).
   */
  static void immersive(Activity activity) {
    try {
      apply(activity);
    } catch (RuntimeException e) {
      android.util.Log.w("UFGScreen", "immersive mode not applied", e);
    }
  }
  @SuppressWarnings("deprecation")
  private static void apply(Activity activity) {
    Window window = activity.getWindow();
    if (window == null)
      return;
    if (window.getDecorView() == null)  // installs the decor view before the insets controller
      return;
    cutout(window);
    window.addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
    if (Build.VERSION.SDK_INT >= 30) {
      window.setDecorFitsSystemWindows(false);
      WindowInsetsController controller = window.getInsetsController();
      if (controller != null) {
        controller.hide(WindowInsets.Type.systemBars());
        controller.setSystemBarsBehavior(
            WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
      }
    } else {
      window.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN
          | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
          | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
          | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }
  }
  /** Left, top, right, bottom margins for touch UI: the visible system bars and the cutout. */
  @SuppressWarnings("deprecation")
  static int[] safe(WindowInsets insets) {
    int[] m = {insets.getSystemWindowInsetLeft(), insets.getSystemWindowInsetTop(),
        insets.getSystemWindowInsetRight(), insets.getSystemWindowInsetBottom()};
    if (Build.VERSION.SDK_INT >= 28) {
      DisplayCutout cut = insets.getDisplayCutout();
      if (cut != null) {
        m[0] = Math.max(m[0], cut.getSafeInsetLeft());
        m[1] = Math.max(m[1], cut.getSafeInsetTop());
        m[2] = Math.max(m[2], cut.getSafeInsetRight());
        m[3] = Math.max(m[3], cut.getSafeInsetBottom());
      }
    }
    return m;
  }
}
