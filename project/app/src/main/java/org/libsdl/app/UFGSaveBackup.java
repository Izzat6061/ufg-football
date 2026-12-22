// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import android.app.Activity;
import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.provider.MediaStore;
import android.widget.Toast;
import java.io.InputStream;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/**
 * 2027.55: the player's data outlives the game. Android deletes files/ with the app, so a copy is
 * kept in Downloads/UFG Football (Android 10+, no permission needed) every time the game goes to
 * the background with something new in it, and Settings can save a copy anywhere and restore one.
 */
final class UFGSaveBackup {
  static final int SAVE = 2055, OPEN = 2056;
  private static final String NAME = "UFG_Football_save.zip";
  private static boolean running;
  private UFGSaveBackup() {}

  private static android.content.SharedPreferences state(Context c) {
    return c.getSharedPreferences("ufg_backup", 0);
  }
  /** Before the game opens its databases. */
  static void restore(Activity a) {
    if (UFGSaveFile.applyPending(a.getFilesDir()))
      state(a).edit().putBoolean("restored", true).apply();
  }
  static void announce(Activity a) {
    if (!state(a).getBoolean("restored", false))
      return;
    state(a).edit().remove("restored").apply();
    Toast.makeText(a, "Сохранение восстановлено", Toast.LENGTH_LONG).show();
  }
  /** The copy in Downloads; on a thread of its own, only when something changed. */
  static void automatic(final Context context) {
    if (Build.VERSION.SDK_INT < 29)
      return;
    final Context c = context.getApplicationContext();
    final long changed = UFGSaveFile.changed(c.getFilesDir());
    synchronized (UFGSaveBackup.class) {
      if (running || changed == 0 || changed <= state(c).getLong("changed", 0))
        return;
      running = true;
    }
    new Thread(() -> {
      try {
        ContentResolver resolver = c.getContentResolver();
        String known = state(c).getString("uri", "");
        Uri uri = known.isEmpty() ? null : Uri.parse(known);
        if (uri != null)
          try (OutputStream out = resolver.openOutputStream(uri, "rwt")) {
            UFGSaveFile.write(c.getFilesDir(), UFGCrashReport.version(c), out);
          } catch (Exception gone) {  // the player deleted or moved it
            uri = null;
          }
        if (uri == null) {
          ContentValues v = new ContentValues();
          v.put(MediaStore.MediaColumns.DISPLAY_NAME, NAME);
          v.put(MediaStore.MediaColumns.MIME_TYPE, "application/zip");
          v.put(MediaStore.MediaColumns.RELATIVE_PATH, "Download/UFG Football");
          uri = resolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, v);
          if (uri == null)
            return;
          try (OutputStream out = resolver.openOutputStream(uri, "w")) {
            UFGSaveFile.write(c.getFilesDir(), UFGCrashReport.version(c), out);
          }
        }
        state(c).edit().putString("uri", uri.toString()).putLong("changed", changed).apply();
      } catch (Exception e) {
        android.util.Log.w("UFGSave", "automatic copy", e);
      } finally {
        synchronized (UFGSaveBackup.class) {
          running = false;
        }
      }
    }, "UFG save copy").start();
  }
  static void saveAs(Activity a) {
    Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT);
    i.addCategory(Intent.CATEGORY_OPENABLE);
    i.setType("application/zip");
    i.putExtra(Intent.EXTRA_TITLE,
        "UFG_Football_" + new SimpleDateFormat("yyyy-MM-dd", Locale.US).format(new Date()) + ".zip");
    launch(a, i, SAVE);
  }
  static void pick(Activity a) {
    Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
    i.addCategory(Intent.CATEGORY_OPENABLE);
    i.setType("*/*");  // file managers give a zip several types
    launch(a, i, OPEN);
  }
  private static void launch(Activity a, Intent i, int code) {
    try {
      a.startActivityForResult(i, code);
    } catch (Exception e) {
      Toast.makeText(a, "На телефоне нет приложения «Файлы»", Toast.LENGTH_LONG).show();
    }
  }
  static void result(final Activity a, int request, int result, Intent data) {
    if (result != Activity.RESULT_OK || data == null || data.getData() == null)
      return;
    try {
      if (request == SAVE) {
        try (OutputStream out = a.getContentResolver().openOutputStream(data.getData(), "w")) {
          UFGSaveFile.write(a.getFilesDir(), UFGCrashReport.version(a), out);
        }
        Toast.makeText(a, "Копия сохранена", Toast.LENGTH_LONG).show();
        return;
      }
      try (InputStream in = a.getContentResolver().openInputStream(data.getData())) {
        UFGSaveFile.prepare(in, a.getFilesDir());
      }
    } catch (Exception e) {
      Toast.makeText(a, "Не получилось: " + e.getMessage(), Toast.LENGTH_LONG).show();
      return;
    }
    // The databases are open: put the save in place at a clean start.
    new android.app.AlertDialog.Builder(a)
        .setTitle("Сохранение проверено")
        .setMessage("Игра перезапустится и загрузит его. Нынешний прогресс будет заменён.")
        .setCancelable(false)
        .setPositiveButton("Загрузить", (d, w) -> restart(a))
        .setNegativeButton("Отмена", (d, w)
                -> new java.io.File(a.getFilesDir(), UFGSaveFile.PENDING).delete())
        .show();
  }
  private static void restart(Activity a) {
    Intent i = a.getPackageManager().getLaunchIntentForPackage(a.getPackageName());
    if (i != null) {
      i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
      a.startActivity(i);
    }
    Runtime.getRuntime().exit(0);
  }
}
