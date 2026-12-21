// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#undef NDEBUG
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "base/math/vector3.hpp"
#include "base/math/quaternion.hpp"
#include "onthepitch/ballphysics.hpp"
#include "base/log.hpp"
#include "onthepitch/velocitystate.hpp"
#include "onthepitch/shotaim.hpp"
#include "onthepitch/mobilecontrol.hpp"
#include "onthepitch/mobilepowerplay.hpp"
using namespace blunted;
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& m) {
  std::fprintf(stderr, "%s\n", m.c_str());
  std::abort();
}
}
enum Function {
  e_FunctionType_Movement,
  e_FunctionType_Interfere,
  e_FunctionType_Trap,
  e_FunctionType_BallControl,
  e_FunctionType_Shot,
  e_FunctionType_Deflect,
  e_FunctionType_Sliding
};
enum {
  e_HIDeviceType_Touch,
  e_HIDeviceType_Gamepad,
  e_PlayerRole_GK = 10,
  e_PlayerCommandModifier_Chip = 1,
  e_PlayerCommandModifier_Finesse = 2
};
struct Match;
struct Team;
struct Player;
struct Device {
  int type = e_HIDeviceType_Touch;
  int GetDeviceType() { return type; }
};
struct Controller {
  virtual ~Controller() = default;
};
struct HumanController : Controller {
  Device device;
  bool hasDevice = true;
  int mode = 2;
  Device* GetHIDevice() { return hasDevice ? &device : nullptr; }
  int GetActionMode() { return mode; }
};
struct Formation {
  int role = 0;
};
struct Player {
  Team* team = nullptr;
  Controller* external = nullptr;
  bool active = true, pending = false;
  int id = 1, frame = 12, touchFrame = 10, touched = 1000, needed = 100, previousNeeded = 100;
  Function type = e_FunctionType_Interfere;
  Vector3 position = Vector3(0), movement = Vector3(0);
  float maxSpeed = 7.8f;
  Formation formation;
  std::map<std::string, float> stats;
  virtual ~Player() = default;
  Controller* GetExternalController() { return external; }
  bool IsActive() { return active; }
  Team* GetTeam() { return team; }
  int GetTeamID();
  Function GetCurrentFunctionType() { return type; }
  int GetLastTouchTime_ms() { return touched; }
  int GetTouchFrame() { return touchFrame; }
  bool TouchPending() { return pending; }
  Vector3 GetPosition() { return position; }
  Vector3 GetMovement() { return movement; }
  float GetMaxVelocity() { return maxSpeed; }
  int GetID() { return id; }
  Formation GetFormationEntry() { return formation; }
  int GetTimeNeededToGetToBall_ms() { return needed; }
  int GetTimeNeededToGetToBall_previous_ms() { return previousNeeded; }
  float GetStat(const std::string& key) { return stats.count(key) ? stats[key] : .8f; }
};
struct Team {
  Match* match = nullptr;
  int id = 0, side = 1;
  std::vector<std::shared_ptr<Player>> players;
  Match* GetMatch() { return match; }
  int GetID() { return id; }
  int GetSide() { return side; }
  const std::vector<std::shared_ptr<Player>>& GetAllPlayers() { return players; }
  bool IsHumanControlled(int id) {
    for (auto& p : players)
      if (p->id == id)
        return p->external != nullptr;
    return false;
  }
};
int Player::GetTeamID() {
  return team->id;
}
struct Ball {
  Vector3 position = Vector3(0, 0, .11f), movement = Vector3(0);
  Quaternion rotation_ms;
  void SetRotation(float, float, float, float);
  void CalculatePrediction() {}
  Vector3 Predict(int ms) { return position + movement * (ms * .001f); }
  Vector3 GetMovement() { return movement; }
};
struct Clip {
  std::map<std::string, std::string> vars;
  std::string GetVariable(const std::string& n) { return vars[n]; }
};
struct Match {
  bool play = true, set = false, pause = false;
  int time = 1020;
  Player *last = nullptr, *carrier = nullptr, *retainer = nullptr;
  Team* teams[2]{};
  ufg::MobilePowerShot powerShot;
  Team* GetTeam(int id) { return teams[id]; }
  int GetLastTouchTeamID() { return last ? last->GetTeamID() : -1; }
  const ufg::MobilePowerShot& GetMobilePowerShot() { return powerShot; }
  Ball ball;
  std::vector<Vector3> cache{Vector3(4, 0, 0)};
  bool IsInPlay() { return play; }
  bool IsInSetPiece() { return set; }
  bool GetPause() { return pause; }
  int GetActualTime_ms() { return time; }
  Player* GetLastTouchPlayer() { return last; }
  Player* GetBallRetainer() { return retainer; }
  Player* GetDesignatedPossessionPlayer() { return carrier; }
  Ball* GetBall() { return &ball; }
  const std::vector<Vector3>& GetAnimPositionCache(Clip*) { return cache; }
};
struct TouchInfo {
  Vector3 desiredDirection = Vector3(1, 0, 0);
  float desiredPower = .98f;
};
struct PlayerCommand {
  TouchInfo touchInfo;
  int modifier = 0;
  float desiredVelocityFloat = 4;
};
struct Anim {
  Clip* anim;
  int touchFrame = 10, frameNum = 12;
  PlayerCommand originatingCommand;
};
struct SpatialState {
  Vector3 directionVec = Vector3(1, 0, 0), bodyDirectionVec = Vector3(1, 0, 0);
  float angle = 0;
};
struct Humanoid {
  Player* player;
  Anim* currentAnim;
  bool MobileRecoveryKickReady() const;
};
struct TimeNeeded {
  unsigned int usual_ms = 0, optimistic_ms = 0;
};
TimeNeeded AI_GetTimeNeededForDistance_ms(const Vector3&, const Vector3&, const Vector3&, float,
                                          bool, int = -1, bool = false);
Vector3 CalculateMovementAtFrame(const std::vector<Vector3>& cache, int) {
  return cache[0];
}
bool Verbose() {
  return false;
}
float fixtureRandom = .5f;
float FixtureRandom(float a, float b) {
  return a + (b - a) * fixtureRandom;
}
#define random FixtureRandom
