package org.libsdl.app;
import java.util.ArrayList;
public final class UFGLeagueUiTest {
  private static void check(boolean ok, String msg) {
    if (!ok)
      throw new AssertionError(msg);
  }
  private static final class Sink implements UFGMobileScene.Surface {
    public void rect(float x, float y, float w, float h, float r, int col) {}
    public void stroke(float x, float y, float w, float h, float r, int col, float wt) {}
    public void circle(float x, float y, float r, int col) {}
    public void arc(float x, float y, float r, float sweep, int col, float wt) {}
    public void line(float x, float y, float xx, float yy, int col, float wt) {}
    public void text(String t, float x, float y, float sz, int col, boolean bold) {}
    public float measure(String t, float sz, boolean b) {
      return t.length() * sz * .53f;
    }
    public boolean image(String p, float x, float y, float w, float h) {
      return true;
    }
    public void clip(float x, float y, float w, float h) {}
    public void unclip() {}
  }
  public static void main(String[] args) {
    UFGMobileScene scene = new UFGMobileScene();
    UFGMobileModel model = new UFGMobileModel();
    model.kind = "leagueStart";
    model.title = "Liga";
    scene.render(new Sink(), model, 1080, 600);
    boolean newLeague = false, loadLeague = false, back = false;
    for (UFGMobileScene.Hit hit : scene.hits) {
      if (hit.id.equals("league-new")) {
        newLeague = true;
        check(hit.contains(hit.x + hit.w / 2, hit.y + hit.h / 2), "new league touch area");
      }
      if (hit.id.equals("league-load")) {
        loadLeague = true;
        check(hit.contains(hit.x + hit.w / 2, hit.y + hit.h / 2), "load league touch area");
      }
      if (hit.id.equals("local.back"))
        back = true;
    }
    check(newLeague && loadLeague && back, "league screen exposes new, load and back");
    System.out.println("PASS: touch-first league create/load/back UI");
  }
}
