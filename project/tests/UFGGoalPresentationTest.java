// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.awt.*;
import java.awt.image.BufferedImage;
import java.io.*;
import java.util.*;
import javax.imageio.ImageIO;
public final class UFGGoalPresentationTest {
  static void check(boolean ok, String why) {
    if (!ok)
      throw new AssertionError(why);
  }
  static class Capture extends UFGMobilePreview.Surface {
    final java.util.List<String> words = new ArrayList<>();
    Capture(Graphics2D g, File assets) {
      super(g, assets);
    }
    final java.util.List<float[]> panels = new ArrayList<>();
    public void rect(float x, float y, float w, float h, float r, int color) {
      panels.add(new float[] {x, y, w, h});
      super.rect(x, y, w, h, r, color);
    }
    void word(String text) {
      words.add(text);
    }
    public void shade(float[] xs, float[] ys, int from, int to, boolean vertical) {
      float left = 1e9f, right = -1e9f;
      for (float x : xs) {
        left = Math.min(left, x);
        right = Math.max(right, x);
      }
      panels.add(new float[] {left, ys[0], right - left, ys[2] - ys[0]});
      super.shade(xs, ys, from, to, vertical);
    }
    void reset() {
      words.clear();
      panels.clear();
    }
  }
  public static void main(String[] args) throws Exception {
    File assets = new File(args[0]), out = new File(args[1]);
    out.mkdirs();
    for (int[] dim : new int[][] {{1280, 720}, {1600, 720}, {1200, 900}, {1600, 1000}}) {
      BufferedImage image = new BufferedImage(dim[0], dim[1], BufferedImage.TYPE_INT_ARGB);
      Graphics2D graphics = image.createGraphics();
      Capture c = new Capture(graphics, assets);
      UFGMobileModel m = UFGMobilePreview.model();
      m.kind = "broadcast";
      m.broadcastPhase = 1;
      m.broadcastElapsed = 3000;
      m.homeName = "RMA";
      m.awayName = "ARS";
      m.homeScore = 2;
      m.awayScore = 1;
      m.seconds = 2600;
      m.scorerName = "Cristiano Ronaldo";
      m.scorerClub = "Real Madrid";
      m.scorerGoals = 2;
      m.scorerAccent = 0xfff0d080;
      m.homeTitle = "Real Madrid";
      m.awayTitle = "Arsenal";
      m.homeLogo = "databases/default/images_teams/ufg15/RMA.png";
      m.awayLogo = "databases/default/images_teams/ufg15/ARS.png";
      m.celebrationSkippable = true;
      UFGMobileScene scene = new UFGMobileScene();
      scene.timeMs = 0;
      scene.render(c, m, dim[0], dim[1]);
      check(c.words.contains("CRISTIANO RONALDO")
              && c.words.stream().anyMatch(t -> t.contains("Real Madrid")) && c.words.contains("44'"),
          "one compact lower third contains scorer, club and captured goal minute");
      check(
          !c.words.contains("ГОЛ!") && c.words.stream().noneMatch(t -> t.contains("Голов в матче")),
          "large goal headline and budget-style goal counter removed");
      check(c.panels.stream().noneMatch(
                r -> r[0] < dim[0] * .5f && r[0] + r[2] > dim[0] * .5f && r[1] > dim[1] * .4f),
          "no central score/versus block obscures scorer");
      check(c.panels.stream().anyMatch(r -> r[1] > dim[1] * .6f && r[3] == 78 && r[2] <= 500),
          "restrained single lower third");
      check(scene.hits.size() == 1 && scene.hits.get(0).id.equals("broadcast_skip_goal"),
          "only safe celebration skip, including offline time zero");
      check(c.words.contains("ПРОПУСТИТЬ"), "skip label is fully visible");
      UFGMobileScene.Hit hit = scene.hits.get(0);
      check(hit.x > dim[0] * .5f && hit.y < 90 && hit.x + hit.w <= dim[0],
          "skip isolated at top right");
      ImageIO.write(image, "png", new File(out, "goal_card_" + dim[0] + "x" + dim[1] + ".png"));
      m.celebrationSkippable = false;
      scene.render(c, m, dim[0], dim[1]);
      check(scene.hits.isEmpty(), "before first cut and after wipe no skip");
      c.reset();
      m.scorerOwnGoal = true;
      scene.render(c, m, dim[0], dim[1]);
      check(c.words.stream().anyMatch(t -> t.toUpperCase().contains("АВТОГОЛ")),
          "own goal remains clearly identified");
      c.reset();
      m.broadcastElapsed = 5000;
      m.seconds = 2701;
      scene.render(c, m, dim[0], dim[1]);
      check(!c.words.contains("CRISTIANO RONALDO") && c.panels.stream().noneMatch(r -> r[1] > 100),
          "lower third leaves the rest of celebration clear");
      check(c.words.contains("43:20") && !c.words.contains("45:01"),
          "scoreboard stays at captured goal time through celebration");
      c.reset();
      m.broadcastElapsed = 100;
      scene.render(c, m, dim[0], dim[1]);
      check(!c.words.contains("CRISTIANO RONALDO"), "brief entry delay avoids first cut clutter");
      m.broadcastPhase = 3;
      scene.render(c, m, dim[0], dim[1]);
      check(scene.hits.size() == 1 && scene.hits.get(0).id.equals("broadcast_skip"),
          "replay keeps its existing skip action");
      graphics.dispose();
    }
    UFGControlPollState poll = new UFGControlPollState();
    check(poll.update(false, false, 0, 0, 0), "initial poll publishes");
    int idle = 0;
    for (int t = 16; t <= 20000; t += 16)
      if (poll.update(false, false, 0, 0, 0))
        idle++;
    check(idle == 0, "1250 idle polls never call canvas publication");
    check(poll.update(true, false, 0, 0, 0) && !poll.update(true, false, 0, 0, 0),
        "context change publishes once");
    check(poll.update(true, true, 0, 0, 0), "clearance change publishes");
    for (int t = 16; t <= 460; t += 16)
      check(poll.update(false, false, t / 460f, 0, 0), "shot gauge ticks publish");
    check(poll.update(false, false, 1, 0, 0) && !poll.update(false, false, 1, 0, 0),
        "saturated shot gauge stops work");
    check(poll.update(false, false, 1, .4f, .6f), "clearance and through bars remain live");
    poll.invalidate();
    check(poll.update(false, false, 1, .4f, .6f), "resume/context loss republishes");
    System.out.println(
        "PASS broadcast goal HUD: four aspects, single timed scorer/club/minute lower third, no central score/goal block, captured match clock and own-goal label; native-gated skip and replay handoff; 1250 idle polls -> zero canvas calls, live charge/context/lifecycle updates.");
  }
}
