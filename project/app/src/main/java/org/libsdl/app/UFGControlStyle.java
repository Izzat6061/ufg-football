// UFG_MODIFIED_NOTICE: New for UFG Football Android, 2026-12-23; see NOTICE-UFG.md.
package org.libsdl.app;

/**
 * 2027.60: the controls as the player likes them: how big and how solid the buttons are, how far from
 * the edge, how the stick stands and how soon it is at full tilt. Settings, "Управление".
 */
final class UFGControlStyle {
  static final int SIZE = 0, SOLID = 1, PLACE = 2, STICK = 3, FEEL = 4, ROWS = 5;
  static final String[] KEYS = {"padSize", "padSolid", "padPlace", "padStick", "padFeel"};
  static final String[] TITLES = {"РАЗМЕР КНОПОК", "ЯРКОСТЬ КНОПОК", "МЕСТО КНОПОК", "ДЖОЙСТИК", "ХОД ДЖОЙСТИКА"};
  static final String[][] NAMES = {{"80%", "90%", "100%", "110%", "120%", "130%"},
      {"40%", "55%", "70%", "85%", "100%"}, {"У КРАЯ", "ОБЫЧНО", "БЛИЖЕ", "ЕЩЁ БЛИЖЕ"},
      {"ПОД ПАЛЬЦЕМ", "НА МЕСТЕ"}, {"ДЛИННЫЙ", "ОБЫЧНЫЙ", "КОРОТКИЙ"}};
  private static final float[] INSET = {-.03f, 0, .05f, .10f};
  private static final int[] USUAL = {2, 4, 1, 0, 1};
  private static final int[] value = USUAL.clone();
  /** Changes with every setting: a layout measured for the old one is measured again. */
  static int version;

  private UFGControlStyle() {}
  static int get(int row) {
    return value[row];
  }
  static void set(int row, int v) {
    v = Math.max(0, Math.min(NAMES[row].length - 1, v));
    if (value[row] != v) {
      value[row] = v;
      version++;
    }
  }
  static int usual(int row) {
    return USUAL[row];
  }
  static boolean isUsual() {
    return java.util.Arrays.equals(value, USUAL);
  }
  static float size() {
    return .8f + .1f * value[SIZE];
  }
  static float solid() {
    return .4f + .15f * value[SOLID];
  }
  /** Further in from the edge, in units of the control layout. */
  static float inset() {
    return INSET[value[PLACE]];
  }
  static boolean fixedStick() {
    return value[STICK] == 1;
  }
  /** The part of the stick's radius from rest to a full run. */
  static float travel() {
    return value[FEEL] == 0 ? .60f : value[FEEL] == 2 ? .24f : .35f;
  }
}
