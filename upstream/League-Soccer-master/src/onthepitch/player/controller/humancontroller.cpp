// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "humancontroller.hpp"
#include "../../mobiletraining.hpp"
#include "../../crashnote.hpp"

#include "../../../main.hpp"
#include "../../AIsupport/AIfunctions.hpp"
#include "../../humanspeed.hpp"
#include "../../keeperthrow.hpp"
#include "../../playercontrolsettings.hpp"
#ifdef __ANDROID__
#include "../../../hid/touchgamepad.hpp"
#include <android/log.h>
#include <cstdlib>
#endif
#include "../../mobilecontrol.hpp"
#include "../../strike.hpp"
#include "../humanoid/humanoid_utils.hpp"
#include "../../mobilepassassist.hpp"
#include "mobile_runtime.hpp"
#include "../../mobilevectors.hpp"
#include "../../mobiledribble.hpp"
#include "controlprobe.hpp"

HumanController::HumanController(Match* match, IHIDevice* hid) : PlayerController(match), hid(hid) {
  Reset();
}

HumanController::~HumanController() {}

void HumanController::SetPlayer(PlayerBase* player) {
  sprintTap.Reset();
  mobileOneTouch.Clear();mobileSprintCut.Reset();
  mobilePassTarget = nullptr;
  mobileSteeringReady=false;
  mobileContainmentCarrier=-1;
  lastSwitchTime_ms = match->GetActualTime_ms();

  PlayerController::SetPlayer(player);
}

void HumanController::RequestCommand(PlayerCommandQueue& commandQueue) {
  CastPlayer()->SetDesiredTimeToBall_ms(0);

  _Preprocess();  // calculate some variables

  // human input

  Vector3 rawInputDirection;
  float rawInputVelocityFloat = 0;
  _GetHidInput(rawInputDirection, rawInputVelocityFloat);
  _SetInput(rawInputDirection, rawInputVelocityFloat);
  Player* containmentTarget=_MobileContainmentTarget();
  if (slideWanted) {  // 2027.60: before everything else
    PlayerCommand command;
    command.desiredFunctionType = e_FunctionType_Sliding;
    command.useDesiredMovement = true;
    command.desiredDirection = slideWay;
    command.desiredVelocityFloat = std::max(player->GetMovement().GetLength(), dribbleVelocity);
    command.useDesiredLookAt = true;
    command.desiredLookAt = player->GetPosition() + slideWay * 10.f;
    commandQueue.push_back(command);
  }

  // clear buffer?

  e_FunctionType functionType = CastPlayer()->GetCurrentFunctionType();
  if (actionMode == 2 &&
      (functionType == e_FunctionType_ShortPass || functionType == e_FunctionType_LongPass ||
       functionType == e_FunctionType_HighPass || functionType == e_FunctionType_Shot) &&
      !CastPlayer()->TouchPending()) {
    mobileOneTouch.Clear();
    actionMode = 0;
    gauge_ms = 0;
    actionBufferTime_ms = 0; mobilePassTarget = nullptr;
  }

  if (actionMode == 1 &&
      (functionType == e_FunctionType_Sliding || functionType == e_FunctionType_Interfere) &&
      !CastPlayer()->TouchPending()) {
    actionMode = 0;
    gauge_ms = 0;
    actionBufferTime_ms = 0; mobilePassTarget = nullptr;
  }

  // super cancel (R1 + R2): immediately abort any buffered action or power gauge
  if (IsSuperCancelling()) {
    mobileOneTouch.Clear();
    actionMode = 0;
    gauge_ms = 0;
    actionBufferTime_ms = 0; mobilePassTarget = nullptr;
  }

  // cancels
  if(actionMode!=2&&mobileOneTouch.armed)mobileOneTouch.Clear();

  // shot cancel / fake shot
  if (actionMode == 2 &&
      (actionButton == e_ButtonFunction_Shot || actionButton == e_ButtonFunction_HighPass) &&
      hid->GetButton(e_ButtonFunction_ShortPass) && !match->IsInSetPiece()) {
    actionMode = 0;
    gauge_ms = 0;
    actionBufferTime_ms = 0; mobilePassTarget = nullptr;

    // Classic PES Fake Shot: immediately trigger a sharp cut in the stick direction if on the ball
    if (CastPlayer()->HasPossession() || match->GetDesignatedPossessionPlayer() == CastPlayer()) {
      PlayerCommand fakeShotCut;
      fakeShotCut.desiredFunctionType = e_FunctionType_BallControl;
      fakeShotCut.useDesiredMovement = true;
      fakeShotCut.desiredDirection = inputDirection;
      fakeShotCut.desiredVelocityFloat = dribbleVelocity;
      fakeShotCut.modifier |= e_PlayerCommandModifier_FakeShot;
      commandQueue.push_back(fakeShotCut);
    }
  }

  // cancel action buffer
  const bool recoveryContact=AI_HasRecentRecoveryContact(CastPlayer());
  if (actionMode == 2 && !match->IsInSetPiece() &&
      (actionBufferTime_ms > 2000 ||
       (!mobileOneTouch.armed&&!recoveryContact&&CastPlayer()->GetTimeNeededToGetToBall_ms() >
           CastPlayer()->GetTimeNeededToGetToBall_previous_ms() + 700) ||
       (CastPlayer()->GetCurrentFunctionType() == e_FunctionType_Interfere && CastPlayer()->TouchPending() && !recoveryContact))) {
    actionMode = 0;
    gauge_ms = 0;
    actionBufferTime_ms = 0; mobilePassTarget = nullptr;
  }

  // cancel pressure and such
  if (actionMode == 1 && actionBufferTime_ms > 1000) {
    actionMode = 0;
    gauge_ms = 0;
    actionBufferTime_ms = 0; mobilePassTarget = nullptr;
  }

  // execute buffer?

  if (actionMode == 2) {
    if (hid->GetDeviceType() == e_HIDeviceType_Touch || !hid->GetButton(actionButton) ||
        (hid->GetButton(actionButton) &&
         gauge_ms >
             500) ||  // allow anim to kick in before queue is complete (before button is released),
                      // it will usually touch ball after the remaining time anyway, so we still
                      // have time to add more power, yet still respond as fast as possible
        (!CastPlayer()->HasPossession() && !match->IsInSetPiece() && actionBufferTime_ms > 0)) {
      int baseTime_ms =
          60;  // substract a little because we can't really press a button shorter than this
      float gaugeFactor = (gauge_ms - baseTime_ms) * (1.0f / float(1000 - baseTime_ms));
      gaugeFactor = clamp(gaugeFactor, 0.0f, 1.0f);
      const bool mobileAction = hid->GetDeviceType() == e_HIDeviceType_Touch;
      if (mobileAction) gaugeFactor = mobileActionCharge;

      // action button released!

      // force set piece methods
      if (match->IsInSetPiece() && team->GetController()->GetPieceTaker() == player &&
          team->GetController()->GetSetPieceType() == e_SetPiece_KickOff) {
        PlayerCommand command;

        command.desiredFunctionType = e_FunctionType_ShortPass;
        command.touchInfo.autoDirectionBias = 1.0f;
        command.touchInfo.autoPowerBias = 1.0f;
        command.touchInfo.inputDirection = player->GetDirectionVec();  // dud
        command.touchInfo.inputPower = 0.1f;                           // dud

        Vector3 desiredTargetPosition = player->GetPosition() + player->GetDirectionVec() * 1.0f;
        command.touchInfo.forcedTargetPlayer =
            AI_GetClosestPlayer(team, desiredTargetPosition, false, CastPlayer());

        AI_GetPass(CastPlayer(), command.desiredFunctionType, command.touchInfo.inputDirection,
                   command.touchInfo.inputPower, command.touchInfo.autoDirectionBias,
                   command.touchInfo.autoPowerBias, command.touchInfo.desiredDirection,
                   command.touchInfo.desiredPower, command.touchInfo.targetPlayer,
                   command.touchInfo.forcedTargetPlayer);

        commandQueue.push_back(command);

      } else if (setPieceAiming && mobileAction &&
                 (actionButton == e_ButtonFunction_ShortPass ||
                  actionButton == e_ButtonFunction_LongPass ||
                  actionButton == e_ButtonFunction_HighPass)) {
        // 2026.21.12 aimed corner / wide free kick: Pass = lofted cross, Through = driven
        // cross, both landing on the aim point; the nearest team-mate is the receiver.
        const bool driven = actionButton == e_ButtonFunction_LongPass;
        PlayerCommand command;
        command.desiredFunctionType = e_FunctionType_HighPass;
        command.useDesiredMovement = false;
        command.useDesiredLookAt = false;
        command.touchInfo.inputDirection = (setPieceAim - player->GetPosition()).Get2D().GetNormalized(player->GetDirectionVec());
        command.touchInfo.inputPower = .8f;
        command.touchInfo.autoDirectionBias = 0.f;
        command.touchInfo.autoPowerBias = 0.f;
        command.touchInfo.forcedTargetPlayer = AI_GetClosestPlayer(team, setPieceAim, false, CastPlayer());
        _StampMobileKick(command, e_PlayerCommandModifier_MobileGesturePass);
        command.touchInfo.mobileInputFlags = driven ? ufg::MobileDrivenFlag : ufg::MobileLoftFlag;
        command.touchInfo.mobileTarget = setPieceAim;
        command.touchInfo.mobileTargetValid = true;
        AI_GetPass(CastPlayer(), command.desiredFunctionType, command.touchInfo.inputDirection,
                   command.touchInfo.inputPower, command.touchInfo.autoDirectionBias,
                   command.touchInfo.autoPowerBias, command.touchInfo.desiredDirection,
                   command.touchInfo.desiredPower, command.touchInfo.targetPlayer,
                   command.touchInfo.forcedTargetPlayer);
        command.touchInfo.desiredDirection = command.touchInfo.inputDirection;
        commandQueue.push_back(command);
        setPieceAiming = false;

      } else if (actionButton == e_ButtonFunction_ShortPass) {
        PlayerCommand command;
        command.desiredFunctionType = e_FunctionType_ShortPass;
        command.useDesiredMovement = false;
        command.useDesiredLookAt = false;

        // Classic PES 5/6 1-2 Pass: L1 + ShortPass makes passer break forward dynamically
        if (hid->GetButton(e_ButtonFunction_Switch)) {
          command.modifier |= e_PlayerCommandModifier_OneTwo;
          // The run begins when the pass actually touches the ball.
        }

        float inputPower = clamp(pow(gaugeFactor, 0.7f), 0.01f, 1.0f);
        command.touchInfo.inputDirection = inputDirection;
        command.touchInfo.inputPower = inputPower;
        command.touchInfo.autoDirectionBias = GetConfiguration()->GetReal(
            "gameplay_shortpass_autodirection", _default_ShortPass_AutoDirection);
        command.touchInfo.autoPowerBias = GetConfiguration()->GetReal(
            "gameplay_shortpass_autopower", _default_ShortPass_AutoPower);
        if (!mobileAction || _AssistMobilePass(command)) {
        AI_GetPass(CastPlayer(), command.desiredFunctionType, command.touchInfo.inputDirection,
                   command.touchInfo.inputPower, command.touchInfo.autoDirectionBias,
                   command.touchInfo.autoPowerBias, command.touchInfo.desiredDirection,
                   command.touchInfo.desiredPower, command.touchInfo.targetPlayer,
                   command.touchInfo.forcedTargetPlayer);

        commandQueue.push_back(command);
        }

      } else if (actionButton == e_ButtonFunction_LongPass) {
        PlayerCommand command;
        command.desiredFunctionType = e_FunctionType_LongPass;
        command.useDesiredMovement = false;
        command.useDesiredLookAt = false;

        float inputPower = clamp(pow(gaugeFactor, 0.65f), 0.01f, 1.0f);
        command.touchInfo.inputDirection = inputDirection;
        command.touchInfo.inputPower = inputPower;
        command.touchInfo.autoDirectionBias = GetConfiguration()->GetReal(
            "gameplay_throughpass_autodirection", _default_ThroughPass_AutoDirection);
        command.touchInfo.autoPowerBias = GetConfiguration()->GetReal(
            "gameplay_throughpass_autopower", _default_ThroughPass_AutoPower);
        if (!mobileAction || _AssistMobilePass(command)) {
        AI_GetPass(CastPlayer(), command.desiredFunctionType, command.touchInfo.inputDirection,
                   command.touchInfo.inputPower, command.touchInfo.autoDirectionBias,
                   command.touchInfo.autoPowerBias, command.touchInfo.desiredDirection,
                   command.touchInfo.desiredPower, command.touchInfo.targetPlayer,
                   command.touchInfo.forcedTargetPlayer);

        commandQueue.push_back(command);
        }

      } else if (actionButton == e_ButtonFunction_HighPass) {
        PlayerCommand command;
        command.desiredFunctionType = e_FunctionType_HighPass;
        command.useDesiredMovement = false;
        command.useDesiredLookAt = false;

        float inputPower = clamp(pow(gaugeFactor, 0.55f), 0.01f, 1.0f);
        command.touchInfo.inputDirection = inputDirection;
        command.touchInfo.inputPower = inputPower;
        command.touchInfo.autoDirectionBias = GetConfiguration()->GetReal(
            "gameplay_highpass_autodirection", _default_HighPass_AutoDirection);
        command.touchInfo.autoPowerBias =
            GetConfiguration()->GetReal("gameplay_highpass_autopower", _default_HighPass_AutoPower);
        bool ready=true;
        if (mobileAction&&(mobileActionFlags&2048)&&!match->IsInSetPiece()&&match->IsInPlay()){
          _AssistMobileLoft(command);
          _StampMobileKick(command,e_PlayerCommandModifier_MobileLoftVector);
        }else if(mobileAction)ready=_AssistMobilePass(command); // Existing corners/free-kicks unchanged.
        if(ready){
        AI_GetPass(CastPlayer(), command.desiredFunctionType, command.touchInfo.inputDirection,
                   command.touchInfo.inputPower, command.touchInfo.autoDirectionBias,
                   command.touchInfo.autoPowerBias, command.touchInfo.desiredDirection,
                   command.touchInfo.desiredPower, command.touchInfo.targetPlayer,
                   command.touchInfo.forcedTargetPlayer);

        commandQueue.push_back(command);
        }

      } else if (actionButton == e_ButtonFunction_Shot) {
        PlayerCommand command;
        command.desiredFunctionType = e_FunctionType_Shot;
        command.useDesiredMovement = false;
        command.useDesiredLookAt = false;
        command.desiredVelocityFloat =
            inputVelocityFloat;  // this is so we can use sprint/dribble buttons as shot modifiers

        // Classic PES 5/6 Chip Shot: L1 + Shoot
        if (mobileAction ? mobileChip : hid->GetButton(e_ButtonFunction_Switch)) {
          command.modifier |= e_PlayerCommandModifier_Chip;
        } else if (mobileAction ? mobileFinesse : hid->GetButton(e_ButtonFunction_Dribble)) {
          // Controlled shot: chip takes precedence when both modifiers are held.
          command.modifier |= e_PlayerCommandModifier_Finesse;
          if (mobileAction) {
            command.touchInfo.shotBend = mobileActionFlags & ufg::MobileBendLeftFlag    ? -1.f
                                         : mobileActionFlags & ufg::MobileBendRightFlag ? 1.f
                                                                                        : 0.f;
            command.touchInfo.shotCurl = mobileActionFlags & ufg::MobileFullCurlFlag ? 1.f : .5f;
          }
        }

        command.touchInfo.inputDirection = inputDirection;
        command.touchInfo.autoDirectionBias =
            GetConfiguration()->GetReal("gameplay_shot_autodirection", _default_Shot_AutoDirection);
        if (GetHIDevice()->GetDeviceType() == e_HIDeviceType_Keyboard)
          command.touchInfo.autoDirectionBias = 1.0f;
        if (mobileAction) {
          command.touchInfo.inputDirection = mobileActionStick.GetLength()>.05f?mobileActionStick:Vector3(0);
          command.touchInfo.autoDirectionBias = 1.f;
        }
        command.touchInfo.desiredDirection = AI_GetShotDirection(
            CastPlayer(), command.touchInfo.inputDirection, command.touchInfo.autoDirectionBias,
            mobileActionSeed);
        command.touchInfo.desiredPower = clamp(pow(gaugeFactor, 0.6f), 0.01f, 1.0f);
        if (mobileAction) command.touchInfo.desiredPower = ufg::MobileShotPower(gaugeFactor);
        // 2027.56 the shot button pulled left or right: a cannon.
        if (mobileAction && (mobileActionFlags & ufg::MobilePowerShotFlag)) {
          command.modifier = e_PlayerCommandModifier_PowerShot;
          command.touchInfo.desiredPower = ufg::CannonPower(mobileActionCharge);
        }

        commandQueue.push_back(command);
      }
    }

  } else if (actionMode == 1) {
    if (hid->GetButton(actionButton)) {
      if (actionButton == e_ButtonFunction_TeamPressure) {
        team->GetController()->ApplyTeamPressure();
      }

      if (actionButton == e_ButtonFunction_KeeperRush) {
        team->GetController()->ApplyKeeperRush();
      }

    } else {
      // action button released!
      actionMode = 0;
    }
  }

  // 2027.26: a keeper's throw from the hands never goes back toward his own goal.
  if (match->GetBallRetainer() == player && CastPlayer()->GetFormationEntry().role == e_PlayerRole_GK) {
    for (auto& command : commandQueue) {
      const auto type = command.desiredFunctionType;
      if (type != e_FunctionType_ShortPass && type != e_FunctionType_LongPass &&
          type != e_FunctionType_HighPass)
        continue;
      Vector3& direction = command.touchInfo.desiredDirection;
      float dirX = direction.coords[0];
      ufg::KeeperThrowAwayFromOwnGoal(dirX, pitchHalfW * team->GetSide());
      direction.coords[0] = dirX;
    }
  }

  // set piece?
  if(hid->GetDeviceType()==e_HIDeviceType_Touch&&!match->IsInSetPiece()){
    for(auto& command:commandQueue){
      const auto type=command.desiredFunctionType;
      const bool pass=type==e_FunctionType_ShortPass||type==e_FunctionType_LongPass||type==e_FunctionType_HighPass;
      if(!pass&&type!=e_FunctionType_Shot)continue;
      int modifier=mobileOneTouch.armed?e_PlayerCommandModifier_MobileOneTouch:0;
      if(pass&&(mobileActionFlags&(ufg::MobileDrivenFlag|ufg::MobileLoftFlag)))modifier|=e_PlayerCommandModifier_MobileGesturePass;
      _StampMobileKick(command,modifier);
    }
  }

  _UpdateSetPieceAim();
#ifdef __ANDROID__
  // 2027.47 swipe shot (penalty / free kick): keep asking for the kick until the taker's kick
  // animation runs; the touch frame applies the swiped flight (humanoid.cpp).
  // 2027.48: with the kick goes a run-up to the ball (the CPU takers do the same): the taker
  // stands a few steps back, and a shot alone, with the ball out of reach, never started a kick
  // clip - the 1.6 s fallback then launched the ball while the taker barely moved. The fallback
  // stays for a blocked taker, after 3 s.
  if (swipeShotQueued) {
    const e_SetPiece type = team->GetController()->GetSetPieceType();
    const bool stillTaker = match->IsInSetPiece() && team->GetController()->GetPieceTaker() == player &&
                            (type == e_SetPiece_Penalty || type == e_SetPiece_FreeKick);
    const float goalX = pitchHalfW * -team->GetSide();
    const Vector3 ball = match->GetBall()->Predict(0);
    if (!stillTaker || CastPlayer()->TouchAnim()) {
      if (!stillTaker || !CastPlayer()->TouchPending())
        swipeShotQueued = false;
    } else if (match->GetActualTime_ms() - swipeShotTime > 3000) {
      const auto shot = ufg::training::SwipeShotVelocity(
          ball.coords[0], ball.coords[1], ball.coords[2], goalX, type == e_SetPiece_Penalty,
          swipeAimX, swipeAimY, swipeCurve, swipePower, goalHalfWidth, goalHeight);
      match->GetBall()->Touch(Vector3(shot.vx, shot.vy, shot.vz));
      match->GetBall()->SetRotation(Vector3(0.f, 0.f, shot.spin), 1.f);
      swipeShotQueued = false;
    }
    if (swipeShotQueued && stillTaker) {
      const auto shot = ufg::training::SwipeShotVelocity(
          ball.coords[0], ball.coords[1], ball.coords[2], goalX, type == e_SetPiece_Penalty,
          swipeAimX, swipeAimY, swipeCurve, swipePower, goalHalfWidth, goalHeight);
      const Vector3 direction =
          Vector3(shot.vx, shot.vy, 0).GetNormalized(Vector3(-team->GetSide(), 0, 0));
      PlayerCommand command;
      command.desiredFunctionType = e_FunctionType_Shot;
      command.useDesiredMovement = false;
      command.useDesiredLookAt = false;
      command.touchInfo.inputDirection = direction;
      command.touchInfo.desiredDirection = direction;
      command.touchInfo.autoDirectionBias = 0.f;
      command.touchInfo.desiredPower = std::clamp(0.45f + swipePower * 0.55f, 0.f, 1.f);
      command.touchInfo.mobileInputFlags = ufg::MobileSwipeShotFlag;
      command.touchInfo.mobileInputVector = Vector3(swipeAimX, swipeAimY, swipeCurve);
      command.touchInfo.mobileInputCharge = swipePower;
      command.touchInfo.mobileKickSpeed = type == e_SetPiece_Penalty ? 1.f : 0.f;
      command.touchInfo.mobileTarget = Vector3(goalX, shot.targetY, shot.targetZ);
      command.touchInfo.mobileTargetValid = true;
      commandQueue.push_back(command);
      // Run-up: jog to the ball; the shot starts as soon as the kick clip reaches the ball.
      PlayerCommand runUp;
      runUp.desiredFunctionType = e_FunctionType_Movement;
      runUp.useDesiredMovement = true;
      runUp.useDesiredLookAt = true;
      AI_GetBallControlMovement(_mentalImage, CastPlayer(), direction, walkVelocity,
                                runUp.desiredDirection, runUp.desiredVelocityFloat,
                                runUp.desiredLookAt);
      commandQueue.push_back(runUp);
      return;
    }
  }
#endif
  // set piece?
  if ((match->IsInSetPiece() && team->GetController()->GetPieceTaker() == player &&
       (actionMode != 2 || (actionMode == 2 && hid->GetButton(actionButton)) ||
        match->GetBallRetainer() == player)) ||
      (match->IsInSetPiece() && team->GetController()->GetPieceTaker() != player &&
       match->GetBallRetainer() == 0)) {
    _SetPieceCommand(commandQueue);
    // if (team->GetController()->GetPieceTaker() == player) printf("waiting to take set piece!\n");
    // if (team->GetController()->GetPieceTaker() != player) printf("waiting for teammate to take
    // set piece!\n");
    return;
  }

  // delay direction input until we have chosen a steady direction.
  // this is because humans can only move an analog stick so fast, and we don't want requeues to
  // happen mid-analogstick-movement.
  Vector3 inputDirectionSaveNonsteady = inputDirection;
  // SetGreenDebugPilon(player->GetPosition() + inputDirection * (inputVelocityFloat * 0.5f +
  // 0.5f));
  if(hid->GetDeviceType()!=e_HIDeviceType_Touch)inputDirection = steadyDirection;
  // SetBlueDebugPilon(player->GetPosition() + inputDirection * (inputVelocityFloat * 0.5f + 0.6f));

  if (match->IsInPlay() && !match->IsInSetPiece() && !IsSuperCancelling()) {
    bool idleTurnToOpponentGoal = false;
    const bool knockOn = sprintTap.Consume();
    if (hid->GetButton(e_ButtonFunction_Dribble))
      idleTurnToOpponentGoal = true;

    // special adapted input for ballcontrol and trap, when we have shoot/pass buffers
    Vector3 inputDirectionSave2 = inputDirection;
    float inputVelocitySave2 = inputVelocityFloat;
    if (actionMode == 2) {
      float dot = CastPlayer()->GetDirectionVec().GetDotProduct(inputDirection) * 0.5f +
                  0.5f;  // todo: test
      if (CastPlayer()->GetEnumVelocity() != e_Velocity_Idle) {
        inputDirection =
            (CastPlayer()->GetDirectionVec() * 1.0f + inputDirection * 0.0f)
                .GetNormalized(inputDirection);  // want inputdirection to be biggest, so we won't
                                                 // stubbornly fail to do 180s
      }
      dot = pow(dot, 1.5f);  // prefer braking, even on slight angles
      dot = dot * 0.8f + 0.2f;
      dot *= 0.9f;  // else, <=walk-anims may never work (backheels and such)
      inputVelocityFloat = CastPlayer()->GetFloatVelocity() * dot;
    }

    // 2026.21.10 feint: on the Special rising edge (sideways swipe on Sprint) the carrier
    // cuts the ball ~75 deg to one side for 0.32 s - towards the stick, or away from the
    // nearest opponent when the stick is neutral.
    {
      const unsigned long now = match->GetActualTime_ms();
      const bool carrying = CastPlayer()->HasPossession() && match->GetDesignatedPossessionPlayer() == player;
      if (carrying && hid->GetButton(e_ButtonFunction_Special) &&
          !hid->GetPreviousButtonState(e_ButtonFunction_Special)) {
        const Vector3 facing = CastPlayer()->GetDirectionVec().Get2D().GetNormalized(Vector3(-team->GetSide(), 0, 0));
        const Vector3 left(-facing.coords[1], facing.coords[0], 0);
        float side = 0;
        const Vector3 stick = hid->GetDirection().Get2D();
        if (stick.GetLength() > .3f)
          side = stick.GetDotProduct(left) >= 0 ? 1.f : -1.f;
        else {
          float nearest = 1e9f;
          for (const auto& opponent : match->GetTeam(1 - team->GetID())->GetAllPlayers()) {
            if (!opponent->IsActive())
              continue;
            const Vector3 delta = (opponent->GetPosition() - player->GetPosition()).Get2D();
            if (delta.GetLength() < nearest) {
              nearest = delta.GetLength();
              side = delta.GetDotProduct(left) >= 0 ? -1.f : 1.f;
            }
          }
          if (side == 0)
            side = 1;
        }
        feintDirection = facing.GetRotated2D(side * 1.31f);
        feintUntil = now + 320;
      }
      if (carrying && now < feintUntil) {
        inputDirection = feintDirection;
        inputVelocityFloat = std::max(inputVelocityFloat, dribbleVelocity + .6f);
      }
    }

    // ball control?
    bool keepCurrentBodyDirection = false;
    // sidestep dribble disabled for now, too quirky: if (hid->GetButton(e_ButtonFunction_Dribble))
    // keepCurrentBodyDirection = true;
    // Keep native reception fallbacks after the buffered pass/shot. 2027.60: not at a ball that lies
    // at an opponent's feet, he runs where the stick says until he is told to tackle.
    const bool atFeet = AI_BallAtOpponentsFeet(match, team->GetID()) != nullptr;
    if (!atFeet) {
      _BallControlCommand(commandQueue, idleTurnToOpponentGoal, knockOn,
                          hid->GetDeviceType() != e_HIDeviceType_Touch,
                          keepCurrentBodyDirection);

      // trap?
      _TrapCommand(commandQueue, idleTurnToOpponentGoal, knockOn);
    }

    // reload original input
    if (actionMode == 2) {
      inputDirection = inputDirectionSave2;
      inputVelocityFloat = inputVelocitySave2;
    }

    // interfere? 2027.60: the tackle belongs to the player. A tap of Press goes for the ball at the
    // opponent's feet; without it only a loose ball is played (a held Press more eagerly, unless
    // the stick leads away from it).
    const Vector3 pressToBall = match->GetBall()->Predict(60).Get2D() - player->GetPosition().Get2D();
    const bool pressHeld = hid->GetButton(e_ButtonFunction_Pressure);
    if (tackleOpen) {
      const Vector3 savedDirection = inputDirection;
      const float savedVelocity = inputVelocityFloat;
      inputDirection = pressToBall.GetNormalized(player->GetDirectionVec());
      inputVelocityFloat = clamp(savedVelocity, walkVelocity, CastPlayer()->GetMaxVelocity());
      _InterfereCommand(commandQueue, true);
      // The clips of the stab only reach a ball ahead of him; to the side and close to his feet he
      // uses the inside of the foot (the clips of the first touch).
      for (e_FunctionType type : {e_FunctionType_Trap, e_FunctionType_BallControl}) {
        PlayerCommand command;
        command.desiredFunctionType = type;
        command.useDesiredMovement = true;
        command.desiredDirection = inputDirection;
        command.desiredVelocityFloat = std::min(inputVelocityFloat, dribbleVelocity);
        if (match->GetBallRetainer() == nullptr)
          commandQueue.push_back(command);
      }
      inputDirection = savedDirection;
      inputVelocityFloat = savedVelocity;
    } else if (!containmentTarget && !atFeet &&
               (!pressHeld || ufg::PressMayTackle(hid->GetDirection(), pressToBall)))
      _InterfereCommand(commandQueue, pressHeld);
  }

  // movement
  bool forceMagnet = false;
  bool extraHaste = false;
  if (!IsSuperCancelling()) {
    if (actionMode != 2 && hid->GetButton(e_ButtonFunction_Pressure)) {
      forceMagnet = extraHaste = !AI_BallAtOpponentsFeet(match, team->GetID());
      // 2027.6: holding Press sends only the selected player. A second (AI) team-mate joins
      // only while the Press button is dragged up (team pressure, as in eFootball), shown by
      // the helper ring. Before, every press of more than 0.35 s brought two players.
      const unsigned long now = match->GetActualTime_ms();
      const Player* carrier = match->GetDesignatedPossessionPlayer();
      if (carrier && carrier->GetTeamID() != team->GetID() && match->IsInPlay() &&
          !match->IsInSetPiece() && hid->GetButton(e_ButtonFunction_TeamPressure) &&
          now >= mobilePressHelperNext) {
        team->GetController()->ApplyTeamPressure();
        mobilePressHelperNext = now + 250;
      }
    }
    if (actionMode == 2) {
      forceMagnet = true;
      extraHaste = true;
    }
  }
  // 2027.53 press: ufg::ResolveMobilePressMovement decides the run - the stick first, and the
  // opponent it points at. Within a stride of the carrier the ball itself is played (below).
  bool pressRun = false;
  ufg::MobilePressMove press;
  Vector3 pressLookAt;
  if (!containmentTarget && actionMode != 2 &&
      (tackleOpen || hid->GetButton(e_ButtonFunction_Pressure)) && match->IsInPlay() && !match->IsInSetPiece()) {
    Player* carrier = match->GetDesignatedPossessionPlayer();
    if (carrier && carrier->GetTeamID() != team->GetID() &&
        (carrier->HasPossession() || AI_BallAtOpponentsFeet(match, team->GetID()))) {
      const Vector3 ownGoal(pitchHalfW * team->GetSide(), 0, 0);
      const float gap = (carrier->GetPosition() - player->GetPosition()).Get2D().GetLength();
      const auto& picture = team->GetController()->GetPressPicture();
      if (tackleOpen) {
        // The step into the tackle: to where the ball will be when he gets there.
        const Vector3 self = player->GetPosition().Get2D(), run = player->GetMovement().Get2D();
        Vector3 way = match->GetBall()->Predict(40).Get2D() - self;
        for (int ms = 80; ms <= 480; ms += 80) {
          way = match->GetBall()->Predict(ms).Get2D() - self;
          if (ufg::RunnerTime(self, run, CastPlayer()->GetMaxVelocity(), self + way, 0.f) <= (ms + 60) * .001f)
            break;
        }
        press.direction = way.GetNormalized(player->GetDirectionVec());
        press.velocity = CastPlayer()->GetMaxVelocity();
        press.magnet = 1.f;
        pressLookAt = match->GetBall()->Predict(40).Get2D();
      } else if (assisted) {
        // Near him: the stick with the soft assist.
        press.direction = assistDirection;
        press.velocity = assistVelocity;
        pressLookAt = carrier->GetPosition();
      } else if (gap < 4.f && hid->GetDirection().Get2D().GetLength() <= ufg::kPressStickDeadzone) {
        // The thumb rests: he stands him up a step away, between him and the goal.
        const Vector3 way = (ownGoal - carrier->GetPosition()).Get2D().GetNormalized(Vector3(0));
        const ufg::PressMove move = ufg::MoveToSpot(
            player->GetPosition(), carrier->GetPosition().Get2D() + way * 1.15f, carrier->GetMovement(),
            player->GetDirectionVec(), CastPlayer()->GetMaxVelocity());
        press.direction = move.direction;
        press.velocity = move.velocity;
        press.magnet = 1.f;
        pressLookAt = carrier->GetPosition();
      } else {
        std::array<ufg::MobilePressOpponent, 11> opponents;
        std::size_t count = 0;
        for (int i = 0; i < picture.theirs.count; i++) {
          const ufg::PressMan& man = picture.theirs.man[i];
          opponents[count++] = {man.position, man.velocity, man.id == carrier->GetID()};
        }
        press = ufg::ResolveMobilePressMovement(
            player->GetPosition(), player->GetDirectionVec(), hid->GetDirection(),
            hid->GetButton(e_ButtonFunction_Sprint), ownGoal, opponents.data(), count, walkVelocity,
            CastPlayer()->GetMaxVelocity());
        // He watches the man he runs at; a run of his own is watched along the way.
        pressLookAt = press.target >= 0 ? opponents[press.target].position
                                        : player->GetPosition() + press.direction * 10.f;
      }
      // After a tackle that found no ball he has to find his balance first.
      if (match->GetActualTime_ms() < tackleMissedUntil)
        press.velocity = std::min(press.velocity, CastPlayer()->GetMaxVelocity() * .55f);
      pressRun = true;
    }
  }
  if(containmentTarget)_MobileContainmentCommand(commandQueue,containmentTarget);
  else if (pressRun) {
    mobileContainmentCarrier=-1;
    PlayerCommand command;
    command.desiredFunctionType = e_FunctionType_Movement;
    command.useDesiredMovement = true;
    command.desiredDirection = press.direction;
    command.desiredVelocityFloat = press.velocity;
    // Strict only on a committed run at an opponent, never against the stick.
    command.strictMovement =
        press.magnet > .5f ? e_StrictMovement_True : e_StrictMovement_Dynamic;
    command.useDesiredLookAt = true;
    command.desiredLookAt = pressLookAt;
    commandQueue.push_back(command);
  }
  else {
    mobileContainmentCarrier=-1;
    if (assisted && actionMode != 2) {
      inputDirection = assistDirection;
      inputVelocityFloat = assistVelocity;
    }
    if (match->GetActualTime_ms() < tackleMissedUntil)
      inputVelocityFloat = std::min(inputVelocityFloat, CastPlayer()->GetMaxVelocity() * .55f);
    _MovementCommand(commandQueue, forceMagnet, extraHaste);
  }

  if (commandQueue.size() > 0) {
    PlayerCommand& command = commandQueue.at(commandQueue.size() - 1);
    assert(command.desiredFunctionType ==
           e_FunctionType_Movement);  // make sure this is the movement command (is probably
                                      // guaranteed, check out _MovementCommand)

    // Classic PES 5/6 Super Cancel: direct unassisted manual movement vector
    if (IsSuperCancelling()) {
      command.desiredDirection = inputDirection;
      command.desiredVelocityFloat = inputVelocityFloat;
      command.strictMovement = e_StrictMovement_True;
    }
  }

  // reload original input
  inputDirection = inputDirectionSaveNonsteady;
}

void HumanController::Process() {
  // just doesn't work so well (fixes the 'humans can't change stick pos instantly' problem, but
  // introduces too much lag). maybe revisit/update later
  bool enableSteadyDirectionSystem = false;

  PlayerController::Process();

  Vector3 currentDirection;
  float dud;
  _GetHidInput(currentDirection, dud);
  radian angle = fabs(currentDirection.GetAngle2D(previousDirection));
  previousDirection = currentDirection;

  // only set steadydirection if angle is small (= human probably reaching his intended direction)
  // or very large (= maybe the stick has been in deadzone space; humans can't move this fast)
  if (enableSteadyDirectionSystem) {
    if (angle < 0.01f * pi || angle > 0.65f * pi ||
        (match->GetActualTime_ms() - lastSteadyDirectionSnapshotTime_ms) > 100) {
      steadyDirection = currentDirection;
      lastSteadyDirectionSnapshotTime_ms = match->GetActualTime_ms();
    }
  } else {
    steadyDirection = currentDirection;
    lastSteadyDirectionSnapshotTime_ms = match->GetActualTime_ms();
  }

  _CalculateSituation();
#if defined(__ANDROID__) && !defined(__aarch64__)
  if (hid->GetDeviceType() == e_HIDeviceType_Touch) {
    static ufg::ControlProbe probe;
    probe.Tick(match, CastPlayer(), hid);
  }
#endif

  matchTimeForCut=match->GetActualTime_ms();
  const bool touch=hid->GetDeviceType()==e_HIDeviceType_Touch;
  Player* incoming=touch?team->GetMobileIncomingPlayer():nullptr;
  const bool ownContact=touch&&match->GetLastTouchPlayer()==player&&
      (match->GetBall()->Predict(0)-player->GetPosition()).Get2D().GetLength()<3.5f&&
      (CastPlayer()->HasPossession()||match->GetDesignatedPossessionPlayer()==player||AI_HasRecentRecoveryContact(CastPlayer()));
  if(mobileOneTouch.armed&&!mobileOneTouch.Valid(player->GetID(),team->GetMobilePassStamp(),
      matchTimeForCut,incoming==player,ownContact)){
    mobileOneTouch.Clear();actionMode=0;gauge_ms=0;actionBufferTime_ms=0; mobilePassTarget = nullptr;
  }
  const Vector3 movement=player->GetMovement().Get2D();
  if(touch){
    const Vector3 stick=hid->GetDirection().Get2D();
    const bool steering=match->IsInPlay()&&!match->IsInSetPiece()&&stick.GetLength()>.05f;
    if(!mobileSteeringReady||!steering){mobileSteering=player->GetDirectionVec();mobileSteeringReady=steering;}
    if(steering)mobileSteering=stick.GetNormalized(player->GetDirectionVec());
    mobileSteeringTime=matchTimeForCut;
  }
  const float cutDot=hid->GetDirection().Get2D().GetNormalized(player->GetDirectionVec()).GetDotProduct(
      movement.GetNormalized(player->GetDirectionVec()));
  mobileSprintCut.Update(matchTimeForCut,touch&&hid->GetButton(e_ButtonFunction_Sprint),
      match->IsInPlay()&&!match->IsInSetPiece()&&CastPlayer()->HasPossession()&&hid->GetDirection().GetLength()>.15f,cutDot);
  _UpdateMobileDefence(_MobileContainmentTarget());
  _UpdateTackle();
  _UpdateSlide();
  _UpdateSoftAssist();

  const PlayerSwitchMode switchMode = ReadConfiguredPlayerSwitchMode(*GetConfiguration());
  const bool fullyManualSwitching = switchMode == PlayerSwitchMode::FullyManual;
  const bool passCallPressed =
      !touch&&ShouldCallForPass(switchMode, match->IsInPlay(), match->IsInSetPiece(),
                        CastPlayer() == match->GetDesignatedPossessionPlayer(),
                        team->HasPossession(), hid->GetButton(e_ButtonFunction_ShortPass),
                        hid->GetPreviousButtonState(e_ButtonFunction_ShortPass));
  if (passCallPressed && !IsSuperCancelling())
    team->GetController()->RequestPass(CastPlayer());
  // UFG 2027 footballer career: without the ball, tapping Pass calls for it from the team-mate
  // who has it (he plays it on his next touch if the pass is on).
  const bool careerCall=touch&&team->GetLockedPlayerID()==player->GetID()&&match->IsInPlay()&&
      !match->IsInSetPiece()&&team->HasPossession()&&CastPlayer()!=match->GetDesignatedPossessionPlayer()&&
      hid->GetButton(e_ButtonFunction_ShortPass)&&!hid->GetPreviousButtonState(e_ButtonFunction_ShortPass);
  if(careerCall)team->GetController()->RequestPass(CastPlayer());

  // action?

  if (actionMode == 0 && !passCallPressed && !IsSuperCancelling() &&
      (!match->IsInSetPiece() || team->GetController()->GetPieceTaker() == player)) {
    // todo: clean this up

    // what is the context: do we want defend buttons or pass/shot buttons?
    float possessionContext = possessionAmount - 1.0f;
    if (match->GetDesignatedPossessionPlayer() == player) {
      possessionContext = 1.0f;  // new (keeper was allowed doing slidings before free kick
                                 // sometimes lol, sign something was wrong)
    } else {
      // in situations where we aren't the designated player, we sometimes still want to do ball
      // stuff, because we could try to extend our leg to pass, for example
      if (hid->GetButton(e_ButtonFunction_ShortPass))
        possessionContext += 0.15f;  // todo: bug: the logic of these weighings are based on the
                                     // default 'pes' button settings.. need to take into account
                                     // the defensive function of the buttons as well
      if (hid->GetButton(e_ButtonFunction_LongPass))
        possessionContext += 0.15f;
      if (hid->GetButton(e_ButtonFunction_Shot))
        possessionContext += 0.15f;

      if (hid->GetButton(e_ButtonFunction_Pressure))
        possessionContext -= 0.15f;
      if (hid->GetButton(e_ButtonFunction_Sliding))
        possessionContext -= 0.15f;
      if (hid->GetButton(e_ButtonFunction_TeamPressure))
        possessionContext -= 0.15f;

      if (match->GetBall()->Predict(0).coords[2] > 1.5f)
        possessionContext += 0.2f;
    }

    if(incoming==player||ownContact)possessionContext=1.f;
    if (possessionContext < 0.0f) {
      bool allowPressure = true;
      bool allowSliding = true;
      bool allowTeamPressure = true;
      bool allowKeeperRush = true;

      if (match->IsInSetPiece()) {
        allowPressure = false;
        allowSliding = false;
        allowTeamPressure = false;
        allowKeeperRush = false;
      }

      if (hid->GetButton(e_ButtonFunction_Pressure) &&
          !hid->GetPreviousButtonState(e_ButtonFunction_Pressure) && allowPressure) {
        actionMode = 1;
        actionButton = e_ButtonFunction_Pressure;
      }

      if (hid->GetButton(e_ButtonFunction_Sliding) &&
          !hid->GetPreviousButtonState(e_ButtonFunction_Sliding) &&
          allowSliding && !touch) {  // we don't want high passes to turn into slidings
        slideWanted = true;  // 2027.60: a tap is enough (_UpdateSlide)
        slideTap = match->GetActualTime_ms();
      }

      if (hid->GetButton(e_ButtonFunction_TeamPressure) &&
          !hid->GetPreviousButtonState(e_ButtonFunction_TeamPressure) && allowTeamPressure) {
        actionMode = 1;
        actionButton = e_ButtonFunction_TeamPressure;
      }

      if (hid->GetButton(e_ButtonFunction_KeeperRush) &&
          !hid->GetPreviousButtonState(e_ButtonFunction_KeeperRush) && allowKeeperRush) {
        actionMode = 1;
        actionButton = e_ButtonFunction_KeeperRush;
      }

    } else {
      bool allowShortPass = true;
      bool allowLongPass = true;
      bool allowHighPass = true;
      bool allowShot = true;

      if (team->GetController()->GetPieceTaker() == player &&
          team->GetController()->GetSetPieceType() == e_SetPiece_ThrowIn) {
        allowHighPass = false;
        allowShot = false;
      }

      if (hid->GetButton(e_ButtonFunction_ShortPass) &&
          !hid->GetPreviousButtonState(e_ButtonFunction_ShortPass) && allowShortPass) {
        actionMode = 2;
        actionButton = e_ButtonFunction_ShortPass;
      }

      if (hid->GetButton(e_ButtonFunction_LongPass) &&
          !hid->GetPreviousButtonState(e_ButtonFunction_LongPass) && allowLongPass) {
        actionMode = 2;
        actionButton = e_ButtonFunction_LongPass;
      }

      if (hid->GetButton(e_ButtonFunction_HighPass) &&
          !hid->GetPreviousButtonState(e_ButtonFunction_HighPass) && allowHighPass) {
        actionMode = 2;
        actionButton = e_ButtonFunction_HighPass;
      }

      if (hid->GetButton(e_ButtonFunction_Shot) &&
          !hid->GetPreviousButtonState(e_ButtonFunction_Shot) && allowShot) {
        actionMode = 2;
        actionButton = e_ButtonFunction_Shot;
      }
    }
  }

  if (actionMode == 2) {
    if (gauge_ms == 0 && hid->GetDeviceType() == e_HIDeviceType_Touch) {
#ifdef __ANDROID__
      mobileActionCharge = static_cast<TouchGamepad*>(hid)->GetActionCharge();
      mobileActionFlags = static_cast<TouchGamepad*>(hid)->GetActionFlags();
#endif
      mobileChip = hid->GetButton(e_ButtonFunction_Switch);
      mobileFinesse = hid->GetButton(e_ButtonFunction_Dribble);
      float velocity;
      _GetHidInput(mobileActionDirection, velocity);
      mobileActionStick=hid->GetDirection().Get2D();
      mobileActionBody=player->GetBodyDirectionVec();
      mobileActionSpeed=player->GetMovement().Get2D().GetLength();
      mobileActionSeed=unsigned(match->GetActualTime_ms())^(unsigned(player->GetID()+1)*0x9e3779b9u);
      mobilePassTarget = nullptr;
      mobileActionTouchBaseline=CastPlayer()->GetLastTouchTime_ms();
      const float distance=(match->GetBall()->Predict(0)-player->GetPosition()).GetLength();
      mobileOneTouch.Arm(player->GetID(),team->GetMobilePassStamp(),matchTimeForCut,distance,incoming==player);
    }
    if (hid->GetButton(actionButton)) {
      gauge_ms += 10;
      gauge_ms = clamp(gauge_ms, 10, 1000);
      actionBufferTime_ms = 0;
    } else {
      // button released, stay in this actionMode until actionBufferTime_ms becomes too big
      actionBufferTime_ms += 10;
    }
  }

  // UFG_ROOM_SPRINT_GESTURE_BEGIN: three quick taps while pushing forward; ordinary acceleration stays close.
  const Vector3 knockStick=hid->GetDirection().Get2D();
  const bool knockForward=knockStick.GetLength()>=.65f&&
      knockStick.GetNormalized(player->GetDirectionVec()).GetDotProduct(player->GetDirectionVec())>=.65f;
  sprintTap.Update(match->GetActualTime_ms(),
                   hid->GetButton(e_ButtonFunction_Sprint) &&
                       !hid->GetPreviousButtonState(e_ButtonFunction_Sprint),
                   match->IsInPlay() && !match->IsInSetPiece() && !IsSuperCancelling() &&
                     (!touch||(CastPlayer()->HasPossession()&&knockForward&&match->GetBall()->Predict(0).coords[2]<=.5f)),
                   touch?3:2);
  // UFG_ROOM_SPRINT_GESTURE_END
  if (!fullyManualSwitching && !IsSuperCancelling() &&
      hid->GetButton(e_ButtonFunction_Switch) &&
      !hid->GetPreviousButtonState(e_ButtonFunction_Switch) && actionMode == 0 && hasPossession)
    team->GetController()->ApplyAttackingRun();
}

bool HumanController::IsSuperCancelling() const {
  if(_MobileContainmentTarget())return false;
  if(hid&&player&&team&&hid->GetDeviceType()==e_HIDeviceType_Touch&&hid->GetButton(e_ButtonFunction_Pressure)&&
      match->IsInPlay()&&!match->IsInSetPiece()){
    const Player* carrier=match->GetDesignatedPossessionPlayer();
    if(carrier&&carrier->GetTeamID()!=team->GetID())return false;
  }
  return hid && hid->GetButton(e_ButtonFunction_Sprint) && hid->GetButton(e_ButtonFunction_Dribble);
}


float HumanController::GetGaugeFactor() const {
  if (actionMode != 2)
    return 0.0f;
  int baseTime_ms = 60;
  float factor = (gauge_ms - baseTime_ms) * (1.0f / float(1000 - baseTime_ms));
  return clamp(factor, 0.0f, 1.0f);
}

Vector3 HumanController::GetDirection() {
  Vector3 direction = CastPlayer()->GetDirectionVec();
  return hid->GetDirection().GetNormalized(direction);
}

float HumanController::GetFloatVelocity() {
  Vector3 rawInputDirection;
  float rawInputVelocityFloat = 0;
  _GetHidInput(rawInputDirection, rawInputVelocityFloat);
  return rawInputVelocityFloat;
}

int HumanController::GetReactionTime_ms() {
  if(hid&&hid->GetDeviceType()==e_HIDeviceType_Touch)return 0;
  return IController::GetReactionTime_ms();  // already have human reaction time to contend with
}

void HumanController::Reset() {
  actionMode = 0;
  gauge_ms = 0;
  actionButton = e_ButtonFunction_ShortPass;
  actionBufferTime_ms = 0;
  mobilePassTarget = nullptr;
  mobileActionCharge = 0.0f;
  mobileActionFlags=0;
  mobileContainmentCarrier=-1;
  mobileDefenceTime=matchTimeForCut=0;
  mobileOneTouch.Clear();mobileSprintCut.Reset();
  mobileSteeringReady=false;mobileSteeringTime=mobileActionTouchBaseline=0;

  sprintTap.Reset();

  lastSwitchTime_ms = -10000;
  lastSwitchTimeDuration_ms = 300;

  lastSteadyDirectionSnapshotTime_ms = 0;
  steadyDirection = Vector3(0, -1, 0);
  previousDirection = Vector3(0, -1, 0);

  fadingTeamPossessionAmount = 1.0;
}

void HumanController::_GetHidInput(Vector3& rawInputDirection, float& rawInputVelocityFloat) {
  rawInputDirection = hid->GetDirection();
  float stickLen = rawInputDirection.GetLength();

  const float deadzone=hid->GetDeviceType()==e_HIDeviceType_Touch?.05f:analogStickDeadzone;
  if(hid->GetDeviceType()==e_HIDeviceType_Touch&&AI_IsActivePressure(CastPlayer())){
    rawInputDirection=stickLen>deadzone?rawInputDirection.GetNormalized(CastPlayer()->GetDirectionVec()):
        (match->GetBall()->Predict(60).Get2D()-player->GetPosition().Get2D()).GetNormalized(CastPlayer()->GetDirectionVec());
    // 2027.53: the length of the stick counts while pressing too (it was always a full sprint).
    rawInputVelocityFloat=stickLen>deadzone?
        ufg::PressStickVelocity(stickLen,hid->GetButton(e_ButtonFunction_Sprint),walkVelocity,CastPlayer()->GetMaxVelocity()):
        CastPlayer()->GetMaxVelocity();
    return;
  }
  if (stickLen <= deadzone) {
    rawInputDirection = CastPlayer()->GetDirectionVec();
    rawInputVelocityFloat = idleVelocity;
  } else {
    float sprintSpeed = ReadConfiguredHumanSpeed(*GetConfiguration(), HumanSpeedType::Sprint);
    float runSpeed = ReadConfiguredHumanSpeed(*GetConfiguration(), HumanSpeedType::Run);
    float slowDribbleSpeed =
        ReadConfiguredHumanSpeed(*GetConfiguration(), HumanSpeedType::SlowDribble);

    if (hid->GetButton(e_ButtonFunction_Sprint)) {
      rawInputVelocityFloat = sprintSpeed;
    } else if (hid->GetButton(e_ButtonFunction_Dribble)) {
      rawInputVelocityFloat = slowDribbleSpeed;
    } else if (!UsesFullyManualPlayerSwitching(*GetConfiguration()) &&
               hid->GetButton(e_ButtonFunction_Switch) &&
               match->GetDesignatedPossessionPlayer() == CastPlayer()) {
      rawInputVelocityFloat = idleVelocity;
    } else {
      // Analog stick modulation: gentle stick displacement enables fine close control
      const float fullRunThreshold = hid->GetDeviceType() == e_HIDeviceType_Touch ? 0.50f : 0.75f;
      const float analogRange = fullRunThreshold - deadzone;
      if (analogRange > 0.001f && stickLen < fullRunThreshold) {
        float safeDivisor = analogRange > 0.001f ? analogRange : 1.0f;
        float analogRatio = clamp((stickLen - deadzone) / safeDivisor, 0.0f, 1.0f);
        rawInputVelocityFloat = slowDribbleSpeed + analogRatio * (runSpeed - slowDribbleSpeed);
      } else {
        rawInputVelocityFloat = runSpeed;
      }
    }
    assert(rawInputDirection.GetLength() > 0.001f);
    rawInputDirection.Normalize();  // hid should do this, but still
  }

  if (hid->GetDeviceType() != e_HIDeviceType_Touch && !IsSuperCancelling() && GetLastSwitchBias() > 0.0f) {
    float switchInfluence = 0.5f;
    float switchBias = pow(GetLastSwitchBias(), 0.7f);
    Vector3 currentMovement = player->GetDirectionVec() * player->GetFloatVelocity();
    Vector3 manualMovement = rawInputDirection * rawInputVelocityFloat;
    Vector3 resultMovement = currentMovement * switchBias * switchInfluence +
                             manualMovement * (1.0f - switchBias * switchInfluence);
    rawInputDirection = resultMovement.GetNormalized(rawInputDirection);
    rawInputVelocityFloat = resultMovement.GetLength();
  }

  // 2027.26: a keeper holding the ball (handed to the human by Team::UpdateSwitch) settles after
  // the catch, walks, and cannot carry the ball back over his own goal line (keeperthrow.hpp).
  if (match->GetBallRetainer() == player && CastPlayer()->GetFormationEntry().role == e_PlayerRole_GK) {
    float dirX = rawInputDirection.coords[0], dirY = rawInputDirection.coords[1];
    ufg::KeeperHoldingInput(dirX, dirY, rawInputVelocityFloat, player->GetPosition().coords[0],
                            pitchHalfW * team->GetSide(), CastPlayer()->GetPossessionDuration_ms(),
                            walkVelocity);
    if (rawInputVelocityFloat <= 0.0f) {
      rawInputVelocityFloat = idleVelocity;
    } else {
      rawInputDirection = Vector3(dirX, dirY, 0).GetNormalized(CastPlayer()->GetDirectionVec());
    }
  }
}

void HumanController::_UpdateSetPieceAim() {
  const bool taker = hid && hid->GetDeviceType() == e_HIDeviceType_Touch && match->IsInSetPiece() &&
                     team->GetController()->GetPieceTaker() == player;
  const e_SetPiece type = taker ? team->GetController()->GetSetPieceType() : e_SetPiece_None;
  const float goalX = pitchHalfW * -team->GetSide(), toward = goalX > 0 ? 1.f : -1.f;
  const Vector3 ball = match->GetBall()->Predict(0).Get2D();
  const bool aimed = type == e_SetPiece_Corner || type == e_SetPiece_Penalty ||
                     (type == e_SetPiece_FreeKick && std::fabs(goalX - ball.coords[0]) < 42.f &&
                      ball.coords[0] * toward > 0.f);
  const unsigned long now = match->GetActualTime_ms();
  if (!aimed) {
    if (setPieceAiming)
      ufg::setPieceAimKind.store(0);  // 2027.33: guide and corner camera off
#ifdef __ANDROID__
    ufg::training::gSwipePending.store(false, std::memory_order_relaxed);
#endif
    setPieceAiming = false;
    return;
  }
  if (!setPieceAiming) {
    setPieceAiming = true;
    setPieceAim = Vector3(goalX - toward * 11.f, 0, 0);  // penalty spot
    setPieceAimTime = now;
  }
  const float dt = std::min(.1f, (now - setPieceAimTime) * .001f);
  setPieceAimTime = now;
  const Vector3 stick = hid->GetDirection().Get2D();
  if (stick.GetLength() > .15f)
    setPieceAim += stick * (14.f * dt);
  setPieceAim.coords[0] = clamp(setPieceAim.coords[0] * toward, std::fabs(goalX) - 35.f, std::fabs(goalX) - 1.f) * toward;
  setPieceAim.coords[1] = clamp(setPieceAim.coords[1], -30.f, 30.f);
  setPieceAim.coords[2] = 0;
  // Only draw the live aim guide on corners; Penalties & Free Kicks use the clean swipe arrow.
  if (type == e_SetPiece_Corner) {
    ufg::passLineFromX.store(ball.coords[0]);
    ufg::passLineFromY.store(ball.coords[1]);
    ufg::passLineToX.store(setPieceAim.coords[0]);
    ufg::passLineToY.store(setPieceAim.coords[1]);
    ufg::passLineStart.store(ufg::crowdTimeSeconds.load());
  } else {
    ufg::passLineStart.store(-100.f);
  }
  ufg::setPieceAimKind.store(type == e_SetPiece_Corner ? 1 : 2);  // 2027.33
  ufg::setPieceAimStamp.store(ufg::crowdTimeSeconds.load());
#ifdef __ANDROID__
  // Penalties & free kicks: the ball under the taker is the camera's anchor (the close-up
  // camera read a stale pass-line point and stood far from the ball), and the swipe drawn on
  // the screen becomes a real kick: the taker runs up and strikes, the kick's touch frame
  // gives the ball the swiped flight (humanoid.cpp). Before 2027.47 the ball was launched
  // directly, nobody kicked it, the set piece never ended and the keeper / wall stood still.
  if (type == e_SetPiece_Penalty || type == e_SetPiece_FreeKick) {
    ufg::passLineFromX.store(ball.coords[0]);
    ufg::passLineFromY.store(ball.coords[1]);
    ufg::training::gAimPenalty.store(type == e_SetPiece_Penalty);
    float aimX = 0.f, aimY = 0.5f, curve = 0.f, power = 0.75f;
    if (ufg::training::ConsumeSwipeShot(aimX, aimY, curve, power) && !swipeShotQueued) {
      swipeShotQueued = true;
      swipeShotTime = now;
      swipeAimX = aimX;
      swipeAimY = aimY;
      swipeCurve = curve;
      swipePower = power;
    }
  }
#endif
}

void HumanController::_StampMobileKick(PlayerCommand& command,int modifier){
  command.modifier|=modifier;command.touchInfo.mobileInputVector=mobileActionStick;
  command.touchInfo.mobileBodyDirection=mobileActionBody;command.touchInfo.mobileKickSpeed=mobileActionSpeed;
  command.touchInfo.mobileInputCharge=mobileActionCharge;command.touchInfo.mobileKickSeed=mobileActionSeed;
  command.touchInfo.mobileInputFlags=mobileActionFlags;
}

Player* HumanController::_MobileContainmentTarget() const {
  if(!hid||hid->GetDeviceType()!=e_HIDeviceType_Touch||!player||!team||!match->IsInPlay()||match->IsInSetPiece()||match->GetPause()||actionMode==2)return nullptr;
  // Pressure uses the native intercept/magnet path, even when Match-Up is also held.
  if(!hid->GetButton(e_ButtonFunction_Dribble)||hid->GetButton(e_ButtonFunction_Pressure))return nullptr;
  Player* carrier=match->GetDesignatedPossessionPlayer();
  if(!carrier||!carrier->IsActive()||carrier->GetTeamID()==team->GetID())return nullptr;
  if(!carrier->HasPossession()&&match->GetBallRetainer()!=carrier&&
      (match->GetBall()->Predict(0).Get2D()-carrier->GetPosition().Get2D()).GetLength()>2.6f)return nullptr;
  if(match->GetBall()->Predict(0).coords[2]>2.2f)return nullptr;
  return carrier;
}

int HumanController::GetMobileDefenceMode() const{
  if(_MobileContainmentTarget())return 2;
  if(!hid||hid->GetDeviceType()!=e_HIDeviceType_Touch||!player||!team||!match->IsInPlay()||
      match->IsInSetPiece()||match->GetPause()||actionMode==2||!hid->GetButton(e_ButtonFunction_Pressure))return 0;
  Player* carrier=match->GetDesignatedPossessionPlayer();
  return carrier&&carrier->IsActive()&&carrier->GetTeamID()!=team->GetID()?1:0;
}

void HumanController::_UpdateTackle() {
  const unsigned long now = match->GetActualTime_ms();
  tackleInReach = false;
  Player* carrier = match->GetDesignatedPossessionPlayer();
  if (!match->IsInPlay() || match->IsInSetPiece() || match->GetPause() || actionMode == 2 || !carrier ||
      carrier->GetTeamID() == team->GetID()) {
    tackleOpen = false;
    return;
  }
  const ufg::PressingConfig& c = ufg::Pressing;
  const Vector3 ball = match->GetBall()->Predict(60);
  const Vector3 self = player->GetPosition().Get2D();
  const float gap = (ball.Get2D() - self).GetLength();
  const float soon = (match->GetBall()->Predict(250).Get2D() - self - player->GetMovement().Get2D() * .25f).GetLength();
  const bool mayTap = now >= tackleMissedUntil && ball.coords[2] < 1.2f && gap < c.tackleReach;
  tackleInReach = mayTap && std::min(soon, gap + .3f) < c.tackleSoon && AI_BallAtOpponentsFeet(match, team->GetID());
  if (mayTap && !tackleOpen && hid->GetButton(e_ButtonFunction_Pressure) &&
      !hid->GetPreviousButtonState(e_ButtonFunction_Pressure)) {
    tackleOpen = true;
    tackleClean = false;
    tackleTap = now;
    if (ufg::shotstats::Enabled())
      printf("[tackle] t=%lu tap, ball %.2f m\n", now, gap);
  }
  // The leg is out and has not found the ball. A clip that is still on its way to it may finish.
  const bool onItsWay = CastPlayer()->GetCurrentFunctionType() == e_FunctionType_Interfere &&
                        CastPlayer()->TouchPending() && now - tackleTap < 900;
  if (tackleOpen && now - tackleTap > (unsigned long)c.tackleWindow_ms && !onItsWay) {
    tackleOpen = false;
    // A ball that was passed on meanwhile is not a mistimed tackle.
    if (AI_BallAtOpponentsFeet(match, team->GetID()))
      tackleMissedUntil = now + (unsigned long)(c.tackleMiss_ms / CastPlayer()->GetCondition().timing);
    if (ufg::shotstats::Enabled())
      printf("[tackle] t=%lu %s, ball %.2f m\n", now, tackleMissedUntil > now ? "air" : "gone", gap);
  }
}

void HumanController::_UpdateSlide() {
  const unsigned long now = match->GetActualTime_ms();
  slideInReach = false;
  Player* carrier = match->GetDesignatedPossessionPlayer();
  const e_FunctionType doing = CastPlayer()->GetCurrentFunctionType();
  if (!match->IsInPlay() || match->IsInSetPiece() || match->GetPause() || actionMode == 2 || match->GetBallRetainer() ||
      (carrier && carrier->GetTeamID() == team->GetID() && carrier->HasPossession())) {
    slideWanted = false;
    return;
  }
  if (hid->GetDeviceType() == e_HIDeviceType_Touch && hid->GetButton(e_ButtonFunction_Sliding) &&
      !hid->GetPreviousButtonState(e_ButtonFunction_Sliding)) {
    slideWanted = true;
    slideTap = now;
  }
  if (doing == e_FunctionType_Sliding || doing == e_FunctionType_Trip) {
    slideWanted = false;
    return;
  }
  if (slideWanted && now - slideTap > (unsigned long)ufg::Slide.wait_ms)
    slideWanted = false;
  Player* rival = AI_BallAtOpponentsFeet(match, team->GetID());
  ufg::SlideInput in;
  in.man = player->GetPosition();
  in.manVelocity = player->GetMovement();
  in.facing = player->GetDirectionVec();
  in.stick = hid->GetDirection();
  in.ball = match->GetBall()->Predict(0);
  in.ballVelocity = match->GetBall()->GetMovement();
  if (rival) {
    in.carried = true;
    in.carrier = rival->GetPosition();
    in.carrierVelocity = rival->GetMovement();
  }
  const ufg::SlideRead read = ufg::ReadSlide(in);
  slideWay = read.way;
  slideInReach = read.clean && (rival || in.ballVelocity.GetLength() > 1.5f);
}

bool HumanController::PlayTackle(Player* carrier, const Vector3& position, const Vector3& movement,
                                 const Vector3& facing) {
  if (!tackleOpen)
    return false;
  const unsigned long now = match->GetActualTime_ms();
  const ufg::PressingConfig& c = ufg::Pressing;
  ufg::TackleInput in;
  in.man = position;
  in.manVelocity = movement;
  in.facing = facing;
  in.carrier = carrier->GetPosition();
  in.carrierVelocity = carrier->GetMovement();
  in.ball = match->GetBall()->Predict(0);
  in.seconds = (now - tackleTap) * .001f;
  in.timing = CastPlayer()->GetCondition().timing;
  in.tackle = CastPlayer()->GetStat("technical_standingtackle");
  in.dribble = carrier->GetStat("technical_dribble");
  const Vector3 run = in.carrierVelocity.Get2D();
  const Vector3 wants = carrier->GetExternalController() ? carrier->GetExternalController()->GetDirection().Get2D()
                                                         : carrier->GetDirectionVec().Get2D();
  in.cutting = run.GetLength() > 1.f && wants.GetLength() > .3f && std::fabs(wants.GetAngle2D(run)) > .6f;
  // The higher the level, the better the computer's man covers the ball.
  if (!carrier->GetExternalController())
    in.level = match->GetCpuProfile(carrier->GetTeamID()).tackle * .5f;
  const float quality = ufg::TackleQuality(in);
  tackleOpen = false;
  tackleClean = quality >= c.tackleClean;
  const bool won = quality >= c.tackleWins;
  if (won)
    CastPlayer()->SetTackleWinTime_ms(now);
  else
    tackleMissedUntil = now + (unsigned long)(c.tackleMiss_ms / in.timing);
  if (ufg::shotstats::Enabled())
    printf("[tackle] t=%lu %s q=%.2f\n", now, won ? tackleClean ? "clean" : "poked" : "beaten", quality);
  return won;
}

// The stick with a little help near the man with the ball: smooth, a few degrees, never against it.
void HumanController::_UpdateSoftAssist() {
  Player* carrier = AI_BallAtOpponentsFeet(match, team->GetID());
  assisted = false;
  if (!carrier || hid->GetDeviceType() != e_HIDeviceType_Touch || match->GetPause() || actionMode == 2 ||
      hid->GetDirection().Get2D().GetLength() <= ufg::kPressStickDeadzone || IsSuperCancelling() ||
      _MobileContainmentTarget()) {
    softAssist.Reset();
    return;
  }
  _GetHidInput(assistDirection, assistVelocity);
  assistDirection = assistDirection.Get2D().GetNormalized(player->GetDirectionVec());
  if ((carrier->GetPosition() - player->GetPosition()).Get2D().GetLength() >= ufg::Pressing.assistRange) {
    softAssist.Reset();
    return;
  }
  assisted = true;
  softAssist.Step(assistDirection, assistVelocity, player->GetPosition(), carrier->GetPosition(),
                  carrier->GetMovement(), Vector3(pitchHalfW * team->GetSide(), 0, 0),
                  hid->GetButton(e_ButtonFunction_Pressure), .01f);
}

void HumanController::_UpdateMobileDefence(Player* carrier){
  if(!carrier){mobileContainmentCarrier=-1;return;}
  const unsigned long now=match->GetActualTime_ms();
  if(mobileContainmentCarrier!=carrier->GetID()){
    mobileContainmentCarrier=carrier->GetID();mobileContainmentVelocity=player->GetMovement().Get2D();mobileDefenceTime=now>=10?now-10:0;
  }
  const float dt=std::min(.04f,float(now-mobileDefenceTime)*.001f);mobileDefenceTime=now;
  const Vector3 ownGoal(pitchHalfW*team->GetSide(),0,0);
  Vector3 lane=(ownGoal-carrier->GetPosition()).Get2D().GetNormalized(Vector3(team->GetSide(),0,0));
  const Vector3 goalLane=lane;
  float best=0;
  for(const auto& candidate:carrier->GetTeam()->GetAllPlayers()){
    Player* receiver=candidate.get();if(!receiver->IsActive()||receiver==carrier||receiver->GetFormationEntry().role==e_PlayerRole_GK)continue;
    Vector3 delta=(receiver->GetPosition()+receiver->GetMovement()*.25f-carrier->GetPosition()).Get2D();float distance=delta.GetLength();if(distance<3.f||distance>28.f)continue;
    const float threat=delta.GetNormalized(goalLane).GetDotProduct(goalLane)*2.f-std::fabs(receiver->GetPosition().coords[1])*.008f-distance*.013f;
    if(threat>best){best=threat;lane=delta.GetNormalized(lane);}
  }
  ufg::ContainmentInput i;i.player=player->GetPosition();i.velocity=player->GetMovement();i.carrier=carrier->GetPosition();i.carrierVelocity=carrier->GetMovement();i.ownGoal=ownGoal;i.laneDirection=lane;i.stick=hid->GetDirection();i.previous=mobileContainmentVelocity;
  i.maxSpeed=ReadConfiguredHumanSpeed(*GetConfiguration(),HumanSpeedType::Sprint);
  i.approachSpeed=std::min(i.maxSpeed,ReadConfiguredHumanSpeed(*GetConfiguration(),HumanSpeedType::Run));
  // 2027: keep a little more room against a fast dribbler (he cannot simply knock it past),
  // tight against a slow one.
  const float carrierSpeed=carrier->GetMovement().Get2D().GetLength();
  i.dt=dt;i.standOff=.85f+.45f*std::clamp((carrierSpeed-3.f)/4.f,0.f,1.f);
  mobileContainmentVelocity=ufg::MobileContainmentVelocity(i);
}

void HumanController::_MobileContainmentCommand(PlayerCommandQueue& commands,Player* carrier){
  const Vector3 ball=match->GetBall()->Predict(0);
  // Request the native tackle near the ball; native contact still decides the outcome.
  const bool matchup=hid->GetButton(e_ButtonFunction_Dribble);
  const float reach=1.45f;
  const Vector3 relative=match->GetBall()->GetMovement().Get2D()-player->GetMovement().Get2D();
  const Vector3 offset=(ball-player->GetPosition()).Get2D();
  const float approach=std::clamp(-offset.GetDotProduct(relative)/std::max(.01f,relative.GetSquaredLength()),0.f,.2f);
  const float distance=(matchup?offset+relative*approach:offset).GetLength();
  // 2027.60: he takes a loose ball by himself; the ball at the carrier's feet needs the tackle
  // (a tap of Press).
  const bool exposed=!AI_BallAtOpponentsFeet(match,team->GetID());
  if(distance<=reach&&ball.coords[2]<1.2f&&exposed){
    const Vector3 savedDirection=inputDirection;const float savedVelocity=inputVelocityFloat;
    inputDirection=mobileContainmentVelocity.GetNormalized(offset.GetNormalized(player->GetDirectionVec()));
    inputVelocityFloat=mobileContainmentVelocity.GetLength();_InterfereCommand(commands,true);
    inputDirection=savedDirection;inputVelocityFloat=savedVelocity;
  }
  PlayerCommand command;command.desiredFunctionType=e_FunctionType_Movement;command.useDesiredMovement=true;command.useDesiredLookAt=true;
  command.desiredDirection=mobileContainmentVelocity.GetNormalized((match->GetBall()->Predict(0).Get2D()-player->GetPosition()).GetNormalized(Vector3(-team->GetSide(),0,0)));
  command.desiredVelocityFloat=mobileContainmentVelocity.GetLength();
  command.desiredLookAt=matchup?ball.Get2D():player->GetPosition()+command.desiredDirection*10.f;
  command.strictMovement=e_StrictMovement_True;commands.push_back(command);
}

void HumanController::_AssistMobileLoft(PlayerCommand& command){
  const Vector3 forward(-team->GetSide(),0,0);command.touchInfo.autoDirectionBias=1.f;command.touchInfo.autoPowerBias=1.f;
  if(ufg::MobileOwnHalf(player->GetPosition().coords[0],team->GetSide())){
    command.touchInfo.inputDirection=ufg::MobileClearanceVelocity(mobileActionBody,mobileActionStick,team->GetSide(),mobileActionCharge).Get2D().GetNormalized(forward);
    command.touchInfo.inputPower=.95f;return;
  }
  std::vector<Player*> players;team->GetActivePlayers(players);Player* best=nullptr;float cost=10000;
  for(Player* receiver:players){if(receiver==player||receiver->GetFormationEntry().role==e_PlayerRole_GK)continue;
    const auto role=receiver->GetFormationEntry().role;const bool attacker=role==e_PlayerRole_CF||role==e_PlayerRole_AM||role==e_PlayerRole_LM||role==e_PlayerRole_RM;
    const float score=ufg::MobileCrossScore(player->GetPosition(),receiver->GetPosition(),team->GetSide(),pitchHalfW,attacker);if(score<cost){cost=score;best=receiver;}}
  const Vector3 target=best?ufg::MobileCrossTarget(best->GetPosition(),best->GetMovement(),team->GetSide(),pitchHalfW):Vector3((pitchHalfW-5.5f)*-team->GetSide(),0,1.45f);
  command.touchInfo.forcedTargetPlayer=best;command.touchInfo.inputDirection=(target-player->GetPosition()).Get2D().GetNormalized(forward);command.touchInfo.inputPower=.40f;
}

bool HumanController::_AssistMobilePass(PlayerCommand& command) {
  const bool openPlay = match->IsInPlay() && !match->IsInSetPiece() && match->GetBallRetainer() != player;
  // The long pass was lifted over the men in the way (below): it stays a high one until it is kicked.
  if (openPlay && command.desiredFunctionType == e_FunctionType_ShortPass && (mobileActionFlags & ufg::MobileLoftFlag))
    command.desiredFunctionType = e_FunctionType_HighPass;
  if (!mobilePassTarget || !mobilePassTarget->IsActive() || mobilePassTarget == CastPlayer() ||
      mobilePassTarget->GetTeamID() != team->GetID()) {
    mobilePassTarget = nullptr;
    std::vector<Player*> teammates;
    team->GetActivePlayers(teammates);
    std::vector<Player*> opponents;
    match->GetTeam(1 - team->GetID())->GetActivePlayers(opponents);
    bool through = command.desiredFunctionType == e_FunctionType_LongPass||(mobileActionFlags&1024);
    if(through){
      std::vector<Player*> mates;
      for(Player* mate:teammates)if(mate!=player)mates.push_back(mate);
      teammates.swap(mates);
      const int selected=ufg::SelectMobileThroughReceiver(player->GetPosition(),
          mobileActionStick.GetLength()>.15f?mobileActionDirection:Vector3(-team->GetSide(),0,0),
          mobileActionStick.GetLength(),mobileActionCharge,team->GetSide(),
          ufg::MobileRunners(teammates),ufg::MobileRunners(opponents),
          match->GetBall()->GetWeatherWetness(),(mobileActionFlags&ufg::MobileLoftFlag)!=0);
#ifdef __ANDROID__
      if(std::getenv("UFG_METRICS"))__android_log_print(ANDROID_LOG_INFO,"UFGThrough",
          "passer=%d receiver=%d charge=%.3f stick=%.3f distance=%.2f",
          player->GetID(),selected<0?-1:teammates[selected]->GetID(),mobileActionCharge,
          mobileActionStick.GetLength(),selected<0?0.f:(teammates[selected]->GetPosition()-player->GetPosition()).Get2D().GetLength());
#endif
      if(selected>=0)mobilePassTarget=teammates[selected];
      else{
        // 2027.60: nobody to run in front of him (everybody is behind): an ordinary pass. The button
        // did nothing at all here.
        through=false;
        if(command.desiredFunctionType==e_FunctionType_LongPass)command.desiredFunctionType=e_FunctionType_ShortPass;
      }
    }
    if(!mobilePassTarget){
    float bestScore = 10000.0f;
    const bool lofted = command.desiredFunctionType == e_FunctionType_HighPass;
    bool lift = false;
    for (Player* candidate : teammates) {
      if (candidate == CastPlayer() || !candidate->IsActive()) continue;
      const Vector3 offset = (candidate->GetPosition() - player->GetPosition()).Get2D();
      const float distance = offset.GetLength();
      if (distance < 1.0f) continue;
      const float alignment = offset.GetNormalized(0).GetDotProduct(mobileActionDirection);
      if (alignment < -0.15f) continue;  // safety must not reverse the user's intended side
      const Vector3 target = candidate->GetPosition() + candidate->GetMovement() * 0.35f;
      // 2027.31: the lane risk is the time race between the ball and each opponent (a short
      // pass was weighed at only 0.6 for a fully blocked corridor, so the ball in the stick's
      // direction went straight to the man in between); a blocked lane now costs about as much
      // as turning the pass 50 degrees away from the stick.
      // 2027.62: a high ball flies over the men in between; only the place where it comes down counts.
      const float ground = lofted ? 0.f : ufg::MobileInterceptRisk(player->GetPosition(), target, opponents);
      const float landing = lofted || (openPlay && ufg::MobileLongWish(mobileActionCharge, false) > .5f)
                                ? ufg::MobileLandingRisk(player->GetPosition(), target, opponents) : 0.f;
      const bool lifted = !lofted && openPlay && ufg::MobileLiftsLongPass(distance, mobileActionCharge, ground, landing);
      const float score = ufg::MobilePassScore(alignment, distance, mobileActionCharge, false, lofted) +
          (lofted || lifted ? ufg::MobileAirRiskCost(landing) : ufg::MobileGroundRiskCost(ground));
      if (score < bestScore) { bestScore = score; mobilePassTarget = candidate; lift = lifted; }
    }
    if (lift && command.desiredFunctionType == e_FunctionType_ShortPass) {
      mobileActionFlags |= ufg::MobileLoftFlag;
      command.desiredFunctionType = e_FunctionType_HighPass;
    }
    }
  }
  command.touchInfo.inputDirection = mobileActionDirection;
  command.touchInfo.autoDirectionBias = 1.0f;
  command.touchInfo.autoPowerBias = 1.0f;
  // Keep the same receiver while the kick animation runs. Its predicted
  // position is still refined by the original AI_GetPass at ball contact.
  ufg::crash::Notef("pass t=%lu type=%d flags=%u target=%d", match->GetActualTime_ms(),
                    int(command.desiredFunctionType), mobileActionFlags,
                    mobilePassTarget ? mobilePassTarget->GetID() : -1);
  command.touchInfo.forcedTargetPlayer = mobilePassTarget;
  // The runner sets off as soon as the button is let go, not when the ball is already past him.
  if (mobilePassTarget && match->IsInPlay() && !match->IsInSetPiece() &&
      (command.desiredFunctionType == e_FunctionType_LongPass || (mobileActionFlags & ufg::MobileThroughFlag))) {
    std::vector<Player*> opponents;
    match->GetTeam(1 - team->GetID())->GetActivePlayers(opponents);
    team->OrderMobileThrough(CastPlayer(), mobilePassTarget,
        ufg::MobileThroughPlanFor(match->GetBall()->Predict(0), mobilePassTarget, team->GetSide(), opponents,
                                  mobileActionCharge, match->GetBall()->GetWeatherWetness(),
                                  (mobileActionFlags & ufg::MobileLoftFlag) != 0).target);
  }
  return true;
}
