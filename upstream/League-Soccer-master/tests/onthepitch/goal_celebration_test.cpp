// UFG Football 2027.17: generic goal celebrations (tools/mocap/cmu_celebrations.py).
#include <gtest/gtest.h>

#include <cmath>
#include <cstdlib>
#include <set>
#include <vector>

#include "onthepitch/mobilegoalcelebration.hpp"

namespace {
using namespace ufg;

TEST(GoalCelebrationTest, GenericStylesAreVariedAndInRange) {
  unsetenv("UFG_GOAL_STYLE");
  std::set<int> seen;
  for (unsigned seed = 0; seed < 2000; seed++) {
    const int style = GenericGoalStyle(seed * 977u + 13u);
    ASSERT_TRUE(IsGenericGoalStyle(style));
    seen.insert(style);
  }
  EXPECT_EQ(int(seen.size()), CmuGoalCount);
  EXPECT_FALSE(IsGenericGoalStyle(0));
  EXPECT_FALSE(IsGenericGoalStyle(GoalStyleForModel("farrukh")));
}

TEST(GoalCelebrationTest, ClipsAreWellFormed) {
  for (int k = 0; k < CmuGoalCount; k++) {
    const int style = GenericGoalStyleFirst + k;
    // 2027.54: a short clip goes over into applause, so every scene has time for its shots.
    EXPECT_EQ(GoalStyleDuration(style),
              GoalHasTail(style) ? GoalShortest : CmuGoalDuration[k]);
    EXPECT_GE(GoalStyleDuration(style), 4000ul) << CmuGoalName[k];
    EXPECT_EQ(GoalStyleFrames(style), CmuGoalFrames[k]);
    EXPECT_GE(CmuGoalDuration[k], 2000ul) << CmuGoalName[k];
    EXPECT_LE(CmuGoalDuration[k], 6000ul) << CmuGoalName[k];
    const ImportedGoalFrame* data = GoalStyleData(style);
    for (unsigned f = 0; f < CmuGoalFrames[k]; f++) {
      for (int b = 0; b < GoalBoneCount; b++) {
        const float* q = data[f].q[b];
        EXPECT_NEAR(std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]), 1.f, 1e-3f);
      }
      // Pelvis between a crouch on landing and the top of a jump.
      EXPECT_GT(data[f].root[2], .6f) << CmuGoalName[k] << " frame " << f;
      EXPECT_LT(data[f].root[2], 1.5f) << CmuGoalName[k] << " frame " << f;
    }
  }
}

// 2027.54: captured strides and a captured stop bring the scorer to the stage; the celebration
// fades in over the last GoalBlendIn of them.
TEST(GoalCelebrationTest, GenericStyleRunsToTheCornerAndPlays) {
  std::vector<GoalActor> cast(1);
  cast[0].id = 7;
  cast[0].team = 0;
  cast[0].position = Vector3(40, 10, 0);
  cast[0].clip = GenericGoalStyleFirst + 1;
  const auto scene = BuildGoalScene(1, 0, 7, -1, cast);
  ASSERT_TRUE(scene.ready);
  const int style = scene.actors[0].clip;
  const auto start = GoalStyleStart(style);
  EXPECT_EQ(start, GoalStart + GoalRunInDuration - GoalRunInFrom - GoalBlendIn);
  EXPECT_LT((scene.actors[0].position - scene.landing).GetLength(), .0001f);
  Vector3 before = SampleGoalPose(scene, 0, GoalStart).position;
  EXPECT_GT((before - scene.landing).GetLength(), 2.f);  // he comes from outside the frame
  for (unsigned long ms = GoalStart + 10; ms < GoalStyleEnd(style); ms += 10) {
    const auto pose = SampleGoalPose(scene, 0, ms);
    ASSERT_TRUE(pose.active);
    EXPECT_LT((pose.position - before).GetLength(), .09f) << ms;  // no jump, below 9 m/s
    EXPECT_LT(pose.baseSpeed, 8.f);
    before = pose.position;
  }
  EXPECT_LT((before - scene.landing).GetLength(), 1.5f);
  EXPECT_TRUE(SampleGoalPose(scene, 0, start + 500).active);
  EXPECT_FALSE(SampleGoalPose(scene, 0, GoalStyleEnd(style)).active);
  // The shots change in order: run-in, going round him, his face, the crane.
  int shot = 1;
  for (unsigned long ms = GoalStart; ms < GoalStyleEnd(style); ms += 10) {
    const int now = GoalShot(ms, style);
    EXPECT_TRUE(now == shot || now == shot + 1) << ms;
    shot = now;
    const auto camera = SampleGoalCamera(scene, ms);
    EXPECT_GT(camera.position.coords[2], .2f);
    EXPECT_GT((camera.position - camera.focus).GetLength(), 1.5f);
  }
  EXPECT_EQ(shot, 4);
}

// 2027.54: the personal clips play on the match body with the same run-in; the short ones (a back
// flip of 2.2 s) go over into applause instead of standing still.
TEST(GoalCelebrationTest, PersonalClipsRunInAndNeverFreeze) {
  for (const char* model : {"farrukh", "abdujabborov", "israilov"}) {
    std::vector<GoalActor> cast(1);
    cast[0].id = 7;
    cast[0].team = 0;
    cast[0].position = Vector3(40, 10, 0);
    const int style = cast[0].clip = GoalStyleForModel(model);
    ASSERT_GT(style, 0);
    EXPECT_FALSE(IsGenericGoalStyle(style));
    EXPECT_GE(GoalStyleDuration(style), 4500ul) << model;
    const auto scene = BuildGoalScene(1, 0, 7, -1, cast);
    ASSERT_TRUE(scene.ready);
    Vector3 before = SampleGoalPose(scene, 0, GoalStart).position;
    EXPECT_GT((before - scene.landing).GetLength(), 2.f) << model;
    unsigned long still = 0;
    auto last = SampleGoalPose(scene, 0, GoalStart);
    for (unsigned long ms = GoalStart + 10; ms < GoalStyleWipe(style); ms += 10) {
      const auto pose = SampleGoalPose(scene, 0, ms);
      ASSERT_TRUE(pose.active);
      EXPECT_LT((pose.position - before).GetLength(), .12f) << model << " " << ms;
      before = pose.position;
      float moved = 0;
      for (int b = 0; b < GoalBoneCount; b++)
        moved += 1 - std::fabs(pose.orientations[b].elements[0] * last.orientations[b].elements[0] +
                               pose.orientations[b].elements[1] * last.orientations[b].elements[1] +
                               pose.orientations[b].elements[2] * last.orientations[b].elements[2] +
                               pose.orientations[b].elements[3] * last.orientations[b].elements[3]);
      still = moved < 1e-7f ? still + 10 : 0;
      EXPECT_LT(still, 400ul) << model << " stands still at " << ms;
      last = pose;
    }
  }
}
}  // namespace
