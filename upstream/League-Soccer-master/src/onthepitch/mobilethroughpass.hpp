// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "base/math/vector3.hpp"
#include "mobilecontrol.hpp"
#include <vector>

namespace ufg {
using blunted::Vector3;
struct MobilePassRunner {
  Vector3 position, velocity;
  int id;
  bool goalkeeper = false;
};
struct MobileThroughPlan {
  Vector3 target;
  float duration, laneRisk, spaceSafety;
};
inline float MobileThroughHold(float charge) {
  if (!std::isfinite(charge))
    charge = .15f;
  return std::clamp((charge - .15f) / .85f, 0.f, 1.f);
}
inline float MobileThroughRange(float charge, float stick) {
  return .92f * std::pow(MobileThroughHold(charge), 1.25f) +
         .08f * std::clamp((stick - .16f) / .84f, 0.f, 1.f);
}
inline float MobileThroughCone(float stick) {
  // Half-angle: a soft thumb gets 45 degrees, a definite direction 35 degrees.
  return std::cos((45.f - 10.f * std::clamp(stick, 0.f, 1.f)) * .01745329252f);
}
inline float MobileThroughLaneRisk(const Vector3& origin, const Vector3& target, float duration,
                                   const std::vector<MobilePassRunner>& opponents) {
  const Vector3 lane = (target - origin).Get2D();
  const float distance = lane.GetLength();
  if (distance < 1.f)
    return 0;
  const Vector3 direction = lane / distance;
  float risk = 0;
  for (const auto& opponent : opponents) {
    const Vector3 relative = (opponent.position - origin).Get2D();
    const float arrival =
        std::clamp(relative.GetDotProduct(direction) / distance, 0.f, 1.f) * duration;
    const Vector3 future = relative + opponent.velocity.Get2D() * arrival;
    const float along = future.GetDotProduct(direction) / distance;
    risk +=
        MobileLaneThreat(along, (future - direction * (along * distance)).GetLength(), distance);
  }
  return std::min(risk, 3.f);
}
inline float MobileThroughSpace(const Vector3& point, float duration,
                                const std::vector<MobilePassRunner>& opponents) {
  float nearest = 6.f;
  for (const auto& opponent : opponents)
    nearest = std::min(
        nearest, (point - opponent.position - opponent.velocity * duration).Get2D().GetLength());
  return std::clamp(nearest / 4.f, 0.f, 1.f);
}
inline MobileThroughPlan PlanMobileThroughPass(const Vector3& origin,
                                               const MobilePassRunner& receiver, int side,
                                               float charge,
                                               const std::vector<MobilePassRunner>& opponents) {
  const float distance = (receiver.position - origin).Get2D().GetLength();
  const float hold = MobileThroughHold(charge);
  const float duration = std::clamp(.22f + distance / (19.f + hold * 9.f), .40f, 1.65f);
  const Vector3 run = receiver.velocity.Get2D();
  const Vector3 forward(float(-side), 0, 0);
  // 2027.45: a receiver who is standing or only jogging got the ball at his feet (the lead was
  // his velocity times the flight time, ~0.7-1.5 m) - the owner: "the through ball does not go
  // into the run". A through ball goes into space: towards goal (mostly straight forward), and
  // along his run as soon as he is really running.
  const float runWeight = std::clamp((run.GetLength() - 1.f) / 4.f, 0.f, 1.f);
  const Vector3 toGoal =
      (Vector3(52.5f * float(-side), 0, 0) - receiver.position).Get2D().GetNormalized(forward);
  const Vector3 space = (forward * .75f + toGoal * .25f).GetNormalized(forward);
  const Vector3 direction =
      (run.GetNormalized(forward) * runWeight + space * (1.f - runWeight)).GetNormalized(forward);
  // Target the actual run, not a fixed percentage of pitch length.
  Vector3 advance = run * duration + direction * (.65f + hold * .8f);
  const float minimumLead = std::clamp(distance * .22f, 2.f, 6.5f) * (1.f - .5f * runWeight);
  if (advance.GetLength() < minimumLead)
    advance = direction * minimumLead;
  // 2027: a long through ball leads a sprinting runner further (was a flat 8 m beyond 14 m,
  // so 30 m balls arrived behind the forward); up to 12 m at 38 m.
  const float advanceCap = distance < 14.f ? std::clamp(distance * .36f, 2.2f, 5.2f)
                                           : std::clamp(distance * .32f, 8.f, 12.f);
  const float advanceLength = advance.GetLength();
  if (advanceLength > advanceCap)
    advance *= advanceCap / advanceLength;
  const Vector3 lane = (receiver.position + advance - origin).Get2D().GetNormalized(forward);
  const Vector3 across(-lane.coords[1], lane.coords[0], 0);
  MobileThroughPlan best{};
  float bestCost = 10000;
  const float lateralLimit = std::clamp(distance * .065f, .65f, 1.8f);
  for (float amount : {1.f, .75f, .5f})
    for (float lateral : {0.f, -1.f, 1.f}) {
      Vector3 point =
          receiver.position.Get2D() + advance * amount + across * (lateral * lateralLimit);
      point.coords[0] = std::clamp(point.coords[0], -51.5f, 51.5f);
      point.coords[1] = std::clamp(point.coords[1], -33.f, 33.f);
      const float risk = MobileThroughLaneRisk(origin, point, duration, opponents);
      const float space = MobileThroughSpace(point, duration, opponents);
      const float cost =
          risk * 3.f + (1.f - space) * .65f + (1.f - amount) * .40f + std::fabs(lateral) * .20f;
      if (cost < bestCost) {
        bestCost = cost;
        best = {point, duration, risk, space};
      }
    }
  return best;
}
inline float MobileThroughScore(float alignment, float distance, float charge, float stick,
                                float spaceSafety, float laneRisk, float markingDistance) {
  const float angleFit = std::clamp(alignment, 0.f, 1.f);
  const float desired = 7.5f + 25.5f * MobileThroughRange(charge, stick);
  const float distanceFit =
      1.f - std::min(std::fabs(distance - desired) / std::max(12.f, desired), 1.f);
  // All three terms are normalized; raw 1/d would underweight range in metres.
  const float quality =
      .4f * angleFit + .4f * distanceFit + .2f * std::clamp(spaceSafety, 0.f, 1.f);
  const float marked = std::clamp(1.f - markingDistance, 0.f, 1.f);
  const float farPenalty = charge < .35f ? std::max(0.f, distance - desired - 6.f) * .035f : 0.f;
  return 1.f - quality + std::min(laneRisk, 1.f) * .45f + marked * .40f + farPenalty;
}
inline int SelectMobileThroughReceiver(const Vector3& origin, const Vector3& intent, float stick,
                                       float charge, int side,
                                       const std::vector<MobilePassRunner>& teammates,
                                       const std::vector<MobilePassRunner>& opponents) {
  const Vector3 direction = intent.Get2D().GetNormalized(Vector3(float(-side), 0, 0));
  int best = -1;
  float cost = 10000;
  for (int i = 0; i < int(teammates.size()); ++i) {
    const auto& mate = teammates[i];
    if (mate.goalkeeper)
      continue;
    const Vector3 offset = (mate.position - origin).Get2D();
    const float distance = offset.GetLength();
    if (distance < 1.f || distance > 55.f)
      continue;
    const float alignment = offset.GetDotProduct(direction) / distance;
    if (alignment < MobileThroughCone(stick))
      continue;
    const auto plan = PlanMobileThroughPass(origin, mate, side, charge, opponents);
    float markingDistance = 6.f;
    for (const auto& defender : opponents)
      markingDistance =
          std::min(markingDistance, (mate.position - defender.position).Get2D().GetLength());
    const float score = MobileThroughScore(alignment, distance, charge, stick, plan.spaceSafety,
                                           plan.laneRisk, markingDistance);
    if (score < cost - 1e-5f ||
        (std::fabs(score - cost) <= 1e-5f && best >= 0 && mate.id < teammates[best].id)) {
      cost = score;
      best = i;
    }
  }
  return best;  // No mate in cone: retain possession rather than kick at empty grass.
}
}
