package org.libsdl.app;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;
import java.util.Locale;

/**
 * Penalty / free-kick aiming (2027.48). Put a finger on the screen and move it: the native side
 * draws the shot's "wave" on the pitch, from the ball to the point in the goal, bent by the
 * curl. Moving the finger sideways aims left/right, moving it up aims higher, curving the finger
 * path curls the ball (a path bulging right starts the ball right and bends it back left).
 * While the finger stays down the power fills; letting go strikes - a quick tap is a quick,
 * softer shot. The kick itself is the taker's real shot (run-up and kick animation).
 */
final class UFGSwipeShotOverlay extends View {
  private static final int ACCENT = 0xff1f7cf2;
  private static final long FULL_POWER_MS = 1100L;
  private static final long AIM_SEND_MS = 33L;

  private final Paint trail = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final Path path = new Path();
  private final RectF rect = new RectF();

  private static final int MAX_PTS = 96;
  private final float[] px = new float[MAX_PTS];
  private final float[] py = new float[MAX_PTS];
  private int count;

  private boolean drawing;
  private long downMs;
  private long releasedMs;
  private long lastAimSentMs;
  private float aimX, aimY = .1f, curve, power = .28f;

  private boolean activeCache;
  private long lastPollMs;

  private final Runnable tick = new Runnable() {
    @Override
    public void run() {
      if (!drawing)
        return;
      update(false);
      invalidate();
      postOnAnimation(this);
    }
  };

  UFGSwipeShotOverlay(Context context) {
    super(context);
    setWillNotDraw(false);
    trail.setStyle(Paint.Style.STROKE);
    trail.setStrokeCap(Paint.Cap.ROUND);
    trail.setStrokeJoin(Paint.Join.ROUND);
    fill.setStyle(Paint.Style.FILL);
  }

  private boolean isSetPieceLive() {
    long now = SystemClock.uptimeMillis();
    if (now - lastPollMs >= 60L) {
      lastPollMs = now;
      try {
        activeCache = UFGActivity.nativeSetPieceAimKind() == 2;
      } catch (Throwable ignored) {
        activeCache = false;
      }
    }
    return activeCache;
  }

  private final UFGControlLayout buttons = new UFGControlLayout();

  private boolean isHudPassThroughZone(float x, float y) {
    float w = Math.max(1f, getWidth());
    float h = Math.max(1f, getHeight());
    // 2027.52: in a real match a free kick near the box is still taken with the normal buttons
    // too. Before, this overlay swallowed every touch, so tapping Pass drew the shot "wave" and
    // released a swipe shot. Touches on the action buttons and the stick now reach the
    // controls; the swipe starts anywhere else. Drills keep the whole screen for the swipe.
    if (!UFGControlScene.trainingSwipe) {
      buttons.size(w, h);
      if (buttons.hit(x, y) >= 0 || buttons.stickHit(x, y, w, h))
        return true;
    }
    // Pause / view buttons in the top-right corner and the top edge stay clickable.
    if (y < h * 0.22f && x > w * 0.70f) return true;
    return y < h * 0.10f;
  }

  private static void send(String id, String value) {
    try {
      UFGActivity.nativeUiCommand(0, id, value);
    } catch (Throwable ignored) {
      // native library not loaded
    }
  }

  @Override
  public boolean onTouchEvent(MotionEvent e) {
    if (!drawing && !isSetPieceLive())
      return false;
    final int action = e.getActionMasked();
    final float x = e.getX(), y = e.getY();
    if (action == MotionEvent.ACTION_DOWN) {
      if (isHudPassThroughZone(x, y))
        return false;
      drawing = true;
      downMs = SystemClock.uptimeMillis();
      releasedMs = 0L;
      count = 1;
      px[0] = x;
      py[0] = y;
      update(true);
      removeCallbacks(tick);
      postOnAnimation(tick);
      invalidate();
      return true;
    }
    if (!drawing)
      return false;
    if (action == MotionEvent.ACTION_MOVE) {
      float dx = x - px[count - 1], dy = y - py[count - 1];
      if (dx * dx + dy * dy > 9f) {
        if (count == MAX_PTS) {  // keep the start and thin the rest
          for (int i = 1; i < MAX_PTS / 2; i++) {
            px[i] = px[i * 2];
            py[i] = py[i * 2];
          }
          count = MAX_PTS / 2;
        }
        px[count] = x;
        py[count] = y;
        count++;
      }
      update(false);
      invalidate();
      return true;
    }
    if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
      drawing = false;
      removeCallbacks(tick);
      update(true);
      send("shot_aim", "0:0:0:0:0");
      if (action == MotionEvent.ACTION_UP)
        send("swipe_shot", String.format(Locale.US, "%.3f:%.3f:%.3f:%.3f", aimX, aimY, curve, power));
      releasedMs = SystemClock.uptimeMillis();
      invalidate();
      return true;
    }
    return true;
  }

  /** Aim from the finger path, power from the time held; sends the live aim to the wave. */
  private void update(boolean force) {
    final float w = Math.max(1f, getWidth()), h = Math.max(1f, getHeight());
    final long now = SystemClock.uptimeMillis();
    final float sx = px[0], sy = py[0], ex = px[count - 1], ey = py[count - 1];
    final float dx = ex - sx, dy = ey - sy, len = (float) Math.hypot(dx, dy);
    aimX = clamp(dx / (w * 0.20f), -1.12f, 1.12f);
    aimY = clamp(-dy / (h * 0.40f), 0.05f, 0.96f);
    float maxDev = 0f;
    if (len > 16f) {
      final float nx = -dy / len, ny = dx / len;  // right of an upward swipe
      for (int i = 1; i < count - 1; i++) {
        float dev = (px[i] - sx) * nx + (py[i] - sy) * ny;
        if (Math.abs(dev) > Math.abs(maxDev))
          maxDev = dev;
      }
    }
    curve = clamp(maxDev / (w * 0.07f), -1f, 1f);
    final float held = clamp((now - downMs - 90L) / (float) FULL_POWER_MS, 0f, 1f);
    power = 0.28f + 0.72f * held * (2f - held);  // eases into full power
    if (drawing && (force || now - lastAimSentMs >= AIM_SEND_MS)) {
      lastAimSentMs = now;
      send("shot_aim", String.format(Locale.US, "1:%.3f:%.3f:%.3f:%.3f", aimX, aimY, curve, power));
    }
  }

  @Override
  protected void onDraw(Canvas canvas) {
    super.onDraw(canvas);
    final long now = SystemClock.uptimeMillis();
    float alpha = 1f;
    if (!drawing) {
      if (releasedMs == 0L || now - releasedMs > 300L)
        return;
      alpha = clamp(1f - (now - releasedMs) / 300f, 0f, 1f);
      postInvalidateOnAnimation();
    }
    final float w = getWidth(), h = getHeight(), u = Math.min(h, w / 1.78f);

    // A thin trace of the finger (the aim itself is the wave on the pitch).
    if (count >= 2) {
      path.reset();
      path.moveTo(px[0], py[0]);
      for (int i = 1; i < count - 1; i++)
        path.quadTo(px[i], py[i], (px[i] + px[i + 1]) * .5f, (py[i] + py[i + 1]) * .5f);
      path.lineTo(px[count - 1], py[count - 1]);
      trail.setStrokeWidth(u * .008f);
      trail.setColor(0xffffffff);
      trail.setAlpha((int) (110 * alpha));
      canvas.drawPath(path, trail);
    }
    fill.setColor(0xffffffff);
    fill.setAlpha((int) (150 * alpha));
    canvas.drawCircle(px[0], py[0], u * .012f, fill);

    // Power: one slim bar low in the middle, white while filling, blue when full.
    final float bw = u * .42f, bh = u * .014f, bx = (w - bw) / 2f, by = h - u * .085f;
    rect.set(bx, by, bx + bw, by + bh);
    fill.setColor(0xff000000);
    fill.setAlpha((int) (110 * alpha));
    canvas.drawRoundRect(rect, bh / 2f, bh / 2f, fill);
    final float k = (power - 0.28f) / 0.72f;
    rect.set(bx, by, bx + bw * clamp(k, 0.02f, 1f), by + bh);
    fill.setColor(k > 0.97f ? ACCENT : 0xffffffff);
    fill.setAlpha((int) (240 * alpha));
    canvas.drawRoundRect(rect, bh / 2f, bh / 2f, fill);
  }

  private static float clamp(float v, float lo, float hi) {
    return Math.max(lo, Math.min(hi, v));
  }
}
