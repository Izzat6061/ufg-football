// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package android.content.res;
public final class AssetFileDescriptor implements AutoCloseable {
  public java.io.FileDescriptor getFileDescriptor() {
    return new java.io.FileDescriptor();
  }
  public long getStartOffset() {
    return 0;
  }
  public long getLength() {
    return 100;
  }
  public void close() {}
}
