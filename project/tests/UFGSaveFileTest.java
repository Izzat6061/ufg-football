// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
package org.libsdl.app;
import java.io.*;
import java.nio.file.*;
public final class UFGSaveFileTest {
  static void check(boolean ok, String what) {
    if (!ok)
      throw new AssertionError(what);
  }
  static void put(Path p, String text) throws IOException {
    Files.createDirectories(p.getParent());
    Files.write(p, text.getBytes("UTF-8"));
  }
  static String get(Path p) throws IOException {
    return Files.exists(p) ? new String(Files.readAllBytes(p), "UTF-8") : "";
  }
  public static void main(String[] args) throws Exception {
    Path a = Files.createTempDirectory("ufgsave"), b = Files.createTempDirectory("ufgsave");
    File phoneA = a.resolve("files").toFile(), phoneB = b.resolve("files").toFile();
    put(a.resolve("files/user/competitions.sqlite"), "nations: 9 points");
    put(a.resolve("files/user/career/slot1.sqlite"), "career");
    put(a.resolve("files/football.config"), "mobile_lineup_7 1 2 3");
    put(a.resolve("files/databases/default/database.sqlite"), "installed with the game");
    put(a.resolve("shared_prefs/ufg_mobile.xml"), "<map/>");
    ByteArrayOutputStream copy = new ByteArrayOutputStream();
    UFGSaveFile.write(phoneA, "2027.55.0", copy);
    // A new phone, or the game installed again and played a little.
    put(b.resolve("files/user/competitions.sqlite"), "empty");
    put(b.resolve("files/user/other.sqlite"), "of the new install");
    check(!UFGSaveFile.applyPending(phoneB), "nothing to restore yet");
    UFGSaveFile.prepare(new ByteArrayInputStream(copy.toByteArray()), phoneB);
    check(get(b.resolve("files/user/competitions.sqlite")).equals("empty"), "only at the next start");
    check(UFGSaveFile.applyPending(phoneB), "restored");
    check(get(b.resolve("files/user/competitions.sqlite")).equals("nations: 9 points"), "tournament");
    check(get(b.resolve("files/user/career/slot1.sqlite")).equals("career"), "career folder");
    check(get(b.resolve("files/football.config")).startsWith("mobile_lineup_7"), "line-ups");
    check(get(b.resolve("shared_prefs/ufg_mobile.xml")).equals("<map/>"), "interface settings");
    check(!Files.exists(b.resolve("files/user/other.sqlite")), "no mixture of two saves");
    check(!Files.exists(b.resolve("files/databases/default/database.sqlite")), "player base is not a save");
    check(get(b.resolve("files/user_before_restore/other.sqlite")).length() > 0, "previous data kept");
    check(!UFGSaveFile.applyPending(phoneB), "restored once");
    // Wrong and damaged files are refused and change nothing.
    byte[] cut = java.util.Arrays.copyOf(copy.toByteArray(), copy.size() / 2);
    for (byte[] bad : new byte[][] {"not a zip".getBytes("UTF-8"), cut, new byte[0]}) {
      boolean refused = false;
      try {
        UFGSaveFile.prepare(new ByteArrayInputStream(bad), phoneB);
      } catch (IOException e) {
        refused = true;
      }
      check(refused, "refused");
      check(!UFGSaveFile.applyPending(phoneB), "nothing pending");
    }
    ByteArrayOutputStream evil = new ByteArrayOutputStream();
    java.util.zip.ZipOutputStream z = new java.util.zip.ZipOutputStream(evil);
    for (String n : new String[] {UFGSaveFile.MARK, "user/../../out.txt", "/abs", "user/ok"}) {
      z.putNextEntry(new java.util.zip.ZipEntry(n));
      z.write("UFG Football save 1\n".getBytes("UTF-8"));
      z.closeEntry();
    }
    z.close();
    UFGSaveFile.prepare(new ByteArrayInputStream(evil.toByteArray()), phoneB);
    check(UFGSaveFile.applyPending(phoneB), "good entries only");
    check(!Files.exists(b.resolve("out.txt")) && !Files.exists(b.getParent().resolve("out.txt")), "stays inside");
    System.out.println("PASS save copy: write, check, restore at the next start, refuse damaged files");
  }
}
