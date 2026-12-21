// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.net.*;
import java.io.*;
import java.util.*;
import java.util.concurrent.atomic.*;
import java.nio.charset.StandardCharsets;
final class UFGRoomConnectionTest {
  static void check(boolean b, String text) {
    if (!b)
      throw new AssertionError(text);
  }
  static void until(java.util.function.BooleanSupplier b, String text) throws Exception {
    long end = System.nanoTime() + 5000000000L;
    while (!b.getAsBoolean() && System.nanoTime() < end) Thread.sleep(5);
    check(b.getAsBoolean(), text);
  }
  static final class Endpoint implements UFGLanTransport.Listener {
    volatile String message = "";
    volatile boolean terminal;
    final AtomicInteger found = new AtomicInteger(), finished = new AtomicInteger();
    volatile int count;
    public void connected(byte[] b, String ip) {}
    public void received(int t, byte[] b) {}
    public void status(String text, boolean failed) {
      message = text;
      terminal = failed;
    }
    public void found(String ip, int club) {
      found.incrementAndGet();
    }
    public void searchFinished(int n) {
      count = n;
      finished.incrementAndGet();
    }
  }
  static Thread daemon(Runnable r) {
    Thread t = new Thread(r);
    t.setDaemon(true);
    t.start();
    return t;
  }
  public static void main(String[] args) throws Exception {
    UFGRoomJoinState state = new UFGRoomJoinState();
    state.begin(false, 100);
    check(
        state.connecting() && !state.status().isEmpty(), "join press has immediate visible state");
    check(!state.expired(12099) && state.expired(12100) && state.failed() && !state.expired(99999),
        "silent join has one bounded terminal result");
    state.begin(false, 20000);
    state.connected();
    check(!state.connecting() && !state.failed() && !state.expired(99999),
        "success cancels deadline");
    state.update("permission", true);
    check(
        state.failed() && state.status().equals("permission"), "transport failure remains visible");
    state.search();
    check(state.found("192.168.43.1", 3) && !state.found("192.168.43.1", 3)
            && !state.found("example.com", 3) && !state.found("10.0.0.2", 0)
            && state.addresses().length == 1,
        "room choices deduplicated and validated");
    state.clear();
    check(state.addresses().length == 0 && !state.failed(),
        "leave clears prior room choices and errors");
    byte[] profile = new byte[64];
    profile[8] = 3;
    int closedPort;
    try (ServerSocket reserve = new ServerSocket(0)) {
      closedPort = reserve.getLocalPort();
    }
    Endpoint refused = new Endpoint();
    try (UFGLanTransport join = new UFGLanTransport(refused)) {
      join.join("127.0.0.1", profile, closedPort);
      until(() -> refused.terminal, "closed room emits failure");
      check(refused.message.contains("IP"), "connection refusal explains how to retry");
    }
    Endpoint mismatch = new Endpoint();
    try (ServerSocket old = new ServerSocket(0);
         UFGLanTransport join = new UFGLanTransport(mismatch)) {
      daemon(() -> {
        try (Socket s = old.accept()) {
          DataOutputStream o = new DataOutputStream(s.getOutputStream());
          o.writeInt(0x55464752);
          o.writeInt(1);
          o.writeInt(UFGLanTransport.BUILD - 1);
          o.flush();
          Thread.sleep(100);
        } catch (Exception e) {
          throw new RuntimeException(e);
        }
      });
      join.join("127.0.0.1", profile, old.getLocalPort());
      until(() -> mismatch.terminal, "old APK emits failure");
      check(mismatch.message.contains("APK"), "version failure names APK update");
    }
    Endpoint cancelled = new Endpoint();
    try (ServerSocket silent = new ServerSocket(0);
         UFGLanTransport join = new UFGLanTransport(cancelled)) {
      AtomicBoolean accepted = new AtomicBoolean();
      daemon(() -> {
        try (Socket s = silent.accept()) {
          accepted.set(true);
          s.getInputStream().read(new byte[128]);
          Thread.sleep(1200);
        } catch (Exception ignored) {
        }
      });
      join.join("127.0.0.1", profile, silent.getLocalPort());
      until(accepted::get, "silent room accepts TCP");
      join.close();
      Thread.sleep(100);
      check(!cancelled.terminal && !join.isConnected(),
          "cancelled handshake cannot publish stale failure");
    }
    check(UFGLanTransport.failure("join", new SecurityException()).contains("доступ"),
        "permission errors explained");
    check(UFGLanTransport
              .failure("join", new SocketException("socket failed: EACCES (Permission denied)"))
              .contains("доступ"),
        "Android-style socket permission denial explained");
    check(UFGLanTransport.failure("join", new SocketTimeoutException()).contains("вовремя"),
        "timeout errors explained");
    Endpoint discovery = new Endpoint();
    try (DatagramSocket responder = new DatagramSocket(0, InetAddress.getByName("127.0.0.1"));
         UFGLanTransport search = new UFGLanTransport(discovery)) {
      responder.setSoTimeout(3000);
      AtomicInteger queries = new AtomicInteger();
      daemon(() -> {
        try {
          for (int q = 0; q < 2; q++) {
            byte[] buf = new byte[128];
            DatagramPacket p = new DatagramPacket(buf, buf.length);
            responder.receive(p);
            queries.incrementAndGet();
            check(new String(p.getData(), 0, p.getLength(), StandardCharsets.US_ASCII)
                      .equals("UFG_FIND_33"),
                "actual production query");
            for (String reply : new String[] {"UFG_ROOM_30 3", "UFG_ROOM_33 0", "UFG_ROOM_33 3",
                     "UFG_ROOM_33 3", "UFG_ROOM_33 3"}) {
              byte[] b = reply.getBytes(StandardCharsets.US_ASCII);
              responder.send(new DatagramPacket(b, b.length, p.getAddress(), p.getPort()));
            }
          }
        } catch (Exception e) {
          throw new RuntimeException(e);
        }
      });
      search.search(Collections.singletonList(InetAddress.getByName("127.0.0.1")),
          responder.getLocalPort(), 1800);
      until(
          () -> discovery.finished.get() > 0, "discovery completes and emits one result callback");
      check(queries.get() == 2 && discovery.found.get() == 1 && discovery.count == 1
              && discovery.finished.get() == 1,
          "duplicate UDP replies/old APK/invalid club never stack room choices; retries survive lost queries");
    }
    Endpoint stopped = new Endpoint();
    try (UFGLanTransport search = new UFGLanTransport(stopped)) {
      search.search(Collections.singletonList(InetAddress.getByName("127.0.0.1")), 9, 1000);
      search.close();
      Thread.sleep(400);
      check(stopped.finished.get() == 0, "cancelled search never opens stale chooser");
    }
    System.out.println(
        "PASS room connection: immediate feedback, 12s deadline, failure/retry/reset, real TCP refusal/version mismatch/cancel, permission mapping, real UDP duplicate filtering/retry/single chooser and cancellation. Desktop sockets; two phones not measured.");
  }
}
