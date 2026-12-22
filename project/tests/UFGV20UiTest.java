// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.io.File;
public final class UFGV20UiTest {
  public static void main(String[] args) throws Exception {
    File assets = new File(args[0]), out = new File(args[1]);
    out.mkdirs();
    UFGMobileModel m = UFGMobilePreview.model();
    m.kind = "competitions";
    m.competitionScreen = 4;
    m.competitionType = "league";
    m.competitionName = "La Liga";
    m.competitionUser = 1;
    m.nextFixture = 1;
    m.nextHome = 1;
    m.nextAway = 2;
    m.nextRound = 3;
    for (int[] size : new int[][] {{1600, 900}, {2400, 1080}, {1280, 720}, {1440, 900}}) {
      m.competitionType = "league";
      UFGMobileScene scene = new UFGMobileScene();
      UFGMobilePreview.draw(scene, m, size[0], size[1],
          new File(out, "saved_league_" + size[0] + ".png").toString(), assets);
      for (String id :
          new String[] {"local.prematchCup", "competition_change", "competition_change_club"}) {
        UFGMobileScene.Hit hit = scene.hits.stream()
                                     .filter(h -> h.id.equals(id))
                                     .findFirst()
                                     .orElseThrow(() -> new AssertionError("missing " + id));
        UFGMobilePreview.check(scene.at(hit.x + hit.w / 2, hit.y + hit.h / 2) == hit,
            "direct hub action unobstructed: " + id);
      }
      UFGMobilePreview.check(
          scene.hits.stream().noneMatch(
              h -> h.id.equals("competition_club") || h.id.equals("competition_league")),
          "saved hub has no forced re-selection");
      UFGMobilePreview.check(scene.difficulty == .25f, "new installation defaults to Amateur");
      for (String type : new String[] {"league", "cup", "champions"})
        for (int level = 0; level < 5; level++) {
          m.competitionType = type;
          scene.difficulty = level * .25f;
          UFGMobilePreview.draw(scene, m, size[0], size[1],
              new File(out, "difficulty_" + type + "_" + level + "_" + size[0] + ".png").toString(),
              assets);
          // The level is chosen in the pre-match dialog; the start command carries it.
          scene.prematchCompetition = true;
          scene.prematch = 1;
          scene.prematchChoice = level;
          UFGMobilePreview.draw(scene, m, size[0], size[1],
              new File(out, "level_" + type + "_" + level + "_" + size[0] + ".png").toString(), assets);
          UFGMobilePreview.check(scene.hits.stream().filter(h -> h.id.equals("pm.opt")).count() == 5,
              "five competition difficulty levels");
          for (int index = 0; index < 5; index++) {
            final String value = Integer.toString(index);
            UFGMobileScene.Hit chip = scene.hits.stream()
                                          .filter(h -> h.id.equals("pm.opt") && h.value.equals(value))
                                          .findFirst()
                                          .orElseThrow(AssertionError::new);
            UFGMobilePreview.check(scene.at(chip.x + chip.w / 2, chip.y + chip.h / 2) == chip,
                "difficulty level is unobstructed");
          }
          String[] start = scene.prematchStartCommand();
          scene.prematch = 0;
          UFGMobilePreview.check(start[0].equals("competition_start")
                  && Float.parseFloat(start[1].split(" ")[0]) == level * .25f,
              "competition launch carries selected difficulty");
        }
      m.kind = "home";
      UFGMobilePreview.draw(scene, m, size[0], size[1],
          new File(out, "quick_entry_" + size[0] + ".png").toString(), assets);
      UFGMobileScene.Hit quick = scene.hits.stream()
                                     .filter(h -> h.id.equals("quick_match"))
                                     .findFirst()
                                     .orElseThrow(AssertionError::new);
      UFGMobilePreview.check(scene.at(quick.x + quick.w / 2, quick.y + quick.h / 2) == quick,
          "quick match is accessible from home");
      m.kind = "teams";
      scene.step = 1;
      for (int level = 0; level < 5; level++) {
        scene.difficulty = level * .25f;
        UFGMobilePreview.draw(scene, m, size[0], size[1],
            new File(out, "quick_settings_" + level + "_" + size[0] + ".png").toString(), assets);
        UFGMobilePreview.check(
            scene.hits.stream().filter(h -> h.id.equals("local.difficulty")).count() == 5,
            "five quick-match difficulty chips");
        UFGMobileScene.Hit start = scene.hits.stream()
                                       .filter(h -> h.id.equals("start"))
                                       .findFirst()
                                       .orElseThrow(AssertionError::new);
        String[] fields = start.value.split(" ");
        UFGMobilePreview.check(
            Float.parseFloat(fields[3]) == level * .25f, "quick launch carries difficulty");
      }
      m.kind = "competitions";
    }
    UFGMenuMusicState state = new UFGMenuMusicState();
    UFGMobilePreview.check(
        !UFGMenuMusicState.eligible(true, false, true, false), "no music over startup");
    UFGMobilePreview.check(
        !UFGMenuMusicState.eligible(true, true, false, false), "no background playback");
    UFGMobilePreview.check(
        !UFGMenuMusicState.eligible(true, true, true, true), "loading suppresses menu music");
    UFGMobilePreview.check(!UFGMenuMusicState.eligible(false, true, true, false),
        "no menu tracks in match, pause, replay, half or result");
    UFGMobilePreview.check(UFGMenuMusicState.eligible(true, true, true, false), "menu entered");
    for (int i = 0; i < 100; i++) state.step(true, 1, .05f);
    UFGMobilePreview.check(Math.abs(state.volume - .34f) < 1e-5, "donor menu gain");
    for (int i = 0; i < 25; i++) state.step(false, 1, .05f);
    UFGMobilePreview.check(state.volume == 0, "unscaled fade pauses soundtrack");
    for (int i = 0; i < 25; i++) state.step(true, .5f, .05f);
    UFGMobilePreview.check(Math.abs(state.volume - .17f) < 1e-5, "master volume honored");
    for (int i = 0; i < 25; i++) state.step(true, 0, .05f);
    UFGMobilePreview.check(state.volume == 0, "global mute");
    System.out.println(
        "PASS Canvas: quick entry, all five difficulty launch values across league/cup/Champions and four aspect ratios; music gain/fade and lifecycle gates");
  }
}
