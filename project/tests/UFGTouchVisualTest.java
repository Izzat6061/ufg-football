// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.awt.*;
import java.awt.geom.Path2D;
import java.awt.image.BufferedImage;
import java.io.File;
import java.util.*;
import javax.imageio.ImageIO;

/** Exercises the production JNI geometry recorder, retained state and score renderer. */
public final class UFGTouchVisualTest {
  static void check(boolean value, String message) {
    if (!value)
      throw new AssertionError(message);
  }
  static final int[] COLORS = {0xff269bff, 0xfff26b26, 0xfff7c625, 0xff2ce66b};
  static boolean color(UFGGameCanvas canvas, int c) {
    for (int i = 0; i < canvas.count; i += 6)
      if (Math.abs(canvas.vertices[i + 2] - ((c >> 16) & 255) / 255f) < .0001f
          && Math.abs(canvas.vertices[i + 3] - ((c >> 8) & 255) / 255f) < .0001f
          && Math.abs(canvas.vertices[i + 4] - (c & 255) / 255f) < .0001f
          && Math.abs(canvas.vertices[i + 5] - (c >>> 24) / 255f) < .0001f)
        return true;
    return false;
  }
  static UFGGestureState state(UFGControlLayout layout, int mask, boolean defending, int mode) {
    UFGGestureState state = new UFGGestureState();
    state.down(10, UFGGestureState.STICK, layout.stickX, layout.stickY, 1000);
    state.move(10, layout.stickX + layout.stickRadius * .33f,
        layout.stickY - layout.stickRadius * .26f, layout.stickRadius);
    for (int i = 0; i < 4; i++)
      if ((mask & (1 << i)) != 0) {
        state.down(i, UFGControlLayout.action(i, defending, false), layout.x[i], layout.y[i], 1000);
        if (mode > 0)
          state.move(i, layout.x[i] + (mode == 3 ? layout.radius[i] : 0),
              layout.y[i]
                  + (mode == 1          ? -1
                            : mode == 2 ? 1
                                        : 0)
                      * layout.radius[i],
              layout.radius[i]);
      }
    return state;
  }
  static void geometry(Graphics2D g, UFGGameCanvas canvas, Font font) {
    for (int i = 0; i < canvas.count; i += 18) {
      Path2D triangle = new Path2D.Float();
      for (int v = 0; v < 3; v++) {
        int p = i + v * 6;
        if (v == 0)
          triangle.moveTo(canvas.vertices[p], canvas.vertices[p + 1]);
        else
          triangle.lineTo(canvas.vertices[p], canvas.vertices[p + 1]);
      }
      triangle.closePath();
      g.setColor(new Color(canvas.vertices[i + 2], canvas.vertices[i + 3], canvas.vertices[i + 4],
          canvas.vertices[i + 5]));
      g.fill(triangle);
    }
    for (int i = 0; i < canvas.labels.size(); i++) {
      int p = i * 7;
      g.setColor(new Color(
          canvas.texts[p + 3], canvas.texts[p + 4], canvas.texts[p + 5], canvas.texts[p + 6]));
      g.setFont(font.deriveFont(canvas.texts[p + 2]));
      g.drawString(canvas.labels.get(i), canvas.texts[p], canvas.texts[p + 1]);
    }
  }
  static void preview(File assets, File out, Font font, int width, int height, boolean defending,
      boolean down) throws Exception {
    BufferedImage image = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB);
    Graphics2D g = image.createGraphics();
    g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
    float scale = Math.min(width / 1200f, height / 675f), w = width / scale, h = height / scale;
    g.scale(scale, scale);
    g.setColor(new Color(0xff245e2a, true));
    g.fillRect(0, 0, (int) w, (int) h);
    UFGMobilePreview.Surface surface = new UFGMobilePreview.Surface(g, assets) {
      void font(float size, boolean bold) {
        g.setFont(font.deriveFont(size));
      }
    };
    UFGMobileScene scene = new UFGMobileScene();
    UFGMobileModel model = UFGMobilePreview.model();
    model.kind = "playing";
    model.actualMs = 22000;
    model.homeName = "RMA";
    model.awayName = "ARS";
    model.homeScore = 2;
    model.awayScore = 1;
    model.seconds = 1971;
    scene.render(surface, model, w, h);
    UFGControlLayout layout = new UFGControlLayout();
    layout.size(w, h);
    UFGGestureState state = down ? state(layout, 10, defending, 0) : new UFGGestureState();
    UFGGameCanvas canvas = new UFGGameCanvas(surface);
    canvas.begin(0, 0);
    UFGControlScene.draw(canvas, layout, state, w, h, false, defending, false, .7f, 1320);
    geometry(g, canvas, font);
    g.dispose();
    ImageIO.write(image, "png",
        new File(out,
            "controls_" + width + "x" + height + "_"
                + (defending   ? "defense"
                        : down ? "charge"
                               : "idle")
                + ".png"));
  }
  public static void main(String[] args) throws Exception {
    File assets = new File(args[0]), out = new File(args[1]);
    out.mkdirs();
    Font font =
        Font.createFont(Font.TRUETYPE_FONT, new File(assets, "media/fonts/ubuntu/Ubuntu-B.ttf"));
    Graphics2D g = new BufferedImage(8, 8, BufferedImage.TYPE_INT_ARGB).createGraphics();
    UFGMobilePreview.Surface metrics = new UFGMobilePreview.Surface(g, assets) {
      void font(float size, boolean bold) {
        g.setFont(font.deriveFont(size));
      }
    };
    int peak = 0, frames = 0;
    int[][] sizes = {{1280, 720}, {1280, 800}, {2340, 1080}, {1200, 900}};
    for (int[] size : sizes) {
      UFGControlLayout layout = new UFGControlLayout();
      layout.size(size[0], size[1]);
      // 2027.11 eFootball-like sizes: sprint .112 of the control unit.
      check(Math.abs(layout.radius[3] / layout.unit - .112f) < .00001f, "expanded sprint radius");
      for (int i = 0; i < 3; i++)
        check(Math.hypot(layout.x[i] - layout.x[3], layout.y[i] - layout.y[3])
                > 1.32f * (layout.radius[i] + layout.radius[3]),
            "sprint touch padding does not overlap slot " + i);
      for (int i = 0; i < 4; i++)
        check(layout.hit(layout.x[i], layout.y[i]) == i, "action mapping at center");
      for (int defense = 0; defense < 2; defense++)
        for (int mask = 0; mask < 16; mask++)
          for (int mode = 0; mode < 4; mode++)
            for (int hold : new int[] {0, 180, 320, 460, 750, 1600}) {
              UFGGestureState state = state(layout, mask, defense == 1, mode);
              UFGGameCanvas canvas = new UFGGameCanvas(metrics);
              canvas.begin(0, 0);
              UFGControlScene.draw(canvas, layout, state, size[0], size[1], true, defense == 1,
                  false, 1f, 1000 + hold);
              check(canvas.count > 0 && canvas.overflow == 0 && canvas.count % 18 == 0,
                  "bounded triangles with simultaneous gestures");
              check(canvas.count / 6 * 8 + canvas.labels.size() * 6 * 8 <= 196608,
                  "complete expanded GLES vertices fit native buffer");
              check(canvas.textCount == canvas.labels.size() * 7 && canvas.labels.size() >= 4
                      && canvas.labels.size() <= 12,
                  "bounded cached atlas labels (captions may wrap to two lines)");
              for (int i = 0; i < canvas.count; i++)
                check(Float.isFinite(canvas.vertices[i]), "finite production geometry");
              peak = Math.max(peak, canvas.count);
              frames++;
            }
      UFGGameCanvas idle = new UFGGameCanvas(metrics);
      idle.begin(0, 0);
      UFGControlScene.draw(idle, layout, new UFGGestureState(), size[0], size[1]);
      // 2026.21 eFootball-style controls: glossy green action discs with a dark rim.
      check(color(idle, 0xbc4f9c5b) && color(idle, 0xc8285e32), "green glossy action discs");
      check(color(idle, 0xfff4f6f8) && color(idle, 0xffd9dee3), "pearl joystick puck");
      UFGGameCanvas active = new UFGGameCanvas(metrics);
      active.begin(0, 0);
      UFGControlScene.draw(active, layout, state(layout, 0, false, 0), size[0], size[1]);
      check(color(active, 0xb0ffffff) && !color(idle, 0xb0ffffff),
          "direction arc only follows active tilted joystick");
      for (int screen = 0; screen < 3; screen++)
        preview(assets, out, font, size[0], size[1], screen == 2, screen != 0);
    }
    final Set<Integer> scoreColors = new HashSet<>();
    UFGMobileScene scene = new UFGMobileScene();
    UFGMobileModel model = UFGMobilePreview.model();
    model.kind = "playing";
    model.actualMs = UFGMobileModel.INTRO_MS + 1000;
    model.seconds = 1971;
    scene.render(new UFGMobilePreview.Surface(g, assets) {
      public void rect(float x, float y, float w, float h, float r, int c) {
        scoreColors.add(c);
      }
      public void text(String t, float x, float y, float z, int c, boolean bold) {
        scoreColors.add(c);
      }
    }, model, 1200, 675);
    // 2027.11 eFootball-style scoreboard: deep blue bar, yellow score and clock cells.
    check(scoreColors.contains(0xf2182a86) && scoreColors.contains(0xffffe11a),
        "eFootball scoreboard: blue bar and yellow score cells");
    g.dispose();
    System.out.println("PASS production touch visuals: " + frames
        + " multi-touch/flick/charge frames at four aspect ratios; peak " + peak
        + "/144000 Java floats, no overflow; full GLES payload <196608; sprint padding disjoint; cached atlas labels; active direction arc, pearl puck, green discs and TV scoreboard.");
  }
}
