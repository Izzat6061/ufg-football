// UFG_MODIFIED_NOTICE: New for UFG Football Android, 2026-12-23; see NOTICE-UFG.md.
// 2027.60: the Laws of the Game as the referee of this game applies them, where the engine had none:
// who may score straight from a restart, the second touch of its taker, what a deflection does to an
// offside, the eight seconds of a goalkeeper, a promising attack stopped, repeated fouls. Pure
// functions (tests/onthepitch/laws_test.cpp); Referee holds the match against them.
#ifndef _HPP_FOOTBALL_ONTHEPITCH_LAWS
#define _HPP_FOOTBALL_ONTHEPITCH_LAWS

#include <algorithm>
#include <cmath>

#include "setpiecerules.hpp"

namespace ufg::laws {

// Laws 8, 13-17: a ball straight from the restart, untouched by anyone else, into a goal.
enum class GoalCall { Goal, GoalKick, Corner };
inline GoalCall JudgeGoal(bool straight, e_SetPiece restart, bool indirect, bool ownGoal) {
  if (!straight || restart == e_SetPiece_None)
    return GoalCall::Goal;
  if (ownGoal)
    return GoalCall::Corner;  // nobody scores against himself from a restart
  if (restart == e_SetPiece_ThrowIn || (restart == e_SetPiece_FreeKick && indirect))
    return GoalCall::GoalKick;
  return GoalCall::Goal;
}

// The ball from a restart until a second player touches it.
struct LiveRestart {
  int taker = -1;
  e_SetPiece kind = e_SetPiece_None;
  bool indirect = false, straight = false;
  unsigned long taken_ms = 0;

  void Take(e_SetPiece restart, bool isIndirect, int playerID, unsigned long now_ms) {
    kind = restart;
    indirect = isIndirect && restart == e_SetPiece_FreeKick;
    taker = playerID;
    taken_ms = now_ms;
    straight = true;
  }
  // True when the taker plays it again before anyone else: an indirect free kick to the others. The
  // ball brushing him as it leaves his foot, or bouncing off him, is let go.
  bool Touch(int playerID, bool played, unsigned long now_ms) {
    if (!straight)
      return false;
    if (playerID != taker) {
      straight = false;
      return false;
    }
    if (!played || now_ms < taken_ms + kSecondTouch_ms)
      return false;
    straight = false;
    return true;
  }
  static constexpr unsigned long kSecondTouch_ms = 400;
};

// Law 11: a defender who plays the ball ends the offside of the last pass; one it bounces off, or a
// keeper who parries it, does not - the man who stood behind them may not tap in the rebound.
inline bool PlayEndsOffside(bool accidentalTouch) { return !accidentalTouch; }

// Law 12 (2025/26): eight seconds in the goalkeeper's hands, the last five counted by the referee's
// fingers; then a corner. 0: nothing to count.
inline constexpr unsigned long kKeeperHold_ms = 8000;
inline int KeeperCount(unsigned long held_ms) {
  if (held_ms < kKeeperHold_ms - 5000 || held_ms >= kKeeperHold_ms)
    return 0;
  return int((kKeeperHold_ms - held_ms + 999) / 1000);
}

// Law 12: a foul that stops a promising attack is a caution.
struct AttackFacts {
  float towardGoal_mps = 0.f;  // of the man fouled
  float beyondHalfway_m = 0.f;  // how far in the other half (negative: in his own)
  float ball_m = 9.f;           // from him
  int covering = 9;             // outfield defenders between him and the goal, near his way
};
inline bool StopsPromisingAttack(const AttackFacts& a) {
  return a.towardGoal_mps > 3.8f && a.beyondHalfway_m > -8.f && a.ball_m < 2.5f && a.covering <= 2;
}
// ...and so is fouling again and again: the third one.
inline constexpr int kPersistentFouls = 3;

// Law 13: an indirect free kick to the attackers inside the goal area is taken from its line.
inline float FreeKickX(float x, float y, float pitchHalfLength, bool insideOpponentsGoalArea) {
  constexpr float depth = 5.5f, halfWidth = 9.16f;
  if (!insideOpponentsGoalArea || std::fabs(y) > halfWidth || std::fabs(x) < pitchHalfLength - depth)
    return x;
  return std::copysign(pitchHalfLength - depth, x);
}

}  // namespace ufg::laws

#endif
