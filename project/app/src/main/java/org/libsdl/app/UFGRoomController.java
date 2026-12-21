// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import android.app.AlertDialog;
import android.os.Handler;
import android.os.Looper;
import android.widget.EditText;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import org.json.JSONObject;

/** Owns a single local room. Socket callbacks only enqueue native events. */
final class UFGRoomController implements AutoCloseable {
  private final UFGActivity activity;
  private final Handler handler = new Handler(Looper.getMainLooper());
  private UFGLanTransport transport;
  private UFGLanTransport discovery;
  private volatile String remoteUi;
  private final UFGRoomJoinState joinState = new UFGRoomJoinState();
  private volatile int generation;
  private volatile boolean closed;
  UFGRoomController(UFGActivity activity) {
    this.activity = activity;
    handler.post(pump);
  }
  private final Runnable pump = new Runnable() {
    public void run() {
      if (closed)
        return;
      if (joinState.expired(android.os.SystemClock.uptimeMillis())) {
        if (transport != null)
          transport.close();
        UFGActivity.nativeRoomEvent(101, null, joinState.status());
      }
      for (int i = 0; i < 12; i++) {
        byte[] packet = UFGActivity.nativeRoomPoll();
        if (packet == null || packet.length == 0)
          break;
        UFGLanTransport t = transport;
        if (t != null && t.isConnected()
            && !t.send(packet[0] & 255, Arrays.copyOfRange(packet, 1, packet.length)))
          UFGActivity.nativeRoomEvent(101, null, "Aloqa navbati to'ldi. Xonaga qayta ulaning.");
      }
      if (transport != null && (UFGActivity.nativeRoomFlags() & 3) == 0) {
        final UFGLanTransport old = transport;
        transport = null;
        remoteUi = null;
        joinState.clear();
        handler.postDelayed(old::close, 150);
      }
      handler.postDelayed(this, 10);
    }
  };
  String ui(String local) {
    int f = UFGActivity.nativeRoomFlags();
    String remote = remoteUi;
    // An inactive room must not parse every large menu/market snapshot.
    if ((f & 3) == 0 && !joinState.connecting() && !joinState.failed())
      return local;
    if ((f & 3) == 2 && (f & 4) != 0 && (f & 8) != 0 && (f & 16) != 0 && (f & 32) == 0
        && remote != null)
      return remote;
    try {
      JSONObject json = new JSONObject(local);
      if ("room".equals(json.optString("kind"))) {
        if (joinState.connecting() || joinState.failed())
          json.put("roomStatus", joinState.status());
        if (joinState.failed())
          json.put("kind", "roomLost");
        return json.toString();
      }
    } catch (Exception ignored) {
    }
    return local;
  }
  boolean command(String id, String value) {
    // A second tap must not invalidate callbacks of the room already opening.
    if ((id.equals("room_host") || id.equals("room_join") || id.equals("room_search"))
        && (UFGActivity.nativeRoomFlags() & 3) != 0)
      return true;
    if (id.equals("room_host")) {
      open(true, "");
      return true;
    }
    if (id.equals("room_join")) {
      joinDialog();
      return true;
    }
    if (id.equals("room_search")) {
      search();
      return true;
    }
    int flags = UFGActivity.nativeRoomFlags();
    if ((flags & 3) == 2 && (flags & 4) != 0 && !id.equals("room_leave")) {
      if (allowed(id)) {
        UFGLanTransport t = transport;
        if (t != null && !t.send(UFGLanTransport.ACTION, id.getBytes(StandardCharsets.UTF_8)))
          UFGActivity.nativeRoomEvent(101, null, "Aloqa uzildi");
      }
      return true;
    }
    return false;
  }
  static boolean allowed(String id) {
    return id.equals("pause") || id.equals("button_resume") || id.equals("broadcast_skip")
        || id.equals("broadcast_skip_goal") || id.equals("presentation_skip")
        || id.equals("break_resume") || id.equals("result_continue") || id.equals("break_continue")
        || id.equals("break_stats");
  }
  private void open(boolean host, String ip) {
    open(host, ip, 0);
  }
  private void open(final boolean host, final String ip, final int attempt) {
    if ((UFGActivity.nativeRoomFlags() & 3) != 0)
      return;
    byte[] roster = UFGActivity.nativeRoomRoster();
    if (roster == null || roster.length < 16) {
      // 2027.29: the native side rebuilds the squad twice a second while it is missing - give
      // it a moment before telling the player it is not ready.
      if (attempt < 3) {
        new android.os.Handler(android.os.Looper.getMainLooper())
            .postDelayed(() -> open(host, ip, attempt + 1), 400);
        return;
      }
      feedback("Состав клуба ещё не готов. Выберите клуб и повторите подключение.");
      return;
    }
    if (!host && !UFGLanTransport.addressAllowed(ip)) {
      feedback(
          "Введите местный IP комнаты, например 192.168.43.1. Оба телефона должны быть подключены к одной точке доступа.");
      return;
    }
    final int run = ++generation;
    if (discovery != null) {
      discovery.close();
      discovery = null;
    }
    if (transport != null)
      transport.close();
    remoteUi = null;
    joinState.begin(host, android.os.SystemClock.uptimeMillis());
    UFGActivity.nativeRoomBegin(host ? 1 : 2);
    transport = new UFGLanTransport(new UFGLanTransport.Listener() {
      private boolean current() {
        return !closed && generation == run;
      }
      public void connected(byte[] other, String address) {
        if (current()) {
          joinState.connected();
          UFGActivity.nativeRoomEvent(100, other, address);
        }
      }
      public void received(int type, byte[] data) {
        if (!current())
          return;
        if (type == UFGLanTransport.UI) {
          try {
            JSONObject json = new JSONObject(new String(data, StandardCharsets.UTF_8));
            json.put("playerName", json.optString("roomGuestPlayerName"));
            json.put("defending", json.optBoolean("roomGuestDefending"));
            json.put("clearance", json.optBoolean("roomGuestClearance"));
            remoteUi = json.toString();
          } catch (Exception ignored) {
          }
          return;
        }
        UFGActivity.nativeRoomReceive(type, data);
      }
      public void status(String text, boolean terminal) {
        if (current()) {
          joinState.update(text, terminal);
          UFGActivity.nativeRoomEvent(terminal ? 101 : 102, null, text);
        }
      }
    });
    UFGActivity.nativeRoomEvent(
        103, null, android.text.TextUtils.join("  /  ", UFGLanTransport.addresses()));
    if (host)
      transport.host(roster);
    else
      transport.join(ip, roster);
  }
  private void feedback(String text) {
    joinState.update(text, true);
    UFGActivity.nativeRoomEvent(102, null, text);
    new AlertDialog.Builder(activity)
        .setTitle("Подключение к комнате")
        .setMessage(text)
        .setPositiveButton("Понятно", null)
        .show();
  }
  private void joinDialog() {
    EditText input = new EditText(activity);
    input.setSingleLine(true);
    input.setHint("192.168.43.1");
    input.setInputType(android.text.InputType.TYPE_CLASS_PHONE);
    new AlertDialog.Builder(activity)
        .setTitle("IP адрес комнаты")
        .setMessage(
            "Подключитесь к одному Wi-Fi / точке доступа. Введите IP, показанный у хозяина комнаты.")
        .setView(input)
        .setPositiveButton("Подключиться", (d, w) -> open(false, input.getText().toString().trim()))
        .setNegativeButton("Отмена", null)
        .show();
  }
  private void search() {
    if ((UFGActivity.nativeRoomFlags() & 3) != 0)
      return;
    joinState.search();
    UFGActivity.nativeRoomEvent(102, null, joinState.status());
    final int run = ++generation;
    if (discovery != null)
      discovery.close();
    discovery = new UFGLanTransport(new UFGLanTransport.Listener() {
      public void connected(byte[] b, String s) {}
      public void received(int t, byte[] b) {}
      public void status(String s, boolean terminal) {
        if (run == generation && !closed) {
          joinState.update(s, false);
          UFGActivity.nativeRoomEvent(102, null, s);
        }
      }
      public void found(String ip, int club) {
        if (run == generation && !closed)
          joinState.found(ip, club);
      }
      public void searchFinished(int count) {
        handler.post(() -> {
          if (run != generation || closed)
            return;
          String[] ips = joinState.addresses();
          if (ips.length == 0) {
            new AlertDialog.Builder(activity)
                .setTitle("Комната не найдена")
                .setMessage(
                    "Создайте комнату на первом телефоне. Оба телефона должны быть в одной Wi-Fi / точке доступа. Также можно ввести IP вручную.")
                .setPositiveButton("Ввести IP", (d, w) -> joinDialog())
                .setNegativeButton("Закрыть", null)
                .show();
          } else
            new AlertDialog.Builder(activity)
                .setTitle("Выберите комнату — подключиться")
                .setItems(ips, (d, index) -> open(false, ips[index]))
                .setNegativeButton("Отмена", null)
                .show();
        });
      }
    });
    discovery.search();
  }
  @Override
  public void close() {
    closed = true;
    ++generation;
    handler.removeCallbacks(pump);
    if (transport != null)
      transport.close();
    if (discovery != null)
      discovery.close();
    transport = null;
    remoteUi = null;
  }
}
