// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

/** Aspect-preserving, bounded GLES surface dimensions, testable without Android. */
final class UFGRenderBudget {
  static int[] calculate(int displayW, int displayH, int quality) {
    return calculate(displayW, displayH, quality, 1f);
  }
  /** {@code scale} in [0.5, 1] multiplies the tier budget (adaptive resolution). */
  static int[] calculate(int displayW, int displayH, int quality, float scale) {
    int[] size = budget(displayW, displayH, quality);
    float s = Math.max(.5f, Math.min(1f, scale));
    if (s >= 1f || size[0] <= 2)
      return size;
    return new int[] {Math.max(2, ((int) (size[0] * s) / 2) * 2),
        Math.max(2, ((int) (size[1] * s) / 2) * 2)};
  }
  private static int[] budget(int displayW, int displayH, int quality) {
    if (displayW <= 0 || displayH <= 0)
      return new int[] {2, 2};
    int tier = Math.max(0, Math.min(UFGFilmMode.DISPLAY, quality));
    // 2026.21: High = FullHD + 4x MSAA (was up to QHD), Balanced = 900p (new
    // default), Light = 720p. Adaptive scaling in UFGSurface works below these.
    // 2027.56: the trailer on high uses the display's own pixels, up to 1440 lines (UFGFilmMode).
    int limitLong = tier == 3 ? 3200 : tier == 2 ? 2400 : tier == 1 ? 2000 : 1600;
    int limitShort = tier == 3 ? 1440 : tier == 2 ? 1080 : tier == 1 ? 900 : 720;
    int longSide = Math.max(displayW, displayH), shortSide = Math.min(displayW, displayH);
    float scale =
        Math.min(1f, Math.min(limitLong / (float) longSide, limitShort / (float) shortSide));
    return new int[] {Math.max(2, ((int) (displayW * scale) / 2) * 2),
        Math.max(2, ((int) (displayH * scale) / 2) * 2)};
  }
}
