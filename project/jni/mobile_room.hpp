// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "mobile_room_protocol.hpp"
#include <atomic>
#include <chrono>
#include <mutex>
class Match;
class TeamData;
class Player;
namespace ufg::room {
enum Message { Start = 2, Ready = 3, Inputs = 4, Pose = 5, Ui = 6, Action = 7, Leave = 8 };
enum EventType { Peer = 100, Lost = 101, Status = 102, Addresses = 103, BeginEvent = 104 };
struct Event {
  int type = 0;
  Bytes bytes;
  std::string text;
};
inline std::atomic<int> role{0};  // 0 offline, 1 authoritative host, 2 pose-only guest
inline std::atomic<bool> connected{false}, inMatch{false}, localLoaded{false}, peerReady{false},
    lost{false}, firstFrame{false};
inline std::atomic<std::uint32_t> replicaHomeMask{2047}, replicaAwayMask{2047};
inline bool ReplicaActive(int side, int slot) {
  return ((side == 0 ? replicaHomeMask.load() : replicaAwayMask.load()) & (1u << slot)) != 0;
}
inline std::atomic<int> guestContext{0}, guestSelected{0};
inline std::atomic<float> guestPower{0};
inline std::atomic<std::uint32_t> guestActual{0}, guestClock{0};
inline std::atomic<int> guestHome{0}, guestAway{0};
inline std::mutex mutex, timelineMutex;
inline Timeline timeline;
inline Roster localRoster, peerRoster, homeRoster, awayRoster;
inline std::deque<Event> events;
inline std::deque<Bytes> ordered;
inline Bytes newestPose, newestUi;
inline std::vector<Input> localInputs, remoteInputs;
inline std::uint32_t remoteInputAt = 0;
// 2027.23: guest input heartbeat (see KeepInputAlive) and host stick-release timeout.
inline Input lastLocalInput;
inline std::uint32_t lastLocalInputAt = 0;
constexpr std::uint32_t InputRepeatMs = 50, InputTimeoutMs = 400;
inline std::string statusText, addressText;
inline int durationMinutes = 10;
inline std::uint32_t Now() {
  return std::uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now().time_since_epoch())
                           .count());
}
inline bool Host() {
  return role.load() == 1;
}
inline bool Guest() {
  return role.load() == 2;
}
inline bool Active() {
  return role.load() != 0 && inMatch.load();
}
inline bool AllowAction(const std::string& id) {
  return id == "pause" || id == "button_resume" || id == "broadcast_skip" ||
         id == "broadcast_skip_goal" || id == "presentation_skip" || id == "break_resume" ||
         id == "break_continue" || id == "break_stats" || id == "result_continue" ||
         id == "room_leave";
}
inline void Send(int type, const Bytes& payload = {}) {
  Bytes p;
  p.reserve(payload.size() + 1);
  p.push_back(type);
  p.insert(p.end(), payload.begin(), payload.end());
  std::lock_guard<std::mutex> lock(mutex);
  if (type == Pose)
    newestPose = std::move(p);
  else if (type == Ui)
    newestUi = std::move(p);
  else if (ordered.size() < 64)
    ordered.push_back(std::move(p));
  else
    lost = true;
}
inline void Post(int type, const Bytes& bytes = {}, const std::string& text = "") {
  std::lock_guard<std::mutex> lock(mutex);
  if (events.size() < 32)
    events.push_back({type, bytes, text});
}
inline std::deque<Event> DrainEvents() {
  std::lock_guard<std::mutex> lock(mutex);
  std::deque<Event> out;
  out.swap(events);
  return out;
}
inline void Begin(int value, bool clearEvents = true) {
  role = value;
  connected = false;
  peerReady = false;
  localLoaded = false;
  inMatch = false;
  lost = false;
  firstFrame = false;
  replicaHomeMask = 2047;
  replicaAwayMask = 2047;
  guestContext = 0;
  guestSelected = 0;
  guestPower = 0;
  guestActual = 0;
  guestClock = 0;
  guestHome = 0;
  guestAway = 0;
  {
    std::lock_guard<std::mutex> lock(mutex);
    if (clearEvents)
      events.clear();
    ordered.clear();
    newestPose.clear();
    newestUi.clear();
    localInputs.clear();
    remoteInputs.clear();
    lastLocalInput = {};
    lastLocalInputAt = 0;
    peerRoster = {};
    homeRoster = {};
    awayRoster = {};
    statusText.clear();
  }
  {
    std::lock_guard<std::mutex> lock(timelineMutex);
    timeline.Clear();
  }
}
inline void Close() {
  Begin(0);
}
// 2027.23: the guest's latest input and when it was queued. Android sends no touch events while
// a finger holds the stick still, so the guest repeats its input every 50 ms (KeepInputAlive);
// before, the host saw silence, released the stick after 250 ms and the guest's player stopped
// mid-run.
inline void QueueLocalInput(Input input) {
  if (!Guest() || !inMatch)
    return;
  std::lock_guard<std::mutex> lock(mutex);
  lastLocalInput = input;
  lastLocalInputAt = Now();
  if (localInputs.size() < 128)
    localInputs.push_back(input);
  else {
    localInputs.clear();
    localInputs.push_back({});
    lost = true;
  }
}
inline void KeepInputAlive() {
  if (!Guest() || !inMatch || !connected)
    return;
  Input repeat;
  {
    std::lock_guard<std::mutex> lock(mutex);
    if (std::uint32_t(Now() - lastLocalInputAt) < InputRepeatMs || !lastLocalInput.playing)
      return;
    repeat = lastLocalInput;
  }
  QueueLocalInput(repeat);
}
inline Bytes Poll() {
  {
    std::lock_guard<std::mutex> lock(mutex);
    if (!ordered.empty()) {
      auto p = std::move(ordered.front());
      ordered.pop_front();
      return p;
    }
    if (Guest() && !localInputs.empty()) {
      auto b = EncodeInputs(localInputs);
      localInputs.clear();
      b.insert(b.begin(), Inputs);
      return b;
    }
    if (!newestPose.empty()) {
      auto p = std::move(newestPose);
      newestPose.clear();
      return p;
    }
    if (!newestUi.empty()) {
      auto p = std::move(newestUi);
      newestUi.clear();
      return p;
    }
  }
  return {};
}
inline void Receive(int type, const Bytes& bytes) {
  if (type == Ready) {
    if (Host() && inMatch && bytes.empty())
      peerReady = true;
    return;
  }
  if (type == Inputs && Host() && inMatch) {
    std::vector<Input> batch;
    if (!DecodeInputs(bytes, batch))
      return;
    std::lock_guard<std::mutex> lock(mutex);
    if (remoteInputs.size() + batch.size() > 256) {
      remoteInputs.clear();
      lost = true;
      return;
    }
    remoteInputs.insert(remoteInputs.end(), batch.begin(), batch.end());
    remoteInputAt = Now();
    return;
  }
  if (type == Pose && Guest() && inMatch) {
    Frame frame;
    if (!DecodeFrame(bytes, frame))
      return;
    std::lock_guard<std::mutex> lock(timelineMutex);
    if (timeline.Push(frame, Now())) {
      guestActual = frame.actual;
      guestClock = frame.clock;
      guestHome = frame.home;
      guestAway = frame.away;
      guestContext = frame.guestContext;
      guestSelected = frame.guestSelected;
      guestPower = frame.guestPower;
      firstFrame = true;
    }
    return;
  }
  if ((type == Start && Guest()) || (type == Action && Host()) || type == Leave)
    Post(type, bytes);
}
inline std::vector<Input> DrainRemoteInput() {
  std::lock_guard<std::mutex> lock(mutex);
  std::vector<Input> out;
  out.swap(remoteInputs);
  if (std::uint32_t(Now() - remoteInputAt) > InputTimeoutMs || lost || !connected)
    out.push_back({});
  return out;
}
inline void MarkLoaded() {
  if (!Active())
    return;
  localLoaded = true;
  if (Guest())
    Send(Ready);
}
inline void PublishUi(const std::string& json) {
  if (Host() && inMatch && connected && json.size() <= 65535)
    Send(Ui, Bytes(json.begin(), json.end()));
}
inline Bytes GetLocalRoster() {
  std::lock_guard<std::mutex> lock(mutex);
  return localRoster.valid() ? EncodeRoster(localRoster) : Bytes{};
}
inline void SetLocalRoster(Roster roster) {
  std::lock_guard<std::mutex> lock(mutex);
  localRoster = std::move(roster);
}
bool NormalizeRoster(Roster& roster);
bool ApplyRosters(TeamData* home, TeamData* away);
void Render(Match* match);
void ApplyRemoteInput();
Player* GuestPlayer(Match* match);
}
