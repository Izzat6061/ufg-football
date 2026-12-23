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
// 2027.60: how hard he pushes the ball on while he dribbles. The touches at a run sent it 2 to 2.5
// m/s faster than he runs: it was a metre and more ahead of him for over a second, he had no touch
// in that time and the stick could not turn the ball - and most balls were lost that way. Now he
// reaches it again after `NextTouch` seconds: the closer an opponent, the shorter the touch.
struct DribbleTouch {
  float pace = 5.f;       // of the runner after the touch, m/s
  float wants = 5.f;      // and the pace the thumb asks for
  float ahead = .3f;      // where the ball is now, m in front of him
  float opponent = 9.f;   // distance of the nearest one, m
  float skill = .7f;      // 0 .. 1, dribbling and ball control
  float wetness = 0.f;
};
inline float NextTouch(const DribbleTouch& d) {
  const float run = std::clamp((d.pace - 3.f) / 4.5f, 0.f, 1.f);
  const float room = std::clamp((d.opponent - 1.8f) / 4.f, 0.f, 1.f);
  return (.32f + .08f * run) + room * (.04f + .12f * run) + .04f * (1.f - std::clamp(d.skill, 0.f, 1.f));
}
inline float DribblePush(const DribbleTouch& d) {
  const float t = NextTouch(d);
  // He gains 5 m/s in a second at most, and loses as much when the thumb asks for less.
  const float average = d.pace + std::clamp(d.wants - d.pace, -5.f * t, 5.f * t) * .5f;
  const float room = std::clamp((d.opponent - 1.8f) / 4.f, 0.f, 1.f);
  const float next = .36f + (.012f + .03f * room) * d.pace;  // where his foot meets it again
  const float brake = 1.5f - .6f * d.wetness;                // of the grass, m/s2
  return std::max(.8f, average + std::clamp((next - d.ahead) / t, -.6f, .8f) + .5f * brake * t);
}
// 2027.60: he goes for his own ball. A ball that has run on, or that lies aside of the way the
// thumb points, is fetched first; the touch then takes it where the thumb wants. Before, he
// followed the thumb and left the ball behind.
struct DribbleRun {
  bool active = false;
  blunted::Vector3 direction;
  float velocity = 0.f;
};
inline DribbleRun RunToOwnBall(const blunted::Vector3& self, const blunted::Vector3& run, const blunted::Vector3& ball,
                               const blunted::Vector3& ballVelocity, const blunted::Vector3& stick,
                               float wants, float fastest) {
  using blunted::Vector3;
  DribbleRun out;
  const Vector3 now = (ball - self).Get2D();
  if (now.GetLength() > 5.f)
    return out;
  const Vector3 way = stick.Get2D().GetNormalized(run.Get2D().GetNormalized(Vector3(1, 0, 0)));
  // Where they meet, a fifth of a second ahead or more.
  const float t = std::clamp(now.GetLength() / 5.f, .10f, .45f);
  const Vector3 to = now + ballVelocity.Get2D() * t;
  const float distance = to.GetLength();
  const Vector3 toBall = to.GetNormalized(way);
  const float along = now.GetNormalized(way).GetDotProduct(way);
  const auto ease = [](float a, float b, float x) {
    const float v = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return v * v * (3.f - 2.f * v);
  };
  // The ball he runs after is ahead of his run, wherever the thumb points.
  const float speed = run.Get2D().GetLength();
  const float follows = speed > 2.f ? now.GetNormalized(way).GetDotProduct(run.Get2D() / speed) : -1.f;
  // Ahead of him: his way bends to it from half a metre on. Aside or behind: at once.
  const float aside = 1.f - ease(.30f, .80f, along);
  const float weight = std::max(ease(.55f, .95f, now.GetLength()), aside * ease(.26f, .50f, now.GetLength()));
  if (weight <= .01f)
    return out;
  out.active = true;
  out.direction = way.GetRotated2D(toBall.GetAngle2D(way) * weight);
  // The ball runs away ahead: after it. It lies aside: he takes the pace off to turn on it.
  const float chase = ballVelocity.Get2D().GetDotProduct(toBall) + std::max(0.f, now.GetLength() - .45f) * 3.2f;
  const float turn = std::clamp(1.2f + distance * 3.4f, 1.8f, 6.f);
  const float ahead = ease(.2f, .8f, std::max(along, follows));
  const float pace = std::max(wants, std::min(chase, fastest)) * ahead + std::min(std::max(wants, 2.5f), turn) * (1.f - ahead);
  out.velocity = std::clamp(wants + (pace - wants) * weight, 0.f, fastest);
  return out;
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
