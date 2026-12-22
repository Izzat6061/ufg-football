// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;

/**
 * 2027.55: one file with everything the player has earned: the career, the tournaments, the club
 * (files/user), the line-ups and match settings (files/football.config) and the interface settings.
 * Plain Java, so the PC tests run the same code. A copy is restored in two steps: the picked file
 * is checked and kept as {@link #PENDING}, and the next start puts it in place before the game
 * opens its databases.
 */
final class UFGSaveFile {
  static final String PENDING = "restore_pending.zip", MARK = "ufg_save.txt";
  private static final String FORMAT = "UFG Football save 1";
  private static final long LIMIT = 64L << 20;
  private static final String PREFS = "shared_prefs/ufg_mobile.xml";
  private UFGSaveFile() {}

  /** Files of the save: name in the archive -> file on the phone. */
  private static Map<String, File> contents(File files) {
    Map<String, File> out = new LinkedHashMap<>();
    collect(new File(files, "user"), "user", out);
    out.put("football.config", new File(files, "football.config"));
    out.put(PREFS, new File(files.getParentFile(), PREFS));
    return out;
  }
  private static void collect(File dir, String name, Map<String, File> out) {
    File[] list = dir.listFiles();
    if (list == null)
      return;
    java.util.Arrays.sort(list);
    for (File f : list)
      if (f.isDirectory())
        collect(f, name + "/" + f.getName(), out);
      else
        out.put(name + "/" + f.getName(), f);
  }
  /** Time of the last change of the player's own data, 0 when there is none yet. */
  static long changed(File files) {
    long last = 0;
    Map<String, File> user = new LinkedHashMap<>();
    collect(new File(files, "user"), "user", user);
    for (File f : user.values()) last = Math.max(last, f.lastModified());
    return last;
  }
  static void write(File files, String version, OutputStream target) throws IOException {
    ZipOutputStream zip = new ZipOutputStream(target);
    zip.putNextEntry(new ZipEntry(MARK));
    zip.write((FORMAT + "\n" + version + "\n").getBytes("UTF-8"));
    zip.closeEntry();
    byte[] buffer = new byte[1 << 16];
    for (Map.Entry<String, File> e : contents(files).entrySet()) {
      if (!e.getValue().isFile())
        continue;
      zip.putNextEntry(new ZipEntry(e.getKey()));
      try (InputStream in = new FileInputStream(e.getValue())) {
        for (int n; (n = in.read(buffer)) > 0;) zip.write(buffer, 0, n);
      }
      zip.closeEntry();
    }
    zip.finish();
    zip.flush();
  }
  private static boolean allowed(String name) {
    if (name.contains("..") || name.startsWith("/") || name.contains("\\") || name.endsWith("/"))
      return false;
    return name.startsWith("user/") || name.equals("football.config") || name.equals(PREFS);
  }
  /** Reads the whole archive; throws when it is not a save of this game or is damaged. */
  private static Map<String, byte[]> read(InputStream source) throws IOException {
    Map<String, byte[]> out = new LinkedHashMap<>();
    boolean marked = false;
    long total = 0;
    byte[] buffer = new byte[1 << 16];
    ZipInputStream zip = new ZipInputStream(source);
    for (ZipEntry e; (e = zip.getNextEntry()) != null;) {
      ByteArrayOutputStream data = new ByteArrayOutputStream();
      for (int n; (n = zip.read(buffer)) > 0;) {
        if ((total += n) > LIMIT)
          throw new IOException("слишком большой файл");
        data.write(buffer, 0, n);
      }
      if (e.getName().equals(MARK))
        marked = data.toString("UTF-8").startsWith(FORMAT);
      else if (allowed(e.getName()))
        out.put(e.getName(), data.toByteArray());
    }
    if (!marked || out.isEmpty())
      throw new IOException("это не сохранение UFG Football");
    return out;
  }
  /** Checks a picked file and keeps it for the next start. */
  static void prepare(InputStream source, File files) throws IOException {
    ByteArrayOutputStream copy = new ByteArrayOutputStream();
    byte[] buffer = new byte[1 << 16];
    for (int n; (n = source.read(buffer)) > 0;) {
      if (copy.size() + n > LIMIT)
        throw new IOException("слишком большой файл");
      copy.write(buffer, 0, n);
    }
    read(new java.io.ByteArrayInputStream(copy.toByteArray()));
    File part = new File(files, PENDING + ".part"), pending = new File(files, PENDING);
    try (FileOutputStream out = new FileOutputStream(part)) {
      copy.writeTo(out);
      out.getFD().sync();
    }
    if (pending.exists() && !pending.delete() || !part.renameTo(pending))
      throw new IOException("нет места на телефоне");
  }
  /**
   * Puts a prepared save in place. The present data is first moved to user_before_restore, so a
   * failed copy never leaves the player with nothing. True when a save was restored.
   */
  static boolean applyPending(File files) {
    File pending = new File(files, PENDING);
    if (!pending.isFile())
      return false;
    File user = new File(files, "user"), old = new File(files, "user_before_restore");
    boolean moved = false;
    try {
      Map<String, byte[]> data;
      try (InputStream in = new FileInputStream(pending)) {
        data = read(in);
      }
      erase(old);
      moved = user.exists() && user.renameTo(old);
      if (user.exists() && !moved)
        throw new IOException("папка занята");
      for (Map.Entry<String, byte[]> e : data.entrySet()) {
        File target = new File(e.getKey().equals(PREFS) ? files.getParentFile() : files, e.getKey());
        File parent = target.getParentFile();
        if (parent != null && !parent.isDirectory() && !parent.mkdirs())
          throw new IOException("нет места на телефоне");
        try (FileOutputStream out = new FileOutputStream(target)) {
          out.write(e.getValue());
          out.getFD().sync();
        }
      }
      return true;
    } catch (IOException | RuntimeException e) {
      if (moved) {
        erase(user);
        old.renameTo(user);
      }
      return false;
    } finally {
      pending.delete();
    }
  }
  private static void erase(File f) {
    File[] list = f.listFiles();
    if (list != null)
      for (File x : list) erase(x);
    f.delete();
  }
}
