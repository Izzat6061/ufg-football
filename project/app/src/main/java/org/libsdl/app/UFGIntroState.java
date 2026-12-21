// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

/** Donor UFGFrontEndUI BootSequence/LoginSequence, in unscaled local time. */
final class UFGIntroState {
  static final int LOGO = 0, BLACK = 1, ART = 2, PANEL = 3, EXIT = 4, MENU = 5, DONE = 6;
  static final long LOGO_MS = 6550, BLACK_MS = 2000, ART_FADE_MS = 600, LOAD_MS = 6050,
                    FADE_MS = 480, MENU_MS = 450;
  int stage = LOGO;
  private long start, panelStart, exitStart, pausedAt = -1;
  UFGIntroState(long now) {
    start = now;
  }
  static float smooth(float v) {
    v = Math.max(0, Math.min(1, v));
    return v * v * (3 - 2 * v);
  }
  static float easeOut(float v) {
    v = Math.max(0, Math.min(1, v));
    float q = 1 - v;
    return 1 - q * q * q;
  }
  void update(long now, boolean ready) {
    if (pausedAt >= 0)
      return;
    if (stage == LOGO && now - start >= LOGO_MS)
      stage = BLACK;
    if (stage == BLACK && now - start >= LOGO_MS + BLACK_MS)
      stage = ART;
    if (stage == PANEL && now - panelStart >= LOAD_MS && ready) {
      stage = EXIT;
      exitStart = now;
    }
    if (stage == EXIT && now - exitStart >= FADE_MS)
      stage = MENU;
    if (stage == MENU && now - exitStart >= FADE_MS + MENU_MS)
      stage = DONE;
  }
  void tap(long now, boolean ready) {
    update(now, ready);
    if (stage == ART && now - start >= LOGO_MS + BLACK_MS + ART_FADE_MS) {
      stage = PANEL;
      panelStart = now;
    }
  }
  float logoAlpha(long now) {
    float t = now - start;
    return easeOut((t - 450) / 750f) * (1 - smooth((t - 5850) / 650f)) * smooth((t - 450) / 650f);
  }
  float logoScale(long now) {
    return now - start < 1200 ? 1 : .88f + .12f * easeOut((now - start - 1200) / 650f);
  }
  float artAlpha(long now) {
    float t = now - start - LOGO_MS - BLACK_MS;
    return easeOut(t / 600f) * smooth(t / 550f);
  }
  float panelAlpha(long now) {
    return easeOut((now - panelStart) / 250f);
  }
  float progress(long now) {
    return smooth((now - panelStart - 250) / 5600f);
  }
  String status(long now) {
    float p = Math.max(0, Math.min(1, (now - panelStart - 250) / 5600f));
    return p < .25f ? "ПРОВЕРКА ПРОФИЛЯ"
        : p < .55f  ? "ЗАГРУЗКА СОБЫТИЙ"
        : p < .83f  ? "ПОДГОТОВКА КЛУБА"
                    : "ГОТОВО";
  }
  float exitAlpha(long now) {
    return 1 - easeOut((now - exitStart) / (float) FADE_MS);
  }
  float menuShade(long now) {
    return 1 - easeOut((now - exitStart - FADE_MS) / (float) MENU_MS);
  }
  long elapsed(long now) {
    return now - start;
  }
  void pause(long now) {
    if (pausedAt < 0)
      pausedAt = now;
  }
  void resume(long now) {
    if (pausedAt >= 0) {
      long dt = now - pausedAt;
      start += dt;
      panelStart += dt;
      exitStart += dt;
      pausedAt = -1;
    }
  }
}
