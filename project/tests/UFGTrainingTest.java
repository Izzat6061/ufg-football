// UFG_MODIFIED_NOTICE: 20.14 real solo simulation and owned-card UI contracts.
package org.libsdl.app;
import java.nio.file.*;
import java.awt.*;
import java.awt.image.BufferedImage;
import java.util.*;
public final class UFGTrainingTest {
  static void check(boolean ok, String why) {
    if (!ok)
      throw new AssertionError(why);
  }
  static final class Capture extends UFGMobilePreview.Surface {
    final ArrayList<float[]> portraits = new ArrayList<>(), ratings = new ArrayList<>();
    Capture(Graphics2D g, Path assets) {
      super(g, assets.toFile());
    }
    public boolean image(String p, float x, float y, float w, float h) {
      if (p.startsWith("media/avatars/"))
        portraits.add(new float[] {x, y, x + w, y + h});
      return super.image(p, x, y, w, h);
    }
    public void text(String s, float x, float y, float size, int c, boolean bold) {
      if (s.matches("\\d{2}") && size >= 17)
        ratings.add(new float[] {x, y - size, x + measure(s, size, bold), y + size * .22f});
      super.text(s, x, y, size, c, bold);
    }
    public void display(String s, float x, float y, float size, int c) {
      if (s.matches("\\d{2}") && size >= 17)
        ratings.add(new float[] {x, y - size * .72f, x + displayWidth(s, size), y});
      super.display(s, x, y, size, c);
    }
    void separate() {
      for (float[] r : ratings)
        for (float[] p : portraits)
          check(r[2] <= p[0] || r[0] >= p[2] || r[3] <= p[1] || r[1] >= p[3],
              "rating overlaps a portrait in actual market/squad renderer");
    }
  }
  static Capture render(UFGMobileScene scene, UFGMobileModel model, Path assets, Path out, int w,
      int h, String label) throws Exception {
    BufferedImage im = new BufferedImage(w, h, 2);
    Graphics2D g = im.createGraphics();
    float scale = Math.min(w / 1080f, h / 600f);
    g.scale(scale, scale);
    Capture capture = new Capture(g, assets);
    scene.render(capture, model, w / scale, h / scale);
    capture.separate();
    g.dispose();
    javax.imageio.ImageIO.write(im, "png", out.resolve(label + "_" + w + ".png").toFile());
    return capture;
  }
  public static void main(String[] args) throws Exception {
    UFGTrainingState a = new UFGTrainingState(), b = new UFGTrainingState();
    a.input(.2f, .7f);
    b.input(.2f, .7f);
    for (int i = 0; i < 180; i++) a.advance(1 / 30f);
    for (int i = 0; i < 360; i++) b.advance(1 / 60f);
    check(Math.hypot(a.x - b.x, a.z - b.z) < .08, "30/60Hz use same fixed practice steps");
    UFGTrainingState held = new UFGTrainingState();
    held.input(0, 1);
    held.sprint = true;
    for (int i = 0; i < 1000; i++) held.advance(.01f);
    check(held.inputY == 1 && held.sprint && held.speed > 6.7,
        "ten-second held stick/sprint has no timeout");
    check(Math.abs(held.x) <= 33 && Math.abs(held.z) <= 51.5f, "player stays on practice field");
    check(Math.hypot(held.x - held.ballX, held.z - held.ballZ) < .8,
        "held sprint dribble retains nearby ball");
    held.stop();
    check(held.inputX == 0 && held.inputY == 0 && !held.sprint, "pause clears all controls");
    UFGTrainingState shot = new UFGTrainingState();
    shot.z = 50;
    shot.ballZ = 50.65f;
    shot.shoot(1);
    for (int i = 0; i < 100; i++) shot.advance(.01f);
    check(shot.goals == 1, "far goal crossing counted once without keeper/referee");
    for (int i = 0; i < 600; i++) shot.advance(.01f);
    check(shot.goals == 1 && shot.ballY >= UFGTrainingState.RADIUS,
        "goal net/ground bounces stay bounded, no repeated goal");
    shot.reset();
    shot.advance(.02f);
    check(shot.x == 0 && shot.z == 25 && shot.ballY == UFGTrainingState.RADIUS,
        "ball reset returns a stable practice setup");
    Path assets = Paths.get(args[0]), out = Paths.get(args[1]);
    Files.createDirectories(out);
    UFGMobileModel model = UFGMarket2026UiTest.load(assets);
    UFGMobileScene scene = new UFGMobileScene();
    scene.marketClubCode = "UBOY";
    UFGMobileModel.PlayerCard player = model.market.stream()
                                           .filter(p -> p.sourceID.equals("CUSTOM_ABDUJABBOROV"))
                                           .findFirst()
                                           .get();
    for (int[] size : new int[][] {{1280, 720}, {2400, 1080}, {1024, 768}, {1600, 900}}) {
      scene.marketSelection = 0;
      player.owned = false;
      Capture c = render(scene, model, assets, out, size[0], size[1], "market_clear_rating");
      check(!c.portraits.isEmpty() && !c.ratings.isEmpty(),
          "real list uses separate avatar and rating regions");
      scene.marketSelection = player.id;
      render(scene, model, assets, out, size[0], size[1], "unowned");
      check(scene.hits.stream().noneMatch(hit -> hit.id.equals("local.trainPlayer")),
          "unowned player has no practice action");
      player.owned = true;
      render(scene, model, assets, out, size[0], size[1], "owned_training");
      check(scene.hits.stream().filter(hit -> hit.id.equals("local.trainPlayer")).count() == 1,
          "owned card has one practice action");
      scene.marketSelection = 0;
      model.kind = "squad";
      model.clubID = 1;
      model.cards.clear();
      player.slot = 9;
      player.x = .5f;
      player.y = .15f;
      model.cards.add(player);
      render(scene, model, assets, out, size[0], size[1], "squad_clear_rating");
      model.kind = "market";
      scene.revealPlayer = player;
      scene.revealTimeline = new UFGRevealTimeline(3733);
      scene.revealTimeline.start(0);
      scene.timeMs = scene.revealTimeline.card + 1200;
      render(scene, model, assets, out, size[0], size[1], "hero_clear_rating");
      scene.revealPlayer = null;
      scene.revealTimeline = null;
    }
    System.out.println(
        "PASS solo fixed-step movement/dribble/sprint/shot/goal/reset/pause, 30/60Hz agreement, ten-second held controls, four-aspect actual market/squad rating versus portrait separation and owned-only training entry.");
  }
}
