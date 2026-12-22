#pragma once
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>
// Offside call shared by the referee (simulation), the match camera, the replay page, the
// renderer (lines) and the Canvas HUD.
// 2027.52: positions and the defenders' line are those at the moment of the pass (they were
// taken when the receiver touched the ball), and the call is shown like a TV broadcast: the
// assistant raises the flag, the camera cuts to him, then a replay of the run slows down and
// freezes on the pass, and only on the frozen frame are the lines drawn.
namespace ufg::offside {
// 2027.53: everything about one call is written and read together. It was nine separate atomics:
// the renderer could draw the new line with the previous attacker.
struct Snapshot {
  unsigned long activeUntil_ms = 0;
  float lineX = 0.f;      // second-last defender (or ball) at the pass
  float attackerX = 0.f;  // offside attacker at the pass
  float attackerY = 0.f;
  float distanceM = 0.f;
  int teamID = 0;  // attacking team
  unsigned long passTime_ms = 0;
  unsigned long callTime_ms = 0;
  int flagSide = 0;  // touchline of the assistant flagging (-1 / +1)
  std::string attackerName;
};
inline std::mutex callMutex;
inline Snapshot call;  // guarded by callMutex; use Current()

// Progress of the presentation: independent single values.
inline std::atomic<unsigned long> replayDue_ms{0};  // match time of the replay cut, 0: none
inline std::atomic<int> replayStage{0};    // 0 none, 1 slow-motion run, 2 freeze frame
inline std::atomic<float> lineReveal{0.f};  // 0..1 grow-in of the lines on the freeze frame

// Time from the call to the replay: whistle (+300 ms) and the live shot of the assistant. 2027.56: he is
// shown for four and a half seconds with his whole signal - the flag straight up until the whistle,
// then pointed over the pitch where the offence was (SignalZone) - it was under a second.
constexpr unsigned long kReplayDelay_ms = 4900;
constexpr unsigned long kFlagUp_ms = 5600;    // his clip; longer than the shot
constexpr unsigned long kRestart_ms = 5700;   // the free kick is set up when he has been seen
constexpr unsigned long kLive_ms = 9000;      // the whole call
// IFAB, practical guidelines for match officials: once the referee has stopped play the assistant
// points the flag 45 degrees down for an offence on his near side, level for the middle, 45 degrees up
// for the far side.
enum class Zone { Near, Middle, Far };
inline Zone SignalZone(float offenceY, int flagSide, float halfWidth) {
  const float across = (halfWidth - offenceY * float(flagSide)) / (2.f * halfWidth);
  return across < 1.f / 3.f ? Zone::Near : across < 2.f / 3.f ? Zone::Middle : Zone::Far;
}
// The cut to him comes kFlagSettle_ms after his flag clip began (the pose fades in over 160 ms); kFlagCutLatest_ms is the latest
// moment (if the clip should not start at all).
constexpr unsigned long kFlagCut_ms = 60, kFlagSettle_ms = 180, kFlagCutLatest_ms = 450;
// The cuts to him and from him to the replay go through a short dip of the picture (ufg::SoftCut).
constexpr int kCutIn_ms = 110, kCutOut_ms = 240;

inline Snapshot Current() {
  std::lock_guard<std::mutex> lock(callMutex);
  return call;
}

inline void Record(unsigned long now_ms, unsigned long pass_ms, float offsideLineX, float playerX,
                   float playerY, int attTeamID, int side, const std::string& name) {
  Snapshot next;
  next.activeUntil_ms = now_ms + kLive_ms;
  next.lineX = offsideLineX;
  next.attackerX = playerX;
  next.attackerY = playerY;
  next.distanceM = std::fabs(playerX - offsideLineX);
  next.teamID = attTeamID;
  next.passTime_ms = pass_ms;
  next.callTime_ms = now_ms;
  next.flagSide = side;
  next.attackerName = name;
  {
    std::lock_guard<std::mutex> lock(callMutex);
    call = std::move(next);
  }
  replayDue_ms.store(now_ms + kReplayDelay_ms);
}

inline void Reset() {
  {
    std::lock_guard<std::mutex> lock(callMutex);
    call = Snapshot();
  }
  replayDue_ms.store(0);
  replayStage.store(0);
  lineReveal.store(0.f);
}

inline bool Active(const Snapshot& snapshot, unsigned long now_ms) {
  // A call is live for kLive_ms; anything further ahead is a stale clock (2027.52).
  return snapshot.activeUntil_ms > now_ms && snapshot.activeUntil_ms - now_ms <= kLive_ms + 1000;
}
inline bool Active(unsigned long now_ms) { return Active(Current(), now_ms); }

// The assistant filmed from the shoulder on a long lens (2027.53, was a dead tripod): a whip onto
// him in the first 160 ms that overshoots a little, then a hand that never quite holds still -
// sines of unrelated frequencies - and a lens that breathes between 24 and 26 degrees.
struct HandheldShake {
  float yaw = 0.f, pitch = 0.f, roll = 0.f;  // radians
  float fov = 25.f;                          // degrees
};
inline HandheldShake ShakeAt(float t) {
  HandheldShake s;
  const float whip = std::exp(-t / .045f) * std::cos(t * 24.f);  // 1 -> about -.03 -> 0
  s.yaw = .150f * whip + .0042f * std::sin(t * 11.3f + .4f) + .0026f * std::sin(t * 26.9f + 2.f) +
          .0060f * std::sin(t * 3.7f);
  s.pitch = .034f * whip + .0036f * std::sin(t * 13.9f + 1.1f) + .0022f * std::sin(t * 31.7f) +
            .0044f * std::sin(t * 4.9f + .8f);
  s.roll = .0050f * std::sin(t * 5.3f + 2.2f) + .0022f * std::sin(t * 17.3f);
  s.fov = 25.f + .7f * std::sin(t * 2.6f) + .3f * std::sin(t * 7.1f) + 3.f * std::exp(-t / .06f);
  return s;
}

// Replay window: from 4.5 s before the pass to the pass itself (the freeze frame).
struct Window {
  unsigned long begin = 0, end = 0;
  bool available = false;
};
inline Window ReplayWindow(unsigned long firstFrame, unsigned long lastFrame,
                           unsigned long pass_ms) {
  Window w;
  if (!firstFrame || !pass_ms || lastFrame < pass_ms || pass_ms < firstFrame + 700)
    return w;
  w.end = pass_ms;
  w.begin = pass_ms > firstFrame + 4500 ? pass_ms - 4500 : firstFrame;
  w.available = w.end > w.begin + 600;
  return w;
}

// Playback speed of the run: broadcast slow motion that keeps slowing down to the pass.
inline double ReplaySpeed(float progress) {
  if (progress < .5f)
    return .8;
  const float t = std::fmin(1.f, (progress - .5f) / .5f);
  return .8 - .62 * double(t * t * (3.f - 2.f * t));
}
constexpr unsigned int kFreeze_ms = 3400;
}  // namespace ufg::offside
