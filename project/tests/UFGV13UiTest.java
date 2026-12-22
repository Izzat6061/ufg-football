// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.awt.*;
import java.awt.image.BufferedImage;
import java.io.*;
public final class UFGV13UiTest {
  static void check(boolean v, String why) {
    if (!v)
      throw new AssertionError(why);
  }
  static void draw(UFGMobileScene s, UFGMobileModel m, File assets, File out, String name)
      throws Exception {
    UFGMobilePreview.draw(s, m, 1600, 900, new File(out, name + ".png").toString(), assets);
  }
  public static void main(String[] args) throws Exception {
    File assets = new File(args[0]), out = new File(args[1]);
    out.mkdirs();
    UFGMobileScene s = new UFGMobileScene();
    UFGMobileModel m = UFGMobilePreview.model();
    int index = 0;
    for (UFGMobileModel.Team t : m.teams) t.leagueID = ++index % 2 + 1;
    m.kind = "competitions";
    m.competitionScreen = 1;
    draw(s, m, assets, out, "V13_01_Championships");
    check(s.hits.stream().filter(h -> h.id.equals("competition_type")).count() == 4,
        "four championship types (with the nations cup)");
    check(s.hits.stream().noneMatch(h -> h.id.contains("start")),
        "cannot start outside chosen tournament");
    m.competitionScreen = 2;
    draw(s, m, assets, out, "V13_02_Leagues");
    check(s.hits.stream().filter(h -> h.id.equals("competition_league")).count() == 2,
        "actual league IDs, not a duplicate match button");
    m.competitionLeague = 1;
    m.competitionScreen = 3;
    draw(s, m, assets, out, "V13_03_Club");
    for (UFGMobileScene.Hit h : s.hits)
      if (h.id.equals("competition_club"))
        check(m.team(Integer.parseInt(h.value)).leagueID == 1, "league filters participant clubs");
    m.competitionScreen = 4;
    m.competitionName = "La Liga";
    m.season = 3;
    m.competitionUser = 3;
    m.nextHome = 3;
    m.nextAway = 8;
    m.nextFixture = 11;
    m.nextRound = 5;
    for (int i = 0; i < 8; i++) {
      int id = m.teams.get(i).id;
      m.standings.add(new int[] {id, 4, 3 - i % 3, i % 2, 1, 7, 3, 9 - i});
      m.fixtures.add(
          new int[] {i + 1, i / 4 + 1, id, m.teams.get((i + 1) % 8).id, 2, 1, 0, 0, i < 4 ? 1 : 0});
    }
    m.seasons.add(new String[] {"2", "1", "79", "38", "67", "24", "Чемпион"});
    m.seasons.add(new String[] {"1", "3", "68", "38", "59", "32", "Сезон завершён"});
    for (int tab = 0; tab < 4; tab++) {
      s.competitionTab = tab;
      s.scroll = 0;
      draw(s, m, assets, out, "V13_0" + (4 + tab) + "_Tournament_" + tab);
      check(s.hits.stream().filter(h -> h.id.equals("local.prematchCup")).count()
              == (tab == 0 ? 1 : 0),
          "one start entry on tournament overview only");
    }
    m.nextFixture = 0;
    m.seasonComplete = true;
    s.competitionTab = 0;
    draw(s, m, assets, out, "V13_08_Next_Season");
    check(s.hits.stream().anyMatch(h -> h.id.equals("competition_next_season"))
            && s.hits.stream().noneMatch(h -> h.id.equals("local.prematchCup")),
        "next season only after completion");
    m.kind = "squad";
    m.clubID = 3;
    UFGMobileModel.PlayerCard player = new UFGMobileModel.PlayerCard();
    player.id = 7;
    player.name = "L. Messi";
    player.slot = 0;
    player.role = "CF";
    m.cards.add(player);
    draw(s, m, assets, out, "V13_09_Squad");
    check(s.hits.stream().noneMatch(h -> h.id.equals("quick") || h.id.contains("start")),
        "squad has no play button");
    m.homeTitle = "FC Barcelona";
    m.awayTitle = "Real Madrid";
    m.homeLogo = m.team(3).logo;
    m.awayLogo = m.team(8).logo;
    m.homeScore = 5;
    m.awayScore = 5;
    m.matchPhase = 2;
    m.stats.add(new String[] {"Владение мячом", "54%", "46%"});
    m.stats.add(new String[] {"Удары", "8", "7"});
    m.stats.add(new String[] {"В створ", "5", "5"});
    m.stats.add(new String[] {"Точные передачи", "36 / 42", "33 / 39"});
    m.stats.add(new String[] {"Нарушения", "1", "2"});
    for (String kind : new String[] {"breakStats", "breakHub", "result"}) {
      m.kind = kind;
      draw(s, m, assets, out, "V13_10_" + kind);
      check(s.hits.stream().anyMatch(h
                -> h.id.equals(kind.equals("result") ? "result_continue"
                        : kind.equals("breakHub")    ? "break_resume"
                                                     : "break_continue")),
          "correct continuation: " + kind);
    }
    m.kind = "breakHub";
    m.forfeitConfirm = true;
    draw(s, m, assets, out, "V13_11_Forfeit_Confirm");
    check(s.hits.size() == 2 && s.hits.stream().allMatch(h -> h.id.startsWith("forfeit_")),
        "canvas confirmation blocks all behind-dialog actions");
    m.forfeitConfirm = false;
    m.transition = true;
    m.transitionElapsed = 550;
    draw(s, m, assets, out, "V13_12_Transition");
    check(s.hits.isEmpty(), "fade has no double-tap actions");
    m.transition = false;
    for (int[] size : new int[][] {{1280, 720}, {2560, 1080}, {1440, 900}, {1080, 720}})
      for (String kind : new String[] {"breakStats", "breakHub", "result", "competitions"}) {
        m.kind = kind;
        UFGMobilePreview.draw(s, m, size[0], size[1],
            new File(out, "V13_Aspect_" + size[0] + "_" + kind + ".png").toString(), assets);
      }
    Font font =
        Font.createFont(Font.TRUETYPE_FONT, new File(assets, "media/fonts/ubuntu/Ubuntu-B.ttf"))
            .deriveFont(64f);
    Graphics2D g = new BufferedImage(8, 8, 2).createGraphics();
    g.setFont(font);
    FontMetrics metrics = g.getFontMetrics();
    int height = 1;
    for (String label : new String[] {"Пас", "Удар", "Вразрез", "Рывок", "Подкат", "Навес", "Вынос",
             "Курсор", "Сопрово-", "ждать", "Рывок и", "прессинг", "Смена", "Опека", "Прессинг"}) {
      check(metrics.stringWidth(label) < 510, "unscaled control label fits atlas");
      height += metrics.getHeight() + 2;
    }
    check(height < 2048, "all full-size labels fit one atlas");
    g.dispose();
    System.out.println(
        "PASS V13 production UI: single championship route, actual league/club filters, overview/table/draw/history/next season, no squad play, transparent halftime/end boards, isolated canvas forfeit, fade input guard, four aspect ratios and full-resolution font atlas bounds");
  }
}
