// UFG_MODIFIED_NOTICE: 20.13 actual market renderer, media identities and preserved portraits.
package org.libsdl.app;
import java.nio.file.*;
import java.util.*;
public final class UFGMediaPlayersTest {
  static void check(boolean b, String s) {
    if (!b)
      throw new AssertionError(s);
  }
  public static void main(String[] args) throws Exception {
    Path assets = Paths.get(args[0]), out = Paths.get(args[1]);
    Files.createDirectories(out);
    UFGMobileModel m = UFGMarket2026UiTest.load(assets);
    UFGMobileScene s = new UFGMobileScene();
    s.marketClubCode = "UBOY";
    String[] sources = {"CUSTOM_FARRUKH", "CUSTOM_ABDUJABBOROV", "CUSTOM_ISRAILOV"};
    int[] ratings = {81, 83, 82};
    String[] roles = {"ОПЗ", "ЛН", "ЛН"};
    for (int[] size : new int[][] {{1280, 720}, {2400, 1080}, {1600, 900}, {1024, 768}}) {
      s.marketSelection = 0;
      UFGPlayerDetailsTest.Capture c =
          UFGPlayerDetailsTest.draw(s, m, assets, out, size[0], size[1], "unwanted_" + size[0]);
      check(s.hits.stream().filter(h -> h.id.equals("local.marketDetails")).count() == 3,
          "all three media cards visible");
      check(c.words.stream().noneMatch(v -> v.contains("лет")),
          "unknown media ages absent from list");
      check(c.words.contains("лн") && !c.words.contains("ЛН"),
          "user-requested literal lowercase Cyrillic лн on cards");
      for (int i = 0; i < 3; i++) {
        final String source = sources[i];
        UFGMobileModel.PlayerCard p =
            m.market.stream().filter(v -> v.sourceID.equals(source)).findFirst().get();
        check(p.rating == ratings[i] && UFGPositions.shortLabel(p.role).equals(roles[i]),
            "user-defined rating and natural position");
        check(p.clubCode.equals("UBOY") && p.clubLogo.endsWith("/UBOY.png")
                && Files.isRegularFile(assets.resolve(p.avatar)),
            "club/crest/portrait binding");
        check(c.words.contains(p.name), "actual card name is visible");
        s.marketSelection = p.id;
        UFGPlayerDetailsTest.Capture d =
            UFGPlayerDetailsTest.draw(s, m, assets, out, size[0], size[1], p.model + "_" + size[0]);
        check(d.words.contains("ДРИБЛИНГ") && d.words.contains("ПАС"),
            "six-stat player details open");
        check(d.words.stream().noneMatch(
                  v -> v.contains("лет") || v.contains(" см") || v.contains(" кг")),
            "unverified personal biography is not displayed");
        check(s.hits.stream().noneMatch(h -> h.id.equals("local.marketDetails")),
            "modal isolates list taps");
      }
    }
    for (String source : new String[] {
             "EA_20801", "EA_158023", "CUSTOM_IZZATJON", "CUSTOM_IZZAT_J", "CUSTOM_ABDUKHOLIQOV"}) {
      UFGMobileModel.PlayerCard p =
          m.market.stream().filter(v -> v.sourceID.equals(source)).findFirst().get();
      check(!p.avatar.isEmpty() && Files.isRegularFile(assets.resolve(p.avatar)),
          "explicit portrait exception preserved " + source);
    }
    s.marketSelection = 0;
    s.marketClubCode = "ALN";
    UFGPlayerDetailsTest.draw(s, m, assets, out, 1600, 900, "ronaldo");
    s.marketClubCode = "MIA";
    UFGPlayerDetailsTest.draw(s, m, assets, out, 1600, 900, "messi");
    System.out.println(
        "PASS three actual media cards/details at four aspects, literal lowercase Cyrillic лн, Latin names, no unverified age/height/weight, user ratings/roles, Unwanted Boys crest/model/portrait binding, modal isolation, original custom and Ronaldo/Messi portrait exceptions.");
  }
}
