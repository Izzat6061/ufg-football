// UFG_MODIFIED_NOTICE: UFG Football 2027 trailer UI test, 2026-12-12.
package org.libsdl.app;
import java.awt.Graphics2D;
import java.awt.image.BufferedImage;
import java.io.File;
import javax.imageio.ImageIO;

/**
 * 2027.27: the trailer screen at every stage of the film (title card, stadium, walk-out black,
 * live match under black, end card) renders without an exception, and the black the view now
 * draws over the whole window (UFGMobileView) comes from UFGMobileScene.trailerBlack with the
 * same extrapolation as before. Usage: UFGTrailerUiTest <assets dir> <output dir>.
 */
public final class UFGTrailerUiTest {
  static void check(boolean ok, String message) {
    if (!ok)
      throw new AssertionError(message);
  }
  public static void main(String[] args) throws Exception {
    File assets = new File(args[0]);
    File out = new File(args[1]);
    out.mkdirs();
    UFGMobileScene scene = new UFGMobileScene();
    float[][] states = {
        // black, card, card alpha
        {1, 1, 1}, {.4f, 0, 0}, {1, 0, 0}, {0, 0, 0}, {.6f, 2, .8f}, {1, 2, 1}};
    int index = 0;
    for (float[] s : states) {
      UFGMobileModel m = UFGMobilePreview.model();
      m.kind = "trailer";
      m.trailerBlack = s[0];
      m.trailerCard = (int) s[1];
      m.trailerCardAlpha = s[2];
      m.snapshotTime = 1000;
      scene.timeMs = 1000;
      check(Math.abs(scene.trailerBlack(m) - s[0]) < 1e-6, "black without extrapolation");
      m.trailerBlackRate = -.002f;
      scene.timeMs = 1100;  // 100 ms later: extrapolated, clamped to 0..1
      float black = scene.trailerBlack(m);
      check(black >= 0 && black <= 1 && black <= s[0] + 1e-6, "extrapolated black stays in range");
      scene.timeMs = 5000;  // never more than 150 ms of extrapolation
      check(Math.abs(scene.trailerBlack(m) - Math.max(0, s[0] - .3f)) < 1e-4, "150 ms cap");
      for (int[] size : new int[][] {{2400, 1080}, {1600, 720}, {1280, 800}}) {
        BufferedImage image = new BufferedImage(size[0], size[1], BufferedImage.TYPE_INT_ARGB);
        Graphics2D g = image.createGraphics();
        float scale = Math.min(size[0] / UFGMobileScene.BASE_WIDTH, size[1] / UFGMobileScene.BASE_HEIGHT);
        g.scale(scale, scale);
        scene.render(new UFGMobilePreview.Surface(g, assets), m, size[0] / scale, size[1] / scale);
        g.dispose();
        if (size[0] == 2400)
          ImageIO.write(image, "png", new File(out, "trailer_" + index + ".png"));
      }
      index++;
    }
    System.out.println("PASS UFGTrailerUiTest " + index + " trailer states x 3 screen shapes");
  }
}
