// UFG_MODIFIED_NOTICE: New for UFG Football Android, 2026-12-23; see NOTICE-UFG.md.
// 2027.60: how a joint gets from one clip into the next. The old way was a cross-fade from the last
// picture of the old clip: every joint stood still at the change (its speed fell to nothing within
// a frame) and had to start again, three times a second - that is what looked like a robot. Now a
// limb keeps the swing it has: the new clip plays at once, and the difference to what is on screen,
// with its speed, dies away on top of it like a spring that does not overshoot.
#pragma once
#include <algorithm>
#include <cmath>

#include "base/math/quaternion.hpp"
#include "base/math/vector3.hpp"
namespace ufg {
using blunted::Quaternion;
using blunted::Vector3;
// The turn that brings `from` to `to`: its axis times the angle (the short way round).
inline Vector3 TurnBetween(const Quaternion& from, const Quaternion& to) {
  Quaternion turn = (to * from.GetInverse()).GetNormalized();
  float w = turn.elements[3];
  Vector3 axis(turn.elements[0], turn.elements[1], turn.elements[2]);
  if (w < 0.f) {
    w = -w;
    axis = axis * -1.f;
  }
  const float s = axis.GetLength();
  if (s < 1e-6f)
    return axis * 2.f;
  return axis * (2.f * std::atan2(s, w) / s);
}
inline Quaternion TurnOf(const Vector3& turn) {
  const float angle = turn.GetLength();
  const float k = angle < 1e-5f ? .5f : std::sin(angle * .5f) / angle;
  return Quaternion(turn.coords[0] * k, turn.coords[1] * k, turn.coords[2] * k,
                    std::cos(angle * .5f))
      .GetNormalized();
}
// What is left after `t` s of a difference `offset` that was changing by `speed` per second.
// `rate` 1/s: critically damped, all but gone after 5 / rate.
inline Vector3 Carried(const Vector3& offset, const Vector3& speed, float rate, float t) {
  return (offset + (speed + offset * rate) * t) * std::exp(-rate * t);
}
inline Vector3 Limited(const Vector3& v, float most) {
  const float length = v.GetLength();
  return length > most ? v * (most / length) : v;
}
// One joint on its way into the new clip.
struct PoseCarry {
  Vector3 offset, speed;  // turn in the space of its parent, rad and rad/s
  Vector3 moved, moving;  // the same for its place, m and m/s
  // At the first picture of the clip (`first`), `dt` s after the one before: what was shown then
  // and how fast it went, and how fast the new clip goes (`clipSpin`, `clipMove`).
  void Begin(const Quaternion& shown, const Vector3& at, const Vector3& spin, const Vector3& move,
             const Quaternion& first, const Vector3& firstAt, const Vector3& clipSpin,
             const Vector3& clipMove, float dt) {
    const float back = std::min(dt, .04f);
    offset = TurnBetween(TurnOf(clipSpin * -back) * first, shown);
    moved = at - (firstAt - clipMove * back);
    speed = Limited(spin - clipSpin, 12.f);
    moving = Limited(move - clipMove, 1.5f);
  }
  Quaternion Turned(const Quaternion& clip, float rate, float t) const {
    return (TurnOf(Carried(offset, speed, rate, t)) * clip).GetNormalized();
  }
  Vector3 Moved(const Vector3& clip, float rate, float t) const {
    return clip + Carried(moved, moving, rate, t);
  }
};
}  // namespace ufg
