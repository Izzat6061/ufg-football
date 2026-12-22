// UFG_MODIFIED_NOTICE: Purchase receipt, actual eye UV sampler and intro layout, 2026-11-17.
package org.libsdl.app;
import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.awt.*;
import java.awt.image.*;
import javax.imageio.ImageIO;
public final class UFGPresentation17Test {
  static void check(boolean b, String m) {
    if (!b)
      throw new AssertionError(m);
  }
  static class Capture extends UFGMobilePreview.Surface {
    java.util.List<String> words = new ArrayList<>();
    java.util.List<float[]> bounds = new ArrayList<>();
    int portraits, cards;
    Capture(Graphics2D g, File f) {
      super(g, f);
    }
    public void rect(float x, float y, float w, float h, float r, int c) {
      if (c == 0xf30b1421 && Math.abs(w / h - 76f / 90) < .001f) {
        cards++;
        bounds.add(new float[] {x, y, w, h});
      }
      super.rect(x, y, w, h, r, c);
    }
    public void text(String t, float x, float y, float z, int c, boolean bold) {
      words.add(t);
      super.text(t, x, y, z, c, bold);
    }
    public boolean image(String f, float x, float y, float w, float h) {
      if (f.startsWith("media/avatars/"))
        portraits++;
      return super.image(f, x, y, w, h);
    }
  }
  static Capture draw(UFGMobileScene scene, UFGMobileModel model, Path assets, Path out, int width,
      int height, int time) throws Exception {
    BufferedImage image = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB);
    Graphics2D g = image.createGraphics();
    g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
    g.setColor(new Color(0xff245f38, true));
    g.fillRect(0, 0, width, height);
    float scale = Math.min(width / 1080f, height / 600f);
    g.scale(scale, scale);
    Capture c = new Capture(g, assets.toFile());
    scene.timeMs = time;
    model.actualMs = time;
    scene.render(c, model, width / scale, height / scale);
    g.dispose();
    ImageIO.write(image, "png", out.resolve("intro_" + width + "_" + time + ".png").toFile());
    return c;
  }
  public static void main(String[] args) throws Exception {
    Path assets = Paths.get(args[0]), out = Paths.get(args[1]);
    Files.createDirectories(out);
    UFGMobileModel m = UFGMarket2026UiTest.load(assets);
    UFGPurchaseReceipt receipt = new UFGPurchaseReceipt();
    check(receipt.consume(m) == 0, "opening market cannot reveal");
    UFGMobileModel.PlayerCard bought =
        m.market.stream().filter(p -> p.model.equals("ronaldo")).findFirst().get();
    check(receipt.consume(m) == 0, "selecting card or pressing unconfirmed Buy cannot reveal");
    m.purchasedPlayer = bought.id;
    m.purchaseEvent = 1;
    check(receipt.consume(m) == 0, "invalid receipt without ownership cannot reveal");
    bought.owned = true;
    m.purchaseEvent = 2;
    check(receipt.consume(m) == bought.id, "only newly persisted owned purchase reveals");
    for (int i = 0; i < 100; i++)
      check(receipt.consume(m) == 0, "receipt consumed once across refreshes");
    m.kind = "home";
    check(receipt.consume(m) == 0, "navigation cannot replay receipt");
    m.kind = "market";
    check(receipt.consume(m) == 0, "return cannot replay");
    check(new UFGPurchaseReceipt().consume(m) == 0,
        "recreated view primes old receipt without replay");
    m.purchaseEvent = 3;
    check(receipt.consume(m) == bought.id, "second distinct purchase receipt supported");
    StringBuilder policies = new StringBuilder("{");
    boolean firstModel = true;
    int parts = 0;
    for (Path f :
        (Iterable<Path>) Files.list(assets.resolve("media/objects/players/donor"))::iterator) {
      if (!f.toString().endsWith(".ufgp"))
        continue;
      String name = f.getFileName().toString().replace(".ufgp", "");
      UFGRevealAsset a = UFGRevealAsset.load(p
          -> Files.newInputStream(assets.resolve(p)),
          name, "databases/default/images_teams/ufg26/UBOY_kit_01.png");
      if (!firstModel)
        policies.append(',');
      firstModel = false;
      policies.append('"').append(name).append("\":{");
      boolean first = true;
      for (UFGRevealAsset.Part part : a.parts) {
        if (!first)
          policies.append(',');
        first = false;
        boolean rs = UFGRevealTexturePolicy.repeats(a, part.texture, 0),
                rt = UFGRevealTexturePolicy.repeats(a, part.texture, 1);
        policies.append('"')
            .append(part.texture)
            .append("\":[")
            .append(rs)
            .append(',')
            .append(rt)
            .append(']');
        parts++;
        if (rs || rt) {
          BufferedImage image = ImageIO.read(assets.resolve(part.texture).toFile());
          int width = image.getWidth(), height = image.getHeight();
          check((width & (width - 1)) == 0 && (height & (height - 1)) == 0,
              "repeated textures must support GLES2 POT mipmaps: " + part.texture);
        }
        if (name.equals("ronaldo") && part.texture.endsWith("skin_2.png")) {
          int negative = 0, positive = 0;
          for (int v = 0; v < part.vertices.length; v += a.stride) {
            if (part.vertices[v] < 0 && part.vertices[v + 6] < -1)
              negative++;
            if (part.vertices[v] > 0)
              positive++;
          }
          check(negative == 99 && positive == 99 && rs && !rt,
              "actual two eye meshes: 99 negative-U vertices require REPEAT S; T remains clamped");
          BufferedImage texture = ImageIO.read(assets.resolve(part.texture).toFile());
          check(texture.getWidth() == 128 && texture.getHeight() == 128,
              "eye texture POT supports GLES2 repeating mipmaps");
          int iris = texture.getRGB(64, 64) & 255, edge = texture.getRGB(0, 64) & 255;
          check(iris + 40 < edge,
              "regression: clamped negative eye U samples white edge instead of dark iris");
        }
      }
      policies.append('}');
    }
    policies.append('}');
    Files.write(out.resolve("wrapping.json"), policies.toString().getBytes("UTF-8"));
    m.kind = "playing";
    m.homeTitle = "Real Madrid";
    m.awayTitle = "Arsenal";
    m.homeLogo = m.marketClubs.stream().filter(c -> c.code.equals("RMA")).findFirst().get().logo;
    m.awayLogo = m.marketClubs.stream().filter(c -> c.code.equals("ARS")).findFirst().get().logo;
    for (String code : new String[] {"RMA", "ARS"}) {
      java.util.List<UFGMobileModel.PlayerCard> list =
          code.equals("RMA") ? m.introHome : m.introAway;
      for (UFGMobileModel.PlayerCard p : m.market)
        if (p.clubCode.equals(code) && list.size() < 11) {
          p.slot = list.size();
          int row = p.slot == 0 ? 0 : p.slot < 5 ? 1 : p.slot < 8 ? 2 : 3;
          int size = row == 0 ? 1
              : row == 1      ? 4
                              : 3,
              index = row == 0 ? 0
              : row == 1       ? p.slot - 1
              : row == 2       ? p.slot - 5
                               : p.slot - 8;
          p.x = (index + 1f) / (size + 1);
          p.y = 1 - (row + .45f) / 4;
          list.add(p);
        }
    }
    check(m.introHome.size() == 11 && m.introAway.size() == 11, "two actual catalogue XIs");
    int frames = 0;
    for (int[] size : new int[][] {{1280, 720}, {2400, 1080}, {1024, 768}, {1600, 1000}})
      for (int time : new int[] {1900, 10000, 15500, 19500}) {
        UFGMobileScene scene = new UFGMobileScene();
        Capture c = draw(scene, m, assets, out, size[0], size[1], time);
        check(scene.hits.size() == 1 && scene.hits.get(0).id.equals("presentation_skip"),
            "intro only exposes skip, never lineup/market actions");
        check(c.words.stream().noneMatch(t -> t.contains("БОЛЕЛЬЩИКИ")), "no fan-shot slate");
        if (time == 1900)
          check(c.words.contains("VS") && c.words.contains("REAL MADRID")
                  && c.words.contains("ARSENAL"),
              "logos/names/VS banner");
        if (time == 15500 || time == 19500) {
          // 2026.21 slate: XI list beside a tactical pitch with a token per player.
          int named = 0;
          for (UFGMobileModel.PlayerCard p : time < 17400 ? m.introHome : m.introAway) {
            String last = p.name.trim().substring(p.name.trim().lastIndexOf(' ') + 1);
            if (c.words.stream().anyMatch(word -> word.contains(last)))
              named++;
          }
          check(c.words.contains("СТАРТОВЫЙ СОСТАВ") && named == 11,
              "starting XI slate names all eleven players");
          for (int i = 0; i < c.bounds.size(); i++)
            for (int j = 0; j < i; j++) {
              float[] a = c.bounds.get(i), b = c.bounds.get(j);
              float overlapX = Math.min(a[0] + a[2], b[0] + b[2]) - Math.max(a[0], b[0]),
                    overlapY = Math.min(a[1] + a[3], b[1] + b[3]) - Math.max(a[1], b[1]);
              check(overlapX < .5f || overlapY < .5f, "starting XI card rectangles do not overlap");
            }
        }
        frames++;
      }
    System.out.println(
        "PASS persisted purchase only/once/recreation/no selection reveal; actual two 99-vertex eyes require repeated U, 128x128 unchanged texture; "
        + parts + " mesh wrapping policies exported; " + frames
        + " native-intro overlay frames, real two XIs, four aspects and isolated skip.");
  }
}
