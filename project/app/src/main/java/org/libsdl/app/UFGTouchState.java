package org.libsdl.app;

import java.util.HashMap;
import java.util.Map;

/** Pointer ownership is independent of release position and other fingers. */
final class UFGTouchState {
  private final Map<Integer, Integer> buttons = new HashMap<>();
  private int stick = -1;
  float x, y;
  boolean claimStick(int id) {
    if (stick != -1)
      return false;
    stick = id;
    x = y = 0;
    return true;
  }
  boolean isStick(int id) {
    return stick == id;
  }
  void moveStick(int id, float dx, float dy, float radius) {
    if (id != stick || radius <= 0)
      return;
    float nx = dx / radius, ny = dy / radius;
    float length = (float) Math.sqrt(nx * nx + ny * ny);
    if (length < .12f) {
      x = y = 0;
      return;
    }
    float magnitude = Math.min(1, (length - .12f) / .88f);
    x = nx / length * magnitude;
    y = ny / length * magnitude;
  }
  void button(int id, int bit) {
    buttons.put(id, bit);
  }
  int mask() {
    int result = 0;
    for (int bit : buttons.values()) result |= bit;
    return result;
  }
  void release(int id) {
    buttons.remove(id);
    if (stick == id) {
      stick = -1;
      x = y = 0;
    }
  }
  void clear() {
    buttons.clear();
    stick = -1;
    x = y = 0;
  }
}
