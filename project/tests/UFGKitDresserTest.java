// UFG_MODIFIED_NOTICE: 2027.21 desktop check of the stage kit dresser on the shipped kit maps.
package org.libsdl.app;
import java.awt.image.BufferedImage;
import java.io.File;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.file.Files;
import javax.imageio.ImageIO;
public final class UFGKitDresserTest {
  static void check(boolean ok, String message) {
    if (!ok)
      throw new AssertionError(message);
  }
  static UFGKitDresser.Image load(File file) throws Exception {
    BufferedImage image = ImageIO.read(file);
    int[] argb = image.getRGB(0, 0, image.getWidth(), image.getHeight(), null, 0, image.getWidth());
    return new UFGKitDresser.Image(image.getWidth(), image.getHeight(), argb);
  }
  public static void main(String[] args) throws Exception {
    File assets = new File(args[0]), out = new File(args[1]);
    out.mkdirs();
    String donor = "media/objects/players/donor/";
    String[][] cases = {{"donor_ronaldo_kit_0", ".png", "databases/default/images_teams/ufg26/ALN_kit_01.png"},
        {"donor_ronaldo_kit_0", ".png", "databases/default/images_teams/premierleague/arsenal_kit_02.png"},
        {"donor_neymar_kit_0", ".png", "databases/default/images_teams/ufg15/PSG_kit_01.png"},
        {"donor_messi_kit_3", ".png", "databases/default/images_teams/primeradivision/fcbarcelona_kit_01.png"}};
    for (String[] c : cases) {
      byte[] raw = Files.readAllBytes(new File(assets, donor + c[0] + ".kitmap").toPath());
      UFGKitDresser.Image model = load(new File(assets, donor + c[0] + c[1]));
      UFGKitDresser.Image kit = load(new File(assets, c[2]));
      UFGKitDresser.Image dressed = UFGKitDresser.dress(ByteBuffer.wrap(raw), kit, model, c[2].hashCode());
      ByteBuffer map = ByteBuffer.wrap(raw).order(ByteOrder.LITTLE_ENDIAN);
      int w = map.getInt(8), h = map.getInt(12);
      check(dressed.width == w && dressed.height == h, "dressed size is the kit map size");
      int kept = 0, garment = 0, trims = 0, designHits = 0, designSamples = 0;
      for (int i = 0; i < w * h; i++) {
        int at = 16 + i * 6, u = map.getShort(at) & 0xFFFF, v = map.getShort(at + 2) & 0xFFFF;
        int px = dressed.argb[i];
        check((px >>> 24) == 255, "opaque");
        if (u == 0xFFFF) {
          int y = i / w, x = i % w;
          boolean own = px == (model.argb[(y * model.height / h) * model.width + x * model.width / w] | 0xFF000000);
          // 2027.30: or UV padding - a garment texel within 3 texels lends its mapping.
          boolean padding = false;
          for (int dy = -3; dy <= 3 && !own && !padding; dy++)
            for (int dx = -3; dx <= 3 && !padding; dx++) {
              int nx = x + dx, ny = y + dy;
              if (Math.abs(dx) + Math.abs(dy) <= 3 && nx >= 0 && ny >= 0 && nx < w && ny < h
                  && (map.getShort(16 + (ny * w + nx) * 6) & 0xFFFF) != 0xFFFF)
                padding = true;
            }
          check(own || padding, "boot/skin texels keep the model texture");
          kept++;
          continue;
        }
        garment++;
        if ((map.get(at + 5) & 43) != 0)
          trims++;
        // A designed kit: the dressed colour follows the kit texel there (fold shade 0.7-1.25).
        int kx = Math.min(kit.width - 1, u * kit.width / 65536), ky = Math.min(kit.height - 1, v * kit.height / 65536);
        int k = kit.argb[ky * kit.width + kx];
        if ((k >>> 24) > 200 && i % 97 == 0 && (map.get(at + 5) & 47) == 0) {
          designSamples++;
          int kg = (k >> 8) & 255, dg = (px >> 8) & 255;
          if (Math.abs(dg - kg) < 70)
            designHits++;
        }
      }
      check(garment > w * h / 3 && kept > 0 && trims > 0, "garment, kept and trim texels exist: " + c[0]);
      check(designHits > designSamples * .8, "dressed colours follow the club kit " + designHits + "/" + designSamples);
      // 2027.25: the stage dresses at 512 - every 2nd texel of a 1024 map, same colours.
      UFGKitDresser.Image small = UFGKitDresser.dress(ByteBuffer.wrap(raw), kit, model, c[2].hashCode(), 512);
      check(small.width == Math.min(w, 512) && small.height == Math.min(h, 512), "stage kit at most 512");
      int step = w / small.width;
      for (int i = 0; i < small.argb.length; i += 997)
        check(small.argb[i] == dressed.argb[(i / small.width) * step * w + (i % small.width) * step],
            "512 stage kit samples the full dressing");
      BufferedImage png = new BufferedImage(w, h, BufferedImage.TYPE_INT_ARGB);
      png.setRGB(0, 0, w, h, dressed.argb, 0, w);
      String name = c[0] + "__" + new File(c[2]).getName();
      ImageIO.write(png, "png", new File(out, name));
      System.out.println("dressed " + name + " " + w + "x" + h + " garment=" + garment + " kept=" + kept
          + " trims=" + trims + " design " + designHits + "/" + designSamples);
    }
    System.out.println("PASS UFGKitDresserTest");
  }
}
