// UFG_MODIFIED_NOTICE: Offline actual 3D mesh/pose/texture rasterizer, 2026-11-17.
package org.libsdl.app;
import java.io.*;
import java.nio.file.*;
import java.awt.image.*;
import java.util.*;
import javax.imageio.ImageIO;
public final class UFGRonaldoEye17Render {
  static final int W = 800, H = 800;
  static float[] pose;
  static float fx, fy, eyeZ;
  static final float F = 1 / (float) Math.tan(Math.PI / 12);
  static float[] world(UFGRevealAsset a, float[] v, int at) {
    float[] p = new float[6];
    for (int i = 0; i < a.influences; i++) {
      int b = (int) v[at + 8 + i] * 12;
      float w = v[at + 8 + a.influences + i];
      for (int r = 0; r < 3; r++) {
        p[r] += w
            * (pose[b + r] * v[at] + pose[b + 3 + r] * v[at + 1] + pose[b + 6 + r] * v[at + 2]
                + pose[b + 9 + r]);
        p[r + 3] += w
            * (pose[b + r] * v[at + 3] + pose[b + 3 + r] * v[at + 4] + pose[b + 6 + r] * v[at + 5]);
      }
    }
    return p;
  }
  static double edge(float[] a, float[] b, double x, double y) {
    return (x - a[0]) * (b[1] - a[1]) - (y - a[1]) * (b[0] - a[0]);
  }
  static int sample(BufferedImage image, float u, float v, boolean repeatS, boolean repeatT) {
    if (repeatS)
      u -= Math.floor(u);
    if (repeatT)
      v -= Math.floor(v);
    int x = Math.max(0, Math.min(image.getWidth() - 1, (int) (u * image.getWidth()))),
        y = Math.max(0, Math.min(image.getHeight() - 1, (int) (v * image.getHeight())));
    return image.getRGB(x, y);
  }
  static BufferedImage render(UFGRevealAsset asset, Path assets, boolean before, int[] dark)
      throws Exception {
    BufferedImage image = new BufferedImage(W, H, BufferedImage.TYPE_INT_ARGB);
    float[] depth = new float[W * H];
    Arrays.fill(depth, Float.POSITIVE_INFINITY);
    int[] pixels = new int[W * H];
    Arrays.fill(pixels, 0xff18242c);
    for (UFGRevealAsset.Part part : asset.parts) {
      BufferedImage tex = ImageIO.read(
          assets.resolve(part.club && part.texture.contains("_clubkit_") ? asset.kit : part.texture)
              .toFile());
      boolean eye = part.texture.endsWith("skin_2.png"),
              rs = !before && UFGRevealTexturePolicy.repeats(asset, part.texture, 0),
              rt = !before && UFGRevealTexturePolicy.repeats(asset, part.texture, 1);
      int n = part.vertices.length / asset.stride;
      float[][] p = new float[n][];
      for (int i = 0; i < n; i++) {
        int o = i * asset.stride;
        float[] a = world(asset, part.vertices, o);
        float z = eyeZ + a[1];
        p[i] = new float[] {W * .5f + (a[0] - fx) / z * F * W * .5f,
            H * .5f - (a[2] - fy) / z * F * H * .5f, z, part.vertices[o + 6], part.vertices[o + 7],
            Math.max(.25f, .65f - a[4] * .35f)};
      }
      for (int i = 0; i < part.indices.length; i += 3) {
        float[] a = p[part.indices[i] & 65535], b = p[part.indices[i + 1] & 65535],
                c = p[part.indices[i + 2] & 65535];
        if (a[2] <= 0 || b[2] <= 0 || c[2] <= 0)
          continue;
        double area = edge(a, b, c[0], c[1]);
        if (Math.abs(area) < .00001)
          continue;
        int x0 = Math.max(0, (int) Math.floor(Math.min(a[0], Math.min(b[0], c[0])))),
            x1 = Math.min(W - 1, (int) Math.ceil(Math.max(a[0], Math.max(b[0], c[0]))));
        int y0 = Math.max(0, (int) Math.floor(Math.min(a[1], Math.min(b[1], c[1])))),
            y1 = Math.min(H - 1, (int) Math.ceil(Math.max(a[1], Math.max(b[1], c[1]))));
        for (int y = y0; y <= y1; y++)
          for (int x = x0; x <= x1; x++) {
            double l0 = edge(b, c, x + .5, y + .5) / area, l1 = edge(c, a, x + .5, y + .5) / area,
                   l2 = 1 - l0 - l1;
            if (l0 < 0 || l1 < 0 || l2 < 0)
              continue;
            double iz = l0 / a[2] + l1 / b[2] + l2 / c[2];
            float z = (float) (1 / iz);
            int idx = y * W + x;
            if (z >= depth[idx])
              continue;
            float u = (float) ((l0 * a[3] / a[2] + l1 * b[3] / b[2] + l2 * c[3] / c[2]) / iz),
                  v = (float) ((l0 * a[4] / a[2] + l1 * b[4] / b[2] + l2 * c[4] / c[2]) / iz);
            int rgba = sample(tex, u, v, rs, rt);
            if ((rgba >>> 24) < 32)
              continue;
            float light = (float) (l0 * a[5] + l1 * b[5] + l2 * c[5]);
            int r = Math.min(255, (int) (((rgba >> 16) & 255) * light)),
                g = Math.min(255, (int) (((rgba >> 8) & 255) * light)),
                bl = Math.min(255, (int) ((rgba & 255) * light));
            pixels[idx] = 0xff000000 | (r << 16) | (g << 8) | bl;
            depth[idx] = z;
          }
      }
    }
    image.setRGB(0, 0, W, H, pixels, 0, W);
    // Independently sample visible pupil centers from the actual UV-bearing mesh.
    for (UFGRevealAsset.Part part : asset.parts)
      if (part.texture.endsWith("skin_2.png"))
        for (int side = 0; side < 2; side++) {
          float best = Float.POSITIVE_INFINITY;
          float[] target = null;
          for (int i = 0; i < part.vertices.length; i += asset.stride) {
            float[] v = part.vertices;
            if ((v[i] > 0) != (side == 1))
              continue;
            float u = v[i + 6] - (float) Math.floor(v[i + 6]),
                  vv = v[i + 7] - (float) Math.floor(v[i + 7]),
                  d = (u - .5f) * (u - .5f) + (vv - .5f) * (vv - .5f);
            if (d < best) {
              best = d;
              target = world(asset, v, i);
            }
          }
          float z = eyeZ + target[1];
          int cx = Math.round(W * .5f + (target[0] - fx) / z * F * W * .5f),
              cy = Math.round(H * .5f - (target[2] - fy) / z * F * H * .5f);
          for (int y = cy - 5; y <= cy + 5; y++)
            for (int x = cx - 5; x <= cx + 5; x++)
              if (x >= 0 && x < W && y >= 0 && y < H) {
                int color = image.getRGB(x, y);
                if (((color >> 16) & 255) + ((color >> 8) & 255) + (color & 255) < 210)
                  dark[side]++;
              }
        }
    return image;
  }
  public static void main(String[] args) throws Exception {
    Path assets = Paths.get(args[0]), out = Paths.get(args[1]);
    Files.createDirectories(out);
    UFGRevealAsset a = UFGRevealAsset.load(p
        -> Files.newInputStream(assets.resolve(p)),
        "ronaldo", "databases/default/images_teams/ufg26/UBOY_kit_01.png");
    pose = new float[a.bones * 12];
    a.palette(new UFGRevealTimeline(a.duration), 7000, pose);
    float sum = 0;
    for (UFGRevealAsset.Part p : a.parts)
      if (p.texture.endsWith("skin_2.png"))
        for (int i = 0; i < p.vertices.length; i += a.stride) {
          float[] v = world(a, p.vertices, i);
          fx += v[0];
          fy += v[2];
          eyeZ -= v[1];
          sum++;
        }
    fx /= sum;
    fy = fy / sum - .02f;
    eyeZ = eyeZ / sum + .75f;
    int[] before = new int[2], after = new int[2];
    ImageIO.write(
        render(a, assets, true, before), "png", out.resolve("ronaldo_eye_before.png").toFile());
    ImageIO.write(
        render(a, assets, false, after), "png", out.resolve("ronaldo_eye_after.png").toFile());
    if (after[0] < before[0] + 40 || after[0] < 60 || after[1] < 60)
      throw new AssertionError("Both 3D pupil centers must be dark after corrected wrap: "
          + Arrays.toString(before) + "→" + Arrays.toString(after));
    System.out.println(
        "PASS actual 3D Ronaldo closeup: unchanged mesh, native pose and eye texture; visible dark pupil samples "
        + Arrays.toString(before) + " → " + Arrays.toString(after)
        + " after authored REPEAT; offline rasterization, not phone/GPU footage.");
  }
}
