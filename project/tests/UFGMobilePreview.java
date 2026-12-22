// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.awt.*;
import java.awt.geom.*;
import java.awt.image.BufferedImage;
import java.io.File;
import java.nio.file.Files;
import java.nio.file.Paths;
import javax.imageio.ImageIO;

/** Draws the production scene renderer without an APK or Android emulator. */
public final class UFGMobilePreview {
  static class Surface implements UFGMobileScene.Surface {
    Graphics2D g;
    Shape saved;
    final File assets;
    Surface(Graphics2D g, File assets) {
      this.g = g;
      this.assets = assets;
    }
    public void rect(float x, float y, float w, float h, float r, int color) {
      g.setColor(new Color(color, true));
      g.fill(new RoundRectangle2D.Float(x, y, w, h, r * 2, r * 2));
    }
    public void stroke(float x, float y, float w, float h, float r, int color, float weight) {
      g.setColor(new Color(color, true));
      g.setStroke(new BasicStroke(weight));
      g.draw(new RoundRectangle2D.Float(x, y, w, h, r * 2, r * 2));
    }
    public void gradient(
        float x, float y, float w, float h, float r, int from, int to, boolean vertical) {
      g.setPaint(new GradientPaint(x, y, new Color(from, true), vertical ? x : x + w,
          vertical ? y + h : y, new Color(to, true)));
      g.fill(new RoundRectangle2D.Float(x, y, w, h, r * 2, r * 2));
    }
    public void polygon(float[] xs, float[] ys, int color) {
      Path2D.Float path = new Path2D.Float();
      path.moveTo(xs[0], ys[0]);
      for (int i = 1; i < xs.length; i++) path.lineTo(xs[i], ys[i]);
      path.closePath();
      g.setColor(new Color(color, true));
      g.fill(path);
    }
    public void circle(float x, float y, float r, int color) {
      g.setColor(new Color(color, true));
      g.fill(new Ellipse2D.Float(x - r, y - r, r * 2, r * 2));
    }
    public void oval(float x, float y, float w, float h, int color, float weight) {
      g.setColor(new Color(color, true));
      g.setStroke(new BasicStroke(weight));
      g.draw(new Ellipse2D.Float(x, y, w, h));
    }
    public void arc(float x, float y, float r, float sweep, int color, float weight) {
      g.setColor(new Color(color, true));
      g.setStroke(new BasicStroke(weight));
      g.draw(new Arc2D.Float(x - r, y - r, 2 * r, 2 * r, 90, -sweep, Arc2D.OPEN));
    }
    public void arcFrom(
        float x, float y, float r, float start, float sweep, int color, float weight) {
      g.setColor(new Color(color, true));
      g.setStroke(new BasicStroke(weight));
      g.draw(new Arc2D.Float(x - r, y - r, 2 * r, 2 * r, -start, -sweep, Arc2D.OPEN));
    }
    public void line(float x, float y, float x2, float y2, int color, float weight) {
      g.setColor(new Color(color, true));
      g.setStroke(new BasicStroke(weight));
      g.draw(new Line2D.Float(x, y, x2, y2));
    }
    // 2027.55: the same faces, leaning pictures and shades as on the phone.
    private static final java.util.Map<String, Font> FACES = new java.util.HashMap<>();
    private Font face(String file, int style, float size) {
      Font font = FACES.get(file);
      if (font == null) {
        try {
          font = Font.createFont(Font.TRUETYPE_FONT, new File(assets, "media/fonts/ufg/" + file));
        } catch (Exception missing) {
          font = new Font("SansSerif", style, 12);
        }
        FACES.put(file, font);
      }
      return font.deriveFont(size);
    }
    void font(float size, boolean bold) {
      g.setFont(bold ? face("UFGText-Bold.ttf", Font.BOLD, size)
                     : face("UFGText-Medium.ttf", Font.PLAIN, size));
    }
    /** Every word a screen writes, in the text face or in the headline face (for the checks). */
    void word(String text) {}
    public void display(String text, float x, float y, float size, int color) {
      word(text);
      g.setFont(face("UFGDisplay-Italic.ttf", Font.BOLD, size));
      g.setColor(new Color(color, true));
      g.drawString(text, x, y);
    }
    public float displayWidth(String text, float size) {
      g.setFont(face("UFGDisplay-Italic.ttf", Font.BOLD, size));
      return (float) g.getFontMetrics().getStringBounds(text, g).getWidth();
    }
    private static Path2D.Float outline(float[] xs, float[] ys) {
      Path2D.Float path = new Path2D.Float();
      path.moveTo(xs[0], ys[0]);
      for (int i = 1; i < xs.length; i++) path.lineTo(xs[i], ys[i]);
      path.closePath();
      return path;
    }
    public void shade(float[] xs, float[] ys, int from, int to, boolean vertical) {
      Path2D.Float path = outline(xs, ys);
      Rectangle2D b = path.getBounds2D();
      g.setPaint(new GradientPaint((float) b.getX(), (float) b.getY(), new Color(from, true),
          (float) (vertical ? b.getX() : b.getMaxX()), (float) (vertical ? b.getMaxY() : b.getY()),
          new Color(to, true)));
      g.fill(path);
    }
    private static final java.util.Map<String, BufferedImage> PHOTOS = new java.util.HashMap<>();
    public boolean photo(String path, float[] xs, float[] ys, float zoom, float fx, float fy) {
      try {
        BufferedImage image = PHOTOS.get(path);
        if (image == null)
          PHOTOS.put(path, image = ImageIO.read(new File(assets, path)));
        Path2D.Float shape = outline(xs, ys);
        Rectangle2D b = shape.getBounds2D();
        double scale = Math.max(b.getWidth() / image.getWidth(), b.getHeight() / image.getHeight())
            * Math.max(1, zoom);
        double iw = image.getWidth() * scale, ih = image.getHeight() * scale;
        Shape before = g.getClip();
        g.clip(shape);
        g.drawImage(image,
            new AffineTransform(scale, 0, 0, scale, b.getX() + (b.getWidth() - iw) * fx,
                b.getY() + (b.getHeight() - ih) * fy),
            null);
        g.setClip(before);
        return true;
      } catch (Exception e) {
        return false;
      }
    }
    public void text(String text, float x, float y, float size, int color, boolean bold) {
      word(text);
      font(size, bold);
      g.setColor(new Color(color, true));
      g.drawString(text, x, y);
    }
    public void italicText(String text, float x, float y, float size, int color) {
      display(text, x, y, size, color);
    }
    public float measure(String text, float size, boolean bold) {
      font(size, bold);
      return g.getFontMetrics().stringWidth(text);
    }
    public boolean image(String path, float x, float y, float w, float h) {
      try {
        BufferedImage image = ImageIO.read(new File(assets, path));
        if (path.startsWith("databases/default/images_teams/") && !path.contains("_kit_")) {
          int bucket = 32;
          double physical = Math.max(w, h)
              * Math.max(
                  Math.abs(g.getTransform().getScaleX()), Math.abs(g.getTransform().getScaleY()));
          while (bucket < physical && bucket < 512) bucket *= 2;
          while (Math.max(image.getWidth(), image.getHeight()) > bucket) {
            int longest = Math.max(image.getWidth(), image.getHeight()),
                next = Math.max(bucket, longest / 2);
            double factor = (double) next / longest;
            BufferedImage reduced =
                new BufferedImage(Math.max(1, (int) Math.round(image.getWidth() * factor)),
                    Math.max(1, (int) Math.round(image.getHeight() * factor)),
                    BufferedImage.TYPE_INT_ARGB);
            Graphics2D mip = reduced.createGraphics();
            mip.setRenderingHint(
                RenderingHints.KEY_INTERPOLATION, RenderingHints.VALUE_INTERPOLATION_BILINEAR);
            mip.drawImage(image, 0, 0, reduced.getWidth(), reduced.getHeight(), null);
            mip.dispose();
            image = reduced;
          }
        }
        float scale = Math.min(w / image.getWidth(), h / image.getHeight());
        int iw = Math.round(image.getWidth() * scale), ih = Math.round(image.getHeight() * scale);
        g.drawImage(
            image, Math.round(x + (w - iw) / 2), Math.round(y + (h - ih) / 2), iw, ih, null);
        return true;
      } catch (Exception e) {
        return false;
      }
    }
    public void clip(float x, float y, float w, float h) {
      saved = g.getClip();
      g.clip(new Rectangle2D.Float(x, y, w, h));
    }
    public boolean imageCover(String path, float x, float y, float w, float h) {
      try {
        BufferedImage image = ImageIO.read(new File(assets, path));
        float scale = Math.max(w / image.getWidth(), h / image.getHeight());
        Shape before = g.getClip();
        g.clip(new Rectangle2D.Float(x, y, w, h));
        g.drawImage(image, Math.round(x + (w - image.getWidth() * scale) / 2),
            Math.round(y + (h - image.getHeight() * scale) / 2),
            Math.round(image.getWidth() * scale), Math.round(image.getHeight() * scale), null);
        g.setClip(before);
        return true;
      } catch (Exception e) {
        return false;
      }
    }
    public void unclip() {
      g.setClip(saved);
    }
    final java.util.ArrayDeque<Graphics2D> layers = new java.util.ArrayDeque<>();
    public void pushLayer(float cx, float cy, float scale, float dy, float alpha) {
      layers.push(g);
      g = (Graphics2D) g.create();
      g.setComposite(
          AlphaComposite.getInstance(AlphaComposite.SRC_OVER, Math.max(0, Math.min(1, alpha))));
      g.translate(cx, cy + dy);
      g.scale(scale, scale);
      g.translate(-cx, -cy);
    }
    public void popLayer() {
      g.dispose();
      g = layers.pop();
    }
  }
  static void check(boolean condition, String message) {
    if (!condition)
      throw new AssertionError(message);
  }
  static UFGMobileModel model() {
    UFGMobileModel m = new UFGMobileModel();
    m.kind = "home";
    m.teams.add(new UFGMobileModel.Team(1, "Ajax", "AJA",
        "databases/default/images_teams/eredivisie/afcajax_logo.png", "Eredivisie"));
    m.teams.add(new UFGMobileModel.Team(2, "Arsenal", "ARS",
        "databases/default/images_teams/premierleague/arsenal_logo.png", "Premier League"));
    m.teams.add(new UFGMobileModel.Team(3, "FC Barcelona", "FCB",
        "databases/default/images_teams/primeradivision/fcbarcelona_logo.png", "La Liga"));
    m.teams.add(new UFGMobileModel.Team(4, "Bayern Munich", "BAY",
        "databases/default/images_teams/1bundesliga/bayernmunich_logo.png", "Bundesliga"));
    m.teams.add(new UFGMobileModel.Team(5, "Borussia Dortmund", "BVB",
        "databases/default/images_teams/1bundesliga/borussiadortmund_logo.png", "Bundesliga"));
    m.teams.add(new UFGMobileModel.Team(6, "Manchester United", "MUN",
        "databases/default/images_teams/premierleague/manchesterunited_logo.png",
        "Premier League"));
    m.teams.add(new UFGMobileModel.Team(7, "PSV Eindhoven", "PSV",
        "databases/default/images_teams/eredivisie/psv_logo.png", "Eredivisie"));
    m.teams.add(new UFGMobileModel.Team(8, "Real Madrid", "RMA",
        "databases/default/images_teams/primeradivision/realmadrid_logo.png", "La Liga"));
    return m;
  }
  static void draw(UFGMobileScene scene, UFGMobileModel m, int width, int height, String path,
      File assets) throws Exception {
    BufferedImage image = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB);
    Graphics2D g = image.createGraphics();
    g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
    g.setRenderingHint(
        RenderingHints.KEY_INTERPOLATION, RenderingHints.VALUE_INTERPOLATION_BILINEAR);
    float scale = Math.min(width / UFGMobileScene.BASE_WIDTH, height / UFGMobileScene.BASE_HEIGHT);
    g.scale(scale, scale);
    scene.render(new Surface(g, assets), m, width / scale, height / scale);
    g.dispose();
    for (UFGMobileScene.Hit hit : scene.hits) {
      check(hit.w > 0 && hit.h > 0, "positive touch area");
      check(hit.x >= 0 && hit.y >= 0 && hit.x + hit.w <= width / scale + 1
              && hit.y + hit.h <= height / scale + 1,
          "touch target stays inside viewport: " + hit.id);
    }
    ImageIO.write(image, "png", new File(path));
  }
  public static void main(String[] args) throws Exception {
    check(
        UFGMobileScene
            .localNote(
                "Season 1 (Week 2)\nManager: Owner/GM\nBudget: EUR 15\nTrust: 75%\nSaved: 2026")
            .equals(
                "Сезон 1 · неделя 2\nРоль: владелец клуба\nБюджет: EUR 15\nДоверие: 75%\nСохранено: 2026"),
        "career summary is Russian without changing save data");
    File out = new File(args[0]), assets = new File(args[1]);
    out.mkdirs();
    UFGMobileScene scene = new UFGMobileScene();
    UFGMobileModel m = model();
    draw(scene, m, 1600, 900, new File(out, "UFG_01_Bosh_menu.png").toString(), assets);
    check(scene.hits.stream().anyMatch(h -> h.id.equals("competitions")),
        "competition entry is tappable");
    check(scene.hits.stream().noneMatch(h -> h.id.equals("pass")), "no football controls on home");
    for (String id : new String[] {"competitions", "room", "career", "team", "market", "settings"})
      check(scene.hits.stream().anyMatch(hit -> hit.id.equals(id)), "real main section: " + id);
    check(
        scene.hits.size() == 9 && scene.hits.stream().anyMatch(hit -> hit.id.equals("quick_match")),
        "nine actions: match, nations cup, three modes, quick match, squad, training, settings");
    m.kind = "teams";
    draw(scene, m, 1600, 900, new File(out, "UFG_02_Jamoalar.png").toString(), assets);
    scene.picking = 1;
    draw(scene, m, 1600, 900, new File(out, "UFG_03_Klub_tanlash.png").toString(), assets);
    scene.picking = 0;
    scene.step = 1;
    draw(scene, m, 1600, 900, new File(out, "UFG_04_Uchrashuv.png").toString(), assets);
    m.homeTitle = m.team(3).name;
    m.awayTitle = m.team(8).name;
    m.homeName = "FCB";
    m.awayName = "RMA";
    m.homeLogo = m.team(3).logo;
    m.awayLogo = m.team(8).logo;
    m.kind = "loading";
    draw(scene, m, 1600, 900, new File(out, "UFG_06_VS.png").toString(), assets);
    final java.util.List<Float> angles = new java.util.ArrayList<>();
    Surface spinner = new Surface(
        new BufferedImage(1600, 900, BufferedImage.TYPE_INT_ARGB).createGraphics(), assets) {
      public void arcFrom(float x, float y, float r, float start, float sweep, int c, float wt) {
        angles.add(start);
      }
    };
    scene.timeMs = 0;
    scene.render(spinner, m, 1200, 675);
    float first = angles.get(0);
    angles.clear();
    scene.timeMs = 300;
    scene.render(spinner, m, 1200, 675);
    check(angles.get(0) != first, "loading indicator rotates with time");
    m.kind = "playing";
    m.actualMs = 700;
    draw(scene, m, 1600, 900, new File(out, "UFG_14_Taqdimot.png").toString(), assets);
    check(scene.hits.size() == 1 && scene.hits.get(0).id.equals("presentation_skip"),
        "presentation exposes only the safe skip action");
    m.actualMs = UFGMobileModel.INTRO_MS;
    m.kind = "playing";
    m.seconds = 1372;
    m.homeScore = 1;
    draw(scene, m, 1600, 900, new File(out, "UFG_07_Tablo.png").toString(), assets);
    m.matchMessage = "O'yindan tashqari holat!";
    m.offside = true;
    draw(scene, m, 1600, 900, new File(out, "UFG_13_Ofsayd.png").toString(), assets);
    final java.util.List<String> hudText = new java.util.ArrayList<>();
    Surface hudSurface = new Surface(
        new BufferedImage(1080, 600, BufferedImage.TYPE_INT_ARGB).createGraphics(), assets) {
      public void rect(float x, float y, float w, float h, float r, int color) {
        check(x >= 0 && y >= 0 && x + w <= 400 && y + h <= 140, "HUD stays at the upper left edge");
      }
      void word(String text) {
        hudText.add(text);
      }
    };
    scene.render(hudSurface, m, 1080, 600);
    check(hudText.contains("ОФСАЙД") && hudText.contains("1") && hudText.contains("0")
            && hudText.contains("22:52"),
        "Russian live score, clock and offside label");
    m.matchMessage = "";
    m.offside = false;
    hudText.clear();
    scene.render(hudSurface, m, 1080, 600);
    check(!hudText.contains("ОФСАЙД"), "offside banner clears with engine notification");
    m.matchMessage = "Gol!";
    hudText.clear();
    scene.render(hudSurface, m, 1080, 600);
    check(hudText.contains("Гол!"), "other engine notifications remain visible in Russian");
    m.matchMessage = "";
    m.kind = "pause";
    m.title = "PAUZA";
    for (String id : new String[] {"button_resume", "button_gameplan", "button_setpieces",
             "button_camerasettings", "button_visualoptions", "button_systemsettings",
             "button_replay", "button_quit"}) {
      UFGMobileModel.Item item = new UFGMobileModel.Item();
      item.id = id;
      item.label = id;
      m.items.add(item);
    }
    draw(scene, m, 1600, 900, new File(out, "UFG_08_Pauza.png").toString(), assets);
    m.items.clear();
    scene.graphics = true;
    draw(scene, m, 1600, 900, new File(out, "UFG_09_Grafika.png").toString(), assets);
    check(scene.hits.stream().filter(h -> h.id.equals("local.fps")).count() == 2,
        "both FPS choices are tappable");
    check(scene.hits.stream().filter(h -> h.id.equals("local.quality")).count() == 3,
        "three quality choices are tappable");
    scene.graphics = false;
    m.kind = "result";
    m.stats.add(new String[] {"To'p nazorati", "56%", "44%"});
    m.stats.add(new String[] {"Zarbalar", "7", "4"});
    m.stats.add(new String[] {"Darvozaga zarbalar", "3", "2"});
    m.stats.add(new String[] {"Aniq paslar", "83% (25/30)", "75% (18/24)"});
    m.stats.add(new String[] {"Qoidabuzarlik", "1", "2"});
    for (String id : new String[] {"button_gameover_history", "button_gameover_ok"}) {
      UFGMobileModel.Item item = new UFGMobileModel.Item();
      item.id = id;
      m.items.add(item);
    }
    draw(scene, m, 1600, 900, new File(out, "UFG_15_Natija_paneli.png").toString(), assets);
    check(scene.hits.size() == 1 && scene.hits.get(0).id.equals("result_continue"),
        "result has one saved-result transition to menu");
    final boolean[] opaqueBackground = {false};
    Surface resultSurface = new Surface(
        new BufferedImage(1080, 600, BufferedImage.TYPE_INT_ARGB).createGraphics(), assets) {
      public void rect(float x, float y, float w, float h, float r, int color) {
        if (x == 0 && y == 0 && w == 1080 && h == 600 && (color >>> 24) == 255)
          opaqueBackground[0] = true;
      }
    };
    scene.render(resultSurface, m, 1080, 600);
    check(!opaqueBackground[0], "result leaves the actual stadium visible");
    m.items.clear();
    m.kind = "squad";
    m.clubID = 3;
    m.roster.add(new String[] {"Futbolchi", "CM"});
    UFGMobileModel.Item tactic = new UFGMobileModel.Item();
    tactic.id = "counter_attack";
    tactic.value = .5f;
    m.tactics.add(tactic);
    draw(scene, m, 1600, 900, new File(out, "UFG_11_Jamoa.png").toString(), assets);
    check(scene.hits.stream().noneMatch(hit -> hit.id.equals("local.pickClub")),
        "squad does not duplicate primary-team selection");
    scene.squadTab = 1;
    draw(scene, m, 1600, 900, new File(out, "UFG_12_Taktika.png").toString(), assets);
    scene.squadTab = 0;
    for (int i = 0; i < 18; i++) {
      UFGMobileModel.PlayerCard p = new UFGMobileModel.PlayerCard();
      p.id = 100 + i;
      p.slot = i;
      p.name = "Futbolchi " + i;
      p.role = i == 0 ? "GK" : i < 5 ? "CB" : i < 9 ? "CM" : "CF";
      p.rating = 70 + i;
      p.active = i < 11;
      p.x = i == 0 ? .5f : .15f + ((i - 1) % 4) * .23f;
      p.y = i == 0 ? .92f : i < 5 ? .70f : i < 9 ? .4f : .09f;
      m.cards.add(p);
    }
    draw(scene, m, 1600, 900, new File(out, "UFG_17_Maydon_tarkibi.png").toString(), assets);
    check(scene.hits.stream().filter(hit -> hit.id.startsWith("player:")).count() == 11,
        "closed bench shows the eleven starters");
    scene.benchOpen = true;
    draw(scene, m, 1600, 900, new File(out, "UFG_18_Zaxira.png").toString(), assets);
    check(scene.hits.stream().filter(hit -> hit.id.startsWith("player:")).count() >= 15,
        "bench drawer exposes real drag targets");
    m.liveLineup = true;
    m.kind = "lineup";
    draw(scene, m, 1600, 900, new File(out, "UFG_19_Jonli_tarkib.png").toString(), assets);
    check(scene.hits.stream().noneMatch(hit -> hit.id.equals("local.pickClub")),
        "live match cannot change the club");
    m.liveLineup = false;
    for (int[] size : new int[][] {{1280, 720}, {2400, 1080}, {1600, 1200}, {1024, 600}}) {
      scene.step = 0;
      m.kind = "home";
      draw(scene, m, size[0], size[1], new File(out, "layout-" + size[0] + ".png").toString(),
          assets);
      m.kind = "teams";
      scene.step = 1;
      draw(scene, m, size[0], size[1], new File(out, "teams-" + size[0] + ".png").toString(),
          assets);
      m.kind = "loading";
      draw(scene, m, size[0], size[1], new File(out, "vs-" + size[0] + ".png").toString(), assets);
      m.kind = "playing";
      draw(scene, m, size[0], size[1], new File(out, "score-" + size[0] + ".png").toString(),
          assets);
      m.matchMessage = "O'yindan tashqari holat!";
      m.offside = true;
      draw(scene, m, size[0], size[1], new File(out, "offside-" + size[0] + ".png").toString(),
          assets);
      m.matchMessage = "";
      m.offside = false;
      m.kind = "pause";
      scene.graphics = true;
      draw(scene, m, size[0], size[1], new File(out, "graphics-" + size[0] + ".png").toString(),
          assets);
      scene.graphics = false;
      m.kind = "result";
      draw(scene, m, size[0], size[1], new File(out, "result-" + size[0] + ".png").toString(),
          assets);
      m.kind = "squad";
      draw(scene, m, size[0], size[1], new File(out, "squad-" + size[0] + ".png").toString(),
          assets);
    }
    // Regression: offscreen club rows do not invoke the bitmap decoder.
    m.kind = "teams";
    scene.picking = 1;
    for (int i = 9; i < 1009; i++)
      m.teams.add(new UFGMobileModel.Team(i, "Club " + i, "FC", "missing.png", "Test League"));
    scene.scroll = 0;
    BufferedImage virtualImage = new BufferedImage(1080, 600, BufferedImage.TYPE_INT_ARGB);
    final int[] decodes = {0};
    Surface virtualSurface = new Surface(virtualImage.createGraphics(), assets) {
      public boolean image(String path, float x, float y, float w, float h) {
        decodes[0]++;
        return false;
      }
    };
    scene.render(virtualSurface, m, 1080, 600);
    check(decodes[0] <= 10, "large picker only requests visible crest images");
    scene.scroll = 20000;
    decodes[0] = 0;
    scene.render(virtualSurface, m, 1080, 600);
    check(decodes[0] <= 10 && decodes[0] > 0, "virtualization remains correct after a deep scroll");
    scene.picking = 0;
    UFGControlLayout controls = new UFGControlLayout();
    controls.size(1200, 675);
    check(controls.x.length == 4, "exactly four contextual action buttons");
    for (int i = 0; i < 4; i++) {
      check(controls.hit(controls.x[i], controls.y[i]) == i,
          "each action has independent hit target");
      for (int j = 0; j < i; j++) {
        float dx = controls.x[i] - controls.x[j], dy = controls.y[i] - controls.y[j];
        check(Math.sqrt(dx * dx + dy * dy) > controls.radius[i] + controls.radius[j],
            "action circles do not overlap");
      }
    }
    BufferedImage image = new BufferedImage(1600, 900, BufferedImage.TYPE_INT_RGB);
    Graphics2D g = image.createGraphics();
    g.scale(4 / 3f, 4 / 3f);
    Surface s = new Surface(g, assets);
    s.rect(0, 0, 1200, 675, 0, 0xff071324);
    s.text("UFG", 40, 65, 26, UFGMobileScene.WHITE, true);
    UFGControlScene.draw(s, controls, new UFGGestureState(), 1200, 675);
    g.dispose();
    ImageIO.write(image, "png", new File(out, "UFG_05_Boshqaruv.png"));
    image = new BufferedImage(1600, 900, BufferedImage.TYPE_INT_RGB);
    g = image.createGraphics();
    g.scale(4 / 3f, 4 / 3f);
    g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
    s = new Surface(g, assets);
    s.rect(0, 0, 1200, 675, 0, 0xff173a38);
    UFGControlScene.draw(s, controls, new UFGGestureState(), 1200, 675, false, true, 0);
    g.dispose();
    ImageIO.write(image, "png", new File(out, "UFG_10_Himoya.png"));
    image = new BufferedImage(1600, 900, BufferedImage.TYPE_INT_RGB);
    g = image.createGraphics();
    g.scale(4 / 3f, 4 / 3f);
    s = new Surface(g, assets);
    s.rect(0, 0, 1200, 675, 0, 0xff173a38);
    UFGControlScene.draw(s, controls, new UFGGestureState(), 1200, 675, false, false, true, 0);
    g.dispose();
    ImageIO.write(image, "png", new File(out, "UFG_16_Uzоqlashtirish.png"));
    System.out.println(
        "PASS: production screens, graphics choices, four aspect ratios, three control contexts, stadium result panel, 1008-team virtualization");
  }
}
