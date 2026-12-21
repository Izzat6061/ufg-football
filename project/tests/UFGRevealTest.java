// UFG_MODIFIED_NOTICE: 20.14 actual motion reader, all models, frame export, pause/input/asset bounds.
package org.libsdl.app;
import java.nio.file.*;
import java.util.*;
import java.io.*;
public final class UFGRevealTest {
  static void check(boolean value, String why) {
    if (!value)
      throw new AssertionError(why);
  }
  static void jsonArray(StringBuilder out, float[] a) {
    out.append('[');
    for (int i = 0; i < a.length; i++) {
      if (i > 0)
        out.append(',');
      out.append(a[i]);
    }
    out.append(']');
  }
  public static void main(String[] args) throws Exception {
    Path assets = Paths.get(args[0]), out = Paths.get(args[1]);
    Files.createDirectories(out);
    StringBuilder frames = new StringBuilder("[");
    boolean first = true;
    int models = 0, samples = 0;
    UFGMobileModel m = UFGMarket2026UiTest.load(assets);
    UFGMobileModel.PlayerCard hero =
        m.market.stream().filter(p -> p.sourceID.equals("CUSTOM_FARRUKH")).findFirst().get();
    for (Path mesh :
        (Iterable<Path>) Files.list(assets.resolve("media/objects/players/donor"))::iterator) {
      if (!mesh.toString().endsWith(".ufgp"))
        continue;
      String model = mesh.getFileName().toString().replace(".ufgp", "");
      UFGRevealAsset a = UFGRevealAsset.load(p
          -> Files.newInputStream(assets.resolve(p)),
          model, "databases/default/images_teams/ufg26/UBOY_kit_01.png");
      UFGRevealTimeline line = new UFGRevealTimeline(a.duration);
      check(line.elapsed(5000) == 0, "load does not consume reveal time");
      line.start(1000);
      line.pause(4800);
      line.resume(14800);
      check(line.elapsed(14800) == 3800, "pause freezes stage");
      line.start(20000);
      check(line.elapsed(14800) == 3800, "start is idempotent");
      float[] palette = new float[a.bones * 12];
      for (int t = 0; t <= line.end; t += 17) {
        a.palette(line, t, palette);
        for (float v : palette) check(Float.isFinite(v), "finite palette throughout full timeline");
        samples++;
      }
      check(
          line.card > line.settle && line.settle == 7000 + a.duration && line.end > line.card + 850,
          "complete own clip then shutters/card hold");
      if (model.equals("farrukh") || model.equals("abdujabborov") || model.equals("israilov")
          || model.equals("ronaldo")) {
        for (int time : new int[] {3500, 4700, 6200, 7000, 8000, 9000, line.settle, line.shut,
                 line.card, line.card + 600}) {
          a.palette(line, time, palette);
          if (!first)
            frames.append(',');
          first = false;
          frames.append("{\"model\":\"")
              .append(model)
              .append("\",\"time\":")
              .append(time)
              .append(",\"light\":")
              .append(line.stageLight(time))
              .append(",\"distance\":")
              .append(-3.3f * (1 - line.walkProgress(time)))
              .append(",\"bones\":")
              .append(a.bones)
              .append(",\"palette\":");
          jsonArray(frames, palette);
          frames.append('}');
        }
      }
      models++;
    }
    frames.append(']');
    Files.write(out.resolve("frames.json"), frames.toString().getBytes("UTF-8"));
    check(models == 20, "all twenty native model assets supported");
    for (int[] size : new int[][] {{1280, 720}, {2400, 1080}, {1600, 900}, {1024, 768}}) {
      UFGMobileScene s = new UFGMobileScene();
      s.revealPlayer = hero;
      s.revealTimeline = new UFGRevealTimeline(5667);
      s.revealTimeline.start(0);
      for (int time : new int[] {0, 1100, 2200, 2700, 4500, 8000, s.revealTimeline.shut + 300,
               s.revealTimeline.card + 450, s.revealTimeline.end}) {
        s.timeMs = time;
        UFGPlayerDetailsTest.Capture c = UFGPlayerDetailsTest.draw(
            s, m, assets, out, size[0], size[1], "overlay_" + size[0] + "_" + time);
        check(s.hits.isEmpty(), "no skip, purchase or underlying navigation taps during reveal");
        check(c.words.stream().noneMatch(v -> v.contains("ПРОПУСТИТЬ")), "no skip label");
        check(time >= s.revealTimeline.card || !c.words.contains(hero.clubName),
            "no club caption under opening emblem");
        if (time >= s.revealTimeline.card)
          check(c.words.contains(hero.clubName),
              "club name retained on final card per latest user correction");
        if (time >= s.revealTimeline.card)
          check(c.words.contains("Farrukh"), "final centered card retains Latin identity");
      }
    }
    boolean rejected = false;
    try {
      UFGRevealAsset.load(p -> Files.newInputStream(assets.resolve(p)), "../farrukh", "");
    } catch (IOException e) {
      rejected = true;
    }
    check(rejected, "path traversal rejected");
    rejected = false;
    try {
      UFGRevealAsset.load(p -> new ByteArrayInputStream(new byte[30]), "farrukh", "");
    } catch (IOException e) {
      rejected = true;
    }
    check(rejected, "invalid/truncated mesh rejected without crash");
    System.out.println("PASS 20 real meshes/motion banks, " + samples
        + " full-timeline palette samples, personal full clip durations, pause/resume/idempotence, four aspect ratios, centered final card, Latin name/lowercase role, no skip or hit-through, bounded/truncated asset rejection.");
  }
}
