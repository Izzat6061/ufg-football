// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <algorithm>
#include <cmath>

namespace ufg {
// Lower is better. 2027.45: the stick's direction decides (owner: "I point the long pass at the
// far man and it goes to the one next to me"). Before, a tap wanted a mate ~6.5 m away and a
// mate 26 degrees off the stick at 12 m beat the man exactly on the stick at 40 m. Now the
// angle costs ~3 per radian, the hold only breaks ties between mates in about the same
// direction (thumb tolerance ~10-12 degrees), and a far mate on the stick is found by a tap too.
inline float MobilePassScore(float alignment, float distance, float charge, bool through) {
  const float curvedCharge = std::pow(std::clamp(charge, 0.f, 1.f), 1.35f);
  const float desired = (through ? 11.f : 8.f) + curvedCharge * (through ? 24.f : 26.f);
  const float angle = std::acos(std::clamp(alignment, -1.0f, 1.0f));
  const float angleCost = angle < .6f ? angle * 3.f : 1.8f + (angle - .6f) * 4.f;
  return angleCost + std::abs(distance - desired) * .022f + (distance > 48.f ? 1.f : 0.f);
}
// 2027.45 press speed: a sprint from afar; near the carrier his pace plus a margin that grows
// with the gap (0.5 m/s at 0.8 m), never below a walk - no sprint/walk cliff at a fixed distance.
inline float MobilePressSpeed(float gap, float carrierSpeed, float walk, float sprint) {
  const float margin = std::max(gap * 1.4f - .6f, .5f);  // continuous: reaches a sprint by ~6 m
  return std::clamp(carrierSpeed + margin, walk, sprint);
}
inline float MobileShotPower(float charge) {
  // 2026.21.2: a quick tap is a firmer shot (.56 -> .62); full charge unchanged.
  return .62f + .36f * std::pow(std::clamp(charge, 0.f, 1.f), .52f);
}
inline float MobileLaneThreat(float along, float lateral, float distance) {
  if (along < 0.04f || along > 1.04f)
    return 0.0f;
  const float width = 1.25f + std::min(distance, 40.0f) * 0.022f;
  const float danger = std::clamp(1.0f - lateral / width, 0.0f, 1.0f);
  return danger * danger;
}
// 2027.31: can this opponent cut out the pass? Instead of a fixed corridor: along the ball's path
// (from the passer at 0,0 to the target at tx,ty, ball speed in m/s) the time the ball needs to
// get to a point against the time the opponent (at ox,oy running ovx,ovy) needs, with 0.25 s to
// react, 6.5 m/s and a 1 m reach with a leg. 1 = he is there first, 0 = he cannot get there.
// Real passes are lost exactly so: a ball played slowly past a man who only has to take two steps.
inline float MobileInterceptThreat(float tx, float ty, float ox, float oy, float ovx, float ovy,
                                   float ballSpeed) {
  const float distance = std::sqrt(tx * tx + ty * ty);
  if (distance < 1.0f || ballSpeed <= 0.f)
    return 0.0f;
  float worst = 0.0f;
  for (int i = 1; i <= 10; i++) {
    const float t = i / 10.0f;
    const float px = tx * t, py = ty * t;
    const float ballTime = t * distance / ballSpeed;
    // where he will be when he starts to react, then how far he still has to go
    const float lead = std::min(ballTime, .4f);
    const float dx = ox + ovx * lead - px, dy = oy + ovy * lead - py;
    const float gap = std::max(0.0f, std::sqrt(dx * dx + dy * dy) - 1.0f);
    const float manTime = .25f + gap / 6.5f;
    const float margin = manTime - ballTime;  // > 0: the ball passes before he arrives
    worst = std::max(worst, std::clamp(1.0f - margin / .35f, 0.0f, 1.0f));
  }
  return worst;
}
// Ball speed of a ground pass over this distance (as the engine plays them, roughly).
inline float MobileGroundPassSpeed(float distance) {
  return std::clamp(9.0f + distance * .32f, 9.0f, 22.0f);
}
inline bool MobileSwitchPresser(float currentDistance, float nearestDistance, bool firstPress,
                                unsigned long sinceSwitch = 0) {
  // Preserve a deliberate selection. Only rescue a remote player on a new press.
  return firstPress && sinceSwitch > 5000 && currentDistance > 20.f && nearestDistance < 6.f;
}
}
