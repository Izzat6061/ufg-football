// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package android.content.res;
public class AssetManager {
  public final java.util.List<String> opened = new java.util.ArrayList<>();
  public AssetFileDescriptor openFd(String name) {
    opened.add(name);
    return new AssetFileDescriptor();
  }
}
