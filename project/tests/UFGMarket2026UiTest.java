// UFG_MODIFIED_NOTICE: Actual catalogue/layout/filter regression and visual probes, 2026-10-18.
package org.libsdl.app;
import java.nio.file.*;
import java.io.File;
import java.util.*;

public final class UFGMarket2026UiTest {
  static void check(boolean v, String why) {
    if (!v)
      throw new AssertionError(why);
  }
  static UFGMobileModel load(Path assets) throws Exception {
    UFGMobileModel m = new UFGMobileModel();
    m.kind = "market";
    m.marketActive = true;
    m.marketClub = "Real Madrid";
    m.transferBudget = 60000000;
    Map<String, UFGMobileModel.Team> clubs = new HashMap<>();
    int id = 0;
    for (String row : Files.readAllLines(assets.resolve("media/donor/clubs.tsv"))) {
      String[] t = row.split("\t", -1);
      UFGMobileModel.Team c =
          new UFGMobileModel.Team(++id, t[3], t[4], "databases/default/" + t[7], t[11]);
      c.code = t[0];
      c.leagueID = Integer.parseInt(t[2]);
      c.playable = t[12].equals("1");
      m.marketClubs.add(c);
      clubs.put(c.code, c);
    }
    for (String row : Files.readAllLines(assets.resolve("media/donor/players.tsv"))) {
      String[] t = row.split("\t", -1);
      UFGMobileModel.PlayerCard p = new UFGMobileModel.PlayerCard();
      p.id = ++id;
      p.sourceID = t[0];
      p.name = t[1];
      p.age = Integer.parseInt(t[2]);
      p.role = t[3];
      p.rating = Integer.parseInt(t[4]);
      for (int k = 0; k < 9; k++) p.stats[k] = Integer.parseInt(t[k + 5]);
      p.price = Long.parseLong(t[14]);
      p.model = t[15];
      p.avatar = t[16];
      p.clubCode = t[17];
      p.ratingSource = t[18];
      p.height = Float.parseFloat(t[20]);
      p.weight = Integer.parseInt(t[21]);
      p.alternateRoles = t[22];
      p.canBuy = true;
      p.slot = -1;
      UFGMobileModel.Team c = clubs.get(p.clubCode);
      if (c != null) {
        p.clubID = c.id;
        p.clubName = c.name;
        p.clubLogo = c.logo;
        p.leagueID = c.leagueID;
      }
      m.market.add(p);
    }
    Map<String, int[]> stats = new HashMap<>();
    for (String row : Files.readAllLines(assets.resolve("media/donor/card_stats.tsv"))) {
      String[] t = row.split("\t");
      int[] v = new int[6];
      for (int i = 0; i < 6; i++) v[i] = Integer.parseInt(t[i + 1]);
      stats.put(t[0], v);
    }
    for (UFGMobileModel.PlayerCard p : m.market) {
      int[] v = stats.get(p.sourceID);
      if (v != null)
        p.detailStats = v;
    }
    return m;
  }
  static boolean hit(UFGMobileScene s, String id, String value) {
    return s.hits.stream().anyMatch(
        h -> h.id.equals(id) && (value == null || h.value.equals(value)));
  }
  static void draw(UFGMobileScene s, UFGMobileModel m, int w, int h, Path out, String name,
      Path assets) throws Exception {
    UFGMobilePreview.draw(s, m, w, h, out.resolve(name + ".png").toString(), assets.toFile());
  }
  public static void main(String[] args) throws Exception {
    Path assets = Paths.get(args[0]), out = Paths.get(args[1]);
    Files.createDirectories(out);
    UFGMobileModel m = load(assets);
    check(m.market.size() == 1660 && m.marketClubs.size() == 58, "complete actual catalogue");
    UFGMarketQuery q = new UFGMarketQuery();
    List<UFGMobileModel.PlayerCard> all = q.select(m, "", "", 0, 0);
    boolean free = false;
    for (UFGMobileModel.PlayerCard p : all) {
      if (p.clubCode.isEmpty())
        free = true;
      else
        check(!free, "all free agents remain at list end");
    }
    check(all.subList(all.size() - 3, all.size())
              .stream()
              .allMatch(p -> p.sourceID.startsWith("CUSTOM_")),
        "three user-defined clubless media identities at tail");
    check(q.select(m, "", UFGMarketQuery.FREE, 0, 0).size() == 3, "free-agent filter");
    check(q.select(m, "", "UBOY", 0, 0).size() == 3,
        "Unwanted Boys contains the three supplied media players");
    check(q.select(m, "", "ALN", 0, 0)
              .stream()
              .anyMatch(p -> p.sourceID.equals("EA_20801") && p.rating == 85),
        "Ronaldo in Al Nassr, official FC26 rating");
    check(q.select(m, "", "MIA", 0, 0)
              .stream()
              .anyMatch(p -> p.sourceID.equals("EA_158023") && p.rating == 86),
        "Messi in Miami, official FC26 rating");
    check(q.select(m, "", "MIA", 0, 0)
              .stream()
              .anyMatch(p -> p.sourceID.equals("EA_176580") && p.rating == 79),
        "Suarez in Miami, official FC26 rating");
    check(q.select(m, "ЛН", "", 0, 0)
              .stream()
              .allMatch(p
                  -> UFGPositions.fullLabel(p.role).toLowerCase(Locale.ROOT).contains("лн")
                      || UFGPositions.shortLabel(p.role).contains("ЛН")
                      || p.name.toLowerCase(Locale.ROOT).contains("лн")),
        "Russian position search");
    String[][] roles = {{"LB", "ЛЗ"}, {"LM", "ЛПЗ"}, {"LW", "ЛН"}, {"RB", "ПЗ"}, {"RM", "ППЗ"},
        {"RW", "ПН"}, {"GK", "ВР"}, {"CB", "ЦЗ"}, {"CDM", "ОПЗ"}, {"CM", "ЦПЗ"}, {"CAM", "АПЗ"},
        {"ST", "ЦН"}, {"D/WB L", "ЛЗ"}, {"AM R", "ПН"}};
    for (String[] pair : roles)
      check(UFGPositions.shortLabel(pair[0]).equals(pair[1]),
          "distinct defender/midfielder/forward wing labels: " + pair[0]);
    for (UFGMobileModel.PlayerCard p : m.market)
      check(!UFGPositions.shortLabel(p.role).equals("—"),
          "every current primary position is recognized: " + p.role);
    for (int[] size : new int[][] {{1280, 720}, {2400, 1080}, {1600, 900}, {1024, 768}}) {
      UFGMobileScene s = new UFGMobileScene();
      draw(s, m, size[0], size[1], out, "market_" + size[0] + "x" + size[1], assets);
      check(hit(s, "local.marketFilter", null) && hit(s, "local.marketSort", null),
          "fixed filter and sort footer");
      List<UFGMobileScene.Hit> cards = new ArrayList<>();
      for (UFGMobileScene.Hit h : s.hits)
        if (h.id.equals("local.marketDetails"))
          cards.add(h);
      check(cards.size() >= 3 && cards.size() <= 6, "only visible rows have hit boxes");
      float x = cards.get(0).x, width = cards.get(0).w, bottom = 0;
      float virtualHeight = size[1] / Math.min(size[0] / 1080f, size[1] / 600f);
      for (UFGMobileScene.Hit h : cards) {
        check(h.h > 0 && h.x == x && h.w == width && h.y >= bottom,
            "one aligned column with separated positive hit rectangles");
        bottom = h.y + h.h;
        check(h.y + h.h <= virtualHeight - 83 + .01, "rows cannot overlap footer");
      }
      s.marketFilterStage = 1;
      s.scroll = 0;
      draw(s, m, size[0], size[1], out, "filter_" + size[0] + "x" + size[1], assets);
      check(hit(s, "local.marketClubTeams", null) && hit(s, "local.marketFree", null)
              && !hit(s, "local.marketDetails", null),
          "modal traps touch and exposes both requested filters");
      s.marketFilterStage = 2;
      draw(s, m, size[0], size[1], out, "leagues_" + size[0] + "x" + size[1], assets);
      check(hit(s, "local.marketLeague", null) && !hit(s, "local.marketDetails", null),
          "league level isolated");
      s.marketFilterStage = 3;
      s.marketFilterLeague = 8;
      s.scroll = 0;
      draw(s, m, size[0], size[1], out, "media_" + size[0] + "x" + size[1], assets);
      check(hit(s, "local.marketClub", "UBOY"),
          "Media League contains Unwanted Boys with supplied crest");
    }
    UFGMobileScene s = new UFGMobileScene();
    s.marketClubCode = "ALN";
    draw(s, m, 2400, 1080, out, "al_nassr", assets);
    s.marketClubCode = "MIA";
    draw(s, m, 2400, 1080, out, "inter_miami", assets);
    s.marketClubCode = UFGMarketQuery.FREE;
    draw(s, m, 2400, 1080, out, "free_agents", assets);
    UFGMobileModel.PlayerCard ronaldo =
        m.market.stream().filter(p -> p.sourceID.equals("EA_20801")).findFirst().get();
    s.marketSelection = ronaldo.id;
    draw(s, m, 1600, 900, out, "ronaldo_details", assets);
    check(hit(s, "market_buy", Integer.toString(ronaldo.id)),
        "native stable player ID used for purchase");
    UFGMobileModel changed = load(assets);
    UFGMobileModel.PlayerCard moved =
        changed.market.stream().filter(p -> p.sourceID.equals("EA_20801")).findFirst().get();
    UFGMobileModel.Team madrid =
        changed.marketClubs.stream().filter(t -> t.code.equals("RMA")).findFirst().get();
    moved.owned = true;
    moved.clubCode = madrid.code;
    moved.clubLogo = madrid.logo;
    moved.clubName = madrid.name;
    moved.clubID = madrid.id;
    moved.leagueID = madrid.leagueID;
    check(q.select(changed, "", "ALN", 0, 0).stream().noneMatch(p -> p.sourceID.equals("EA_20801")),
        "purchase leaves source-club filter");
    check(q.select(changed, "", "RMA", 1, 0).contains(moved),
        "purchase enters owned destination-club filter");
    s.marketSelection = 0;
    s.marketClubCode = "RMA";
    s.marketTab = 1;
    draw(s, changed, 2400, 1080, out, "purchased_badge", assets);
    long start = System.nanoTime();
    List<UFGMobileModel.PlayerCard> cached = q.select(changed, "", "RMA", 1, 0);
    for (int i = 0; i < 10000; i++)
      check(
          q.select(changed, "", "RMA", 1, 0) == cached, "unchanged frame reuses filtered ordering");
    System.out.println(
        "PASS actual 1660-player catalogue, 58 club filters, Russian wing positions, 4 aspect ratios, single-column/visible-only row layout, modal touch isolation, free-agent tail, destination badge/filter update; 10000 cached queries "
        + ((System.nanoTime() - start) / 1000000) + "ms on host (not phone FPS).");
  }
}
