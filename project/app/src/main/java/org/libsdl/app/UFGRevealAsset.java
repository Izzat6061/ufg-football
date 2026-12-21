// UFG_MODIFIED_NOTICE: 20.14 bounded, background-only native model/motion reader.
package org.libsdl.app;
import java.io.*;
import java.nio.*;
import java.util.*;
final class UFGRevealAsset {
  interface Source {
    InputStream open(String path) throws IOException;
  }
  static final class Part {
    String texture;
    boolean club;
    float[] vertices;
    short[] indices;
  }
  final ArrayList<Part> parts = new ArrayList<>();
  float[] motion;
  int duration, goalFrames, walkFrames, idleFrames, sprintFrames, kickFrames,
      bones = 13, influences = 3, stride = 14;
  String model, kit;
  private static ByteBuffer read(Source source, String path, int limit) throws IOException {
    try (InputStream in = source.open(path);
         ByteArrayOutputStream out = new ByteArrayOutputStream()) {
      byte[] buffer = new byte[32768];
      int count, total = 0;
      while ((count = in.read(buffer)) != -1) {
        total += count;
        if (total > limit)
          throw new IOException("Oversized reveal asset");
        out.write(buffer, 0, count);
      }
      return ByteBuffer.wrap(out.toByteArray()).order(ByteOrder.LITTLE_ENDIAN);
    }
  }
  static UFGRevealAsset load(Source source, String requested, String kit) throws IOException {
    if (requested == null || !requested.matches("[a-zA-Z0-9_]{1,48}"))
      throw new IOException("Invalid model key");
    UFGRevealAsset a = new UFGRevealAsset();
    a.model = requested;
    a.kit = kit;
    if (requested.equals("farrukh") || requested.equals("abdujabborov")
        || requested.equals("israilov"))
      return a.full(source);
    try {
      ByteBuffer data =
          read(source, "media/objects/players/donor/" + requested + ".ufgp", 12 * 1024 * 1024);
      byte[] magic = new byte[8];
      data.get(magic);
      if (!new String(magic, 0, 7, "US-ASCII").equals("UFGDNR2"))
        throw new IOException("Reveal requires visual model pivots");
      int parts = data.getInt(), count = data.getInt();
      if (parts < 1 || parts > 20 || count < 1 || count > 150000)
        throw new IOException("Invalid model bounds");
      float[][] weights = new float[count][6];
      for (int i = 0; i < count; i++) {
        data.position(data.position() + 12);
        float total = 0;
        for (int k = 0; k < 3; k++) {
          float value = data.getFloat();
          int bone = (int) Math.floor(value * .1f);
          float w = (value - bone * 10) / 9;
          if (bone < 0 || bone >= 13 || w < 0 || w > 1.001f)
            throw new IOException("Invalid bone");
          weights[i][k] = bone;
          weights[i][k + 3] = w;
          total += w;
        }
        if (total < .9f || total > 1.1f)
          throw new IOException("Invalid skin weights");
        for (int k = 0; k < 3; k++) weights[i][k + 3] /= total;
      }
      int at = 0;
      for (int p = 0; p < parts; p++) {
        Part part = new Part();
        int size = data.getInt();
        if (size < 1 || size > 512)
          throw new IOException("Invalid texture path");
        byte[] text = new byte[size];
        data.get(text);
        part.texture = new String(text, "UTF-8");
        if (part.texture.contains("..") || !part.texture.startsWith("media/"))
          throw new IOException("Unsafe texture");
        part.club = data.getInt() != 0;
        int vertices = data.getInt(), indices = data.getInt();
        if (vertices < 1 || vertices > 65535 || indices < 3 || indices > 600000 || indices % 3 != 0
            || at + vertices > count)
          throw new IOException("Invalid topology");
        part.vertices = new float[vertices * 14];
        for (int v = 0; v < vertices; v++) {
          int offset = v * 14;
          for (int k = 0; k < 8; k++) part.vertices[offset + k] = data.getFloat();
          System.arraycopy(weights[at + v], 0, part.vertices, offset + 8, 6);
        }
        at += vertices;
        part.indices = new short[indices];
        for (int i = 0; i < indices; i++) {
          int id = data.getInt();
          if (id < 0 || id >= vertices)
            throw new IOException("Invalid mesh index");
          part.indices[i] = (short) id;
        }
        a.parts.add(part);
      }
      if (at != count || data.remaining() != 156)
        throw new IOException("Model rig length");
      ByteBuffer clip = read(source, "media/reveal/" + requested + ".ufgr", 2 * 1024 * 1024);
      clip.get(magic);
      if (!new String(magic, 0, 7, "US-ASCII").equals("UFGRVL1"))
        throw new IOException("Invalid motion bank");
      a.duration = clip.getInt();
      a.goalFrames = clip.getInt();
      a.walkFrames = clip.getInt();
      a.idleFrames = clip.getInt();
      if (a.duration < 1000 || a.duration > 16000 || a.goalFrames < 2 || a.goalFrames > 1000
          || a.walkFrames != 61 || a.idleFrames != 121)
        throw new IOException("Invalid motion bounds");
      int length = (a.goalFrames + a.walkFrames + a.idleFrames) * 156;
      if (clip.remaining() != length * 4)
        throw new IOException("Truncated motion bank");
      a.motion = new float[length];
      clip.asFloatBuffer().get(a.motion);
      for (float f : a.motion)
        if (!Float.isFinite(f))
          throw new IOException("Nonfinite pose");
      ByteBuffer extra = read(source, "media/reveal/" + requested + ".ufgt", 256 * 1024);
      extra.get(magic);
      if (!new String(magic, 0, 7, "US-ASCII").equals("UFGLCO1") || extra.getInt() != 61
          || extra.getInt() != 61 || extra.remaining() != 122 * 156 * 4)
        throw new IOException("Practice motion bounds");
      a.motion = Arrays.copyOf(a.motion, length + 122 * 156);
      extra.asFloatBuffer().get(a.motion, length, 122 * 156);
      a.sprintFrames = a.kickFrames = 61;
      for (float f : a.motion)
        if (!Float.isFinite(f))
          throw new IOException("Practice pose finite");
      return a;
    } catch (BufferUnderflowException | IllegalArgumentException e) {
      throw new IOException("Invalid reveal data", e);
    }
  }
  // Matrices retain the native, model-specific pivots. A single preallocated
  // palette is interpolated; no mesh rebuild, IK or allocations per frame.
  void palette(UFGRevealTimeline timeline, int time, float[] out) {
    float walk = timeline.walkProgress(time), mix = timeline.clipMix(time);
    float idleFrame = (time % 2000) / 2000f * (idleFrames - 1);
    float walkFrame = ((walk * 2.7f / .9f) % 1) * (walkFrames - 1);
    float walking =
        UFGRevealTimeline.ease(UFGRevealTimeline.WALK, UFGRevealTimeline.WALK + 350, time)
        * (1
            - UFGRevealTimeline.ease(
                UFGRevealTimeline.ARRIVE - 450, UFGRevealTimeline.ARRIVE, time));
    float goalFrame =
        Math.max(0, Math.min(goalFrames - 1, (time - UFGRevealTimeline.CLIP) / 1000f * 60));
    for (int i = 0; i < bones * 12; i++) {
      float base = sample(goalFrames + walkFrames, idleFrames, idleFrame, i) * (1 - walking)
          + sample(goalFrames, walkFrames, walkFrame, i) * walking;
      out[i] = base * (1 - mix) + sample(0, goalFrames, goalFrame, i) * mix;
    }
  }
  void trainingPalette(UFGTrainingState state, float[] out) {
    float walking = Math.min(1, state.speed / 1.2f),
          run = Math.max(0, Math.min(1, (state.speed - 3.3f) / 3.5f)), phase = state.walkPhase % 1;
    float kick = state.shotTime < 0
        ? 0
        : 1 - UFGRevealTimeline.ease(700, 1000, (int) (state.shotTime * 1000));
    for (int i = 0; i < bones * 12; i++) {
      float idle = sample(
                goalFrames + walkFrames, idleFrames, (state.time % 2) / 2 * (idleFrames - 1), i),
            walk = sample(goalFrames, walkFrames, phase * (walkFrames - 1), i),
            sprint = sprintFrames > 0 ? sample(goalFrames + walkFrames + idleFrames, sprintFrames,
                                            phase * (sprintFrames - 1), i)
                                      : walk;
      float value = idle * (1 - walking) + (walk * (1 - run) + sprint * run) * walking;
      if (kickFrames > 0 && kick > 0)
        value = value * (1 - kick)
            + sample(goalFrames + walkFrames + idleFrames + sprintFrames, kickFrames,
                  Math.min(1, state.shotTime) * (kickFrames - 1), i)
                * kick;
      out[i] = value;
    }
  }
  private float sample(int offset, int count, float frame, int index) {
    int lo = Math.min(count - 1, (int) frame), hi = Math.min(count - 1, lo + 1);
    float f = frame - lo;
    int size = bones * 12;
    return motion[(offset + lo) * size + index] * (1 - f)
        + motion[(offset + hi) * size + index] * f;
  }
  private UFGRevealAsset full(Source source) throws IOException {
    try {
      ByteBuffer data = read(source, "media/reveal/" + model + ".ufgf", 12 * 1024 * 1024);
      byte[] magic = new byte[8];
      data.get(magic);
      if (!new String(magic, 0, 7, "US-ASCII").equals("UFGFUL1"))
        throw new IOException("Invalid full rig");
      int count = data.getInt();
      bones = data.getInt();
      duration = data.getInt();
      goalFrames = data.getInt();
      walkFrames = data.getInt();
      idleFrames = data.getInt();
      sprintFrames = data.getInt();
      kickFrames = data.getInt();
      influences = 4;
      stride = 16;
      if (count < 1 || count > 20 || bones != 52 || duration < 1000 || duration > 16000
          || goalFrames < 2 || goalFrames > 1000 || walkFrames != 61 || idleFrames != 121
          || sprintFrames != 61 || kickFrames != 61)
        throw new IOException("Full rig bounds");
      for (int p = 0; p < count; p++) {
        Part part = new Part();
        int n = data.getInt();
        if (n < 1 || n > 512)
          throw new IOException("Full texture path");
        byte[] text = new byte[n];
        data.get(text);
        part.texture = new String(text, "UTF-8");
        if (part.texture.contains("..") || !part.texture.startsWith("media/"))
          throw new IOException("Unsafe full texture");
        part.club = data.getInt() != 0;
        int nv = data.getInt(), ni = data.getInt();
        if (nv < 1 || nv > 65535 || ni < 3 || ni > 600000 || ni % 3 != 0)
          throw new IOException("Full topology");
        part.vertices = new float[nv * 16];
        for (int i = 0; i < part.vertices.length; i++) {
          float v = data.getFloat();
          if (!Float.isFinite(v))
            throw new IOException("Full vertex finite");
          part.vertices[i] = v;
        }
        for (int v = 0; v < nv; v++) {
          float sum = 0;
          for (int k = 0; k < 4; k++) {
            float bone = part.vertices[v * 16 + 8 + k], w = part.vertices[v * 16 + 12 + k];
            if (bone < 0 || bone >= bones || bone != (int) bone || w < 0 || w > 1.001f)
              throw new IOException("Full weights");
            sum += w;
          }
          if (Math.abs(sum - 1) > .001f)
            throw new IOException("Full weight sum");
        }
        part.indices = new short[ni];
        for (int i = 0; i < ni; i++) {
          int id = data.getShort() & 65535;
          if (id >= nv)
            throw new IOException("Full index");
          part.indices[i] = (short) id;
        }
        parts.add(part);
      }
      int length = (goalFrames + walkFrames + idleFrames + sprintFrames + kickFrames) * bones * 12;
      if (data.remaining() != length * 4)
        throw new IOException("Full motion length");
      motion = new float[length];
      data.asFloatBuffer().get(motion);
      for (float v : motion)
        if (!Float.isFinite(v))
          throw new IOException("Full pose finite");
      return this;
    } catch (BufferUnderflowException | IllegalArgumentException e) {
      throw new IOException("Truncated full rig", e);
    }
  }
}
