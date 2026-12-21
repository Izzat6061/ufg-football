// UFG_MODIFIED_NOTICE: Reuse the game-plan player card at intro scale, 2026-11-17.
package org.libsdl.app;
final class UFGScaledSurface implements UFGMobileScene.Surface {
  final UFGMobileScene.Surface s;
  final float k;
  UFGScaledSurface(UFGMobileScene.Surface s, float k) {
    this.s = s;
    this.k = k;
  }
  public void rect(float x, float y, float w, float h, float r, int c) {
    s.rect(x * k, y * k, w * k, h * k, r * k, c);
  }
  public void stroke(float x, float y, float w, float h, float r, int c, float t) {
    s.stroke(x * k, y * k, w * k, h * k, r * k, c, t * k);
  }
  public void gradient(float x, float y, float w, float h, float r, int a, int b, boolean v) {
    s.gradient(x * k, y * k, w * k, h * k, r * k, a, b, v);
  }
  public void polygon(float[] xs, float[] ys, int c) {
    float[] sx = new float[xs.length], sy = new float[ys.length];
    for (int i = 0; i < xs.length; i++) {
      sx[i] = xs[i] * k;
      sy[i] = ys[i] * k;
    }
    s.polygon(sx, sy, c);
  }
  public void circle(float x, float y, float r, int c) {
    s.circle(x * k, y * k, r * k, c);
  }
  public void oval(float x, float y, float w, float h, int c, float t) {
    s.oval(x * k, y * k, w * k, h * k, c, t * k);
  }
  public void arc(float x, float y, float r, float sweep, int c, float t) {
    s.arc(x * k, y * k, r * k, sweep, c, t * k);
  }
  public void arcFrom(float x, float y, float r, float start, float sweep, int c, float t) {
    s.arcFrom(x * k, y * k, r * k, start, sweep, c, t * k);
  }
  public void line(float x, float y, float xx, float yy, int c, float t) {
    s.line(x * k, y * k, xx * k, yy * k, c, t * k);
  }
  public void text(String t, float x, float y, float z, int c, boolean b) {
    s.text(t, x * k, y * k, z * k, c, b);
  }
  public void italicText(String t, float x, float y, float z, int c) {
    s.italicText(t, x * k, y * k, z * k, c);
  }
  public float measure(String t, float z, boolean b) {
    return s.measure(t, z * k, b) / k;
  }
  public boolean image(String p, float x, float y, float w, float h) {
    return s.image(p, x * k, y * k, w * k, h * k);
  }
  public boolean imageCover(String p, float x, float y, float w, float h) {
    return s.imageCover(p, x * k, y * k, w * k, h * k);
  }
  public void clip(float x, float y, float w, float h) {
    s.clip(x * k, y * k, w * k, h * k);
  }
  public void unclip() {
    s.unclip();
  }
}
