// UFG_MODIFIED_NOTICE: UFG Football 2027 trailer recorder, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.media.MediaCodec;
import android.media.MediaCodecInfo;
import android.media.MediaExtractor;
import android.media.MediaFormat;
import android.media.MediaMuxer;
import android.media.MediaScannerConnection;
import android.net.Uri;
import android.opengl.EGL14;
import android.opengl.EGLConfig;
import android.opengl.EGLContext;
import android.opengl.EGLDisplay;
import android.opengl.EGLExt;
import android.opengl.EGLSurface;
import android.opengl.GLES30;
import android.opengl.GLUtils;
import android.os.Build;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.os.ParcelFileDescriptor;
import android.os.StatFs;
import android.provider.MediaStore;
import android.util.Log;
import android.view.Surface;
import java.io.File;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/**
 * 2027.57: the trailer as a video in the gallery. The film is drawn frame by frame, each exactly
 * 1/60 s after the last, and the next one is only drawn when this one is in the encoder: the video
 * runs at an even 60 frames a second however long the phone needs for a frame. The picture is the
 * frame of the game itself (copied on the graphics card), the titles come from UFGTrailerFilm and
 * the sound is the track of the film.
 *
 * begin() and cancel() are called on the UI thread, frame() on the game's render thread with its
 * OpenGL context current; one lock guards both. The encoder's output is written by a third thread,
 * so a slow disk never blocks a drawn frame for good.
 */
final class UFGFilmRecorder {
  static final int WIDTH = 1920, HEIGHT = 1080, BIT_RATE = 24_000_000;
  /** What a finished video needs, with room for the system. */
  static final long NEEDED_BYTES = 420L * 1024 * 1024;
  private static final String TAG = "UFGFilmRecorder", ALBUM = "UFG Football 27";
  private static final int EGL_RECORDABLE_ANDROID = 0x3142, EGL_OPENGL_ES3_BIT = 0x40;

  interface Listener {
    /** On the UI thread, once: the address of the video, or why there is none. */
    void done(Uri video, String error);
  }
  private static volatile UFGFilmRecorder current;

  private final Context context;
  private final Listener listener;
  private final UFGTrailerFilm film;
  private final Handler main = new Handler(Looper.getMainLooper());
  private boolean started, closed;
  private int written;
  // the file
  private Uri uri;
  private File file;
  private ParcelFileDescriptor descriptor;
  private MediaMuxer muxer;
  // the encoder
  private MediaCodec codec;
  private Surface input;
  private Writer writer;
  // OpenGL: its own context, sharing textures with the game's
  private EGLDisplay display = EGL14.EGL_NO_DISPLAY;
  private EGLContext own = EGL14.EGL_NO_CONTEXT;
  private EGLSurface target = EGL14.EGL_NO_SURFACE;
  private int picture, pictureW, pictureH, layer, program, encode;
  private boolean pictureLinear;  // the texture gives linear light: the shader encodes it for the video
  private FloatBuffer quad;
  private Bitmap titles;
  private Canvas titleCanvas;
  private UFGCanvasSurface titleSurface;

  private UFGFilmRecorder(Context context, UFGTrailerFilm film, Listener listener) {
    this.context = context.getApplicationContext();
    this.film = film;
    this.listener = listener;
  }
  /** Before the film starts. Returns null when recording can begin, else what is in the way. */
  static String begin(Context context, UFGTrailerFilm film, Listener listener) {
    cancel(null);
    try {
      final long free = new StatFs(Environment.getExternalStorageDirectory().getPath()).getAvailableBytes();
      if (free < NEEDED_BYTES)
        return "Мало места: для видео нужно около 400 МБ, свободно " + free / (1024 * 1024) + " МБ.";
    } catch (RuntimeException e) {
      Log.w(TAG, "free space", e);
    }
    current = new UFGFilmRecorder(context, film, listener);
    return null;
  }
  static boolean active() {
    return current != null;
  }
  /** The game leaves the screen or the player stops it: the unfinished video is deleted. */
  static void cancel(String reason) {
    final UFGFilmRecorder recorder = current;
    if (recorder != null)
      recorder.fail(reason);
  }
  /**
   * The game has drawn frame `index` of the film (native: ufg::RecordFilmFrame, just before it is
   * shown). True: it is in the video, the next one may be drawn. False: there is no video.
   */
  static boolean frame(int index, int width, int height) {
    final UFGFilmRecorder recorder = current;
    return recorder != null && recorder.add(index, width, height);
  }

  private synchronized boolean add(int index, int width, int height) {
    if (closed)
      return false;
    final EGLDisplay shown = EGL14.eglGetCurrentDisplay();
    final EGLContext game = EGL14.eglGetCurrentContext();
    final EGLSurface draw = EGL14.eglGetCurrentSurface(EGL14.EGL_DRAW), read = EGL14.eglGetCurrentSurface(EGL14.EGL_READ);
    String error = null;
    boolean last = false;
    try {
      if (!started) {
        openFile();
        openEncoder();
        openEgl(shown, game);
        started = true;
      }
      if (writer.error != null)
        throw writer.error;
      copyPicture(width, height);
      if (!EGL14.eglMakeCurrent(display, target, target, own))
        throw new IllegalStateException("eglMakeCurrent 0x" + Integer.toHexString(EGL14.eglGetError()));
      if (program == 0)
        openGl();
      final float ms = index * 1000f / UFGTrailerFilm.FPS;
      draw(ms);
      EGLExt.eglPresentationTimeANDROID(display, target, index * 1_000_000_000L / UFGTrailerFilm.FPS);
      if (!EGL14.eglSwapBuffers(display, target))
        throw new IllegalStateException("eglSwapBuffers 0x" + Integer.toHexString(EGL14.eglGetError()));
      written = index + 1;
      last = written >= film.frames();
    } catch (Throwable e) {
      Log.e(TAG, "frame " + index, e);
      error = "Видео не записалось: " + (e.getMessage() == null ? e.getClass().getSimpleName() : e.getMessage());
    } finally {
      // the game goes on with its own context whatever happened
      EGL14.eglMakeCurrent(shown, draw, read, game);
    }
    if (error != null) {
      fail(error);
      return false;
    }
    if (last)
      finish();
    return true;
  }
  // --- the frame ------------------------------------------------------------------------------
  /** The game's frame into a texture, in the game's context; its own bindings are put back. */
  private void copyPicture(int width, int height) {
    final int[] unit = new int[1], bound = new int[1], from = new int[1];
    GLES30.glGetIntegerv(GLES30.GL_ACTIVE_TEXTURE, unit, 0);
    GLES30.glActiveTexture(GLES30.GL_TEXTURE0);
    GLES30.glGetIntegerv(GLES30.GL_TEXTURE_BINDING_2D, bound, 0);
    GLES30.glGetIntegerv(GLES30.GL_READ_FRAMEBUFFER_BINDING, from, 0);
    GLES30.glBindFramebuffer(GLES30.GL_READ_FRAMEBUFFER, 0);
    if (picture == 0) {
      final int[] id = new int[1];
      GLES30.glGenTextures(1, id, 0);
      picture = id[0];
    }
    GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, picture);
    if (pictureW != width || pictureH != height) {
      choosePicture(width, height);
      pictureW = width;
      pictureH = height;
    } else {
      GLES30.glCopyTexSubImage2D(GLES30.GL_TEXTURE_2D, 0, 0, 0, 0, 0, width, height);
    }
    GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, bound[0]);
    GLES30.glBindFramebuffer(GLES30.GL_READ_FRAMEBUFFER, from[0]);
    GLES30.glActiveTexture(unit[0]);
    GLES30.glFlush();
  }
  /**
   * The texture that takes this screen. Drivers want the same kind on both sides: an sRGB screen (the
   * game asks for one) goes into an sRGB texture and is encoded again in the shader, a plain one
   * into a plain one. The first pair without a complaint stays.
   */
  private void choosePicture(int width, int height) {
    final int[] encoding = new int[1];
    clearErrors();
    GLES30.glGetFramebufferAttachmentParameteriv(GLES30.GL_READ_FRAMEBUFFER, GLES30.GL_BACK,
        GLES30.GL_FRAMEBUFFER_ATTACHMENT_COLOR_ENCODING, encoding, 0);
    final boolean srgbScreen = GLES30.glGetError() == GLES30.GL_NO_ERROR && encoding[0] == GLES30.GL_SRGB;
    final int[][] plain = {{GLES30.GL_RGB8, GLES30.GL_RGB, 0}, {GLES30.GL_RGBA8, GLES30.GL_RGBA, 0}};
    final int[][] srgb = {{GLES30.GL_SRGB8, GLES30.GL_RGB, 1}, {GLES30.GL_SRGB8_ALPHA8, GLES30.GL_RGBA, 1}};
    int code = GLES30.GL_NO_ERROR;
    for (int[][] kinds : srgbScreen ? new int[][][] {srgb, plain} : new int[][][] {plain, srgb})
      for (int[] kind : kinds) {
        clearErrors();
        allocate(kind[0], kind[1], width, height);
        GLES30.glCopyTexSubImage2D(GLES30.GL_TEXTURE_2D, 0, 0, 0, 0, 0, width, height);
        code = GLES30.glGetError();
        if (code == GLES30.GL_NO_ERROR) {
          pictureLinear = kind[2] == 1;
          Log.i(TAG, "picture " + width + "x" + height + " sRGB screen " + srgbScreen + ", texture 0x" + Integer.toHexString(kind[0]));
          return;
        }
      }
    throw new IllegalStateException("glCopyTexSubImage2D 0x" + Integer.toHexString(code));
  }
  private static void clearErrors() {
    for (int i = 0; i < 16 && GLES30.glGetError() != GLES30.GL_NO_ERROR; i++) {
    }
  }
  private static void allocate(int internal, int format, int width, int height) {
    GLES30.glTexImage2D(GLES30.GL_TEXTURE_2D, 0, internal, width, height, 0, format, GLES30.GL_UNSIGNED_BYTE, null);
    GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MIN_FILTER, GLES30.GL_LINEAR);
    GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MAG_FILTER, GLES30.GL_LINEAR);
    GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_WRAP_S, GLES30.GL_CLAMP_TO_EDGE);
    GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_WRAP_T, GLES30.GL_CLAMP_TO_EDGE);
  }
  private void draw(float ms) {
    GLES30.glBindFramebuffer(GLES30.GL_FRAMEBUFFER, 0);
    GLES30.glViewport(0, 0, WIDTH, HEIGHT);
    GLES30.glDisable(GLES30.GL_SCISSOR_TEST);
    GLES30.glClearColor(0, 0, 0, 1);
    GLES30.glClear(GLES30.GL_COLOR_BUFFER_BIT);
    GLES30.glUseProgram(program);
    GLES30.glActiveTexture(GLES30.GL_TEXTURE0);
    // The whole width of the phone's picture; its height is cut to the film's own strip by the bars.
    final int[] box = picture(pictureW, pictureH);
    GLES30.glDisable(GLES30.GL_BLEND);
    GLES30.glViewport(box[0], box[1], box[2], box[3]);
    GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, picture);
    GLES30.glUniform1f(encode, pictureLinear ? 1f : 0f);
    quad(0);
    GLES30.glUniform1f(encode, 0f);
    GLES30.glViewport(0, 0, WIDTH, HEIGHT);
    // The same layer as on the screen: titles, curtains, names, bars.
    titles.eraseColor(0);
    titleCanvas.save();
    final float scale = HEIGHT / UFGMobileScene.BASE_HEIGHT;
    titleCanvas.scale(scale, scale);
    titleSurface.c = titleCanvas;
    film.draw(titleSurface, WIDTH / scale, UFGMobileScene.BASE_HEIGHT, ms);
    titleCanvas.restore();
    GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, layer);
    GLUtils.texSubImage2D(GLES30.GL_TEXTURE_2D, 0, 0, 0, titles);
    GLES30.glEnable(GLES30.GL_BLEND);
    GLES30.glBlendFunc(GLES30.GL_ONE, GLES30.GL_ONE_MINUS_SRC_ALPHA);  // bitmaps are premultiplied
    quad(16);
  }
  /** Where the picture lies in the video: full width, centred; a taller one is cut by the bars. */
  static int[] picture(int width, int height) {
    final int h = Math.round(WIDTH * (height / (float) Math.max(1, width)));
    return new int[] {0, (HEIGHT - h) / 2, WIDTH, h};
  }
  private void quad(int first) {
    quad.position(first);
    GLES30.glVertexAttribPointer(0, 4, GLES30.GL_FLOAT, false, 0, quad);
    GLES30.glEnableVertexAttribArray(0);
    GLES30.glDrawArrays(GLES30.GL_TRIANGLE_STRIP, 0, 4);
  }
  // --- opening --------------------------------------------------------------------------------
  private void openFile() throws Exception {
    final String name = "UFG_Football_27_" + new SimpleDateFormat("yyyyMMdd_HHmmss", Locale.ROOT).format(new Date()) + ".mp4";
    if (Build.VERSION.SDK_INT >= 29) {
      final ContentValues values = new ContentValues();
      values.put(MediaStore.Video.Media.DISPLAY_NAME, name);
      values.put(MediaStore.Video.Media.MIME_TYPE, "video/mp4");
      values.put(MediaStore.Video.Media.RELATIVE_PATH, Environment.DIRECTORY_MOVIES + "/" + ALBUM);
      values.put(MediaStore.Video.Media.IS_PENDING, 1);
      uri = context.getContentResolver().insert(
          MediaStore.Video.Media.getContentUri(MediaStore.VOLUME_EXTERNAL_PRIMARY), values);
      if (uri == null)
        throw new IllegalStateException("галерея не приняла файл");
      descriptor = context.getContentResolver().openFileDescriptor(uri, "rw");
      if (descriptor == null)
        throw new IllegalStateException("галерея не открыла файл");
      muxer = new MediaMuxer(descriptor.getFileDescriptor(), MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4);
    } else {
      final File folder = new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MOVIES), ALBUM);
      if (!folder.isDirectory() && !folder.mkdirs())
        throw new IllegalStateException("нет доступа к памяти телефона");
      file = new File(folder, name);
      muxer = new MediaMuxer(file.getAbsolutePath(), MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4);
    }
  }
  private static MediaFormat format(boolean full) {
    final MediaFormat format = MediaFormat.createVideoFormat(MediaFormat.MIMETYPE_VIDEO_AVC, WIDTH, HEIGHT);
    format.setInteger(MediaFormat.KEY_COLOR_FORMAT, MediaCodecInfo.CodecCapabilities.COLOR_FormatSurface);
    format.setInteger(MediaFormat.KEY_BIT_RATE, BIT_RATE);
    format.setInteger(MediaFormat.KEY_FRAME_RATE, UFGTrailerFilm.FPS);
    format.setInteger(MediaFormat.KEY_I_FRAME_INTERVAL, 1);
    if (full) {
      format.setInteger(MediaFormat.KEY_BITRATE_MODE, MediaCodecInfo.EncoderCapabilities.BITRATE_MODE_VBR);
      format.setInteger(MediaFormat.KEY_PROFILE, MediaCodecInfo.CodecProfileLevel.AVCProfileHigh);
      format.setInteger(MediaFormat.KEY_LEVEL, MediaCodecInfo.CodecProfileLevel.AVCLevel42);
      format.setInteger(MediaFormat.KEY_COLOR_STANDARD, MediaFormat.COLOR_STANDARD_BT709);
      format.setInteger(MediaFormat.KEY_COLOR_RANGE, MediaFormat.COLOR_RANGE_LIMITED);
      format.setInteger(MediaFormat.KEY_COLOR_TRANSFER, MediaFormat.COLOR_TRANSFER_SDR_VIDEO);
    }
    return format;
  }
  private void openEncoder() throws Exception {
    // First with everything we would like; a phone that refuses it gets the plain request.
    for (int plain = 0; codec == null; plain++) {
      final MediaCodec attempt = MediaCodec.createEncoderByType(MediaFormat.MIMETYPE_VIDEO_AVC);
      try {
        attempt.configure(format(plain == 0), null, null, MediaCodec.CONFIGURE_FLAG_ENCODE);
        input = attempt.createInputSurface();
        attempt.start();
        codec = attempt;
      } catch (Exception e) {
        attempt.release();
        if (input != null)
          input.release();
        input = null;
        if (plain > 0)
          throw e;
        Log.w(TAG, "the encoder refused the full format", e);
      }
    }
    writer = new Writer(codec, muxer, context);
    writer.start();
  }
  private void openEgl(EGLDisplay shown, EGLContext game) {
    display = shown;
    final int[] wanted = {EGL14.EGL_RED_SIZE, 8, EGL14.EGL_GREEN_SIZE, 8, EGL14.EGL_BLUE_SIZE, 8,
        EGL14.EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL14.EGL_SURFACE_TYPE, EGL14.EGL_WINDOW_BIT,
        EGL_RECORDABLE_ANDROID, 1, EGL14.EGL_NONE};
    final EGLConfig[] configs = new EGLConfig[1];
    final int[] count = new int[1];
    if (!EGL14.eglChooseConfig(display, wanted, 0, configs, 0, 1, count, 0) || count[0] < 1)
      throw new IllegalStateException("нет подходящего режима EGL");
    own = EGL14.eglCreateContext(display, configs[0], game, new int[] {EGL14.EGL_CONTEXT_CLIENT_VERSION, 3, EGL14.EGL_NONE}, 0);
    if (own == null || own == EGL14.EGL_NO_CONTEXT)
      throw new IllegalStateException("eglCreateContext 0x" + Integer.toHexString(EGL14.eglGetError()));
    target = EGL14.eglCreateWindowSurface(display, configs[0], input, new int[] {EGL14.EGL_NONE}, 0);
    if (target == null || target == EGL14.EGL_NO_SURFACE)
      throw new IllegalStateException("eglCreateWindowSurface 0x" + Integer.toHexString(EGL14.eglGetError()));
  }
  private void openGl() {
    final int vertex = shader(GLES30.GL_VERTEX_SHADER,
        "#version 300 es\nlayout(location=0) in vec4 p;out vec2 uv;void main(){gl_Position=vec4(p.xy,0.,1.);uv=p.zw;}");
    final int fragment = shader(GLES30.GL_FRAGMENT_SHADER,
        "#version 300 es\nprecision highp float;in vec2 uv;uniform sampler2D t;uniform float e;out vec4 c;"
            + "void main(){c=texture(t,uv);if(e>.5){vec3 l=clamp(c.rgb,0.,1.);"
            + "c.rgb=mix(12.92*l,1.055*pow(max(l,vec3(1e-6)),vec3(1./2.4))-.055,step(vec3(.0031308),l));}}");
    program = GLES30.glCreateProgram();
    GLES30.glAttachShader(program, vertex);
    GLES30.glAttachShader(program, fragment);
    GLES30.glLinkProgram(program);
    final int[] ok = new int[1];
    GLES30.glGetProgramiv(program, GLES30.GL_LINK_STATUS, ok, 0);
    if (ok[0] == 0)
      throw new IllegalStateException("shader: " + GLES30.glGetProgramInfoLog(program));
    GLES30.glUseProgram(program);
    GLES30.glUniform1i(GLES30.glGetUniformLocation(program, "t"), 0);
    encode = GLES30.glGetUniformLocation(program, "e");
    // x, y, u, v: the game's frame stands upright (rows from below), a bitmap starts at the top
    final float[] corners = {-1, -1, 0, 0, 1, -1, 1, 0, -1, 1, 0, 1, 1, 1, 1, 1,
        -1, -1, 0, 1, 1, -1, 1, 1, -1, 1, 0, 0, 1, 1, 1, 0};
    quad = ByteBuffer.allocateDirect(corners.length * 4).order(ByteOrder.nativeOrder()).asFloatBuffer();
    quad.put(corners).position(0);
    final int[] id = new int[1];
    GLES30.glGenTextures(1, id, 0);
    layer = id[0];
    titles = Bitmap.createBitmap(WIDTH, HEIGHT, Bitmap.Config.ARGB_8888);
    titleCanvas = new Canvas(titles);
    titleSurface = new UFGCanvasSurface(context.getAssets());
    GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, layer);
    allocate(GLES30.GL_RGBA8, GLES30.GL_RGBA, WIDTH, HEIGHT);
  }
  private static int shader(int type, String source) {
    final int id = GLES30.glCreateShader(type);
    GLES30.glShaderSource(id, source);
    GLES30.glCompileShader(id);
    final int[] ok = new int[1];
    GLES30.glGetShaderiv(id, GLES30.GL_COMPILE_STATUS, ok, 0);
    if (ok[0] == 0)
      throw new IllegalStateException("shader: " + GLES30.glGetShaderInfoLog(id));
    return id;
  }
  // --- the end --------------------------------------------------------------------------------
  /** All frames are in: the rest is written behind the menu. */
  private void finish() {
    try {
      codec.signalEndOfInputStream();
    } catch (RuntimeException e) {
      Log.e(TAG, "end", e);
      fail("Видео не записалось: кодировщик не закончил файл.");
      return;
    }
    closed = true;
    current = null;
    final Thread end = new Thread(() -> {
      String error = null;
      try {
        writer.join(30000);
        if (writer.isAlive())
          error = "Видео не записалось: кодировщик не ответил.";
        else if (writer.error != null)
          error = "Видео не записалось: " + writer.error.getMessage();
      } catch (InterruptedException e) {
        error = "Запись прервана.";
      }
      closeAll(error == null);
      report(error);
    }, "UFG film end");
    end.start();
  }
  private synchronized void fail(String error) {
    if (closed)
      return;
    closed = true;
    if (current == this)
      current = null;
    if (writer != null)
      writer.stop = true;
    final Thread end = new Thread(() -> {
      try {
        if (writer != null)
          writer.join(3000);
      } catch (InterruptedException ignored) {
      }
      closeAll(false);
      report(error);
    }, "UFG film cancel");
    end.start();
  }
  private void report(String error) {
    if (listener != null)
      main.post(() -> listener.done(error == null ? uri : null, error));
  }
  private synchronized void closeAll(boolean keep) {
    if (display != EGL14.EGL_NO_DISPLAY) {
      if (target != EGL14.EGL_NO_SURFACE)
        EGL14.eglDestroySurface(display, target);
      if (own != EGL14.EGL_NO_CONTEXT)
        EGL14.eglDestroyContext(display, own);
      target = EGL14.EGL_NO_SURFACE;
      own = EGL14.EGL_NO_CONTEXT;
    }
    lost = picture;  // the texture belongs to the game's context as well: it is deleted there
    try {
      if (codec != null)
        codec.stop();
    } catch (RuntimeException ignored) {
    }
    if (codec != null)
      codec.release();
    codec = null;
    if (input != null)
      input.release();
    input = null;
    try {
      if (muxer != null) {
        if (writer != null && writer.muxing)
          muxer.stop();
        muxer.release();
      }
    } catch (RuntimeException e) {
      Log.w(TAG, "muxer", e);
      keep = false;
    }
    muxer = null;
    try {
      if (descriptor != null)
        descriptor.close();
    } catch (java.io.IOException ignored) {
    }
    descriptor = null;
    if (titleSurface != null)
      titleSurface.close();
    titleSurface = null;
    titles = null;
    final ContentResolver resolver = context.getContentResolver();
    try {
      if (uri != null && keep) {
        final ContentValues values = new ContentValues();
        values.put(MediaStore.Video.Media.IS_PENDING, 0);
        resolver.update(uri, values, null, null);
      } else if (uri != null) {
        resolver.delete(uri, null, null);
        uri = null;
      } else if (file != null && keep) {
        uri = Uri.fromFile(file);
        MediaScannerConnection.scanFile(context, new String[] {file.getAbsolutePath()}, new String[] {"video/mp4"}, null);
      } else if (file != null && !file.delete()) {
        Log.w(TAG, "the unfinished video stays: " + file);
      }
    } catch (RuntimeException e) {
      Log.w(TAG, "gallery", e);
    }
  }
  private static volatile int lost;
  /** On the render thread, before a film is recorded: the texture of the one before. */
  static void collect() {
    final int texture = lost;
    if (texture != 0) {
      lost = 0;
      GLES30.glDeleteTextures(1, new int[] {texture}, 0);
    }
  }

  /** Takes what the encoder has ready and writes it to the file, the sound alongside. */
  private static final class Writer extends Thread {
    final MediaCodec codec;
    final MediaMuxer muxer;
    final Context context;
    volatile boolean stop, muxing;
    volatile Exception error;
    Writer(MediaCodec codec, MediaMuxer muxer, Context context) {
      super("UFG film writer");
      this.codec = codec;
      this.muxer = muxer;
      this.context = context;
    }
    @Override
    public void run() {
      final MediaExtractor sound = new MediaExtractor();
      try (AssetFileDescriptor track = context.getAssets().openFd(UFGTrailerMusic.TRACK)) {
        sound.setDataSource(track.getFileDescriptor(), track.getStartOffset(), track.getLength());
        write(sound);
      } catch (Exception e) {
        if (!stop) {
          Log.e(TAG, "writer", e);
          error = e;
        }
      } finally {
        sound.release();
      }
    }
    private void write(MediaExtractor sound) throws Exception {
      MediaFormat soundFormat = null;
      for (int i = 0; i < sound.getTrackCount() && soundFormat == null; i++) {
        final MediaFormat format = sound.getTrackFormat(i);
        if (String.valueOf(format.getString(MediaFormat.KEY_MIME)).startsWith("audio/")) {
          sound.selectTrack(i);
          soundFormat = format;
        }
      }
      final MediaCodec.BufferInfo info = new MediaCodec.BufferInfo(), soundInfo = new MediaCodec.BufferInfo();
      final ByteBuffer soundData = ByteBuffer.allocateDirect(64 * 1024);
      int video = -1, audio = -1;
      long soundTime = soundFormat == null ? -1 : sound.getSampleTime();
      while (!stop) {
        final int id = codec.dequeueOutputBuffer(info, 20000);
        if (id == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
          video = muxer.addTrack(codec.getOutputFormat());
          if (soundFormat != null)
            audio = muxer.addTrack(soundFormat);
          muxer.start();
          muxing = true;
        } else if (id >= 0) {
          final ByteBuffer data = codec.getOutputBuffer(id);
          final boolean config = (info.flags & MediaCodec.BUFFER_FLAG_CODEC_CONFIG) != 0;
          if (data != null && info.size > 0 && !config && muxing) {
            data.position(info.offset);
            data.limit(info.offset + info.size);
            muxer.writeSampleData(video, data, info);
          }
          codec.releaseOutputBuffer(id, false);
          final boolean end = (info.flags & MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0;
          // The sound up to the picture just written, so both lie side by side in the file.
          while (muxing && audio >= 0 && soundTime >= 0 && (end || soundTime <= info.presentationTimeUs)) {
            final int size = sound.readSampleData(soundData, 0);
            if (size < 0)
              break;
            soundInfo.set(0, size, soundTime, MediaCodec.BUFFER_FLAG_KEY_FRAME);
            muxer.writeSampleData(audio, soundData, soundInfo);
            soundTime = sound.advance() ? sound.getSampleTime() : -1;
          }
          if (end)
            return;
        }
      }
    }
  }
}
