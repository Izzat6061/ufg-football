// UFG_MODIFIED_NOTICE: Checks of the 2027.57 goal celebrations for UFG Football Android, 2026-12-22.
#include <gtest/gtest.h>

#include <cstdlib>
#include <set>

#include "film_check.hpp"
#include "onthepitch/mobilegoalcelebration.hpp"

using namespace ufg;

namespace {
std::vector<GoalActor> Players(float side) {
  std::vector<GoalActor> all;
  for (int team = 0; team < 2; team++)
    for (int i = 0; i < 11; i++) {
      GoalActor a;
      a.id = team * 100 + i;
      a.team = team;
      a.keeper = i == 0;
      a.position = Vector3(side * (i * 4.f - 10.f), float(i * 5 % 31) - 15.f, 0);
      all.push_back(a);
    }
  return all;
}
}  // namespace

TEST(GoalCelebration, EveryGoalMayBeCelebratedInAnotherWay) {
  unsetenv("UFG_GOAL_STYLE");
  int count[GoalJoyCount] = {};
  for (unsigned seed = 0; seed < 3000; seed++) {
    const int joy = GoalJoyForSeed(seed * 977u + 13u);
    ASSERT_GE(joy, 0);
    ASSERT_LT(joy, int(GoalJoyCount));
    count[joy]++;
  }
  for (int joy = 0; joy < GoalJoyCount; joy++)
    EXPECT_GT(count[joy], 300) << GoalJoyName(joy);
  std::set<int> own;
  for (const char* model : {"farrukh", "abdujabborov", "israilov"})
    own.insert(GoalJoyForModel(model));
  EXPECT_EQ(own.size(), 3u);
  EXPECT_EQ(own.count(-1), 0u);
  EXPECT_EQ(GoalJoyForModel("somebody"), -1);
  EXPECT_EQ(GoalJoyForModel("ronaldo"), JoyOpen);
}

// 2027.57.2: Ronaldo runs to the stand, opens his arms and stays on the ground; the others come from
// behind him and lay hold of him.
TEST(GoalCelebration, TheArmsAreOpenAndTheOthersComeFromBehind) {
  film::Reel reel;
  ASSERT_TRUE(reel.Parse(filmcheck::Read("joy_open.ufm")));
  const auto* hero = reel.motion.Find("man0");
  ASSERT_NE(hero, nullptr);
  int open = 0;
  for (float t = 0; t < reel.End(); t += .05f) {
    film::Pose pose;
    film::Motion::Sample(*hero, t, pose);
    EXPECT_LT(pose.root.coords[2], .12f) << "no jump at " << t;
    const auto body = filmcheck::Stand(pose);
    if ((body.hand[0] - body.hand[1]).GetLength() > 1.35f)
      open++;
  }
  EXPECT_GT(open, 24);  // the arms are wide for more than a second
  film::Pose man, mate;
  film::Motion::Sample(*hero, 3.6f, man);
  for (int i = 1; i < GoalActorCount; i++) {
    film::Motion::Sample(*reel.motion.Find("man" + std::to_string(i)), 3.6f, mate);
    EXPECT_LT(mate.root.coords[1], man.root.coords[1] - .8f) << i;  // he looks along +y
  }
}

TEST(GoalCelebration, FiveLivingMenInEveryScene) {
  for (int joy = 0; joy < GoalJoyCount; joy++) {
    film::Reel reel;
    const std::string name = std::string("joy_") + GoalJoyName(joy);
    ASSERT_TRUE(reel.Parse(filmcheck::Read(name + ".ufm"))) << name;
    EXPECT_GT(reel.End(), 7.f) << name;
    EXPECT_LT(reel.End(), 8.4f) << name;
    EXPECT_EQ(reel.ShotCount(), 3) << name;
    SCOPED_TRACE(name);
    filmcheck::Shots(reel, 0.f, reel.End(), 0.f);
    for (int i = 0; i < GoalActorCount; i++) {
      const auto* man = reel.motion.Find("man" + std::to_string(i));
      ASSERT_NE(man, nullptr) << name << i;
      EXPECT_LE(man->start, 0.f);
      EXPECT_GE(man->End() + .05f, reel.End());
      filmcheck::Limits limits;
      if (i == 0 && joy == JoyKnees)
        limits.lies = true;
      filmcheck::Alive(*man, name + "_man" + std::to_string(i), limits);
    }
    // In the end they are together: every one within a step of the scorer.
    film::Pose hero, mate;
    ASSERT_TRUE(film::Motion::Sample(*reel.motion.Find("man0"), reel.End(), hero));
    for (int i = 1; i < GoalActorCount; i++) {
      film::Motion::Sample(*reel.motion.Find("man" + std::to_string(i)), reel.End(), mate);
      const float apart = (mate.root - hero.root).Get2D().GetLength();
      EXPECT_LT(apart, 1.3f) << name << i;
      EXPECT_GT(apart, .25f) << name << i;
    }
  }
}

// 2027.57.3: they hold each other, and no arm goes through a body.
TEST(GoalCelebration, NoArmGoesThroughABody) {
  for (int joy = 0; joy < GoalJoyCount; joy++) {
    film::Reel reel;
    const std::string name = std::string("joy_") + GoalJoyName(joy);
    ASSERT_TRUE(reel.Parse(filmcheck::Read(name + ".ufm"))) << name;
    std::vector<filmcheck::Man> men;
    for (int i = 0; i < GoalActorCount; i++)
      men.push_back({reel.motion.Find("man" + std::to_string(i)), 1.82f / 1.92f, name + "_man" + std::to_string(i)});
    filmcheck::ArmsOutside(men, 0.f, reel.End());
  }
}

TEST(GoalCelebration, TheScorerIsInThePictureAndNobodyCoversTheLens) {
  for (int joy = 0; joy < GoalJoyCount; joy++) {
    film::Reel reel;
    ASSERT_TRUE(reel.Parse(filmcheck::Read(std::string("joy_") + GoalJoyName(joy) + ".ufm")));
    for (float t = 0; t < reel.End(); t += .05f) {
      film::Lens lens;
      const int shot = reel.ShotAt(t);
      ASSERT_TRUE(reel.LensAt(shot, t, lens));
      for (int i = 0; i < GoalActorCount; i++) {
        film::Pose pose;
        film::Motion::Sample(*reel.motion.Find("man" + std::to_string(i)), lens.scene, pose);
        const Vector3 chest = pose.root + Vector3(0, 0, 1.25f);
        EXPECT_GT((chest - lens.eye).GetLength(), 1.2f) << GoalJoyName(joy) << i << " at " << t;
        if (i == 0) {
          const float off = std::acos(std::min(1.f, float((chest - lens.eye).GetNormalized().GetDotProduct(
                                              (lens.focus - lens.eye).GetNormalized())))) * 57.3f;
          EXPECT_LT(off, lens.fov * .5f) << GoalJoyName(joy) << " at " << t;
        }
      }
    }
  }
}

TEST(GoalCelebration, TheSceneIsLaidInFrontOfTheStandForEverySide) {
  for (float side : {-1.f, 1.f})
    for (int team : {0, 1}) {
      const auto players = Players(side);
      const auto s = BuildGoalScene(3, team, team * 100 + 9, int(-side), JoyOpen, players);
      ASSERT_TRUE(s.ready);
      EXPECT_EQ(s.ids[0], team * 100 + 9);
      std::set<int> all(s.ids.begin(), s.ids.end());
      EXPECT_EQ(all.size(), size_t(GoalActorCount));
      for (int id : s.ids) {
        EXPECT_EQ(id / 100, team);
        EXPECT_NE(id % 100, 0);  // the keeper stays in his goal
      }
      EXPECT_GT(s.landing.coords[0] * side, 40.f);  // at the end he has scored at
      EXPECT_LT(std::fabs(s.landing.coords[0]), 52.5f);
      EXPECT_LT(std::fabs(s.landing.coords[1]), 34.f);
      // All of it stays inside the stadium: bodies on the grass, the lens in front of the boards.
      for (int joy = 0; joy < GoalJoyCount; joy++) {
        film::Reel reel;
        ASSERT_TRUE(reel.Parse(filmcheck::Read(std::string("joy_") + GoalJoyName(joy) + ".ufm")));
        for (unsigned long ms = GoalStart; ms < GoalStart + (unsigned long)(reel.End() * 1000); ms += 50) {
          film::Lens lens;
          int shot = -1;
          ASSERT_TRUE(GoalLensAt(s, reel, ms, lens, shot));
          EXPECT_LT(std::fabs(lens.eye.coords[0]), 58.f) << GoalJoyName(joy) << ms;
          EXPECT_LT(std::fabs(lens.eye.coords[1]), 38.5f) << GoalJoyName(joy) << ms;
        }
      }
    }
  // An own goal: somebody of the team that got it celebrates. Nobody there: no scene.
  EXPECT_EQ(BuildGoalScene(1, 0, 105, -1, 0, Players(1.f)).ids[0] / 100, 0);
  EXPECT_FALSE(BuildGoalScene(1, 0, 5, -1, 0, {}).ready);
}

TEST(GoalCelebration, TheReplayComesAfterTheSceneOrWithATap) {
  EXPECT_FALSE(GoalReplayDue(GoalStart - 1, 8000, true, false));
  EXPECT_TRUE(GoalReplayDue(GoalStart, 8000, true, false));
  EXPECT_FALSE(GoalReplayDue(7999, 8000, false, false));
  EXPECT_TRUE(GoalReplayDue(8000, 8000, false, false));
  EXPECT_FALSE(GoalReplayDue(9000, 8000, true, true));
}
