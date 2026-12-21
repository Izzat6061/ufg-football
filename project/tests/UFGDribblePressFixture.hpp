// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#undef NDEBUG
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <string>
#include <vector>
#include "base/math/vector3.hpp"
#include "base/log.hpp"
#include "onthepitch/velocitystate.hpp"
#include "onthepitch/mobilemarker.hpp"
#include "onthepitch/mobiledribble.hpp"
#include "onthepitch/mobilepowerplay.hpp"
#include "onthepitch/humanspeed.hpp"
using namespace blunted;
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& text) {
  std::fprintf(stderr, "%s\n", text.c_str());
  std::abort();
}
}
enum Function {
  e_FunctionType_Movement,
  e_FunctionType_BallControl,
  e_FunctionType_Trap,
  e_FunctionType_Interfere,
  e_FunctionType_Shot,
  e_FunctionType_Sliding,
  e_FunctionType_Trip
};
enum Interrupt { e_InterruptAnim_ReQueue, e_InterruptAnim_None };
using e_InterruptAnim = Interrupt;
enum { e_PlayerCommandModifier_KnockOn = 1, e_StrictMovement_True = 1, e_StrictMovement_False = 0 };
enum Touch {
  e_TouchType_Accidental,
  e_TouchType_Intentional_Kicked,
  e_TouchType_Intentional_Nonkicked
};
enum Device { e_HIDeviceType_Touch, e_HIDeviceType_Gamepad };
enum { e_ButtonFunction_Sprint, e_ButtonFunction_Dribble, e_ButtonFunction_Switch };
struct Config {
  float GetReal(const char*, float value) const { return value; }
};
Config config;
Config* GetConfiguration() {
  return &config;
}
bool UsesFullyManualPlayerSwitching(const Config&) {
  return false;
}
const float analogStickDeadzone = .15f;
struct Player;
struct Team;
struct Match;
struct Controller {
  virtual ~Controller() = default;
  Vector3 direction = Vector3(0, -1, 0);
  float speed = 3.5f;
  Vector3 GetDirection() { return direction; }
  float GetFloatVelocity() { return speed; }
};
struct DeviceState {
  bool buttons[3]{};
  bool GetButton(int id) { return buttons[id]; }
  Vector3 direction = Vector3(0, -1, 0);
  Vector3 GetDirection() { return direction; }
  Device type = e_HIDeviceType_Touch;
  Device GetDeviceType() { return type; }
};
struct HumanController : Controller {
  DeviceState device;
  DeviceState* hid = &device;
  Player* player = nullptr;
  Player* CastPlayer() { return player; }
  float GetLastSwitchBias() { return 0; }
  void _GetHidInput(Vector3&, float&);
  void Prior20_14HidInput(Vector3&, float&);
  bool hasDevice = true;
  int defence = 0, actionMode = 0;
  int GetActionMode() { return actionMode; }
  bool superCancel = false;
  bool IsSuperCancelling() { return superCancel; }
  Match* match = nullptr;
  DeviceState* GetHIDevice() {
    device.direction = direction;
    return hasDevice ? &device : nullptr;
  }
  int GetMobileDefenceMode() { return defence; }
  Match* GetMatch() { return match; }
};
struct Stats {
  int touches = 0;
  void RecordBallTouch(int) { touches++; }
};
struct Ball {
  Vector3 position = Vector3(0, -.5f, .11f), movement = Vector3(0);
  int touches = 0;
  Vector3 Predict(int ms) const { return position + movement * (ms * .001f); }
  Vector3 GetMovement() { return movement; }
  void Touch(Vector3 v) {
    movement = v;
    touches++;
  }
  void SetRotation(float, float, float) {}
};
struct TeamController {
  Player* helper = nullptr;
  int end = 0;
  Player* GetTeamPressurePlayer() { return helper; }
  int GetEndApplyTeamPressure_ms() { return end; }
};
struct Team {
  int id = 0, humans = 1, side = 1;
  bool possession = false;
  Match* match = nullptr;
  Player* selected = nullptr;
  TeamController controller;
  Touch last = e_TouchType_Accidental;
  int lastTouches = 0;
  Match* GetMatch() { return match; }
  bool HasPossession() { return possession; }
  int GetHumanGamerCount() { return humans; }
  TeamController* GetController() { return &controller; }
  Player* GetDesignatedTeamPossessionPlayer() { return selected; }
  int GetSide() { return side; }
  int GetID() { return id; }
  void SetLastTouchPlayer(Player*, Touch type) {
    last = type;
    lastTouches++;
  }
};
struct Player {
  Team* team = nullptr;
  Controller* external = nullptr;
  Controller cpu;
  bool active = true, possession = true, ditch = true;
  int lastTouch = 0;
  Touch lastType = e_TouchType_Intentional_Kicked;
  Vector3 position = Vector3(0), direction = Vector3(0, -1, 0);
  float speed = 3.5f, maxSpeed = 7.8f, opponentDistance = 2;
  std::map<std::string, float> stats;
  int pickupTriggers = 0;
  void TriggerControlledBallCollision() { pickupTriggers++; }
  Function function = e_FunctionType_BallControl;
  Function GetCurrentFunctionType() { return function; }
  bool GetDebug() { return false; }
  bool IsActive() { return active; }
  bool HasPossession() { return possession; }
  Controller* GetExternalController() { return external; }
  Controller* GetController() { return external ? external : &cpu; }
  Vector3 GetPosition() { return position; }
  Vector3 GetDirectionVec() { return direction; }
  Vector3 GetBodyDirectionVec() { return direction; }
  Vector3 GetMovement() { return direction * speed; }
  float GetFloatVelocity() { return speed; }
  float GetMaxVelocity() { return maxSpeed; }
  int GetTimeNeededToGetToBall_ms() { return 100; }
  float GetStat(const std::string& name) { return stats.count(name) ? stats[name] : .5f; }
  float GetClosestOpponentDistance() { return opponentDistance; }
  Team* GetTeam() { return team; }
  int GetTeamID() { return team->id; }
  bool AllowLastDitch() { return ditch; }
  e_Velocity GetEnumVelocity() { return FloatToEnumVelocity(speed); }
  int GetLastTouchTime_ms() { return lastTouch; }
  Touch GetLastTouchType() { return lastType; }
};
struct Match {
  bool play = true, set = false, pause = false;
  int time = 1000;
  Player* carrier = nullptr;
  Player* retainer = nullptr;
  Player* lastTouchPlayer = nullptr;
  Player* GetLastTouchPlayer() { return lastTouchPlayer; }
  Ball ball;
  Stats stats;
  bool IsInPlay() { return play; }
  bool IsInSetPiece() { return set; }
  bool GetPause() { return pause; }
  Player* GetBallRetainer() { return retainer; }
  Ball* GetBall() { return &ball; }
  int GetActualTime_ms() { return time; }
  Player* GetDesignatedPossessionPlayer() { return carrier; }
  Stats* GetMatchData() { return &stats; }
};
struct MentalImage {
  Ball* ball;
  mutable int lastPrediction = 0;
  Vector3 GetBallPrediction(int ms) const {
    lastPrediction = ms;
    return ball->Predict(ms);
  }
};
struct PlayerCommand {
  Function desiredFunctionType = e_FunctionType_Movement;
  Vector3 desiredDirection = Vector3(0, -1, 0), desiredLookAt = Vector3(0);
  float desiredVelocityFloat = 3.5f;
  bool useDesiredMovement = false, useDesiredLookAt = false;
  int modifier = 0, strictMovement = 0;
};
using PlayerCommandQueue = std::vector<PlayerCommand>;
struct Clip {
  float outgoing = 3.5f;
  int frames = 60;
  std::string GetVariable(const std::string&) const { return ""; }
  float GetOutgoingVelocity() { return outgoing; }
  int GetEffectiveFrameCount() { return frames; }
};
struct Anim {
  Clip* anim;
  int frameNum = 3, touchFrame = -1;
  Function functionType = e_FunctionType_Movement;
  PlayerCommand originatingCommand;
  Vector3 incomingMovement = Vector3(0, -3.5f, 0), outgoingMovement = Vector3(0, -3.5f, 0);
  std::vector<Vector3> positions;
};
struct SpatialState {
  Vector3 position = Vector3(0), movement = Vector3(0, -3.5f, 0), directionVec = Vector3(0, -1, 0);
  float angle = 0;
};
struct PlayerController {
  Player* player;
  Team* team;
  Match* match;
  Vector3 inputDirection = Vector3(1, 0, 0);
  float inputVelocityFloat = 0, duel = .1f;
  bool teamHasBestPossession = false, hasPossession = false, hasBestPossession = false;
  Player* CastPlayer() { return player; }
  float CouldWinABallDuelLikeliness() { return duel; }
  float GetQuantizedDirectionBias() { return 0; }
  void _BallControlCommand(PlayerCommandQueue&, bool, bool, bool, bool);
  void _InterfereCommand(PlayerCommandQueue&, bool);
  void DirectPressCommand(const MentalImage*, PlayerCommandQueue&);
};
bool Verbose() {
  return false;
}
void QuantizeDirection(Vector3&, float) {}
struct Humanoid {
  Player* player;
  Team* team;
  Match* match;
  Anim* currentAnim;
  SpatialState spatialState;
  Vector3 nextStartPos = Vector3(0), decayingPositionOffset = Vector3(0),
          currentBallVec = Vector3(0);
  float nextStartAngle = 0, nextBodyAngle = 0, bumpyRideBias = 0;
  Player* CastPlayer() { return player; }
  bool MobileMovementRetarget() const;
  float pickupOpponentBias = 0;
  void MaybePickup();
  bool CanRequeue(const PlayerCommand&, e_InterruptAnim);
  bool OldCanRequeue(const PlayerCommand&, e_InterruptAnim);
  void Tackle();
  void OldTackle();
};
bool allowMovementReQueue = true, allowBallControlReQueue = true, allowTrapReQueue = true;
int reQueueDelayFrames = 0;
Vector3 CalculateOutgoingMovement(const std::vector<Vector3>&) {
  return Vector3(0, -3.5f, 0);
}
Vector3 trap = Vector3(0, -2, 0);
Vector3 GetTrapVector(Match*, Player*, const Vector3&, float, float, const Vector3&, const Anim*,
                      int, const SpatialState&, const Vector3&, float& x, float& y) {
  x = y = 0;
  return trap;
}
float FixtureRandom(float a, float b) {
  return (a + b) * .5f;
}
#define random FixtureRandom
