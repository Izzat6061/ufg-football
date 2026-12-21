#pragma once
// UFG_MODIFIED_NOTICE: training hub (Тренировка) state shared by the engine, the UI bridge and
// the Java overlay. 2027.47: rewritten - every drill runs without crowd, officials, scoreboard,
// offside and match clock; free kicks and penalties run as an endless shot loop (shot -> result
// -> fade -> next shot from the chosen spot with the chosen taker) instead of falling back into
// match restarts (goal kick / kick-off / half time) that re-opened the whole training.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>

namespace ufg {
namespace training {

enum class Mode : int {
  None = 0,
  Passing = 1,   // Team passing-school triangles/squares
  Dribbling = 2, // Solo player + cones
  Shooting = 3,  // Solo player + keeper
  FreeKick = 4,  // Swipe shot, wall, chosen spot and taker
  Penalty = 5,   // Swipe shot, chosen taker
  FreePlay = 6,  // Attacking team vs 1 reserve keeper, no defenders
  Match = 7,     // Starting XI vs reserves in training bibs / other club
  Corner = 8     // 2027.48: aimed corners (wave guide), attackers and defenders in the box
};

// Shot loop of the free-kick / penalty drills (written by the game thread, read by the UI).
enum class Phase : int {
  None = 0,
  Placement = 1,  // free kick: empty pitch, the player drags the ball to the spot
  Ready = 2,      // set piece prepared, waiting for the swipe
  Flight = 3,     // ball struck, waiting for the outcome
  Result = 4,     // outcome banner
  FadeOut = 5,    // screen goes black, then the next situation is built
  FadeIn = 6      // screen comes back
};

enum class ShotResult : int { None = 0, Goal = 1, Saved = 2, Missed = 3, Wall = 4 };

struct ConePos {
  float x;
  float y;
};

// Shared lock-free training state
inline std::atomic<int> gMode{0};
inline std::atomic<int> gSelectedPlayerIndex{0};
inline std::atomic<bool> gSubsWearBibs{true};

// Swipe-to-shoot aiming state (used in Training AND regular match Penalties / Free Kicks)
inline std::atomic<bool> gSwipeActive{false};
inline std::atomic<bool> gSwipePending{false};
inline std::atomic<float> gSwipeAimX{0.0f};   // -1 (left post) .. +1 (right post)
inline std::atomic<float> gSwipeAimY{0.5f};   // 0 (low) .. 1 (top corner)
inline std::atomic<float> gSwipeCurve{0.0f};  // -1 (left curl) .. +1 (right curl)
inline std::atomic<float> gSwipePower{0.7f};  // 0.25 .. 1.0

// 2027.48 live aim while the finger is on the screen: the shot "wave" drawn on the pitch from
// the ball into the goal (mobile_shadows.cpp). Holding the finger fills the power.
inline std::atomic<bool> gAimActive{false};
inline std::atomic<float> gAimX{0.f}, gAimY{0.3f}, gAimCurve{0.f}, gAimPower{0.3f};
// "Смена вида" in the set-piece drills: false = close behind the taker, true = high view.
inline std::atomic<bool> gViewHigh{false};
// The aimed set piece is a penalty (set by HumanController with the aim).
inline std::atomic<bool> gAimPenalty{false};
// Corner drill: which flag (+1 / -1 in y) the next corner is taken from.
inline std::atomic<int> gCornerSide{1};

// Shot loop (free kick / penalty drills).
inline std::atomic<int> gPhase{0};
inline std::atomic<float> gFade{0.f};          // 0 = clear .. 1 = black (drawn by Java)
inline std::atomic<int> gShots{0}, gGoals{0};
inline std::atomic<int> gLastResult{0};        // ShotResult of the last shot
inline std::atomic<int> gTakerId{-1};          // Player::GetID() chosen in the picker, -1 = auto
inline std::atomic<bool> gRepositionRequest{false};  // "Место удара" pressed
inline std::atomic<bool> gPlacementConfirm{false};   // finger released in Placement
inline std::atomic<bool> gHideActors{false};   // Placement: only stadium and ball are drawn
inline std::atomic<float> gSpotX{0.f}, gSpotY{0.f};
inline std::atomic<bool> gSpotValid{false};    // a spot was chosen (free kick)
inline std::atomic<float> gSpotDistance{0.f};  // ball -> goal centre, metres (UI label)
inline std::atomic<unsigned> gRosterSerial{0};

inline std::mutex gTextMutex;
inline std::string gRoster;     // "id|name|number|role|rating;..." of team 0 (guarded)
inline std::string gTakerName;  // current taker (guarded)

inline std::mutex gPlaceMutex;
inline float gPlaceDX = 0.f, gPlaceDY = 0.f;  // finger drag since last tick, screen fractions

inline Mode GetMode() {
  return static_cast<Mode>(gMode.load(std::memory_order_relaxed));
}

inline void ResetShotLoop() {
  gPhase.store(0);
  gFade.store(0.f);
  gShots.store(0);
  gGoals.store(0);
  gLastResult.store(0);
  gRepositionRequest.store(false);
  gPlacementConfirm.store(false);
  gHideActors.store(false);
  gSpotValid.store(false);
  gSpotDistance.store(0.f);
  gSwipePending.store(false);
  gAimActive.store(false);
  {
    std::lock_guard<std::mutex> lock(gPlaceMutex);
    gPlaceDX = gPlaceDY = 0.f;
  }
  std::lock_guard<std::mutex> lock(gTextMutex);
  gRoster.clear();
  gTakerName.clear();
}

inline void SetMode(Mode m) {
  if (static_cast<int>(m) != gMode.load(std::memory_order_relaxed)) {
    ResetShotLoop();
    gTakerId.store(-1);
  }
  gMode.store(static_cast<int>(m), std::memory_order_relaxed);
}

inline bool IsTrainingActive() {
  return GetMode() != Mode::None;
}

// Drill = every training card except the training match. Drills have no referee decisions,
// no officials on the pitch, no scoreboard and no running clock.
inline bool IsDrill() {
  const Mode m = GetMode();
  return m != Mode::None && m != Mode::Match;
}

// The owner: "в тренировке болельщики не нужны" - no spectators and no crowd audio in any card.
inline bool IsCrowdDisabled() {
  return IsTrainingActive();
}

inline bool HidesOfficials() {
  return IsDrill();
}

// Offside, fouls and the period clock only exist in the training match.
inline bool RefereeRulesActive() {
  return !IsDrill();
}

inline bool IsSoloDrill() {
  const Mode m = GetMode();
  return m == Mode::Dribbling || m == Mode::Shooting;
}

inline bool UsesSwipeShooting() {
  const Mode m = GetMode();
  return m == Mode::FreeKick || m == Mode::Penalty;
}

// The drills driven by Referee::ProcessTrainingDrill's set-piece loop (kick, result, next kick).
inline bool IsSetPieceLoop() {
  const Mode m = GetMode();
  return m == Mode::FreeKick || m == Mode::Penalty || m == Mode::Corner;
}

inline bool ShouldReservesWearBibs() {
  return GetMode() == Mode::Match && gSubsWearBibs.load(std::memory_order_relaxed);
}

inline void SubmitSwipeShot(float aimX, float aimY, float curve, float power) {
  if (!std::isfinite(aimX) || !std::isfinite(aimY) || !std::isfinite(curve) ||
      !std::isfinite(power))
    return;
  gSwipeAimX.store(std::clamp(aimX, -1.2f, 1.2f), std::memory_order_relaxed);
  gSwipeAimY.store(std::clamp(aimY, 0.05f, 1.0f), std::memory_order_relaxed);
  gSwipeCurve.store(std::clamp(curve, -1.0f, 1.0f), std::memory_order_relaxed);
  gSwipePower.store(std::clamp(power, 0.25f, 1.0f), std::memory_order_relaxed);
  gSwipePending.store(true, std::memory_order_release);
}

inline void SetLiveAim(bool active, float aimX, float aimY, float curve, float power) {
  if (!std::isfinite(aimX) || !std::isfinite(aimY) || !std::isfinite(curve) ||
      !std::isfinite(power)) {
    gAimActive.store(false);
    return;
  }
  gAimX.store(std::clamp(aimX, -1.2f, 1.2f), std::memory_order_relaxed);
  gAimY.store(std::clamp(aimY, 0.05f, 1.0f), std::memory_order_relaxed);
  gAimCurve.store(std::clamp(curve, -1.0f, 1.0f), std::memory_order_relaxed);
  gAimPower.store(std::clamp(power, 0.25f, 1.0f), std::memory_order_relaxed);
  gAimActive.store(active, std::memory_order_release);
}

inline bool ConsumeSwipeShot(float& aimX, float& aimY, float& curve, float& power) {
  if (!gSwipePending.exchange(false, std::memory_order_acq_rel))
    return false;
  aimX = gSwipeAimX.load(std::memory_order_relaxed);
  aimY = gSwipeAimY.load(std::memory_order_relaxed);
  curve = gSwipeCurve.load(std::memory_order_relaxed);
  power = gSwipePower.load(std::memory_order_relaxed);
  return true;
}

inline void AddPlacementDrag(float dx, float dy) {
  if (!std::isfinite(dx) || !std::isfinite(dy))
    return;
  std::lock_guard<std::mutex> lock(gPlaceMutex);
  gPlaceDX = std::clamp(gPlaceDX + dx, -2.f, 2.f);
  gPlaceDY = std::clamp(gPlaceDY + dy, -2.f, 2.f);
}

inline void TakePlacementDrag(float& dx, float& dy) {
  std::lock_guard<std::mutex> lock(gPlaceMutex);
  dx = gPlaceDX;
  dy = gPlaceDY;
  gPlaceDX = gPlaceDY = 0.f;
}

// ---------------------------------------------------------------------------------------------
// Pure geometry (tested in project/tests/UFGTrainingTest.cpp). Pitch metres: x along the length,
// y across, z up. `toward` = +1 when the attacked goal is at +x.

constexpr float kBoxDepth = 16.5f, kBoxHalfWidth = 20.16f, kMaxFreeKickDistance = 38.f,
                kWallDistance = 9.15f, kWallSpacing = 0.62f;

// The free-kick spot the drill accepts: attacking half, at most kMaxFreeKickDistance from the
// goal line, outside the penalty area, inside the touch lines. Returns the clamped spot.
inline void ClampFreeKickSpot(float& x, float& y, float toward, float pitchHalfW,
                              float pitchHalfH) {
  if (!std::isfinite(x) || !std::isfinite(y)) {
    x = toward * (pitchHalfW - 22.f);
    y = 0.f;
  }
  float depth = x * toward;  // distance from the halfway line towards the goal
  depth = std::clamp(depth, pitchHalfW - kMaxFreeKickDistance, pitchHalfW - 1.f);
  y = std::clamp(y, -(pitchHalfH - 1.f), pitchHalfH - 1.f);
  const float boxFront = pitchHalfW - kBoxDepth - 0.6f, boxSide = kBoxHalfWidth + 0.6f;
  if (depth > boxFront && std::fabs(y) < boxSide) {
    // Inside the box: leave it by the shorter way (to the 18-yard line or to the box side).
    if (depth - boxFront <= boxSide - std::fabs(y))
      depth = boxFront;
    else
      y = std::copysign(boxSide, y == 0.f ? 1.f : y);
  }
  x = depth * toward;
}

// A wall of `count` defenders 9.15 m from the ball. It stands across the line to a point between
// the goal centre and the near post (that post is the keeper's blind side), shoulder to shoulder.
inline int WallPositions(float ballX, float ballY, float goalX, float goalHalfWidth, int count,
                         std::array<float, 10>& out /* x0,y0,x1,y1,... */) {
  count = std::clamp(count, 1, 5);
  const float nearPostY = std::fabs(ballY) < 1.f ? 0.f : std::copysign(goalHalfWidth, ballY);
  const float aimY = nearPostY * 0.55f;
  float dx = goalX - ballX, dy = aimY - ballY;
  float len = std::sqrt(dx * dx + dy * dy);
  if (len < 0.01f) {
    dx = goalX >= 0.f ? 1.f : -1.f;
    dy = 0.f;
    len = 1.f;
  }
  dx /= len;
  dy /= len;
  const float distance = std::min(kWallDistance, len * 0.6f);
  const float cx = ballX + dx * distance, cy = ballY + dy * distance;
  const float px = -dy, py = dx;  // across the line ball -> aim
  for (int i = 0; i < count; i++) {
    const float offset = (float(i) - float(count - 1) * 0.5f) * kWallSpacing;
    out[i * 2] = cx + px * offset;
    out[i * 2 + 1] = cy + py * offset;
  }
  return count;
}

// How many players a wall gets: a real wall is bigger the closer and more central the kick.
inline int WallSize(float ballX, float ballY, float goalX) {
  const float d = std::hypot(goalX - ballX, ballY);
  const float angle = std::atan2(std::fabs(ballY), std::max(0.1f, std::fabs(goalX - ballX)));
  if (d > 34.f || angle > 1.15f)
    return 2;
  if (d > 27.f || angle > 0.85f)
    return 3;
  if (d > 21.f)
    return 4;
  return 5;
}

struct SwipeShot {
  float vx = 0.f, vy = 0.f, vz = 0.f;  // m/s
  float spin = 0.f;                    // z spin for Ball::SetRotation (Magnus curl)
  float targetY = 0.f, targetZ = 0.f;  // aim on the goal plane
  float flightTime = 0.f;              // seconds to the goal line
  float drift = 0.f;                   // sideways curl at the goal line (metres, along y)
};

// Velocity for a swipe shot (aim on the goal plane, power, curl). The old code applied this to
// the ball directly and skipped the kick; now the taker's real kick animation applies it in its
// touch frame (humanoid.cpp), so the strike is seen and the set piece ends the normal way.
inline SwipeShot SwipeShotVelocity(float ballX, float ballY, float ballZ, float goalX, bool penalty,
                                   float aimX, float aimY, float curve, float power,
                                   float goalHalfWidth, float goalHeight) {
  SwipeShot s;
  const float toward = goalX > 0.f ? 1.f : -1.f;
  aimX = std::isfinite(aimX) ? std::clamp(aimX, -1.2f, 1.2f) : 0.f;
  aimY = std::isfinite(aimY) ? std::clamp(aimY, 0.05f, 1.f) : 0.5f;
  curve = std::isfinite(curve) ? std::clamp(curve, -1.f, 1.f) : 0.f;
  power = std::isfinite(power) ? std::clamp(power, 0.25f, 1.f) : 0.7f;
  // 2027.48: curve is screen-relative - a swipe bulging to the right (+) starts the ball to the
  // right of the aim and curls it back left, whichever goal is attacked. In world terms the
  // ball is launched by +c * bend in y and drifts by -c * bend, with c = -curve * toward.
  const float c = -curve * toward;
  // Looking toward +x screen-right is -y; looking toward -x it is +y.
  s.targetY = std::clamp(-aimX * toward * (goalHalfWidth * 0.96f), -goalHalfWidth * 1.12f,
                         goalHalfWidth * 1.12f);
  s.targetZ = std::clamp(0.22f + aimY * (goalHeight * 0.88f), 0.18f, goalHeight * 1.02f);
  const float dx = goalX - ballX, dy = s.targetY - ballY, dz = s.targetZ - ballZ;
  const float horiz = std::max(std::sqrt(dx * dx + dy * dy), 1.f);
  const float speed = std::clamp((penalty ? 20.f : 22.f) + power * 14.f, 20.f, 36.f);
  const float t = horiz / speed;
  float vz = (dz + 0.5f * 9.81f * t * t) / t;
  if (!penalty && horiz > 15.f)  // a little lift over the wall
    vz += std::clamp((horiz - 15.f) * 0.08f, 0.2f, 1.1f);
  s.spin = -c * toward * 24.f;
  // Curl: Ball::CalculatePrediction adds a sideways acceleration |v|^ x (-spin z) * 10 * 0.001 *
  // 30 * sin(|v|/70 * 0.94 pi)^2.6. With spin = -c * toward * 24 the ball bends towards
  // -y * c whichever goal is attacked. Start the flight about 70 % of that bend the other
  // way, so a curled shot bends INTO the aim instead of 1-2 m wide (the spin decays in flight).
  const float swerve = std::pow(std::sin(std::clamp(speed / 70.f, 0.f, 1.f) * 3.14159265f * 0.94f),
                                2.6f) * 30.f;
  const float accel = swerve * std::fabs(s.spin) * 0.001f * 10.f;
  const float bend = 0.5f * accel * t * t * 0.7f;  // metres
  const float aimDy = dy + c * bend;              // the ball drifts by -c * bend
  const float aimLen = std::max(std::sqrt(dx * dx + aimDy * aimDy), 1.f);
  s.vx = dx / aimLen * speed;
  s.vy = aimDy / aimLen * speed;
  s.vz = std::clamp(vz, 0.5f, 14.5f);
  s.flightTime = std::fabs(dx) / std::max(std::fabs(s.vx), 1.f);
  s.drift = -c * bend;
  return s;
}

// The wave guide: kPathPoints points (x, y, z) of the flight from the ball to the goal line -
// the launch velocity, gravity and the curl drift (growing with the square of time, as the
// Magnus push does). It ends on the aimed point; the drawn flight ignores air drag.
constexpr int kPathPoints = 24;
inline void SwipeShotPath(const SwipeShot& s, float ballX, float ballY, float ballZ,
                          std::array<float, 3 * kPathPoints>& out) {
  const float T = std::max(s.flightTime, 0.05f);
  // Height through the aimed point (the launch adds a little lift that drag takes back).
  const float vz = (s.targetZ - ballZ + 0.5f * 9.81f * T * T) / T;
  for (int i = 0; i < kPathPoints; i++) {
    const float u = float(i) / float(kPathPoints - 1), t = u * T;
    out[i * 3] = ballX + s.vx * t;
    out[i * 3 + 1] = ballY + s.vy * t + s.drift * u * u;
    out[i * 3 + 2] = std::max(0.05f, ballZ + vz * t - 0.5f * 9.81f * t * t);
  }
}

// Shot outcome from the ball state (pitch metres). Called every tick while the ball flies.
// keeperTouched / wallTouched come from the last-touch bookkeeping of the engine.
inline ShotResult ClassifyBall(float x, float y, float z, float goalX, float pitchHalfW,
                               float pitchHalfH, float goalHalfWidth, float goalHeight,
                               bool keeperTouched, bool wallTouched, bool settled) {
  const bool overGoalLine = std::fabs(x) > pitchHalfW + 0.11f && x * goalX > 0.f;
  if (overGoalLine && std::fabs(y) < goalHalfWidth && z < goalHeight)
    return ShotResult::Goal;
  if (keeperTouched && (overGoalLine || settled || std::fabs(y) > pitchHalfH))
    return ShotResult::Saved;
  if (overGoalLine || std::fabs(y) > pitchHalfH + 0.11f || std::fabs(x) > pitchHalfW + 0.11f)
    return keeperTouched ? ShotResult::Saved : (wallTouched ? ShotResult::Wall : ShotResult::Missed);
  if (settled)
    return keeperTouched ? ShotResult::Saved : (wallTouched ? ShotResult::Wall : ShotResult::Missed);
  return ShotResult::None;
}

// Real-world slalom & turn-gate training cone layout for Dribbling drill (in pitch meters).
inline const std::array<ConePos, 10>& GetDribbleCones() {
  static const std::array<ConePos, 10> kCones = {{
      {6.0f, 0.0f},   {10.5f, 2.2f},  {15.0f, -2.2f}, {19.5f, 2.2f},  {24.0f, -2.2f},
      {28.5f, 1.8f},  {33.0f, -1.8f}, {37.5f, 0.0f},  {41.0f, 3.0f},  {41.0f, -3.0f},
  }};
  return kCones;
}

// Passing-school rondo/triangle marker coordinates (in pitch meters).
inline const std::array<ConePos, 6>& GetPassingSchoolMarkers() {
  static const std::array<ConePos, 6> kMarkers = {{
      {-6.0f, -5.0f}, {2.0f, -8.5f},  {10.0f, -4.5f},
      {10.0f, 4.5f},  {2.0f, 8.5f},   {-6.0f, 5.0f},
  }};
  return kMarkers;
}

}  // namespace training
}  // namespace ufg
