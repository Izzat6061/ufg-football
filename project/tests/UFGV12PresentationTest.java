// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.awt.*;
import java.awt.geom.Path2D;
import java.awt.image.BufferedImage;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.*;
import javax.imageio.ImageIO;

public final class UFGV12PresentationTest {
  static void check(boolean yes, String why) {
    if (!yes)
      throw new AssertionError(why);
  }
  static final class Capture extends UFGMobilePreview.Surface {
    final java.util.List<String> words = new ArrayList<>();
    final java.util.List<String> pictures = new ArrayList<>();
    Capture(Graphics2D g, File a) {
      super(g, a);
    }
    void word(String t) {
      words.add(t);
    }
    public boolean image(String p, float x, float y, float w, float h) {
      pictures.add(p);
      return super.image(p, x, y, w, h);
    }
  }
  static Capture render(UFGMobileScene scene, UFGMobileModel m, File assets, File out, String name)
      throws Exception {
    BufferedImage image = new BufferedImage(1600, 900, BufferedImage.TYPE_INT_ARGB);
    Graphics2D g = image.createGraphics();
    g.scale(4 / 3f, 4 / 3f);
    Capture capture = new Capture(g, assets);
    scene.render(capture, m, 1200, 675);
    g.dispose();
    ImageIO.write(image, "png", new File(out, name));
    return capture;
  }
  public static void main(String[] args) throws Exception {
    File assets = new File(args[0]), out = new File(args[1]);
    out.mkdirs();
    Font controlFont =
        Font.createFont(Font.TRUETYPE_FONT, new File(assets, "media/fonts/ubuntu/Ubuntu-B.ttf"));
    for (int cp = 0x410; cp <= 0x44f; cp++)
      check(controlFont.canDisplay(cp), "native Cyrillic glyph U+" + Integer.toHexString(cp));
    check(controlFont.canDisplay(0x401) && controlFont.canDisplay(0x451), "Yo glyphs supported");
    UFGMobileModel m = UFGMobilePreview.model();
    UFGMobileScene scene = new UFGMobileScene();
    m.kind = "menu";
    m.section = "careerSelect";
    for (String id : new String[] {"btn_ownercareer", "btn_mycoach", "btn_playercareer",
             "btn_continue", "btn_career_load_slots"}) {
      UFGMobileModel.Item item = new UFGMobileModel.Item();
      item.id = id;
      m.items.add(item);
    }
    Capture c = render(scene, m, assets, out, "UFG_26_Career_RU.png");
    check(c.words.contains("КЛУБ") && c.words.contains("ТРЕНЕР") && c.words.contains("ФУТБОЛИСТ"),
        "clear Russian career paths");
    for (String id : new String[] {"btn_ownercareer", "btn_mycoach", "btn_playercareer",
             "btn_continue", "btn_career_load_slots"})
      check(
          scene.hits.stream().anyMatch(h -> h.id.equals("item:" + id)), "real career action " + id);
    m.section = "";
    m.kind = "playing";
    m.actualMs = 6000;
    c = render(scene, m, assets, out, "UFG_27_Intro_No_Captions.png");
    check(c.words.contains("VS") && c.words.stream().noneMatch(t -> t.contains("БОЛЕЛЬЩИКИ")),
        "stadium team banner replaces fan shots");
    m.kind = "broadcast";
    m.homeName = "FCB";
    m.awayName = "RMA";
    m.homeScore = 1;
    m.broadcastPhase = 1;
    m.broadcastElapsed = 3300;
    c = render(scene, m, assets, out, "UFG_28_Goal.png");
    check(c.words.contains("FCB") && c.words.contains("RMA") && !c.words.contains("ГОЛ!"),
        "compact corner scoreboard without central headline");
    check(scene.hits.isEmpty(), "no gameplay input during celebration");
    m.broadcastElapsed = m.celebrationWipeStart + 380;
    c = render(scene, m, assets, out, "UFG_29_UFG_Wipe.png");
    check(c.pictures.contains(UFGMenuKit.LOGO), "full brand wipe");
    m.broadcastPhase = 3;
    m.broadcastElapsed = 2000;
    c = render(scene, m, assets, out, "UFG_30_Replay.png");
    check(c.words.contains("ПОВТОР"), "replay indicator");
    check(scene.hits.size() == 1 && scene.hits.get(0).id.equals("broadcast_skip"),
        "replay only exposes safe skip");
    m.broadcastPhase = 4;
    m.broadcastElapsed = 380;
    c = render(scene, m, assets, out, "UFG_31_Return_Wipe.png");
    check(c.pictures.contains(UFGMenuKit.LOGO), "second wipe before kickoff");
    m.broadcastPhase = 5;
    m.broadcastElapsed = 400;
    c = render(scene, m, assets, out, "UFG_32_Return_Clear.png");
    check(!c.pictures.contains(UFGMenuKit.LOGO) && scene.hits.isEmpty(),
        "return overlay releases without controls leaking");

    // Exercise the actual Android-free geometry recording path used by JNI/GLES.
    for (int mode = 0; mode < 4; mode++) {
      BufferedImage image = new BufferedImage(1600, 900, BufferedImage.TYPE_INT_ARGB);
      Graphics2D g = image.createGraphics();
      g.scale(4 / 3f, 4 / 3f);
      g.setColor(new Color(0xff173a26, true));
      g.fillRect(0, 0, 1200, 675);
      UFGMobilePreview.Surface metrics = new UFGMobilePreview.Surface(g, assets) {
        void font(float size, boolean bold) {
          g.setFont(controlFont.deriveFont(size));
        }
      };
      UFGGameCanvas canvas = new UFGGameCanvas(metrics);
      canvas.begin(0, 0);
      UFGControlLayout layout = new UFGControlLayout();
      layout.size(1200, 675);
      UFGGestureState state = new UFGGestureState();
      state.down(1, UFGGestureState.STICK, 150, 510, 1000);
      state.move(1, 175, 485, layout.stickRadius);
      if (mode >= 2) {
        state.down(2, UFGGestureState.PASS, 950, 520, 1000);
        state.move(2, 950, 420, 100);
      }
      UFGControlScene.draw(
          canvas, layout, state, 1200, 675, false, mode == 1, mode == 3, .8f, 1400);
      check(canvas.count > 0 && canvas.count <= 36000 && canvas.count % 18 == 0,
          "bounded triangle recording");
      // 2027: + "вратарь" (7 glyphs) under Match-Up in defence: swipe down = keeper rush.
      // 2027.6: + the "вверх: вдвоём" hint (7 recorded glyph runs) over Dash-and-press: drag up = a second presser.
      check(canvas.textCount == (mode == 1 ? 56 : 28), "four button captions (two two-line in defence) and the keeper hint");
      check(canvas.labels.contains("Удар") || mode == 1, "shoot available on both halves");
      check(canvas.labels.contains(mode == 1 ? "Курсор"
                    : mode == 2              ? "Навес"
                    : mode == 3              ? "Вынос"
                                             : "Пас"),
          "context-correct recorded label");
      for (int i = 0; i < canvas.count; i++)
        check(Float.isFinite(canvas.vertices[i]), "no invalid JNI geometry");
      for (int i = 0; i < canvas.count; i += 18) {
        Path2D triangle = new Path2D.Float();
        for (int v = 0; v < 3; v++) {
          int p = i + v * 6;
          if (v == 0)
            triangle.moveTo(canvas.vertices[p], canvas.vertices[p + 1]);
          else
            triangle.lineTo(canvas.vertices[p], canvas.vertices[p + 1]);
        }
        triangle.closePath();
        g.setColor(new Color(canvas.vertices[i + 2], canvas.vertices[i + 3], canvas.vertices[i + 4],
            canvas.vertices[i + 5]));
        g.fill(triangle);
      }
      for (int i = 0; i < canvas.labels.size(); i++) {
        int p = i * 7;
        g.setColor(new Color(
            canvas.texts[p + 3], canvas.texts[p + 4], canvas.texts[p + 5], canvas.texts[p + 6]));
        g.setFont(controlFont.deriveFont(canvas.texts[p + 2]));
        g.drawString(canvas.labels.get(i), canvas.texts[p], canvas.texts[p + 1]);
      }
      g.dispose();
      ImageIO.write(image, "png", new File(out, "UFG_33_GameCanvas_" + mode + ".png"));
    }
    check(
        UFGRussian.text("Byudjet: € 12 mln").equals("Бюджет: € 12 млн"), "dynamic budget Russian");
    m.kind = "home";
    c = render(scene, m, assets, out, "UFG_34_Home_RU.png");
    check(!c.pictures.contains("ufg_ronaldo.png") && !c.pictures.contains("ufg_menu_player.png"),
        "Ronaldo artwork must not appear in main menu");
    check(c.pictures.contains(UFGMenuKit.LOGO), "home carries the logo of the game");
    // 2027.55 home: three posters, four small sheets and the quick match.
    for (String label : new String[] {"ЧЕМПИОНАТЫ", "КУБОК НАЦИЙ", "КАРЬЕРА", "ТРАНСФЕРЫ", "ТРЕНИРОВКА",
             "КОМНАТА 1 НА 1", "БЫСТРЫЙ МАТЧ", "СОСТАВ"})
      check(c.words.contains(label), "home contains branding and navigation label " + label);
    // Settings is the gear icon in the top-right corner (no text label).
    check(scene.hits.stream().anyMatch(hit -> hit.id.equals("settings")), "settings gear target");
    check(
        scene.hits.size() == 9 && scene.hits.stream().anyMatch(hit -> hit.id.equals("quick_match")),
        "quick match is directly accessible");
    System.out.println(
        "PASS presentation: real career actions, stadium team banner, two goal wipes/replay skip, bounded native-GLES canvas contexts and quick-match entry");
  }
}
