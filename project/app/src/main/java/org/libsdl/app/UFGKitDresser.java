// UFG_MODIFIED_NOTICE: 2027.21 transfer-market stage wears the club kit like the match does.
package org.libsdl.app;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.HashMap;
/**
 * Java twin of MappedKit (upstream/.../onthepitch/donorplayers.cpp): a model's .kitmap (where
 * each kit texel lands on the club kit layout, its fold shade and trim bits) plus the club kit
 * image give the texture the player wears. Plain one-colour club kits get a contrasting collar,
 * cuffs, shorts and sock trims, darker side panels and a tonal weave; every kit gets the knit.
 * Pure array code: runs on the loader thread and in desktop tests.
 */
final class UFGKitDresser {
  static final class Image {
    final int width, height;
    final int[] argb;
    Image(int width, int height, int[] argb) {
      this.width = width;
      this.height = height;
      this.argb = argb;
    }
  }
  private UFGKitDresser() {}
  static Image dress(ByteBuffer map, Image kit, Image model, int seed) {
    return dress(map, kit, model, seed, Integer.MAX_VALUE);
  }
  /** As above, the output at most {@code maxSize} px (every n-th map texel): the stage dresses
   *  at 512 so a 1024 map costs a quarter of the memory. */
  static Image dress(ByteBuffer map, Image kit, Image model, int seed, int maxSize) {
    map.order(ByteOrder.LITTLE_ENDIAN).rewind();
    byte[] magic = new byte[8];
    map.get(magic);
    if (!new String(magic, 0, 8, java.nio.charset.StandardCharsets.US_ASCII).equals("UFGKMAP2"))
      throw new IllegalArgumentException("kit map");
    final int w = map.getInt(), h = map.getInt();
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || map.remaining() != (long) w * h * 6)
      throw new IllegalArgumentException("kit map size");
    final int kw = kit.width, kh = kit.height;
    final int[] k = kit.argb;
    // Dominant fabric colour (quantised histogram of the opaque upper half), as the match does.
    HashMap<Integer, float[]> bins = new HashMap<>();
    int best = -1;
    float[] tint = {240, 240, 240};
    for (int y = 0; y < kh / 2; y += Math.max(1, kh / 40))
      for (int x = 0; x < kw; x += Math.max(1, kw / 48)) {
        int c = k[y * kw + x];
        if ((c >>> 24) < 128)
          continue;
        int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
        int key = (r / 32) * 64 + (g / 32) * 8 + b / 32;
        float[] bin = bins.get(key);
        if (bin == null)
          bins.put(key, bin = new float[4]);
        bin[0]++;
        bin[1] += r;
        bin[2] += g;
        bin[3] += b;
        if (best < 0 || bin[0] > bins.get(best)[0])
          best = key;
      }
    if (best >= 0) {
      float[] bin = bins.get(best);
      tint = new float[] {bin[1] / bin[0], bin[2] / bin[0], bin[3] / bin[0]};
    }
    double sum = 0, sum2 = 0;
    int count = 0;
    for (int y = 190; y < 400; y += 6)
      for (int x = 140; x < 370; x += 6) {
        int c = k[Math.min(kh - 1, y * kh / 1024) * kw + Math.min(kw - 1, x * kw / 1024)];
        double l = .2126 * ((c >> 16) & 255) + .7152 * ((c >> 8) & 255) + .0722 * (c & 255);
        sum += l;
        sum2 += l * l;
        count++;
      }
    double mean = sum / count;
    boolean plain = Math.sqrt(Math.max(0, sum2 / count - mean * mean)) < 13;
    float luma = .2126f * tint[0] + .7152f * tint[1] + .0722f * tint[2];
    float[] accent = new float[3];
    for (int i = 0; i < 3; i++)
      accent[i] = luma > 150 ? tint[i] * .28f + new float[] {6, 8, 22}[i]
                             : tint[i] * .15f + new float[] {235, 235, 232}[i] * .85f;
    int weave = Math.floorMod(seed, 4);
    float sx = kw / (1024f * 64f), sy = kh / (1024f * 64f);
    final int step = Math.max(1, (Math.max(w, h) + maxSize - 1) / maxSize);
    final int ow = w / step, oh = h / step;
    int[] out = new int[ow * oh];
    float[] c = new float[4];
    for (int y = 0; y < oh; y++)
      for (int x = 0; x < ow; x++) {
        int at = 16 + ((y * step) * w + x * step) * 6;
        int mu = map.getShort(at) & 0xFFFF;
        if (mu == 0xFFFF) {
          // 2027.30 (as donorplayers.cpp): holes and the ragged UV-island edges borrow the
          // mapping of the nearest garment texel within 3 texels (UV padding), so the model's own
          // gutter colours no longer bleed into the shirt as green and black dots.
          int sx0 = x * step, sy0 = y * step, found = -1;
          for (int d = 1; d <= 3 && found < 0; d++)
            for (int dy = -d; dy <= d && found < 0; dy++) {
              int dx = d - Math.abs(dy);
              for (int sgn = -1; sgn <= 1 && found < 0; sgn += 2) {
                int nx = sx0 + dx * sgn, ny = sy0 + dy;
                if (nx < 0 || ny < 0 || nx >= w || ny >= h)
                  continue;
                int nat = 16 + (ny * w + nx) * 6;
                if ((map.getShort(nat) & 0xFFFF) != 0xFFFF)
                  found = nat;
                if (dx == 0)
                  break;
              }
            }
          if (found >= 0) {
            at = found;
            mu = map.getShort(at) & 0xFFFF;
          }
        }
        int mv = map.getShort(at + 2) & 0xFFFF;
        int shadeByte = map.get(at + 4) & 255, detail = map.get(at + 5) & 255;
        if (mu == 0xFFFF) {  // boots, skin: the model's own texel
          out[y * ow + x] = model.argb[Math.min(model.height - 1, y * model.height / oh) * model.width
              + Math.min(model.width - 1, x * model.width / ow)] | 0xFF000000;
          continue;
        }
        float fx = mu * sx - .5f, fy = mv * sy - .5f;
        int x0 = (int) Math.floor(fx), y0 = (int) Math.floor(fy);
        float tx = fx - x0, ty = fy - y0;
        c[0] = c[1] = c[2] = c[3] = 0;
        for (int n = 0; n < 4; n++) {
          int px = Math.max(0, Math.min(kw - 1, x0 + (n & 1))), py = Math.max(0, Math.min(kh - 1, y0 + (n >> 1)));
          float wgt = ((n & 1) == 1 ? tx : 1 - tx) * ((n >> 1) == 1 ? ty : 1 - ty);
          int p = k[py * kw + px];
          c[0] += ((p >> 16) & 255) * wgt;
          c[1] += ((p >> 8) & 255) * wgt;
          c[2] += (p & 255) * wgt;
          c[3] += (p >>> 24) * wgt;
        }
        if (c[3] < 128) {  // outside the club's drawn garment: its dominant colour
          c[0] = tint[0];
          c[1] = tint[1];
          c[2] = tint[2];
        }
        float shade = shadeByte / 128f;
        float U = mu / 64f, V = mv / 64f;
        float dots = (float) (Math.sin(U * 2.4f) * Math.sin(V * 2.4f));
        shade *= 1f - .035f * dots * dots + .012f * (float) Math.sin((U + V) * .9f);
        if (plain && c[3] >= 128) {
          if ((detail & (1 | 2 | 8 | 16 | 32)) != 0) {
            c[0] = accent[0];
            c[1] = accent[1];
            c[2] = accent[2];
          } else {
            if ((detail & 4) != 0)
              shade *= .86f;
            if (V < 412) {
              // 2027.30: no hoop/block weaves (pale rectangles on the back), as in the game.
              float m = weave == 0 ? (U % 17f < 1.7f ? .97f : 1f)
                                   : 1f - .06f * Math.max(0f, Math.min(1f, (V - 180f) / 232f));
              shade *= m;
            }
          }
        }
        int r = Math.max(0, Math.min(255, (int) (c[0] * shade))),
            g = Math.max(0, Math.min(255, (int) (c[1] * shade))),
            b = Math.max(0, Math.min(255, (int) (c[2] * shade)));
        out[y * ow + x] = 0xFF000000 | (r << 16) | (g << 8) | b;
      }
    return new Image(ow, oh, out);
  }
}
