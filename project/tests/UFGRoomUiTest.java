// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.io.File;
public final class UFGRoomUiTest {
  static void actions(UFGMobileScene s, String... ids) {
    for (String id : ids) {
      UFGMobileScene.Hit hit = s.hits.stream()
                                   .filter(h -> h.id.equals(id))
                                   .findFirst()
                                   .orElseThrow(() -> new AssertionError("missing " + id));
      UFGMobilePreview.check(
          s.at(hit.x + hit.w / 2, hit.y + hit.h / 2) == hit, "unobstructed " + id);
    }
  }
  public static void main(String[] args) throws Exception {
    File assets = new File(args[0]), out = new File(args[1]);
    out.mkdirs();
    for (int[] size : new int[][] {{1600, 900}, {2400, 1080}, {1200, 900}, {2340, 1080}}) {
      UFGMobileModel m = UFGMobilePreview.model();
      UFGMobileScene s = new UFGMobileScene();
      m.kind = "home";
      UFGMobilePreview.draw(s, m, size[0], size[1],
          new File(out, "room_home_" + size[0] + ".png").toString(), assets);
      actions(s, "room", "career", "market", "quick_match", "team");
      m.kind = "room";
      m.roomClub = "Real Madrid";
      m.roomStatus = "Xona oching yoki do'stingizga ulaning";
      UFGMobilePreview.draw(s, m, size[0], size[1],
          new File(out, "room_lobby_" + size[0] + ".png").toString(), assets);
      actions(s, "room_host", "room_join", "room_search", "local.primaryTeam", "room_leave");
      m.roomRole = 1;
      m.roomConnected = true;
      m.roomPeer = "Barcelona";
      m.roomAddress = "192.168.43.1";
      m.roomStatus = "Do'stingiz ulandi";
      UFGMobilePreview.draw(s, m, size[0], size[1],
          new File(out, "room_ready_" + size[0] + ".png").toString(), assets);
      actions(s, "room_start", "room_leave");
      UFGMobilePreview.check(s.hits.stream().noneMatch(h -> h.id.equals("local.primaryTeam")),
          "connected roster cannot change");
      m.kind = "roomLost";
      m.roomStatus = "Aloqa uzildi. Xonaga qayta ulaning.";
      UFGMobilePreview.draw(s, m, size[0], size[1],
          new File(out, "room_lost_" + size[0] + ".png").toString(), assets);
      actions(s, "room_leave");
      m.kind = "market";
      m.marketActive = true;
      m.marketClub = "Real Madrid";
      m.transferBudget = -30000000;
      UFGMobileModel.PlayerCard card = new UFGMobileModel.PlayerCard();
      card.id = 100;
      card.name = "Cristiano Ronaldo";
      card.role = "CF";
      card.canBuy = true;
      card.price = 40000000;
      card.rating = 95;
      m.market.add(card);
      s.marketSelection = 100;
      UFGMobilePreview.draw(s, m, size[0], size[1],
          new File(out, "debt_purchase_" + size[0] + ".png").toString(), assets);
      actions(s, "market_buy");
      card.owned = true;
      card.slot = -1;
      card.canBuy = false;
      UFGMobilePreview.draw(s, m, size[0], size[1],
          new File(out, "transfer_bench_" + size[0] + ".png").toString(), assets);
      actions(s, "market_starter", "market_sell");
    }
    System.out.println(
        "PASS four aspect ratios: room menu/lobby/club selection/host start/leave/loss, career-free purchase while in debt and reserve-to-starter actions.");
  }
}
