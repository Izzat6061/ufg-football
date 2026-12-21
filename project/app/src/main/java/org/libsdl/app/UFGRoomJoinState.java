// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.util.LinkedHashMap;
import java.util.Map;

/** The join button has an immediate, bounded outcome even before native UI catches up. */
final class UFGRoomJoinState {
  private final Map<String, Integer> rooms = new LinkedHashMap<>();
  private String status = "";
  private boolean connecting, failed;
  private long deadline;
  synchronized void begin(boolean host, long now) {
    failed = false;
    connecting = !host;
    deadline = now + 12000;
    status = host ? "Открываем комнату…" : "Подключаемся к комнате…";
  }
  synchronized void connected() {
    connecting = false;
    failed = false;
    status = "Соединение установлено. Проверяем составы…";
  }
  synchronized void update(String text, boolean terminal) {
    status = text;
    if (terminal) {
      connecting = false;
      failed = true;
    }
  }
  synchronized boolean expired(long now) {
    if (connecting && now >= deadline) {
      connecting = false;
      failed = true;
      status = "Нет ответа от комнаты. Проверьте Wi-Fi / точку доступа и IP. Попробуйте снова.";
      return true;
    }
    return false;
  }
  synchronized boolean connecting() {
    return connecting;
  }
  synchronized boolean failed() {
    return failed;
  }
  synchronized String status() {
    return status;
  }
  synchronized void clear() {
    status = "";
    connecting = failed = false;
    rooms.clear();
  }
  synchronized void search() {
    rooms.clear();
    connecting = failed = false;
    deadline = 0;
    status = "Ищем комнаты в этой Wi-Fi / точке доступа…";
  }
  synchronized boolean found(String ip, int club) {
    if (!UFGLanTransport.addressAllowed(ip) || club <= 0 || rooms.containsKey(ip))
      return false;
    rooms.put(ip, club);
    return true;
  }
  synchronized String[] addresses() {
    return rooms.keySet().toArray(new String[0]);
  }
}
