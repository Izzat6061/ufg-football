// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.awt.*;
import java.awt.image.BufferedImage;
import java.io.*;
import java.util.*;
import javax.imageio.ImageIO;
public final class UFGClassicUiTest {
  static void check(boolean ok, String why) {
    if (!ok)
      throw new AssertionError(why);
  }
  public static void main(String[] args) throws Exception {
    File assets = new File(args[0]), out = new File(args[1]);
    out.mkdirs();
    for (int mode = 0; mode < 4; mode++) {
      BufferedImage image = new BufferedImage(1600, 900, BufferedImage.TYPE_INT_ARGB);
      Graphics2D g = image.createGraphics();
      g.scale(4 / 3f, 4 / 3f);
      g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
      final Set<String> text = new HashSet<>();
      UFGMobilePreview.Surface surface = new UFGMobilePreview.Surface(g, assets) {
        public void text(String s, float x, float y, float size, int c, boolean bold) {
          text.add(s);
          super.text(s, x, y, size, c, bold);
        }
      };
      surface.rect(0, 0, 1200, 675, 0, 0xff173a26);
      surface.text("UFG · CLASSIC · INTERFEYS PREVIEW", 28, 44, 19, 0xffeff7ff, true);
      UFGControlLayout layout = new UFGControlLayout();
      layout.size(1200, 675);
      UFGGestureState gesture = new UFGGestureState();
      if (mode >= 2) {
        gesture.down(1, UFGGestureState.PASS, 900, 500, 1000);
        gesture.move(1, 900, 420, 100);
      }
      UFGControlScene.draw(
          surface, layout, gesture, 1200, 675, false, mode == 1, mode == 3, 0, 1200);
      check(text.contains(mode == 1 ? "Курсор"
                    : mode == 2     ? "Навес"
                    : mode == 3     ? "Вынос"
                                    : "Удар"),
          "context label " + mode);
      check(layout.y[1] < layout.y[2] && layout.y[2] < layout.y[3] && layout.y[3] < layout.y[0],
          "current mobile diamond: shot, through, sprint, pass");
      g.dispose();
      ImageIO.write(image, "png",
          new File(out,
              new String[] {"UFG_22_Classic_attack.png", "UFG_23_Classic_defense.png",
                  "UFG_24_Classic_cross.png", "UFG_25_Classic_clearance.png"}[mode]));
    }
    System.out.println(
        "PASS four Classic attack/defense/cross/clearance contexts and actual production renderer labels");
  }
}
