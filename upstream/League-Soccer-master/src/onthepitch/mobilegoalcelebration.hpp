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
#include "goalrunindata.hpp"
#include <cstdlib>
#include <string>
namespace ufg {
using blunted::Vector3;
using blunted::Quaternion;
constexpr float GoalPi = 3.14159265358979323846f;
// 2027.54: the scorer and the team mates who run in after him (2027.56: up to four).
constexpr int GoalActorCount = 5;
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
// Length of the captured clip itself.
inline unsigned long GoalClipLength(int style) {
  if (IsGenericGoalStyle(style))
    return CmuGoalDuration[style - GenericGoalStyleFirst];
  return style == 1 ? 5700ul : style == 2 ? 3767ul : style == 3 ? 2167ul : ImportedGoalDuration;
}
// 2027.54: a short clip (the jump, a back flip: 2.2 s) goes over into applause to the stand, so
// every celebration has time for its shots.
constexpr unsigned long GoalShortest = 4600, GoalTailBlend = 420;
constexpr int GoalClapClip = 1;  // cmugoaldata.hpp: happy_clap
inline bool GoalHasTail(int style) {
  return style > 0 && GoalClipLength(style) + 600 < GoalShortest;
}
inline unsigned long GoalStyleDuration(int style) {
  return GoalHasTail(style) ? GoalShortest : GoalClipLength(style);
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
// 2027.54: the scorer first runs to the stand: captured strides and a captured stop
// (goalrunindata.hpp, the root of the take carries the distance). The celebration fades in over
// the last GoalBlendIn of it. (2027.24 had removed an earlier run-in made of a run cycle
// stretched over a code-driven distance; between, the scorer simply stood in the corner.)
constexpr unsigned long GoalBlendIn = 360;
constexpr unsigned long GoalRunInFrom = 270;  // the cut comes in the middle of a stride
inline unsigned long GoalStyleStart(int style) {
  return style > 0 ? GoalStart + GoalRunInDuration - GoalRunInFrom - GoalBlendIn : GoalClipStart;
}
inline unsigned long GoalStyleWipe(int style) {
  return GoalStyleStart(style) + GoalStyleDuration(style) + 100;
}
inline unsigned long GoalStyleEnd(int style) {
  return GoalStyleWipe(style) + 380;
}
// 2027.54: the shots of the scene (0 = none). Every change is a hard cut:
//   1 the run-in on a long lens from the corner, 2 a low camera going round him, 3 his face,
//   4 the crane from the pitch with the team mates and the stand behind them.
inline int GoalShot(unsigned long t, int style = 0) {
  if (t < GoalStart || t >= GoalStyleEnd(style))
    return 0;
  if (style <= 0)
    return 1;
  const unsigned long start = GoalStyleStart(style), length = GoalStyleDuration(style);
  if (t < start + 160)
    return 1;
  const float part = float(t - start) / float(length);
  return part < .40f ? 2 : part < .66f ? 3 : 4;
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
  bool film = false;  // the trailer: its last camera stands in front of them, not behind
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
  const Vector3 scorerSpot = hero.position;
  s.run = Vector3(-scoringSide * .5f, flank, 0).GetNormalized();
  // A render-only corner stage: a short, slow jog rather than sprinting across the pitch.
  s.landing = Vector3(-scoringSide * (halfLength - 5.5f), flank * (halfWidth - 5.5f), 0);
  hero.position = s.landing;
  s.ready = true;
  if (hero.clip > 0) {
    // The nearest team mates come to him.
    std::vector<GoalActor> mates;
    for (const auto& p : players)
      if (p.team == scoringTeam && p.id != hero.id && !p.keeper)
        mates.push_back(p);
    const Vector3 from = scorerSpot;
    std::sort(mates.begin(), mates.end(), [&](const GoalActor& a, const GoalActor& b) {
      const float da = (a.position - from).GetLength(), db = (b.position - from).GetLength();
      return da != db ? da < db : a.id < b.id;
    });
    for (int i = 1; i < GoalActorCount && i <= int(mates.size()); i++) {
      s.actors[i] = mates[i - 1];
      s.actors[i].clip = hero.clip;
    }
  }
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
  Vector3 approach = Vector3(0);  // what is left of the run-in to the landing spot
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
// 2027.55 the pose of a take at a fractional key. The keys are 33 ms apart; straight lines between
// them change speed at every key, which reads as a slight mechanical tick in slow gestures. The
// pose is the weighted mean of a short window (about +-45 ms) round the moment, so speed changes
// smoothly and hands ease into and out of every move; the timing of the take stays the same.
struct GoalKeys {
  Vector3 root = Vector3(0);
  std::array<Quaternion, GoalBoneCount> orientations{};
  std::array<Vector3, GoalBoneCount> offsets{};
};
inline GoalKeys SampleGoalKeys(const ImportedGoalFrame* data, unsigned count, float frame) {
  static constexpr float at[] = {-1.4f, -.7f, 0.f, .7f, 1.4f}, weight[] = {.10f, .24f, .32f, .24f, .10f};
  GoalKeys r;
  const float last = float(count - 1);
  frame = std::clamp(frame, 0.f, last);
  std::array<std::array<float, 4>, GoalBoneCount> sum{};
  for (int s = 0; s < 5; s++) {
    const float x = std::clamp(frame + at[s], 0.f, last), w = weight[s];
    const unsigned a = std::min(unsigned(x), count - 1), b = std::min(a + 1, count - 1);
    const float f = x - float(a);
    for (int k = 0; k < 3; k++)
      r.root.coords[k] += w * (data[a].root[k] * (1 - f) + data[b].root[k] * f);
    for (int i = 0; i < GoalBoneCount; i++) {
      const auto* from = data[a].q[i];
      const auto* to = data[b].q[i];
      float d = 0, q[4];
      for (int k = 0; k < 4; k++) d += from[k] * to[k];
      for (int k = 0; k < 4; k++) q[k] = from[k] * (1 - f) + (d < 0 ? -to[k] : to[k]) * f;
      float e = 0;
      for (int k = 0; k < 4; k++) e += q[k] * sum[i][k];
      for (int k = 0; k < 4; k++) sum[i][k] += (e < 0 ? -w : w) * q[k];
      for (int k = 0; k < 3; k++)
        r.offsets[i].coords[k] += w * (data[a].offsets[i][k] * (1 - f) + data[b].offsets[i][k] * f);
    }
  }
  for (int i = 0; i < GoalBoneCount; i++)
    r.orientations[i] = Quaternion(sum[i][0], sum[i][1], sum[i][2], sum[i][3]).GetNormalized();
  return r;
}
// Out of breath after the run: the chest works, the head stays level.
inline void GoalBreath(std::array<Quaternion, GoalBoneCount>& q, float ms, float depth, float phase) {
  const float b = depth * std::sin(ms * .001f * 2.f * GoalPi * .62f + phase);
  Quaternion chest, head;
  chest.SetAngleAxis(b, Vector3(1, 0, 0));
  head.SetAngleAxis(-.8f * b, Vector3(1, 0, 0));
  q[GoalMiddle] = (chest * q[GoalMiddle]).GetNormalized();
  q[GoalNeck] = (head * q[GoalNeck]).GetNormalized();
}
// One captured track at a time (ms from its start) in its own frame: position = the root.
inline GoalPose SampleGoalTrack(const ImportedGoalFrame* data, unsigned count,
                                unsigned long duration, float ms) {
  GoalPose p;
  p.active = true;
  p.blend = 1;
  const auto keys = SampleGoalKeys(
      data, count, std::clamp(ms, 0.f, float(duration)) * float(count - 1) / float(duration));
  p.position = keys.root.Get2D();
  p.pelvis = keys.root.coords[2];
  p.orientations = keys.orientations;
  p.jointOffsets = keys.offsets;
  p.weights.fill(1);
  return p;
}
inline GoalPose BlendGoalTracks(GoalPose a, const GoalPose& b, float w) {
  a.position = GoalMix(a.position, b.position, w);
  a.pelvis = a.pelvis * (1 - w) + b.pelvis * w;
  for (int i = 0; i < GoalBoneCount; i++) {
    Quaternion from = a.orientations[i];
    from.MakeSameNeighborhood(b.orientations[i]);
    a.orientations[i] = from.GetSlerped(w, b.orientations[i]).GetNormalized();
    a.jointOffsets[i] = GoalMix(a.jointOffsets[i], b.jointOffsets[i], w);
  }
  return a;
}
// Where the team mates stop around the scorer (metres to the side of the crane camera, behind
// him), when they get there after the celebration has begun, and the clip they join in with. The
// places keep his face free in every shot and leave an arm's length between raised hands.
constexpr unsigned long GoalMateBlend = 780;  // out of the braking crouch early
struct GoalMateCue {
  float aside, behind;
  long arrives;
  int clip;
  float offset;
};
inline constexpr GoalMateCue GoalFilmMate = {1.90f, 1.35f, 2350, 0, 500.f};  // the fourth one there
inline constexpr GoalMateCue GoalMates[GoalActorCount - 1] = {
    {-1.45f, .95f, 900, 1, 300.f}, {1.95f, .05f, 1500, 1, 2300.f}, {-.45f, 2.05f, 2050, 0, 1500.f},
    {1.30f, 1.75f, 2500, 0, 500.f}};
// Which side the cameras work from; changes from goal to goal.
inline float GoalCameraSide(const GoalScene& s) {
  return s.serial / 100 % 2 ? 1.f : -1.f;
}
inline GoalPose SampleGoalMate(const GoalScene& s, int actor, unsigned long ms) {
  GoalPose p;
  const int style = s.actors[0].clip;
  if (style <= 0 || s.actors[actor].id < 0 || !GoalShot(ms, style))
    return p;
  const GoalMateCue& cue = s.film && actor == 4 ? GoalFilmMate : GoalMates[actor - 1];
  const Vector3 forward = s.run, left(-s.run.coords[1], s.run.coords[0], 0);
  const Vector3 spot = s.landing + left * (cue.aside * GoalCameraSide(s)) - forward * cue.behind;
  // He runs straight at the scorer and stops at his own distance.
  const Vector3 run = (s.landing - spot).GetNormalized(forward);
  const float arrival = float(GoalStyleStart(style)) + float(cue.arrives);
  const float into = float(ms) - (arrival - float(GoalRunInDuration));
  if (into < 0) {  // still far away: out of every shot, on the first stride
    p = SampleGoalTrack(GoalRunInData, GoalRunInFrames, GoalRunInDuration, 0.f);
  } else {
    p = SampleGoalTrack(GoalRunInData, GoalRunInFrames, GoalRunInDuration, into);
    const float since = into - float(GoalRunInDuration) + float(GoalMateBlend);
    if (since > 0) {
      const auto count = CmuGoalFrames[cue.clip];
      const auto length = CmuGoalDuration[cue.clip];
      // Round the clip there and back: no jump at its end, and he slows down before he turns round.
      const float span = float(length) - cue.offset, ease = 260.f;
      const float at = std::fmod(since, 2 * span), there = at < span ? at : 2 * span - at;
      const float edge = std::min(there, span - there);
      const float eased = edge < ease && since > ease ? edge * edge / (2 * ease) + ease / 2 : edge;
      auto cheer = SampleGoalTrack(CmuGoalData[cue.clip], count, length,
                                   cue.offset + (there < span / 2 ? eased : span - eased));
      GoalBreath(cheer.orientations, since, .018f, float(actor) * 1.9f);
      cheer.position = Vector3(0);
      p = BlendGoalTracks(p, cheer, GoalEase(0, float(GoalMateBlend), since));
    }
  }
  p.angle = GoalFacing(run);
  p.position = spot + p.position.GetRotated2D(p.angle);
  return p;
}
// The imported clip is sampled once, at its original 30Hz cadence, with
// continuous quaternion interpolation at the render rate. No SIUU branch.
inline GoalPose SampleGoalPose(const GoalScene& s, int actor, unsigned long ms) {
  GoalPose p;
  if (!s.ready || actor < 0 || actor >= GoalActorCount || s.actors[0].id < 0)
    return p;
  if (actor > 0)
    return SampleGoalMate(s, actor, ms);
  const int style = s.actors[0].clip;
  if (!GoalShot(ms, style))
    return p;
  const auto start = GoalStyleStart(style), duration = GoalClipLength(style);
  const unsigned count = GoalStyleFrames(style);
  const auto* data = GoalStyleData(style);
  p.active = true;
  p.blend = GoalEase(float(GoalStart), float(start), float(ms));
  const auto elapsed = ms > start ? std::min(ms - start, duration) : 0ul;
  const float frame = float(elapsed) * float(count - 1) / float(duration);
  auto keys = SampleGoalKeys(data, count, frame);
  if (style > 0 && ms > start)
    GoalBreath(keys.orientations, float(ms - start), .020f * GoalEase(0, 600, float(ms - start)), 0);
  p.angle = GoalFacing(s.run);
  p.position = s.landing + keys.root.Get2D().GetRotated2D(p.angle);
  p.pelvis = keys.root.coords[2];
  p.jointOffsets = keys.offsets;
  for (int i = 0; i < GoalBoneCount; i++) {
    p.orientations[i] = keys.orientations[i];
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
  }
  if (style <= 0)
    return p;
  p.blend = 1;
  if (GoalHasTail(style) && elapsed + GoalTailBlend > duration) {
    const float since = float(ms - start) - float(duration - GoalTailBlend);
    auto clap = SampleGoalTrack(CmuGoalData[GoalClapClip], CmuGoalFrames[GoalClapClip],
                                CmuGoalDuration[GoalClapClip], since);
    const Vector3 spot = p.position;
    p.position = Vector3(0);
    clap.position = Vector3(0);
    p = BlendGoalTracks(p, clap, GoalEase(0, float(GoalTailBlend), since));
    p.position = spot;
  }
  const float into = float(ms) - float(GoalStart) + float(GoalRunInFrom);
  if (into < float(GoalRunInDuration)) {
    // Running in: the take's own distance, then its stop, the celebration fading in at the end.
    auto run = SampleGoalTrack(GoalRunInData, GoalRunInFrames, GoalRunInDuration, into);
    const auto before =
        SampleGoalTrack(GoalRunInData, GoalRunInFrames, GoalRunInDuration, into - 100.f);
    const float speed = (run.position - before.position).GetLength() * 10.f;
    const Vector3 travelled = run.position - Vector3(GoalRunInData[0].root[0],
                                                     GoalRunInData[0].root[1], 0);
    const float angle = GoalFacing(s.run);
    run.position = s.landing + run.position.GetRotated2D(angle);
    const float w = ms < start ? 0.f : GoalEase(0, float(GoalBlendIn), float(ms - start));
    const Vector3 approach = (run.position - s.landing) * (1 - w);
    run = BlendGoalTracks(run, p, w);
    run.angle = angle;
    run.approach = approach;
    run.baseSpeed = speed;
    run.gaitDistance = travelled.GetLength();
    return run;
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
  const int style = s.actors[0].clip;
  const auto start = GoalStyleStart(style);
  if (style > 0) {
    // 2027.54: directed like a broadcast. Angles are measured at the scorer from the way he faces
    // (the stand); the side of the camera changes with the goal.
    const Vector3 f = s.run;
    const float side = GoalCameraSide(s);
    const float t = float(ms) * .001f;
    // The hand-held life of a real operator: slow drift, no shake.
    const Vector3 drift(.030f * std::sin(t * 1.7f) + .012f * std::sin(t * 4.1f),
                        .026f * std::cos(t * 1.3f), .018f * std::sin(t * 2.3f + 1.f));
    const float wide = std::max(1.f, 1.6f / std::clamp(aspect, 1.25f, 3.2f));
    const auto part = [&](int shot) {  // progress 0..1 inside a shot
      unsigned long a = ms, b = ms;
      while (a > GoalStart && GoalShot(a - 10, style) == shot)
        a -= 10;
      while (GoalShot(b + 10, style) == shot)
        b += 10;
      return b > a ? float(ms - a) / float(b - a) : 0.f;
    };
    const float k = part(c.shot), soft = k * k * (3 - 2 * k);
    // The operator is a little behind the player's movement.
    const auto late = SampleGoalPose(s, 0, ms > GoalStart + 120 ? ms - 120 : GoalStart);
    if (c.shot == 1) {
      c.position = s.landing + f.GetRotated2D(side * .20f) * 7.1f + Vector3(0, 0, .85f);
      c.focus = late.position + Vector3(0, 0, 1.12f);
      const float away = (c.focus - c.position).GetLength();
      // The long lens keeps him the same size while he comes closer.
      c.fov = 2 * std::atan(1.32f * wide / away) * 180.f / GoalPi;
    } else if (c.shot == 2) {
      c.position = s.landing + f.GetRotated2D(side * (.62f - .58f * soft)) * (4.7f - .5f * soft) +
                   Vector3(0, 0, .72f + .16f * soft);
      c.focus = GoalMix(s.landing, late.position, .8f) + Vector3(0, 0, 1.36f);
      c.fov = 32.f * wide;
    } else if (c.shot == 3) {
      c.position = s.landing + f.GetRotated2D(-side * (.55f - .12f * soft)) * 6.6f +
                   Vector3(0, 0, 1.52f);
      c.focus = GoalMix(s.landing, late.position, .8f) + Vector3(0, 0, 1.54f);
      c.fov = (10.2f - 1.4f * soft) * wide;
    } else {
      c.position = s.landing + f.GetRotated2D(side * (1.95f + .30f * soft)) * (6.2f + .9f * soft) +
                   Vector3(0, 0, 1.15f + 1.5f * soft);
      c.focus = s.landing + f * (.1f + .55f * soft) + Vector3(0, 0, 1.30f + .45f * soft);
      c.fov = 35.f;
    }
    c.position += drift;
    c.focus += drift * .4f;
    return c;
  }
  const float progress =
      GoalEase(float(start), float(start + GoalStyleDuration(style)), float(ms));
  const float angle = hero.angle + .22f - .32f * progress;
  const float distance = 6.f * std::max(1.f, 1.55f / std::clamp(aspect, 1.25f, 3.2f));
  c.focus = hero.position + Vector3(0, 0, 1.25f);
  c.position = hero.position + Vector3(0, -1, 0).GetRotated2D(angle) * distance +
               Vector3(0, 0, 1.42f);
  c.fov = 31.f;
  return c;
}
}
