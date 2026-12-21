// UFG_MODIFIED_NOTICE: Successful persisted purchase, never selection, 2026-11-17.
package org.libsdl.app;
final class UFGPurchaseReceipt {
  private long seen = -1;
  int consume(UFGMobileModel next) {
    long serial = next.purchaseEvent;
    if (seen < 0) {
      seen = serial;
      return 0;
    }
    if (serial == seen)
      return 0;
    seen = serial;
    if (!"market".equals(next.kind) || serial <= 0 || next.purchasedPlayer <= 0)
      return 0;
    for (UFGMobileModel.PlayerCard p : next.market)
      if (p.id == next.purchasedPlayer && p.owned)
        return p.id;
    return 0;
  }
}
