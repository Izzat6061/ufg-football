// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

/** Port of donor BuildBootOverlay. Original artwork; no Home-menu image here. */
final class UFGStartupScene {
  private static int alpha(float a, int rgb) {
    return (Math.round(Math.max(0, Math.min(1, a)) * 255) << 24) | (rgb & 0xffffff);
  }
  private static void center(
      UFGMobileScene.Surface s, String text, float x, float y, float size, int c) {
    s.text(text, x - s.measure(text, size, true) / 2, y, size, c, true);
  }
  static void draw(UFGMobileScene.Surface s, UFGIntroState state, long now, float w, float h) {
    if (state.stage == UFGIntroState.DONE)
      return;
    if (state.stage == UFGIntroState.MENU) {
      s.rect(0, 0, w, h, 0, alpha(state.menuShade(now), 0));
      return;
    }
    s.rect(0, 0, w, h, 0, 0xff000000);
    if (state.stage == UFGIntroState.BLACK)
      return;
    if (state.stage == UFGIntroState.LOGO) {
      s.imageCover("ufg_splash.png", 0, 0, w, h);
      s.rect(0, 0, w, h, 0, 0x2e000000);
      float size = h * (176 / 720f) * state.logoScale(now);
      String word = "U F G";
      float x = w / 2 - s.measure(word, size, true) / 2, y = h * .55f, glow = h * (4 / 720f);
      int cyan = 0xb83dd9fa;
      s.italicText(word, x - glow, y, size, cyan);
      s.italicText(word, x + glow, y, size, cyan);
      s.italicText(word, x, y - glow, size, cyan);
      s.italicText(word, x, y + glow, size, cyan);
      s.italicText(word, x, y, size, 0xffeff7ff);
      s.rect(w * .24f, h * .616f, w * .14f, h * .004f, 0, 0xe63dd9fa);
      s.rect(w * .62f, h * .616f, w * .14f, h * .004f, 0, 0xe63ce3b3);
      s.rect(0, 0, w, h, 0, alpha(1 - state.logoAlpha(now), 0));
      return;
    }
    s.image("ufg_ronaldo.png", 0, 0, w, h);
    s.rect(0, 0, w, h, 0, 0x14000000);
    s.rect(0, h * .76f, w, h * .24f, 0, 0x85000000);
    if (state.stage == UFGIntroState.ART) {
      float pulse = .58f + Math.abs(((now * .00055f) % .84f) - .42f);
      center(s, "КОСНИТЕСЬ ЭКРАНА, ЧТОБЫ НАЧАТЬ", w / 2, h * .91f, h * (28 / 720f),
          alpha(pulse, 0xffffff));
    } else {
      float a = state.panelAlpha(now), x = w * .70f, y = h * .81f, bw = w * .265f, bh = h * .145f;
      s.rect(x, y, bw, bh, 5, alpha(a * .94f, 0x060b11));
      float cx = x + bw * .145f, cy = y + bh * .52f, r = bh * .24f;
      for (int i = 0; i < 10; i++) {
        double angle = i * Math.PI / 5 + (now % 1200) * Math.PI / 600;
        s.line(cx + (float) Math.cos(angle) * r * .77f, cy + (float) Math.sin(angle) * r * .77f,
            cx + (float) Math.cos(angle) * r, cy + (float) Math.sin(angle) * r,
            alpha(a * (.18f + .075f * i), 0x3dd9fa), Math.max(2, h * .005f));
      }
      s.text(state.status(now), x + bw * .28f, y + bh * .42f, h * (16 / 720f), alpha(a, 0xffffff),
          true);
      s.rect(x + bw * .28f, y + bh * .66f, bw * .64f, bh * .09f, 0, alpha(a * .11f, 0xffffff));
      s.rect(x + bw * .28f, y + bh * .66f, bw * .64f * state.progress(now), bh * .09f, 0,
          alpha(a, 0x3dd9fa));
    }
    float opacity = state.stage == UFGIntroState.EXIT ? state.exitAlpha(now) : state.artAlpha(now);
    s.rect(0, 0, w, h, 0, alpha(1 - opacity, 0));
  }
}
