// UFG Football: render-time foot locking with analytic two-bone leg IK.
//
// The simulation moves a player's root with "movement smuggle" corrections on
// top of the clip's root motion, so a foot that is planted in the clip still
// drifts over the grass on screen. This module pins a foot to the spot where it
// touched down and bends hip/knee so the leg reaches it. It only changes the
// displayed pose (HumanoidBase::Put); physics, AI and ball contact are untouched.
#pragma once

#include <algorithm>
#include <cmath>

#include "base/math/quaternion.hpp"
#include "base/math/vector3.hpp"

namespace ufg::footik {

using blunted::Quaternion;
using blunted::Vector3;

// Shortest rotation turning direction `from` into direction `to`.
inline Quaternion RotationBetween(const Vector3& from, const Vector3& to) {
  const Vector3 a = from.GetNormalized(Vector3(0, 0, 1));
  const Vector3 b = to.GetNormalized(Vector3(0, 0, 1));
  const float dot = std::clamp(a.GetDotProduct(b), -1.0f, 1.0f);
  Quaternion q(0, 0, 0, 1);
  if (dot > 0.999999f)
    return q;
  Vector3 axis = a.GetCrossProduct(b);
  if (axis.GetLength() < 1e-6f) {  // opposite: any perpendicular axis
    axis = a.GetCrossProduct(std::fabs(a.coords[0]) < 0.9f ? Vector3(1, 0, 0) : Vector3(0, 1, 0));
  }
  q.SetAngleAxis(std::acos(dot), axis.GetNormalized());
  return q;
}

struct TwoBoneResult {
  Vector3 knee;
  Vector3 ankle;
  bool reached = false;  // false when the target was out of reach and clamped
};

// Hip `h`, knee `k`, ankle `a` are the current world positions; `target` is the
// desired ankle position. Bone lengths come from the current pose (so scaled
// players work) and the knee stays in the plane it already bends in.
inline TwoBoneResult SolveTwoBone(const Vector3& h, const Vector3& k, const Vector3& a,
                                  const Vector3& target, const Vector3& fallbackPole) {
  TwoBoneResult r;
  const float upper = (k - h).GetLength();
  const float lower = (a - k).GetLength();
  const Vector3 toTarget = target - h;
  const float rawDist = toTarget.GetLength();
  const float minDist = std::fabs(upper - lower) + 1e-4f;
  const float maxDist = (upper + lower) * 0.9995f;
  const float dist = std::clamp(rawDist, minDist, maxDist);
  r.reached = rawDist >= minDist && rawDist <= maxDist;

  const Vector3 dir = toTarget.GetNormalized(Vector3(0, 0, -1));
  Vector3 pole = (k - h) - dir * (k - h).GetDotProduct(dir);
  if (pole.GetLength() < 1e-4f)
    pole = fallbackPole - dir * fallbackPole.GetDotProduct(dir);
  pole = pole.GetNormalized(Vector3(0, -1, 0));

  const float cosHip = std::clamp(
      (upper * upper + dist * dist - lower * lower) / (2.0f * upper * dist), -1.0f, 1.0f);
  const float sinHip = std::sqrt(std::max(0.0f, 1.0f - cosHip * cosHip));
  r.knee = h + dir * (upper * cosHip) + pole * (upper * sinHip);
  r.ankle = h + dir * dist;
  return r;
}

struct FootLockParams {
  float contactOn = 0.11f;   // ankle height (m) at which a foot can plant
  float contactOff = 0.15f;  // ankle height (m) at which it lifts off (hysteresis)
  // A planted clip foot only creeps by the root correction; a swinging foot near
  // the grass moves several times faster than this.
  float plantSpeed = 0.75f;  // m/s: below this a low foot plants
  float liftSpeed = 1.25f;   // m/s: above this a low foot is sliding/swinging, not planted
  // The anchor is dragged along (never snapped) once the clip foot is this far
  // away, so a large root correction turns into a gentle shuffle.
  float leashDistance = 0.15f;
  float blendIn_ms = 40.0f;
  float blendOut_ms = 90.0f;
};

struct FootLock {
  bool locked = false;
  bool contact = false;
  float weight = 0.0f;  // 0 = clip pose, 1 = fully pinned
  Vector3 anchor;
  Vector3 previousAnim;  // clip ankle on the previous displayed frame
  bool hasPrevious = false;
  float lastAnimSpeed = -1.0f;  // diagnostics
  int releases = 0, driftReleases = 0, plants = 0;

  void Reset() {
    locked = false;
    contact = false;
    weight = 0.0f;
    hasPrevious = false;
  }

  // Horizontal speed (m/s) of the clip ankle; negative when unknown.
  float AnimSpeed(const Vector3& animAnkle, float dt_ms) const {
    if (!hasPrevious || dt_ms <= 0.0f)
      return -1.0f;
    return (animAnkle - previousAnim).Get2D().GetLength() * 1000.0f / dt_ms;
  }
};

// Advances one foot's lock and returns where the ankle should be drawn.
// `animAnkle` is the clip's ankle position this frame; `allowed` is false for
// clips that must keep their own foot motion (slides, dives, falls).
inline Vector3 UpdateFootLock(FootLock& s, const Vector3& animAnkle, bool allowed, float dt_ms,
                              const FootLockParams& p = FootLockParams()) {
  const float height = animAnkle.coords[2];
  const float speed = s.AnimSpeed(animAnkle, dt_ms);
  if (speed >= 0.0f)
    s.lastAnimSpeed = speed;
  if (dt_ms > 0.0f) {
    s.previousAnim = animAnkle;
    s.hasPrevious = true;
  }
  const bool wasContact = s.contact;
  if (s.contact)
    s.contact = height < p.contactOff && !(speed > p.liftSpeed);
  else if (dt_ms > 0.0f)  // duplicate frames keep the previous decision
    s.contact = height < p.contactOn && speed >= 0.0f && speed < p.plantSpeed;

  if (!allowed || !s.contact) {
    s.locked = false;
  } else if (!wasContact || (!s.locked && s.weight <= 0.0f)) {
    s.locked = true;  // touch-down: remember where the foot landed
    s.anchor = animAnkle;
    s.plants++;
  }
  if (s.locked) {
    Vector3 drift = animAnkle - s.anchor;
    drift.coords[2] = 0;
    const float length = drift.GetLength();
    if (length > p.leashDistance) {
      s.anchor += drift * ((length - p.leashDistance) / length);
      s.driftReleases++;  // counts leash frames for diagnostics
    }
  }

  const float rate = s.locked ? dt_ms / p.blendIn_ms : -dt_ms / p.blendOut_ms;
  s.weight = std::clamp(s.weight + rate, 0.0f, 1.0f);
  if (s.weight <= 0.0f)
    return animAnkle;

  Vector3 pinned = s.anchor;
  pinned.coords[2] = animAnkle.coords[2];  // keep the clip's heel/toe height
  const float w = s.weight * s.weight * (3.0f - 2.0f * s.weight);  // smoothstep
  return animAnkle * (1.0f - w) + pinned * w;
}

// Optional measurement (UFG_FOOT_METRICS=1): how far a foot moves over the grass
// on frames where the clip says it is planted, i.e. visible foot sliding.
struct SlideMetrics {
  double contactSeconds = 0;
  double slideMeters = 0;
  long samples = 0;
  long plantedSamples = 0;
  // Diagnostics: slide split by lock state [unlocked, blending, pinned], and
  // clip ankle speed while in contact (0.25 m/s bins).
  double stateSeconds[3] = {}, stateSlide[3] = {};
  long speedBins[12] = {};

  void AddState(int state, float dt_ms, double slide, float animSpeed) {
    stateSeconds[state] += dt_ms * 0.001;
    stateSlide[state] += slide;
    if (animSpeed >= 0.0f)
      speedBins[std::clamp(int(animSpeed / 0.25f), 0, 11)]++;
  }

  // `planted`: the FootLock contact decision for this frame (same with IK on/off).
  void Add(const Vector3& previousShown, const Vector3& shown, float dt_ms, bool planted) {
    samples++;
    if (!planted)
      return;
    plantedSamples++;
    contactSeconds += dt_ms * 0.001;
    slideMeters += (shown - previousShown).Get2D().GetLength();
  }
};

// ---- 2027.12 strike IK: the foot meets the ball at the touch frame -------------------------
// A kicking clip stores where the ball must be at its touch frame ("extension,football"). The
// simulation steers the player so that this point meets the ball, but not exactly, so on
// screen the foot often swings 10-30 cm past the ball. The kicking ankle is moved by the
// remaining offset around the touch frame, render-only.

// Blend weight by frames (10 ms) relative to the touch: in over `before`, out over `after`.
inline float StrikeWeight(float framesFromTouch, float before = 12.f, float after = 10.f) {
  auto smooth = [](float x) {
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3.f - 2.f * x);
  };
  if (framesFromTouch <= -before || framesFromTouch >= after)
    return 0.f;
  return framesFromTouch <= 0.f ? smooth((framesFromTouch + before) / before)
                                : 1.f - smooth(framesFromTouch / after);
}

// Offset (ball - expected ball) the leg may chase: full up to `full` metres, faded out by
// `zero` (beyond that the simulation missed the ball and stretching a leg would look worse),
// and only a little vertical reach.
inline Vector3 LimitStrikeOffset(Vector3 offset, float full = .30f, float zero = .45f,
                                 float maxVertical = .12f) {
  offset.coords[2] = std::clamp(offset.coords[2], -maxVertical, maxVertical);
  const float length = offset.GetLength();
  if (length <= full)
    return offset;
  if (length >= zero)
    return Vector3(0);
  const float fade = 1.f - (length - full) / (zero - full);
  return offset * fade;
}

struct StrikeMetrics {
  long touches = 0;
  double before = 0, after = 0;  // summed foot-ball error at the touch, metres
  long beforeOver10 = 0, afterOver10 = 0;
  // Speed the correction itself adds to the ankle (m/s), per shown frame in the window.
  long speedSamples = 0, speedOver3 = 0;
  double speedSum = 0, speedMax = 0;
  void AddSpeed(float metresPerSecond) {
    speedSamples++;
    speedSum += metresPerSecond;
    speedMax = std::max(speedMax, double(metresPerSecond));
    speedOver3 += metresPerSecond > 3.f;
  }
  void Add(float errorBefore, float errorAfter) {
    touches++;
    before += errorBefore;
    after += errorAfter;
    beforeOver10 += errorBefore > .10f;
    afterOver10 += errorAfter > .10f;
  }
};

}  // namespace ufg::footik
