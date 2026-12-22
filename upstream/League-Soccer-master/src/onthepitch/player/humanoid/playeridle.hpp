// UFG_MODIFIED_NOTICE: Idle life of standing players for UFG Football Android, 2026-12-22.
// 2027.55 a standing player is never still: he breathes (the chest rises, the shoulders follow),
// rests on one leg and then on the other, looks around and stops his eyes on something, loosens
// his arms, shoulders and neck before kick-off. Pure functions of the player and the clock, so
// every player has his own rhythm and nothing jumps; humanoidbase.cpp puts them on the skeleton.
#pragma once
#include <algorithm>
#include <cmath>
namespace ufg {
struct IdlePose {
  float hip = 0;         // metres to his left: weight on the left (+) or the right (-) leg
  float drop = 0;        // metres the pelvis sinks while the weight goes over
  float hipRoll = 0;     // rad, the pelvis tilts to the free leg
  float trunkRoll = 0;   // rad, the trunk leans back over the feet
  float trunkPitch = 0;  // rad, + bends forward
  float trunkYaw = 0;
  float shrug = 0;       // metres the shoulders rise
  float armOut[2] = {0, 0};    // rad away from the body (left, right)
  float armSwing[2] = {0, 0};  // rad forward
  float elbow[2] = {0, 0};     // rad more bend
  float headYaw = 0, headPitch = 0, headRoll = 0;
};
inline float IdleRandom(unsigned seed, int slot) {
  unsigned h = seed * 2654435761u ^ (unsigned(slot) * 2246822519u + 374761393u);
  h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
  return (h & 0xffffffu) / float(0x1000000);
}
inline float IdleSmooth(float x) {
  x = std::clamp(x, 0.f, 1.f);
  return x * x * x * (x * (6 * x - 15) + 10);
}
// Holds a random value (-1..1) for `length` seconds, then moves to the next one in `move` seconds.
inline float IdleHold(unsigned seed, double t, float length, float move) {
  const double s = t / length + IdleRandom(seed, -7);
  const int slot = int(std::floor(s));
  const float x = IdleSmooth(float((s - slot) * length) / move);
  const float a = 2 * IdleRandom(seed, slot - 1) - 1, b = 2 * IdleRandom(seed, slot) - 1;
  return a + (b - a) * x;
}
// Lungs, -1 (empty) .. 1 (full): in faster than out, a short rest at the end.
inline float IdleBreath(unsigned seed, double t, float tired) {
  const double rate = .25 + .27 * std::clamp(tired, 0.f, 1.f);  // breaths per second
  const double s = t * rate + IdleRandom(seed, -3);
  const float x = float(s - std::floor(s));
  return x < .40f ? -1 + 2 * IdleSmooth(x / .40f) : x < .90f ? 1 - 2 * IdleSmooth((x - .40f) / .50f) : -1;
}
// warmUp 1: before kick-off (looks around, loosens up); 0: during the match (watches the play).
inline IdlePose SampleIdle(unsigned seed, double t, float tired, float warmUp) {
  IdlePose p;
  tired = std::clamp(tired, 0.f, 1.f);
  warmUp = std::clamp(warmUp, 0.f, 1.f);
  const float breath = IdleBreath(seed, t, tired);
  p.trunkPitch = -(.016f + .022f * tired) * breath + .05f * tired;
  p.shrug = (.007f + .008f * tired) * breath;
  p.armOut[0] = p.armOut[1] = .022f * breath;
  // the weight goes from leg to leg every five to six seconds
  const float side = IdleHold(seed + 11u, t, 5.f + 1.6f * IdleRandom(seed, 5), 1.5f);
  const float sway = std::sin(float(std::fmod(t * .9 + IdleRandom(seed, 6) * 6.283, 6.2831853)));
  const float weight = std::clamp(side * 1.5f, -1.f, 1.f);
  p.hip = (.034f + .016f * warmUp) * weight + .005f * sway;
  p.drop = .010f * std::fabs(weight);
  p.hipRoll = -.050f * weight;
  p.trunkRoll = .078f * weight + .006f * sway;
  p.trunkYaw = .05f * IdleHold(seed + 23u, t, 4.3f, 1.4f) * (.4f + .6f * warmUp);
  for (int i = 0; i < 2; ++i) {
    const float loose = IdleHold(seed + 31u + i, t, 3.7f + .9f * i, 1.1f);
    p.armSwing[i] = .07f * loose + (i ? -1 : 1) * .03f * weight;
    p.elbow[i] = .10f + .12f * IdleHold(seed + 41u + i, t, 4.1f + .7f * i, 1.2f);
  }
  // glances: quick turn, then the eyes rest
  const float yaw = IdleHold(seed + 53u, t, 2.3f + .8f * IdleRandom(seed, 9), .42f);
  p.headYaw = (.16f + .42f * warmUp) * yaw * std::fabs(yaw) + .02f * sway;
  p.headPitch = (.03f + .05f * warmUp) * IdleHold(seed + 59u, t, 2.9f, .5f) + .012f * breath +
                .05f * tired;
  p.headRoll = .03f * weight;
  if (warmUp > 0) {
    // One small gesture in most stretches of six and a half seconds.
    const double s = t / 6.5 + IdleRandom(seed, 71);
    const int slot = int(std::floor(s));
    const float x = float(s - slot) * 6.5f, which = IdleRandom(seed + 61u, slot);
    const float on = IdleSmooth(x / .45f) * IdleSmooth((2.7f - x) / .55f) * warmUp;
    if (on > 0 && which < .28f) {  // shakes the arms loose
      const float f = std::sin(x * 19.f), g = std::sin(x * 19.f + 1.1f);
      for (int i = 0; i < 2; ++i) {
        p.armOut[i] += on * (.20f + .07f * f);
        p.elbow[i] += on * (.18f + .14f * g);
        p.armSwing[i] += on * .06f * (i ? f : -f);
      }
      p.shrug += on * .010f * std::fabs(f);
    } else if (on > 0 && which < .52f) {  // rolls the shoulders
      const float a = x * 4.6f;
      p.shrug += on * (.026f + .022f * std::sin(a));
      p.trunkPitch += on * .03f * std::cos(a);
      p.armOut[0] += on * .08f; p.armOut[1] += on * .08f;
    } else if (on > 0 && which < .72f) {  // stretches the neck, left and right
      p.headRoll += on * .34f * std::sin((x - .3f) * 2.7f);
      p.headYaw *= 1 - .7f * on;
    } else if (on > 0 && which < .86f) {  // looks at his boots and up again
      p.headPitch += on * .38f;
      p.trunkPitch += on * .05f;
      p.headYaw *= 1 - .8f * on;
    }
  }
  return p;
}
}  // namespace ufg
