// UFG_MODIFIED_NOTICE: 20.14 asynchronous reveal loading and independent GLES surface lifecycle.
package org.libsdl.app;
import java.nio.ByteBuffer;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.opengl.GLSurfaceView;
import android.os.SystemClock;
import java.io.*;
import java.util.*;
import java.util.concurrent.*;
final class UFGRevealView extends GLSurfaceView {
  interface Listener {
    void ready(UFGRevealTimeline timeline);
    void failed();
  }
  final UFGRevealRenderer renderer;
  private final ExecutorService loader = Executors.newSingleThreadExecutor(r -> {
    Thread t = new Thread(r, "UFG reveal assets");
    t.setDaemon(true);
    return t;
  });
  private final Context context;
  private Listener listener;
  private int generation;
  private boolean foreground = true, busy;
  private final Runnable timeout = () -> checkTimeout();
  private void checkTimeout() {
    if (busy && renderer.timeline == null)
      failure("Stage preparation timeout");
  }
  UFGRevealView(Context context) {
    this(context, null);
  }
  UFGRevealView(Context context, UFGTrainingState training) {
    super(context);
    this.context = context;
    setEGLContextClientVersion(2);
    setEGLConfigChooser(8, 8, 8, 8, 24, 0);
    setZOrderMediaOverlay(true);
    setPreserveEGLContextOnPause(true);
    renderer = new UFGRevealRenderer(new UFGRevealRenderer.Events() {
      public void ready(int duration) {
        post(() -> {
          removeCallbacks(timeout);
          if (busy && listener != null) {
            if (!foreground)
              renderer.timeline.pause(SystemClock.uptimeMillis());
            listener.ready(renderer.timeline);
          }
        });
      }
      public void failure(String message) {
        post(() -> failure(message));
      }
    }, training);
    setRenderer(renderer);
    setRenderMode(RENDERMODE_WHEN_DIRTY);
    setVisibility(GONE);
    setFocusable(false);
    setClickable(false);
  }
  boolean busy() {
    return busy;
  }
  private static String text(InputStream input) throws IOException {
    try (InputStream in = input; ByteArrayOutputStream out = new ByteArrayOutputStream()) {
      byte[] b = new byte[8192];
      int n;
      while ((n = in.read(b)) != -1) out.write(b, 0, n);
      return new String(out.toByteArray(), "UTF-8");
    }
  }
  // 2027.46: players without their own model are shown on the same squad body as in the match
  // (ufg::SquadBodyFor, squadbody.hpp): Marcus for about one in ten, else Luka or Amir - the old shared "hammaga" body is no longer used.
  static String genericModel(int databaseID) {
    int h = databaseID * 0x85EBCA77;  // 2246822519u, 32-bit wrap like the C++ unsigned
    h ^= h >>> 15;
    int roll = Integer.remainderUnsigned(h, 100);
    return roll < 10 ? "squad_marcus" : roll < 55 ? "squad_luka" : "squad_amir";
  }
  void begin(UFGMobileModel.PlayerCard player, Listener callback) {
    if (busy)
      return;
    busy = true;
    listener = callback;
    final int ticket = ++generation;
    setVisibility(VISIBLE);
    setRenderMode(RENDERMODE_CONTINUOUSLY);
    postDelayed(timeout, 30000);
    loader.execute(() -> {
      UFGRevealRenderer.Prepared data = new UFGRevealRenderer.Prepared();
      data.textures = new HashMap<>();
      try {
        String kit = "media/objects/players/textures/kit_template.png";
        String[] clubs =
            text(context.getAssets().open("media/reveal/club_kits.tsv")).split("\\r?\\n");
        for (String row : clubs) {
          String[] t = row.split("\\t", -1);
          if (t.length == 2 && t[0].equals(player.clubCode)) {
            kit = t[1];
            break;
          }
        }
        String model = player.model.isEmpty() || player.model.equals("hammaga")
            ? genericModel(player.id)
            : player.model;
        stageModel = model;
        data.asset = UFGRevealAsset.load(path -> context.getAssets().open(path), model, kit);
        for (UFGRevealAsset.Part part : data.asset.parts) {
          String path = part.club && part.texture.contains("_clubkit_") ? kit : part.texture;
          if (data.textures.containsKey(path))
            continue;
          BitmapFactory.Options options = new BitmapFactory.Options();
          try (InputStream in = context.getAssets().open(path)) {
            options.inJustDecodeBounds = true;
            BitmapFactory.decodeStream(in, null, options);
          }
          int sample = 1;
          while (Math.max(options.outWidth, options.outHeight) / sample > 1024) sample *= 2;
          options.inJustDecodeBounds = false;
          options.inSampleSize = sample;
          options.inPreferredConfig = Bitmap.Config.ARGB_8888;
          try (InputStream in = context.getAssets().open(path)) {
            Bitmap bitmap = BitmapFactory.decodeStream(in, null, options);
            if (bitmap == null)
              throw new IOException("Invalid reveal texture");
            data.textures.put(path, bitmap);
          }
        }
        try {
          dressKits(data, kit);
        } catch (Throwable dressing) {
          // 2027.25: never lose the stage over the kit: it shows the model's neutral fabric.
          android.util.Log.w("UFGReveal", "Kit dressing skipped: " + dressing);
        }
        data.vertex = text(context.getAssets().open(
            renderer.training == null ? "media/reveal/stage.vert" : "media/reveal/training.vert"));
        data.fragment = text(context.getAssets().open("media/reveal/stage.frag"));
        data.backgroundVertex = text(context.getAssets().open("media/reveal/background.vert"));
        data.backgroundFragment = text(
            context.getAssets().open(renderer.training == null ? "media/reveal/background.frag"
                                                               : "media/reveal/training.frag"));
        if (renderer.training != null)
          data.fragment =
              data.fragment
                  .replace("normalize(vec3(-2.3,3.5,4.5)-world)", "normalize(vec3(-.4,.9,-.4))")
                  .replace("normalize(vec3(2.,2.,2.)-world)", "normalize(vec3(.6,.7,.3))")
                  .replace("normalize(vec3(-2.,4.,4.)-world)", "normalize(vec3(-.4,.9,-.4))");
        if (data.asset.bones == 52)
          data.vertex = data.vertex.replace("skin[13]", "skin[52]")
                            .replace("vec3 bones,weights", "vec4 bones,weights")
                            .replace("skin[int(bones.z)]*weights.z;",
                                "skin[int(bones.z)]*weights.z+skin[int(bones.w)]*weights.w;");
        post(() -> {
          if (ticket != generation || !busy) {
            dispose(data);
            return;
          }
          queueEvent(() -> renderer.prepare(data));
          requestRender();
        });
      } catch (Throwable error) {
        // 2027.25: Throwable, not Exception - an OutOfMemoryError on this executor thread was
        // uncaught and Android closed the whole game (the stage "threw to the home screen").
        dispose(data);
        post(() -> {
          if (ticket == generation && busy)
            failure(error.toString());
        });
      }
    });
  }
  /** The kit map read into one exact-size array (the header gives the size): no growing
   *  buffer and copy - that doubled a 6 MB map on the heap. */
  private static ByteBuffer kitMap(InputStream input) throws IOException {
    try (DataInputStream in = new DataInputStream(input)) {
      byte[] head = new byte[16];
      in.readFully(head);
      ByteBuffer h = ByteBuffer.wrap(head).order(java.nio.ByteOrder.LITTLE_ENDIAN);
      int w = h.getInt(8), hh = h.getInt(12);
      if (w <= 0 || hh <= 0 || w > 2048 || hh > 2048)
        throw new IOException("Kit map size");
      byte[] all = new byte[16 + w * hh * 6];
      System.arraycopy(head, 0, all, 0, 16);
      in.readFully(all, 16, all.length - 16);
      return ByteBuffer.wrap(all);
    }
  }
  /** Pixels of a bitmap, at most {@code limit} px on the longer side (the stage kit is 512). */
  private static UFGKitDresser.Image pixels(Bitmap bitmap, int limit) {
    Bitmap source = bitmap;
    int longest = Math.max(bitmap.getWidth(), bitmap.getHeight());
    if (longest > limit)
      source = Bitmap.createScaledBitmap(bitmap, Math.max(1, bitmap.getWidth() * limit / longest),
          Math.max(1, bitmap.getHeight() * limit / longest), true);
    int[] argb = new int[source.getWidth() * source.getHeight()];
    source.getPixels(argb, 0, source.getWidth(), 0, 0, source.getWidth(), source.getHeight());
    UFGKitDresser.Image image = new UFGKitDresser.Image(source.getWidth(), source.getHeight(), argb);
    if (source != bitmap)
      source.recycle();
    return image;
  }
  static final int STAGE_KIT = 512;
  // 2027.21: the stage dresses every kit with a .kitmap in the club kit, exactly as the match does
  // (the models showed their neutral source fabric, and a club without a kit image the green
  // placeholder grid). The raw shirt-number atlas is not drawn: only the match fills it in.
  private void dressKits(UFGRevealRenderer.Prepared data, String kitPath) throws IOException {
    UFGKitDresser.Image kit = null;
    for (java.util.Iterator<UFGRevealAsset.Part> it = data.asset.parts.iterator(); it.hasNext();) {
      UFGRevealAsset.Part part = it.next();
      if (part.texture.contains("ufg_numbers")) {
        it.remove();
        continue;
      }
      int dot = part.texture.lastIndexOf('.');
      if (dot < 0 || !(part.texture.contains("_kit_") || part.texture.contains("_clubkit_")))
        continue;
      ByteBuffer map;
      try {
        map = kitMap(context.getAssets().open(part.texture.substring(0, dot) + ".kitmap"));
      } catch (IOException missing) {
        continue;  // no kit map: drawn as before
      }
      if (kit == null) {
        if (kitPath.endsWith("kit_template.png")) {
          int[] white = new int[64 * 64];
          java.util.Arrays.fill(white, 0xFFE8E8E6);  // no club image: a plain white kit
          kit = new UFGKitDresser.Image(64, 64, white);
        } else {
          Bitmap image = data.textures.get(kitPath);
          if (image == null) {
            BitmapFactory.Options options = new BitmapFactory.Options();
            options.inPreferredConfig = Bitmap.Config.ARGB_8888;
            options.inSampleSize = 2;  // club kits are 1024: the stage kit is 512
            try (InputStream in = context.getAssets().open(kitPath)) {
              image = BitmapFactory.decodeStream(in, null, options);
            }
            if (image == null)
              throw new IOException("Invalid club kit");
            kit = pixels(image, STAGE_KIT);
            image.recycle();
          } else
            kit = pixels(image, STAGE_KIT);
        }
      }
      Bitmap own = data.textures.get(part.texture);
      UFGKitDresser.Image model = own != null ? pixels(own, STAGE_KIT) : kit;
      UFGKitDresser.Image dressed =
          UFGKitDresser.dress(map, kit, model, kitPath.hashCode(), STAGE_KIT);
      map = null;
      String key = "ufg_dressed/" + part.texture.substring(0, dot).replace("_clubkit_", "_dressed_");
      if (!data.textures.containsKey(key))
        data.textures.put(key, Bitmap.createBitmap(dressed.argb, dressed.width, dressed.height,
                                   Bitmap.Config.ARGB_8888));
      part.texture = key;
      part.club = false;
    }
  }
  private static void dispose(UFGRevealRenderer.Prepared data) {
    if (data != null && data.textures != null)
      for (Bitmap bitmap : data.textures.values())
        if (bitmap != null && !bitmap.isRecycled())
          bitmap.recycle();
  }
  private String stageModel = "";
  private void failure(String reason) {
    android.util.Log.e("UFGReveal", reason);
    // 2027.45: keep the reason for the report offered at the next start.
    UFGCrashReport.note(context, "model=" + stageModel + " gpu=" + renderer.gpu + " "
        + renderer.fallbackReason + " -> " + reason);
    Listener callback = listener;
    finish();
    if (callback != null)
      callback.failed();
  }
  void finish() {
    ++generation;
    busy = false;
    listener = null;
    removeCallbacks(timeout);
    setRenderMode(RENDERMODE_WHEN_DIRTY);
    setVisibility(GONE);
    queueEvent(() -> {
      android.util.Log.i("UFGReveal",
          "frames=" + renderer.frameCount + " over25ms=" + renderer.slowFrames
              + " maxMs=" + renderer.maxFrame);
      UFGRevealRenderer.Prepared old = renderer.prepared;
      renderer.finish();
      dispose(old);
    });
  }
  void suspend() {
    foreground = false;
    renderer.paused = true;
    renderer.resetFrameClock();
    if (renderer.training != null)
      renderer.training.stop();
    if (renderer.timeline != null)
      renderer.timeline.pause(SystemClock.uptimeMillis());
    onPause();
  }
  void resumeStage() {
    foreground = true;
    if (renderer.timeline != null)
      renderer.timeline.resume(SystemClock.uptimeMillis());
    renderer.resetFrameClock();
    renderer.paused = false;
    onResume();
  }
  void close() {
    finish();
    loader.shutdownNow();
  }
  @Override
  public boolean onTouchEvent(android.view.MotionEvent event) {
    return busy;
  }
}
