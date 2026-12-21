// UFG_MODIFIED_NOTICE: UFG Football 2027 goalkeeper distribution, 2026-12-10.
// 2027.26: a human team's goalkeeper who holds the ball is controlled by the human - he walks
// with the ball, picks the receiver with the stick and throws when the human presses a pass
// button (before, the CPU always lofted it upfield at once). Short throws use the engine's
// two-handed throw over the head; long throws and through/lofted passes use the one-handed
// overarm throw cut from CMU motion capture (tools/mocap/cmu_keeper_throws.py).
#ifndef _HPP_FOOTBALL_ONTHEPITCH_KEEPERTHROW
#define _HPP_FOOTBALL_ONTHEPITCH_KEEPERTHROW

#include <cmath>
#include <cstdlib>

namespace ufg {

// From this distance a keeper throws one-handed (about the edge of the box and beyond).
inline constexpr float kKeeperOneHandThrowDistance = 18.0f;
// The human may hold the ball this long; then the CPU distributes it (no time-wasting stall).
inline constexpr unsigned long kKeeperHumanHold_ms = 8000;

// Value of the clip variable specialvar1 the throw is selected by: 0 = two-handed (engine
// clips, no specialvar1), 1 = one-handed overarm (ufg_cmu_gk_throw_*.anim).
inline int KeeperThrowStyle(bool longOrHighPass, float targetDistance) {
  return longOrHighPass || targetDistance >= kKeeperOneHandThrowDistance ? 1 : 0;
}

// Whether the human of the keeper's team should control him now.
inline bool HumanControlsHoldingKeeper(bool keeperHoldsBall, bool inPlay, bool setPiece,
                                       unsigned long held_ms) {
  return keeperHoldsBall && inPlay && !setPiece && held_ms < kKeeperHumanHold_ms;
}

// Stick input of a human keeper holding the ball. He stands still for the first
// kKeeperSettle_ms after the catch (the stick is usually still held from defending), walks at
// most at walkCap, and never moves toward his own goal line once within kKeeperLineGuard of
// it: a stick held backwards at the catch used to carry the ball into his own net.
inline constexpr unsigned long kKeeperSettle_ms = 500;
inline constexpr float kKeeperLineGuard = 4.0f;
inline void KeeperHoldingInput(float& dirX, float& dirY, float& velocity, float keeperX,
                               float ownGoalX, unsigned long held_ms, float walkCap) {
  if (held_ms < kKeeperSettle_ms) {
    velocity = 0.0f;
    return;
  }
  if (velocity > walkCap) velocity = walkCap;
  const float towardOwnGoal = ownGoalX > 0.0f ? 1.0f : -1.0f;
  const float toLine = (ownGoalX - keeperX) * towardOwnGoal;  // metres in front of the line
  if (toLine < kKeeperLineGuard && dirX * towardOwnGoal > 0.0f) {
    dirX = 0.0f;
    const float sideways = std::fabs(dirY);
    if (sideways < 0.2f) {
      velocity = 0.0f;
      return;
    }
    dirY /= sideways;
    velocity *= sideways;
  }
}

// A throw from the keeper's hands never goes toward his own goal: a backward component of the
// direction is mirrored forward (a stick held backwards at the catch threw the ball into the net).
inline void KeeperThrowAwayFromOwnGoal(float& dirX, float ownGoalX) {
  const float towardOwnGoal = ownGoalX > 0.0f ? 1.0f : -1.0f;
  if (dirX * towardOwnGoal > 0.0f) dirX = -dirX;
}

// Kill switch for A/B runs: UFG_KEEPER_CPU=1 leaves the holding keeper to the CPU as before.
inline bool KeeperHandOverDisabled() {
  static const bool off = std::getenv("UFG_KEEPER_CPU") != nullptr;
  return off;
}

// 2027.26: whether a ball (position, velocity; metres, m/s) is a shot that will cross the
// goal line at ownGoalX inside the goal mouth (half width 3.66 m, height 2.44 m, plus a margin).
// A keeper facing such a shot always dives, even when no save clip reaches the ball: he used to
// stand still for hard shots into the corners ("вратарь иногда вообще не прыгает").
// Only within maxTime of the line. 2027.28: 0.45 -> 0.8 s and 12 -> 8 m/s - the dive no longer
// marks the shot as beaten, it saves whatever really meets the hands, so committing early costs
// nothing (CPU matches: two goals with the keeper standing, 360-520 ms after the shot).
inline bool ShotThreatensGoalMouth(float bx, float by, float bz, float vx, float vy, float vz,
                                   float ownGoalX, float maxTime = 0.8f) {
  const float toward = ownGoalX > 0.0f ? 1.0f : -1.0f;
  const float speed = std::sqrt(vx * vx + vy * vy + vz * vz);
  if (speed < 8.0f || vx * toward < 5.0f) return false;
  const float t = (ownGoalX - bx) / vx;
  if (t <= 0.0f || t > maxTime) return false;
  const float y = by + vy * t, z = bz + vz * t - 4.905f * t * t;
  return std::fabs(y) < 3.66f + 0.4f && z < 2.44f + 0.3f;
}

}  // namespace ufg

#endif
