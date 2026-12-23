// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

import android.graphics.Paint;
import android.graphics.Typeface;
import java.util.ArrayList;

/** Geometry recorder only. GLES on the game render thread draws the controls.
 * No Canvas, Android button background, bitmap upload or View drawing is used. */
final class UFGGameCanvas implements UFGMobileScene.Surface {
  // 24k vertices: the glossy eFootball-style buttons with charge rings need ~8k at peak.
  final float[] vertices = new float[144000], texts = new float[256];  // = native MaxControl*
  /** Vertices dropped because the frame exceeded the budget (never throws in a match). */
  int overflow;
  private boolean full;
  final ArrayList<String> labels = new ArrayList<>();
  private final Paint metrics;
  private final UFGMobileScene.Surface hostMetrics;
  UFGGameCanvas(android.content.res.AssetManager assets) {
    hostMetrics = null;
    metrics = new Paint(Paint.ANTI_ALIAS_FLAG);
    metrics.setTypeface(Typeface.createFromAsset(assets, "media/fonts/ubuntu/Ubuntu-B.ttf"));
  }
  UFGGameCanvas(UFGMobileScene.Surface testMetrics) {
    hostMetrics = testMetrics;
    metrics = null;
  }
  int count, textCount;
  float dx, dy;
  float solid = 1;  // 2027.60: how solid the buttons are (UFGControlStyle)
  void begin(float x, float y) {
    count = textCount = overflow = 0;
    full = false;
    labels.clear();
    dx = x;
    dy = y;
    solid = 1;
  }
  private void vertex(float x, float y, int c) {
    // Whole triangles only: once a triangle no longer fits, the rest of the frame is dropped.
    if (full || (count % 18 == 0 && count + 18 > vertices.length)) {
      full = true;
      overflow++;
      return;
    }
    vertices[count++] = x + dx;
    vertices[count++] = y + dy;
    vertices[count++] = ((c >> 16) & 255) / 255f;
    vertices[count++] = ((c >> 8) & 255) / 255f;
    vertices[count++] = (c & 255) / 255f;
    vertices[count++] = (c >>> 24) / 255f * solid;
  }
  private void tri(float x, float y, float xx, float yy, float xxx, float yyy, int c) {
    vertex(x, y, c);
    vertex(xx, yy, c);
    vertex(xxx, yyy, c);
  }
  public void rect(float x, float y, float w, float h, float r, int c) {
    if (r >= Math.min(w, h) * .49f && Math.abs(w - h) < 1) {
      circle(x + w / 2, y + h / 2, w / 2, c);
      return;
    }
    tri(x, y, x + w, y, x, y + h, c);
    tri(x + w, y, x + w, y + h, x, y + h, c);
  }
  public void gradient(float x, float y, float w, float h, float r, int a, int b, boolean v) {
    int tr = v ? a : b, bl = v ? b : a;
    vertex(x, y, a);
    vertex(x + w, y, tr);
    vertex(x, y + h, bl);
    vertex(x + w, y, tr);
    vertex(x + w, y + h, b);
    vertex(x, y + h, bl);
  }
  public void polygon(float[] xs, float[] ys, int c) {
    for (int i = 1; i + 1 < xs.length; i++) tri(xs[0], ys[0], xs[i], ys[i], xs[i + 1], ys[i + 1], c);
  }
  public void stroke(float x, float y, float w, float h, float r, int c, float weight) {
    if (r >= Math.min(w, h) * .49f && Math.abs(w - h) < 1) {
      arcFrom(x + w / 2, y + h / 2, w / 2, 0, 360, c, weight);
      return;
    }
    line(x, y, x + w, y, c, weight);
    line(x + w, y, x + w, y + h, c, weight);
    line(x + w, y + h, x, y + h, c, weight);
    line(x, y + h, x, y, c, weight);
  }
  public void circle(float x, float y, float r, int c) {
    // 2027.30: segments follow the size on screen (minimap dots of a few pixels used 48
    // triangles each); large discs keep 48, so the look of buttons and the stick is unchanged.
    int n = Math.max(12, Math.min(48, (int) Math.ceil(Math.abs(r) * .75f) & ~3));
    for (int i = 0; i < n; i++) {
      double a = i * 2 * Math.PI / n, b = (i + 1) * 2 * Math.PI / n;
      tri(x, y, x + (float) Math.cos(a) * r, y + (float) Math.sin(a) * r,
          x + (float) Math.cos(b) * r, y + (float) Math.sin(b) * r, c);
    }
  }
  public void line(float x, float y, float xx, float yy, int c, float weight) {
    float length = (float) Math.hypot(xx - x, yy - y);
    if (length < .001f)
      return;
    float nx = -(yy - y) / length * weight / 2, ny = (xx - x) / length * weight / 2;
    tri(x + nx, y + ny, xx + nx, yy + ny, x - nx, y - ny, c);
    tri(xx + nx, yy + ny, xx - nx, yy - ny, x - nx, y - ny, c);
  }
  public void arc(float x, float y, float r, float sweep, int c, float weight) {
    arcFrom(x, y, r, -90, sweep, c, weight);
  }
  public void arcFrom(float x, float y, float r, float start, float sweep, int c, float weight) {
    int n = Math.max(1, (int) Math.ceil(Math.abs(sweep) / 7.5f));
    for (int i = 0; i < n; i++) {
      double a = Math.toRadians(start + sweep * i / n),
             b = Math.toRadians(start + sweep * (i + 1) / n);
      line(x + (float) Math.cos(a) * r, y + (float) Math.sin(a) * r, x + (float) Math.cos(b) * r,
          y + (float) Math.sin(b) * r, c, weight);
    }
  }
  public void text(String label, float x, float y, float size, int c, boolean bold) {
    if (textCount + 7 > texts.length)
      throw new IllegalStateException("Control text budget");
    labels.add(label);
    texts[textCount++] = x + dx;
    texts[textCount++] = y + dy;
    texts[textCount++] = size;
    texts[textCount++] = ((c >> 16) & 255) / 255f;
    texts[textCount++] = ((c >> 8) & 255) / 255f;
    texts[textCount++] = (c & 255) / 255f;
    texts[textCount++] = (c >>> 24) / 255f * (.35f + .65f * solid);
  }
  public float measure(String label, float size, boolean bold) {
    if (hostMetrics != null)
      return hostMetrics.measure(label, size, bold);
    metrics.setTextSize(size);
    return metrics.measureText(label);
  }
  public boolean image(String p, float x, float y, float w, float h) {
    return false;
  }
  public void clip(float x, float y, float w, float h) {}
  public void unclip() {}
  void submit(float w, float h) {
    UFGActivity.nativeControlCanvas(
        vertices, count, labels.toArray(new String[0]), texts, textCount, w, h);
  }
}
