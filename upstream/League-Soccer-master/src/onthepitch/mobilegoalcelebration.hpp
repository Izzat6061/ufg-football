// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "base/math/vector3.hpp"
#include "base/math/quaternion.hpp"
#include "importedgoaldata.hpp"
#include "farrukhgoaldata.hpp"
#include "abdujabborovgoaldata.hpp"
#include "israilovgoaldata.hpp"
#include "cmugoaldata.hpp"
#include <cstdlib>
#include <string>
namespace ufg {
using blunted::Vector3;
using blunted::Quaternion;
constexpr float GoalPi = 3.14159265358979323846f;
constexpr int GoalActorCount = 1;
constexpr unsigned long GoalStart = 600, GoalClipStart = 950;
constexpr unsigned long GoalClipFinish = GoalClipStart + ImportedGoalDuration;
constexpr unsigned long GoalWipeStart = GoalClipFinish + 100, GoalEnd = GoalWipeStart + 380;
inline float GoalEase(float a, float b, float x) {
  float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
  return t * t * (3 - 2 * t);
}
inline Vector3 GoalMix(Vector3 a, Vector3 b, float f) {
  return a * (1 - f) + b * f;
}
inline float GoalFacing(Vector3 v) {
  return std::atan2(v.coords[0], -v.coords[1]);
}
inline float GoalDot(Vector3 a, Vector3 b) {
  return a.coords[0] * b.coords[0] + a.coords[1] * b.coords[1] + a.coords[2] * b.coords[2];
}
inline Vector3 GoalCross(Vector3 a, Vector3 b) {
  return Vector3(a.coords[1] * b.coords[2] - a.coords[2] * b.coords[1],
                 a.coords[2] * b.coords[0] - a.coords[0] * b.coords[2],
                 a.coords[0] * b.coords[1] - a.coords[1] * b.coords[0]);
}
// Personal clips use the same render-only rig path, with their own full duration.
inline int GoalStyleForModel(const std::string& model) {
  return model == "farrukh" ? 1 : model == "abdujabborov" ? 2 : model == "israilov" ? 3 : 0;
}
// 2027.17: styles 4.. are the generic celebrations (tools/mocap/cmu_celebrations.py) for
// every player without a personal clip; style 0 (the earlier clap clip) is no longer chosen.
constexpr int GenericGoalStyleFirst = 4;
inline bool IsGenericGoalStyle(int style) {
  return style >= GenericGoalStyleFirst && style < GenericGoalStyleFirst + CmuGoalCount;
}
inline int GenericGoalStyle(unsigned seed) {
  // UFG_GOAL_STYLE=<0..CmuGoalCount-1> pins one celebration (checks on the PC preview).
  if (const char* pinned = std::getenv("UFG_GOAL_STYLE"))
    return GenericGoalStyleFirst + std::abs(std::atoi(pinned)) % CmuGoalCount;
  seed ^= seed >> 13;
  seed *= 2654435761u;
  return GenericGoalStyleFirst + int((seed >> 7) % unsigned(CmuGoalCount));
}
inline unsigned long GoalStyleDuration(int style) {
  if (IsGenericGoalStyle(style))
    return CmuGoalDuration[style - GenericGoalStyleFirst];
  return style == 1 ? 5700ul : style == 2 ? 3767ul : style == 3 ? 2167ul : ImportedGoalDuration;
}
inline unsigned GoalStyleFrames(int style) {
  if (IsGenericGoalStyle(style))
    return CmuGoalFrames[style - GenericGoalStyleFirst];
  return style == 1   ? FarrukhGoalFrames
         : style == 2 ? AbdujabborovGoalFrames
         : style == 3 ? IsrailovGoalFrames
                      : ImportedGoalFrames;
}
inline const ImportedGoalFrame* GoalStyleData(int style) {
  if (IsGenericGoalStyle(style))
    return CmuGoalData[style - GenericGoalStyleFirst];
  return style == 1   ? FarrukhGoalData
         : style == 2 ? AbdujabborovGoalData
         : style == 3 ? IsrailovGoalData
                      : ImportedGoalData;
}
// 2027.24: the captured clip starts 0.3 s after the goal stage opens. Before, styles > 0 first
// ran the scorer 6.6 m with the game's run animation stretched over a code-driven distance
// (2.6 s) - the limbs cycled fast and mechanically ("a robot"). Now only motion capture plays.
constexpr unsigned long GoalBlendIn = 300;
inline unsigned long GoalStyleStart(int style) {
  return style > 0 ? GoalStart + GoalBlendIn : GoalClipStart;
}
inline unsigned long GoalStyleWipe(int style) {
  return GoalStyleStart(style) + GoalStyleDuration(style) + 100;
}
inline unsigned long GoalStyleEnd(int style) {
  return GoalStyleWipe(style) + 380;
}
inline int GoalShot(unsigned long t, int style = 0) {
  return t >= GoalStart && t < GoalStyleEnd(style) ? 1 : 0;
}
inline bool GoalReplayDue(unsigned long t, bool skip, bool paused, int style = 0) {
  return !paused && t >= GoalStart && (t >= GoalStyleEnd(style) || skip);
}
struct GoalActor {
  int id = -1, team = -1;
  bool keeper = false;
  Vector3 position = Vector3(0);
  float height = 1.85f;
  int clip = 0;
};
struct GoalScene {
  unsigned long serial = 0;
  bool ready = false;
  std::array<GoalActor, GoalActorCount> actors{};
  Vector3 landing = Vector3(0), run = Vector3(1, 0, 0);
};
inline GoalScene BuildGoalScene(unsigned long serial, int scoringTeam, int heroID, int scoringSide,
                                const std::vector<GoalActor>& players, float halfLength = 52.5f,
                                float halfWidth = 34.f) {
  GoalScene s;
  s.serial = serial;
  for (const auto& p : players)
    if (p.id == heroID && p.team == scoringTeam)
      s.actors[0] = p;
  if (s.actors[0].id < 0)
    for (const auto& p : players)
      if (p.team == scoringTeam && !p.keeper &&
          (s.actors[0].id < 0 ||
           p.position.coords[0] * -scoringSide > s.actors[0].position.coords[0] * -scoringSide))
        s.actors[0] = p;
  if (s.actors[0].id < 0)
    return s;
  auto& hero = s.actors[0];
  const float flank = hero.position.coords[1] < 0 ? -1.f : 1.f;
  s.run = Vector3(-scoringSide * .5f, flank, 0).GetNormalized();
  // A render-only corner stage: a short, slow jog rather than sprinting across the pitch.
  s.landing = Vector3(-scoringSide * (halfLength - 5.5f), flank * (halfWidth - 5.5f), 0);
  hero.position = s.landing;  // 2027.24: no code-driven jog to the corner
  s.ready = true;
  return s;
}
enum GoalBone {
  GoalBody,
  GoalMiddle,
  GoalNeck,
  GoalLeftShoulder,
  GoalRightShoulder,
  GoalLeftElbow,
  GoalRightElbow,
  GoalLeftThigh,
  GoalRightThigh,
  GoalLeftKnee,
  GoalRightKnee,
  GoalLeftAnkle,
  GoalRightAnkle,
  GoalBoneCount
};
inline const char* GoalBoneName(int bone) {
  static const char* names[] = {"body",           "middle",     "neck",        "left_shoulder",
                                "right_shoulder", "left_elbow", "right_elbow", "left_thigh",
                                "right_thigh",    "left_knee",  "right_knee",  "left_ankle",
                                "right_ankle"};
  return names[bone];
}
struct GoalPose {
  bool active = false;
  Vector3 position = Vector3(0);
  float angle = 0, blend = 0, baseSpeed = 0, gaitDistance = 0, pelvis = 0;
  int supportFoot = -1;  // -1 native gait/air, 0 both, 1 left, 2 right
  bool plantLegs = false;
  std::array<Vector3, 2> footTargets{};
  std::array<float, 2> footYaw{};
  std::array<Vector3, GoalBoneCount> rotations{};
  std::array<float, GoalBoneCount> weights{};
  std::array<Quaternion, GoalBoneCount> orientations{};
  std::array<Vector3, GoalBoneCount> jointOffsets{};
  void bone(int b, float x, float y = 0, float z = 0, float weight = 1) {
    rotations[b] = Vector3(x, y, z);
    weights[b] = weight;
  }
};
inline Vector3 GoalLocalAngles(const Quaternion& q) {
  const auto a = q * Vector3(1, 0, 0), b = q * Vector3(0, 1, 0), c = q * Vector3(0, 0, 1);
  return Vector3(std::atan2(-c.coords[1], b.coords[1]), std::atan2(-a.coords[2], a.coords[0]),
                 std::asin(std::clamp(a.coords[1], -1.f, 1.f)));
}
// The imported clip is sampled once, at its original 30Hz cadence, with
// continuous quaternion interpolation at the render rate. No SIUU branch.
inline GoalPose SampleGoalPose(const GoalScene& s, int actor, unsigned long ms) {
  GoalPose p;
  if (!s.ready || actor != 0 || s.actors[0].id < 0)
    return p;
  const int style = s.actors[0].clip;
  if (!GoalShot(ms, style))
    return p;
  const auto start = GoalStyleStart(style), duration = GoalStyleDuration(style);
  const unsigned count = GoalStyleFrames(style);
  const auto* data = GoalStyleData(style);
  p.active = true;
  p.blend = GoalEase(float(GoalStart), float(start), float(ms));
  const auto elapsed = ms > start ? std::min(ms - start, duration) : 0ul;
  const float frame = float(elapsed) * float(count - 1) / float(duration);
  const unsigned a = std::min(unsigned(frame), count - 1), b = std::min(a + 1, count - 1);
  const float f = frame - float(a);
  Vector3 root;
  for (int k = 0; k < 3; k++)
    root.coords[k] = data[a].root[k] * (1 - f) + data[b].root[k] * f;
  p.angle = GoalFacing(s.run);
  p.position = s.landing + root.Get2D().GetRotated2D(p.angle);
  p.pelvis = root.coords[2];
  for (int i = 0; i < GoalBoneCount; i++) {
    const auto* x = data[a].q[i];
    const auto* y = data[b].q[i];
    Quaternion from(x[0], x[1], x[2], x[3]), to(y[0], y[1], y[2], y[3]);
    from.MakeSameNeighborhood(to);
    p.orientations[i] = from.GetSlerped(f, to).GetNormalized();
    p.weights[i] = 1;
    // Slerp can overshoot an Euler bound between two individually valid keys.
    // Clamp only that tiny interpolation overshoot, using the rig's Y*Z*X order.
    if (i == GoalLeftShoulder || i == GoalRightShoulder || i == GoalMiddle) {
      auto a = GoalLocalAngles(p.orientations[i]);
      const auto old = a;
      if (i == GoalMiddle) {
        a.coords[0] = std::clamp(a.coords[0], -.26f, .26f);
        a.coords[1] = std::clamp(a.coords[1], -.18f, .18f);
      } else
        a.coords[2] = std::clamp(a.coords[2], -.42f, .42f);
      if ((a - old).GetLength() > .000001f)
        p.orientations[i].SetAngles(a.coords[0], a.coords[1], a.coords[2]);
    }
    for (int k = 0; k < 3; k++)
      p.jointOffsets[i].coords[k] = data[a].offsets[i][k] * (1 - f) + data[b].offsets[i][k] * f;
  }
  return p;
}
inline Quaternion GoalRotationBetween(Vector3 from, Vector3 to) {
  from = from.GetNormalized(Vector3(0, 0, -1));
  to = to.GetNormalized(from);
  const float d = std::clamp(GoalDot(from, to), -1.f, 1.f);
  Quaternion q;
  if (d > .99999f)
    return q;
  auto axis = GoalCross(from, to);
  if (axis.GetLength() < .0001f)
    axis = GoalCross(from, std::fabs(from.coords[2]) < .8f ? Vector3(0, 0, 1) : Vector3(1, 0, 0));
  q.SetAngleAxis(std::acos(d), axis.GetNormalized());
  return q;
}
struct GoalArmSolution {
  Quaternion shoulder, elbow;
  Vector3 joint = Vector3(0), hand = Vector3(0);
};
inline GoalArmSolution SolveGoalArm(Vector3 shoulderPosition, Quaternion parentWorld,
                                    Quaternion shoulderLocal, Quaternion elbowLocal,
                                    Vector3 elbowOffset, float upperLength, float lowerLength,
                                    Vector3 handTarget, Vector3 pole,
                                    Vector3 lowerOffset = Vector3(0, 0, -1)) {
  GoalArmSolution r;
  const auto n = (handTarget - shoulderPosition).GetNormalized(Vector3(0, -1, 0));
  const float d = std::clamp((handTarget - shoulderPosition).GetLength(), .08f,
                             upperLength + lowerLength - .008f);
  const float along = (upperLength * upperLength - lowerLength * lowerLength + d * d) / (2 * d);
  auto bend = pole - n * GoalDot(pole, n);
  if (bend.GetLength() < .0001f)
    bend = GoalCross(n, std::fabs(n.coords[2]) < .8f ? Vector3(0, 0, 1) : Vector3(1, 0, 0));
  bend = bend.GetNormalized();
  r.hand = shoulderPosition + n * d;
  r.joint = shoulderPosition + n * along +
            bend * std::sqrt(std::max(0.f, upperLength * upperLength - along * along));
  const auto oldUpper = parentWorld * shoulderLocal;
  const auto newUpper =
      (GoalRotationBetween(oldUpper * elbowOffset, r.joint - shoulderPosition) * oldUpper)
          .GetNormalized();
  r.shoulder = (parentWorld.GetInverse() * newUpper).GetNormalized();
  const auto oldElbow = newUpper * elbowLocal;
  const auto newElbow =
      (GoalRotationBetween(oldElbow * lowerOffset, r.hand - r.joint) * oldElbow).GetNormalized();
  r.elbow = (newUpper.GetInverse() * newElbow).GetNormalized();
  return r;
}
inline unsigned GoalGaitPhase(float distance, float clipTravel, unsigned cycle, unsigned idleTime,
                              bool moving, unsigned strideOffset = 0) {
  return moving && clipTravel > .001f
             ? (unsigned(std::max(0.f, distance) * float(cycle) / clipTravel) + strideOffset) %
                   cycle
             : idleTime % cycle;
}
struct GoalCamera {
  Vector3 position = Vector3(0), focus = Vector3(0);
  float fov = 28.5f, nearCap = .35f;
  int shot = 0;
};
inline GoalCamera SampleGoalCamera(const GoalScene& s, unsigned long ms,
                                   float aspect = 16.f / 9.f) {
  GoalCamera c;
  c.shot = GoalShot(ms, s.actors[0].clip);
  if (!s.ready || !c.shot)
    return c;
  const auto hero = SampleGoalPose(s, 0, ms);
  const auto start = GoalStyleStart(s.actors[0].clip);
  const float progress =
      GoalEase(float(start), float(start + GoalStyleDuration(s.actors[0].clip)), float(ms));
  const float angle = hero.angle + .22f - .32f * progress;
  // Generic celebrations raise the arms above the head: a little further back, so the hands
  // stay in the frame.
  const bool generic = IsGenericGoalStyle(s.actors[0].clip);
  const float distance =
      (generic ? 7.4f : 6.f) * std::max(1.f, 1.55f / std::clamp(aspect, 1.25f, 3.2f));
  c.focus = hero.position + Vector3(0, 0, generic ? 1.32f : 1.25f);
  c.position = (s.actors[0].clip > 0 ? s.landing : hero.position) +
               Vector3(0, -1, 0).GetRotated2D(angle) * distance + Vector3(0, 0, 1.42f);
  c.fov = 31.f;
  return c;
}
}
