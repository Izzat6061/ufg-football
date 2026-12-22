// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-18.
#undef NDEBUG
#include "onthepitch/mobilegoalcelebration.hpp"
#include "base/math/matrix4.hpp"
#include "base/log.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#define CHECK(x)                                                         \
  do {                                                                   \
    if (!(x)) {                                                          \
      std::fprintf(stderr, "FAILED %s:%d %s\n", __FILE__, __LINE__, #x); \
      std::exit(1);                                                      \
    }                                                                    \
  } while (false)
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& s) {
  std::fprintf(stderr, "%s\n", s.c_str());
  std::exit(1);
}
}
using namespace ufg;
static constexpr int parents[] = {-1, 0, 1, 1, 1, 3, 4, 0, 0, 7, 8, 9, 10};
static void project(const GoalCamera& c, Vector3 target, float aspect) {
  const auto d = c.focus - c.position;
  const float pitch = std::atan2(-d.coords[2], d.Get2D().GetLength());
  Quaternion tilt, yaw;
  tilt.SetAngleAxis(.5f * GoalPi - pitch, Vector3(1, 0, 0));
  yaw.SetAngleAxis(std::atan2(-d.coords[0], d.coords[1]), Vector3(0, 0, 1));
  blunted::Matrix4 v, p;
  v.ConstructInverse(c.position, Vector3(1), yaw * tilt);
  p.ConstructProjection(c.fov, aspect, c.nearCap, 220);
  float x, y, z, w;
  (p * v).MultiplyVec4(target.coords[0], target.coords[1], target.coords[2], 1, x, y, z, w);
  CHECK(w > 0 && std::fabs(x / w) < .98f && std::fabs(y / w) < .98f);
}
int main(int argc, char** argv) {
  std::vector<GoalActor> actors{{17, 0, false, Vector3(42, 14, 0), 1.85f},
                                {20, 0, false, Vector3(40, 15, 0), 1.75f},
                                {4, 1, false, Vector3(30, 0, 0), 1.85f}};
  auto scene = BuildGoalScene(1000, 0, 17, -1, actors, 55, 36);
  CHECK(scene.ready && scene.actors[0].id == 17 && GoalActorCount == 5);
  CHECK(ImportedGoalFrames == 300 && ImportedGoalDuration == 9967 &&
        GoalWipeStart > GoalClipFinish && GoalEnd == GoalWipeStart + 380);
  CHECK(!GoalReplayDue(GoalClipFinish, false, false) && !GoalReplayDue(GoalEnd - 1, false, false) &&
        GoalReplayDue(GoalEnd, false, false));
  CHECK(!GoalReplayDue(GoalEnd, false, true) && GoalReplayDue(1000, true, false));
  float maxStep = 0, minimum = 100, maximum = -100;
  std::array<Quaternion, GoalBoneCount> previous{};
  int samples = 0;
  for (unsigned long t = GoalClipStart; t <= GoalClipFinish; t += 10) {
    auto pose = SampleGoalPose(scene, 0, t);
    CHECK(pose.active && pose.blend > .999f);
    Vector3 positions[13];
    Quaternion rotations[13];
    Quaternion heading;
    heading.SetAngleAxis(pose.angle, Vector3(0, 0, 1));
    for (int i = 0; i < 13; i++) {
      CHECK(std::fabs(pose.orientations[i].GetMagnitude() - 1) < .0001f);
      if (i == GoalLeftElbow || i == GoalRightElbow) {
        const auto angles = GoalLocalAngles(pose.orientations[i]);
        const float x = angles.coords[0], y = angles.coords[1], z = angles.coords[2];
        CHECK(x >= -2.051f && x <= -.039f && std::fabs(y) < .001f && std::fabs(z) < .001f);
      }
      if (i == GoalLeftShoulder || i == GoalRightShoulder) {
        const auto angles = GoalLocalAngles(pose.orientations[i]);
        const float x = angles.coords[0], y = angles.coords[1], z = angles.coords[2];
        if (std::fabs(z) > .421f)
          std::fprintf(stderr, "shoulder t %lu bone %d x %.6f y %.6f z %.6f\n", t, i, x, y, z);
        CHECK(std::fabs(z) <= .421f);
      }
      if (i == GoalMiddle) {
        const auto angles = GoalLocalAngles(pose.orientations[i]);
        const float x = angles.coords[0], y = angles.coords[1], z = angles.coords[2];
        CHECK(std::fabs(x) <= .261f && std::fabs(y) <= .181f);
      }
      if (i == GoalLeftElbow || i == GoalRightElbow)
        CHECK((pose.jointOffsets[i] - Vector3(ImportedGoalOffsets[i][0], ImportedGoalOffsets[i][1],
                                              ImportedGoalOffsets[i][2]))
                  .GetLength() < .0001f);
      if (samples) {
        auto q = previous[i];
        q.MakeSameNeighborhood(pose.orientations[i]);
        maxStep = std::max(maxStep, (pose.orientations[i] - q).GetMagnitude());
      }
      previous[i] = pose.orientations[i];
      if (i == 0) {
        positions[i] = pose.position + Vector3(0, 0, pose.pelvis);
        rotations[i] = heading * pose.orientations[i];
      } else {
        positions[i] = positions[parents[i]] + rotations[parents[i]] * pose.jointOffsets[i];
        rotations[i] = rotations[parents[i]] * pose.orientations[i];
      }
    }
    const float foot = std::min(positions[11].coords[2], positions[12].coords[2]);
    minimum = std::min(minimum, foot);
    maximum = std::max(maximum, foot);
    CHECK(foot > .09f && foot < .4f);
    for (float aspect : {4.f / 3.f, 16.f / 9.f, 20.f / 9.f}) {
      auto camera = SampleGoalCamera(scene, t, aspect);
      project(camera, pose.position + Vector3(0, 0, .01f), aspect);
      project(camera, pose.position + Vector3(0, 0, 1.92f * 1.18f), aspect);
    }
    samples++;
  }
  CHECK(maxStep < .45f);
  CHECK(!SampleGoalPose(scene, 1, 1000).active && !SampleGoalPose(scene, 0, GoalEnd).active);
  if (argc > 1 && std::strcmp(argv[1], "--frames") == 0) {
    std::printf("[");
    bool first = true;
    for (unsigned long t :
         {950ul, 1950ul, 2950ul, 3950ul, 4950ul, 5950ul, 6950ul, 8450ul, 10917ul}) {
      auto p = SampleGoalPose(scene, 0, t);
      auto c = SampleGoalCamera(scene, t);
      Quaternion heading;
      heading.SetAngleAxis(p.angle, Vector3(0, 0, 1));
      std::printf(
          "%s{\"t\":%lu,\"camera\":[%f,%f,%f],\"focus\":[%f,%f,%f],\"fov\":%f,\"actors\":[{\"position\":[%f,%f,0],\"angle\":0,\"pelvis\":0,\"nodes\":[",
          first ? "" : ",", t, c.position.coords[0], c.position.coords[1], c.position.coords[2],
          c.focus.coords[0], c.focus.coords[1], c.focus.coords[2], c.fov, p.position.coords[0],
          p.position.coords[1]);
      first = false;
      for (int i = 0; i < 13; i++) {
        auto q = p.orientations[i];
        if (i == 0)
          q = heading * q;
        std::printf("%s[%f,%f,%f,%f,%f,%f,%f]", i ? "," : "", i ? p.jointOffsets[i].coords[0] : 0.f,
                    i ? p.jointOffsets[i].coords[1] : 0.f,
                    i ? p.jointOffsets[i].coords[2] : p.pelvis, q.elements[0], q.elements[1],
                    q.elements[2], q.elements[3]);
      }
      std::printf("]}]}");
    }
    std::puts("]");
    return 0;
  }
  std::printf(
      "PASS imported goal: %d render samples, 300 animation frames / 53 source channels / 13 existing bones; only scorer; full 9967ms motion finishes before wipe/replay; feet %.4f..%.4fm; max 10ms quaternion step %.4f; three aspect ratios.\n",
      samples, minimum, maximum, maxStep);
}
