// UFG_MODIFIED_NOTICE: 20.14 purchased-player solo practice; separate activity pauses the match host.
package org.libsdl.app;
import android.app.Activity;
import android.os.Bundle;
import android.os.SystemClock;
import android.graphics.*;
import android.view.*;
import android.widget.FrameLayout;
public final class UFGTrainingActivity extends Activity {
  private final UFGTrainingState state = new UFGTrainingState();
  private UFGRevealView pitch;
  private Controls controls;
  private boolean resumed, ready, ending;
  private boolean testMode() {
    return getPackageName().equals("com.gameplayfootball.game.test")
        && (getApplicationInfo().flags & android.content.pm.ApplicationInfo.FLAG_DEBUGGABLE) != 0;
  }
  @Override
  protected void onNewIntent(android.content.Intent intent) {
    super.onNewIntent(intent);
    if (!testMode() || controls == null || !ready)
      return;
    String action = intent.getStringExtra("ufg_training_test");
    if ("snapshot".equals(action))
      snapshot();
    if ("hold".equals(action))
      testHold();
  }
  private void snapshot() {
    android.util.Log.i("UFGTraining",
        "snapshot x=" + state.x + " z=" + state.z + " speed=" + state.speed
            + " ballX=" + state.ballX + " ballZ=" + state.ballZ + " ballY=" + state.ballY
            + " joy=" + controls.joy + " sprint=" + state.sprint + " input=" + state.inputX + ","
            + state.inputY);
  }
  private void testMotion(int action, int actionIndex, int[] ids, float[] xy) {
    MotionEvent.PointerProperties[] properties = new MotionEvent.PointerProperties[ids.length];
    MotionEvent.PointerCoords[] coords = new MotionEvent.PointerCoords[ids.length];
    for (int i = 0; i < ids.length; i++) {
      properties[i] = new MotionEvent.PointerProperties();
      properties[i].id = ids[i];
      properties[i].toolType = MotionEvent.TOOL_TYPE_FINGER;
      coords[i] = new MotionEvent.PointerCoords();
      coords[i].x = xy[i * 2] * controls.scale;
      coords[i].y = xy[i * 2 + 1] * controls.scale;
      coords[i].pressure = 1;
      coords[i].size = 1;
    }
    long now = SystemClock.uptimeMillis();
    MotionEvent e = MotionEvent.obtain(now, now,
        action | (actionIndex << MotionEvent.ACTION_POINTER_INDEX_SHIFT), ids.length, properties,
        coords, 0, 0, 1, 1, 0, 0, android.view.InputDevice.SOURCE_TOUCHSCREEN, 0);
    controls.onTouchEvent(e);
    e.recycle();
  }
  private void testHold() {
    final float h = controls.h, w = controls.w;
    testMotion(MotionEvent.ACTION_DOWN, 0, new int[] {7}, new float[] {125, h - 178});
    controls.postDelayed(()
                             -> testMotion(MotionEvent.ACTION_POINTER_DOWN, 1, new int[] {7, 9},
                                 new float[] {125, h - 178, w - 220, h - 104}),
        200);
    controls.postDelayed(()
                             -> testMotion(MotionEvent.ACTION_POINTER_UP, 1, new int[] {7, 9},
                                 new float[] {125, h - 178, w - 220, h - 104}),
        1400);
    controls.postDelayed(()
                             -> testMotion(MotionEvent.ACTION_POINTER_DOWN, 1, new int[] {7, 11},
                                 new float[] {125, h - 178, w - 91, h - 126}),
        2100);
    controls.postDelayed(()
                             -> testMotion(MotionEvent.ACTION_POINTER_UP, 1, new int[] {7, 11},
                                 new float[] {125, h - 178, w - 91, h - 126}),
        2900);
    controls.postDelayed(() -> {
      boolean ok = controls.joy == 7 && controls.run < 0 && controls.shot < 0 && state.inputY > .99;
      android.util.Log.i("UFGTraining",
          (ok ? "PASS" : "FAIL")
              + " ten-second real MotionEvent stick survives sprint and shot pointer releases");
      snapshot();
      testMotion(MotionEvent.ACTION_UP, 0, new int[] {7}, new float[] {125, h - 178});
    }, 10000);
  }
  @Override
  protected void onCreate(Bundle saved) {
    super.onCreate(saved);
    getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    Bundle bundle = getIntent().getBundleExtra("player");
    if (bundle == null || !bundle.getBoolean("owned", false)) {
      finish();
      return;
    }
    UFGMobileModel.PlayerCard player = UFGPlayerRevealActivity.player(bundle);
    FrameLayout layout = new FrameLayout(this);
    layout.setBackgroundColor(0xff000000);
    setContentView(layout);
    // 2027.39.1: after setContentView - the window has its decor view (MIUI crash, Android 13).
    UFGScreen.immersive(this);
    pitch = new UFGRevealView(this, state);
    layout.addView(pitch, new FrameLayout.LayoutParams(-1, -1));
    controls = new Controls(player.name);
    layout.addView(controls, new FrameLayout.LayoutParams(-1, -1));
    pitch.begin(player, new UFGRevealView.Listener() {
      public void ready(UFGRevealTimeline unused) {
        ready = true;
        android.util.Log.i("UFGTraining",
            "ready model=" + player.model
                + " players=1 crowd=0 bones=" + pitch.renderer.prepared.asset.bones);
        controls.postInvalidateOnAnimation();
      }
      public void failed() {
        finish();
      }
    });
  }
  private final class Controls extends View {
    final Paint paint = new Paint(3);
    final String name;
    float scale, w, h, stickX, stickY;
    int joy = -1, run = -1, shot = -1;
    long shotDown;
    Controls(String name) {
      super(UFGTrainingActivity.this);
      this.name = name;
      setLayerType(View.LAYER_TYPE_HARDWARE, null);
    }
    void color(int c) {
      paint.setColor(c);
      paint.setStyle(Paint.Style.FILL);
    }
    void text(String label, float x, float y, float size) {
      color(0xffedf7f6);
      paint.setTextSize(size);
      paint.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
      paint.setTextAlign(Paint.Align.CENTER);
      paint.setShadowLayer(2, 0, 1, 0x99000000);
      getCanvas.drawText(label, x, y, paint);
      paint.clearShadowLayer();
    }
    Canvas getCanvas;
    void pill(String label, float x, float y, float width) {
      color(0xa50b1e2a);
      getCanvas.drawRoundRect(x, y, x + width, y + 42, 10, 10, paint);
      text(label, x + width / 2, y + 27, 15);
    }
    @Override
    protected void onDraw(Canvas canvas) {
      scale = Math.min(getWidth() / 1080f, getHeight() / 600f);
      if (scale <= 0)
        return;
      w = getWidth() / scale;
      h = getHeight() / scale;
      getCanvas = canvas;
      canvas.save();
      canvas.scale(scale, scale);
      if (!ready) {
        canvas.drawColor(0xff061322);
        text("ПОДГОТОВКА ПОЛЯ", w / 2, h / 2, 22);
        canvas.restore();
        if (resumed)
          postInvalidateOnAnimation();
        return;
      }
      pill("‹  НАЗАД", 24, 22, 120);
      pill("ВЕРНУТЬ МЯЧ", w - 210, 22, 186);
      pill(name, w / 2 - 150, 22, 300);
      color(0x50081c2b);
      canvas.drawCircle(125, h - 120, 76, paint);
      paint.setStyle(Paint.Style.STROKE);
      paint.setStrokeWidth(2);
      paint.setColor(0x75dbf2ed);
      canvas.drawCircle(125, h - 120, 76, paint);
      color(0xb5c6e9e2);
      canvas.drawCircle(125 + stickX * 58, h - 120 + stickY * 58, 29, paint);
      color(run >= 0 ? 0xb143a58e : 0x800c2636);
      canvas.drawCircle(w - 220, h - 104, 47, paint);
      text("СПРИНТ", w - 220, h - 98, 14);
      color(shot >= 0 ? 0xc34aa98f : 0xa01a4854);
      canvas.drawCircle(w - 91, h - 126, 57, paint);
      text("УДАР", w - 91, h - 120, 18);
      if (shot >= 0) {
        paint.setColor(0xffdcebad);
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(5);
        canvas.drawArc(w - 151, h - 186, w - 31, h - 66, -90,
            360 * Math.min(1, (SystemClock.uptimeMillis() - shotDown) / 900f), false, paint);
        paint.setStyle(Paint.Style.FILL);
      }
      text("ИНДИВИДУАЛЬНАЯ ТРЕНИРОВКА", w / 2, h - 28, 13);
      if (state.time - state.goalAt < 2)
        text("ГОЛ  ·  " + state.goals, w / 2, 105, 25);
      canvas.restore();
      if (resumed)
        postInvalidateOnAnimation();
    }
    private void move(MotionEvent e) {
      int at = e.findPointerIndex(joy);
      if (at < 0) {
        if (joy >= 0) {
          joy = -1;
          stickX = stickY = 0;
          state.input(0, 0);
        }
        return;
      }
      stickX = (e.getX(at) / scale - 125) / 58;
      stickY = (e.getY(at) / scale - (h - 120)) / 58;
      float n = (float) Math.hypot(stickX, stickY);
      if (n > 1) {
        stickX /= n;
        stickY /= n;
      }
      state.input(stickX, -stickY);
    }
    void release() {
      joy = run = shot = -1;
      stickX = stickY = 0;
      state.stop();
    }
    @Override
    public boolean onTouchEvent(MotionEvent e) {
      if (!ready || scale <= 0)
        return true;
      int action = e.getActionMasked(), at = e.getActionIndex(), id = e.getPointerId(at);
      float x = e.getX(at) / scale, y = e.getY(at) / scale;
      if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
        if (y < 75 && x < 160) {
          release();
          finish();
          return true;
        }
        if (y < 75 && x > w - 225) {
          state.reset();
          return true;
        }
        if (Math.hypot(x - (w - 91), y - (h - 126)) < 70 && shot < 0) {
          shot = id;
          shotDown = SystemClock.uptimeMillis();
        } else if (Math.hypot(x - (w - 220), y - (h - 104)) < 62 && run < 0) {
          run = id;
          state.sprint = true;
        } else if (x < w * .45f && y > h * .4f && joy < 0) {
          joy = id;
          move(e);
        }
      } else if (action == MotionEvent.ACTION_MOVE)
        move(e);
      else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP) {
        if (id == joy) {
          joy = -1;
          stickX = stickY = 0;
          state.input(0, 0);
        }
        if (id == run) {
          run = -1;
          state.sprint = false;
        }
        if (id == shot) {
          state.shoot(Math.max(.15f, (SystemClock.uptimeMillis() - shotDown) / 900f));
          shot = -1;
        }
      } else if (action == MotionEvent.ACTION_CANCEL)
        release();
      postInvalidateOnAnimation();
      return true;
    }
  }
  @Override
  protected void onPause() {
    resumed = false;
    if (controls != null)
      controls.release();
    if (pitch != null)
      pitch.suspend();
    super.onPause();
  }
  @Override
  protected void onResume() {
    super.onResume();
    resumed = true;
    if (pitch != null)
      pitch.resumeStage();
    if (controls != null)
      controls.postInvalidateOnAnimation();
  }
  @Override
  protected void onDestroy() {
    if (pitch != null)
      pitch.close();
    super.onDestroy();
  }
  @Override
  public void finish() {
    if (!ending && pitch != null) {
      ending = true;
      pitch.finish();
    }
    super.finish();
    overridePendingTransition(android.R.anim.fade_in, android.R.anim.fade_out);
  }
}
