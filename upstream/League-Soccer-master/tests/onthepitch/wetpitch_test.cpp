// UFG_MODIFIED_NOTICE: Playing in the rain for UFG Football Android, 2026-12-23.
#include "onthepitch/wetpitch.hpp"

#include <gtest/gtest.h>

#include "onthepitch/ballphysics.hpp"
#include "onthepitch/mobilethroughpass.hpp"
#include "onthepitch/sprintmodel.hpp"

namespace {
using blunted::Vector3;
// How far a ball struck along the grass has come when it is slower than `end` m/s.
float RollFrom(const Vector3& from, float speed, float wetness, float rain, float end = 2.f) {
  BallPhysicsConfig config;
  config.wetness = wetness;
  config.rain = rain;
  BallPhysicsState state{from, Vector3(speed, 0, 0)};
  for (int i = 0; i < 2000 && state.momentum.Get2D().GetLength() > end; i++) {
    ApplyBallMotionForces(state, config, .01f);
    state.position += state.momentum * .01f;
  }
  return state.position.coords[0] - from.coords[0];
}

TEST(WetPitchTest, WaterStandsOnlyInHeavyRainAndInFewPlaces) {
  int places = 0, all = 0, pools = 0;
  float most = 0.f;
  for (float x = -54.f; x <= 54.f; x += .5f)
    for (float y = -35.f; y <= 35.f; y += .5f) {
      EXPECT_EQ(ufg::wet::Water(x, y, .55f), 0.f);
      const float light = ufg::wet::Water(x, y, .7f), heavy = ufg::wet::Water(x, y, 1.f);
      EXPECT_GE(heavy, light);
      EXPECT_LE(heavy, 1.f);
      most = std::max(most, heavy);
      places += light > .3f;
      pools += heavy > .3f;
      all++;
    }
  EXPECT_LT(places, all / 100);
  EXPECT_GT(pools, all / 100);
  EXPECT_LT(pools, all / 12);
  EXPECT_GT(most, .9f);
}

TEST(WetPitchTest, TheBallSkidsOnAWetPitchAndIsHeldWhereWaterStands) {
  // a dry spot of the pitch at y = 14
  float dryY = 14.f;
  for (float y = 5.f; y < 30.f; y += 1.f) {
    float sum = 0.f;
    for (float x = 0.f; x < 30.f; x += .5f)
      sum += ufg::wet::Water(x, y, 1.f);
    if (sum == 0.f) {
      dryY = y;
      break;
    }
  }
  const float dry = RollFrom(Vector3(0, dryY, .11f), 12.f, 0.f, 0.f);
  const float wet = RollFrom(Vector3(0, dryY, .11f), 12.f, .9f, .75f);
  EXPECT_GT(wet, dry * 1.25f);
  EXPECT_GT(ufg::wet::RollingFriction(.9f, 1.f), 1.f);
  EXPECT_LT(ufg::wet::RollingFriction(.9f, 0.f), .6f);
  EXPECT_FLOAT_EQ(ufg::wet::RollingFriction(0.f, 0.f), 1.f);
}

TEST(WetPitchTest, APassStillComesNearlyAsFarAsPlannedOverAPool) {
  // The planner of the passes knows the wet grass, not the single pools: no pass may die in one.
  float worst = 1.f;
  for (float y = -30.f; y <= 30.f; y += 2.f)
    for (float x = -45.f; x <= 15.f; x += 5.f) {
      const float real = RollFrom(Vector3(x, y, .11f), 13.f, .9f, 1.f, 4.f);
      const float planned = RollFrom(Vector3(x, y, .11f), 13.f, .9f, 0.f, 4.f);
      worst = std::min(worst, real / planned);
    }
  EXPECT_GT(worst, .72f);
}

TEST(WetPitchTest, StudsHoldLessButThePlayerStillAnswers) {
  EXPECT_FLOAT_EQ(ufg::wet::Grip(0.f), 1.f);
  EXPECT_GT(ufg::wet::Grip(1.f), .85f);
  EXPECT_LT(ufg::GripLimit(.5f, ufg::wet::Grip(1.f)), ufg::GripLimit(.5f));
}

TEST(WetPitchTest, OnlyALongHardTurnAtFullPaceSlips) {
  ufg::wet::Footing footing;
  for (int i = 0; i < 400; i++) {
    EXPECT_FALSE(footing.Slips(1.f, 8.f, 0.f, .01f));   // dry
    EXPECT_FALSE(footing.Slips(1.f, 4.f, .9f, .01f));   // slow
    EXPECT_FALSE(footing.Slips(.6f, 8.f, .9f, .01f));   // an easy turn
    EXPECT_FALSE(footing.Slips(i % 3 ? .3f : 1.f, 8.f, .9f, .01f));
  }
  int after = 0;
  while (!footing.Slips(1.f, 8.f, .9f, .01f))
    ASSERT_LT(++after, 40);
  EXPECT_GT(after, 14);
}

TEST(WetPitchTest, TheShowerChangesSlowly) {
  for (float t = 0.f; t < 600.f; t += 1.f) {
    const float now = ufg::wet::Fall(.9f, t);
    EXPECT_GE(now, .6f);
    EXPECT_LE(now, .9f + 1e-4f);
    EXPECT_LT(std::fabs(ufg::wet::Fall(.9f, t + 1.f) - now), .02f);
  }
  EXPECT_EQ(ufg::wet::Fall(0.f, 10.f), 0.f);
}

TEST(WetPitchTest, SplashesLiveShortlyAndTheNewestStay) {
  ufg::wet::Splashes splashes;
  std::array<ufg::wet::Splash, ufg::wet::Splashes::kCount> out;
  EXPECT_EQ(splashes.Copy(0.f, out), 0);
  for (int i = 0; i < 100; i++) {
    ufg::wet::Splash s;
    s.at = 10.f + i * .001f;
    s.strength = float(i);
    splashes.Add(s);
  }
  EXPECT_EQ(splashes.Copy(10.1f, out), ufg::wet::Splashes::kCount);
  for (const auto& s : out)
    EXPECT_GE(s.strength, float(100 - ufg::wet::Splashes::kCount));
  EXPECT_EQ(splashes.Copy(11.f, out), 0);
  EXPECT_EQ(splashes.Copy(9.f, out), 0);  // a clock that was set back shows nothing
}
}  // namespace
