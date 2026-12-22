#include "../../../../AIsupport/teamspacing.hpp"
#include "default_mid.hpp"

#include "../../../../../main.hpp"
#include "../../../../AIsupport/showforball.hpp"
#include "../../../../AIsupport/boxruns.hpp"

DefaultMidfieldStrategy::DefaultMidfieldStrategy(ElizaController* controller)
    : Strategy(controller) {
  name = "default midfield";
}

DefaultMidfieldStrategy::~DefaultMidfieldStrategy() {}

void DefaultMidfieldStrategy::RequestInput(const MentalImage* mentalImage, Vector3& direction,
                                           float& velocity) {
  bool offensiveComponents = true;
  bool defensiveComponents = true;
  bool laziness = true;

  Vector3 desiredPosition_static =
      team->GetController()->GetAdaptedFormationPosition(CastPlayer(), false);
  Vector3 desiredPosition_dynamic =
      team->GetController()->GetAdaptedFormationPosition(CastPlayer(), true);
  float actionDistance = NormalizedClamp(
      player->GetPosition().GetDistance(match->GetDesignatedPossessionPlayer()->GetPosition()),
      15.0f, 20.0f);
  float staticPositionBias = curve(
      0.9f * actionDistance,
      1.0f);  // lower values = swap position with other players' formation positions more easily
  Vector3 desiredPosition = desiredPosition_static * staticPositionBias +
                            desiredPosition_dynamic * (1.0f - staticPositionBias);

  if (offensiveComponents) {
    // support position
    float attackBias =
        NormalizedClamp((controller->GetFadingTeamPossessionAmount() - 0.5f) * 1.0f, 0.1f, 0.7f);
    bool makeRun = false;
    if (attackBias > 0.9f) {
      if (team->GetController()->GetEndApplyAttackingRun_ms() > match->GetActualTime_ms() &&
          team->GetController()->GetAttackingRunPlayer() == player) {
        makeRun = true;
      }
    }
    Vector3 supportPosition =
        controller->GetSupportPosition_ForceField(mentalImage, desiredPosition, makeRun);
    desiredPosition = desiredPosition * (1.0f - attackBias) + supportPosition * attackBias;
  }


  // UFG 2027 "show for the ball": when we have the ball, the two team-mates nearest to the
  // carrier move into a spot where a pass can actually reach them (open lane, space,
  // forward if possible) - they think about receiving instead of only holding the shape.
  if (controller->GetFadingTeamPossessionAmount() > 1.05f && match->IsInPlay() &&
      !match->IsInSetPiece()) {
    Player* carrier = team->GetDesignatedTeamPossessionPlayer();
    if (carrier && carrier != CastPlayer() && carrier->HasPossession()) {
      const float myDistance = (carrier->GetPosition() - player->GetPosition()).Get2D().GetLength();
      int closer = 0;
      for (const auto& mate : team->GetAllPlayers())
        if (mate->IsActive() && mate.get() != carrier && mate.get() != CastPlayer() &&
            mate->GetFormationEntry().role != e_PlayerRole_GK &&
            (carrier->GetPosition() - mate->GetPosition()).Get2D().GetLength() < myDistance)
          ++closer;
      if (closer < 2 && myDistance > 4.0f && myDistance < 26.0f) {
        ufg::ShowForBallInput in;
        in.carrier = carrier->GetPosition();
        in.self = player->GetPosition();
        in.forward = Vector3(-team->GetSide(), 0, 0);
        in.pitchHalfW = pitchHalfW;
        in.pitchHalfH = pitchHalfH;
        for (const auto& o : match->GetTeam(1 - team->GetID())->GetAllPlayers())
          if (o->IsActive())
            in.opponents.push_back(o->GetPosition() + o->GetMovement() * 0.35f);
        desiredPosition = desiredPosition * 0.35f + ufg::ShowForBallSpot(in) * 0.65f;
      }
    }
  }
  if (Vector3 arrival; ufg::BoxRun(match, mentalImage, team, CastPlayer(), arrival)) {
    desiredPosition = desiredPosition * 0.12f + arrival * 0.88f;
    laziness = false;
  }
  if (defensiveComponents) {
    float mindset = AI_GetMindSet(CastPlayer()->GetDynamicFormationEntry().role);
    controller->AddDefensiveComponent(
        desiredPosition,
        pow(clamp(1.5f - mindset - controller->GetFadingTeamPossessionAmount(), 0.0f, 1.0f), 0.7f));

    // offside trap (used to be applied before AddDefensiveComponent)
    team->GetController()->ApplyOffsideTrap(desiredPosition);
  }

  static const bool spacing = GetConfiguration()->GetBool("team_spacing", true);
  if (spacing) {  // 2027.16: keep apart from teammates (no bunching), see teamspacing.hpp
    std::vector<Vector3> mates;
    for (const auto& owned : team->GetAllPlayers())
      if (Player* mate = owned.get(); mate != player && mate->IsActive() &&
          mate->GetFormationEntry().role != e_PlayerRole_GK)
        mates.push_back(mate->GetPosition() + mate->GetMovement() * .4f);
    desiredPosition = ufg::SpreadFromTeammates(desiredPosition, mates, match->GetBall()->Predict(0));
  }
  direction = (desiredPosition - player->GetPosition()).GetNormalized(player->GetDirectionVec());
  float desiredVelocity =
      (desiredPosition - player->GetPosition()).GetLength() * distanceToVelocityMultiplier;

  // laziness
  if (laziness)
    desiredVelocity = controller->GetLazyVelocity(desiredVelocity);

  desiredVelocity = clamp(desiredVelocity, 0, sprintVelocity);

  velocity = desiredVelocity;
}
