// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include "mobilecontrol.hpp"
#include "mobilethroughpass.hpp"
#include "player/player.hpp"
#include "team.hpp"

namespace ufg {
// Intent assistance only. Ball speed, interceptions and player attributes are
// still resolved by the original simulation; a blocked pass is not guaranteed.
inline float MobileLaneRisk(const Vector3& origin, const Vector3& target,
                            const std::vector<Player*>& opponents) {
  const Vector3 lane = (target - origin).Get2D();
  const float distance = lane.GetLength();
  if (distance < 1.0f)
    return 0.0f;
  const Vector3 direction = lane / distance;
  float risk = 0;
  for (Player* opponent : opponents) {
    const Vector3 relative = (opponent->GetPosition() - origin).Get2D();
    const float t = relative.GetDotProduct(direction) / distance;
    const Vector3 future =
        relative + opponent->GetMovement().Get2D() * std::clamp(t * distance / 18.0f, 0.0f, 0.65f);
    const float along = future.GetDotProduct(direction) / distance;
    const float lateral = (future - direction * (along * distance)).GetLength();
    risk += MobileLaneThreat(along, lateral, distance);
  }
  return std::min(risk, 3.0f);
}

// 2027.31: time-based interception risk of a ground pass (see MobileInterceptThreat), summed
// over the opponents, at most 3.
inline float MobileInterceptRisk(const Vector3& origin, const Vector3& target,
                                 const std::vector<Player*>& opponents) {
  const Vector3 lane = (target - origin).Get2D();
  const float speed = MobileGroundPassSpeed(lane.GetLength());
  float risk = 0;
  for (Player* opponent : opponents) {
    const Vector3 rel = (opponent->GetPosition() - origin).Get2D();
    const Vector3 vel = opponent->GetMovement().Get2D();
    risk += MobileInterceptThreat(lane.coords[0], lane.coords[1], rel.coords[0], rel.coords[1],
                                  vel.coords[0], vel.coords[1], speed);
  }
  return std::min(risk, 3.0f);
}

// 2027.62: who gets to the place where a high ball comes down before our man does: 1 for an opponent
// who stands there, nothing beyond 7 m; and one right in front of the kicker, who blocks it.
inline float MobileLandingRisk(const Vector3& origin, const Vector3& target,
                               const std::vector<Player*>& opponents) {
  const Vector3 way = (target - origin).Get2D();
  const Vector3 heading = way.GetNormalized(Vector3(1, 0, 0));
  float risk = 0;
  for (Player* opponent : opponents) {
    const Vector3 at = opponent->GetPosition().Get2D();
    const float gap = (at + opponent->GetMovement().Get2D() * .5f - target.Get2D()).GetLength();
    const float near = std::clamp((7.f - gap) / 5.f, 0.f, 1.f);
    risk += near * near;
    const Vector3 ahead = at - origin.Get2D();
    const float along = ahead.GetDotProduct(heading);
    if (along > .3f && along < 3.f && (ahead - heading * along).GetLength() < .8f)
      risk += .7f;
  }
  return std::min(risk, 2.f);
}

inline MobilePassRunner MobileRunner(Player* player) {
  return {player->GetPosition().Get2D(), player->GetMovement().Get2D(), player->GetID(),
          player->GetFormationEntry().role == e_PlayerRole_GK, player->GetMaxVelocity()};
}
inline std::vector<MobilePassRunner> MobileRunners(const std::vector<Player*>& players) {
  std::vector<MobilePassRunner> result;
  result.reserve(players.size());
  for (Player* player : players)
    result.push_back(MobileRunner(player));
  return result;
}
inline MobileThroughPlan MobileThroughPlanFor(const Vector3& origin, Player* receiver, int side,
                                              const std::vector<Player*>& opponents, float charge,
                                              float wetness, bool lofted = false) {
  return PlanMobileThroughPass(origin, MobileRunner(receiver), side, charge,
                               MobileRunners(opponents), wetness, lofted);
}
}
