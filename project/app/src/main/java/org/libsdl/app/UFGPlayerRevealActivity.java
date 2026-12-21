// UFG_MODIFIED_NOTICE: 20.14 isolated stage pauses the SDL host; one character renders at full resolution.
package org.libsdl.app;
import android.app.Activity;
import android.os.Bundle;
import android.os.SystemClock;
import android.graphics.Canvas;
import android.view.*;
import android.widget.FrameLayout;
import java.io.*;
import java.util.concurrent.*;
public final class UFGPlayerRevealActivity extends Activity {
  private UFGRevealView stage;
  private Overlay overlay;
  private boolean resumed, complete;
  private final UFGMobileScene scene = new UFGMobileScene();
  private final UFGMobileModel model = new UFGMobileModel();
  private final ExecutorService loader = Executors.newSingleThreadExecutor();
  static Bundle bundle(UFGMobileModel.PlayerCard p) {
    Bundle b = new Bundle();
    b.putInt("id", p.id);
    b.putBoolean("owned", p.owned);
    b.putInt("rating", p.rating);
    b.putString("name", p.name);
    b.putString("role", p.role);
    b.putString("avatar", p.avatar);
    b.putString("source", p.sourceID);
    b.putString("model", p.model);
    b.putString("club", p.clubCode);
    b.putString("clubName", p.clubName);
    b.putString("clubLogo", p.clubLogo);
    return b;
  }
  static UFGMobileModel.PlayerCard player(Bundle b) {
    UFGMobileModel.PlayerCard p = new UFGMobileModel.PlayerCard();
    p.id = b.getInt("id");
    p.rating = b.getInt("rating");
    p.name = b.getString("name", "");
    p.role = b.getString("role", "");
    p.avatar = b.getString("avatar", "");
    p.sourceID = b.getString("source", "");
    p.model = b.getString("model", "");
    p.clubCode = b.getString("club", "");
    p.clubName = b.getString("clubName", "");
    p.clubLogo = b.getString("clubLogo", "");
    return p;
  }
  private boolean testMode() {
    return getPackageName().equals("com.gameplayfootball.game.test")
        && (getApplicationInfo().flags & android.content.pm.ApplicationInfo.FLAG_DEBUGGABLE) != 0;
  }
  @Override
  protected void onCreate(Bundle saved) {
    super.onCreate(saved);
    getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    FrameLayout layout = new FrameLayout(this);
    layout.setBackgroundColor(0xff000000);
    setContentView(layout);
    // 2027.39.1: after setContentView - the window has its decor view (MIUI crash, Android 13).
    UFGScreen.immersive(this);
    stage = new UFGRevealView(this);
    layout.addView(stage, new FrameLayout.LayoutParams(-1, -1));
    overlay = new Overlay();
    layout.addView(overlay, new FrameLayout.LayoutParams(-1, -1));
    Bundle data = getIntent().getBundleExtra("player");
    if (data != null) {
      try {
        show(player(data));
      } catch (Throwable e) {  // 2027.39
        android.util.Log.e("UFGReveal", "Stage start", e);
        setResult(RESULT_CANCELED);
        finish();
      }
    }
    else if (testMode()) {
      final String source = getIntent().getStringExtra("ufg_test_player");
      loader.execute(() -> {
        try {
          UFGMobileModel.PlayerCard p = loadTestPlayer(source == null ? "CUSTOM_FARRUKH" : source);
          runOnUiThread(() -> {
            if (!isFinishing())
              show(p);
          });
        } catch (Exception e) {
          android.util.Log.e("UFGReveal", "Test card load", e);
          runOnUiThread(this::finish);
        }
      });
    } else
      finish();
  }
  private UFGMobileModel.PlayerCard loadTestPlayer(String source) throws IOException {
    UFGMobileModel.PlayerCard p = null;
    try (BufferedReader in = new BufferedReader(
             new InputStreamReader(getAssets().open("media/donor/players.tsv"), "UTF-8"))) {
      String row;
      while ((row = in.readLine()) != null) {
        String[] t = row.split("\t", -1);
        if (!t[0].equals(source))
          continue;
        p = new UFGMobileModel.PlayerCard();
        p.sourceID = t[0];
        p.name = t[1];
        p.role = t[3];
        p.rating = Integer.parseInt(t[4]);
        p.model = t[15];
        p.avatar = t[16];
        p.clubCode = t[17];
        break;
      }
    }
    if (p == null)
      throw new IOException("Unknown test identity");
    try (BufferedReader in = new BufferedReader(
             new InputStreamReader(getAssets().open("media/donor/clubs.tsv"), "UTF-8"))) {
      String row;
      while ((row = in.readLine()) != null) {
        String[] t = row.split("\t", -1);
        if (t[0].equals(p.clubCode)) {
          p.clubName = t[3];
          p.clubLogo = "databases/default/" + t[7];
          break;
        }
      }
    }
    return p;
  }
  private void show(UFGMobileModel.PlayerCard p) {
    scene.revealPlayer = p;
    overlay.invalidate();
    stage.begin(p, new UFGRevealView.Listener() {
      public void ready(UFGRevealTimeline timeline) {
        if (testMode() && getIntent().hasExtra("ufg_test_seek"))
          timeline.inspectFrame(getIntent().getIntExtra("ufg_test_seek", 0));
        scene.revealTimeline = timeline;
        android.util.Log.i(
            "UFGReveal", "ready model=" + p.model + " duration=" + timeline.clipDuration);
        overlay.postInvalidateOnAnimation();
      }
      public void failed() {
        setResult(RESULT_CANCELED);
        complete = true;
        finish();
      }
    });
  }
  private final class Overlay extends View {
    private final UFGCanvasSurface surface;
    Overlay() {
      super(UFGPlayerRevealActivity.this);
      surface = new UFGCanvasSurface(getAssets(), this::postInvalidateOnAnimation);
      setLayerType(View.LAYER_TYPE_HARDWARE, null);
    }
    @Override
    protected void onDraw(Canvas canvas) {
      if (scene.revealPlayer == null) {
        canvas.drawColor(0xff000000);
        return;
      }
      scene.timeMs = SystemClock.uptimeMillis();
      float scale = Math.min(getWidth() / 1080f, getHeight() / 600f);
      if (scale <= 0)
        return;
      canvas.save();
      canvas.scale(scale, scale);
      surface.c = canvas;
      try {
        scene.render(surface, model, getWidth() / scale, getHeight() / scale);
      } catch (Throwable e) {  // 2027.39: a card/overlay error closes the stage, not the game
        android.util.Log.e("UFGReveal", "Stage overlay", e);
        canvas.restore();
        if (!complete) {
          complete = true;
          setResult(RESULT_CANCELED);
          stage.finish();
          finish();
        }
        return;
      }
      canvas.restore();
      if (scene.revealTimeline != null && scene.revealTimeline.done(scene.timeMs)) {
        if (!complete) {
          complete = true;
          setResult(RESULT_OK);
          android.util.Log.i("UFGReveal", "complete model=" + scene.revealPlayer.model);
          stage.finish();
          if (!testMode() || !getIntent().getBooleanExtra("ufg_test_hold", false))
            finish();
        }
        return;
      }
      if (resumed)
        postInvalidateOnAnimation();
    }
    @Override
    public boolean onTouchEvent(MotionEvent event) {
      return true;
    }
    void close() {
      surface.close();
    }
  }
  @Override
  protected void onPause() {
    resumed = false;
    if (stage != null)
      stage.suspend();
    super.onPause();
  }
  @Override
  protected void onResume() {
    super.onResume();
    resumed = true;
    if (stage != null)
      stage.resumeStage();
    if (overlay != null)
      overlay.postInvalidateOnAnimation();
  }
  @Override public void onBackPressed() { /* The requested cinematic has no skip action. */ }
  @Override
  public void finish() {
    super.finish();
    overridePendingTransition(android.R.anim.fade_in, android.R.anim.fade_out);
  }
  @Override
  protected void onDestroy() {
    if (stage != null)
      stage.close();
    if (overlay != null)
      overlay.close();
    loader.shutdownNow();
    super.onDestroy();
  }
}
