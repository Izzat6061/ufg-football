// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-19.
// 2027.46: the transfer-market stage of a player without his own model shows the same squad body
// as the match (UFGRevealView.genericModel = ufg::SquadBodyFor, the fixed IDs of
// UFGSquadBodyTest), and the three squad bodies load with their motion banks and textures.
// Usage: UFGRevealModelTest <assets dir>
package org.libsdl.app;

import java.io.File;
import java.io.FileInputStream;
import java.util.LinkedHashMap;
import java.util.Map;

public final class UFGRevealModelTest {
  static void check(boolean ok, String what) {
    if (!ok)
      throw new AssertionError(what);
  }
  public static void main(String[] args) throws Exception {
    Map<Integer, String> fixed = new LinkedHashMap<>();
    fixed.put(0, "squad_marcus");
    fixed.put(1, "squad_luka");
    fixed.put(3, "squad_amir");
    fixed.put(12345, "squad_luka");
    fixed.put(-5, "squad_amir");
    fixed.put(2000000, "squad_luka");
    for (Map.Entry<Integer, String> e : fixed.entrySet())
      check(UFGRevealView.genericModel(e.getKey()).equals(e.getValue()),
          "Java twin of SquadBodyFor for id " + e.getKey());
    int marcus = 0;
    for (int id = 1; id <= 20000; id++)
      if (UFGRevealView.genericModel(id).equals("squad_marcus"))
        marcus++;
    check(marcus > 1600 && marcus < 2400, "Marcus about one in ten: " + marcus);
    File assets = new File(args[0]);
    for (String model : new String[] {"squad_marcus", "squad_luka", "squad_amir"}) {
      UFGRevealAsset a = UFGRevealAsset.load(
          path -> new FileInputStream(new File(assets, path)), model,
          "media/objects/players/textures/kit_template.png");
      int kit = 0;
      for (UFGRevealAsset.Part part : a.parts) {
        check(new File(assets, part.texture).isFile(), model + " texture " + part.texture);
        if (part.texture.contains("donor_squad_kit_"))
          kit++;
      }
      check(kit == 3, model + " shirt, shorts and socks on the shared kit images");
      check(a.goalFrames > 2 && a.motion.length > 0, model + " motion bank");
      System.out.println(model + ": " + a.parts.size() + " parts, " + a.goalFrames + " goal frames");
    }
    System.out.println("PASS reveal squad bodies");
  }
}
