// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.graphics.Matrix;
import android.os.Handler;
import android.os.Looper;
import java.io.InputStream;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** Reused drawing state and bounded async image cache; no decoding on UI frames. */
final class UFGCanvasSurface implements UFGMobileScene.Surface {
  private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
  private final android.graphics.RectF bounds = new android.graphics.RectF();
  private final Matrix imageMatrix = new Matrix();
  private final float[] imageScale = new float[9];
  private final Map<String, Bitmap> images = new LinkedHashMap<String, Bitmap>(48, .75f, true);
  private final HashSet<String> pending = new HashSet<>();
  private final ExecutorService decoder = Executors.newSingleThreadExecutor(r -> {
    Thread t = new Thread(r, "UFG images");
    t.setDaemon(true);
    return t;
  });
  private final Handler main = new Handler(Looper.getMainLooper());
  private final AssetManager assets;
  private final Runnable repaint;
  private int cacheBytes;
  private boolean closed;
  // 2027.55: the menus show pictures of the game (media/ui); a match gives them back.
  private static final int MAX_BYTES = 26 * 1024 * 1024;
  // The game's own faces (Sofia Sans, SIL OFL); the system font only if a file is missing.
  private static Typeface normal, bold, display;
  private static Typeface face(AssetManager assets, String file, int style) {
    try {
      return Typeface.createFromAsset(assets, "media/fonts/ufg/" + file);
    } catch (RuntimeException missing) {
      return Typeface.create("sans-serif", style);
    }
  }
  Canvas c;
  UFGCanvasSurface(AssetManager assets) {
    this(assets, null);
  }
  UFGCanvasSurface(AssetManager assets, Runnable repaint) {
    this.assets = assets;
    this.repaint = repaint;
    if (normal == null) {
      normal = face(assets, "UFGText-Medium.ttf", Typeface.NORMAL);
      bold = face(assets, "UFGText-Bold.ttf", Typeface.BOLD);
      display = face(assets, "UFGDisplay-Italic.ttf", Typeface.BOLD_ITALIC);
    }
  }
  public void rect(float x, float y, float w, float h, float r, int color) {
    p.setColor(color);
    p.setStyle(Paint.Style.FILL);
    c.drawRoundRect(x, y, x + w, y + h, r, r, p);
  }
  public void gradient(
      float x, float y, float w, float h, float r, int from, int to, boolean vertical) {
    p.setColor(0xffffffff);
    p.setStyle(Paint.Style.FILL);
    p.setShader(new LinearGradient(x, y, vertical ? x : x + w, vertical ? y + h : y, from, to,
        Shader.TileMode.CLAMP));
    c.drawRoundRect(x, y, x + w, y + h, r, r, p);
    p.setShader(null);
  }
  private final Path polygonPath = new Path();
  public void polygon(float[] xs, float[] ys, int color) {
    polygonPath.reset();
    polygonPath.moveTo(xs[0], ys[0]);
    for (int i = 1; i < xs.length; i++) polygonPath.lineTo(xs[i], ys[i]);
    polygonPath.close();
    p.setColor(color);
    p.setStyle(Paint.Style.FILL);
    c.drawPath(polygonPath, p);
  }
  private void outline(float[] xs, float[] ys) {
    polygonPath.reset();
    polygonPath.moveTo(xs[0], ys[0]);
    for (int i = 1; i < xs.length; i++) polygonPath.lineTo(xs[i], ys[i]);
    polygonPath.close();
  }
  public void shade(float[] xs, float[] ys, int from, int to, boolean vertical) {
    float x0 = xs[0], x1 = xs[0], y0 = ys[0], y1 = ys[0];
    for (int i = 1; i < xs.length; i++) {
      x0 = Math.min(x0, xs[i]);
      x1 = Math.max(x1, xs[i]);
      y0 = Math.min(y0, ys[i]);
      y1 = Math.max(y1, ys[i]);
    }
    outline(xs, ys);
    p.setColor(0xffffffff);
    p.setStyle(Paint.Style.FILL);
    p.setShader(new LinearGradient(
        x0, y0, vertical ? x0 : x1, vertical ? y1 : y0, from, to, Shader.TileMode.CLAMP));
    c.drawPath(polygonPath, p);
    p.setShader(null);
  }
  private final Matrix photoMatrix = new Matrix();
  public boolean photo(String path, float[] xs, float[] ys, float zoom, float fx, float fy) {
    Bitmap bitmap = bitmap(path, 0);
    if (bitmap == null)
      return false;
    float x0 = xs[0], x1 = xs[0], y0 = ys[0], y1 = ys[0];
    for (int i = 1; i < xs.length; i++) {
      x0 = Math.min(x0, xs[i]);
      x1 = Math.max(x1, xs[i]);
      y0 = Math.min(y0, ys[i]);
      y1 = Math.max(y1, ys[i]);
    }
    float bw = bitmap.getWidth(), bh = bitmap.getHeight(), w = x1 - x0, h = y1 - y0;
    float scale = Math.max(w / bw, h / bh) * Math.max(1, zoom);
    photoMatrix.setScale(scale, scale);
    photoMatrix.postTranslate(x0 + (w - bw * scale) * fx, y0 + (h - bh * scale) * fy);
    // A bitmap shader keeps the leaning edges smooth (a path clip has hard steps on the GPU).
    android.graphics.BitmapShader shader =
        new android.graphics.BitmapShader(bitmap, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP);
    shader.setLocalMatrix(photoMatrix);
    outline(xs, ys);
    p.setColor(0xffffffff);
    p.setStyle(Paint.Style.FILL);
    p.setShader(shader);
    c.drawPath(polygonPath, p);
    p.setShader(null);
    return true;
  }
  public void stroke(float x, float y, float w, float h, float r, int color, float weight) {
    p.setColor(color);
    p.setStyle(Paint.Style.STROKE);
    p.setStrokeWidth(weight);
    c.drawRoundRect(x, y, x + w, y + h, r, r, p);
    p.setStyle(Paint.Style.FILL);
  }
  public void circle(float x, float y, float r, int color) {
    p.setColor(color);
    c.drawCircle(x, y, r, p);
  }
  public void oval(float x, float y, float w, float h, int color, float weight) {
    p.setColor(color);
    p.setStyle(Paint.Style.STROKE);
    p.setStrokeWidth(weight);
    bounds.set(x, y, x + w, y + h);
    c.drawOval(bounds, p);
    p.setStyle(Paint.Style.FILL);
  }
  public void arc(float x, float y, float r, float sweep, int color, float weight) {
    arcFrom(x, y, r, -90, sweep, color, weight);
  }
  public void arcFrom(
      float x, float y, float r, float start, float sweep, int color, float weight) {
    p.setColor(color);
    p.setStyle(Paint.Style.STROKE);
    p.setStrokeWidth(weight);
    p.setStrokeCap(Paint.Cap.ROUND);
    bounds.set(x - r, y - r, x + r, y + r);
    c.drawArc(bounds, start, sweep, false, p);
    p.setStyle(Paint.Style.FILL);
    p.setStrokeCap(Paint.Cap.BUTT);
  }
  public void line(float x, float y, float xx, float yy, int color, float weight) {
    p.setColor(color);
    p.setStrokeWidth(weight);
    c.drawLine(x, y, xx, yy, p);
  }
  private void font(float size, boolean bold) {
    p.setTypeface(bold ? UFGCanvasSurface.bold : normal);
    p.setTextSize(size);
  }
  public void display(String text, float x, float y, float size, int color) {
    p.setTypeface(display);
    p.setTextSize(size);
    p.setColor(color);
    c.drawText(text, x, y, p);
  }
  public void displayShade(String text, float x, float y, float size, int from, int to) {
    p.setTypeface(display);
    p.setTextSize(size);
    p.setColor(0xff000000);
    p.setShader(new android.graphics.LinearGradient(0, y - size * .74f, 0, y, from, to,
        android.graphics.Shader.TileMode.CLAMP));
    c.drawText(text, x, y, p);
    p.setShader(null);
  }
  public float displayWidth(String text, float size) {
    p.setTypeface(display);
    p.setTextSize(size);
    return p.measureText(text);
  }
  public void text(String text, float x, float y, float size, int color, boolean bold) {
    font(size, bold);
    p.setColor(color);
    c.drawText(text, x, y, p);
  }
  public void italicText(String text, float x, float y, float size, int color) {
    display(text, x, y, size, color);
  }
  public float measure(String text, float size, boolean bold) {
    font(size, bold);
    return p.measureText(text);
  }
  private Bitmap bitmap(String path, int crestBucket) {
    if (path == null || path.isEmpty() || closed)
      return null;
    final String key = crestBucket > 0 ? path + "#crest" + crestBucket : path;
    if (images.containsKey(key))
      return images.get(key);
    if (pending.size() >= 24)
      return null; // Fast market flings cannot queue the entire portrait catalogue.
    if (pending.add(key))
      decoder.execute(() -> {
        Bitmap result = null;
        try (InputStream input = assets.open(path)) {
          BitmapFactory.Options o = new BitmapFactory.Options();
          o.inJustDecodeBounds = true;
          BitmapFactory.decodeStream(input, null, o);
          int limit = path.startsWith("ufg_") || path.startsWith("media/ui/") ? 1536
              : crestBucket > 0               ? crestBucket * 2
                                              : 256,
              sample = 1;
          while (Math.max(o.outWidth, o.outHeight) / sample > limit) sample *= 2;
          try (InputStream pixels = assets.open(path)) {
            o.inJustDecodeBounds = false;
            o.inSampleSize = sample;
            o.inPreferredConfig = Bitmap.Config.ARGB_8888;
            result = BitmapFactory.decodeStream(pixels, null, o);
          }
          // Prepare a filtered crest mip off the UI thread. A direct
          // 1000px-to-30px draw aliases fine faces/lettering into noise.
          while (crestBucket > 0 && result != null
              && Math.max(result.getWidth(), result.getHeight()) > crestBucket) {
            int longest = Math.max(result.getWidth(), result.getHeight()),
                next = Math.max(crestBucket, longest / 2);
            float scale = (float) next / longest;
            Bitmap reduced = Bitmap.createScaledBitmap(result,
                Math.max(1, Math.round(result.getWidth() * scale)),
                Math.max(1, Math.round(result.getHeight() * scale)), true);
            if (reduced == result)
              break;
            result.recycle();
            result = reduced;
          }
        } catch (Exception ignored) {
        }
        final Bitmap decoded = result;
        main.post(() -> {
          pending.remove(key);
          if (closed) {
            if (decoded != null)
              decoded.recycle();
            return;
          }
          images.put(key, decoded);
          if (decoded != null)
            cacheBytes += decoded.getAllocationByteCount();
          while (images.size() > 48 || cacheBytes > MAX_BYTES) {
            String oldest = images.keySet().iterator().next();
            Bitmap removed = images.remove(oldest);
            if (removed != null)
              cacheBytes -= removed.getAllocationByteCount();
            // Hardware display lists can still reference the previous
            // frame's bitmap. Release the cache reference; never recycle it.
          }
          if (repaint != null)
            repaint.run();
        });
      });
    return null;
  }
  private boolean draw(String path, float x, float y, float w, float h, boolean cover) {
    int crestBucket = 0;
    if (path != null
        && ((path.startsWith("databases/default/images_teams/") && !path.contains("_kit_"))
            || path.startsWith("media/avatars/"))) {
      c.getMatrix(imageMatrix);
      imageMatrix.getValues(imageScale);
      float pixels = Math.max(w, h)
          * Math.max(Math.abs(imageScale[Matrix.MSCALE_X]), Math.abs(imageScale[Matrix.MSCALE_Y]));
      crestBucket = 32;
      while (crestBucket < pixels && crestBucket < 512) crestBucket *= 2;
    }
    Bitmap bitmap = bitmap(path, crestBucket);
    if (bitmap == null)
      return false;
    float scale = cover ? Math.max(w / bitmap.getWidth(), h / bitmap.getHeight())
                        : Math.min(w / bitmap.getWidth(), h / bitmap.getHeight());
    float bw = bitmap.getWidth() * scale, bh = bitmap.getHeight() * scale;
    bounds.set(x + (w - bw) / 2, y + (h - bh) / 2, x + (w + bw) / 2, y + (h + bh) / 2);
    int save = c.save();
    if (cover)
      c.clipRect(x, y, x + w, y + h);
    p.setColor(0xffffffff);
    c.drawBitmap(bitmap, null, bounds, p);
    c.restoreToCount(save);
    return true;
  }
  public boolean image(String path, float x, float y, float w, float h) {
    return draw(path, x, y, w, h, false);
  }
  public boolean imageCover(String path, float x, float y, float w, float h) {
    return draw(path, x, y, w, h, true);
  }
  public void clip(float x, float y, float w, float h) {
    c.save();
    c.clipRect(x, y, x + w, y + h);
  }
  public void unclip() {
    c.restore();
  }
  public void pushLayer(float cx, float cy, float scale, float dy, float alpha) {
    if (alpha >= .995f)
      c.save();  // moving without fading needs no off-screen layer
    else
      c.saveLayerAlpha(
          0, 0, c.getWidth(), c.getHeight(), Math.round(Math.max(0, Math.min(1, alpha)) * 255));
    c.translate(cx, cy + dy);
    c.scale(scale, scale);
    c.translate(-cx, -cy);
  }
  public void popLayer() {
    c.restore();
  }
  void trimForMatch() {
    java.util.Iterator<java.util.Map.Entry<String, Bitmap>> iterator = images.entrySet().iterator();
    while (iterator.hasNext()) {
      java.util.Map.Entry<String, Bitmap> entry = iterator.next();
      if (entry.getKey().startsWith("ufg_") || entry.getKey().startsWith("media/ui/")) {
        if (entry.getValue() != null)
          cacheBytes -= entry.getValue().getAllocationByteCount();
        iterator.remove();
      }
    }
  }
  void close() {
    closed = true;
    decoder.shutdownNow();
    images.clear();
    pending.clear();
    cacheBytes = 0;
  }
}
