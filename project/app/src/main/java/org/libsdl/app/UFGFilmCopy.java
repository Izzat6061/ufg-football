// UFG_MODIFIED_NOTICE: UFG Football 2027 trailer for the gallery, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.media.MediaScannerConnection;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.provider.MediaStore;
import android.util.Log;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * 2027.57.1: the trailer as a video in the gallery (Movies / UFG Football 27). The film is ready in
 * the game, so it is only copied, byte for byte, with its sound; that takes a second or two.
 */
final class UFGFilmCopy {
  static final String ALBUM = "UFG Football 27", TYPE = "video/mp4";
  private static final AtomicBoolean busy = new AtomicBoolean();
  interface Listener {
    /** On the UI thread. `video` may be null (an old Android without an address for it). */
    void done(Uri video, String error);
  }
  private UFGFilmCopy() {}
  /** False: a copy is being made already. */
  static boolean start(final Context context, final Listener listener) {
    if (!busy.compareAndSet(false, true))
      return false;
    final Context app = context.getApplicationContext();
    final Handler main = new Handler(Looper.getMainLooper());
    final Thread worker = new Thread(() -> {
      Uri video = null;
      String error = null;
      try {
        video = copy(app);
      } catch (Exception e) {
        Log.w("UFGFilmCopy", "the trailer was not saved", e);
        error = e instanceof IOException || e.getMessage() == null
            ? "Видео не сохранилось. Проверьте, есть ли в телефоне свободные 150 МБ, и попробуйте ещё раз."
            : "Видео не сохранилось: " + e.getMessage() + ".";
      }
      final Uri result = video;
      final String problem = error;
      busy.set(false);
      main.post(() -> listener.done(result, problem));
    }, "UFG film copy");
    worker.start();
    return true;
  }
  static String name(Date now) {
    return "UFG_Football_27_" + new SimpleDateFormat("yyyyMMdd_HHmmss", Locale.ROOT).format(now) + ".mp4";
  }
  private static Uri copy(Context context) throws IOException {
    final String name = name(new Date());
    if (Build.VERSION.SDK_INT >= 29) {
      final ContentResolver resolver = context.getContentResolver();
      final ContentValues values = new ContentValues();
      values.put(MediaStore.Video.Media.DISPLAY_NAME, name);
      values.put(MediaStore.Video.Media.MIME_TYPE, TYPE);
      values.put(MediaStore.Video.Media.RELATIVE_PATH, Environment.DIRECTORY_MOVIES + "/" + ALBUM);
      values.put(MediaStore.Video.Media.IS_PENDING, 1);
      final Uri uri = resolver.insert(MediaStore.Video.Media.getContentUri(MediaStore.VOLUME_EXTERNAL_PRIMARY), values);
      if (uri == null)
        throw new IllegalStateException("галерея не приняла файл");
      boolean done = false;
      try (OutputStream out = resolver.openOutputStream(uri, "w")) {
        if (out == null)
          throw new IllegalStateException("галерея не открыла файл");
        write(context, out);
        done = true;
      } finally {
        if (!done)
          resolver.delete(uri, null, null);  // no half of a film stays behind
      }
      values.clear();
      values.put(MediaStore.Video.Media.IS_PENDING, 0);
      resolver.update(uri, values, null, null);
      return uri;
    }
    final File folder = new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MOVIES), ALBUM);
    if (!folder.isDirectory() && !folder.mkdirs())
      throw new IllegalStateException("нет доступа к памяти телефона");
    final File file = new File(folder, name);
    boolean done = false;
    try (OutputStream out = new FileOutputStream(file)) {
      write(context, out);
      done = true;
    } finally {
      if (!done && !file.delete())
        Log.w("UFGFilmCopy", "the unfinished video stays: " + file);
    }
    MediaScannerConnection.scanFile(context, new String[] {file.getAbsolutePath()}, new String[] {TYPE}, null);
    return null;
  }
  private static void write(Context context, OutputStream out) throws IOException {
    try (AssetFileDescriptor fd = context.getAssets().openFd(UFGFilmActivity.FILM); InputStream in = fd.createInputStream()) {
      final long copied = pump(in, out);
      if (copied != fd.getLength())
        throw new IOException("copied " + copied + " of " + fd.getLength());
    }
    out.flush();
  }
  static long pump(InputStream in, OutputStream out) throws IOException {
    final byte[] part = new byte[1 << 18];
    long sum = 0;
    for (int n; (n = in.read(part)) > 0; sum += n)
      out.write(part, 0, n);
    return sum;
  }
}
