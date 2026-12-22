// UFG_MODIFIED_NOTICE: UFG Football 2027 trailer UI test, 2026-12-22.
package org.libsdl.app;
import java.awt.Graphics2D;
import java.awt.image.BufferedImage;
import java.io.File;
import java.util.ArrayList;
import java.util.List;
import javax.imageio.ImageIO;

/**
 * 2027.57: what is drawn over the trailer (UFGTrailerFilm), on screens of three shapes and in the
 * video: no words but the name of the game and of the five players, every cut of the opening behind
 * the closed curtain, no black transition, nothing over the football itself, the same layer on the
 * screen and in the video. Then the clock between two snapshots, the sound's corrections, the
 * quality while watching and recording. Usage: UFGTrailerUiTest <assets dir> <output dir>.
 */
public final class UFGTrailerUiTest {
  static void check(boolean ok, String message) {
    if (!ok)
      throw new AssertionError(message);
  }
  static final String[] STARS = {"Farrukh", "Abdujabborov", "Neymar", "Messi", "Ronaldo"};
  /** Notes the words that are drawn. */
  static final class Words extends UFGMobilePreview.Surface {
    final List<String> words = new ArrayList<>();
    Words(Graphics2D g, File assets) {
      super(g, assets);
    }
    @Override
    public void display(String text, float x, float y, float size, int color) {
      words.add(text);
      super.display(text, x, y, size, color);
    }
    @Override
    public void displayShade(String text, float x, float y, float size, int from, int to) {
      words.add(text);
      super.displayShade(text, x, y, size, from, to);
    }
    @Override
    public void text(String text, float x, float y, float size, int color, boolean bold) {
      words.add(text);
      super.text(text, x, y, size, color, bold);
    }
  }
  static File assets;
  static BufferedImage draw(UFGTrailerFilm film, int w, int h, float ms, List<String> words) {
    BufferedImage image = new BufferedImage(w, h, BufferedImage.TYPE_INT_ARGB);
    Graphics2D g = image.createGraphics();
    g.setRenderingHint(java.awt.RenderingHints.KEY_ANTIALIASING, java.awt.RenderingHints.VALUE_ANTIALIAS_ON);
    g.setRenderingHint(java.awt.RenderingHints.KEY_TEXT_ANTIALIASING, java.awt.RenderingHints.VALUE_TEXT_ANTIALIAS_ON);
    float unit = h / UFGMobileScene.BASE_HEIGHT;
    g.scale(unit, unit);
    Words surface = new Words(g, assets);
    film.draw(surface, w / unit, UFGMobileScene.BASE_HEIGHT, ms);
    if (words != null)
      words.addAll(surface.words);
    g.dispose();
    return image;
  }
  /** Is every point of the picture (between the bars) covered? */
  static boolean closed(BufferedImage image) {
    final int w = image.getWidth(), h = image.getHeight();
    for (int y = 2; y < h; y += 23)
      for (int x = 1; x < w; x += 19)
        if ((image.getRGB(x, y) >>> 24) < 250)
          return false;
    return true;
  }
  static float light(BufferedImage image) {
    long sum = 0;
    int n = 0;
    for (int y = image.getHeight() / 4; y < image.getHeight() * 3 / 4; y += 17)
      for (int x = 3; x < image.getWidth(); x += 17, n++) {
        int c = image.getRGB(x, y);
        sum += ((c >> 16) & 255) + ((c >> 8) & 255) + (c & 255);
      }
    return sum / (3f * n);
  }
  public static void main(String[] args) throws Exception {
    assets = new File(args[0]);
    File out = new File(args[1]);
    out.mkdirs();
    UFGTrailerFilm film = new UFGTrailerFilm();
    film.set(null, STARS);
    final int[] plan = film.plan;
    final int[][] sizes = {{2400, 1080}, {1600, 720}, {1280, 800}, {1920, 1080}};
    List<Integer> cuts = new ArrayList<>();
    for (int cut : UFGTrailerFilm.CURTAINS)
      cuts.add(cut);
    cuts.add(plan[UFGTrailerFilm.TITLE]);
    cuts.add(plan[UFGTrailerFilm.ATTACK]);
    for (int[] size : sizes)
      for (int cut : cuts)
        for (int off = -33; off <= 33; off += 33) {  // a frame of the screen earlier or later
          BufferedImage image = draw(film, size[0], size[1], cut + off, null);
          check(closed(image), "curtain open at the cut " + cut + " " + size[0]);
          check(light(image) > 24, "a black transition at " + cut);
        }
    // Every word of the film.
    List<String> words = new ArrayList<>();
    for (int ms = 0; ms < plan[UFGTrailerFilm.END]; ms += 97)
      draw(film, 640, 288, ms, words);
    for (String word : words) {
      boolean known = "UFG".contains(word) || "FOOTBALL".equals(word) || "27".equals(word);
      for (String star : STARS)
        known |= star.toUpperCase(java.util.Locale.ROOT).equals(word);
      check(known, "a word too many: " + word);
    }
    for (String star : STARS)
      check(words.contains(star.toUpperCase(java.util.Locale.ROOT)), "no name: " + star);
    check(words.contains("FOOTBALL") && words.contains("27"), "the name of the game");
    // The football is not covered, neither on the screen nor in the video.
    for (int ms = plan[UFGTrailerFilm.ATTACK] + 400; ms < plan[UFGTrailerFilm.LAST]; ms += 500) {
      check(!film.visible(ms), "something over the football at " + ms);
      check((draw(film, 960, 432, ms, null).getRGB(480, 216) >>> 24) == 0, "the picture is free at " + ms);
    }
    check(film.moving(plan[UFGTrailerFilm.LAST] - 30) && !film.moving(40000), "drawn at full rate only when needed");
    check(film.frames() == Math.round(plan[UFGTrailerFilm.END] * .06f), "frames of the video");
    final float[] shown = {700, 2600, 3480, 8720, 8800, 8930, 23900, 25600, 31720, 32400, 33120, plan[7] + 260, plan[7] + 1900};
    for (int i = 0; i < shown.length; i++) {
      ImageIO.write(draw(film, 1600, 720, shown[i], null), "png", new File(out, String.format("trailer_%02d.png", i)));
    }
    ImageIO.write(draw(film, 1920, 1080, 2600, null), "png", new File(out, "video_title.png"));
    question(out);
    clock();
    sound();
    quality();
    System.out.println("PASS UFGTrailerUiTest " + cuts.size() + " cuts x " + sizes.length + " shapes, "
        + words.size() + " words, " + film.frames() + " frames");
  }
  /** The question before the trailer and the bar while it is recorded. */
  static void question(File out) throws Exception {
    UFGMobileScene scene = new UFGMobileScene();
    UFGMobileModel m = UFGMobilePreview.model();
    m.kind = "settings";
    m.showAbout = true;
    scene.trailerAsk = true;
    for (int pass = 0; pass < 2; pass++) {
      BufferedImage image = new BufferedImage(1600, 720, BufferedImage.TYPE_INT_ARGB);
      Graphics2D g = image.createGraphics();
      g.scale(1.2, 1.2);
      scene.render(new UFGMobilePreview.Surface(g, assets), m, 1600 / 1.2f, 600);
      g.dispose();
      ImageIO.write(image, "png", new File(out, pass == 0 ? "ask.png" : "recording.png"));
      if (pass == 0) {
        int answers = 0;
        for (UFGMobileScene.Hit hit : scene.hits)
          answers += "local.trailer".equals(hit.id) ? 1 : 0;
        check(answers == 3 && scene.hits.size() == 3, "record, watch, cancel - nothing else can be pressed");
        m.kind = "trailer";
        m.trailerRecording = true;
        m.trailerPlan = new UFGTrailerFilm().plan;
        m.trailerMs = 30000;
        scene.trailerAsk = false;
      } else {
        check(scene.hits.size() == 1 && scene.hits.get(0).id.equals("local.trailerStop"), "the recording can be stopped");
        m.trailerRecording = false;
        scene.render(new UFGMobilePreview.Surface(image.createGraphics(), assets), m, 1333, 600);
        check(scene.hits.isEmpty(), "a clean film while it is watched");
      }
    }
  }
  static void clock() {
    UFGTrailerFilm.Clock clock = new UFGTrailerFilm.Clock();
    float before = -1, worst = 0;
    java.util.Random random = new java.util.Random(27);
    int snapshot = 0;
    long at = 1000;
    for (long now = 1000; now < 21000; now += 16 + random.nextInt(2)) {
      if (now - at > 100 + random.nextInt(40)) {  // the native side tells its time now and then
        at = now;
        snapshot = (int) (now - 1000) - random.nextInt(18);
      }
      float ms = clock.tick(now, snapshot, at, true);
      check(ms >= before, "the film never runs back");
      if (before >= 0 && now > 1300)
        worst = Math.max(worst, Math.abs(ms - before - 16.5f));
      before = ms;
    }
    check(worst < 6, "even steps, worst " + worst);
    check(Math.abs(before - 20000) < 40, "in time after 20 s: " + before);
    float still = clock.tick(21100, 20000, 21000, false);
    check(Math.abs(clock.tick(21900, 20000, 21000, false) - still) < 5, "a stopped film stands");
  }
  static void sound() {
    check(UFGTrailerMusic.correction(5000, 5080, 9000) < 0, "close enough");
    check(UFGTrailerMusic.correction(5000, 5400, 9000) == 5400, "pulled back to the picture");
    check(UFGTrailerMusic.correction(5000, 5400, 300) < 0, "not again at once");
    check(UFGTrailerMusic.level(.5f) > .5f && UFGTrailerMusic.level(0) == 0 && UFGTrailerMusic.level(1) == 1, "levels");
    int[] wide = UFGFilmRecorder.picture(2400, 1080), tall = UFGFilmRecorder.picture(1920, 1200);
    check(wide[2] == 1920 && wide[3] == 864 && wide[1] == 108, "the whole width of the phone's picture");
    check(tall[3] == 1200 && tall[1] == -60, "a taller picture is centred");
    check(1920 / UFGTrailerFilm.SCOPE < wide[3], "the film's strip is filled");
  }
  static void quality() {
    UFGFilmMode film = new UFGFilmMode();
    check(film.surface(1) == 1 && film.engine(2) == 2 && film.fps(30) == 30, "off: the player's setting");
    check(film.start(1000, false) && !film.start(1200, false), "one change at the press");
    check(film.surface(0) == 0 && film.surface(2) == 2 && film.fps(30) == 60, "watched: own quality, 60 fps");
    check(film.start(1300, true) && film.surface(0) == 2 && film.engine(1) == 2, "recorded: the best");
    check(!film.screen("settings", 2000) && !film.screen("loading", 3000), "still loading");
    check(!film.screen("trailer", 9000) && film.on(), "the film");
    check(film.screen("settings", 70000) && !film.on(), "the menu is back");
    check(!film.screen("home", 71000) && film.surface(1) == 1, "restored once");
    film.start(1000, true);
    check(film.screen("home", 200000), "a press that led nowhere is forgotten");
  }
}
