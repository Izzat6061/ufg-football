// UFG_MODIFIED_NOTICE: Runs into the box for UFG Football 2027, 2026-12-22.
#pragma once
#include <algorithm>
#include <vector>

#include "../match.hpp"
#include "AIfunctions.hpp"

namespace ufg {
// 2027.55: when the ball comes within 34 m of the goal line, the forwards and the most advanced
// midfielders arrive in the box (near post, far post, penalty spot, edge) instead of keeping
// their place in the formation - without them there was nobody to cross or cut the ball back to.
// Both teams do it; a level of the computer sends one to four players.
inline bool BoxRun(Match* match, const MentalImage* image, Team* team, Player* self,
                   Vector3& position) {
  if (!match->IsInPlay() || match->IsInSetPiece() || team->GetFadingTeamPossessionAmount() < 1.02f)
    return false;
  Player* carrier = team->GetDesignatedTeamPossessionPlayer();
  if (!carrier || carrier == self)
    return false;
  const float forward = -float(team->GetSide());
  const Vector3 ball = match->GetBall()->Predict(200).Get2D();
  if (ball.coords[0] * forward < pitchHalfW - 34.f)
    return false;
  struct Runner {
    Player* player;
    float score;
  };
  std::vector<Runner> runners;
  for (const auto& mate : team->GetAllPlayers()) {
    if (!mate->IsActive() || mate.get() == carrier)
      continue;
    const e_PlayerRole role = mate->GetDynamicFormationEntry().role;
    const float mindSet = AI_GetMindSet(role);
    if (role == e_PlayerRole_GK || mindSet < .45f || team->IsHumanControlled(mate->GetID()))
      continue;
    const float away = std::max(0.f, pitchHalfW - 12.f - mate->GetPosition().coords[0] * forward);
    runners.push_back({mate.get(), mindSet * 14.f - away * .35f});
  }
  std::sort(runners.begin(), runners.end(),
            [](const Runner& a, const Runner& b) { return a.score > b.score; });
  const std::size_t wanted =
      team->GetHumanGamerCount() > 0 ? 3u : std::size_t(match->GetCpuProfile(team->GetID()).boxRunners);
  if (runners.size() > wanted)
    runners.resize(wanted);
  if (std::none_of(runners.begin(), runners.end(),
                   [self](const Runner& r) { return r.player == self; }))
    return false;
  // The runner nearest to the ball's side takes the nearest place, so that nobody crosses over.
  const float ballSide = ball.coords[1] >= 0.f ? 1.f : -1.f;
  std::vector<BoxSpot> spots;
  for (std::size_t i = 0; i < runners.size(); ++i) spots.push_back(BoxRunSpot(int(i)));
  std::sort(spots.begin(), spots.end(),
            [](const BoxSpot& a, const BoxSpot& b) { return a.y > b.y; });
  std::sort(runners.begin(), runners.end(), [ballSide](const Runner& a, const Runner& b) {
    return a.player->GetPosition().coords[1] * ballSide >
           b.player->GetPosition().coords[1] * ballSide;
  });
  for (std::size_t i = 0; i < runners.size(); ++i) {
    if (runners[i].player != self)
      continue;
    float x = pitchHalfW - spots[i].fromLine;
    const float line = AI_GetOffsideLine(match, image, 1 - team->GetID()) * forward;
    x = std::min(x, std::max(line, ball.coords[0] * forward) - .5f);
    position = Vector3(x * forward, spots[i].y * ballSide, 0);
    return true;
  }
  return false;
}
}  // namespace ufg
