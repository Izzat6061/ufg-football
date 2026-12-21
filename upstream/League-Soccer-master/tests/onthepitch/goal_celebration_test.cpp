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
    EXPECT_EQ(GoalStyleDuration(style), CmuGoalDuration[k]);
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

// 2027.24: no code-driven jog any more - the scorer stands at the stage and the captured clip
// starts after a 0.3 s blend.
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
  EXPECT_EQ(start, GoalStart + GoalBlendIn);
  EXPECT_LT((scene.actors[0].position - scene.landing).GetLength(), .0001f);
  for (unsigned long ms = GoalStart; ms < start; ms += 20) {
    const auto early = SampleGoalPose(scene, 0, ms);
    EXPECT_EQ(early.baseSpeed, 0.f);  // never the game's run cycle
    EXPECT_EQ(early.gaitDistance, 0.f);
  }
  EXPECT_TRUE(SampleGoalPose(scene, 0, start + 500).active);
  EXPECT_FALSE(SampleGoalPose(scene, 0, GoalStyleEnd(style)).active);
  const auto camera = SampleGoalCamera(scene, start + 1000);
  EXPECT_GT((camera.position - camera.focus).GetLength(), 7.f);  // hands stay in the frame
}
}  // namespace
