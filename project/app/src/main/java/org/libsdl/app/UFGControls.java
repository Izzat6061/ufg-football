// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import android.graphics.Canvas;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;

/** Responsive multi-touch Canvas controls, drawn only when a match is ready. */
final class UFGControls extends View {
  private final UFGGameCanvas surface;
  private final UFGGestureState state = new UFGGestureState();
  private final UFGControlLayout layout = new UFGControlLayout();
  private final UFGActivity activity;
  private boolean playing, active = true, defending, clearance;
  private final UFGControlInputState inputState = new UFGControlInputState();
  private int pausePointer = -1;
  private boolean tacticsToast;
  private final float[] radarBuffer = new float[3 + 3 * 26];
  private long radarAt;
  void setRadarColors(int home, int away) {
    UFGControlScene.radarHome = 0xff000000 | home;
    UFGControlScene.radarAway = 0xff000000 | away;
  }
  private boolean pauseHeld;
  private long expiryAt, tackleSeen = -1000, slideSeen = -1000;
  private float left, top, width, height;
  private final UFGControlFrameState canvasState = new UFGControlFrameState();
  private final UFGControlPollState pollState = new UFGControlPollState();
  private String playerName = "";
  void setPlayerName(String value) {
    playerName = value == null ? "" : value;
  }
  UFGControls(UFGActivity activity) {
    super(activity);
    this.activity = activity;
    surface = new UFGGameCanvas(activity.getAssets());
    setWillNotDraw(true);
    setVisibility(GONE);
    setFocusable(false);
    setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
  }
  void setPlaying(boolean value) {
    if (playing == value)
      return;
    releaseAll();
    playing = value;
    UFGControlScene.tacticsShown = value;
    UFGControlScene.radarShown = value;
    UFGControlScene.tacticsOpen = false;
    UFGControlScene.cornerView = 0;
    setVisibility(value ? VISIBLE : GONE);
    inputState.invalidate();
    send();
    removeCallbacks(contextPoll);
    if (value && active)
      post(contextPoll);
  }
  void redrawCanvas() {
    canvasState.invalidate();
    releaseAll();
    send();
  }
  void resumeControls() {
    canvasState.invalidate();
    pollState.invalidate();
    active = true;
    removeCallbacks(contextPoll);
    if (playing)
      post(contextPoll);
  }
  void setDefending(boolean value) {
    if (defending != value) {
      state.changeContext(value, SystemClock.uptimeMillis());
      defending = value;
      send();
    }
  }
  private final Runnable contextPoll = new Runnable() {
    public void run() {
      if (!playing || !active)
        return;
      refreshContext();
      long now = SystemClock.uptimeMillis();
      // A stationary thumb emits no MOVE events. Reconcile held intent with
      // the native mode after a brief gate/reset without rebuilding the HUD.
      if (inputState.due(state, live(), now))
        send();
      // 2027.11 minimap: 10 Hz is smooth enough for dots and keeps the overlay uploads cheap.
      if (now - radarAt >= 100) {
        radarAt = now;
        UFGActivity.nativeRadar(radarBuffer);
        UFGControlScene.radar = radarBuffer;
        canvasState.invalidate();
        publishCanvas();
      }
      boolean toast = UFGControlScene.tacticsAt > 0 && now - UFGControlScene.tacticsAt < 2500;
      if (toast != tacticsToast) {
        tacticsToast = toast;
        canvasState.invalidate();
        publishCanvas();
      }
      if (pollState.update(defending, clearance, state.power(UFGGestureState.SHOT, now),
              state.power(UFGGestureState.CLEAR, now), state.power(UFGGestureState.THROUGH, now)))
        publishCanvas();
      postDelayed(this, 16);
    }
  };
  void refreshContext() {
    if (!playing)
      return;
    int context = UFGActivity.nativeControlState();
    setDefending((context & 2) != 0);
    int view = (context & 8) == 0 ? 0 : (context & 16) != 0 ? 2 : 1;  // 2027.33 corner view
    if (view != UFGControlScene.cornerView) {
      UFGControlScene.cornerView = view;
      canvasState.invalidate();
      publishCanvas();
    }
    // 2027.60: Press lights up while a tap of it reaches the ball (goes out a little later: no flicker).
    long now = SystemClock.uptimeMillis();
    if ((context & 32) != 0)
      tackleSeen = now;
    // The slide button does the same for a slide that reaches the ball and not the man.
    if ((context & 64) != 0)
      slideSeen = now;
    boolean tackle = now - tackleSeen < 140, slide = now - slideSeen < 140;
    if (tackle != UFGControlScene.tackleReady || slide != UFGControlScene.slideReady) {
      UFGControlScene.tackleReady = tackle;
      UFGControlScene.slideReady = slide;
      canvasState.invalidate();
      publishCanvas();
    }
    boolean nextClear = (context & 4) != 0;
    if (clearance != nextClear && !state.pressed(UFGGestureState.SHOT)
        && !state.pressed(UFGGestureState.CLEAR)) {
      clearance = nextClear;
    }
  }
  void suspend() {
    releaseAll();
    active = false;
    removeCallbacks(contextPoll);
  }
  void releaseAll() {
    canvasState.invalidate();
    pollState.invalidate();
    state.clear();
    pausePointer = -1;
    pauseHeld = false;
    removeCallbacks(expire);
    expiryAt = 0;
    inputState.invalidate();
    send();
  }
  private final Runnable expire = new Runnable() {
    public void run() {
      expiryAt = 0;
      long now = SystemClock.uptimeMillis();
      if (state.advance(now)) {
        send();
      }
      scheduleExpiry(now);
    }
  };
  private void scheduleExpiry(long now) {
    long delay = state.nextExpiry(now), next = delay < 0 ? 0 : now + delay;
    if (next == expiryAt)
      return;
    removeCallbacks(expire);
    expiryAt = next;
    if (next != 0)
      postDelayed(expire, delay);
  }
  void testGesture(int action, boolean flick) {
    testGesture(action, flick, false);
  }
  void testGesture(int action, boolean flick, boolean retreat) {
    if (!playing || action < 0 || action > UFGGestureState.CLEAR)
      return;
    geometry();
    float u = Math.min(height, width / 1.78f);
    int slot = -1;
    for (int i = 0; i < 4; i++)
      if (UFGControlLayout.action(i, defending, clearance) == action)
        slot = i;
    if (action != UFGGestureState.STICK && slot < 0)
      return;
    float x = left + (action == UFGGestureState.STICK ? layout.stickX : layout.x[slot]);
    float y = top + (action == UFGGestureState.STICK ? layout.stickY : layout.y[slot]);
    long time = SystemClock.uptimeMillis();
    testEvent(time, MotionEvent.ACTION_DOWN, x, y);
    float moveX =
        action == UFGGestureState.STICK ? x + layout.stickRadius * (retreat ? -.95f : .8f) : x;
    float moveY = flick
        ? y - layout.stickRadius * .9f
        : (action == UFGGestureState.STICK && !retreat ? y - layout.stickRadius * .3f : y);
    postDelayed(() -> testEvent(time, MotionEvent.ACTION_MOVE, moveX, moveY), 35);
    postDelayed(
        ()
            -> {
          testEvent(time, MotionEvent.ACTION_UP, moveX, moveY);
          android.util.Log.i("UFGPhoneTest", "gesture=" + action + " flick=" + flick + " complete");
        },
        retreat ? 2400
            : action == UFGGestureState.STICK || action == UFGGestureState.SHOT
                || action == UFGGestureState.CLEAR
            ? 900
            : 180);
  }
  void testMultitouch() {
    testMultitouch(3);
  }
  void testDribble() {
    if (!playing || !active)
      return;
    geometry();
    final float x = left + layout.stickX, y = top + layout.stickY, r = layout.stickRadius;
    long down = SystemClock.uptimeMillis();
    testEvent(down, MotionEvent.ACTION_DOWN, x, y);
    float[][] cuts = {{.44f, 0}, {0, -.44f}, {-.44f, 0}, {0, .44f}, {.44f, 0}, {-.44f, 0}};
    for (int i = 0; i < cuts.length; i++) {
      final float dx = cuts[i][0], dy = cuts[i][1];
      postDelayed(
          () -> testEvent(down, MotionEvent.ACTION_MOVE, x + dx * r, y + dy * r), 80 + i * 240);
    }
    postDelayed(() -> {
      testEvent(down, MotionEvent.ACTION_UP, x, y);
      android.util.Log.i("UFGPhoneTest", "continuous dribble six-direction gesture complete");
    }, 1650);
  }
  void testMultitouch(int requestedSlot) {
    testMultitouch(requestedSlot, 650);
  }
  void testMultitouch(int requestedSlot, long buttonHold) {
    testMultitouch(requestedSlot, buttonHold, .8f);
  }
  void testMultitouch(int requestedSlot, long buttonHold, float stickDirection) {
    if (!playing || !active)
      return;
    geometry();
    long down = SystemClock.uptimeMillis();
    MotionEvent.PointerProperties a = new MotionEvent.PointerProperties(),
                                  b = new MotionEvent.PointerProperties();
    a.id = 0;
    b.id = 1;
    a.toolType = b.toolType = MotionEvent.TOOL_TYPE_FINGER;
    MotionEvent.PointerProperties[] properties = {a, b};
    MotionEvent.PointerCoords stick = new MotionEvent.PointerCoords(),
                              button = new MotionEvent.PointerCoords();
    stick.x = left + layout.stickX;
    stick.y = top + layout.stickY;
    int slot = requestedSlot;
    button.x = left + layout.x[slot];
    button.y = top + layout.y[slot];
    stick.pressure = button.pressure = 1;
    stick.size = button.size = 1;
    MotionEvent.PointerCoords[] coords = {stick, button};
    testEvent(down, MotionEvent.ACTION_DOWN, stick.x, stick.y);
    java.util.function.IntConsumer event = action -> {
      MotionEvent e = MotionEvent.obtain(down, SystemClock.uptimeMillis(), action, 2, properties,
          coords, 0, 0, 1, 1, 0, 0, android.view.InputDevice.SOURCE_TOUCHSCREEN, 0);
      onTouchEvent(e);
      e.recycle();
    };
    event.accept(MotionEvent.ACTION_POINTER_DOWN | (1 << MotionEvent.ACTION_POINTER_INDEX_SHIFT));
    postDelayed(() -> {
      stick.x += layout.stickRadius * stickDirection;
      event.accept(MotionEvent.ACTION_MOVE);
    }, 40);
    postDelayed(()
                    -> event.accept(MotionEvent.ACTION_POINTER_UP
                        | (1 << MotionEvent.ACTION_POINTER_INDEX_SHIFT)),
        buttonHold);
    postDelayed(() -> testEvent(down, MotionEvent.ACTION_UP, stick.x, stick.y), 900);
  }
  void testDirectional(int slot, int direction) {
    if (!playing || !active || slot < 0 || slot > 3)
      return;
    geometry();
    float x = left + layout.x[slot], y = top + layout.y[slot], d = layout.stickRadius * .85f;
    float tx = x
        + (direction == 0        ? -d
                : direction == 1 ? d
                                 : 0),
          ty = y
        + (direction == 2        ? -d
                : direction == 3 ? d
                                 : 0);
    long down = SystemClock.uptimeMillis();
    testEvent(down, MotionEvent.ACTION_DOWN, x, y);
    postDelayed(() -> testEvent(down, MotionEvent.ACTION_MOVE, tx, ty), 80);
    postDelayed(() -> {
      testEvent(down, MotionEvent.ACTION_UP, tx, ty);
      android.util.Log.i("UFGPhoneTest", "directional slot=" + slot + " direction=" + direction);
    }, 950);
  }
  private void testEvent(long down, int action, float x, float y) {
    MotionEvent event = MotionEvent.obtain(down, SystemClock.uptimeMillis(), action, x, y, 0);
    onTouchEvent(event);
    event.recycle();
  }
  private void geometry() {
    left = getPaddingLeft();
    top = getPaddingTop();
    width = Math.max(1, getWidth() - left - getPaddingRight());
    height = Math.max(1, getHeight() - top - getPaddingBottom());
    layout.size(width, height);
  }
  /** 2027.19: the native side drops every snapshot whose gameplay flag differs from its own
   *  mode, so the stick goes in with the native mode itself (Java's view of "playing" lags the
   *  native match state at kick-off, after goals and restarts). */
  private boolean live() {
    return playing && active && UFGActivity.nativeGameplay();
  }
  private void send() {
    int mask = state.mask();
    boolean live = live();
    if (inputState.update(state, live, SystemClock.uptimeMillis())) {
      // Deliver intent before building/uploading the visual button mesh. While the native match
      // is not taking input (goal, restart), nothing real goes out: a gameplay=false snapshot
      // would drive the native menus (Pass = activate, Shot = back).
      if (live)
        UFGActivity.nativeSnapshot(state.x, state.y, mask, true, state.actionCharge);
      else
        UFGActivity.nativeSnapshot(0, 0, 0, playing, 0);
    }
    publishCanvas();
  }
  @Override
  public WindowInsets onApplyWindowInsets(WindowInsets insets) {
    int oldLeft = getPaddingLeft(), oldTop = getPaddingTop();
    int[] safe = UFGScreen.safe(insets);  // 2027.23: the stick and buttons avoid the cutout
    setPadding(safe[0], safe[1], safe[2], safe[3]);
    state.shiftOrigin(oldLeft - getPaddingLeft(), oldTop - getPaddingTop());
    canvasState.invalidate();
    publishCanvas();
    return insets;
  }
  @Override
  protected void onSizeChanged(int w, int h, int ow, int oh) {
    // MIUI/system-bar relayouts are not finger releases. Android delivers
    // UP/CANCEL for real gesture termination; preserve pointer ownership.
    canvasState.invalidate();
    pollState.invalidate();
    publishCanvas();
  }
  @Override
  protected void onDetachedFromWindow() {
    suspend();
    super.onDetachedFromWindow();
  }
  private final int[] pointerIds = new int[32];
  private final Runnable animate = this::publishCanvas;
  private void publishCanvas() {
    if (!playing || !active || getWidth() < 1 || getHeight() < 1)
      return;
    geometry();
    long now = SystemClock.uptimeMillis();
    if (UFGControlScene.animating)
      canvasState.invalidate();  // capsule press/spring-back frames
    if (!canvasState.update(state, defending, clearance, pauseHeld, width, height, left, top, now))
      return;
    surface.begin(left, top);
    UFGControlScene.draw(
        surface, layout, state, width, height, pauseHeld, defending, clearance, 0, now);
    surface.submit(getWidth(), getHeight());
    removeCallbacks(animate);
    if (UFGControlScene.animating)
      postOnAnimation(animate);
  }
  // 2027.16: phones with gesture navigation take swipes that start near the left/right screen
  // edge as "back"; the joystick and the buttons sit there, so the stick often did not move.
  private final java.util.ArrayList<android.graphics.Rect> exclusion = new java.util.ArrayList<>();
  private void excludeSystemGestures() {
    if (android.os.Build.VERSION.SDK_INT < 29 || getWidth() < 1)
      return;
    exclusion.clear();
    int w = getWidth(), h = getHeight();
    exclusion.add(new android.graphics.Rect(0, (int) (h * .30f), (int) (w * .48f), h));
    exclusion.add(new android.graphics.Rect((int) (w * .55f), (int) (h * .30f), w, h));
    setSystemGestureExclusionRects(exclusion);
  }
  @Override
  protected void onLayout(boolean changed, int l, int t, int r, int b) {
    super.onLayout(changed, l, t, r, b);
    excludeSystemGestures();
  }
  @Override
  public boolean onTouchEvent(MotionEvent event) {
    if (!playing || !active)
      return false;
    refreshContext();
    geometry();
    int action = event.getActionMasked(), index = event.getActionIndex(),
        id = event.getPointerId(index);
    float x = event.getX(index) - left, y = event.getY(index) - top;
    if (action == MotionEvent.ACTION_CANCEL) {
      releaseAll();
      return true;
    }
    long now = SystemClock.uptimeMillis();
    state.advance(now);
    if (action != MotionEvent.ACTION_DOWN) {
      int count = Math.min(event.getPointerCount(), pointerIds.length);
      for (int i = 0; i < count; i++)
        pointerIds[i] = event.getPointerId(i);
      state.retainOnly(pointerIds, count);
    }
    // Android pointer-down/up includes the latest position of every finger.
    // Capture movement BEFORE sending the simultaneous pass button edge.
    if (action != MotionEvent.ACTION_DOWN) {
      for (int i = 0; i < event.getPointerCount(); i++) {
        int pointer = event.getPointerId(i);
        if (pointer != pausePointer)
          state.move(pointer, event.getX(i) - left, event.getY(i) - top, layout.stickRadius, now);
      }
    }
    if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
      if (action == MotionEvent.ACTION_DOWN) {
        releaseAll();
        requestUnbufferedDispatch(event);
        if (getParent() != null)
          getParent().requestDisallowInterceptTouchEvent(true);
      }
      // 2027.6 tactics menu: "..." toggles it, a row sends the call, any other touch closes it.
      if (layout.tacticsHit(x, y)) {
        UFGControlScene.tacticsOpen = !UFGControlScene.tacticsOpen;
        canvasState.invalidate();
        publishCanvas();
        return true;
      }
      if (UFGControlScene.cornerView != 0 && !UFGControlScene.tacticsOpen
          && layout.viewHit(x, y)) {
        activity.command("corner_view", "");  // 2027.33: flag camera <-> broadcast view
        UFGControlScene.cornerView = UFGControlScene.cornerView == 1 ? 2 : 1;
        canvasState.invalidate();
        publishCanvas();
        return true;
      }
      if (UFGControlScene.tacticsOpen) {
        int row = layout.tacticsRow(x, y);
        UFGControlScene.tacticsOpen = false;
        canvasState.invalidate();
        if (row >= 0) {
          UFGControlScene.tacticsCall = row;
          UFGControlScene.tacticsAt = now;
          activity.command("career_call", Integer.toString(row));
          publishCanvas();
          return true;
        }
        publishCanvas();
      }
      if (layout.pauseHit(x, y) && pausePointer == -1) {
        pausePointer = id;
        pauseHeld = true;
      } else {
        int control = UFGControlLayout.action(layout.hit(x, y), defending, clearance);
        if (control >= 0) {
          state.down(id, control, x, y, now);  // 2027.16: no vibration on buttons
        } else if (UFGControlStyle.fixedStick()) {
          if (layout.fixedStickHit(x, y)
              && state.down(id, UFGGestureState.STICK, layout.stickX, layout.stickY))
            state.move(id, x, y, layout.stickRadius, now);
        } else if (layout.stickHit(x, y, width, height)
            && state.down(id, UFGGestureState.STICK, x, y)) {
          state.placeStick(x, y);
        }
      }
    } else if (action == MotionEvent.ACTION_MOVE) {
      for (int i = 0; i < event.getPointerCount(); i++) {
        int pointer = event.getPointerId(i);
        float px = event.getX(i) - left, py = event.getY(i) - top;
        if (pointer == pausePointer)
          pauseHeld = pauseHeld && layout.pauseHit(px, py);
        else
          state.move(pointer, px, py, layout.stickRadius, now);
      }
      // 2027.16: no vibration when a pass turns into a lofted one
    } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP) {
      if (id == pausePointer) {
        boolean pause = pauseHeld && layout.pauseHit(x, y);
        pausePointer = -1;
        pauseHeld = false;
        if (pause) {
          releaseAll();
          activity.command("pause", "");
          performClick();
          return true;
        }
      } else {
        state.move(id, x, y, layout.stickRadius, now);
        state.up(id, now);
      }
      if (action == MotionEvent.ACTION_UP && getParent() != null)
        getParent().requestDisallowInterceptTouchEvent(false);
      performClick();
    }
    scheduleExpiry(now);
    send();
    return true;
  }
  @Override
  public boolean performClick() {
    super.performClick();
    return true;
  }
}
