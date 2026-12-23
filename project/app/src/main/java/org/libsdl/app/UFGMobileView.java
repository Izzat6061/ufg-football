// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import android.app.AlertDialog;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.os.SystemClock;
import android.text.InputType;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;
import android.view.ViewConfiguration;
import android.view.VelocityTracker;
import android.widget.EditText;
import android.widget.OverScroller;
import android.widget.SeekBar;
import java.util.ArrayList;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** Direct touch navigation, independent of SDL focus and PC menu coordinates. */
final class UFGMobileView extends View {
  private final UFGActivity activity;
  private final UFGControls controls;
  private final UFGCanvasSurface surface;
  private final UFGMobileScene scene = new UFGMobileScene();
  private final OverScroller scroller;
  private final int touchSlop;
  private VelocityTracker velocity;
  private UFGMobileModel model = new UFGMobileModel();
  private String lastJson = "";
  private final ExecutorService snapshotParser = Executors.newSingleThreadExecutor(r -> {
    Thread t = new Thread(r, "UFG menu snapshots");
    t.setDaemon(true);
    return t;
  });
  private boolean parsingSnapshot;
  private int snapshotLifecycle;
  private boolean active = true, dragged, startingMatch;
  private int startingEpoch;
  private long startingAt;
  private float scale = 1, downX, downY, previousY;
  private final Paint trailerPaint = new Paint();
  private final UFGFilmMode film = new UFGFilmMode();  // 2027.56 how the trailer is drawn
  private final UFGTrailerFilm titles = new UFGTrailerFilm();  // 2027.57 what is drawn over it
  private final UFGTrailerFilm.Clock filmClock = new UFGTrailerFilm.Clock();
  private int downPointer = -1;
  private UFGMobileScene.Hit downHit;
  private boolean lineupDragging;
  private boolean revealTrading;
  private final UFGPurchaseReceipt purchaseReceipt = new UFGPurchaseReceipt();
  private void openPlayer(int id, boolean trading) {
    if (activity.revealBusy())
      return;
    UFGMobileModel.PlayerCard selected = null;
    for (UFGMobileModel.PlayerCard p : trading ? model.market : model.cards)
      if (p.id == id) {
        selected = p;
        break;
      }
    if (selected == null)
      return;
    final UFGMobileModel.PlayerCard player = selected;
    revealTrading = trading;
    scene.revealPlayer = player;
    scene.revealTimeline = null;
    controls.releaseAll();
    scroller.abortAnimation();
    cancelLineupDrag();
    activity.revealPlayer(player, () -> {
      if (scene.revealPlayer == player) {
        completeReveal();
        postInvalidateOnAnimation();
      }
    });
    postInvalidateOnAnimation();
  }
  private void completeReveal() {
    UFGMobileModel.PlayerCard p = scene.revealPlayer;
    if (p == null)
      return;
    if (revealTrading)
      scene.marketSelection = p.id;
    else
      scene.squadSelection = p.id;
    scene.revealPlayer = null;
    scene.revealTimeline = null;
    activity.finishReveal();
  }
  private final Runnable beginLineupDrag = () -> {
    if (downPointer >= 0 && !dragged && downHit != null && downHit.id.startsWith("player:")) {
      lineupDragging = true;
      scene.draggingId = downHit.id;
      scene.dragX = downX;
      scene.dragY = downY;
      postInvalidateOnAnimation();
    }
  };
  UFGMobileView(UFGActivity activity, UFGControls controls) {
    super(activity);
    this.activity = activity;
    this.controls = controls;
    surface = new UFGCanvasSurface(activity.getAssets(), this::postInvalidateOnAnimation);
    scroller = new OverScroller(activity);
    touchSlop = ViewConfiguration.get(activity).getScaledTouchSlop();
    android.content.SharedPreferences prefs = activity.getSharedPreferences("ufg_mobile", 0);
    // UFG_ROOM: migrate the old saved 30 FPS cap once; later manual choices persist.
    if (prefs.getInt("smoothnessVersion", 0) < 30)
      prefs.edit().putInt("fps", 60).putInt("smoothnessVersion", 30).apply();
    scene.fps = prefs.getInt("fps", 60) == 30 ? 30 : 60;
    scene.quality = Math.max(0, Math.min(2, prefs.getInt("quality", 1)));
    for (int i = 0; i < UFGControlStyle.ROWS; i++)
      UFGControlStyle.set(i, prefs.getInt(UFGControlStyle.KEYS[i], UFGControlStyle.usual(i)));
    scene.turf = prefs.getInt("turf", 0) == 1 ? 1 : 0;  // 2027.37
    float savedDifficulty = prefs.getFloat("difficulty", 0.25f);
    scene.difficulty = Float.isNaN(savedDifficulty) || Float.isInfinite(savedDifficulty)
        ? 0.25f
        : Math.max(0, Math.min(4, Math.round(savedDifficulty * 4))) * 0.25f;
    scene.primaryTeam = prefs.getInt("primaryTeam", 0);
    if (scene.primaryTeam > 0)
      scene.home = scene.primaryTeam;
    applyGraphics();
    setBackgroundColor(Color.TRANSPARENT);
    setFocusable(false);
    scene.kit.animate = true;  // 2027.55: screens arrive, pictures drift, buttons catch the light
    post(poll);
  }
  private final Runnable poll = new Runnable() {
    public void run() {
      if (!active)
        return;
      if (!startingMatch)
        activity.menuMusicState(model.menuMusic, model.musicVolume);
      final boolean trailer = "trailer".equals(model.kind);
      final long since = SystemClock.uptimeMillis() - model.snapshotTime;
      activity.trailerMusicState(trailer, model.trailerRuns,
          model.trailerMs + (model.trailerRuns ? Math.min(400, since) : 0), model.musicVolume);
      try {
        String json = UFGActivity.nativeUiState();
        if (activity.room != null)
          json = activity.room.ui(json);
        if (json != null && !json.equals(lastJson)) {
          decodeSnapshot(json);
        }
      } catch (Exception e) {
        android.util.Log.e("UFGMobile", "UI state", e);
      }
      postDelayed(this, UFGUiRefresh.delay(model));
    }
  };
  private void decodeSnapshot(final String json) {
    if (parsingSnapshot)
      return;
    parsingSnapshot = true;
    final int lifecycle = snapshotLifecycle;
    snapshotParser.execute(() -> {
      UFGMobileModel parsed = null;
      try {
        parsed = UFGModelParser.parse(json);
      } catch (Exception e) {
        android.util.Log.e("UFGMobile", "UI state decode", e);
      }
      final UFGMobileModel next = parsed;
      post(() -> {
        parsingSnapshot = false;
        if (!active || lifecycle != snapshotLifecycle || next == null)
          return;
        applySnapshot(json, next);
      });
    });
  }
  private void applySnapshot(String json, UFGMobileModel next) {
    next.snapshotTime = SystemClock.uptimeMillis();
    // A queued native load can block publication. Keep drawing
    // the spinner while the old team-selection snapshot remains.
    if (startingMatch && next.epoch == startingEpoch
        && ("teams".equals(next.kind) || "competitions".equals(next.kind)
            || "career".equals(next.kind))
        && SystemClock.uptimeMillis() - startingAt < 30000) {
      return;
    }
    startingMatch = false;
    if (film.screen(next.kind, SystemClock.uptimeMillis()))
      applyGraphics();
    scene.trainingReturn(next);
    if (("playing".equals(next.kind) || "trailer".equals(next.kind))
        && !"playing".equals(model.kind) && !"trailer".equals(model.kind))
      surface.trimForMatch();
    if (next.epoch != model.epoch) {
      if (scene.revealPlayer != null) {
        scene.revealPlayer = null;
        scene.revealTimeline = null;
        activity.finishReveal();
      }
      scroller.abortAnimation();
      scene.scroll = 0;
      scene.picking = 0;
      scene.help = false;
      scene.graphics = false;
      scene.step = 0;
      scene.prematch = 0;
      downHit = null;
      cancelLineupDrag();
      if ("teams".equals(next.kind) && scene.primaryTeam > 0) {
        scene.home = scene.primaryTeam;
        if (scene.away == scene.home)
          for (UFGMobileModel.Team t : next.teams)
            if (t.id != scene.home) {
              scene.away = t.id;
              break;
            }
      }
      if (!next.kind.equals(model.kind)) {
        scene.benchOpen = false;
        scene.marketSelection = 0;
        scene.filter = "";
        if ("lineup".equals(next.kind))
          scene.squadTab = 0;
      }
    }
    if (next.competitionScreen != model.competitionScreen) {
      scene.competitionTab =
          next.competitionScreen == 4
              && (next.competitionType.equals("champions") || next.competitionType.equals("nations"))
          ? 2 : 0;
      scene.scroll = 0;
    }
    if (next.competitionScreen == 4 && next.competitionUser > 0
        && scene.primaryTeam != next.competitionUser)
      savePrimaryTeam(next.competitionUser);
    if (next.career.mode != model.career.mode) {
      scene.careerTab = 0;
      scene.careerStep = 0;
    }
    boolean redraw = UFGUiRefresh.redraw(model, next);
    model = next;
    lastJson = json;
    int purchased = purchaseReceipt.consume(next);
    if (purchased > 0) {
      scene.marketSelection = 0;
      openPlayer(purchased, true);
    }
    controls.setPlayerName(model.playerName);
    controls.setRadarColors(model.homeColor, model.awayColor);
    // 2027.19: also as soon as the native match takes input (the intro can end before 24 s).
    controls.setPlaying("playing".equals(model.kind)
        && (!model.introRunning() || model.introOver() && UFGActivity.nativeGameplay())
        && !model.transition && model.sentOffMs < 0 && model.careerLive != 2);  // the coach watches: no player controls
    controls.refreshContext();
    if (redraw)
      postInvalidateOnAnimation();
  }
  boolean ready() {
    return !"boot".equals(model.kind);
  }
  void command(String id, String value) {
    if (activity.room != null && activity.room.command(id, value))
      return;
    if ("career_swap".equals(id))
      scene.careerPick = 0;
    if ("career_call".equals(id)) {
      scene.coachCall = Math.max(0, Math.min(2, Integer.parseInt(value)));
      scene.coachCallAt = scene.timeMs;
      scene.coachMenu = false;
      postInvalidateOnAnimation();
    }
    if (("market".equals(id) || "room".equals(id)) && value.isEmpty())
      value = Integer.toString(scene.primaryTeam > 0 ? scene.primaryTeam : scene.home);
    if ("team".equals(id) && value.isEmpty())
      value = Integer.toString(scene.primaryTeam > 0 ? scene.primaryTeam : scene.home);
    if ("trailer".equals(id) && film.start(SystemClock.uptimeMillis()))
      applyGraphics();
    // Quick Match selection must never overwrite the user's primary club.
    UFGActivity.nativeUiCommand(model.epoch, id, value);
    final boolean careerStart = "career_play".equals(id) && "career".equals(model.kind)
        && model.career.daysToMatch == 0 && !(model.career.mode == 1 && model.career.trust < 25);
    if (("start".equals(id) && "teams".equals(model.kind))
        || ("competition_start".equals(id) && "competitions".equals(model.kind)) || careerStart) {
      startingMatch = true;
      startingEpoch = model.epoch;
      startingAt = SystemClock.uptimeMillis();
      activity.menuMusicLoading();
      UFGMobileModel.Team home = model.team(careerStart ? model.career.nextHome
                                  : id.equals("competition_start") ? model.nextHome
                                                                   : scene.home),
                          away = model.team(careerStart ? model.career.nextAway
                                  : id.equals("competition_start") ? model.nextAway
                                                                   : scene.away);
      if (home != null) {
        model.homeTitle = home.name;
        model.homeLogo = home.logo;
      }
      if (away != null) {
        model.awayTitle = away.name;
        model.awayLogo = away.logo;
      }
      model.kind = "loading";
      controls.setPlaying(false);
      postInvalidateOnAnimation();
    }
  }
  // Reached only through the separately installed, debuggable phone test app.
  void testReveal(String source) {
    final long deadline = SystemClock.uptimeMillis() + 45000;
    post(new Runnable() {
      boolean requested;
      public void run() {
        if (!active || SystemClock.uptimeMillis() > deadline) {
          android.util.Log.e("UFGPhoneTest", "reveal entry timed out");
          return;
        }
        for (UFGMobileModel.PlayerCard p : model.market)
          if (p.sourceID.equals(source)) {
            openPlayer(p.id, true);
            android.util.Log.i("UFGPhoneTest", "actual market reveal=" + source);
            return;
          }
        if (!requested && "home".equals(model.kind)) {
          requested = true;
          command("market", "8");
        }
        postDelayed(this, 250);
      }
    });
  }
  void testActivate(String id) {
    if (id == null)
      return;
    String[] target = id.split("\\|", 2);
    for (UFGMobileScene.Hit hit : scene.hits)
      if (hit.id.equals(target[0]) && (target.length == 1 || hit.value.equals(target[1]))) {
        activate(hit);
        android.util.Log.i("UFGPhoneTest", "tap=" + id);
        return;
      }
    android.util.Log.e("UFGPhoneTest", "missing tap=" + id);
  }
  void testGraphics(int fps, int quality) {
    scene.fps = fps == 30 ? 30 : 60;
    scene.quality = Math.max(0, Math.min(2, quality));
    saveGraphics();
  }
  void testLineupDrag(String ids) {
    if (ids == null)
      return;
    String[] pair = ids.trim().split("\\s+");
    if (pair.length != 2)
      return;
    UFGMobileScene.Hit a = null, b = null;
    for (UFGMobileScene.Hit hit : scene.hits) {
      if (hit.id.equals("player:" + pair[0]))
        a = hit;
      if (hit.id.equals("player:" + pair[1]))
        b = hit;
    }
    if (a == null || b == null) {
      android.util.Log.e("UFGPhoneTest", "lineup drag target missing");
      return;
    }
    float ax = getPaddingLeft() + (a.x + a.w / 2) * scale,
          ay = getPaddingTop() + (a.y + a.h / 2) * scale;
    float bx = getPaddingLeft() + (b.x + b.w / 2) * scale,
          by = getPaddingTop() + (b.y + b.h / 2) * scale;
    long down = SystemClock.uptimeMillis();
    android.view.MotionEvent first =
        android.view.MotionEvent.obtain(down, down, MotionEvent.ACTION_DOWN, ax, ay, 0);
    onTouchEvent(first);
    first.recycle();
    postDelayed(() -> {
      android.view.MotionEvent move = android.view.MotionEvent.obtain(
          down, SystemClock.uptimeMillis(), MotionEvent.ACTION_MOVE, bx, by, 0);
      onTouchEvent(move);
      move.recycle();
    }, 440);
    postDelayed(() -> {
      android.view.MotionEvent up = android.view.MotionEvent.obtain(
          down, SystemClock.uptimeMillis(), MotionEvent.ACTION_UP, bx, by, 0);
      onTouchEvent(up);
      up.recycle();
      android.util.Log.i("UFGPhoneTest", "lineup drag=" + ids);
    }, 620);
  }
  private void savePrimaryTeam(int id) {
    scene.primaryTeam = scene.home = id;
    activity.getSharedPreferences("ufg_mobile", 0).edit().putInt("primaryTeam", id).apply();
  }
  private void cancelLineupDrag() {
    removeCallbacks(beginLineupDrag);
    lineupDragging = false;
    scene.draggingId = "";
  }
  void suspend() {
    ++snapshotLifecycle;
    active = false;
    removeCallbacks(poll);
    scroller.abortAnimation();
    recycleVelocity();
    cancelLineupDrag();
    downPointer = -1;
    downHit = null;
    controls.releaseAll();
  }
  void resume() {
    active = true;
    applyGraphics();
    removeCallbacks(poll);
    post(poll);
  }
  private void applyGraphics() {
    UFGActivity.nativeGraphics(film.fps(scene.fps), scene.quality);
    activity.updateSurfaceQuality(scene.quality, film.fps(scene.fps));
  }
  private void saveControls() {
    android.content.SharedPreferences.Editor edit = activity.getSharedPreferences("ufg_mobile", 0).edit();
    for (int i = 0; i < UFGControlStyle.ROWS; i++) edit.putInt(UFGControlStyle.KEYS[i], UFGControlStyle.get(i));
    edit.apply();
    controls.redrawCanvas();
  }
  private void saveGraphics() {
    activity.getSharedPreferences("ufg_mobile", 0)
        .edit()
        .putInt("fps", scene.fps)
        .putInt("quality", scene.quality)
        .apply();
    applyGraphics();
  }
  @Override
  protected void onDetachedFromWindow() {
    suspend();
    snapshotParser.shutdownNow();
    surface.close();
    super.onDetachedFromWindow();
  }
  @Override
  public WindowInsets onApplyWindowInsets(WindowInsets insets) {
    int[] safe = UFGScreen.safe(insets);  // 2027.23: menus and HUD avoid the cutout
    setPadding(safe[0], safe[1], safe[2], safe[3]);
    return insets;
  }
  @Override
  protected void onDraw(Canvas canvas) {
    float width = getWidth() - getPaddingLeft() - getPaddingRight(),
          height = getHeight() - getPaddingTop() - getPaddingBottom();
    scale = Math.min(width / UFGMobileScene.BASE_WIDTH, height / UFGMobileScene.BASE_HEIGHT);
    if (scale <= 0)
      return;
    scene.timeMs = SystemClock.uptimeMillis();
    // 2027.57: titles and scope bars of the live trailer cover the whole view, beside a camera
    // cutout as well; the video has them in its picture, from the same function (tools/film).
    final boolean trailer = "trailer".equals(model.kind);
    float filmMs = -1;
    if (trailer) {
      filmMs = filmClock.tick(scene.timeMs, model.trailerMs, model.snapshotTime, model.trailerRuns);
      titles.set(model.trailerPlan, model.trailerNames);
      final float unit = getHeight() / UFGMobileScene.BASE_HEIGHT;
      canvas.save();
      canvas.scale(unit, unit);
      surface.c = canvas;
      titles.draw(surface, getWidth() / unit, UFGMobileScene.BASE_HEIGHT, filmMs);
      canvas.restore();
    } else {
      filmClock.reset();
    }
    // 2027.31: menu screens paint an opaque backdrop, but only inside the padding, so the live
    // match (or the frozen stadium behind the menu) showed in the cutout strip at the edge.
    if (UFGMobileScene.fullScreenMenu(model.kind))
      canvas.drawColor(UFGMenuKit.INK);
    // 2027.55: pause and statistics lie over the live stadium; beside the camera cutout, where
    // nothing is drawn, the bright pitch would stand next to them as a stripe.
    else if (UFGMobileScene.overStadium(model.kind)) {
      final float viewW = getWidth(), viewH = getHeight();
      trailerPaint.setColor(0xf20a0a0d);
      canvas.drawRect(0, 0, getPaddingLeft(), viewH, trailerPaint);
      canvas.drawRect(viewW - getPaddingRight(), 0, viewW, viewH, trailerPaint);
      canvas.drawRect(getPaddingLeft(), 0, viewW - getPaddingRight(), getPaddingTop(), trailerPaint);
      canvas.drawRect(getPaddingLeft(), viewH - getPaddingBottom(), viewW - getPaddingRight(), viewH,
          trailerPaint);
    }
    // In-match control tips are switched off for now (user request); updateTip() is kept
    // for later. scene.tip stays empty, so nothing is drawn.
    if (scene.revealTimeline != null && scene.revealTimeline.done(scene.timeMs))
      completeReveal();
    canvas.save();
    canvas.translate(getPaddingLeft(), getPaddingTop());
    canvas.scale(scale, scale);
    surface.c = canvas;
    scene.kit.calm = scene.quality == 0;
    scene.render(surface, model, width / scale, height / scale);
    canvas.restore();
    final float introBlack = scene.introBlack(model);
    if (introBlack > .002f) {
      trailerPaint.setColor((int) (introBlack * 255) << 24);
      canvas.drawRect(0, 0, getWidth(), getHeight(), trailerPaint);
    }
    if (active && (scene.revealPlayer != null || trailer && titles.moving(filmMs)
            || scene.kit.moving() && !UFGUiRefresh.live(model)))
      postInvalidateOnAnimation();
    else if (active
        && (model.transition || "broadcast".equals(model.kind) || "boot".equals(model.kind)
            || "loading".equals(model.kind) || trailer
            || ("playing".equals(model.kind) && (model.introRunning() || model.sentOffMs >= 0))
            || scene.prematch == 2 || scene.kit.alive))
      postInvalidateDelayed(33);
  }
  // 2026.21.13 control tips during the first three matches: one short hint at a time.
  private long playStart;
  private boolean tipsThisMatch;
  private static final String[] TIPS = {"Свайп по «Рывку» в сторону — финт",
      "Потяните «Рывок и прессинг» вверх — партнёр тоже идёт в отбор",
      "Свайп по «Пасу» вверх или вниз — навес",
      "Угловой и штрафной: джойстик двигает прицел, «Пас» — навес"};
  private void updateTip() {
    final boolean live = "playing".equals(model.kind) && !model.introRunning() && model.sentOffMs < 0;
    if (!live) {
      scene.tip = "";
      if (!"playing".equals(model.kind) && !"pause".equals(model.kind) && !"broadcast".equals(model.kind)
          && !"breakStats".equals(model.kind) && !"breakHub".equals(model.kind))
        playStart = 0;
      return;
    }
    if (playStart == 0) {
      playStart = scene.timeMs;
      android.content.SharedPreferences prefs = activity.getSharedPreferences("ufg_mobile", 0);
      int seen = prefs.getInt("tutorial_matches", 0);
      tipsThisMatch = seen < 3;
      if (tipsThisMatch)
        prefs.edit().putInt("tutorial_matches", seen + 1).apply();
    }
    scene.tip = "";
    if (!tipsThisMatch)
      return;
    long t = (scene.timeMs - playStart) / 1000;
    for (int i = 0; i < TIPS.length; i++) {
      long at = 15 + i * 40;
      if (t >= at && t < at + 7)
        scene.tip = TIPS[i];
    }
  }
  void back() {
    // 2027.48 pre-match flow: one step back at a time.
    if (scene.prematch > 0) {
      scene.prematch = scene.prematch == 5 ? 4 : scene.prematch == 4 ? 3
          : scene.prematch == 2 ? 2 : 0;
      postInvalidateOnAnimation();
      return;
    }
    if (scene.revealPlayer != null)
      return;
    if (scene.trainingHubOpen) {
      scene.trainingHubOpen = false;
      scene.trainingMode = 0;
      postInvalidateOnAnimation();
      return;
    }
    if (scene.leagueMenu) {
      scene.leagueMenu = false;
      postInvalidateOnAnimation();
      return;
    }
    if (model.transition)
      return;
    if ("room".equals(model.kind) || "roomLost".equals(model.kind)) {
      command("room_leave", "");
      return;
    }
    if (model.roomActive && "pause".equals(model.kind)) {
      command("button_resume", "");
      return;
    }
    if (model.forfeitConfirm) {
      command("forfeit_cancel", "");
      return;
    }
    if ("playing".equals(model.kind)) {
      controls.releaseAll();
      command("pause", "");
      return;
    }
    if (scene.trailerAsk) {
      scene.trailerAsk = false;
      postInvalidateOnAnimation();
      return;
    }
    if ("trailer".equals(model.kind)) {  // the film returns to the menu by itself, or now
      command("trailer_skip", "");
      return;
    }
    scroller.abortAnimation();
    scene.scroll = 0;
    if (scene.marketFilterStage > 0) {
      scene.marketFilterStage = Math.max(0, scene.marketFilterStage - 1);
      scene.scroll = 0;
    } else if (scene.squadSelection > 0) {
      scene.squadSelection = 0;
    } else if (scene.marketSelection > 0) {
      scene.marketSelection = 0;
    } else if (scene.graphics) {
      scene.graphics = false;
    } else if (scene.help) {
      scene.help = false;
    } else if (scene.picking != 0) {
      scene.picking = 0;
      scene.filter = "";
      scene.scroll = 0;
    } else if ("career".equals(model.kind) && scene.careerStep > 0) {
      scene.careerStep = 0;
    } else if ("teams".equals(model.kind) && scene.step > 0 && scene.primaryTeam <= 0) {
      scene.step = 0;
    } else
      command("back", "");
    postInvalidateOnAnimation();
  }
  @Override
  public boolean onTouchEvent(MotionEvent event) {
    if (scene.revealPlayer != null)
      return true;
    if (model.transition)
      return true;
    if (("playing".equals(model.kind) && !model.introRunning() && model.sentOffMs < 0
            && model.careerLive != 2)
        || !active)
      return false;
    int action = event.getActionMasked(), index = event.getActionIndex();
    float x = (event.getX(index) - getPaddingLeft()) / scale,
          y = (event.getY(index) - getPaddingTop()) / scale;
    if (action == MotionEvent.ACTION_DOWN) {
      scroller.abortAnimation();
      recycleVelocity();
      velocity = VelocityTracker.obtain();
      velocity.addMovement(event);
      downPointer = event.getPointerId(index);
      downX = x;
      downY = y;
      previousY = y;
      dragged = false;
      downHit = scene.at(x, y);
      scene.pressedId = downHit == null ? "" : downHit.id;
      scene.pressedValue = downHit == null ? "" : downHit.value;
      if (downHit != null && downHit.id.startsWith("player:"))
        postDelayed(beginLineupDrag, 320);
      postInvalidateOnAnimation();
      return true;
    }
    if (action == MotionEvent.ACTION_CANCEL) {
      cancelLineupDrag();
      downHit = null;
      scene.pressedId = "";
      downPointer = -1;
      recycleVelocity();
      postInvalidateOnAnimation();
      return true;
    }
    if (velocity != null)
      velocity.addMovement(event);
    int primary = event.findPointerIndex(downPointer);
    if (primary < 0)
      return true;
    float py = (event.getY(primary) - getPaddingTop()) / scale;
    if (action == MotionEvent.ACTION_MOVE) {
      float px = (event.getX(primary) - getPaddingLeft()) / scale;
      if (lineupDragging) {
        scene.dragX = px;
        scene.dragY = py;
        postInvalidateOnAnimation();
        return true;
      }
      if (Math.hypot(px - downX, py - downY) * scale > touchSlop)
        dragged = true;
      if (dragged) {
        scene.scroll = Math.max(0, Math.min(scene.maxScroll, scene.scroll + previousY - py));
        postInvalidateOnAnimation();
      }
      previousY = py;
      return true;
    }
    if (action == MotionEvent.ACTION_UP
        || (action == MotionEvent.ACTION_POINTER_UP && event.getPointerId(index) == downPointer)) {
      if (lineupDragging) {
        UFGMobileScene.Hit target = scene.at(x, y);
        if (target != null && target.id.startsWith("player:")
            && !target.id.equals(scene.draggingId))
          command("lineup_swap", scene.draggingId.substring(7) + " " + target.id.substring(7));
        cancelLineupDrag();
      } else if (!dragged && downHit != null && downHit.contains(x, y)) {
        activate(downHit);
        performClick();
      } else if (dragged && velocity != null && scene.maxScroll > 0) {
        velocity.computeCurrentVelocity(
            1000, ViewConfiguration.get(activity).getScaledMaximumFlingVelocity());
        int speed = Math.round(-velocity.getYVelocity(downPointer) / scale);
        scroller.fling(0, Math.round(scene.scroll), 0, speed, 0, 0, 0, Math.round(scene.maxScroll));
        postInvalidateOnAnimation();
      }
      cancelLineupDrag();
      downHit = null;
      scene.pressedId = "";
      downPointer = -1;
      recycleVelocity();
      postInvalidateOnAnimation();
      return true;
    }
    return true;
  }
  private void recycleVelocity() {
    if (velocity != null) {
      velocity.recycle();
      velocity = null;
    }
  }
  @Override
  public void computeScroll() {
    if (scroller.computeScrollOffset()) {
      scene.scroll = Math.max(0, Math.min(scene.maxScroll, scroller.getCurrY()));
      postInvalidateOnAnimation();
    }
  }
  // 2027.48 pre-match flow (UFGMobileScene.prematchLayer).
  private void openPrematch(boolean competition, int home, int away, String title) {
    scene.prematchCompetition = competition;
    scene.prematchHome = home;
    scene.prematchAway = away;
    scene.prematchTitle = title;
    scene.prematchChoice = Math.max(0, Math.min(4, Math.round(scene.difficulty * 4)));
    if (scene.lighting == 0)
      scene.lighting = 1;
    scene.prematch = 1;
    invalidate();
  }
  private void prematchHit(UFGMobileScene.Hit hit) {
    int value = 0;
    try {
      value = Integer.parseInt(hit.value);
    } catch (NumberFormatException ignored) {
      // buttons without a value
    }
    switch (hit.id) {
      case "local.prematchCup":
        openPrematch(true, model.nextHome, model.nextAway,
            model.competitionName.isEmpty() ? "Матч турнира" : model.competitionName);
        return;
      case "pm.opt":
        scene.prematchChoice = value;
        break;
      case "pm.cancel":
        scene.prematch = scene.prematch == 5 ? 4 : 0;
        break;
      case "pm.ok":
        if (scene.prematch == 1) {
          scene.difficulty = Math.max(0, Math.min(4, scene.prematchChoice)) * .25f;
          activity.getSharedPreferences("ufg_mobile", 0)
              .edit()
              .putFloat("difficulty", scene.difficulty)
              .apply();
          scene.prematch = 2;
          scene.prematchAt = SystemClock.uptimeMillis();
          postDelayed(() -> {
            if (scene.prematch == 2) {
              scene.prematch = 3;
              invalidate();
            }
          }, UFGMobileScene.PREMATCH_PREPARE_MS);
        } else if (scene.prematch == 5) {
          scene.prematchApply(scene.prematchRow, scene.prematchChoice);
          scene.prematch = 4;
        }
        break;
      case "pm.params":
        scene.prematch = 4;
        break;
      case "pm.row":
        scene.prematchRow = Math.max(0, Math.min(2, value));
        scene.prematchChoice = scene.prematchCurrent(scene.prematchRow);
        scene.prematch = 5;
        break;
      case "pm.back":
        scene.prematch = scene.prematch == 4 ? 3 : 0;
        break;
      case "pm.start": {
        String[] start = scene.prematchStartCommand();
        scene.prematch = 0;
        command(start[0], start[1]);
        break;
      }
      default:
        break;
    }
    invalidate();
  }
  private void activate(UFGMobileScene.Hit hit) {
    if (hit.id.startsWith("pm.") || hit.id.equals("local.prematchCup")) {
      prematchHit(hit);
      return;
    }
    if (hit.id.equals("local.trainingHub")) {
      scene.trainingHubOpen = true;
      invalidate();
      return;
    }
    if (hit.id.equals("local.trainingHubClose") || hit.id.equals("local.trainingBack")) {
      scene.trainingHubOpen = false;
      scene.trainingMode = 0;
      invalidate();
      return;
    }
    if (hit.id.equals("local.trainingBibs")) {
      scene.trainingSubsBibs = !scene.trainingSubsBibs;
      invalidate();
      return;
    }
    if (hit.id.startsWith("train:")) {
      int m = Integer.parseInt(hit.id.substring(6));
      scene.trainingHubOpen = false;
      scene.trainingMode = 0;
      command("training_start", m + ":" + (scene.trainingSubsBibs ? "1" : "0") + ":" + scene.home);
      invalidate();
      return;
    }
    if (hit.id.startsWith("player:")) {
      openPlayer(Integer.parseInt(hit.id.substring(7)), false);
      return;
    }
    switch (hit.id) {
      case "local.competitionTab":
        scene.competitionTab = Integer.parseInt(hit.value);
        scene.scroll = 0;
        break;
      case "local.back":
        back();
        return;
      case "local.leagueMenu":
        scene.leagueMenu = !scene.leagueMenu;
        break;
      case "local.pickerLeague":
        scene.pickerLeague = Integer.parseInt(hit.value);
        scene.leagueMenu = false;
        scene.scroll = 0;
        break;
      case "local.marketTab":
        scene.marketTab = Integer.parseInt(hit.value);
        scene.scroll = 0;
        break;
      case "local.marketDetails":
        scene.marketSelection = Integer.parseInt(hit.value);
        break;
      case "local.squadClose":
        scene.squadSelection = 0;
        break;
      case "local.trainPlayer":
        if (!activity.revealBusy()) {
          int id = Integer.parseInt(hit.value);
          UFGMobileModel.PlayerCard found = null;
          for (UFGMobileModel.PlayerCard p : model.market)
            if (p.id == id && p.owned) {
              found = p;
              break;
            }
          if (found == null)
            for (UFGMobileModel.PlayerCard p : model.cards)
              if (p.id == id) {
                found = p;
                break;
              }
          if (found != null) {
            found.owned = true;
            controls.releaseAll();
            scroller.abortAnimation();
            cancelLineupDrag();
            activity.trainPlayer(found, () -> postInvalidateOnAnimation());
          }
        }
        break;
      case "local.marketClose":
        scene.marketSelection = 0;
        break;
      case "local.marketFilter":
        scene.marketFilterStage = 1;
        scene.scroll = 0;
        break;
      case "local.marketClubTeams":
        scene.marketFilterStage = 2;
        scene.scroll = 0;
        break;
      case "local.marketLeague":
        scene.marketFilterLeague = Integer.parseInt(hit.value);
        scene.marketFilterStage = 3;
        scene.scroll = 0;
        break;
      case "local.marketClub":
        scene.marketClubCode = hit.value;
        scene.marketFilterStage = 0;
        scene.scroll = 0;
        break;
      case "local.marketFree":
        scene.marketClubCode = UFGMarketQuery.FREE;
        scene.marketFilterStage = 0;
        scene.scroll = 0;
        break;
      case "local.marketAll":
        scene.marketClubCode = "";
        scene.filter = "";
        scene.marketFilterStage = 0;
        scene.scroll = 0;
        break;
      case "local.marketFilterBack":
        scene.marketFilterStage = Math.max(0, scene.marketFilterStage - 1);
        scene.scroll = 0;
        break;
      case "local.marketFilterClose":
        scene.marketFilterStage = 0;
        scene.scroll = 0;
        break;
      case "local.marketSort":
        new AlertDialog.Builder(activity)
            .setTitle("Сортировка")
            .setSingleChoiceItems(new String[] {"По рейтингу", "Цена по возрастанию", "По имени"},
                scene.marketSort,
                (dialog, which) -> {
                  scene.marketSort = which;
                  scene.scroll = 0;
                  dialog.dismiss();
                  postInvalidateOnAnimation();
                })
            .setNegativeButton("Отмена", null)
            .show();
        return;
      case "market_buy":
      case "market_sell":
        confirmTransfer(hit);
        return;
      case "market_starter":
        chooseStarter(hit.value);
        return;
      case "save_copy":  // 2027.55: the progress as one file the player keeps
        UFGSaveBackup.saveAs(activity);
        return;
      case "save_restore":
        UFGSaveBackup.pick(activity);
        return;
      case "local.help":
        scene.help = true;
        scene.helpTab = 0;
        break;
      case "local.helpTab":
        scene.helpTab = "1".equals(hit.value) ? 1 : 0;
        break;
      case "local.pad": {  // 2027.60: one step of one setting of the controls
        int at = hit.value.indexOf(' '), row = Integer.parseInt(hit.value.substring(0, at));
        UFGControlStyle.set(row, Integer.parseInt(hit.value.substring(at + 1)));
        saveControls();
        break;
      }
      case "local.padUsual":
        for (int i = 0; i < UFGControlStyle.ROWS; i++) UFGControlStyle.set(i, UFGControlStyle.usual(i));
        saveControls();
        break;
      case "trailer":  // watch it or have it in the gallery
        scene.trailerAsk = true;
        break;
      case "local.trailer":
        scene.trailerAsk = false;
        if ("save".equals(hit.value))
          saveTrailer(true);
        else if ("watch".equals(hit.value))
          activity.watchFilm();
        break;
      case "local.graphics":
        scene.graphics = true;
        scene.scroll = 0;
        break;
      case "local.fps":
        scene.fps = Integer.parseInt(hit.value);
        saveGraphics();
        break;
      case "local.quality":
        scene.quality = Integer.parseInt(hit.value);
        saveGraphics();
        break;
      case "local.turf":  // 2027.37: original League Soccer / UFG turf, from the next match
        scene.turf = "1".equals(hit.value) ? 1 : 0;
        activity.getSharedPreferences("ufg_mobile", 0).edit().putInt("turf", scene.turf).apply();
        activity.command("turf", scene.turf == 1 ? "ufg" : "original");
        break;
      case "local.pickHome":
        scene.picking = 1;
        scene.scroll = 0;
        break;
      case "local.pickAway":
        scene.picking = 2;
        scene.scroll = 0;
        break;
      case "local.primaryTeam":
        scene.picking = 4;
        scene.scroll = 0;
        break;
      case "local.bench":
        scene.benchOpen = !scene.benchOpen;
        scene.scroll = 0;
        break;
      case "local.squadTab":
        scene.squadTab = Integer.parseInt(hit.value);
        scene.scroll = 0;
        break;
      case "local.next":
        if (scene.home == scene.away) {
          showMessage("O'z jamoangiz va raqib uchun turli klublarni tanlang.");
          return;
        }
        // 2027.48: the opponent level dialog, then the match screen (was the settings page).
        openPrematch(false, scene.home, scene.away, "Товарищеский матч");
        break;
      case "local.minutes":
        scene.minutes = Integer.parseInt(hit.value);
        break;
      case "local.weather":
        scene.weather = Math.max(0, Math.min(2, Integer.parseInt(hit.value)));
        invalidate();
        return;
      case "local.lighting":
        scene.lighting = Math.max(0, Math.min(2, Integer.parseInt(hit.value)));
        invalidate();
        return;
      case "local.difficulty":
        scene.difficulty = Math.max(0, Math.min(4, Integer.parseInt(hit.value))) * 0.25f;
        activity.getSharedPreferences("ufg_mobile", 0)
            .edit()
            .putFloat("difficulty", scene.difficulty)
            .apply();
        break;
      case "local.coachMenu":
        scene.coachMenu = !scene.coachMenu;
        break;
      case "local.careerTab":
        scene.careerTab = Integer.parseInt(hit.value);
        scene.scroll = 0;
        break;
      case "local.careerLoad":
        scene.careerLoad = Integer.parseInt(hit.value);
        break;
      case "local.careerPick":
        scene.careerPick = hit.value.equals("" + scene.careerPick) ? 0 : Integer.parseInt(hit.value);
        break;
      case "local.careerMode":
        scene.careerMode = Integer.parseInt(hit.value);
        scene.careerStep = scene.careerMode == 1 ? 1 : 0;
        if (scene.careerMode == 2) {
          scene.picking = 5;
          scene.scroll = 0;
        }
        break;
      case "local.careerRole":
        scene.careerRole = hit.value;
        scene.picking = 5;
        scene.scroll = 0;
        break;
      case "local.careerQuit":
        new AlertDialog.Builder(activity)
            .setTitle("Завершить карьеру?")
            .setMessage("Прогресс этой карьеры будет удалён. Начать новую можно сразу.")
            .setPositiveButton("Завершить", (d, b) -> command("career_quit", ""))
            .setNegativeButton("Отмена", null)
            .show();
        return;
      case "local.selectTeam":
        if (scene.picking == 5) {
          final String club = hit.value;
          scene.picking = 0;
          scene.scroll = 0;
          scene.filter = "";
          if (scene.careerMode == 1)
            askPlayerName(club);
          else
            command("career_new", "2 - " + club);
          scene.careerStep = 0;
          break;
        }
        if (scene.picking == 4) {
          savePrimaryTeam(Integer.parseInt(hit.value));
          scene.picking = 0;
          scene.scroll = 0;
          scene.filter = "";
          if ("room".equals(model.kind))
            command("room_club", hit.value);
          else if ("squad".equals(model.kind) || "lineup".equals(model.kind))
            command("team", hit.value);
          break;
        }
        if (scene.picking == 3) {
          savePrimaryTeam(Integer.parseInt(hit.value));
          scene.picking = 0;
          scene.scroll = 0;
          scene.filter = "";
          command("roster", hit.value);
          return;
        }
        if (scene.picking == 1)
          scene.home = Integer.parseInt(hit.value);
        else
          scene.away = Integer.parseInt(hit.value);
        scene.picking = 0;
        scene.scroll = 0;
        scene.filter = "";
        break;
      case "local.search":
        search();
        return;
      default:
        if (hit.id.startsWith("item:")) {
          item(hit.id.substring(5));
          return;
        }
        command(hit.id, hit.value);
        return;
    }
    postInvalidateOnAnimation();
  }
  /** The phone could not play the video: the game shows the trailer itself, from the main menu. */
  void liveTrailer() {
    if (model.showAbout)
      command("trailer", "");
    else
      showMessage("Видео не открылось. Трейлер можно посмотреть из главного меню: Настройки → Трейлер.");
  }
  /** 2027.57.1: the finished film into the gallery. Old Androids ask for the storage permission first. */
  void saveTrailer(boolean mayAsk) {
    if (android.os.Build.VERSION.SDK_INT < 29
        && activity.checkSelfPermission(android.Manifest.permission.WRITE_EXTERNAL_STORAGE)
            != android.content.pm.PackageManager.PERMISSION_GRANTED) {
      if (mayAsk)
        activity.requestPermissions(
            new String[] {android.Manifest.permission.WRITE_EXTERNAL_STORAGE}, UFGActivity.STORAGE_REQUEST);
      else
        showMessage("Без доступа к памяти видео не сохранить. Трейлер можно посмотреть в игре.");
      return;
    }
    if (UFGFilmCopy.start(activity, this::trailerSaved))
      android.widget.Toast.makeText(activity, "Сохраняю видео в галерею…", android.widget.Toast.LENGTH_SHORT).show();
  }
  private void trailerSaved(final android.net.Uri video, String error) {
    if (!isAttachedToWindow() || activity.isFinishing())
      return;
    if (error != null) {
      showMessage(error);
      return;
    }
    AlertDialog.Builder saved = new AlertDialog.Builder(activity)
        .setTitle("Трейлер сохранён")
        .setMessage("Видео лежит в галерее, альбом «UFG Football 27».")
        .setPositiveButton("Готово", null);
    if (video != null)
      saved.setNeutralButton("Смотреть", (d, b) -> {
        try {
          activity.startActivity(new android.content.Intent(android.content.Intent.ACTION_VIEW)
              .setDataAndType(video, "video/mp4")
              .addFlags(android.content.Intent.FLAG_GRANT_READ_URI_PERMISSION));
        } catch (android.content.ActivityNotFoundException e) {
          showMessage("На телефоне нет программы для просмотра видео.");
        }
      });
    saved.show();
  }
  private void askPlayerName(final String club) {
    final EditText input = new EditText(activity);
    input.setSingleLine(true);
    input.setHint("Имя и фамилия");
    input.setText("Алекс Новак");
    input.setSelection(input.getText().length());
    new AlertDialog.Builder(activity)
        .setTitle("Как зовут вашего игрока?")
        .setView(input)
        .setPositiveButton("Начать карьеру", (d, b) -> {
          String name = input.getText().toString().trim().replaceAll("[\\r\\n]", " ");
          command("career_new", "1 " + scene.careerRole + " " + club + " "
              + (name.isEmpty() ? "Алекс Новак" : name));
        })
        .setNegativeButton("Отмена", null)
        .show();
  }
  private void showMessage(String text) {
    new AlertDialog.Builder(activity)
        .setTitle("UFG Football 2027")
        .setMessage(UFGRussian.text(text))
        .setPositiveButton("Понятно", null)
        .show();
  }
  private void confirmTransfer(UFGMobileScene.Hit hit) {
    UFGMobileModel.PlayerCard chosen = null;
    for (UFGMobileModel.PlayerCard p : model.market)
      if (Integer.toString(p.id).equals(hit.value)) {
        chosen = p;
        break;
      }
    if (chosen == null)
      return;
    final int generation = model.epoch;
    boolean sell = hit.id.equals("market_sell");
    long budget = model.transferBudget;
    String detail;
    if (sell)
      detail = chosen.name + "\n\nКлуб получит: " + UFGMobileScene.money(chosen.price)
          + "\nБюджет после продажи: " + signedMoney(budget + chosen.price)
          + (chosen.slot >= 0 ? "\n\nЕго место в основе займёт лучший игрок запаса на этой позиции."
                              : "");
    else
      detail = chosen.name + "\n\nЦена: " + UFGMobileScene.money(chosen.price)
          + "\nЗарплата: " + UFGMobileScene.money(Math.max(1500, chosen.price / 1400)) + " в неделю"
          + "\nБюджет после покупки: " + signedMoney(budget - chosen.price)
          + "\n\nИгрок попадёт в запас. Поставить его в основу можно кнопкой «В ОСНОВУ».";
    new AlertDialog.Builder(activity)
        .setTitle(sell ? "Продать игрока?" : "Купить игрока?")
        .setMessage(UFGRussian.text(detail))
        .setPositiveButton(sell ? "Продать" : "Купить",
            (d, b) -> UFGActivity.nativeUiCommand(generation, hit.id, hit.value))
        .setNegativeButton("Отмена", null)
        .show();
  }
  private static String signedMoney(long amount) {
    return (amount < 0 ? "−" : "") + UFGMobileScene.money(Math.abs(amount));
  }
  private void chooseStarter(String playerID) {
    final int generation = model.epoch;
    // Each line names the place and who currently plays there, so the swap is obvious.
    String[] slots = new String[11];
    for (int i = 0; i < 11; i++) {
      String line = i == 0 ? "Вратарь" : i <= 4 ? "Защита" : i <= 7 ? "Полузащита" : "Атака";
      String current = "";
      for (UFGMobileModel.PlayerCard p : model.market)
        if (p.owned && p.slot == i)
          current = p.name;
      slots[i] = current.isEmpty() ? line : line + " — вместо " + current;
    }
    new AlertDialog.Builder(activity)
        .setTitle("Кого заменить в основе?")
        .setItems(slots,
            (d, index)
                -> UFGActivity.nativeUiCommand(
                    generation, "market_starter", playerID + " " + index))
        .setNegativeButton("Отмена", null)
        .show();
  }
  private void search() {
    final EditText input = new EditText(activity);
    input.setSingleLine(true);
    input.setText(scene.filter);
    input.setHint("market".equals(model.kind) ? "Имя или позиция" : "Название клуба");
    new AlertDialog.Builder(activity)
        .setTitle("Поиск")
        .setView(input)
        .setPositiveButton("Найти",
            (d, w) -> {
              scene.filter = input.getText().toString().trim();
              scene.scroll = 0;
              postInvalidateOnAnimation();
            })
        .setNegativeButton("Отмена", null)
        .show();
  }
  private void item(String id) {
    UFGMobileModel.Item item = null;
    for (UFGMobileModel.Item candidate : model.items)
      if (candidate.id.equals(id)) {
        item = candidate;
        break;
      }
    if (item == null || !item.enabled)
      return;
    final UFGMobileModel.Item target = item;
    final int generation = model.epoch;
    switch (item.type) {
      case "edit": {
        final EditText input = new EditText(activity);
        input.setSingleLine(true);
        input.setText(item.text);
        input.selectAll();
        input.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_SENTENCES);
        new AlertDialog.Builder(activity)
            .setTitle("Имя или значение")
            .setView(input)
            .setPositiveButton("Сохранить",
                (d, w)
                    -> UFGActivity.nativeUiCommand(
                        generation, target.id, input.getText().toString()))
            .setNegativeButton("Отмена", null)
            .show();
        break;
      }
      case "choice": {
        ArrayList<String> labels = new ArrayList<>();
        for (String[] option : item.options) labels.add(option[1]);
        new AlertDialog.Builder(activity)
            .setTitle(item.label)
            .setItems(labels.toArray(new String[0]),
                (d, index)
                    -> UFGActivity.nativeUiCommand(
                        generation, target.id, target.options.get(index)[0]))
            .setNegativeButton("Назад", null)
            .show();
        break;
      }
      case "slider": {
        final SeekBar seek = new SeekBar(activity);
        seek.setMax(100);
        seek.setProgress(Math.round(item.value * 100));
        seek.setPadding(35, 30, 35, 30);
        new AlertDialog.Builder(activity)
            .setTitle(item.label)
            .setView(seek)
            .setPositiveButton("Сохранить",
                (d, w)
                    -> UFGActivity.nativeUiCommand(
                        generation, target.id, Float.toString(seek.getProgress() / 100f)))
            .setNegativeButton("Отмена", null)
            .show();
        break;
      }
      default:
        command(item.id, "");
        break;
    }
  }
  @Override
  public boolean performClick() {
    super.performClick();
    return true;
  }
}
