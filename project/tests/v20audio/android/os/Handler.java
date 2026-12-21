// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package android.os;
public final class Handler {
  public static final java.util.List<Runnable> pending = new java.util.ArrayList<>();
  public Handler(Looper looper) {}
  public boolean post(Runnable r) {
    pending.add(r);
    return true;
  }
  public boolean postDelayed(Runnable r, long delay) {
    pending.add(r);
    return true;
  }
  public void removeCallbacks(Runnable r) {
    pending.removeIf(x -> x == r);
  }
  public void removeCallbacksAndMessages(Object token) {
    pending.clear();
  }
  public static void advance() {
    android.os.SystemClock.now += 50;
    java.util.List<Runnable> batch = new java.util.ArrayList<>(pending);
    pending.clear();
    for (Runnable r : batch) r.run();
  }
}
