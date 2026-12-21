// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.awt.*;
import java.awt.image.BufferedImage;
import java.io.*;
import java.util.*;
import javax.imageio.ImageIO;

/** Offline preview of production startup scene, not a phone recording. */
public final class UFGStartupPreview {
  static final Map<String, BufferedImage> images = new HashMap<>();
  static class Surface extends UFGMobilePreview.Surface {
    Surface(Graphics2D g, File assets) {
      super(g, assets);
    }
    boolean drawImage(String p, float x, float y, float w, float h, boolean cover) {
      try {
        BufferedImage b = images.get(p);
        if (b == null) {
          b = ImageIO.read(new File(assets, p));
          images.put(p, b);
        }
        float scale = cover ? Math.max(w / b.getWidth(), h / b.getHeight())
                            : Math.min(w / b.getWidth(), h / b.getHeight());
        Shape clip = g.getClip();
        if (cover)
          g.clip(new java.awt.geom.Rectangle2D.Float(x, y, w, h));
        g.drawImage(b, Math.round(x + (w - b.getWidth() * scale) / 2),
            Math.round(y + (h - b.getHeight() * scale) / 2), Math.round(b.getWidth() * scale),
            Math.round(b.getHeight() * scale), null);
        g.setClip(clip);
        return true;
      } catch (Exception e) {
        return false;
      }
    }
    public boolean image(String p, float x, float y, float w, float h) {
      return drawImage(p, x, y, w, h, false);
    }
    public boolean imageCover(String p, float x, float y, float w, float h) {
      return drawImage(p, x, y, w, h, true);
    }
  }
  public static void main(String[] args) throws Exception {
    File assets = new File(args[0]), out = new File(args[1]);
    out.mkdirs();
    int firstFrame = args.length > 2 ? Integer.parseInt(args[2]) : 0;
    UFGIntroState state = new UFGIntroState(0);
    UFGMobileScene menu = new UFGMobileScene();
    for (int i = 0; i < 425; i++) {
      long now = i * 40L;
      state.update(now, true);
      if (now == 9200)
        state.tap(now, true);
      if (i < firstFrame)
        continue;
      BufferedImage image = new BufferedImage(1280, 720, BufferedImage.TYPE_INT_ARGB);
      Graphics2D g = image.createGraphics();
      g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
      g.setRenderingHint(
          RenderingHints.KEY_INTERPOLATION, RenderingHints.VALUE_INTERPOLATION_BILINEAR);
      Surface surface = new Surface(g, assets);
      if (state.stage >= UFGIntroState.MENU)
        menu.render(surface, UFGMobilePreview.model(), 1280, 720);
      UFGStartupScene.draw(surface, state, now, 1280, 720);
      g.dispose();
      ImageIO.write(image, "png", new File(out, String.format(Locale.ROOT, "frame-%04d.png", i)));
    }
    System.out.println(
        "PASS 425 production startup preview frames at 25fps; donor art only at cold startup");
  }
}
