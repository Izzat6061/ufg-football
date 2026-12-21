// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import android.app.AlertDialog;
import android.os.Handler;
import android.widget.EditText;
import java.lang.reflect.Field;
import java.util.Arrays;
import java.util.function.BooleanSupplier;

/** The actual controller/transport run against captured Android/JNI boundaries. */
final class UFGRoomControllerRaceTest {
  static void check(boolean value, String message) {
    if (!value)
      throw new AssertionError(message);
  }
  static void until(BooleanSupplier ready, String message) throws Exception {
    long end = System.nanoTime() + 6000000000L;
    while (!ready.getAsBoolean() && System.nanoTime() < end) {
      Handler.drainReady();
      Thread.sleep(5);
    }
    check(ready.getAsBoolean(), message + "; native status=" + UFGActivity.lastStatus);
  }
  static Object field(UFGRoomController c, String name) throws Exception {
    Field f = UFGRoomController.class.getDeclaredField(name);
    f.setAccessible(true);
    return f.get(c);
  }
  static byte[] roster(int club) {
    byte[] b = new byte[64];
    b[0] = 85;
    b[8] = (byte) club;
    return b;
  }
  static final class Peer implements UFGLanTransport.Listener {
    volatile byte[] roster;
    volatile String failure = "";
    public void connected(byte[] bytes, String ip) {
      roster = bytes;
    }
    public void received(int type, byte[] bytes) {}
    public void status(String text, boolean terminal) {
      if (terminal)
        failure = text;
    }
  }
  static void rapidCommands(UFGRoomController controller) throws Exception {
    for (int i = 0; i < 12; i++)
      for (String id : new String[] {"room_search", "room_join", "room_host"})
        check(controller.command(id, ""), "room action handled");
    check(((Integer) field(controller, "generation")) == 1,
        "rapid second taps cannot invalidate first connection generation");
    check(field(controller, "discovery") == null,
        "rapid search cannot replace active connection callback");
    check(UFGActivity.beginCalls == 1, "only original role begins");
  }
  public static void main(String[] args) throws Exception {
    UFGActivity.reset(roster(3));
    Handler.clear();
    EditText.nextText = "127.0.0.1";
    try (UFGRoomController controller = new UFGRoomController(new UFGActivity())) {
      String idle = "{\"kind\":\"home\",\"teams\":[]}";
      for (int i = 0; i < 1000; i++) check(controller.ui(idle) == idle, "idle snapshot is reused");
      check(org.json.JSONObject.constructors == 0,
          "inactive room must allocate zero JSON objects across 1000 menu polls");
      // Retain an old dialog callback: it must be harmless if another
      // room starts before Android delivers the callback.
      controller.command("room_join", "");
      AlertDialog.Builder staleDialog = AlertDialog.last;
      check(staleDialog != null && UFGActivity.beginCalls == 0,
          "IP entry waits for the actual dialog button");
      controller.command("room_host", "");
      check((UFGActivity.flags & 3) == 1, "native role is visible immediately at the JNI boundary");
      rapidCommands(controller);
      staleDialog.positive();
      check(((Integer) field(controller, "generation")) == 1 && UFGActivity.beginCalls == 1,
          "stale positive callback cannot reopen host as guest");
      final UFGLanTransport transport = (UFGLanTransport) field(controller, "transport");
      until(() -> transport.listeningPort == UFGLanTransport.PORT, "actual controller host bound");
      try (java.net.Socket probe = new java.net.Socket("127.0.0.1", UFGLanTransport.PORT)) {
      } catch (java.io.IOException e) {
        throw new AssertionError("Local socket access failed: " + e, e);
      }
      Peer peer = new Peer();
      try (UFGLanTransport guest = new UFGLanTransport(peer)) {
        guest.join("127.0.0.1", roster(8));
        until(()
                  -> guest.isConnected() || !peer.failure.isEmpty(),
            "joining transport has an outcome");
        check(peer.failure.isEmpty(), "joining transport failed: " + peer.failure);
        until(()
                  -> UFGActivity.peerEvents == 1 && guest.isConnected() && peer.roster != null,
            "real peer handshake reaches controller nativePeer event");
        check(Arrays.equals(UFGActivity.peerRoster, roster(8)),
            "host JNI receives the joining club bytes");
        rapidCommands(controller);
        Handler.drainReady();
        check(
            transport.isConnected() && (UFGActivity.flags & 3) == 1 && UFGActivity.lostEvents == 0,
            "host remains connected after all rapid taps and pump");
      }
    }
    // The joining side follows the production EditText/positive-button path.
    UFGActivity.reset(roster(3));
    Handler.clear();
    EditText.nextText = "127.0.0.1";
    Peer peer = new Peer();
    try (UFGLanTransport host = new UFGLanTransport(peer)) {
      host.host(roster(8), UFGLanTransport.PORT, false);
      until(() -> host.listeningPort == UFGLanTransport.PORT, "guest test host bound");
      try (UFGRoomController controller = new UFGRoomController(new UFGActivity())) {
        controller.command("room_join", "");
        AlertDialog.Builder dialog = AlertDialog.last;
        dialog.positive();
        check((UFGActivity.flags & 3) == 2, "actual positive callback begins guest role");
        rapidCommands(controller);
        dialog.positive();
        until(()
                  -> UFGActivity.peerEvents == 1 && host.isConnected() && peer.roster != null,
            "actual joining controller publishes nativePeer after dialog and rapid taps");
        UFGLanTransport transport = (UFGLanTransport) field(controller, "transport");
        check(transport.isConnected() && Arrays.equals(UFGActivity.peerRoster, roster(8)),
            "guest JNI receives host club");
        check(UFGActivity.beginCalls == 1 && UFGActivity.lostEvents == 0
                && ((Integer) field(controller, "generation")) == 1,
            "one stable joining session with no silent stale callback");
      }
    }
    Handler.clear();
    System.out.println(
        "PASS actual UFGRoomController: host and guest dialog paths survive 36 rapid search/join/host taps each plus stale positive callbacks; real localhost TCP on47730 reaches nativePeer exactly once with both club rosters; pump preserves active role. Android/JNI boundaries captured; two physical phones not tested.");
  }
}
