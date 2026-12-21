// UFG_MODIFIED_NOTICE: Cached transfer-market filtering and stable free-agent tail, 2026-10-18.
package org.libsdl.app;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import java.util.Locale;

final class UFGMarketQuery {
  static final String FREE = "@free";
  private UFGMobileModel source;
  private String text = "", club = "";
  private int tab = -1, sort = -1;
  private final List<UFGMobileModel.PlayerCard> result = new ArrayList<>();
  List<UFGMobileModel.PlayerCard> select(
      UFGMobileModel model, String search, String clubCode, int marketTab, int order) {
    String query = search.trim().toLowerCase(Locale.ROOT);
    if (source == model && text.equals(query) && club.equals(clubCode) && tab == marketTab
        && sort == order)
      return result;
    source = model;
    text = query;
    club = clubCode;
    tab = marketTab;
    sort = order;
    result.clear();
    for (UFGMobileModel.PlayerCard p : model.market) {
      if (marketTab == 1 && !p.owned)
        continue;
      if (FREE.equals(clubCode) ? !p.clubCode.isEmpty()
                                : !clubCode.isEmpty() && !clubCode.equals(p.clubCode))
        continue;
      if (!query.isEmpty()
          && !(p.name + " " + p.role + " " + UFGPositions.shortLabel(p.role) + " "
              + UFGPositions.fullLabel(p.role) + " " + p.clubName)
                  .toLowerCase(Locale.ROOT)
                  .contains(query))
        continue;
      result.add(p);
    }
    Comparator<UFGMobileModel.PlayerCard> secondary = order == 1
        ? Comparator.comparingLong(p -> p.price)
        : order == 2
        ? Comparator.comparing(p -> p.name.toLowerCase(Locale.ROOT))
        : Comparator
              .comparingInt(
                  (UFGMobileModel.PlayerCard p) -> p.ratingSource.equals("UNRATED") ? -1 : p.rating)
              .reversed();
    result.sort(
        Comparator.comparingInt((UFGMobileModel.PlayerCard p) -> p.clubCode.isEmpty() ? 1 : 0)
            .thenComparing(secondary)
            .thenComparing(p -> p.name)
            .thenComparingInt(p -> p.id));
    return result;
  }
}
