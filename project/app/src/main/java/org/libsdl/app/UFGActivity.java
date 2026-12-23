// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Bundle;
import android.widget.TextView;
import android.view.KeyEvent;
import android.view.ViewGroup;
import android.view.WindowManager;

public final class UFGActivity extends SDLActivity {
  private UFGControls controls;
  private UFGStartupOverlay startup;
  private TextView perfOverlay;
  private int lastFrameCount = -1;
  private long lastFrameSample;
  // Once a second during play: measured FPS drives UFGSurface adaptive resolution.
  private final Runnable fpsSample = new Runnable() {
    @Override
    public void run() {
      try {
        long now = android.os.SystemClock.uptimeMillis();
        int frames = nativeFrameCount();
        if (lastFrameCount >= 0 && now > lastFrameSample && mSurface instanceof UFGSurface)
          ((UFGSurface) mSurface).adaptResolution(
              (frames - lastFrameCount) * 1000f / (now - lastFrameSample), nativeGameplay());
        lastFrameCount = frames;
        lastFrameSample = now;
      } catch (UnsatisfiedLinkError ignored) {
        return;
      }
      perfOverlay.postDelayed(this, 1000);
    }
  };
  private final Runnable perfRefresh = new Runnable() {
    @Override
    public void run() {
      String text = "";
      try {
        text = nativePerfOverlay();
      } catch (UnsatisfiedLinkError ignored) {
        return; // native library not loaded
      }
      perfOverlay.setVisibility(text.isEmpty() ? android.view.View.GONE : android.view.View.VISIBLE);
      if (!text.isEmpty() && mSurface instanceof UFGSurface)
        text = text + " | 3D " + ((UFGSurface) mSurface).resolutionInfo();
      perfOverlay.setText(text);
      perfOverlay.bringToFront();
      perfOverlay.postDelayed(this, 500);
    }
  };
  private UFGMobileView mobile;
  private UFGMenuMusic menuMusic;
  private UFGTrailerMusic trailerMusic;
  private Runnable revealDone;
  boolean revealBusy() {
    return revealDone != null;
  }
  void revealPlayer(UFGMobileModel.PlayerCard player, Runnable completion) {
    if (revealDone != null)
      return;
    revealDone = completion;
    android.content.Intent intent = new android.content.Intent(this, UFGPlayerRevealActivity.class);
    intent.putExtra("player", UFGPlayerRevealActivity.bundle(player));
    try {
      startActivityForResult(intent, 2014);
      overridePendingTransition(android.R.anim.fade_in, android.R.anim.fade_out);
    } catch (Exception e) {
      android.util.Log.e("UFGReveal", "Stage launch", e);
      Runnable done = revealDone;
      revealDone = null;
      if (done != null)
        done.run();
    }
  }
  void trainPlayer(UFGMobileModel.PlayerCard player, Runnable completion) {
    if (revealDone != null || !player.owned)
      return;
    revealDone = completion;
    android.content.Intent intent = new android.content.Intent(this, UFGTrainingActivity.class);
    intent.putExtra("player", UFGPlayerRevealActivity.bundle(player));
    try {
      startActivityForResult(intent, 2015);
      overridePendingTransition(android.R.anim.fade_in, android.R.anim.fade_out);
    } catch (Exception e) {
      android.util.Log.e("UFGTraining", "Practice launch", e);
      Runnable done = revealDone;
      revealDone = null;
      if (done != null)
        done.run();
    }
  }
  void finishReveal() {
    revealDone = null;
  }
  @Override
  protected void onActivityResult(int request, int result, android.content.Intent data) {
    super.onActivityResult(request, result, data);
    if (request == UFGSaveBackup.SAVE || request == UFGSaveBackup.OPEN)
      UFGSaveBackup.result(this, request, result, data);
    if (request == FILM_REQUEST)
      filmClosed(result);
    if (request == 2014 || request == 2015) {
      Runnable done = revealDone;
      revealDone = null;
      if (done != null)
        done.run();
    }
  }
  UFGRoomController room;
  boolean startupFinished() {
    return startup != null && startup.stage() == UFGIntroState.DONE;
  }
  void menuMusicState(boolean menu, float volume) {
    if (menuMusic != null) {
      menuMusic.loaded();
      menuMusic.update(menu, volume, startupFinished());
    }
  }
  void trailerMusicState(boolean shown, boolean runs, float filmMs, float volume) {
    if (trailerMusic != null)
      trailerMusic.update(shown, runs, filmMs, volume, android.os.SystemClock.uptimeMillis());
  }
  static final int STORAGE_REQUEST = 2757, FILM_REQUEST = 2016;
  @Override
  public void onRequestPermissionsResult(int request, String[] permissions, int[] results) {
    if (request == STORAGE_REQUEST) {
      if (mobile != null)
        mobile.saveTrailer(false);
      return;
    }
    super.onRequestPermissionsResult(request, permissions, results);
  }
  private boolean filmOpen;
  /** 2027.57.1: the trailer is a finished film; the game stands still behind its window. */
  void watchFilm() {
    if (filmOpen)
      return;
    filmOpen = true;
    try {
      startActivityForResult(new android.content.Intent(this, UFGFilmActivity.class), FILM_REQUEST);
      overridePendingTransition(android.R.anim.fade_in, android.R.anim.fade_out);
    } catch (RuntimeException e) {
      android.util.Log.e("UFGFilm", "the player did not open", e);
      filmClosed(UFGFilmActivity.FAILED);
    }
  }
  private void filmClosed(int result) {
    filmOpen = false;
    if (result == UFGFilmActivity.FAILED && mobile != null)
      mobile.liveTrailer();
  }
  void menuMusicLoading() {
    if (menuMusic != null)
      menuMusic.loading();
  }
  static native boolean nativeGameplay();
  static native void nativeGraphics(int fps, int quality);
  static native float nativeShotPower();
  static native int nativeControlState();
  static native void nativePlayerMarker(float[] output);
  // 2027.11 minimap: [count, ballX, ballY, then x, y, kind] in pitch metres.
  static native void nativeRadar(float[] output);
  static native void nativeSnapshot(
      float x, float y, int mask, boolean gameplay, float actionCharge);
  static native void nativeControlCanvas(float[] vertices, int count, String[] labels,
      float[] texts, int textCount, float width, float height);
  static native void nativeBack(boolean down);
  static native byte[] nativeRoomRoster();
  static native byte[] nativeRoomPoll();
  static native int nativeRoomFlags();
  static native void nativeRoomBegin(int role);
  static native void nativeRoomReceive(int type, byte[] payload);
  static native void nativeRoomEvent(int type, byte[] payload, String text);
  static native String nativeUiState();
  static native String nativePerfOverlay();
  static native int nativeFrameCount();
  static native void nativeUiCommand(int epoch, String id, String value);
  static native int nativeSetPieceAimKind();
  static native String nativeTrainingState();  // 2027.47: UFGTrainingOverlay
  static native String nativeTrainingRoster();
  static native void nativeCrashFile(String path);  // 2027.27: project/jni/mobile_crash.cpp
  void command(String id, String value) {
    if (mobile != null)
      mobile.command(id, value);
  }
  // 2027.47: the training overlay switched the control set (swipe-only / no minimap).
  void trainingControlsChanged() {
    if (controls != null)
      controls.redrawCanvas();
  }
  boolean menuReady() {
    return mobile != null && mobile.ready();
  }
  void updateSurfaceQuality(int quality, int fps) {
    if (mSurface instanceof UFGSurface) {
      ((UFGSurface) mSurface).setQuality(quality);
      ((UFGSurface) mSurface).setContentFps(fps);
    }
  }
  private boolean phoneTest() {
    return "com.gameplayfootball.game.test".equals(getPackageName())
        && (getApplicationInfo().flags & android.content.pm.ApplicationInfo.FLAG_DEBUGGABLE) != 0;
  }
  @Override
  protected SDLSurface createSDLSurface(android.content.Context context) {
    // Disable intrusive GPU timing for production-equivalent presentation benchmarks.
    // This extra is accepted only by the isolated debuggable test package.
    if (phoneTest() && getIntent().getBooleanExtra("ufg_test_metrics", true))
      nativeSetenv("UFG_METRICS", "1");
    if (phoneTest() && getIntent().getBooleanExtra("ufg_test_profile", false))
      nativeSetenv("UFG_PROFILE_MATERIAL", "1");
    return new UFGSurface(context);
  }
  @Override
  protected void onCreate(Bundle state) {
    UFGSaveBackup.restore(this);  // 2027.55: before the native side opens the saves
    super.onCreate(state);
    if (mLayout == null || mBrokenLibraries)
      return;
    if (phoneTest() && android.os.Build.VERSION.SDK_INT >= 27) {
      setShowWhenLocked(true);
      setTurnScreenOn(true);
    }
    // 2027.27: crash reports (Java and native), offered on the next start.
    UFGCrashReport.install(this);
    try {
      nativeCrashFile(new java.io.File(getFilesDir(), UFGCrashReport.NATIVE).getAbsolutePath());
    } catch (Throwable ignored) {
      // an old native library without the export: run without the native report
    }
    getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    UFGScreen.immersive(this);  // 2027.23: under the notch / punch hole on every phone
    menuMusic = new UFGMenuMusic(this);
    trailerMusic = new UFGTrailerMusic(this);
    room = new UFGRoomController(this);
    controls = new UFGControls(this);
    mobile = new UFGMobileView(this, controls);
    mLayout.addView(mobile, new ViewGroup.LayoutParams(-1, -1));
    mLayout.addView(controls, new ViewGroup.LayoutParams(-1, -1));
    controls.bringToFront();
    mLayout.addView(new UFGSwipeShotOverlay(this), new ViewGroup.LayoutParams(-1, -1));
    // 2027.47: training drills HUD (taker list, free-kick spot, fades) above the swipe layer.
    mLayout.addView(new UFGTrainingOverlay(this), new ViewGroup.LayoutParams(-1, -1));
    startup = new UFGStartupOverlay(this);
    mLayout.addView(startup, new ViewGroup.LayoutParams(-1, -1));
    // Diagnostic builds print frame timings here; normal builds return "" and it stays hidden.
    perfOverlay = new TextView(this);
    perfOverlay.setTextColor(Color.WHITE);
    perfOverlay.setBackgroundColor(0xB0000000);
    perfOverlay.setTypeface(Typeface.MONOSPACE);
    perfOverlay.setTextSize(9);
    perfOverlay.setPadding(12, 6, 12, 6);
    perfOverlay.setVisibility(android.view.View.GONE);
    android.widget.RelativeLayout.LayoutParams perfParams =
        new android.widget.RelativeLayout.LayoutParams(-2, -2);
    perfParams.addRule(android.widget.RelativeLayout.CENTER_HORIZONTAL);
    perfParams.addRule(android.widget.RelativeLayout.ALIGN_PARENT_TOP);
    mLayout.addView(perfOverlay, perfParams);
    perfOverlay.postDelayed(perfRefresh, 2000);
    perfOverlay.postDelayed(fpsSample, 3000);
    perfOverlay.postDelayed(() -> UFGCrashReport.offer(this), 2500);
    perfOverlay.postDelayed(() -> UFGSaveBackup.announce(this), 2500);
  }
  @Override
  protected void onNewIntent(android.content.Intent intent) {
    super.onNewIntent(intent);
    // Only the separately installed debug test app accepts test commands.
    if (!phoneTest() || mobile == null)
      return;
    String action = intent.getStringExtra("ufg_test_action");
    if (action == null)
      return;
    String json = nativeUiState();
    if (action.equals("snapshot") && json.length() > 3000) {
      int count = (json.length() + 999) / 1000;
      for (int i = 0; i < count; i++)
        android.util.Log.i("UFGTest",
            "snapshot part=" + i + "/" + count + " "
                + json.substring(i * 1000, Math.min(json.length(), (i + 1) * 1000)));
      return;
    }
    android.util.Log.i("UFGTest", action + " state=" + json);
    if (action.equals("snapshot"))
      return;
    if (action.equals("reveal_player")) {
      mobile.testReveal(intent.getStringExtra("ufg_test_value"));
      return;
    }
    if (action.equals("test_graphics")) {
      mobile.testGraphics(
          intent.getIntExtra("ufg_test_fps", 60), intent.getIntExtra("ufg_test_quality", 2));
      return;
    }
    if (action.equals("dismiss_intro")) {
      if (startup != null)
        startup.finish();
      return;
    }
    if (action.equals("intro_tap")) {
      if (startup != null)
        startup.postDelayed(startup::performClick, 250);
      return;
    }
    if (action.equals("intro_state")) {
      android.util.Log.i("UFGIntro", "stage=" + (startup == null ? -1 : startup.stage()));
      return;
    }
    if (action.equals("tap")) {
      final String id = intent.getStringExtra("ufg_test_value");
      mobile.postDelayed(() -> mobile.testActivate(id), 250);
      return;
    }
    if (action.equals("lineup_drag")) {
      String ids = intent.getStringExtra("ufg_test_value");
      mobile.postDelayed(() -> mobile.testLineupDrag(ids), 250);
      return;
    }
    if (action.startsWith("gesture_")) {
      String name = action.substring(8);
      int control = -1;
      if (name.equals("dribble")) {
        controls.postDelayed(controls::testDribble, 250);
        return;
      }
      if (name.equals("dualpass")) {
        controls.postDelayed(() -> controls.testMultitouch(0), 250);
        return;
      }
      if (name.equals("dualshot")) {
        controls.postDelayed(() -> controls.testMultitouch(1), 250);
        return;
      }
      if (name.equals("dualthrough")) {
        controls.postDelayed(() -> controls.testMultitouch(2, 150), 250);
        return;
      }
      if (name.equals("dualthroughhold")) {
        controls.postDelayed(() -> controls.testMultitouch(2, 650), 250);
        return;
      }
      if (name.equals("dualthroughleft")) {
        controls.postDelayed(() -> controls.testMultitouch(2, 150, -.8f), 250);
        return;
      }
      if (name.equals("dualthroughholdleft")) {
        controls.postDelayed(() -> controls.testMultitouch(2, 650, -.8f), 250);
        return;
      }
      if (name.contains("_")) {
        String[] parts = name.split("_", 2);
        int slot = parts[0].equals("pass") ? 0
            : parts[0].equals("shot")      ? 1
            : parts[0].equals("through")   ? 2
            : parts[0].equals("press")     ? 3
                                           : -1;
        int direction = parts[1].equals("left") ? 0
            : parts[1].equals("right")          ? 1
            : parts[1].equals("up")             ? 2
            : parts[1].equals("down")           ? 3
                                                : -1;
        if (slot >= 0 && direction >= 0)
          controls.postDelayed(() -> controls.testDirectional(slot, direction), 250);
        return;
      }
      if (name.equals("dual")) {
        controls.postDelayed(controls::testMultitouch, 250);
        return;
      }
      switch (name) {
        case "pass":
        case "loft":
          control = UFGGestureState.PASS;
          break;
        case "shot":
          control = UFGGestureState.SHOT;
          break;
        case "clear":
          control = UFGGestureState.CLEAR;
          break;
        case "through":
          control = UFGGestureState.THROUGH;
          break;
        case "sprint":
          control = UFGGestureState.SPRINT;
          break;
        case "press":
          control = UFGGestureState.DASH_PRESS;
          break;
        case "matchup":
          control = UFGGestureState.MATCHUP;
          break;
        case "slide":
          control = UFGGestureState.SHOT;
          break;
        case "switch":
          control = UFGGestureState.SWITCH;
          break;
        case "move":
        case "retreat":
          control = UFGGestureState.STICK;
          break;
      }
      final int selected = control;
      controls.postDelayed(
          () -> controls.testGesture(selected, name.equals("loft"), name.equals("retreat")), 250);
      return;
    }
    if (action.equals("quick") || action.equals("start") || action.equals("pause")
        || action.equals("presentation_skip") || action.equals("broadcast_skip")
        || action.equals("test_finish") || action.equals("test_goal")
        || action.equals("market_starter") || action.equals("lineup_swap") || action.equals("back")
        || action.equals("button_resume")) {
      String value = intent.getStringExtra("ufg_test_value");
      command(action, value == null ? "" : value);
    }
  }
  @Override
  protected void onPause() {
    if (menuMusic != null)
      menuMusic.foreground(false);
    if (trailerMusic != null)
      trailerMusic.foreground(false);
    if (startup != null)
      startup.suspend();
    if (mobile != null)
      mobile.suspend();
    if (controls != null)
      controls.suspend();
    super.onPause();
    UFGSaveBackup.automatic(this);
  }
  @Override
  protected void onResume() {
    super.onResume();
    if (menuMusic != null)
      menuMusic.foreground(true);
    if (trailerMusic != null)
      trailerMusic.foreground(true);
    if (controls != null)
      controls.resumeControls();
    if (mobile != null)
      mobile.resume();
    if (startup != null)
      startup.resume();
  }
  @Override
  protected void onDestroy() {
    if (room != null)
      room.close();
    if (menuMusic != null)
      menuMusic.close();
    if (trailerMusic != null)
      trailerMusic.release();
    super.onDestroy();
  }
  @Override
  public void onWindowFocusChanged(boolean focused) {
    if (!focused && controls != null)
      controls.releaseAll();
    super.onWindowFocusChanged(focused);
    if (focused)
      UFGScreen.immersive(this);  // bars shown by a swipe or a dialog hide again
  }
  @Override
  public void onBackPressed() {
    if (mobile != null)
      mobile.back();
    else
      super.onBackPressed();
  }
  @Override
  public boolean dispatchKeyEvent(KeyEvent event) {
    if (mobile != null && event.getKeyCode() == KeyEvent.KEYCODE_BACK) {
      if (event.getAction() == KeyEvent.ACTION_UP)
        mobile.back();
      return true;
    }
    return super.dispatchKeyEvent(event);
  }
}
