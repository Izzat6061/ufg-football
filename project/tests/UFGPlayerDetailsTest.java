// UFG_MODIFIED_NOTICE: 20.12 real renderer: assigned role, natural role, six stats and keeper details.
package org.libsdl.app;
import java.awt.*;
import java.awt.image.BufferedImage;
import java.io.File;
import java.nio.file.*;
import java.util.*;
import javax.imageio.ImageIO;

public final class UFGPlayerDetailsTest {
  static void check(boolean ok, String reason) {
    if (!ok)
      throw new AssertionError(reason);
  }
  static final class Capture extends UFGMobilePreview.Surface {
    final java.util.List<String> words = new ArrayList<>();
    Capture(Graphics2D g, File a) {
      super(g, a);
    }
    public void text(String t, float x, float y, float size, int color, boolean bold) {
      words.add(t);
      super.text(t, x, y, size, color, bold);
    }
  }
  static Capture draw(UFGMobileScene s, UFGMobileModel m, Path assets, Path out, int w, int h,
      String name) throws Exception {
    BufferedImage im = new BufferedImage(w, h, BufferedImage.TYPE_INT_ARGB);
    Graphics2D g = im.createGraphics();
    g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
    g.setRenderingHint(
        RenderingHints.KEY_TEXT_ANTIALIASING, RenderingHints.VALUE_TEXT_ANTIALIAS_ON);
    g.setRenderingHint(
        RenderingHints.KEY_INTERPOLATION, RenderingHints.VALUE_INTERPOLATION_BILINEAR);
    float scale = Math.min(w / 1080f, h / 600f);
    g.scale(scale, scale);
    Capture c = new Capture(g, assets.toFile());
    s.render(c, m, w / scale, h / scale);
    g.dispose();
    ImageIO.write(im, "png", out.resolve(name + ".png").toFile());
    return c;
  }
  public static void main(String[] args) throws Exception {
    Path assets = Paths.get(args[0]), out = Paths.get(args[1]);
    Files.createDirectories(out);
    UFGMobileModel m = UFGMarket2026UiTest.load(assets);
    m.kind = "squad";
    m.clubID = 1;
    m.teams.add(m.marketClubs.get(0));
    Map<String, int[]> stats = new HashMap<>();
    for (String row : Files.readAllLines(assets.resolve("media/donor/card_stats.tsv"))) {
      String[] r = row.split("\t");
      int[] values = new int[6];
      for (int i = 0; i < 6; i++) values[i] = Integer.parseInt(r[i + 1]);
      stats.put(r[0], values);
    }
    UFGMobileModel.PlayerCard player =
        m.market.stream()
            .filter(p -> p.role.equals("RM") && p.clubCode.equals("ARS"))
            .findFirst()
            .get();
    player.slot = 9;
    player.x = .5f;
    player.y = .15f;
    player.slotRole = "CF";
    player.detailStats = stats.get(player.sourceID);
    player.height = 1.78f;
    player.weight = 74;
    m.cards.add(player);
    UFGMobileScene s = new UFGMobileScene();
    String natural = player.role;
    for (int[] size : new int[][] {{1280, 720}, {2400, 1080}, {1024, 768}, {1600, 1000}}) {
      s.squadSelection = 0;
      Capture c = draw(s, m, assets, out, size[0], size[1], "assigned_" + size[0]);
      check(c.words.contains("ЦН") && !c.words.contains("ППЗ"),
          "pitch card displays assigned striker slot");
      check(s.hits.stream().anyMatch(hit -> hit.id.equals("player:" + player.id)),
          "player remains draggable and tappable");
      s.squadSelection = player.id;
      c = draw(s, m, assets, out, size[0], size[1], "details_" + size[0]);
      check(c.words.contains("ППЗ  ·  " + player.rating) && c.words.contains("Правый полузащитник"),
          "opened card retains natural right midfield position");
      for (String word : new String[] {
               "ИНФОРМАЦИЯ ОБ ИГРОКЕ", "СКОРОСТЬ", "УДАРЫ", "ПАС", "ДРИБЛИНГ", "ЗАЩИТА", "ФИЗИКА"})
        check(c.words.contains(word), "outfield information: " + word);
      check(s.hits.size() == 2 && s.hits.stream().anyMatch(hit -> hit.id.equals("local.squadClose"))
              && s.hits.stream().anyMatch(hit -> hit.id.equals("local.trainPlayer")),
          "detail overlay isolates taps from underlying swaps");
      check(player.role.equals(natural), "display does not mutate player's natural position");
    }
    UFGMobileModel.PlayerCard keeper =
        m.market.stream().filter(p -> p.sourceID.equals("EA_192119")).findFirst().get();
    keeper.slot = 0;
    keeper.slotRole = "GK";
    keeper.detailStats = stats.get(keeper.sourceID);
    m.cards.clear();
    m.cards.add(keeper);
    s.squadSelection = keeper.id;
    Capture c = draw(s, m, assets, out, 1600, 900, "keeper_details");
    for (String word :
        new String[] {"ПРЫЖКИ", "ИГРА РУКАМИ", "ИГРА НОГАМИ", "РЕАКЦИЯ", "СКОРОСТЬ", "ПОЗИЦИЯ"})
      check(c.words.contains(word), "keeper's six own attributes: " + word);
    check(!c.words.contains("ДРИБЛИНГ") && !c.words.contains("ФИЗИКА"),
        "keeper panel does not present outfield labels");
    for (String source :
        new String[] {"CUSTOM_IZZATJON", "CUSTOM_ABDUKHOLIQOV", "CUSTOM_IZZAT_J"}) {
      UFGMobileModel.PlayerCard p =
          m.market.stream().filter(v -> v.sourceID.equals(source)).findFirst().get();
      check(p.clubCode.isEmpty() && !p.avatar.isEmpty()
              && Files.isRegularFile(assets.resolve(p.avatar)),
          "custom identity is clubless and retains original user portrait");
    }
    System.out.println(
        "PASS actual lineup/detail renderer: assigned CF for natural RM, unchanged natural identity, isolated modal at four aspects, factual six outfield/keeper stats, three corrected clubless custom identities.");
  }
}
