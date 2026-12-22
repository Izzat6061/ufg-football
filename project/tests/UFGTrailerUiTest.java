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
        {1, 1, 1}, {.4f, 0, 0}, {1, 0, 0}, {0, 0, 0}, {.6f, 2, .8f}, {1, 2, 1},
        // 2027.56: the match, the line on black, the five stars
        {0, 3, 1}, {1, 4, 1}, {0, 10, 1}, {0, 11, 1}, {0, 12, .5f}, {0, 13, 1}, {0, 14, 1}};
    final String[] names = {"Farrukh", "Abdujabborov", "Neymar Jr", "Lionel Messi", "Cristiano Ronaldo"};
    int index = 0;
    for (float[] s : states) {
      UFGMobileModel m = UFGMobilePreview.model();
      m.kind = "trailer";
      m.trailerBlack = s[0];
      m.trailerCard = (int) s[1];
      m.trailerCardAlpha = s[2];
      m.trailerName = s[1] >= 10 ? names[(int) s[1] - 10] : "";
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
    music();
    film();
    System.out.println("PASS UFGTrailerUiTest " + index + " trailer states x 3 screen shapes");
  }
  /** The three pieces: one start each, the old one fades, the menu's own level is respected. */
  static void music() {
    UFGTrailerScore score = new UFGTrailerScore();
    check(!score.step(0, .5f, .1f) && score.silent(), "no trailer, no music");
    check(score.step(1, .5f, .1f), "the opening starts");
    check(!score.step(1, .5f, .1f), "... once");
    check(Math.abs(score.volume[0] - .75f) < 1e-6, "louder than in the menu");
    check(score.step(2, .5f, .1f) && score.volume[1] > .7f, "the move starts at once");
    check(score.volume[0] > 0 && score.volume[0] < .75f, "the opening goes under it");
    for (int i = 0; i < 6; i++)
      score.step(2, .5f, .1f);
    check(score.volume[0] == 0, "... and is gone");
    check(score.step(3, .5f, .1f), "the goal");
    check(!score.silent(), "still playing");
    for (int i = 0; i < 6; i++)
      score.step(0, .5f, .1f);
    check(score.silent(), "back in the menu: silence");
    score.step(1, 0, .1f);
    check(score.volume[0] == 0, "music switched off stays off");
    check(UFGTrailerScore.level(1) == 1 && UFGTrailerScore.level(-1) == 0, "level within 0..1");
    check(UFGTrailerScore.seek(1, 120) == 0 && UFGTrailerScore.seek(1, 5000) == 5000
        && UFGTrailerScore.seek(2, 5000) == 0, "only the opening follows the clock");
  }
  /** One quality step up while the film runs, the player's own setting after it. */
  static void film() {
    UFGFilmMode film = new UFGFilmMode();
    check(film.surface(1) == 1 && film.engine(2) == 2, "off: the player's setting");
    check(film.start(1000) && !film.start(1200), "one change at the press");
    check(film.surface(0) == 1 && film.surface(1) == 2 && film.surface(2) == UFGFilmMode.DISPLAY, "a step up");
    check(film.engine(2) == 2 && film.engine(0) == 1, "the engine knows three tiers");
    check(!film.screen("settings", 2000) && !film.screen("loading", 3000), "still loading");
    check(!film.screen("trailer", 9000) && film.on(), "the film");
    check(film.screen("home", 70000) && !film.on(), "the menu is back");
    check(!film.screen("home", 71000) && film.surface(1) == 1, "restored once");
    film.start(1000);
    check(film.screen("home", 200000), "a press that led nowhere is forgotten");
    int[] own = UFGRenderBudget.calculate(3120, 1440, UFGFilmMode.DISPLAY);
    check(own[0] == 3120 && own[1] == 1440, "the display's own pixels");
    int[] wide = UFGRenderBudget.calculate(3840, 2160, UFGFilmMode.DISPLAY);
    check(wide[1] <= 1440 && wide[0] <= 3200, "but never more than 1440 lines");
  }
}
