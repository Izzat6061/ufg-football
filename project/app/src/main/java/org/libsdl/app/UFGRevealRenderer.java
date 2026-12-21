// UFG_MODIFIED_NOTICE: 20.14 isolated one-character stage, reusable GPU buffers and lighting.
package org.libsdl.app;
import android.graphics.Bitmap;
import android.opengl.*;
import android.os.SystemClock;
import java.nio.*;
import java.util.*;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;
final class UFGRevealRenderer implements GLSurfaceView.Renderer {
  interface Events {
    void ready(int duration);
    void failure(String message);
  }
  static final class Prepared {
    UFGRevealAsset asset;
    Map<String, Bitmap> textures;
    String vertex, fragment, backgroundVertex, backgroundFragment;
  }
  static final class Mesh {
    int vertex, index, texture, count;
    // 2027.45 CPU skinning: posed positions + normals, uploaded every frame.
    int skinned;
    float[] posed;
    FloatBuffer upload;
  }
  final Events events;
  Prepared prepared;
  UFGRevealTimeline timeline;
  volatile boolean paused;
  final ArrayList<Mesh> meshes = new ArrayList<>();
  final ArrayList<Integer> textures = new ArrayList<>();
  final HashMap<String, Integer> modelUniforms = new HashMap<>(), bgUniforms = new HashMap<>();
  final float[] pose = new float[624], skin = new float[832], projection = new float[16],
                view = new float[16], vp = new float[16], inverse = new float[16],
                eye = new float[3];
  final UFGTrainingState training;
  private long trainingFrame;
  private int practiceProgram, goalsBuffer, sphereBuffer, sphereCount, goalsCount, practiceVP,
      practiceObject, practiceTint, practiceBall;
  int modelProgram, bgProgram, width = 1, height = 1, quad;
  boolean context, installed;
  // 2027.45: the GPU cannot hold the bone palette (52-bone models need ~212 vertex uniform
  // vectors; OpenGL ES only guarantees 128) - the CPU poses the vertices instead.
  boolean cpuSkin;
  String fallbackReason = "";
  volatile long lastFrame;
  int frameCount, slowFrames;
  float maxFrame;
  UFGRevealRenderer(Events events) {
    this(events, null);
  }
  UFGRevealRenderer(Events events, UFGTrainingState training) {
    this.events = events;
    this.training = training;
  }
  private static int compile(int kind, String text) {
    int s = GLES20.glCreateShader(kind);
    GLES20.glShaderSource(s, text);
    GLES20.glCompileShader(s);
    int[] ok = new int[1];
    GLES20.glGetShaderiv(s, GLES20.GL_COMPILE_STATUS, ok, 0);
    if (ok[0] == 0)
      throw new IllegalStateException(GLES20.glGetShaderInfoLog(s));
    return s;
  }
  private static int program(String vert, String frag) {
    int p = GLES20.glCreateProgram(), v = compile(GLES20.GL_VERTEX_SHADER, vert),
        f = compile(GLES20.GL_FRAGMENT_SHADER, frag);
    GLES20.glAttachShader(p, v);
    GLES20.glAttachShader(p, f);
    GLES20.glLinkProgram(p);
    GLES20.glDeleteShader(v);
    GLES20.glDeleteShader(f);
    int[] ok = new int[1];
    GLES20.glGetProgramiv(p, GLES20.GL_LINK_STATUS, ok, 0);
    if (ok[0] == 0)
      throw new IllegalStateException(GLES20.glGetProgramInfoLog(p));
    return p;
  }
  /** The stage/practice vertex shader without the bone palette (vertices arrive posed). */
  static String staticVertex(String source) {
    String out = source.replaceAll("uniform mat4 skin\\[\\d+\\],vp;", "uniform mat4 vp;")
                     .replaceAll("mat4 s=skin\\[[^;]*;", "mat4 s=mat4(1.);");
    if (out.contains("skin["))
      throw new IllegalStateException("Stage shader layout changed: no static variant");
    return out;
  }
  /** The palette of skinPalette() applied on the CPU: same affine blend as stage.vert. */
  static void poseVertices(float[] v, int stride, int influences, float[] skin, float[] out) {
    int n = v.length / stride;
    for (int k = 0, o = 0; k < n; k++, o += 6) {
      int base = k * stride;
      float x = v[base], y = v[base + 1], z = v[base + 2];
      float nx = v[base + 3], ny = v[base + 4], nz = v[base + 5];
      float px = 0, py = 0, pz = 0, qx = 0, qy = 0, qz = 0;
      for (int b = 0; b < influences; b++) {
        float w = v[base + 8 + influences + b];
        if (w == 0)
          continue;
        int m = ((int) v[base + 8 + b]) * 16;
        px += (skin[m] * x + skin[m + 4] * y + skin[m + 8] * z + skin[m + 12]) * w;
        py += (skin[m + 1] * x + skin[m + 5] * y + skin[m + 9] * z + skin[m + 13]) * w;
        pz += (skin[m + 2] * x + skin[m + 6] * y + skin[m + 10] * z + skin[m + 14]) * w;
        qx += (skin[m] * nx + skin[m + 4] * ny + skin[m + 8] * nz) * w;
        qy += (skin[m + 1] * nx + skin[m + 5] * ny + skin[m + 9] * nz) * w;
        qz += (skin[m + 2] * nx + skin[m + 6] * ny + skin[m + 10] * nz) * w;
      }
      float len = (float) Math.sqrt(qx * qx + qy * qy + qz * qz);
      if (len < 1e-6f)
        len = 1;
      out[o] = px;
      out[o + 1] = py;
      out[o + 2] = pz;
      out[o + 3] = qx / len;
      out[o + 4] = qy / len;
      out[o + 5] = qz / len;
    }
  }
  private void uploadPosed() {
    if (!cpuSkin)
      return;
    for (int i = 0; i < meshes.size(); i++) {
      Mesh m = meshes.get(i);
      UFGRevealAsset.Part part = prepared.asset.parts.get(i);
      poseVertices(part.vertices, prepared.asset.stride, prepared.asset.influences, skin, m.posed);
      m.upload.position(0);
      m.upload.put(m.posed).position(0);
      GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, m.skinned);
      GLES20.glBufferData(GLES20.GL_ARRAY_BUFFER, m.posed.length * 4, m.upload, GLES20.GL_STREAM_DRAW);
    }
  }
  static FloatBuffer floats(float[] values) {
    FloatBuffer b =
        ByteBuffer.allocateDirect(values.length * 4).order(ByteOrder.nativeOrder()).asFloatBuffer();
    b.put(values).position(0);
    return b;
  }
  void prepare(Prepared data) {
    prepared = data;
    if (context)
      install();
  }
  String gpu = "";
  public void onSurfaceCreated(GL10 unused, EGLConfig config) {
    context = true;
    try {
      int[] limit = new int[1];
      GLES20.glGetIntegerv(GLES20.GL_MAX_VERTEX_UNIFORM_VECTORS, limit, 0);
      gpu = GLES20.glGetString(GLES20.GL_RENDERER) + " / " + GLES20.glGetString(GLES20.GL_VERSION)
          + " / vertex uniform vectors " + limit[0];
    } catch (Throwable ignored) {
      gpu = "?";
    }
    installed = false;
    meshes.clear();
    textures.clear();
    modelUniforms.clear();
    bgUniforms.clear();
    modelProgram = bgProgram = quad = 0;
    if (prepared != null)
      install();
  }
  public void onSurfaceChanged(GL10 unused, int w, int h) {
    width = Math.max(1, w);
    height = Math.max(1, h);
    GLES20.glViewport(0, 0, width, height);
  }
  private void install() {
    try {
      if (installed)
        releaseGpu();
      int[] limit = new int[1];
      GLES20.glGetIntegerv(GLES20.GL_MAX_VERTEX_UNIFORM_VECTORS, limit, 0);
      int needed = prepared.asset.bones * 4 + 16;  // palette + vp + actor/scalars, with margin
      cpuSkin = limit[0] > 0 && limit[0] < needed;
      String vertexSource = prepared.vertex;
      if (cpuSkin) {
        fallbackReason = "cpu skinning: " + limit[0] + " vertex uniform vectors < " + needed;
        android.util.Log.i("UFGReveal", fallbackReason);
        vertexSource = staticVertex(prepared.vertex);
      }
      try {
        modelProgram = program(vertexSource, prepared.fragment);
      } catch (IllegalStateException linkError) {
        // Some drivers report enough uniforms and still refuse the palette: pose on the CPU.
        if (cpuSkin)
          throw linkError;
        cpuSkin = true;
        fallbackReason = "cpu skinning after GPU refused the palette: " + linkError.getMessage();
        android.util.Log.w("UFGReveal", fallbackReason);
        modelProgram = program(staticVertex(prepared.vertex), prepared.fragment);
      }
      bgProgram = program(prepared.backgroundVertex, prepared.backgroundFragment);
      int[] id = new int[1];
      GLES20.glGenBuffers(1, id, 0);
      quad = id[0];
      GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, quad);
      GLES20.glBufferData(GLES20.GL_ARRAY_BUFFER, 32,
          floats(new float[] {-1, -1, 1, -1, -1, 1, 1, 1}), GLES20.GL_STATIC_DRAW);
      HashMap<String, Integer> loaded = new HashMap<>();
      for (UFGRevealAsset.Part part : prepared.asset.parts) {
        Mesh m = new Mesh();
        GLES20.glGenBuffers(1, id, 0);
        m.vertex = id[0];
        GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, m.vertex);
        GLES20.glBufferData(GLES20.GL_ARRAY_BUFFER, part.vertices.length * 4, floats(part.vertices),
            GLES20.GL_STATIC_DRAW);
        GLES20.glGenBuffers(1, id, 0);
        m.index = id[0];
        GLES20.glBindBuffer(GLES20.GL_ELEMENT_ARRAY_BUFFER, m.index);
        ShortBuffer indices = ByteBuffer.allocateDirect(part.indices.length * 2)
                                  .order(ByteOrder.nativeOrder())
                                  .asShortBuffer();
        indices.put(part.indices).position(0);
        GLES20.glBufferData(GLES20.GL_ELEMENT_ARRAY_BUFFER, part.indices.length * 2, indices,
            GLES20.GL_STATIC_DRAW);
        m.count = part.indices.length;
        if (cpuSkin) {
          GLES20.glGenBuffers(1, id, 0);
          m.skinned = id[0];
          int n = part.vertices.length / prepared.asset.stride;
          m.posed = new float[n * 6];
          m.upload = ByteBuffer.allocateDirect(n * 24).order(ByteOrder.nativeOrder()).asFloatBuffer();
        }
        String path =
            part.club && part.texture.contains("_clubkit_") ? prepared.asset.kit : part.texture;
        if (!loaded.containsKey(path)) {
          Bitmap bitmap = prepared.textures.get(path);
          if (bitmap == null)
            throw new IllegalStateException("Missing stage texture");
          GLES20.glGenTextures(1, id, 0);
          loaded.put(path, id[0]);
          textures.add(id[0]);
          GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, id[0]);
          GLUtils.texImage2D(GLES20.GL_TEXTURE_2D, 0, bitmap, 0);
          GLES20.glGenerateMipmap(GLES20.GL_TEXTURE_2D);
          GLES20.glTexParameteri(
              GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_MIN_FILTER, GLES20.GL_LINEAR_MIPMAP_LINEAR);
          GLES20.glTexParameteri(
              GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_MAG_FILTER, GLES20.GL_LINEAR);
          GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_WRAP_S,
              UFGRevealTexturePolicy.repeats(prepared.asset, path, 0) ? GLES20.GL_REPEAT
                                                                      : GLES20.GL_CLAMP_TO_EDGE);
          GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_WRAP_T,
              UFGRevealTexturePolicy.repeats(prepared.asset, path, 1) ? GLES20.GL_REPEAT
                                                                      : GLES20.GL_CLAMP_TO_EDGE);
        }
        m.texture = loaded.get(path);
        meshes.add(m);
      }
      int error = GLES20.glGetError();
      if (error != 0)
        throw new IllegalStateException("Stage upload GL " + error);
      if (training != null)
        installPractice();
      installed = true;
      if (timeline == null) {
        timeline = new UFGRevealTimeline(prepared.asset.duration);
        timeline.start(SystemClock.uptimeMillis());
        frameCount = slowFrames = 0;
        lastFrame = trainingFrame = 0;
        maxFrame = 0;
        events.ready(prepared.asset.duration);
      }
    } catch (Throwable e) {  // 2027.25: an Error here must not close the game
      installed = false;
      events.failure(e.toString());
    }
  }
  private int u(int p, String name) {
    HashMap<String, Integer> map = p == modelProgram ? modelUniforms : bgUniforms;
    Integer cached = map.get(name);
    if (cached != null)
      return cached;
    int location = GLES20.glGetUniformLocation(p, name);
    map.put(name, location);
    return location;
  }
  private void attr(int p, String name, int count, int stride, int offset) {
    int at = GLES20.glGetAttribLocation(p, name);
    if (at >= 0) {
      GLES20.glEnableVertexAttribArray(at);
      GLES20.glVertexAttribPointer(at, count, GLES20.GL_FLOAT, false, stride, offset);
    }
  }
  public void onDrawFrame(GL10 unused) {
    GLES20.glClearColor(0, 0, 0, 1);
    GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT | GLES20.GL_DEPTH_BUFFER_BIT);
    if (!installed || timeline == null || paused)
      return;
    // 2027.39: the stage frame ran outside any guard - one exception on the GL thread (a pose,
    // a driver error) closed the whole game when a player was bought or previewed. Now the
    // stage closes and the purchase stays.
    try {
      drawFrame();
    } catch (Throwable e) {
      installed = false;
      android.util.Log.e("UFGReveal", "Stage frame", e);
      events.failure("Stage frame: " + e);
    }
  }
  private void drawFrame() {
    if (training != null) {
      drawPractice();
      return;
    }
    long now = SystemClock.uptimeMillis();
    int t = timeline.elapsed(now);
    float progress = timeline.walkProgress(t), distance = -3.3f * (1 - progress),
          light = timeline.stageLight(t);
    // Subtle lateral drift; the entrance stays front-facing and the full body fits.
    eye[0] =
        .13f * (1 - UFGRevealTimeline.ease(2900, 4400, t)) + .055f * (float) Math.sin(t * .00024);
    eye[1] = 1.27f;
    eye[2] = 5.15f - .28f * UFGRevealTimeline.ease(6500, 9000, t);
    Matrix.perspectiveM(projection, 0, 29f, (float) width / height, .1f, 50f);
    Matrix.setLookAtM(view, 0, eye[0], eye[1], eye[2], 0, 1.03f, 0, 0, 1, 0);
    Matrix.multiplyMM(vp, 0, projection, 0, view, 0);
    Matrix.invertM(inverse, 0, vp, 0);
    GLES20.glDisable(GLES20.GL_DEPTH_TEST);
    GLES20.glDisable(GLES20.GL_BLEND);
    GLES20.glUseProgram(bgProgram);
    GLES20.glUniformMatrix4fv(u(bgProgram, "inverseVP"), 1, false, inverse, 0);
    GLES20.glUniform3fv(u(bgProgram, "eye"), 1, eye, 0);
    GLES20.glUniform1f(u(bgProgram, "clock"), t * .001f);
    GLES20.glUniform1f(u(bgProgram, "light"), light);
    GLES20.glUniform1f(u(bgProgram, "distanceZ"), distance);
    GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, quad);
    attr(bgProgram, "position", 2, 8, 0);
    GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP, 0, 4);
    if (t >= UFGRevealTimeline.STAGE) {
      prepared.asset.palette(timeline, t, pose);
      skinPalette();
      uploadPosed();
      GLES20.glUseProgram(modelProgram);
      GLES20.glUniformMatrix4fv(u(modelProgram, "vp"), 1, false, vp, 0);
      GLES20.glUniformMatrix4fv(u(modelProgram, "skin[0]"), prepared.asset.bones, false, skin, 0);
      GLES20.glUniform3fv(u(modelProgram, "eye"), 1, eye, 0);
      GLES20.glUniform1f(u(modelProgram, "light"), light);
      GLES20.glUniform1f(u(modelProgram, "distanceZ"), distance);
      GLES20.glUniform1i(u(modelProgram, "albedo"), 0);
      GLES20.glEnable(GLES20.GL_BLEND);
      GLES20.glBlendFunc(GLES20.GL_SRC_ALPHA, GLES20.GL_ONE_MINUS_SRC_ALPHA);
      GLES20.glEnable(GLES20.GL_DEPTH_TEST);
      GLES20.glDisable(GLES20.GL_CULL_FACE);
      for (int pass = 0; pass < 2; pass++) {
        GLES20.glUniform1f(u(modelProgram, "mirror"), pass == 0 ? 1 : 0);
        if (pass == 1)
          GLES20.glClear(GLES20.GL_DEPTH_BUFFER_BIT);
        drawCharacter();
      }
    }
    if (lastFrame != 0 && t >= 3000 && t < timeline.shut) {
      float delta = now - lastFrame;
      maxFrame = Math.max(maxFrame, delta);
      if (delta > 25)
        slowFrames++;
      frameCount++;
    }
    lastFrame = now;
  }
  private void skinPalette() {
    for (int i = 0; i < prepared.asset.bones; i++) {
      int from = i * 12, to = i * 16;
      for (int c = 0; c < 4; c++) {
        for (int r = 0; r < 3; r++) skin[to + c * 4 + r] = pose[from + c * 3 + r];
        skin[to + c * 4 + 3] = c == 3 ? 1 : 0;
      }
    }
  }
  private void drawCharacter() {
    int stride = prepared.asset.stride * 4, count = prepared.asset.influences;
    for (Mesh m : meshes) {
      GLES20.glBindBuffer(GLES20.GL_ELEMENT_ARRAY_BUFFER, m.index);
      if (cpuSkin) {
        GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, m.skinned);
        attr(modelProgram, "position", 3, 24, 0);
        attr(modelProgram, "normal", 3, 24, 12);
        GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, m.vertex);
        attr(modelProgram, "uv", 2, stride, 24);
      } else {
        GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, m.vertex);
        attr(modelProgram, "position", 3, stride, 0);
        attr(modelProgram, "normal", 3, stride, 12);
        attr(modelProgram, "uv", 2, stride, 24);
        attr(modelProgram, "bones", count, stride, 32);
        attr(modelProgram, "weights", count, stride, (8 + count) * 4);
      }
      GLES20.glActiveTexture(GLES20.GL_TEXTURE0);
      GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, m.texture);
      GLES20.glDrawElements(GLES20.GL_TRIANGLES, m.count, GLES20.GL_UNSIGNED_SHORT, 0);
    }
  }
  private void installPractice() {
    practiceProgram = program(
        "attribute vec3 position,normal;uniform mat4 vp;uniform vec4 object;varying vec3 n;void main(){n=normal;gl_Position=vp*vec4(position*object.w+object.xyz,1.);}",
        "precision highp float;varying vec3 n;uniform vec4 tint;uniform float ball;void main(){vec3 N=normalize(n+vec3(0.,.0001,0.));float pattern=step(.42,sin(atan(N.z,N.x)*5.)*cos(asin(N.y)*5.));vec3 color=mix(tint.rgb,mix(vec3(.92),vec3(.04),pattern),ball);gl_FragColor=vec4(color*(.65+.35*max(0.,dot(N,normalize(vec3(-.4,1.,.4))))),tint.a);}");
    practiceVP = GLES20.glGetUniformLocation(practiceProgram, "vp");
    practiceObject = GLES20.glGetUniformLocation(practiceProgram, "object");
    practiceTint = GLES20.glGetUniformLocation(practiceProgram, "tint");
    practiceBall = GLES20.glGetUniformLocation(practiceProgram, "ball");
    int[] id = new int[1];
    float[] sphere = UFGTrainingGeometry.sphere();
    sphereCount = sphere.length / 6;
    GLES20.glGenBuffers(1, id, 0);
    sphereBuffer = id[0];
    GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, sphereBuffer);
    GLES20.glBufferData(
        GLES20.GL_ARRAY_BUFFER, sphere.length * 4, floats(sphere), GLES20.GL_STATIC_DRAW);
    float[] goals = UFGTrainingGeometry.goals();
    goalsCount = goals.length / 3;
    GLES20.glGenBuffers(1, id, 0);
    goalsBuffer = id[0];
    GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, goalsBuffer);
    GLES20.glBufferData(
        GLES20.GL_ARRAY_BUFFER, goals.length * 4, floats(goals), GLES20.GL_STATIC_DRAW);
  }
  private void drawPractice() {
    long now = SystemClock.uptimeMillis();
    if (trainingFrame != 0) {
      float delta = now - trainingFrame;
      training.advance(delta * .001f);
      frameCount++;
      if (delta > 25)
        slowFrames++;
      maxFrame = Math.max(maxFrame, delta);
    }
    trainingFrame = now;
    eye[0] = training.cameraX - 6;
    eye[1] = 6;
    eye[2] = training.cameraZ - 10;
    Matrix.perspectiveM(projection, 0, 47f, (float) width / height, .1f, 180);
    Matrix.setLookAtM(
        view, 0, eye[0], eye[1], eye[2], training.cameraX, 1, training.cameraZ + 2, 0, 1, 0);
    Matrix.multiplyMM(vp, 0, projection, 0, view, 0);
    Matrix.invertM(inverse, 0, vp, 0);
    GLES20.glDisable(GLES20.GL_DEPTH_TEST);
    GLES20.glDisable(GLES20.GL_BLEND);
    GLES20.glUseProgram(bgProgram);
    GLES20.glUniformMatrix4fv(u(bgProgram, "inverseVP"), 1, false, inverse, 0);
    GLES20.glUniform3fv(u(bgProgram, "eye"), 1, eye, 0);
    GLES20.glUniform4f(
        u(bgProgram, "actors"), training.x, training.z, training.ballX, training.ballZ);
    GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, quad);
    attr(bgProgram, "position", 2, 8, 0);
    GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP, 0, 4);
    prepared.asset.trainingPalette(training, pose);
    skinPalette();
    uploadPosed();
    GLES20.glEnable(GLES20.GL_DEPTH_TEST);
    GLES20.glDisable(GLES20.GL_CULL_FACE);
    GLES20.glEnable(GLES20.GL_BLEND);
    GLES20.glBlendFunc(GLES20.GL_SRC_ALPHA, GLES20.GL_ONE_MINUS_SRC_ALPHA);
    GLES20.glUseProgram(modelProgram);
    GLES20.glUniformMatrix4fv(u(modelProgram, "vp"), 1, false, vp, 0);
    GLES20.glUniformMatrix4fv(u(modelProgram, "skin[0]"), prepared.asset.bones, false, skin, 0);
    GLES20.glUniform3fv(u(modelProgram, "eye"), 1, eye, 0);
    GLES20.glUniform1f(u(modelProgram, "light"), 1);
    GLES20.glUniform1f(u(modelProgram, "mirror"), 0);
    GLES20.glUniform4f(u(modelProgram, "actor"), training.x, training.z,
        (float) Math.sin(training.heading), (float) Math.cos(training.heading));
    GLES20.glUniform1i(u(modelProgram, "albedo"), 0);
    drawCharacter();
    GLES20.glUseProgram(practiceProgram);
    GLES20.glUniformMatrix4fv(practiceVP, 1, false, vp, 0);
    GLES20.glUniform4f(
        practiceObject, training.ballX, training.ballY, training.ballZ, UFGTrainingState.RADIUS);
    GLES20.glUniform4f(practiceTint, 1, 1, 1, 1);
    GLES20.glUniform1f(practiceBall, 1);
    GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, sphereBuffer);
    attr(practiceProgram, "position", 3, 24, 0);
    attr(practiceProgram, "normal", 3, 24, 12);
    GLES20.glDrawArrays(GLES20.GL_TRIANGLES, 0, sphereCount);
    GLES20.glUniform4f(practiceObject, 0, 0, 0, 1);
    GLES20.glUniform4f(practiceTint, .88f, .94f, .94f, .65f);
    GLES20.glUniform1f(practiceBall, 0);
    GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, goalsBuffer);
    attr(practiceProgram, "position", 3, 12, 0);
    int n = GLES20.glGetAttribLocation(practiceProgram, "normal");
    GLES20.glDisableVertexAttribArray(n);
    GLES20.glVertexAttrib3f(n, 0, 1, 0);
    GLES20.glLineWidth(2);
    GLES20.glDrawArrays(GLES20.GL_LINES, 0, goalsCount);
  }
  void resetFrameClock() {
    lastFrame = trainingFrame = 0;
  }
  void releaseGpu() {
    for (Mesh m : meshes) GLES20.glDeleteBuffers(3, new int[] {m.vertex, m.index, m.skinned}, 0);
    for (int id : textures) GLES20.glDeleteTextures(1, new int[] {id}, 0);
    if (quad != 0)
      GLES20.glDeleteBuffers(1, new int[] {quad}, 0);
    if (modelProgram != 0)
      GLES20.glDeleteProgram(modelProgram);
    if (bgProgram != 0)
      GLES20.glDeleteProgram(bgProgram);
    meshes.clear();
    textures.clear();
    modelUniforms.clear();
    bgUniforms.clear();
    installed = false;
  }
  void finish() {
    releaseGpu();
    if (practiceProgram != 0)
      GLES20.glDeleteProgram(practiceProgram);
    GLES20.glDeleteBuffers(2, new int[] {goalsBuffer, sphereBuffer}, 0);
    practiceProgram = goalsBuffer = sphereBuffer = 0;
    prepared = null;
    timeline = null;
  }
}
