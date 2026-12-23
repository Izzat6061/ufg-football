// UFG_MODIFIED_NOTICE: UFG Football 2027.57.1 titles over the frames of the trailer, 2026-12-22.
package org.libsdl.app;

import java.awt.Graphics2D;
import java.awt.RenderingHints;
import java.awt.image.BufferedImage;
import java.awt.image.DataBufferInt;
import java.io.BufferedOutputStream;
import java.io.File;
import java.io.OutputStream;
import java.util.ArrayDeque;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import javax.imageio.ImageIO;

/**
 * The cutting room: every frame of the film in its order, the picture that tools/film/shoot.sh shot
 * and over it the titles, drawn by the same function as on the phone (UFGTrailerFilm). Raw rgb24,
 * 1920 x 800, to the standard output. Usage: UFGFilmTitles <assets> <frames dir> [from] [to] [step].
 */
public final class UFGFilmTitles {
  static final int FIRST = 198, LAST = 3932, PIECE = 178, SHOT_HEIGHT = 864;
  static final String[] STARS = {"Farrukh", "Abdujabborov", "Neymar", "Messi", "Ronaldo"};
  static File shot(File dir, int frame) {
    // The first frame of a piece is taken from the end of the piece before it: when the game has
    // only just started, somebody at the edge of the picture may not be there yet.
    final int first = FIRST + Math.max(0, Math.min(LAST - 1, frame) - 1 - FIRST) / PIECE * PIECE;
    return new File(dir, String.format("c%05d/f%04d.jpg", first, frame - first + 1));
  }
  static byte[] frame(File assets, File dir, UFGTrailerFilm film, int i) throws Exception {
    final int w = UFGTrailerFilm.WIDTH, h = UFGTrailerFilm.HEIGHT;
    final BufferedImage image = new BufferedImage(w, h, BufferedImage.TYPE_INT_RGB);
    final Graphics2D g = image.createGraphics();
    g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
    g.setRenderingHint(RenderingHints.KEY_TEXT_ANTIALIASING, RenderingHints.VALUE_TEXT_ANTIALIAS_ON);
    g.setRenderingHint(RenderingHints.KEY_FRACTIONALMETRICS, RenderingHints.VALUE_FRACTIONALMETRICS_ON);
    if (i >= FIRST && i <= LAST)
      g.drawImage(ImageIO.read(shot(dir, i)), 0, (h - SHOT_HEIGHT) / 2, null);
    final float ms = i * 1000f / UFGTrailerFilm.FPS, unit = h / UFGMobileScene.BASE_HEIGHT;
    g.scale(unit, unit);
    film.draw(new UFGMobilePreview.Surface(g, assets), w / unit, UFGMobileScene.BASE_HEIGHT, ms);
    g.dispose();
    final int[] rgb = ((DataBufferInt) image.getRaster().getDataBuffer()).getData();
    final byte[] out = new byte[w * h * 3];
    for (int k = 0, o = 0; k < rgb.length; k++) {
      out[o++] = (byte) (rgb[k] >> 16);
      out[o++] = (byte) (rgb[k] >> 8);
      out[o++] = (byte) rgb[k];
    }
    return out;
  }
  public static void main(String[] args) throws Exception {
    final File assets = new File(args[0]), dir = new File(args[1]);
    final UFGTrailerFilm film = new UFGTrailerFilm();
    film.set(null, STARS);
    final int from = args.length > 2 ? Integer.parseInt(args[2]) : 0;
    final int to = args.length > 3 ? Integer.parseInt(args[3]) : film.frames();
    final int step = args.length > 4 ? Integer.parseInt(args[4]) : 1;
    final int threads = Integer.getInteger("threads", 3);
    final ExecutorService workers = Executors.newFixedThreadPool(threads);
    final ArrayDeque<Future<byte[]>> queue = new ArrayDeque<>();
    ImageIO.setUseCache(false);
    try (OutputStream out = new BufferedOutputStream(System.out, 1 << 20)) {
      for (int i = from; i < to || !queue.isEmpty(); i += step) {
        final int n = i;
        if (n < to)
          queue.add(workers.submit(() -> frame(assets, dir, film, n)));
        if (queue.size() > threads * 2 || n >= to)
          out.write(queue.remove().get());
      }
    } finally {
      workers.shutdownNow();
    }
  }
}
