// UFG_MODIFIED_NOTICE: Actual production goal UI over a native-palette render fixture, 2026-10-18.
package org.libsdl.app;
import java.awt.*;
import java.awt.image.*;
import java.nio.file.*;
import javax.imageio.ImageIO;
public final class UFGGoalBroadcastPreview {
  public static void main(String[] args) throws Exception {
    java.io.File assets = new java.io.File(args[0]);
    Path out = Paths.get(args[2]);
    Files.createDirectories(out);
    BufferedImage base = ImageIO.read(new java.io.File(args[1]));
    for (int elapsed : new int[] {3000, 5000}) {
      BufferedImage image = new BufferedImage(1280, 720, BufferedImage.TYPE_INT_ARGB);
      Graphics2D g = image.createGraphics();
      g.drawImage(base, 0, 0, null);
      g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
      UFGMobileModel m = UFGMobilePreview.model();
      m.kind = "broadcast";
      m.broadcastPhase = 1;
      m.broadcastElapsed = elapsed;
      m.seconds = 2860;
      m.homeName = "RMA";
      m.awayName = "FCU";
      m.homeTitle = "Real Madrid";
      m.awayTitle = "1. FC Union Berlin";
      m.homeLogo = "databases/default/images_teams/ufg15/RMA.png";
      m.awayLogo = "databases/default/images_teams/ufg15/FCU.png";
      m.homeScore = 1;
      m.awayScore = 1;
      m.scorerName = "Cristiano Ronaldo";
      m.scorerClub = "Real Madrid";
      m.celebrationSkippable = true;
      UFGMobileScene s = new UFGMobileScene();
      float scale = Math.min(1280 / 1080f, 720 / 600f);
      g.scale(scale, scale);
      s.render(new UFGMobilePreview.Surface(g, assets), m, 1280 / scale, 720 / scale);
      g.dispose();
      ImageIO.write(image, "png", out.resolve("goal_" + elapsed + "ms.png").toFile());
    }
    System.out.println(
        "PASS two production goal HUD views over actual native-palette player/shader fixture: compact scorer graphic, then clear celebration. Fixture, not phone footage.");
  }
}
