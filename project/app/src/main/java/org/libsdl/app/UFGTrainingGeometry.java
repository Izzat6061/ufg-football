// UFG_MODIFIED_NOTICE: 20.14 empty practice ground: two goals and one ball, no crowd/player instances.
package org.libsdl.app;
import java.util.ArrayList;
final class UFGTrainingGeometry {
  private static void add(ArrayList<Float> a, float... v) {
    for (float x : v) a.add(x);
  }
  private static float[] array(ArrayList<Float> a) {
    float[] v = new float[a.size()];
    for (int i = 0; i < v.length; i++) v[i] = a.get(i);
    return v;
  }
  static float[] sphere() {
    ArrayList<Float> a = new ArrayList<>();
    for (int y = 0; y < 12; y++)
      for (int x = 0; x < 20; x++)
        for (int id : new int[] {0, 1, 2, 2, 1, 3}) {
          double lat = -Math.PI / 2 + Math.PI * (y + (id >= 2 ? 1 : 0)) / 12,
                 lon = Math.PI * 2 * (x + (id % 2)) / 20;
          float px = (float) (Math.cos(lat) * Math.cos(lon)), py = (float) Math.sin(lat),
                pz = (float) (Math.cos(lat) * Math.sin(lon));
          add(a, px, py, pz, px, py, pz);
        }
    return array(a);
  }
  static float[] goals() {
    ArrayList<Float> a = new ArrayList<>();
    for (int side : new int[] {-1, 1}) {
      float z = side * 52.5f, back = side * 54.4f;
      add(a, -3.66f, 0, z, -3.66f, 2.44f, z, 3.66f, 0, z, 3.66f, 2.44f, z, -3.66f, 2.44f, z, 3.66f,
          2.44f, z);
      for (float x = -3.66f; x <= 3.67f; x += .366f)
        add(a, x, 0, back, x, 2.44f, back, x, 2.44f, back, x, 2.44f, z);
      for (float y = 0; y <= 2.45f; y += .244f) {
        add(a, -3.66f, y, back, 3.66f, y, back, -3.66f, y, z, -3.66f, y, back, 3.66f, y, z, 3.66f,
            y, back);
      }
    }
    return array(a);
  }
}
