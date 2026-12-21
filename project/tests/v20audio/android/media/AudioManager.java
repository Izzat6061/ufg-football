// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package android.media;
public final class AudioManager {
  public static final int STREAM_MUSIC = 3, AUDIOFOCUS_GAIN = 1, AUDIOFOCUS_REQUEST_GRANTED = 1;
  public interface OnAudioFocusChangeListener {
    void onAudioFocusChange(int change);
  }
  public OnAudioFocusChangeListener listener;
  public int requests, abandons;
  public int requestAudioFocus(OnAudioFocusChangeListener l, int stream, int duration) {
    listener = l;
    requests++;
    return AUDIOFOCUS_REQUEST_GRANTED;
  }
  public int abandonAudioFocus(OnAudioFocusChangeListener l) {
    abandons++;
    return 1;
  }
}
