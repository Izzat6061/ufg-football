// UFG_MODIFIED_NOTICE: production practice palettes, state and goal/ball geometry for GPU inspection.
package org.libsdl.app;
import java.nio.file.*;
public final class UFGTrainingFrameExport {
  public static void main(String[] args) throws Exception {
    Path assets = Paths.get(args[0]), out = Paths.get(args[1]);
    Files.createDirectories(out);
    StringBuilder json = new StringBuilder("[");
    boolean first = true;
    for (String model : new String[] {"farrukh", "abdujabborov", "israilov", "ronaldo"}) {
      UFGRevealAsset asset = UFGRevealAsset.load(p
          -> Files.newInputStream(assets.resolve(p)),
          model, "databases/default/images_teams/ufg26/UBOY_kit_01.png");
      UFGTrainingState state = new UFGTrainingState();
      float[] palette = new float[asset.bones * 12];
      for (int frame = 0; frame < 3; frame++) {
        if (frame == 1) {
          state.input(0, 1);
          state.sprint = true;
          for (int i = 0; i < 120; i++) state.advance(.01f);
        }
        if (frame == 2) {
          state.shoot(.7f);
          for (int i = 0; i < 18; i++) state.advance(.01f);
        }
        asset.trainingPalette(state, palette);
        if (!first)
          json.append(',');
        first = false;
        json.append("{\"model\":\"")
            .append(model)
            .append("\",\"time\":")
            .append(frame * 1000)
            .append(",\"light\":1,\"distance\":0,\"bones\":")
            .append(asset.bones)
            .append(",\"actor\":");
        UFGRevealTest.jsonArray(json,
            new float[] {state.x, state.z, (float) Math.sin(state.heading),
                (float) Math.cos(state.heading)});
        json.append(",\"camera\":");
        UFGRevealTest.jsonArray(json, new float[] {state.cameraX, state.cameraZ});
        json.append(",\"ball\":");
        UFGRevealTest.jsonArray(
            json, new float[] {state.ballX, state.ballY, state.ballZ, UFGTrainingState.RADIUS});
        json.append(",\"palette\":");
        UFGRevealTest.jsonArray(json, palette);
        json.append('}');
      }
    }
    json.append(']');
    Files.write(out.resolve("frames.json"), json.toString().getBytes("UTF-8"));
    json.setLength(0);
    json.append("{\"sphere\":");
    UFGRevealTest.jsonArray(json, UFGTrainingGeometry.sphere());
    json.append(",\"goals\":");
    UFGRevealTest.jsonArray(json, UFGTrainingGeometry.goals());
    json.append('}');
    Files.write(out.resolve("geometry.json"), json.toString().getBytes("UTF-8"));
    System.out.println(
        "PASS real training asset palettes, idle/sprint/shot state and one-player ball/goal geometry exported for four representative models");
  }
}
