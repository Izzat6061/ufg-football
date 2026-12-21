// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.util.*;
import java.util.concurrent.atomic.*;
import java.util.function.BooleanSupplier;
import java.net.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
final class UFGLanTransportTest {
  static void check(boolean b, String message) {
    if (!b)
      throw new AssertionError(message);
  }
  static void until(BooleanSupplier b, String message) throws Exception {
    long end = System.nanoTime() + 6000000000L;
    while (!b.getAsBoolean() && System.nanoTime() < end) Thread.sleep(5);
    check(b.getAsBoolean(), message);
  }
  static final class Endpoint implements UFGLanTransport.Listener {
    volatile byte[] roster;
    volatile boolean lost;
    volatile String ui = "";
    final List<Integer> inputs = Collections.synchronizedList(new ArrayList<>());
    final AtomicInteger frame = new AtomicInteger(-1);
    public void connected(byte[] p, String address) {
      roster = p;
      lost = false;
    }
    public void status(String text, boolean terminal) {
      if (terminal)
        lost = true;
    }
    public void received(int type, byte[] p) {
      if (type == UFGLanTransport.INPUT)
        inputs.add((int) p[0]);
      if (type == UFGLanTransport.FRAME)
        frame.set((p[0] & 255) | ((p[1] & 255) << 8));
      if (type == UFGLanTransport.UI)
        ui = new String(p, StandardCharsets.UTF_8);
    }
  }
  static byte[] profile(int club) {
    byte[] b = new byte[64];
    b[0] = 85;
    b[8] = (byte) club;
    return b;
  }
  public static void main(String[] args) throws Exception {
    Endpoint home = new Endpoint(), away = new Endpoint();
    byte[] a = profile(3), b = profile(8);
    try (UFGLanTransport host = new UFGLanTransport(home);
         UFGLanTransport guest = new UFGLanTransport(away)) {
      host.host(a, 0, false);
      until(() -> host.listeningPort > 0, "host bound");
      // An obsolete/incompatible APK must not occupy the only guest slot.
      try (Socket obsolete = new Socket("127.0.0.1", host.listeningPort)) {
        DataOutputStream out = new DataOutputStream(obsolete.getOutputStream());
        out.writeInt(0x55464752);
        out.writeInt(1);
        out.writeInt(29);
        out.writeInt(64);
        out.write(b);
        out.flush();
      }
      guest.join("127.0.0.1", b, host.listeningPort);
      until(()
                -> host.isConnected() && guest.isConnected() && home.roster != null
              && away.roster != null,
          "two real LAN peers handshake");
      check(Arrays.equals(home.roster, b) && Arrays.equals(away.roster, a),
          "each peer receives the other saved club");
      for (int i = 0; i < 100; i++)
        check(guest.send(UFGLanTransport.INPUT, new byte[] {(byte) i}),
            "ordered press/release queue accepted");
      for (int i = 0; i <= 500; i++) {
        byte[] f = new byte[10000];
        f[0] = (byte) i;
        f[1] = (byte) (i >> 8);
        check(host.send(UFGLanTransport.FRAME, f), "replaceable frame accepted");
      }
      check(host.send(UFGLanTransport.UI, "Gol 2:1 · Состав".getBytes(StandardCharsets.UTF_8)),
          "UI queued");
      until(()
                -> home.inputs.size() == 100 && away.frame.get() == 500 && !away.ui.isEmpty(),
          "input/frame/UI delivery under snapshot backpressure");
      for (int i = 0; i < 100; i++)
        check(home.inputs.get(i) == i, "input edges never reordered/dropped");
      check(away.ui.equals("Gol 2:1 · Состав"), "UTF-8 state preserved");
      host.close();
      until(() -> away.lost && !guest.isConnected(), "disconnect detected and socket stopped");
      home.roster = away.roster = null;
      host.host(a, 0, false);
      until(() -> host.listeningPort > 0, "reopen room");
      guest.join("127.0.0.1", b, host.listeningPort);
      until(()
                -> home.roster != null && away.roster != null && guest.isConnected(),
          "reconnect cleanly with no stale generation");
    }
    Endpoint malformed = new Endpoint();
    try (UFGLanTransport host = new UFGLanTransport(malformed)) {
      host.host(a, 0, false);
      until(() -> host.listeningPort > 0, "malformed test bound");
      try (Socket peer = new Socket("127.0.0.1", host.listeningPort)) {
        DataInputStream in = new DataInputStream(peer.getInputStream());
        DataOutputStream out = new DataOutputStream(peer.getOutputStream());
        out.writeInt(0x55464752);
        out.writeInt(1);
        out.writeInt(UFGLanTransport.BUILD);
        out.writeInt(b.length);
        out.write(b);
        out.flush();
        check(in.readInt() == 0x55464752 && in.readInt() == 1
                && in.readInt() == UFGLanTransport.BUILD,
            "raw peer header");
        int n = in.readInt();
        byte[] other = new byte[n];
        in.readFully(other);
        until(host::isConnected, "raw peer connected");
        out.writeInt(Integer.MAX_VALUE);
        out.flush();
        until(() -> malformed.lost, "unbounded length rejected without allocation");
      }
    }
    check(UFGLanTransport.addressAllowed("192.168.43.1")
            && UFGLanTransport.addressAllowed("10.0.0.1")
            && !UFGLanTransport.addressAllowed("example.com")
            && !UFGLanTransport.addressAllowed("192.168.1.999"),
        "hotspot addresses validated");
    System.out.println(
        "PASS real TCP room transport: two club handshakes, old-version rejection, 100 ordered input edges, newest-frame backpressure, UTF-8 HUD, disconnect/reconnect and malformed-length bounds; desktop loopback, not a two-phone Wi-Fi test.");
  }
}
