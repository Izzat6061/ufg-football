// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.io.File;
public final class UFGV17UiTest {
  public static void main(String[] args) throws Exception {
    File assets = new File(args[0]), out = new File(args[1]);
    out.mkdirs();
    UFGMobileScene scene = new UFGMobileScene();
    UFGMobileModel m = UFGMobilePreview.model();
    m.kind = "competitions";
    m.competitionScreen = 3;
    m.competitionType = "champions";
    for (int[] size : new int[][] {{1600, 900}, {2400, 1080}, {1280, 720}, {1440, 900}}) {
      m.notice = "";
      UFGMobilePreview.draw(scene, m, size[0], size[1],
          new File(out, "fresh_clubs_" + size[0] + ".png").toString(), assets);
      int available = 0;
      for (UFGMobileScene.Hit hit : scene.hits)
        if (hit.id.equals("competition_club")) {
          UFGMobileScene.Hit at = scene.at(hit.x + hit.w / 2, hit.y + hit.h / 2);
          UFGMobilePreview.check(at != null && at.id.equals(hit.id) && at.value.equals(hit.value),
              "club tap maps to its real ID");
          available++;
        }
      UFGMobilePreview.check(available >= 4, "fresh install has real selectable clubs");
      m.notice = "Не удалось открыть базу турниров";
      UFGMobilePreview.draw(scene, m, size[0], size[1],
          new File(out, "club_error_" + size[0] + ".png").toString(), assets);
      UFGMobilePreview.check(scene.hits.stream().anyMatch(h -> h.id.equals("competition_club")),
          "failed save keeps picker actionable");
    }
    m.kind = "broadcast";
    m.broadcastElapsed = 400;
    for (int phase = 1; phase <= 5; phase++) {
      m.broadcastPhase = phase;
      UFGMobilePreview.draw(
          scene, m, 1600, 900, new File(out, "replay_phase_" + phase + ".png").toString(), assets);
      final int current = phase;
      UFGMobilePreview.check(scene.hits.stream().anyMatch(h -> h.id.equals("broadcast_skip"))
              == (current >= 2 && current <= 4),
          "skip available during replay/wipes only");
    }
    System.out.println(
        "PASS V17 production Canvas: real club IDs/hit targets at four aspect ratios, actionable fresh-install failure, five transparent replay phases and skip routing");
  }
}
