// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-11-30; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
public final class UFGRenderBudgetTest {
  static void ok(boolean value, String why) {
    if (!value)
      throw new AssertionError(why);
  }
  public static void main(String[] args) {
    int[] high = UFGRenderBudget.calculate(2400, 1080, 2);
    ok(high[0] == 2400 && high[1] == 1080, "high keeps FullHD phone pixels");
    int[] med = UFGRenderBudget.calculate(2400, 1080, 1);
    ok(med[1] == 900 && med[0] == 2000, "balanced (default) renders 900p on FullHD");
    int[] low = UFGRenderBudget.calculate(2400, 1080, 0);
    ok(low[0] == 1600 && low[1] == 720, "light renders 720p");
    int[] qhd = UFGRenderBudget.calculate(3200, 1440, 2);
    ok(qhd[0] == 2400 && qhd[1] == 1080, "QHD panels are capped at FullHD on high");
    for (int tier = 0; tier < 3; tier++)
      for (int[] dims : new int[][] {{3840, 2160}, {1441, 721}, {2561, 1441}, {720, 1600}}) {
        int[] r = UFGRenderBudget.calculate(dims[0], dims[1], tier);
        ok(r[0] <= dims[0] && r[1] <= dims[1] && r[0] % 2 == 0 && r[1] % 2 == 0,
            "even dimensions, no upscale");
        ok(Math.abs(r[0] / (double) r[1] - dims[0] / (double) dims[1]) < .008,
            "odd/portrait display aspect");
      }
    int[] scaled = UFGRenderBudget.calculate(2400, 1080, 1, .7f);
    ok(scaled[0] == 1400 && scaled[1] == 630, "adaptive 70% of the 900p budget");
    int[] floor = UFGRenderBudget.calculate(2400, 1080, 1, .1f);
    ok(floor[1] == 450, "adaptive scale never below 50%");
    int[] small = UFGRenderBudget.calculate(1024, 576, 2);
    ok(small[0] == 1024 && small[1] == 576, "small devices never upscaled");
    int[] tall = UFGRenderBudget.calculate(1080, 2400, 2);
    ok(tall[0] == high[1] && tall[1] == high[0], "portrait and landscape symmetric");
    int[] invalid = UFGRenderBudget.calculate(0, 0, 2);
    ok(invalid[0] == 2 && invalid[1] == 2, "unmeasured display safe");
    System.out.println("PASS: rebalanced quality tiers, adaptive scale bounds, aspect preserved");
  }
}
