// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;

import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.EOFException;
import java.io.IOException;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.InterfaceAddress;
import java.net.NetworkInterface;
import java.net.ServerSocket;
import java.net.Socket;
import java.net.InetSocketAddress;
import java.net.SocketTimeoutException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/** Local-network transport only. No engine work or Android UI runs on these threads. */
final class UFGLanTransport implements AutoCloseable {
  static final int BUILD = 33, PROTOCOL = 1,  // 2027.25: squads to 50 (native room::Build)
                   PORT = 47730, DISCOVERY_PORT = 47731;
  static final int START = 2, READY = 3, INPUT = 4, FRAME = 5, UI = 6, ACTION = 7, LEAVE = 8,
                   PING = 9, PONG = 10;
  private static final int MAGIC = 0x55464752, MAX_PACKET = 65536;
  interface Listener {
    void connected(byte[] peerRoster, String address);
    void received(int type, byte[] payload);
    void status(String message, boolean terminal);
    default void found(String address, int club) {}
    default void searchFinished(int count) {}
  }
  private static final class Packet {
    final int type;
    final byte[] bytes;
    Packet(int t, byte[] b) {
      type = t;
      bytes = b;
    }
  }
  private final Listener listener;
  private final Object queueLock = new Object();
  private final ArrayDeque<Packet> queue = new ArrayDeque<>();
  private Packet latestFrame, latestUi;
  private volatile boolean running, connected;
  private volatile int generation;
  private volatile Socket socket;
  private volatile ServerSocket server;
  private volatile DatagramSocket discovery;
  private volatile long lastReceive;
  volatile int listeningPort;
  private byte[] roster;
  UFGLanTransport(Listener listener) {
    this.listener = listener;
  }
  private synchronized boolean install(Socket peer, int run) {
    if (!running || generation != run)
      return false;
    socket = peer;
    return true;
  }
  private static void thread(String name, Runnable run) {
    Thread t = new Thread(run, name);
    t.setDaemon(true);
    t.start();
  }
  static boolean addressAllowed(String value) {
    if (value == null || !value.matches("[0-9]{1,3}(\\.[0-9]{1,3}){3}"))
      return false;
    String[] p = value.split("\\.");
    int[] n = new int[4];
    for (int i = 0; i < 4; i++) {
      n[i] = Integer.parseInt(p[i]);
      if (n[i] > 255)
        return false;
    }
    return n[0] == 10 || n[0] == 127 || n[0] == 192 && n[1] == 168
        || n[0] == 172 && n[1] >= 16 && n[1] <= 31 || n[0] == 169 && n[1] == 254;
  }
  static List<String> addresses() {
    List<String> result = new ArrayList<>();
    try {
      for (NetworkInterface n : Collections.list(NetworkInterface.getNetworkInterfaces()))
        if (n.isUp() && !n.isLoopback())
          for (InetAddress a : Collections.list(n.getInetAddresses()))
            if (a instanceof Inet4Address && addressAllowed(a.getHostAddress()))
              result.add(a.getHostAddress());
    } catch (Exception ignored) {
    }
    return result;
  }
  void host(byte[] profile) {
    host(profile, PORT, true);
  }
  void host(byte[] profile, int port, boolean advertise) {
    close();
    if (profile == null || profile.length < 16 || profile.length > 4096) {
      listener.status("Avval klub va tarkibni tanlang", true);
      return;
    }
    roster = profile.clone();
    running = true;
    final int run = ++generation;
    thread("UFG room accept", () -> {
      try (ServerSocket acceptor = new ServerSocket()) {
        synchronized (this) {
          if (!running || generation != run)
            return;
          acceptor.setReuseAddress(true);
          acceptor.bind(new InetSocketAddress(port));
          server = acceptor;
          listeningPort = acceptor.getLocalPort();
        }
        listener.status("Xona ochildi. Do'stingiz shu Wi-Fi yoki hotspotga ulansin.", false);
        if (advertise)
          advertise(run);
        while (running && generation == run && !connected) {
          Socket candidate = acceptor.accept();
          if (!install(candidate, run)) {
            candidate.close();
            return;
          }
          try {
            handshake(candidate, run);
            break;
          } catch (IOException e) {
            try {
              candidate.close();
            } catch (IOException ignored) {
            }
            if (running && generation == run)
              listener.status(
                  "Ulanish qabul qilinmadi: ikkala telefonda bir xil versiya kerak.", false);
          }
        }
      } catch (IOException | SecurityException e) {
        if (running && generation == run)
          fail(run, failure("host", e));
      }
    });
  }
  void join(String address, byte[] profile) {
    join(address, profile, PORT);
  }
  void join(String address, byte[] profile, int port) {
    close();
    if (!addressAllowed(address) || profile == null || profile.length < 16
        || profile.length > 4096) {
      listener.status("Xonaning mahalliy IP manzilini va klubni tekshiring", true);
      return;
    }
    roster = profile.clone();
    running = true;
    final int run = ++generation;
    thread("UFG room connect", () -> {
      Socket candidate = new Socket();
      if (!install(candidate, run))
        return;
      try {
        listener.status("Xonaga ulanyapti…", false);
        candidate.connect(new InetSocketAddress(address, port), 5000);
        handshake(candidate, run);
      } catch (IOException | SecurityException e) {
        try {
          candidate.close();
        } catch (IOException ignored) {
        }
        if (running && generation == run)
          fail(run, failure("join", e));
      }
    });
  }
  private void handshake(Socket peer, int run) throws IOException {
    peer.setTcpNoDelay(true);
    peer.setKeepAlive(true);
    peer.setSoTimeout(6000);
    DataInputStream in = new DataInputStream(peer.getInputStream());
    DataOutputStream out = new DataOutputStream(peer.getOutputStream());
    out.writeInt(MAGIC);
    out.writeInt(PROTOCOL);
    out.writeInt(BUILD);
    out.writeInt(roster.length);
    out.write(roster);
    out.flush();
    if (in.readInt() != MAGIC || in.readInt() != PROTOCOL || in.readInt() != BUILD)
      throw new IOException("version");
    int size = in.readInt();
    if (size < 16 || size > 4096)
      throw new IOException("roster size");
    byte[] other = new byte[size];
    in.readFully(other);
    synchronized (this) {
      if (!running || generation != run)
        throw new EOFException();
      connected = true;
      lastReceive = System.nanoTime();
    }
    listener.connected(other, peer.getInetAddress().getHostAddress());
    thread("UFG room writer", () -> write(out, run));
    thread("UFG room reader", () -> read(in, run));
  }
  boolean isConnected() {
    return connected;
  }
  boolean send(int type, byte[] bytes) {
    if (!connected || bytes == null || bytes.length > MAX_PACKET - 1 || type < START
        || type > LEAVE)
      return false;
    // Inputs/control are ordered; frames/UI are replaceable snapshots.
    synchronized (queueLock) {
      Packet p = new Packet(type, bytes);
      if (type == FRAME)
        latestFrame = p;
      else if (type == UI)
        latestUi = p;
      else {
        if (queue.size() >= 128)
          return false;
        queue.addLast(p);
      }
      queueLock.notifyAll();
    }
    return true;
  }
  private void write(DataOutputStream out, int run) {
    long lastSend = System.nanoTime();
    boolean uiTurn = false;
    try {
      while (running && connected && generation == run) {
        Packet p = null;
        synchronized (queueLock) {
          if (!queue.isEmpty())
            p = queue.removeFirst();
          else if (latestUi != null && (uiTurn || latestFrame == null)) {
            p = latestUi;
            latestUi = null;
            uiTurn = false;
          } else if (latestFrame != null) {
            p = latestFrame;
            latestFrame = null;
            uiTurn = true;
          } else
            queueLock.wait(100);
        }
        if (p == null && System.nanoTime() - lastSend > 1000000000L)
          p = new Packet(PING, new byte[0]);
        if (p != null) {
          out.writeInt(p.bytes.length + 1);
          out.writeByte(p.type);
          out.write(p.bytes);
          out.flush();
          lastSend = System.nanoTime();
        }
        if (System.nanoTime() - lastReceive > 6000000000L)
          throw new IOException("timeout");
      }
    } catch (Exception e) {
      if (running && generation == run)
        fail(run, "Do'stingiz bilan aloqa uzildi. O'yin to'xtatildi.");
    }
  }
  private void read(DataInputStream in, int run) {
    try {
      while (running && connected && generation == run) {
        int length = in.readInt();
        if (length < 1 || length > MAX_PACKET)
          throw new IOException("packet size");
        int type = in.readUnsignedByte();
        if (type < START || type > PONG)
          throw new IOException("packet type");
        byte[] bytes = new byte[length - 1];
        in.readFully(bytes);
        lastReceive = System.nanoTime();
        if (type == PING) {
          synchronized (queueLock) {
            if (queue.size() < 128)
              queue.addLast(new Packet(PONG, new byte[0]));
            queueLock.notifyAll();
          }
        } else if (type != PONG)
          listener.received(type, bytes);
      }
    } catch (IOException e) {
      if (running && generation == run)
        fail(run, "Do'stingiz bilan aloqa uzildi. O'yin to'xtatildi.");
    }
  }
  static String failure(String step, Exception e) {
    String detail = e.getMessage() == null ? "" : e.getMessage().toLowerCase(java.util.Locale.ROOT);
    if (e instanceof SecurityException || detail.contains("permission denied")
        || detail.contains("access denied") || detail.contains("eacces")
        || detail.contains("operation not permitted"))
      return "Телефон запретил доступ к локальной сети. Разрешите его для UFG в настройках приложения и повторите подключение.";
    if ("version".equals(e.getMessage()))
      return "Версии игры различаются. Установите одинаковую новую APK на оба телефона.";
    if (e instanceof SocketTimeoutException)
      return "Комната не ответила вовремя. Проверьте IP и подключение обоих телефонов к одной точке доступа.";
    if (e instanceof java.net.ConnectException)
      return "Не удалось подключиться. Убедитесь, что комната открыта, IP верный и телефоны в одной Wi-Fi / точке доступа.";
    return "host".equals(step)
        ? "Не удалось открыть комнату. Закройте другую комнату и проверьте Wi-Fi / точку доступа."
        : "Связь с комнатой прервалась при подключении. Откройте комнату заново и повторите попытку.";
  }
  private synchronized void fail(int run, String reason) {
    if (run != generation || !running)
      return;
    close();
    listener.status(reason, true);
  }
  private void advertise(int run) {
    thread("UFG room discovery", () -> {
      try (DatagramSocket udp = new DatagramSocket(DISCOVERY_PORT)) {
        discovery = udp;
        udp.setSoTimeout(1000);
        byte[] bytes = new byte[128];
        while (running && generation == run && !connected) {
          try {
            DatagramPacket request = new DatagramPacket(bytes, bytes.length);
            udp.receive(request);
            String text = new String(request.getData(), request.getOffset(), request.getLength(),
                StandardCharsets.US_ASCII);
            if (text.equals("UFG_FIND_" + BUILD)) {
              int club = roster.length >= 12 ? (roster[8] & 255) | ((roster[9] & 255) << 8)
                      | ((roster[10] & 255) << 16) | ((roster[11] & 255) << 24)
                                             : 0;
              byte[] answer = ("UFG_ROOM_" + BUILD + " " + club).getBytes(StandardCharsets.US_ASCII);
              udp.send(new DatagramPacket(
                  answer, answer.length, request.getAddress(), request.getPort()));
            }
          } catch (SocketTimeoutException ignored) {
          }
        }
      } catch (IOException | SecurityException e) {
        if (running && generation == run && !connected)
          listener.status(
              "Автопоиск комнаты недоступен. Подключитесь по IP, показанному на экране.", false);
      }
    });
  }
  void search() {
    search(null, DISCOVERY_PORT, 3000);
  }
  // The same UDP receive path also accepts a loopback target for desktop regression tests.
  void search(List<InetAddress> explicitTargets, int port, long durationMs) {
    final int run = generation;
    thread("UFG room search", () -> {
      java.util.Set<String> found = new java.util.LinkedHashSet<>();
      try (DatagramSocket udp = new DatagramSocket()) {
        synchronized (this) {
          if (generation != run)
            return;
          discovery = udp;
        }
        udp.setBroadcast(true);
        udp.setSoTimeout(350);
        List<InetAddress> targets = new ArrayList<>();
        if (explicitTargets != null)
          targets.addAll(explicitTargets);
        else {
          targets.add(InetAddress.getByName("255.255.255.255"));
          try {
            for (NetworkInterface n : Collections.list(NetworkInterface.getNetworkInterfaces()))
              for (InterfaceAddress a : n.getInterfaceAddresses())
                if (a.getBroadcast() != null && !targets.contains(a.getBroadcast()))
                  targets.add(a.getBroadcast());
          } catch (Exception ignored) {
          }
        }
        byte[] query = ("UFG_FIND_" + BUILD).getBytes(StandardCharsets.US_ASCII);
        long end = System.nanoTime() + durationMs * 1000000L, nextQuery = 0;
        byte[] buffer = new byte[128];
        while (generation == run && System.nanoTime() < end) {
          try {
            DatagramPacket answer = new DatagramPacket(buffer, buffer.length);
            udp.receive(answer);
            String text = new String(answer.getData(), answer.getOffset(), answer.getLength(),
                       StandardCharsets.US_ASCII),
                   ip = answer.getAddress().getHostAddress();
            if (text.matches("UFG_ROOM_" + BUILD + " [0-9]{1,7}") && addressAllowed(ip)) {
              int club = Integer.parseInt(text.substring(12));
              if (club > 0 && found.add(ip))
                listener.found(ip, club);
            }
          } catch (SocketTimeoutException ignored) {
          } finally {
            if (generation == run && System.nanoTime() >= nextQuery) {
              for (InetAddress address : targets) try {
                  udp.send(new DatagramPacket(query, query.length, address, port));
                } catch (IOException ignored) {
                }
              nextQuery = System.nanoTime() + 900000000L;
            }
          }
        }
      } catch (IOException | SecurityException e) {
        if (generation == run)
          listener.status("Автоматический поиск недоступен. Введите IP комнаты вручную.", false);
      } finally {
        if (generation == run) {
          listener.status(found.isEmpty()
                  ? "Комнаты не найдены. Введите IP вручную или повторите поиск."
                  : "Найдены комнаты: " + found.size(),
              false);
          listener.searchFinished(found.size());
        }
      }
    });
  }
  @Override
  public synchronized void close() {
    running = false;
    connected = false;
    listeningPort = 0;
    generation++;
    try {
      if (server != null)
        server.close();
    } catch (IOException ignored) {
    }
    try {
      if (socket != null)
        socket.close();
    } catch (IOException ignored) {
    }
    if (discovery != null)
      discovery.close();
    server = null;
    socket = null;
    discovery = null;
    synchronized (queueLock) {
      queue.clear();
      latestFrame = latestUi = null;
      queueLock.notifyAll();
    }
  }
}
