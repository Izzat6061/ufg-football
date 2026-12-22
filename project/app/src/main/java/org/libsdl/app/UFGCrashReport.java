// UFG_MODIFIED_NOTICE: UFG Football 2027 crash report, 2026-12-12.
package org.libsdl.app;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.os.Build;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.PrintWriter;
import java.io.StringWriter;
import java.nio.charset.StandardCharsets;

/**
 * 2027.27: the game had no crash report, so phone-only crashes ("the app drops to the home
 * screen") could only be guessed. A Java exception is written by the default handler installed
 * here, a native crash by project/jni/mobile_crash.cpp; on the next start the player is asked
 * whether to send the report (the system share sheet: messenger, mail, ...). Nothing is sent
 * without that choice.
 */
final class UFGCrashReport {
  static final String NATIVE = "ufg_crash_native.txt";
  static final String JAVA = "ufg_crash_java.txt";
  // 2027.45: why the transfer-market stage closed without showing the player (no crash, so
  // nothing else would tell us): model, GPU, the error. Offered with the crash reports.
  static final String STAGE = "ufg_stage_error.txt";

  static void note(android.content.Context context, String text) {
    try (FileOutputStream out = new FileOutputStream(new File(context.getFilesDir(), STAGE), true)) {
      out.write(("UFG stage error: " + text + "\n").getBytes(StandardCharsets.UTF_8));
    } catch (Throwable ignored) {
      // a report must never break the game
    }
  }

  private UFGCrashReport() {}

  /** Java side: the uncaught exception and its stack go to the files dir, then the old handler. */
  static void install(Activity activity) {
    final File dir = activity.getFilesDir();
    final String version = version(activity);
    final Thread.UncaughtExceptionHandler previous = Thread.getDefaultUncaughtExceptionHandler();
    Thread.setDefaultUncaughtExceptionHandler((thread, error) -> {
      try (FileOutputStream out = new FileOutputStream(new File(dir, JAVA))) {
        StringWriter text = new StringWriter();
        PrintWriter writer = new PrintWriter(text);
        writer.println("UFG Java crash, thread " + thread.getName());
        error.printStackTrace(writer);
        writer.flush();
        out.write(text.toString().getBytes(StandardCharsets.UTF_8));
      } catch (Throwable ignored) {
        // never hide the original crash
      }
      if (previous != null)
        previous.uncaughtException(thread, error);
    });
  }

  /** Offers the report of the previous run, if there is one, and removes it afterwards. */
  static void offer(final Activity activity) {
    final File dir = activity.getFilesDir();
    StringBuilder report = new StringBuilder();
    for (String name : new String[] {NATIVE, JAVA, STAGE}) {
      File file = new File(dir, name);
      if (!file.isFile())
        continue;
      report.append(read(file)).append('\n');
      file.delete();
    }
    if (report.length() == 0)
      return;
    final String text = "UFG Football " + version(activity) + ", Android " + Build.VERSION.RELEASE
        + ", " + Build.MANUFACTURER + " " + Build.MODEL + "\n\n" + report;
    try {
      new AlertDialog.Builder(activity)
          .setTitle("Игра закрылась с ошибкой")
          .setMessage("Сохранён отчёт о прошлом вылете. Отправьте его разработчику — "
              + "по нему видно, где именно была ошибка.")
          .setPositiveButton("Отправить", (dialog, which) -> {
            Intent send = new Intent(Intent.ACTION_SEND);
            send.setType("text/plain");
            send.putExtra(Intent.EXTRA_SUBJECT, "UFG Football: отчёт о вылете");
            send.putExtra(Intent.EXTRA_TEXT, text);
            try {
              activity.startActivity(Intent.createChooser(send, "Отправить отчёт"));
            } catch (Throwable ignored) {
              // no app can share text - nothing else to do
            }
          })
          .setNegativeButton("Не сейчас", null)
          .show();
    } catch (Throwable ignored) {
      // a dialog must never break the start of the game
    }
  }

  static String version(android.content.Context activity) {
    try {
      return activity.getPackageManager().getPackageInfo(activity.getPackageName(), 0).versionName;
    } catch (Throwable e) {
      return "?";
    }
  }

  private static String read(File file) {
    try (FileInputStream in = new FileInputStream(file)) {
      byte[] data = new byte[(int) Math.min(file.length(), 60000)];
      int n = 0;
      while (n < data.length) {
        int r = in.read(data, n, data.length - n);
        if (r < 0)
          break;
        n += r;
      }
      return new String(data, 0, n, StandardCharsets.UTF_8);
    } catch (Throwable e) {
      return file.getName() + ": " + e;
    }
  }
}
