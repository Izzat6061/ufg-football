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
inline std::atomic<unsigned long> activeUntil_ms{0};
inline std::atomic<float> lineX{0.f};      // second-last defender (or ball) at the pass
inline std::atomic<float> attackerX{0.f};  // offside attacker at the pass
inline std::atomic<float> attackerY{0.f};
inline std::atomic<float> distanceM{0.f};
inline std::atomic<int> teamID{0};          // attacking team
inline std::atomic<unsigned long> passTime_ms{0};
inline std::atomic<unsigned long> callTime_ms{0};
inline std::atomic<unsigned long> replayDue_ms{0};  // match time of the replay cut, 0: none
inline std::atomic<int> flagSide{0};       // touchline of the assistant flagging (-1 / +1)
inline std::atomic<int> replayStage{0};    // 0 none, 1 slow-motion run, 2 freeze frame
inline std::atomic<float> lineReveal{0.f};  // 0..1 grow-in of the lines on the freeze frame
inline std::mutex nameMutex;
inline std::string attackerName;

// Time from the call to the replay: whistle (+300 ms), the flag up and a cut to the assistant.
constexpr unsigned long kReplayDelay_ms = 1750;

inline void Record(unsigned long now_ms, unsigned long pass_ms, float offsideLineX, float playerX,
                   float playerY, int attTeamID, int side, const std::string& name) {
  lineX.store(offsideLineX);
  attackerX.store(playerX);
  attackerY.store(playerY);
  distanceM.store(std::fabs(playerX - offsideLineX));
  teamID.store(attTeamID);
  passTime_ms.store(pass_ms);
  callTime_ms.store(now_ms);
  flagSide.store(side);
  replayDue_ms.store(now_ms + kReplayDelay_ms);
  {
    std::lock_guard<std::mutex> lock(nameMutex);
    attackerName = name;
  }
  activeUntil_ms.store(now_ms + 5000);
}

inline std::string Name() {
  std::lock_guard<std::mutex> lock(nameMutex);
  return attackerName;
}

inline void Reset() {
  activeUntil_ms.store(0);
  distanceM.store(0.f);
  passTime_ms.store(0);
  callTime_ms.store(0);
  replayDue_ms.store(0);
  flagSide.store(0);
  replayStage.store(0);
  lineReveal.store(0.f);
}

inline bool Active(unsigned long now_ms) {
  // A call is live for 5 s; anything further ahead is a stale clock (2027.52).
  const unsigned long until = activeUntil_ms.load();
  return until > now_ms && until - now_ms <= 6000;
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
