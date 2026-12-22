// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-22.
// 2027.54: the man a ball is rolling to. The engine worked out where he would meet it and sent
// him there just in time, so with a ball straight at him he stood still until it arrived. He now
// comes to it: a jog on a hard pass, a quick run on a slow ball or with an opponent close, and
// short steps in the last half second so that the first touch stays clean. A thumb still held the
// way the pass went (the usual case: he is standing then, in nine of ten measured waits) sends him
// on with the ball: he runs in its direction, slower than the ball, and takes it in his stride.
#pragma once
#include "base/math/vector3.hpp"
#include <algorithm>
#include <cmath>
namespace ufg {
struct ReceptionMove {
  bool active = false;
  blunted::Vector3 direction;
  float velocity = 0.f;
};
// stick: the thumb of the user (zero for the computer).
inline ReceptionMove MeetTheBall(const blunted::Vector3& player, const blunted::Vector3& ball,
                                 const blunted::Vector3& ballMovement, float nearestOpponent,
                                 float maxVelocity, const blunted::Vector3& stick) {
  using blunted::Vector3;
  ReceptionMove move;
  const Vector3 toBall = (ball - player).Get2D();
  const float distance = toBall.GetLength(), speed = ballMovement.Get2D().GetLength();
  if (ball.coords[2] > 1.2f || distance < 1.3f || speed < 1.f || speed > 30.f)
    return move;
  const Vector3 path = ballMovement.Get2D().GetNormalized(Vector3(1, 0, 0));
  if (path.GetDotProduct(-toBall.GetNormalized(Vector3(1, 0, 0))) < .5f)
    return move;  // it passes him by: the native interception decides
  // The point of the ball's path he can step to, a little nearer to the ball than he is now.
  const float along = std::max(0.f, -toBall.GetDotProduct(path));
  const Vector3 meeting = ball.Get2D() + path * (along - std::min(3.5f, along * .5f));
  const float time = distance / speed;
  const float slow = std::clamp((10.f - speed) / 6.f, 0.f, 1.f);
  const float pressure = std::clamp((6.f - nearestOpponent) / 4.f, 0.f, 1.f);
  const float settle = std::clamp((time - .30f) / .35f, 0.f, 1.f);
  const bool away = stick.Get2D().GetLength() > .15f &&
                    stick.Get2D().GetNormalized(path).GetDotProduct(path) > .35f;
  if (away && speed > 7.f && nearestOpponent > 3.5f) {
    // to the line of the ball, and on along it
    const Vector3 line = ball.Get2D() + path * (along + 2.5f);
    move.direction = (line - player.Get2D()).GetNormalized(path);
    move.velocity = std::min(maxVelocity, 2.2f + (std::min(4.6f, speed * .36f) - 2.2f) * settle);
    move.active = true;
    return move;
  }
  const float run = 3.1f + 2.2f * slow + 2.4f * pressure;
  move.velocity = std::min(maxVelocity, 2.4f + (run - 2.4f) * settle);
  move.direction = (meeting - player.Get2D()).GetNormalized(-path);
  move.active = true;
  return move;
}
}  // namespace ufg
