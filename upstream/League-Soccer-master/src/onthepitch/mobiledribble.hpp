// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "base/math/vector3.hpp"
#include <algorithm>
#include <cmath>
namespace ufg {
inline float MobileDribbleSpeed(float amount, float directionDot, float slow, float run) {
  const float travel = std::clamp((amount - .05f) / .95f, 0.f, 1.f);
  const float minimum = std::min(slow, 2.0f);
  const float analog = minimum + (run - minimum) * std::pow(travel, .85f);
  // A sharp thumb cut requests a planted dribble, not a wide running arc.
  // This is desired speed only; original animation/acceleration limits apply.
  const float turn = std::clamp((.65f - directionDot) / 1.35f, 0.f, 1.f);
  return std::min(analog, run + (std::min(run, 3.10f) - run) * turn);
}
inline blunted::Vector3 MobileDribbleHeading(const blunted::Vector3& stick,
                                             const blunted::Vector3& assisted, float ballDistance) {
  using blunted::Vector3;
  const auto intent = stick.Get2D().GetNormalized(Vector3(1, 0, 0));
  // At the feet the thumb owns direction. As a genuine loose ball gets farther
  // away, blend back to the existing ball-collection assistance.
  const float loose = std::clamp((ballDistance - .65f) / .80f, 0.f, 1.f);
  const float angle = assisted.Get2D().GetNormalized(intent).GetAngle2D(intent);
  return intent.GetRotated2D(angle * loose * loose);
}
// Own ground-ball turn pickup; native analog speed/heading helpers above stay intact.
inline bool MobileDribbleNeedsPickup(float distance, float stickToBallDot) {
  return distance > .28f || (distance > .12f && stickToBallDot < .955f);
}
// 2027.54 controls: a trap or a dribble touch used to play to its end (220-670 ms after the ball
// was touched) before the stick was read again. The follow-through may now be left as soon as the
// foot is off the ball, when the thumb asks for something else than the touch was made for.
constexpr int MobileTailFrames = 3;           // frames after the contact, 10 ms each
constexpr float MobileTailTurn = .35f;        // radians between the stick and the touch
constexpr float MobileTailSpeed = 1.6f;       // m/s between the asked speeds (sprint, stop)
constexpr int MobileEarlyTurnFrames = 16;     // a touch still ahead may be re-chosen this long
constexpr int MobileContactReserveFrames = 5; // but not this close to its contact
constexpr int MobileQuickContactFrames = 12;     // look for a shorter wind-up above this
constexpr int MobileShortestContactFrames = 7;
constexpr int MobileKickBackSwing = 17;  // frames of the back-swing that are always played
inline int MobileKickEntryFrame(int touchFrame) {
  return std::clamp(touchFrame - MobileKickBackSwing, 0, 12);
}
constexpr int MobileSecondTouchDecay = 260;   // ms until his own touch no longer narrows his reach
inline bool MobileTailLeaves(int framesAfterTouch, float stickAngle, float speedGap) {
  return framesAfterTouch >= MobileTailFrames &&
         (std::fabs(stickAngle) > MobileTailTurn || std::fabs(speedGap) > MobileTailSpeed);
}
// 2027.55: extra frames of a turning clip played per 10 ms (0: as recorded). A turn of a running
// player took 0.42-0.54 s; under the thumb it is played up to 1.6 times as fast. The computer's
// players turn faster too, by their level, or nobody could defend.
inline float TurnTempo(float clipAngle, bool thumb, float drive) {
  const float turn = std::clamp((std::fabs(clipAngle) - .45f) / .7f, 0.f, 1.f);
  return turn * (thumb ? .6f : .12f + .28f * std::clamp(drive, 0.f, 1.f));
}
// 2027.55: a duel for the ball at a dribbler's feet.
struct BallDuel {
  float dribble = .6f, control = .6f, tackle = .6f;  // 0..1
  float level = 0.f;         // of the computer's tackling (CpuProfile::tackle)
  bool sprinting = false;    // the ball is a longer touch ahead
  bool freshWin = false;     // he has just won it himself
  bool bodyBetween = false;  // his body is between the opponent and the ball
  bool cutting = false;      // he is turning away at this moment
};
// The chance that he keeps it.
inline float KeepsBall(const BallDuel& d) {
  const auto unit = [](float v) { return std::clamp(v, 0.f, 1.f); };
  const float keep = .42f + .35f * unit(d.dribble) + .20f * unit(d.control) -
                     .40f * unit(d.tackle) - d.level + (d.sprinting ? -.10f : .06f) +
                     (d.bodyBetween ? .16f : 0.f) + (d.cutting ? .14f : 0.f) +
                     (d.freshWin ? .30f : 0.f);
  return std::clamp(keep, .10f, .93f);
}
// How long (ms) a beaten opponent needs before he can play at the ball again.
inline unsigned long BeatenMs(float level) {
  return (unsigned long)(std::lround(900.f - 1500.f * std::clamp(level, -.2f, .2f)));
}
inline bool MobileTouchMayBeRechosen(int frame, int touchFrame, float stickAngle) {
  return frame >= 2 && frame <= MobileEarlyTurnFrames &&
         frame + MobileContactReserveFrames <= touchFrame && std::fabs(stickAngle) > .6f;
}
}
