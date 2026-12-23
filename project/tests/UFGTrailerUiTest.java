// UFG_MODIFIED_NOTICE: UFG Football 2027 trailer UI test, 2026-12-22.
package org.libsdl.app;
import java.awt.Graphics2D;
import java.awt.image.BufferedImage;
import java.io.File;
import java.util.ArrayList;
import java.util.List;
import javax.imageio.ImageIO;

/**
 * What is drawn over the trailer (UFGTrailerFilm), on screens of three shapes and in the video: no
 * words but the name of the game and of the five players, the coloured backdrop only at the title
 * and at the last emblem (2027.57.1: it looked like a fault when it came again and again), nothing
 * over the football itself. Then the question, the player's picture and button, the copy for the
 * gallery, the clock between two snapshots, the sound's corrections and the frame rate of the live
 * trailer. Usage: UFGTrailerUiTest <assets dir> <output dir>.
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
    for (int[] size : sizes) {
      for (float ms : new float[] {40, 1500, plan[UFGTrailerFilm.TITLE], plan[UFGTrailerFilm.LAST] + 320, plan[UFGTrailerFilm.LAST] + 2500}) {
        BufferedImage image = draw(film, size[0], size[1], ms, null);
        check(closed(image), "the backdrop stands at " + ms + " " + size[0]);
        if (ms > 1000)
          check(light(image) > 24, "a coloured backdrop, not black, at " + ms);
      }
      // Every cut in between is a plain one: the picture is free on both sides of it.
      for (int cut : new int[] {8800, 11800, 14000, 18000, 20550, plan[UFGTrailerFilm.ATTACK]})
        for (int off = -340; off <= 340; off += 34) {
          BufferedImage image = draw(film, size[0], size[1], cut + off, null);
          check((image.getRGB(size[0] * 3 / 4, size[1] / 2) >>> 24) == 0, "something over the cut " + cut + " " + off);
        }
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
    for (int ms = plan[UFGTrailerFilm.ATTACK]; ms < plan[UFGTrailerFilm.LAST]; ms += 500) {
      check(!film.visible(ms), "something over the football at " + ms);
      check((draw(film, 960, 432, ms, null).getRGB(480, 216) >>> 24) == 0, "the picture is free at " + ms);
    }
    check(film.moving(plan[UFGTrailerFilm.LAST] - 30) && !film.moving(plan[UFGTrailerFilm.ATTACK] + 7000), "drawn at full rate only when needed");
    check(film.frames() == Math.round(plan[UFGTrailerFilm.END] * .06f), "frames of the video");
    final float[] shown = {700, 2600, 3480, 3560, 23900, 25600, 31700, 31900, plan[UFGTrailerFilm.LAST] + 160, plan[UFGTrailerFilm.LAST] + 1900};
    for (int i = 0; i < shown.length; i++) {
      ImageIO.write(draw(film, 1600, 720, shown[i], null), "png", new File(out, String.format("trailer_%02d.png", i)));
    }
    ImageIO.write(draw(film, UFGTrailerFilm.WIDTH, UFGTrailerFilm.HEIGHT, 2600, null), "png", new File(out, "video_title.png"));
    question(out);
    player(out);
    copy();
    clock();
    sound();
    quality();
    System.out.println("PASS UFGTrailerUiTest " + sizes.length + " shapes, "
        + words.size() + " words, " + film.frames() + " frames");
  }
  /** The question before the trailer; nothing of the game's own over the live trailer. */
  static void question(File out) throws Exception {
    UFGMobileScene scene = new UFGMobileScene();
    UFGMobileModel m = UFGMobilePreview.model();
    m.kind = "settings";
    m.showAbout = true;
    scene.trailerAsk = true;
    BufferedImage image = new BufferedImage(1600, 720, BufferedImage.TYPE_INT_ARGB);
    Graphics2D g = image.createGraphics();
    g.scale(1.2, 1.2);
    scene.render(new UFGMobilePreview.Surface(g, assets), m, 1600 / 1.2f, 600);
    g.dispose();
    ImageIO.write(image, "png", new File(out, "ask.png"));
    String answers = "";
    for (UFGMobileScene.Hit hit : scene.hits)
      answers += hit.id + "=" + hit.value + " ";
    check(answers.equals("local.trailer=watch local.trailer=save local.trailer= "), "watch, save, cancel - nothing else: " + answers);
    scene.trailerAsk = false;
    m.kind = "trailer";
    scene.render(new UFGMobilePreview.Surface(image.createGraphics(), assets), m, 1333, 600);
    check(scene.hits.isEmpty(), "a clean film");
  }
  /** The picture of the video on the screen and the button that a touch brings up. */
  static void player(File out) throws Exception {
    int[] wide = UFGTrailerFilm.fit(2400, 1080), tall = UFGTrailerFilm.fit(1920, 1200), long_ = UFGTrailerFilm.fit(2700, 1080);
    check(wide[0] == 2400 && wide[1] == 1000 && tall[0] == 1920 && tall[1] == 800, "the whole width");
    check(long_[1] == 1080 && long_[0] == 2592, "a very long screen: the whole height");
    BufferedImage image = new BufferedImage(1600, 720, BufferedImage.TYPE_INT_RGB);
    Graphics2D g = image.createGraphics();
    g.setRenderingHint(java.awt.RenderingHints.KEY_ANTIALIASING, java.awt.RenderingHints.VALUE_ANTIALIAS_ON);
    g.setColor(new java.awt.Color(0x2c6a34));
    g.fillRect(0, 26, 1600, 667);
    g.scale(1.2, 1.2);
    UFGTrailerFilm.close(new UFGMobilePreview.Surface(g, assets), 1600 / 1.2f, 1, false);
    g.dispose();
    ImageIO.write(image, "png", new File(out, "close.png"));
    check(UFGTrailerFilm.closeHit(1333, 1200, 50) && !UFGTrailerFilm.closeHit(1333, 600, 50) && !UFGTrailerFilm.closeHit(1333, 1200, 300), "the button");
    File video = new File(assets, UFGFilmActivity.FILM);
    if (video.exists())
      check(video.length() > 20_000_000 && video.length() < 95_000_000, "size of the film " + video.length());
  }
  static void copy() throws Exception {
    byte[] film = new byte[700_001];
    new java.util.Random(5).nextBytes(film);
    java.io.ByteArrayOutputStream to = new java.io.ByteArrayOutputStream();
    // an input that hands out odd pieces, like a file inside an APK
    long n = UFGFilmCopy.pump(new java.io.ByteArrayInputStream(film) {
      @Override
      public synchronized int read(byte[] b, int at, int length) {
        return super.read(b, at, Math.min(length, 33_333));
      }
    }, to);
    check(n == film.length && java.util.Arrays.equals(film, to.toByteArray()), "byte for byte");
    check(UFGFilmCopy.name(new java.util.Date(0)).matches("UFG_Football_27_\\d{8}_\\d{6}\\.mp4"), "the name of the file");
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
  }
  static void quality() {
    UFGFilmMode film = new UFGFilmMode();
    check(film.fps(30) == 30, "off: the player's setting");
    check(film.start(1000) && !film.start(1200) && film.fps(30) == 60, "60 fps from the press on");
    check(!film.screen("settings", 2000) && !film.screen("loading", 3000), "still loading");
    check(!film.screen("trailer", 9000) && film.on(), "the film");
    check(film.screen("settings", 70000) && !film.on(), "the menu is back");
    check(!film.screen("home", 71000) && film.fps(30) == 30, "restored once");
    film.start(1000);
    check(film.screen("home", 200000), "a press that led nowhere is forgotten");
  }
}
