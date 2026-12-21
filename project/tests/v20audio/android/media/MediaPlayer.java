// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package android.media;
public final class MediaPlayer {
  public static final java.util.List<MediaPlayer> all = new java.util.ArrayList<>();
  public interface OnPreparedListener {
    void onPrepared(MediaPlayer p);
  }
  public interface OnCompletionListener {
    void onCompletion(MediaPlayer p);
  }
  public interface OnErrorListener {
    boolean onError(MediaPlayer p, int what, int extra);
  }
  public OnPreparedListener preparedListener;
  public OnCompletionListener completed;
  public OnErrorListener error;
  public boolean playing, prepared, released;
  public float volume;
  public int starts, pauses;
  public MediaPlayer() {
    all.add(this);
  }
  private void live() {
    if (released)
      throw new AssertionError("released player used");
  }
  public void setAudioStreamType(int i) {
    live();
  }
  public void setDataSource(java.io.FileDescriptor f, long start, long length) {
    live();
  }
  public void setVolume(float left, float right) {
    live();
    volume = left;
  }
  public void setOnPreparedListener(OnPreparedListener l) {
    preparedListener = l;
  }
  public void setOnCompletionListener(OnCompletionListener l) {
    completed = l;
  }
  public void setOnErrorListener(OnErrorListener l) {
    error = l;
  }
  public void prepareAsync() {
    live();
  }
  public void finishPrepare() {
    prepared = true;
    preparedListener.onPrepared(this);
  }
  public void start() {
    live();
    if (!prepared)
      throw new AssertionError("start before prepare");
    playing = true;
    starts++;
  }
  public void pause() {
    live();
    if (!prepared)
      throw new AssertionError("pause before prepare");
    playing = false;
    pauses++;
  }
  public boolean isPlaying() {
    live();
    return playing;
  }
  public void release() {
    live();
    released = true;
    playing = false;
  }
}
