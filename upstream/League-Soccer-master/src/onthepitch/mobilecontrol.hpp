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
// 2027.62 the long ball (owner: "I give a long one to the far man, why does he give it to the man next
// to him?"). A held button used to ask for 34 m with only .022 a metre, so a man at 10 m, five degrees
// nearer to the thumb, still won. The longer the hold - or a lofted ball, which is a long ball by its
// nature - the more a man who stands too near costs; one who stands further than asked costs little.
inline float MobileLongWish(float charge, bool lofted) {
  if (lofted)
    return 1.f;
  const float t = std::clamp((charge - .35f) / .40f, 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}
inline float MobilePassRange(float charge, bool through, bool lofted) {
  charge = std::clamp(charge, 0.f, 1.f);
  if (lofted)  // a flick 27 m, held 48 m
    return 27.f + 21.f * std::clamp((charge - .62f) / .38f, 0.f, 1.f);
  return (through ? 11.f : 8.f) + std::pow(charge, 1.35f) * (through ? 24.f : 26.f) +
         (through ? 0.f : 8.f * MobileLongWish(charge, false));  // held to the end: 42 m
}
inline float MobilePassScore(float alignment, float distance, float charge, bool through,
                             bool lofted = false) {
  const float wish = MobileLongWish(charge, lofted), off = distance - MobilePassRange(charge, through, lofted);
  const float angle = std::acos(std::clamp(alignment, -1.0f, 1.0f));
  const float angleCost = angle < .6f ? angle * 3.f : 1.8f + (angle - .6f) * 4.f;
  const float range = off < 0.f ? -off * (.022f + .040f * wish) : off * .022f;
  return angleCost + range + (lofted ? std::max(0.f, 14.f - distance) * .12f : 0.f) +
         (wish > .5f ? std::max(0.f, distance - 46.f) * .05f  // the other side of the ground is not meant
                     : distance > 48.f ? 1.f : 0.f);
}
// Seconds of his run a high ball is played in front of a man (he adjusts to the rest himself).
inline float MobileLoftLead(float distance) { return std::clamp(.20f + .027f * distance, .5f, 1.35f); }
// What the opponents cost: 0 .. about 3. Along the ground every man on the way counts; a high ball
// only fears the one who stands where it comes down (`landing`, MobileLandingRisk).
inline float MobileGroundRiskCost(float risk) { return risk * 2.4f; }  // 2027.45
inline float MobileAirRiskCost(float landing) { return .30f + landing * .9f; }
// A long ball along the ground with men in the way goes over them.
inline bool MobileLiftsLongPass(float distance, float charge, float ground, float landing) {
  return MobileLongWish(charge, false) > .5f && distance > 19.f &&
         MobileAirRiskCost(landing) < MobileGroundRiskCost(ground);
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
