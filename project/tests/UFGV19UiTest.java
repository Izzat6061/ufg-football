// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.io.File;
import java.awt.image.BufferedImage;
import java.awt.Graphics2D;
public final class UFGV19UiTest {
  public static void main(String[] args) throws Exception {
    File assets = new File(args[0]), out = new File(args[1]);
    out.mkdirs();
    UFGMobileModel m = UFGMobilePreview.model();
    m.kind = "playing";
    for (int time : new int[] {1500, 2000, 6000, 10500, 14500}) {
      m.actualMs = time;
      UFGMobileScene scene = new UFGMobileScene();
      StringBuilder text = new StringBuilder();
      BufferedImage b = new BufferedImage(1600, 900, BufferedImage.TYPE_INT_ARGB);
      Graphics2D g = b.createGraphics();
      UFGMobilePreview.Surface s = new UFGMobilePreview.Surface(g, assets) {
        @Override
        void word(String value) {
          text.append(value).append('\n');
        }
      };
      scene.render(s, m, 1600, 900);
      g.dispose();
      javax.imageio.ImageIO.write(b, "png", new File(out, "intro_" + time + ".png"));
      UFGMobilePreview.check(text.toString().contains("ПРОПУСТИТЬ"), "Russian skip visible");
      if (time == 2000)
        UFGMobilePreview.check(
            text.toString().contains("VS") && !text.toString().contains("БОЛЕЛЬЩИКИ"),
            "team banner replaces fan sector shots");
      // 2027.62: no close-up of one player with his name between the stands and the line-ups
      if (time == 6000)
        UFGMobilePreview.check(!text.toString().contains("Стартовый состав"), "only the stands");
      if (time > 10000)
        UFGMobilePreview.check(
            text.toString().contains("Стартовый состав"), "starting XI slate over corner camera");
      UFGMobilePreview.check(
          !text.toString().contains("O'TKAZISH") && !text.toString().contains("UCHRASHUV"),
          "no Uzbek presentation labels");
      UFGMobilePreview.check(scene.hits.stream().anyMatch(h -> h.id.equals("presentation_skip")),
          "skip remains actionable");
    }
    // 2027.56: at its end the picture goes to black, stays, and opens on the ready teams.
    UFGMobileScene fade = new UFGMobileScene();
    m.actualMs = 10000;
    UFGMobilePreview.check(fade.introBlack(m) == 0, "no black in the middle of the presentation");
    float before = 0;
    for (int past = 0; past <= UFGMobileModel.INTRO_FADE + UFGMobileModel.INTRO_BLACK; past += 50) {
      m.introOut = past;
      m.actualMs = Math.min(m.introMs, m.introPlan[5] + past);
      float black = fade.introBlack(m);
      UFGMobilePreview.check(black >= before, "goes to black without a jump back");
      before = black;
    }
    UFGMobilePreview.check(before == 1 && m.introOver() && m.introRunning(),
        "fully black while the teams take their places");
    for (int past = UFGMobileModel.INTRO_FADE + UFGMobileModel.INTRO_BLACK;
        past < UFGMobileModel.INTRO_FADE + UFGMobileModel.INTRO_BLACK + UFGMobileModel.INTRO_OPEN; past += 50) {
      m.introOut = past;
      float black = fade.introBlack(m);
      UFGMobilePreview.check(black <= before && before - black < .12f, "opens smoothly");
      before = black;
    }
    m.introOut = -1;
    UFGMobilePreview.check(before < .03f && fade.introBlack(m) == 0 && !m.introRunning(), "the match is live");
    for (int hold : new int[] {50, 100, 120, 400, 1000})
      for (int action : new int[] {UFGGestureState.PASS, UFGGestureState.THROUGH})
        for (int dy : new int[] {-80, 80}) {
          UFGGestureState state = new UFGGestureState();
          state.down(1, UFGGestureState.STICK, 100, 100, 900);
          state.move(1, 170, 100, 100);
          state.down(2, action, 900, 500, 1000);
          state.move(2, 900, 500 + dy, 100);
          state.up(2, 1000 + hold);
          UFGMobilePreview.check(
              (state.mask() & (8 | UFGGestureState.LOFT_FLAG)) == (8 | UFGGestureState.LOFT_FLAG)
                  && state.actionCharge == UFGGestureState.loftCharge(hold) && state.actionCharge >= .62f
                  && state.actionCharge <= 1f,
              "up/down is always a high ball; held it goes further (2027.62)");
          UFGMobilePreview.check(
              state.stickActive() && state.x > .99f, "swiping never steals joystick");
        }
    for (int angle = 0; angle < 360; angle += 30) {
      UFGGestureState state = new UFGGestureState();
      state.down(1, UFGGestureState.STICK, 100, 100, 0);
      double a = Math.toRadians(angle);
      state.move(1, 100 + (float) Math.cos(a) * 40, 100 + (float) Math.sin(a) * 40, 100);
      UFGMobilePreview.check(
          Math.abs(state.x - Math.cos(a)) < .002 && Math.abs(state.y - Math.sin(a)) < .002,
          "unfiltered direction in the current event");
    }
    System.out.println(
        "PASS V19 Canvas intro/skip, vertical loft with simultaneous joystick, immediate 360 degree input");
  }
}
