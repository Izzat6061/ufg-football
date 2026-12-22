// UFG_MODIFIED_NOTICE: Modified for UFG Football 2027, 2026-12-15; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "refereecontroller.hpp"
#include "../../mobileoffside.hpp"

#include "../../../main.hpp"
#include "../../AIsupport/AIfunctions.hpp"
#include "../../match.hpp"
#include "../playerofficial.hpp"

#include <cstdlib>
#include <cstring>

RefereeController::RefereeController(Match* match) : IController(match) {}

RefereeController::~RefereeController() {
  if (Verbose())
    printf("exiting refereecontroller.. ");
  if (Verbose())
    printf("done\n");
}

PlayerOfficial* RefereeController::CastPlayer() {
  return static_cast<PlayerOfficial*>(player);
}

void RefereeController::GetForceField(std::vector<ForceSpot>& forceField) {
  {
    ForceSpot forceSpot;
    forceSpot.origin = match->GetBall()->GetAveragePosition(2000).Get2D() * 0.6f;
    forceSpot.magnetType = e_MagnetType_Attract;
    forceSpot.decayType = e_DecayType_Constant;
    forceSpot.power = 0.5f;
    forceField.push_back(forceSpot);
  }

  {
    ForceSpot forceSpot;
    forceSpot.origin = match->GetBall()->Predict(200).Get2D();
    forceSpot.magnetType = e_MagnetType_Repel;
    forceSpot.decayType = e_DecayType_Variable;
    forceSpot.power = 0.5f;
    forceSpot.scale = 10.0f;
    forceField.push_back(forceSpot);
  }

  std::vector<Player*> players;
  match->GetActiveTeamPlayers(0, players);  // todo: only closest players will do
  match->GetActiveTeamPlayers(1, players);
  for (unsigned int i = 0; i < players.size(); i++) {
    ForceSpot forceSpot;
    forceSpot.origin = players.at(i)->GetPosition() + players.at(i)->GetMovement() * 0.4f;
    forceSpot.magnetType = e_MagnetType_Repel;
    forceSpot.decayType = e_DecayType_Variable;
    forceSpot.power = 0.5f;
    forceSpot.scale = 10.0f;
    forceField.push_back(forceSpot);
  }
}

void RefereeController::RequestCommand(PlayerCommandQueue& commandQueue) {
  // 2027.30 check on the PC preview: UFG_CARD_DEBUG=2 makes the referee play the card-showing
  // clip over and over (with UFG_FOCUS_REFEREE the camera stays on him).
  static const char* cardDebug = std::getenv("UFG_CARD_DEBUG");
  if (cardDebug && std::strcmp(cardDebug, "2") == 0 &&
      CastPlayer()->GetOfficialType() == e_OfficialType_Referee) {
    PlayerCommand command;
    command.desiredFunctionType = e_FunctionType_Special;
    command.useDesiredMovement = false;
    command.useDesiredLookAt = false;
    command.useSpecialVar1 = true;
    command.specialVar1 = 3;
    commandQueue.push_back(command);
    return;
  }
  switch (CastPlayer()->GetOfficialType()) {
    case e_OfficialType_Referee:
      // 2027.53: the card sequence of the referee (cardsequence.hpp) decides what he does, not the
      // foul type and the restart time: hurry to the offender, face him, hold the card up.
      if (Player* offender = match->GetReferee() ? match->GetReferee()->GetCardOffender() : nullptr) {
        const ufg::CardSequence& cards = match->GetReferee()->GetCardSequence();
        const Vector3 toOffender = (offender->GetPosition() - CastPlayer()->GetPosition()).Get2D();
        const float distance = toOffender.GetLength();
        const Vector3 facing = toOffender.GetNormalized(CastPlayer()->GetDirectionVec());
        if (cards.WantsClip(match->GetActualTime_ms())) {
          PlayerCommand command;
          command.desiredFunctionType = e_FunctionType_Special;
          command.useDesiredMovement = false;
          command.useDesiredLookAt = false;
          command.useSpecialVar1 = true;
          command.specialVar1 = 3;
          commandQueue.push_back(command);
        }
        PlayerCommand command;
        command.desiredFunctionType = e_FunctionType_Movement;
        command.useDesiredMovement = true;
        command.useDesiredLookAt = true;
        command.desiredDirection = facing;
        // A brisk run while he is far, slowing into the last metres; then he stands and turns.
        const float gap = distance - ufg::CardSequence::kStopDistance;
        command.desiredVelocityFloat =
            cards.Arrived() || gap <= 0.f
                ? idleVelocity
                : distance > 4.f ? clamp(gap * 1.6f, walkVelocity, sprintVelocity * .9f)
                                 : walkVelocity;
        command.desiredLookAt = offender->GetPosition();
        commandQueue.push_back(command);

      } else {  // NORMAL

        PlayerCommand command;
        command.desiredFunctionType = e_FunctionType_Movement;
        command.useDesiredMovement = true;
        command.useDesiredLookAt = true;

        std::vector<ForceSpot> forceField;
        GetForceField(forceField);
        Vector3 desiredPosition = CastPlayer()->GetPosition() +
                                  AI_GetForceFieldMovement(forceField, CastPlayer()->GetPosition());

        command.desiredDirection = (desiredPosition - CastPlayer()->GetPosition())
                                       .GetNormalized(CastPlayer()->GetDirectionVec());
        command.desiredVelocityFloat =
            clamp((desiredPosition - CastPlayer()->GetPosition()).GetLength() *
                      distanceToVelocityMultiplier * 0.5f,
                  idleVelocity, sprintVelocity);  // take it easy, we are the ref
        command.desiredLookAt = match->GetBall()->Predict(60).Get2D();

        commandQueue.push_back(command);
      }
      break;

    case e_OfficialType_Linesman: {
      // 2027.53: offside - his own clip (001_linesman_offside.anim): upright, eyes on the pitch, the
      // flag up from its first frame. Officials::Process stops him and turns him to the pitch.
      static const bool flagDebug = std::getenv("UFG_FLAG_DEBUG") != nullptr;
      if (match->GetReferee() &&
          (match->GetReferee()->OffsideFlagRaised(player->GetPosition().coords[1]) ||
           (flagDebug && player->GetPosition().coords[1] < 0))) {
        PlayerCommand raise;
        raise.desiredFunctionType = e_FunctionType_Special;
        raise.useDesiredMovement = false;
        raise.useDesiredLookAt = false;
        raise.useSpecialVar1 = true;
        // 2027.56: the whole signal - up, then pointed over the pitch at the offence.
        const auto zone = ufg::offside::SignalZone(ufg::offside::Current().attackerY,
                                                   player->GetPosition().coords[1] < 0 ? -1 : 1,
                                                   pitchHalfH);
        raise.specialVar1 = zone == ufg::offside::Zone::Near     ? 14
                            : zone == ufg::offside::Zone::Middle ? 15
                                                                 : 16;
        commandQueue.push_back(raise);
        break;
      }
      PlayerCommand command;
      command.desiredFunctionType = e_FunctionType_Movement;
      command.useDesiredMovement = true;
      command.useDesiredLookAt = true;

      float offside;
      Vector3 desiredPosition;
      if (player->GetPosition().coords[1] < 0) {
        offside = AI_GetOffsideLine(match, match->GetMentalImage(0), 1);
        desiredPosition = Vector3(offside, -(pitchHalfH + 0.8f), 0);
      } else {
        offside = AI_GetOffsideLine(match, match->GetMentalImage(0), 0);
        desiredPosition = Vector3(offside, pitchHalfH + 0.8f, 0);
      }

      command.desiredDirection = (desiredPosition - CastPlayer()->GetPosition())
                                     .GetNormalized(CastPlayer()->GetDirectionVec());
      command.desiredVelocityFloat =
          RangeVelocity((desiredPosition - CastPlayer()->GetPosition()).GetLength() *
                        distanceToVelocityMultiplier);
      command.desiredLookAt = Vector3(desiredPosition.coords[0], 0, 0);

      commandQueue.push_back(command);
    } break;
  }
}

void RefereeController::Process() {}

Vector3 RefereeController::GetDirection() {
  return player->GetDirectionVec();
}

float RefereeController::GetFloatVelocity() {
  return player->GetFloatVelocity();
}

int RefereeController::GetReactionTime_ms() {
  return 60;
}

void RefereeController::Reset() {}
