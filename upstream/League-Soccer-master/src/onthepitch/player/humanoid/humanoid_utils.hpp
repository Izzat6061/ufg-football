#ifndef _HPP_HUMANOID_UTILS
#define _HPP_HUMANOID_UTILS

#include "../../../gamedefines.hpp"
#include "../../ball.hpp"
#include "base/math/vector3.hpp"
#include "utils/animation.hpp"

using namespace blunted;

struct SpatialState;
class PlayerBase;
class Match;
struct Anim;

e_TouchType GetTouchTypeForBodyPart(const std::string& bodypartname);
unsigned int CalculateTimeNeededToChangeMovement_ms(const Vector3& currentMovement,
                                                    const Vector3& desiredMovement);
float CalculateBiasForFastCornering(const Vector3& currentMovement, const Vector3& desiredMovement,
                                    float veloPow = 1.0f, float bias = 1.0f);
Vector3 CalculateMovementAtFrame(const std::vector<Vector3>& positions, unsigned int frameNum,
                                 unsigned int smoothFrames = 0);
Vector3 GetFrontOfFootOffsetRel(float velocity, radian bodyAngleRel, float height);
bool NeedDefendingMovement(int mySide, const Vector3& position, const Vector3& target);
float StretchSprintTo(const float& inputVelocity, float inputSpaceMaxVelocity,
                      float targetMaxVelocity);
void GetDifficultyFactors(Match* match, Player* player, const Vector3& positionOffset,
                          float& distanceFactor, float& heightFactor, float& ballMovementFactor);
Vector3 GetBallControlVector(Ball* ball, Player* player, const Vector3& nextStartPos,
                             radian nextStartAngle, radian nextBodyAngle,
                             const Vector3& outgoingMovement, const Anim* currentAnim, int frameNum,
                             const SpatialState& spatialState, const Vector3& positionOffset,
                             radian& xRot, radian& yRot, float ffoOffset = 0.0f);
Vector3 GetTrapVector(Match* match, Player* player, const Vector3& nextStartPos,
                      radian nextStartAngle, radian nextBodyAngle, const Vector3& outgoingMovement,
                      const Anim* currentAnim, int frameNum, const SpatialState& spatialState,
                      const Vector3& positionOffset, radian& xRot, radian& yRot);
Vector3 GetShotVector(Match* match, Player* player, const Vector3& nextStartPos,
                      radian nextStartAngle, radian nextBodyAngle, const Vector3& outgoingMovement,
                      const Anim* currentAnim, int frameNum, const SpatialState& spatialState,
                      const Vector3& positionOffset, radian& xRot, radian& yRot, radian& zRot,
                      float autoDirectionBias = 0.0f);


// UFG_MATCH_STATS: requested shot speeds (m/s) before aim error, for balance runs.
#include <atomic>
#include <algorithm>
#include <cstdlib>
#include <map>
#include <mutex>
namespace ufg::shotstats {
inline std::atomic<long> count{0};
inline std::atomic<long long> sumMilli{0};
inline std::atomic<int> maxMilli{0};
inline std::atomic<long> runs{0};  // AI attacking runs started
inline std::atomic<long> bunched{0}, bunchSamples{0};  // 2027.16 spacing metric (match.cpp)
inline std::atomic<long> tackleTrips{0}, tackleChecks{0};  // 2027.30: tackles that hit the legs
inline std::atomic<long> carryDecisions{0}, takeOns{0}, carrierDecisions{0};  // 2027.31 (AI carrier)
inline bool Enabled() {
  static const bool on = std::getenv("UFG_MATCH_STATS") != nullptr;
  return on;
}
inline void Add(float speed) {
  count++;
  sumMilli += static_cast<long long>(speed * 1000.0f);
  int m = static_cast<int>(speed * 1000.0f), prev = maxMilli.load();
  while (m > prev && !maxMilli.compare_exchange_weak(prev, m)) {
  }
}
}  // namespace ufg::shotstats

// UFG_MATCH_STATS: top running speed per player (0.3 s average), against the velocity stat.
namespace ufg::speedstats {
struct Entry {
  float ema = 0.0f, top = 0.0f, stat = 0.0f;
};
inline std::mutex lock;
inline std::map<int, Entry> players;
inline void Add(int id, float speed, float stat) {
  std::lock_guard<std::mutex> guard(lock);
  Entry& e = players[id];
  e.ema += (speed - e.ema) * (10.0f / 300.0f);
  e.top = std::max(e.top, e.ema);
  e.stat = stat;
}
}  // namespace ufg::speedstats

#endif
