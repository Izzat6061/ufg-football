// UFG_MODIFIED_NOTICE: 2027.47 training hub drills - the HUD drawn over the live 3D drill.
// 2027.48: one calm style - white buttons with blue text, no titles, counters or hint lines.
package org.libsdl.app;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;
import java.util.ArrayList;
import java.util.Locale;

/**
 * Training drills (Тренировка) HUD over the 3D drill. Minimal on purpose: a column of white
 * buttons on the right ("Выбрать исполнителя", "Место удара", "Смена вида", ...), a short
 * result line after each kick and the fade between attempts.
 *
 * <ul>
 *   <li>Free kick: choosing the spot - an empty stadium and the ball; the finger pushes the ball
 *       over the pitch, "Подтвердить" fades to black and the taker, wall and keeper appear there.
 *       After every kick the spot can be chosen again (the ball waits where it was).
 *   <li>Free kick and penalty: "Выбрать исполнителя" opens a one-column list of players
 *       (scrolls vertically); the picked player takes the next kick.
 *   <li>Corners: "Другой угол" switches the flag.
 * </ul>
 * The engine side is ufg::training (mobiletraining.hpp, referee.cpp).
 */
final class UFGTrainingOverlay extends View {
  // ufg::training::Mode / Phase / ShotResult
  static final int FREE_KICK = 4, PENALTY = 5, MATCH = 7, CORNER = 8;
  static final int PLACEMENT = 1, READY = 2, FLIGHT = 3, RESULT = 4;
  private static final int ACCENT = 0xffe5142e, INK = 0xff141418, GREY = 0xff77777f;
  private static final int WHITE = 0xf7ffffff, PRESSED = 0xfffbe3e6;

  static final class Card {
    int id, shot, power;
    String name = "", role = "";
  }

  private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final RectF rect = new RectF();
  private final RectF doneButton = new RectF(), pickerPanel = new RectF(), pickerClose = new RectF();
  private final ArrayList<String> buttonIds = new ArrayList<>();
  private final ArrayList<RectF> buttonRects = new ArrayList<>();
  private final ArrayList<Card> roster = new ArrayList<>();
  private final ArrayList<RectF> cardRects = new ArrayList<>();

  // Native state (UFGActivity.nativeTrainingState)
  int mode, phase, shots, goals, result, takerId = -1;
  float fade, distance;
  boolean hideActors;
  String takerName = "";
  private int rosterSerial = -1;
  private int previousPhase = -1;
  private long resultShownAt;
  private boolean live, swipeFlag, drillFlag;

  // Touch
  boolean pickerOpen;
  private float pickerScroll, pickerMaxScroll;
  private int pointer = -1;
  private float lastX, lastY, moved;
  private boolean draggingBall, scrollingPicker;
  private String pressed = "";
  private final Runnable poll = new Runnable() {
    @Override
    public void run() {
      update();
      postDelayed(this, live ? 16 : 120);
    }
  };

  UFGTrainingOverlay(Context context) {
    super(context);
    setWillNotDraw(false);
    setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
    paint.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
  }

  @Override
  protected void onAttachedToWindow() {
    super.onAttachedToWindow();
    removeCallbacks(poll);
    post(poll);
  }

  @Override
  protected void onDetachedFromWindow() {
    removeCallbacks(poll);
    super.onDetachedFromWindow();
  }

  private static int parseInt(String s, int fallback) {
    try {
      return Integer.parseInt(s.trim());
    } catch (RuntimeException e) {
      return fallback;
    }
  }

  private static float parseFloat(String s, float fallback) {
    try {
      float v = Float.parseFloat(s.trim());
      return Float.isFinite(v) ? v : fallback;
    } catch (RuntimeException e) {
      return fallback;
    }
  }

  /** Parses "mode|phase|fade|shots|goals|result|distance|rosterSerial|takerId|hide|name". */
  boolean parseState(String state) {
    if (state == null)
      return false;
    String[] f = state.split("\\|", 11);
    if (f.length < 10)
      return false;
    mode = parseInt(f[0], 0);
    phase = parseInt(f[1], 0);
    fade = Math.max(0, Math.min(1, parseFloat(f[2], 0)));
    shots = parseInt(f[3], 0);
    goals = parseInt(f[4], 0);
    result = parseInt(f[5], 0);
    distance = parseFloat(f[6], 0);
    int serial = parseInt(f[7], 0);
    takerId = parseInt(f[8], -1);
    hideActors = parseInt(f[9], 0) != 0;
    takerName = f.length > 10 ? f[10] : "";
    if (serial != rosterSerial) {
      rosterSerial = serial;
      parseRoster(nativeRoster());
    }
    return true;
  }

  private static String nativeRoster() {
    try {
      return UFGActivity.nativeTrainingRoster();
    } catch (Throwable e) {
      return "";
    }
  }

  /** "id|name|role|shot|power;..." */
  void parseRoster(String text) {
    roster.clear();
    if (text == null)
      return;
    for (String row : text.split(";")) {
      String[] f = row.split("\\|");
      if (f.length < 5)
        continue;
      Card c = new Card();
      c.id = parseInt(f[0], -1);
      c.name = f[1];
      c.role = f[2];
      c.shot = parseInt(f[3], 0);
      c.power = parseInt(f[4], 0);
      if (c.id >= 0)
        roster.add(c);
    }
  }

  /** Free kick / penalty: the swipe takes the kick, the match controls are hidden. */
  boolean swipeDrill() {
    return mode == FREE_KICK || mode == PENALTY;
  }

  boolean drill() {
    return mode > 0 && mode != MATCH;
  }

  private void update() {
    boolean gameplay;
    String state;
    try {
      gameplay = UFGActivity.nativeGameplay();
      state = UFGActivity.nativeTrainingState();
    } catch (Throwable e) {
      return;  // an old native library without the training exports
    }
    if (!parseState(state))
      mode = 0;
    boolean nextLive = gameplay && drill();
    boolean nextSwipe = nextLive && swipeDrill(), nextDrill = nextLive;
    if (nextSwipe != swipeFlag || nextDrill != drillFlag) {
      swipeFlag = nextSwipe;
      drillFlag = nextDrill;
      UFGControlScene.trainingSwipe = nextSwipe;
      UFGControlScene.trainingDrill = nextDrill;
      if (getContext() instanceof UFGActivity)
        ((UFGActivity) getContext()).trainingControlsChanged();
    }
    if (phase != previousPhase) {
      if (phase == RESULT)
        resultShownAt = SystemClock.uptimeMillis();
      if (phase != READY && phase != PLACEMENT)
        pickerOpen = pickerOpen && phase == FLIGHT;  // the list stays open while the ball flies
      previousPhase = phase;
    }
    if (!nextLive) {
      pickerOpen = false;
      draggingBall = false;
      pointer = -1;
    }
    if (nextLive || live)
      invalidate();
    live = nextLive;
  }

  // ------------------------------------------------------------------------------------------
  // drawing

  private float u() {
    return Math.max(1, Math.min(getHeight(), getWidth() / 1.78f));
  }

  private void fill(int color) {
    paint.setStyle(Paint.Style.FILL);
    paint.setColor(color);
  }

  private void text(Canvas c, String s, float x, float y, float size, int color, Paint.Align align) {
    paint.setStyle(Paint.Style.FILL);
    paint.setTextSize(size);
    paint.setColor(color);
    paint.setTextAlign(align);
    c.drawText(s, x, y, paint);
  }

  private String fit(String s, float size, float width) {
    paint.setTextSize(size);
    if (paint.measureText(s) <= width)
      return s;
    while (s.length() > 1 && paint.measureText(s + "…") > width) s = s.substring(0, s.length() - 1);
    return s + "…";
  }

  /** A white button with blue centred text. */
  private void button(Canvas c, RectF r, String id, String label) {
    boolean down = id.equals(pressed);
    float k = r.height() * .22f;
    fill(0x30000000);  // soft shadow
    rect.set(r.left, r.top + r.height() * .05f, r.right, r.bottom + r.height() * .05f);
    c.drawRoundRect(rect, k, k, paint);
    fill(down ? PRESSED : WHITE);
    c.drawRoundRect(r, k, k, paint);
    float size = r.height() * .34f;
    text(c, fit(label, size, r.width() * .9f), r.centerX(), r.centerY() + size * .36f, size, ACCENT,
        Paint.Align.CENTER);
  }

  /** The right-hand column of buttons for the current drill and phase. */
  private void layoutButtons(float w, float u) {
    buttonIds.clear();
    final boolean canAct = phase == READY || phase == FLIGHT || phase == RESULT;
    if (mode == FREE_KICK && phase == PLACEMENT) {
      buttonIds.add("taker");
    } else if (swipeDrill() && canAct) {
      buttonIds.add("taker");
      if (mode == FREE_KICK)
        buttonIds.add("spot");
      buttonIds.add("view");
    } else if (mode == CORNER && canAct) {
      buttonIds.add("side");
    } else if (!swipeDrill() && mode != CORNER) {
      buttonIds.add("reset");
    }
    while (buttonRects.size() < buttonIds.size())
      buttonRects.add(new RectF());
    // The column of UFGControlLayout.rowY(): under the pause button, right edges aligned. In the
    // corner drill the match controls draw "Смена вида" in row 0, so the drill buttons start below.
    final float bw = u * .34f, bh = u * .072f, gap = u * .014f, bx = w - u * .027f - bw;
    float by = u * (.083f + .056f * 1.7f) + (mode == CORNER ? bh + gap : 0);
    for (int i = 0; i < buttonIds.size(); i++, by += bh + gap)
      buttonRects.get(i).set(bx, by, bx + bw, by + bh);
  }

  private static String label(String id) {
    switch (id) {
      case "taker":
        return "Выбрать исполнителя";
      case "spot":
        return "Место удара";
      case "view":
        return "Смена вида";
      case "side":
        return "Другой угол";
      default:
        return "Вернуть мяч";
    }
  }

  @Override
  protected void onDraw(Canvas c) {
    super.onDraw(c);
    buttonIds.clear();
    doneButton.setEmpty();
    if (!live)
      return;
    final float w = getWidth(), h = getHeight(), u = u();
    if (mode == FREE_KICK && phase == PLACEMENT)
      drawPlacement(c, w, h, u);
    layoutButtons(w, u);
    if (!pickerOpen)
      for (int i = 0; i < buttonIds.size(); i++)
        button(c, buttonRects.get(i), buttonIds.get(i), label(buttonIds.get(i)));
    if (phase == RESULT && (swipeDrill() || mode == CORNER))
      drawResult(c, w, h, u);
    if (pickerOpen)
      drawPicker(c, w, h, u);
    if (fade > 0.002f) {
      fill(((int) (Math.min(1f, fade) * 255) << 24));
      c.drawRect(0, 0, w, h, paint);
    }
  }

  private void drawPlacement(Canvas c, float w, float h, float u) {
    // A dark band over the top with two short lines, and the confirm button.
    float band = u * .13f;
    fill(0x99000000);
    c.drawRect(0, 0, w, band, paint);
    text(c, "Место штрафного", w / 2, band * .38f, u * .028f, 0xffcfcfd6, Paint.Align.CENTER);
    text(c, "Ведите мяч пальцем по полю", w / 2, band * .78f, u * .040f, 0xffffffff,
        Paint.Align.CENTER);
    float bw = u * .34f, bh = u * .085f;
    doneButton.set(w - bw - u * .06f, h - bh - u * .06f, w - u * .06f, h - u * .06f);
    boolean down = "done".equals(pressed);
    float k = bh * .22f;
    fill(down ? 0xffb80c22 : ACCENT);
    c.drawRoundRect(doneButton, k, k, paint);
    float size = bh * .38f;
    text(c, "Подтвердить", doneButton.centerX() - size * .3f, doneButton.centerY() + size * .36f, size,
        0xffffffff, Paint.Align.CENTER);
    text(c, "›", doneButton.right - size * 1.1f, doneButton.centerY() + size * .4f, size * 1.3f,
        0xffffffff, Paint.Align.CENTER);
    String d = String.format(Locale.ROOT, "%.0f м до ворот", distance);
    text(c, d, w / 2, h - u * .07f, u * .032f, 0xffffffff, Paint.Align.CENTER);
  }

  private void drawResult(Canvas c, float w, float h, float u) {
    String label;
    switch (result) {
      case 1:
        label = "Гол";
        break;
      case 2:
        label = mode == CORNER ? "Вратарь забрал" : "Вратарь отбил";
        break;
      case 4:
        label = "В стенку";
        break;
      default:
        label = mode == CORNER ? "Отбито" : "Мимо";
        break;
    }
    float t = Math.min(1f, (SystemClock.uptimeMillis() - resultShownAt) / 220f);
    float size = u * .05f;
    paint.setTextSize(size);
    float tw = paint.measureText(label) + size * 1.8f;
    float top = h * .2f - (1 - t) * u * .02f;
    rect.set((w - tw) / 2, top, (w + tw) / 2, top + size * 1.7f);
    fill((int) (t * 0xb0) << 24);
    c.drawRoundRect(rect, size * .85f, size * .85f, paint);
    text(c, label, w / 2, rect.centerY() + size * .36f, size, (int) (t * 255) << 24 | 0xffffff,
        Paint.Align.CENTER);
  }

  private void drawPicker(Canvas c, float w, float h, float u) {
    float pw = Math.min(w * .42f, u * .66f), m = u * .03f;
    pickerPanel.set(w - pw - m, m, w - m, h - m);
    fill(0x40000000);
    rect.set(pickerPanel.left, pickerPanel.top + u * .006f, pickerPanel.right, pickerPanel.bottom + u * .006f);
    c.drawRoundRect(rect, u * .02f, u * .02f, paint);
    fill(0xfaffffff);
    c.drawRoundRect(pickerPanel, u * .02f, u * .02f, paint);
    float head = u * .1f;
    text(c, "Исполнитель", pickerPanel.left + u * .035f, pickerPanel.top + head * .62f, u * .036f,
        INK, Paint.Align.LEFT);
    pickerClose.set(pickerPanel.right - head, pickerPanel.top, pickerPanel.right, pickerPanel.top + head);
    text(c, "✕", pickerClose.centerX(), pickerClose.centerY() + u * .014f, u * .036f,
        "close".equals(pressed) ? ACCENT : GREY, Paint.Align.CENTER);
    fill(0xffe8e8ec);
    c.drawRect(pickerPanel.left, pickerPanel.top + head - 1, pickerPanel.right, pickerPanel.top + head, paint);

    float listTop = pickerPanel.top + head, listBottom = pickerPanel.bottom - u * .02f;
    float rowH = u * .095f;
    pickerMaxScroll = Math.max(0, roster.size() * rowH - (listBottom - listTop));
    pickerScroll = Math.max(0, Math.min(pickerMaxScroll, pickerScroll));
    cardRects.clear();
    c.save();
    c.clipRect(pickerPanel.left, listTop, pickerPanel.right, listBottom);
    for (int i = 0; i < roster.size(); i++) {
      Card card = roster.get(i);
      float y = listTop + i * rowH - pickerScroll;
      RectF r = new RectF(pickerPanel.left, y, pickerPanel.right, y + rowH);
      cardRects.add(r);
      if (r.bottom < listTop || r.top > listBottom)
        continue;
      boolean current = card.id == takerId || (takerId < 0 && card.name.equals(takerName));
      boolean down = ("card:" + i).equals(pressed);
      if (current || down) {
        fill(current ? 0xfffde8ea : 0xfff3f3f5);
        c.drawRect(r, paint);
      }
      float tx = r.left + u * .035f;
      text(c, fit(card.name, rowH * .3f, r.width() * .62f), tx, r.top + rowH * .45f, rowH * .3f,
          current ? ACCENT : INK, Paint.Align.LEFT);
      text(c, card.role + "   удар " + card.shot + "   сила " + card.power, tx, r.top + rowH * .78f,
          rowH * .2f, GREY, Paint.Align.LEFT);
      text(c, Integer.toString(card.shot), r.right - u * .045f, r.top + rowH * .62f, rowH * .36f,
          ACCENT, Paint.Align.RIGHT);
      fill(0xfff0f0f3);
      c.drawRect(r.left + u * .035f, r.bottom - 1, r.right - u * .02f, r.bottom, paint);
    }
    c.restore();
    if (pickerMaxScroll > 0) {  // scroll bar
      float track = listBottom - listTop, thumb = Math.max(u * .05f, track * track / (track + pickerMaxScroll));
      float ty = listTop + (track - thumb) * (pickerScroll / pickerMaxScroll);
      fill(0x55e5142e);
      c.drawRoundRect(pickerPanel.right - u * .012f, ty, pickerPanel.right - u * .006f, ty + thumb,
          u * .004f, u * .004f, paint);
    }
  }

  // ------------------------------------------------------------------------------------------
  // touch

  private static void send(String id, String value) {
    try {
      UFGActivity.nativeUiCommand(0, id, value);
    } catch (Throwable ignored) {
      // native library not loaded
    }
  }

  private String hitAt(float x, float y) {
    if (pickerOpen) {
      if (pickerClose.contains(x, y))
        return "close";
      for (int i = 0; i < cardRects.size(); i++)
        if (cardRects.get(i).contains(x, y) && y > pickerPanel.top + u() * .1f)
          return "card:" + i;
      return pickerPanel.contains(x, y) ? "panel" : "outside";
    }
    for (int i = 0; i < buttonIds.size() && i < buttonRects.size(); i++)
      if (buttonRects.get(i).contains(x, y))
        return buttonIds.get(i);
    if (doneButton.contains(x, y))
      return "done";
    return "";
  }

  private void activate(String id) {
    switch (id) {
      case "taker":
        pickerOpen = !pickerOpen;
        pickerScroll = 0;
        for (int i = 0; i < roster.size(); i++)  // open at the current taker
          if (roster.get(i).id == takerId)
            pickerScroll = Math.max(0, i - 2) * u() * .095f;
        break;
      case "spot":
      case "reset":
        send("training_reposition", "");
        break;
      case "view":
        send("training_view", "");
        break;
      case "side":
        send("training_corner_side", "");
        break;
      case "done":
        send("training_place_done", "");
        break;
      case "close":
      case "outside":
        pickerOpen = false;
        break;
      default:
        if (id.startsWith("card:")) {
          int index = parseInt(id.substring(5), -1);
          if (index >= 0 && index < roster.size()) {
            send("training_taker", Integer.toString(roster.get(index).id));
            takerId = roster.get(index).id;
            takerName = roster.get(index).name;
          }
          pickerOpen = false;
        }
        break;
    }
    invalidate();
  }

  @Override
  public boolean onTouchEvent(MotionEvent e) {
    if (!live)
      return false;
    final int action = e.getActionMasked();
    final boolean placement = mode == FREE_KICK && phase == PLACEMENT;
    if (action == MotionEvent.ACTION_DOWN) {
      float x = e.getX(), y = e.getY();
      String hit = hitAt(x, y);
      boolean blackout = fade > .05f;
      if (hit.isEmpty() && !placement && !blackout)
        return false;  // the swipe overlay / controls below get it
      pointer = e.getPointerId(0);
      lastX = x;
      lastY = y;
      moved = 0;
      pressed = hit;
      draggingBall = placement && !pickerOpen && hit.isEmpty() && !blackout;
      scrollingPicker = pickerOpen && (hit.startsWith("card:") || hit.equals("panel"));
      invalidate();
      return true;
    }
    int index = e.findPointerIndex(pointer);
    if (index < 0)
      return true;
    float x = e.getX(index), y = e.getY(index);
    if (action == MotionEvent.ACTION_MOVE) {
      float dx = x - lastX, dy = y - lastY;
      moved += Math.abs(dx) + Math.abs(dy);
      if (draggingBall && getWidth() > 0 && getHeight() > 0) {
        send("training_place", String.format(Locale.US, "%.4f:%.4f", dx / getWidth(), dy / getHeight()));
      } else if (scrollingPicker && moved > u() * .02f) {
        pickerScroll = Math.max(0, Math.min(pickerMaxScroll, pickerScroll - dy));
        pressed = "";
      }
      lastX = x;
      lastY = y;
      invalidate();
      return true;
    }
    if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
      boolean tap = moved < u() * .02f;
      if (action == MotionEvent.ACTION_UP && !draggingBall && tap && !pressed.isEmpty() &&
          pressed.equals(hitAt(x, y)))
        activate(pressed);
      draggingBall = false;
      scrollingPicker = false;
      pressed = "";
      pointer = -1;
      invalidate();
      return true;
    }
    return true;
  }
}
