#include "../../main.hpp"
#include "../../utils.hpp"
#include "../humanspeed.hpp"
#include "../match.hpp"
#include "base/geometry/triangle.hpp"
#include "controller/elizacontroller.hpp"
#include "controller/strategies/strategy.hpp"
#include "player.hpp"

int PlayerBase::playerCount = 0;

PlayerBase::PlayerBase(Match* match, PlayerData* playerData)
    : match(match),
      playerData(playerData),
      id(playerCount++),
      humanoid(nullptr),
      controller(nullptr),
      externalController(nullptr),
      isActive(false) {
  debug = false;
  lastTouchTime_ms = 0;
  lastTouchType = e_TouchType_None;
  fatigueFactorInv = 1.0;
  confidenceFactor = 1.0;
  injuryLevel = 0.0f;

  averageStat = GetStat("physical_balance") + GetStat("physical_reaction") +
                GetStat("physical_acceleration") + GetStat("physical_velocity") +
                GetStat("physical_stamina") + GetStat("physical_agility") +
                GetStat("physical_shotpower") + GetStat("technical_standingtackle") +
                GetStat("technical_slidingtackle") + GetStat("technical_ballcontrol") +
                GetStat("technical_dribble") + GetStat("technical_shortpass") +
                GetStat("technical_highpass") + GetStat("technical_header") +
                GetStat("technical_shot") + GetStat("technical_volley") +
                GetStat("mental_calmness") + GetStat("mental_workrate") +
                GetStat("mental_resilience") + GetStat("mental_defensivepositioning") +
                GetStat("mental_offensivepositioning") + GetStat("mental_vision");
  averageStat /= 22.0;

  // if (Verbose()) printf("player '%s' has an average stat of %f\n",
  // playerData->GetLastName().c_str(), averageStat);
  Log(e_Notice, "PlayerBase", "PlayerBase",
      "player '" + playerData->GetLastName() + "' has an average stat of " +
          real_to_str(averageStat));
}

PlayerBase::~PlayerBase() {
  if (Verbose())
    printf("exiting playerbase.. ");
  if (isActive)
    Deactivate();
  if (Verbose())
    printf("deleting humanoid.. ");
  if (humanoid)
    delete humanoid;
  if (Verbose())
    printf("done\n");
}

void PlayerBase::Deactivate() {
  ResetSituation(GetPosition());

  isActive = false;

  if (humanoid)
    humanoid->Hide();

  if (externalController)
    externalController = nullptr;
  delete controller;
  controller = nullptr;
}

IController* PlayerBase::GetController() {
  if (externalController)
    return externalController;
  else
    return controller;
}

void PlayerBase::RequestCommand(PlayerCommandQueue& commandQueue) {
  if (externalController)
    externalController->RequestCommand(commandQueue);
  else if (controller)
    controller->RequestCommand(commandQueue);
}

void PlayerBase::SetExternalController(IController* externalController) {
  // 2027.57: a player who has left the pitch (sent off, substituted) has no controller any more.
  // Giving the control back to him read a null pointer (the crash after a red card).
  if (!isActive || !controller) {
    this->externalController = nullptr;
    return;
  }
  this->externalController = externalController;
  if (this->externalController) {
    this->externalController->Reset();
    this->externalController->SetPlayer(this);
    this->externalController->SetFallbackController(controller);
    // debug = true;
  } else {
    controller->Reset();
    // debug = false;
  }
}

void PlayerBase::SetDebug(bool state) {
  debug = state;
}

bool PlayerBase::GetDebug() const {
  if (IsReleaseVersion())
    return false;
  else
    return debug;
}

void PlayerBase::Process() {
  if (isActive) {
    if (externalController)
      externalController->Process();
    else if (controller)
      controller->Process();
    humanoid->Process();
  } else {
    if (humanoid)
      humanoid->Hide();
  }
  // if (debug) printf("::%f velo\n", GetMovement().GetLength());
}

void PlayerBase::PreparePutBuffers(unsigned long snapshotTime_ms) {
  humanoid->PreparePutBuffers(snapshotTime_ms);
}

void PlayerBase::FetchPutBuffers(unsigned long putTime_ms) {
  humanoid->FetchPutBuffers(putTime_ms);
}

void PlayerBase::Put() {
  humanoid->Put();
}

float PlayerBase::GetStat(const char* name) const {
  return playerData->GetStat(name);
}

float PlayerBase::GetMaxVelocity() const {
  // fatigue reduces sprint speed: fully rested = 100%, exhausted = 60%
  const float fatigueFactor = 0.6f + 0.4f * fatigueFactorInv;
  const float baseSprintVelocity =
      externalController ? ReadConfiguredHumanSpeed(*GetConfiguration(), HumanSpeedType::Sprint)
                         : sprintVelocity;
  // 2026.21.3: a fresh knock (tackle, hard collision) slows the player for a
  // while (up to -25%); it was accumulated but never used before.
  const float knockFactor = 1.0f - 0.25f * injuryLevel;
  return baseSprintVelocity * GetVelocityMultiplier() * fatigueFactor * knockFactor * condition.speed;
}

float PlayerBase::GetVelocityMultiplier() const {
  // see humanoid_utils' physics function
  // 2026.21.4: 0.9 + 0.1 * stat -> 0.86 + 0.2 * stat. The old range made the slowest and the
  // fastest player in the database (stat 0.52 vs 0.90, 5th-95th percentile) differ by only 4%
  // in top speed; real players differ by ~10-15%. The pace spread uses the player's own rating;
  // the CPU difficulty / fatigue / knock scaling of GetStat costs exactly as much pace as before
  // (0.1 per unit of stat lost), so difficulty balance is unchanged.
  const float raw = PlayerBase::GetStat("physical_velocity");
  const float effective = GetStat("physical_velocity");
  return 0.86f + raw * 0.2f - (raw - effective) * 0.1f;
}

float PlayerBase::GetLastTouchBias(int decay_ms, unsigned long time_ms) {
  unsigned long adaptedTime_ms = time_ms;
  if (time_ms == 0)
    adaptedTime_ms = match->GetActualTime_ms();
  if (decay_ms > 0)
    return 1.0f - clamp((adaptedTime_ms - GetLastTouchTime_ms()) / (float)decay_ms, 0.0f, 1.0f);
  return 0.0f;
}

void PlayerBase::ResetSituation(const Vector3& focusPos) {
  positionHistoryPerSecond.clear();
  lastTouchTime_ms = 0;
  tackleWinTime_ms = 0;
  lastTouchType = e_TouchType_None;
  injuryLevel = 0.0f;
  if (IsActive())
    humanoid->ResetSituation(focusPos);
  if (GetController())
    GetController()->Reset();
}
