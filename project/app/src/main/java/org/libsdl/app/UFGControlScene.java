// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

/** Production controls and preview use identical retained geometry and drawing. */
final class UFGControlScene {
  private static final String[] LABELS = {"Пас", "Удар", "Вразрез", "Рывок"};
  private static final String[] DEFENSE = {"Курсор", "Подкат", "Сопровождать", "Рывок и прессинг"};
  static boolean tackleReady, slideReady;
  private static final int[] ACCENTS = {0xff269bff, 0xfff26b26, 0xfff7c625, 0xff2ce66b};
  private static void ring(
      UFGMobileScene.Surface s, float x, float y, float r, int fill, int edge, float weight) {
    s.circle(x, y, r, fill);
    s.stroke(x - r, y - r, r * 2, r * 2, r, edge, weight);
  }
  // Vector chevrons keep the cached native font atlas and button labels unchanged.
  private static void chevron(UFGMobileScene.Surface s, float x, float y, float radius,
      float degrees, int color, float weight) {
    double a = Math.toRadians(degrees);
    float dx = (float) Math.cos(a), dy = (float) Math.sin(a);
    float tipX = x + dx * radius * .45f, tipY = y + dy * radius * .45f;
    s.line(x - dx * radius * .45f - dy * radius * .55f, y - dy * radius * .45f + dx * radius * .55f,
        tipX, tipY, color, weight);
    s.line(x - dx * radius * .45f + dy * radius * .55f, y - dy * radius * .45f - dx * radius * .55f,
        tipX, tipY, color, weight);
  }
  private static final int[] DEFENSE_ACCENTS = {0xff8fd3ff, 0xffff7a45, 0xffb48cff, 0xffff4d6a};
  private static int mix(int a, int b, float t) {
    int r = Math.round(((a >> 16) & 255) * (1 - t) + ((b >> 16) & 255) * t);
    int g = Math.round(((a >> 8) & 255) * (1 - t) + ((b >> 8) & 255) * t);
    int bl = Math.round((a & 255) * (1 - t) + (b & 255) * t);
    return (r << 16) | (g << 8) | bl;
  }
  /** Line pictograms: 0 pass, 1 shot, 2 through, 3 sprint, 4 cross, 10.. defence. */
  private static void icon(UFGMobileScene.Surface s, int kind, float x, float y, float k, int c,
      float w) {
    switch (kind) {
      case 0: // pass: arrow to a team-mate
        s.line(x - k, y, x + k * .8f, y, c, w);
        chevron(s, x + k * .55f, y, k * .9f, 0, c, w);
        break;
      case 1: { // shot: a struck ball with speed lines
        s.stroke(x - k * .05f, y - k * .6f, k * 1.2f, k * 1.2f, k * .6f, c, w);
        s.circle(x + k * .55f, y, k * .22f, c);
        for (int n = -1; n <= 1; n++)
          s.line(x - k * (1.15f - Math.abs(n) * .2f), y + n * k * .38f, x - k * .3f,
              y + n * k * .38f, c, w * .8f);
        break;
      }
      case 2: // through ball: double arrow
        s.line(x - k, y, x + k * .3f, y, c, w);
        chevron(s, x + k * .1f, y, k * .8f, 0, c, w);
        chevron(s, x + k * .75f, y, k * .8f, 0, c, w);
        break;
      case 3: // sprint: bold double chevron
        chevron(s, x - k * .35f, y, k * 1.05f, 0, c, w * 1.25f);
        chevron(s, x + k * .45f, y, k * 1.05f, 0, c, w * 1.25f);
        break;
      case 4: // cross: arc
        s.arcFrom(x, y + k * .7f, k * 1.0f, -160, 140, c, w);
        chevron(s, x + k * .9f, y + k * .35f, k * .6f, 60, c, w);
        break;
      case 10: // switch: circular arrows
        s.arcFrom(x, y, k * .8f, -200, 150, c, w);
        s.arcFrom(x, y, k * .8f, -20, 150, c, w);
        chevron(s, x + k * .75f, y - k * .3f, k * .5f, 90, c, w);
        chevron(s, x - k * .75f, y + k * .3f, k * .5f, -90, c, w);
        break;
      case 11: // slide tackle: low sweep
        s.line(x - k, y + k * .5f, x + k, y + k * .5f, c, w);
        s.line(x - k * .6f, y - k * .4f, x + k * .4f, y + k * .5f, c, w);
        break;
      case 12: // jockey: shield
        s.line(x - k * .7f, y - k * .6f, x + k * .7f, y - k * .6f, c, w);
        s.line(x - k * .7f, y - k * .6f, x - k * .6f, y + k * .1f, c, w);
        s.line(x + k * .7f, y - k * .6f, x + k * .6f, y + k * .1f, c, w);
        s.line(x - k * .6f, y + k * .1f, x, y + k * .8f, c, w);
        s.line(x + k * .6f, y + k * .1f, x, y + k * .8f, c, w);
        break;
      default: // press: target
        s.stroke(x - k * .8f, y - k * .8f, k * 1.6f, k * 1.6f, k * .8f, c, w);
        s.circle(x, y, k * .22f, c);
        s.line(x - k * 1.1f, y, x - k * .8f, y, c, w);
        s.line(x + k * .8f, y, x + k * 1.1f, y, c, w);
        break;
    }
  }
  // 2027.56 the gauge of the cannon ("Удар" pulled to the side, UFGGestureState.cannonCharge): ten
  // slanted cells over the button that light up one after another from gold to red-hot, no zone to
  // miss - the more, the harder. The full gauge glows.
  private static final int CANNON_CELLS = 10;
  static int cannonColor(float at) {
    int g = Math.round(214 - 134 * at), b = Math.round(92 - 52 * at);
    return 0xffff0000 | g << 8 | b;
  }
  private static void cannonGauge(UFGMobileScene.Surface s, float cx, float cy, float r0, float u, float p) {
    float bw = r0 * 3.5f, bh = Math.max(11, u * .026f), bx = cx + r0 * 1.05f - bw, by = cy - bh / 2;
    boolean full = p >= .995f;
    float pad = bh * .42f, ts = Math.max(12, u * .025f), lean = bh * .38f;
    s.rect(bx - pad * 1.6f, by - pad - ts * 1.25f, bw + pad * 3.2f, bh + pad * 2 + ts * 1.25f, bh * .55f, 0xb00a0f18);
    if (full)
      s.rect(bx - pad, by - pad * .6f, bw + pad * 2, bh + pad * 1.2f, bh * .5f, 0x50ff6a2a);
    float gap = bw * .012f, cell = (bw - lean - gap * (CANNON_CELLS - 1)) / CANNON_CELLS;
    for (int i = 0; i < CANNON_CELLS; i++) {
      float x = bx + i * (cell + gap), lit = Math.max(0, Math.min(1, p * CANNON_CELLS - i));
      float[] xs = {x + lean, x + lean + cell, x + cell, x}, ys = {by, by, by + bh, by + bh};
      s.shade(xs, ys, 0x2effffff, 0x1affffff, false);
      if (lit > 0) {
        int c = cannonColor((i + .5f) / CANNON_CELLS), a = Math.round(255 * lit) << 24;
        s.shade(xs, ys, a | c & 0xffffff, a | cannonColor(Math.min(1, (i + 2.2f) / CANNON_CELLS)) & 0xffffff, false);
      }
    }
    s.text("ПУШКА", bx + lean, by - ts * .45f, ts, full ? 0xffffc9a0 : 0xffffffff, true);
    String kick = full ? "МАКС" : Math.round(p * 100) + "%";
    s.text(kick, bx + bw - s.measure(kick, ts, true), by - ts * .45f, ts, cannonColor(p), true);
  }
  private static int chargeColor(float power) {
    int from = power < .58f ? 0xffffffff : 0xffffc24a, to = power < .58f ? 0xffffc24a : 0xffff5a3c;
    float blend = power < .58f ? power / .58f : (power - .58f) / .42f;
    int r = Math.round(((from >> 16) & 255) * (1 - blend) + ((to >> 16) & 255) * blend);
    int g = Math.round(((from >> 8) & 255) * (1 - blend) + ((to >> 8) & 255) * blend);
    int b = Math.round((from & 255) * (1 - blend) + (to & 255) * blend);
    return 0xff000000 | (r << 16) | (g << 8) | b;
  }
  // 2027.11 minimap (eFootball-like): [count, ballX, ballY, then x, y, kind] from the native
  // render Put; kind 0 home, 1 away, 2 the controlled player. Set by UFGControls.
  // 2027.47 training (set by UFGTrainingOverlay): drills show no minimap / tactics (players are
  // parked beside the pitch); the free-kick / penalty drill shows only the pause button.
  static volatile boolean trainingDrill, trainingSwipe;
  static boolean radarShown;
  static float[] radar;
  static int radarHome = 0xffeff3f8, radarAway = 0xffe8453a;
  static void radar(UFGMobileScene.Surface s, UFGControlLayout l, float width, float height) {
    float u = l.unit, w = u * .27f, h = w * 68f / 105f, x = width / 2 - w / 2, y = height - h - u * .03f;
    s.rect(x, y, w, h, u * .008f, 0x70081018);
    s.stroke(x, y, w, h, u * .008f, 0x90ffffff, Math.max(1, u * .0014f));
    float cx = x + w / 2, cy = y + h / 2;
    s.line(cx, y, cx, y + h, 0x70ffffff, Math.max(1, u * .0012f));
    s.oval(cx - h * .14f, cy - h * .14f, h * .28f, h * .28f, 0x70ffffff, Math.max(1, u * .0012f));
    float bw = w * .15f, bh = h * .44f;
    s.stroke(x, cy - bh / 2, bw, bh, 0, 0x70ffffff, Math.max(1, u * .0012f));
    s.stroke(x + w - bw, cy - bh / 2, bw, bh, 0, 0x70ffffff, Math.max(1, u * .0012f));
    int n = Math.min((int) radar[0], (radar.length - 3) / 3);
    float dot = u * .0075f;
    for (int i = 0; i < n; i++) {
      float px = cx + radar[3 + i * 3] / 55f * w / 2, py = cy - radar[4 + i * 3] / 36f * h / 2;
      int kind = (int) radar[5 + i * 3];
      if (kind == 2) {
        s.circle(px, py, dot * 1.9f, 0xff20d0ff);
        s.circle(px, py, dot * 1.2f, radarHome);
      } else
        s.circle(px, py, dot, kind == 0 ? radarHome : radarAway);
    }
    s.circle(cx + radar[1] / 55f * w / 2, cy - radar[2] / 36f * h / 2, dot * .8f, 0xffffd640);
  }
  // 2027.6 in-match tactics ("..." next to pause). Set by UFGControls; off in previews.
  static boolean tacticsShown, tacticsOpen;
  static int tacticsCall = 1;
  static long tacticsAt;
  static final String[] TACTICS = {"Оборона", "Баланс", "Атака"};
  static final int[] TACTIC_TONES = {0xff2f6fd6, 0xff5f7186, 0xffd9483b};
  /** Light translucent rounded tile (eFootball top-right buttons). */
  static void tile(UFGMobileScene.Surface s, float x, float y, float r, boolean on) {
    float w = r * 2.3f, h = r * 1.5f;
    s.rect(x - w / 2, y - h / 2 + r * .06f, w, h, r * .28f, 0x30000000);
    s.rect(x - w / 2, y - h / 2, w, h, r * .28f, on ? 0xe0505a68 : 0xb8e8ebf0);
  }
  static void tactics(UFGMobileScene.Surface s, UFGControlLayout l, float width, long now) {
    float u = l.unit, r = l.pauseRadius, tx = l.tacticsX(), ty = l.pauseY;
    tile(s, tx, ty, r, tacticsOpen);
    // Tactics icon: a blue and a red arrow facing each other (attack / defence).
    s.polygon(new float[] {tx - r * .55f, tx - r * .05f, tx - r * .05f},
        new float[] {ty, ty - r * .34f, ty + r * .34f}, 0xff2f8fe8);
    s.polygon(new float[] {tx + r * .55f, tx + r * .05f, tx + r * .05f},
        new float[] {ty, ty - r * .34f, ty + r * .34f}, 0xffe8453a);
    if (tacticsOpen) {
      float x = l.rowX(), w = l.rowWidth(), h = l.rowHeight(), size = h * .36f;
      s.rect(x - u * .012f, l.rowY(0) - u * .012f, w + u * .024f,
          l.rowY(2) + h - l.rowY(0) + u * .024f, u * .03f, 0xe0071120);
      for (int i = 0; i < 3; i++) {
        float y = l.rowY(i);
        boolean on = tacticsCall == i;
        s.rect(x, y, w, h, u * .025f, on ? TACTIC_TONES[i] : 0x22ffffff);
        s.circle(x + h * .48f, y + h / 2, h * .13f, on ? 0xffffffff : TACTIC_TONES[i]);
        s.text(TACTICS[i], x + h * .9f, y + h / 2 + size * .36f, size, 0xffffffff, on);
      }
    } else if (tacticsAt > 0 && now - tacticsAt < 2500) {
      String text = "Указание: " + TACTICS[tacticsCall];
      float size = u * .03f, tw = s.measure(text, size, true) + size * 2.4f;
      s.rect((width - tw) / 2, ty - size, tw, size * 2.1f, size, TACTIC_TONES[tacticsCall]);
      s.text(text, (width - tw) / 2 + size * 1.2f, ty + size * .38f, size, 0xffffffff, true);
    }
  }
  // 2027.33 aimed corner: 0 = none, 1 = flag camera, 2 = broadcast view (set by UFGControls).
  static int cornerView;
  static void cornerView(UFGMobileScene.Surface s, UFGControlLayout l) {
    // 2027.48: the same white button as the training HUD (UFGTrainingOverlay), no hint line.
    float u = l.unit, x = l.rowX(), y = l.rowY(0), w = l.rowWidth(), h = l.rowHeight();
    float size = h * .34f, cx = x + h * .55f, cy = y + h / 2, k = h * .22f;
    final int blue = 0xff1f7cf2;
    s.rect(x, y + h * .05f, w, h, k, 0x30000000);
    s.rect(x, y, w, h, k, 0xf7ffffff);
    // camera icon
    s.rect(cx - h * .22f, cy - h * .14f, h * .32f, h * .28f, h * .05f, blue);
    s.polygon(new float[] {cx + h * .10f, cx + h * .26f, cx + h * .26f},
        new float[] {cy, cy - h * .13f, cy + h * .13f}, blue);
    String label = "Смена вида";
    s.text(label, x + (w + h * .6f - s.measure(label, size, true)) / 2, cy + size * .36f, size, blue,
        true);
  }
  // Per-button press/release times for the capsule animation (UI thread only).
  private static final long[] pressedAt = new long[4], releasedAt = new long[4];
  private static final boolean[] wasDown = new boolean[4];
  static boolean animating;
  static float Squish(int i, boolean down, long now) {
    if (now == 0)
      return down ? .88f : 1f;  // static renders (tests, previews)
    if (down != wasDown[i]) {
      wasDown[i] = down;
      if (down)
        pressedAt[i] = now;
      else
        releasedAt[i] = now;
    }
    if (down) {
      float t = Math.min(1, (now - pressedAt[i]) / 70f);
      if (t < 1)
        animating = true;
      return 1 - .12f * (1 - (1 - t) * (1 - t));
    }
    float t = (now - releasedAt[i]) / 260f;
    if (releasedAt[i] == 0 || t >= 1)
      return 1;
    animating = true;
    // from .88 back to 1 with a damped overshoot (a ball springing back)
    return 1 - .12f * (float) (Math.exp(-5 * t) * Math.cos(t * 9.5f));
  }
  /** 2027.60: which way the ball will bend: both ways small and pale, the chosen one bright. */
  private static void bend(UFGMobileScene.Surface s, float x, float y, float r, int flags, float weight) {
    boolean full = (flags & UFGGestureState.FULL_CURL_FLAG) != 0;
    for (int side = -1; side <= 1; side += 2) {
      boolean on = (flags & (side < 0 ? UFGGestureState.BEND_LEFT_FLAG : UFGGestureState.BEND_RIGHT_FLAG)) != 0;
      float size = r * (on ? full ? .86f : .70f : .50f), start = x + side * r * .10f;
      int color = on ? 0xffffd66b : 0x90ffffff;
      // A quarter of a circle: up from the button and away to the side.
      float cx = start + side * size;
      s.arcFrom(cx, y, size, side < 0 ? 0 : 180, side < 0 ? -78 : 78, color, weight * (on ? 3.4f : 2f));
      float end = (float) Math.toRadians(side < 0 ? -78 : 258);
      chevron(s, cx + (float) Math.cos(end) * size, y + (float) Math.sin(end) * size, r * .11f,
          side < 0 ? 188 : -8, color, weight * (on ? 3.4f : 2f));
    }
  }
  static void draw(UFGMobileScene.Surface s, UFGControlLayout l, UFGGestureState state, float width,
      float height) {
    draw(s, l, state, width, height, false, false, 0);
  }
  static void draw(UFGMobileScene.Surface s, UFGControlLayout l, UFGGestureState state, float width,
      float height, boolean pauseHeld, boolean defending, float power) {
    draw(s, l, state, width, height, pauseHeld, defending, false, power);
  }
  static void draw(UFGMobileScene.Surface s, UFGControlLayout l, UFGGestureState state, float width,
      float height, boolean pauseHeld, boolean defending, boolean clearance, float power) {
    draw(s, l, state, width, height, pauseHeld, defending, clearance, power, 0);
  }
  static void draw(UFGMobileScene.Surface s, UFGControlLayout l, UFGGestureState state, float width,
      float height, boolean pauseHeld, boolean defending, boolean clearance, float power,
      long now) {
    animating = false;
    float u = l.unit, weight = Math.max(1, u * .0016f);
    if (trainingSwipe) {
      // 2027.47 free-kick / penalty drill: the shot is drawn with a swipe, so only pause stays.
      float pr = l.pauseRadius;
      tile(s, l.pauseX, l.pauseY, pr, pauseHeld);
      s.rect(l.pauseX - pr * .30f, l.pauseY - pr * .36f, pr * .18f, pr * .72f, pr * .05f,
          pauseHeld ? 0xffffffff : 0xff3a4250);
      s.rect(l.pauseX + pr * .12f, l.pauseY - pr * .36f, pr * .18f, pr * .72f, pr * .05f,
          pauseHeld ? 0xffffffff : 0xff3a4250);
      return;
    }
    UFGGameCanvas glass = s instanceof UFGGameCanvas ? (UFGGameCanvas) s : null;
    if (glass != null)
      glass.solid = UFGControlStyle.solid();
    float ox = state.stickActive() ? state.originX : l.stickX,
          oy = state.stickActive() ? state.originY : l.stickY;
    // 2026.21.8 joystick (eFootball idiom): dark translucent pad, large glossy white knob.
    s.circle(ox, oy, l.stickRadius, 0x46000000);
    s.arcFrom(ox, oy, l.stickRadius, 0, 360, 0x30ffffff, weight * 1.2f);
    if (state.stickActive() && Math.hypot(state.x, state.y) > .08f) {
      float degrees = (float) Math.toDegrees(Math.atan2(state.y, state.x));
      s.arcFrom(ox, oy, l.stickRadius * .97f, degrees - 28, 56, 0xb0ffffff, weight * 3f);
    }
    float px = ox + state.x * l.stickRadius * .55f, py = oy + state.y * l.stickRadius * .55f,
          rPuck = l.stickRadius * .58f;  // 2027.11: the big white eFootball knob
    s.circle(px, py + rPuck * .10f, rPuck * 1.04f, 0x40000000);
    s.circle(px, py, rPuck, 0xffd9dee3);
    s.circle(px, py - rPuck * .08f, rPuck * .90f, 0xfff4f6f8);
    s.circle(px - rPuck * .22f, py - rPuck * .30f, rPuck * .34f, 0x70ffffff);
    for (int i = 0; i < l.x.length; i++) {
      int action = UFGControlLayout.action(i, defending, clearance);
      boolean down = state.pressed(action), flick = !defending && i == 0 && state.loft();
      float x = l.x[i], y = l.y[i], r0 = l.radius[i];
      boolean blue = down && !defending && state.mode(action) == 3;
      // 2026.21.8 buttons in the eFootball idiom (from the reference video): glossy translucent
      // green discs with a darker rim, white caption, small white swipe ticks. Held buttons
      // darken and sink. Text only - the captions change with the situation.
      // 2027.16 "air capsule" buttons: a pressed button sinks in quickly (70 ms) like a soft
      // ball under the thumb, and springs back with a small overshoot when released.
      float squish = Squish(i, down, now);
      float r = r0 * squish;
      float lift = (1 - squish) * r0;  // how deep the capsule is pressed
      int rim = down ? 0xe01d4a26 : 0xc8285e32;
      boolean cannon = !defending && down && action == UFGGestureState.SHOT && state.shotDragging();
      if (cannon)
        rim = 0xe07a2e12;
      int body = cannon ? 0xe0d8641f : blue ? 0xe03a7fb8 : (down ? 0xe02f6e3b : 0xbc4f9c5b);
      s.circle(x, y + r * .07f - lift * .3f, r * 1.05f, down ? 0x24000000 : 0x40000000);  // soft shadow
      s.circle(x, y, r, rim);
      boolean tackle = defending && i == 3 && tackleReady;  // 2027.60: a tap takes the ball now
      if (tackle || defending && i == 1 && slideReady) {
        body = down ? 0xe0b06a12 : 0xe8f0981e;
        s.arcFrom(x, y, r * 1.10f, 0, 360, 0xd8ffd66b, weight * 3.2f);
      }
      s.circle(x, y, r * .90f, body);
      // glass dome: a broad sheen and a small sharp highlight, dimmer while pressed
      s.circle(x, y - r * .30f, r * .62f, down ? 0x14ffffff : 0x22ffffff);
      s.circle(x - r * .26f, y - r * .40f, r * .22f, down ? 0x18ffffff : 0x46ffffff);
      s.circle(x, y + r * .48f, r * .40f, down ? 0x18000000 : 0x10000000);  // inner bottom shade
      if (down)  // a light ring where the thumb meets the capsule
        s.arcFrom(x, y, r * .95f, 0, 360, 0x50ffffff, weight * 2f);
      s.arcFrom(x, y, r * .90f, -160, 140, down ? 0x30ffffff : 0x5cffffff, weight * 1.2f);
      int tick = down ? 0x90ffffff : 0xd8ffffff;
      if (i == 3) {
        chevron(s, x - r * .78f, y, r * .07f, 180, tick, weight * 1.5f);
        if (defending) {  // 2027.6: drag up = a second player joins the press
          chevron(s, x, y - r * .78f, r * .07f, -90, tick, weight * 1.5f);
          float hs = Math.max(u * .012f, r * .16f);
          String hint = "вверх: вдвоём";
          s.text(hint, x - s.measure(hint, hs, true) / 2, y - r * 1.14f, hs,
              down && state.mode(action) == 1 ? 0xffffd66b : 0xc8ffffff, true);
        }
      } else if (i == 2 || !defending) {
        chevron(s, x, y - r * .78f, r * .075f, -90, tick, weight * 1.5f);
        chevron(s, x, y + r * .78f, r * .075f, 90, tick, weight * 1.5f);
        if (!defending) {  // 2027.11: four swipe ticks, as on the eFootball buttons
          int side = i == 1 && !clearance ? 0xf0ffc24a : tick;  // 2027.56: to the side = the cannon
          chevron(s, x - r * .78f, y, r * .075f, 180, side, weight * 1.5f);
          chevron(s, x + r * .78f, y, r * .075f, 0, side, weight * 1.5f);
        }
      }
      if (defending && i == 2) {  // swipe down = keeper rush
        float hs = Math.max(u * .012f, r * .17f);
        String hint = "вратарь";
        s.text(hint, x - s.measure(hint, hs, true) / 2, y + r * 1.22f + hs * .35f, hs,
            down && state.mode(action) == 2 ? 0xffffd66b : 0xc8ffffff, true);
      }
      String text = flick ? (clearance ? "Вынос" : "Навес") : (defending ? DEFENSE[i] : LABELS[i]);
      if (cannon)
        text = "Пушка";
      int curl = !defending && down && action == UFGGestureState.SHOT ? state.curl() : -1;
      if (curl >= 0)
        text = "Закрутка";
      else if (!defending && down && action == UFGGestureState.SHOT && state.mode(action) == 1)
        text = "Парашют";
      if (tackle)
        text = "Отбор";
      float size = Math.min(u * .028f, r * .38f);  // 2027.11: bolder captions
      String[] lines = text.length() > 9 && text.contains(" ")
          ? new String[] {text.substring(0, text.lastIndexOf(' ')), text.substring(text.lastIndexOf(' ') + 1)}
          : text.length() > 9 ? new String[] {text.substring(0, 7) + "-", text.substring(7)}
                              : new String[] {text};
      if (lines.length > 1)
        size *= .82f;
      for (String line : lines)
        while (s.measure(line, size, true) > r * 1.5f && size > u * .014f) size -= u * .001f;
      float lineH = size * 1.15f, top = y - (lines.length - 1) * lineH / 2 + size * .36f;
      for (int k = 0; k < lines.length; k++)
        s.text(lines[k], x - s.measure(lines[k], size, true) / 2, top + k * lineH, size, 0xfaffffff,
            true);
      if (!defending && down
          && (action == UFGGestureState.SHOT || action == UFGGestureState.CLEAR
              || action == UFGGestureState.THROUGH || action == UFGGestureState.PASS)) {
        float shown = Math.max(0, Math.min(1, now == 0 ? power : state.power(action, now)));
        s.arcFrom(x, y, r0 * 1.10f, 0, 360, 0x40000000, Math.max(3, u * .0075f));
        s.arc(x, y, r0 * 1.10f, 360 * shown, cannon ? cannonColor(shown) : blue ? 0xff7cc8ff : chargeColor(shown),
            Math.max(3, u * .0075f));
        if (cannon)
          cannonGauge(s, x, y - r0 * 1.62f, r0, u, shown);
        if (curl >= 0)
          bend(s, x, y - r0 * 1.32f, r0, curl, weight);
      }
    }
    if (glass != null)
      glass.solid = 1;
    // 2027.11 eFootball-style top-right buttons: light, translucent rounded tiles.
    float r = l.pauseRadius;
    tile(s, l.pauseX, l.pauseY, r, pauseHeld);
    s.rect(l.pauseX - r * .30f, l.pauseY - r * .36f, r * .18f, r * .72f, r * .05f,
        pauseHeld ? 0xffffffff : 0xff3a4250);
    s.rect(l.pauseX + r * .12f, l.pauseY - r * .36f, r * .18f, r * .72f, r * .05f,
        pauseHeld ? 0xffffffff : 0xff3a4250);
    if (radarShown && radar != null && !trainingDrill)
      radar(s, l, width, height);
    if (tacticsShown && !trainingDrill)
      tactics(s, l, width, now);
    if (cornerView != 0 && !tacticsOpen)
      cornerView(s, l);
  }
}
