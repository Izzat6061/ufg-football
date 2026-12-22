// UFG_MODIFIED_NOTICE: Menu texts of UFG Football 2027, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
/** 2027.55: Russian word forms next to numbers. */
final class UFGMobileText {
  static String form(int n, String one, String few, String many) {
    int d = Math.abs(n) % 100, u = d % 10;
    return d > 10 && d < 20 ? many : u == 1 ? one : u >= 2 && u <= 4 ? few : many;
  }
  static String points(int n) {
    return form(n, "очко", "очка", "очков");
  }
  static String clubs(int n) {
    return n + " " + form(n, "клуб", "клуба", "клубов");
  }
}
