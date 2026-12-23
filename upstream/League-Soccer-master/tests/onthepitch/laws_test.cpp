// UFG_MODIFIED_NOTICE: Checks of the 2027.60 rules for UFG Football Android, 2026-12-23.
#include <gtest/gtest.h>

#include "onthepitch/gameplaytuning.hpp"
#include "onthepitch/laws.hpp"

using namespace ufg::laws;

TEST(LawsTest, StraightFromTheRestart) {
  // A throw-in or an indirect free kick: no goal. A corner, a direct free kick, a kick-off: goal.
  EXPECT_EQ(JudgeGoal(true, e_SetPiece_ThrowIn, false, false), GoalCall::GoalKick);
  EXPECT_EQ(JudgeGoal(true, e_SetPiece_FreeKick, true, false), GoalCall::GoalKick);
  EXPECT_EQ(JudgeGoal(true, e_SetPiece_FreeKick, false, false), GoalCall::Goal);
  EXPECT_EQ(JudgeGoal(true, e_SetPiece_Corner, false, false), GoalCall::Goal);
  EXPECT_EQ(JudgeGoal(true, e_SetPiece_KickOff, false, false), GoalCall::Goal);
  EXPECT_EQ(JudgeGoal(true, e_SetPiece_Penalty, false, false), GoalCall::Goal);
  // Into the own goal from any of them: a corner.
  for (auto kind : {e_SetPiece_ThrowIn, e_SetPiece_FreeKick, e_SetPiece_GoalKick, e_SetPiece_KickOff})
    EXPECT_EQ(JudgeGoal(true, kind, false, true), GoalCall::Corner);
  // Once somebody has touched it, every goal counts - own goals too.
  EXPECT_EQ(JudgeGoal(false, e_SetPiece_ThrowIn, false, false), GoalCall::Goal);
  EXPECT_EQ(JudgeGoal(false, e_SetPiece_FreeKick, true, true), GoalCall::Goal);
  EXPECT_EQ(JudgeGoal(true, e_SetPiece_None, false, true), GoalCall::Goal);
}

TEST(LawsTest, TheTakerMayNotPlayItTwice) {
  LiveRestart restart;
  EXPECT_FALSE(restart.Touch(7, true, 100));  // open play
  restart.Take(e_SetPiece_FreeKick, false, 7, 1000);
  EXPECT_FALSE(restart.Touch(7, true, 1100));  // still leaving his foot
  EXPECT_FALSE(restart.Touch(7, false, 2000));  // it bounced off him
  EXPECT_TRUE(restart.straight);
  EXPECT_TRUE(restart.Touch(7, true, 2100));
  EXPECT_FALSE(restart.Touch(7, true, 2200));  // called once
  restart.Take(e_SetPiece_KickOff, true, 7, 5000);
  EXPECT_FALSE(restart.indirect);  // only a free kick can be indirect
  EXPECT_FALSE(restart.Touch(9, false, 5500));  // anyone's touch opens the game
  EXPECT_FALSE(restart.straight);
  EXPECT_FALSE(restart.Touch(7, true, 6000));
}

TEST(LawsTest, ADeflectionDoesNotEndAnOffside) {
  EXPECT_FALSE(PlayEndsOffside(true));
  EXPECT_TRUE(PlayEndsOffside(false));
}

TEST(LawsTest, EightSecondsInTheHands) {
  EXPECT_EQ(KeeperCount(0), 0);
  EXPECT_EQ(KeeperCount(2990), 0);
  EXPECT_EQ(KeeperCount(3000), 5);
  EXPECT_EQ(KeeperCount(4000), 4);
  EXPECT_EQ(KeeperCount(7990), 1);
  EXPECT_EQ(KeeperCount(8000), 0);
}

TEST(LawsTest, PromisingAttack) {
  AttackFacts breakaway{6.f, 20.f, .6f, 1};
  EXPECT_TRUE(StopsPromisingAttack(breakaway));
  AttackFacts own = breakaway, crowd = breakaway, slow = breakaway, without = breakaway;
  own.beyondHalfway_m = -25.f;
  crowd.covering = 4;
  slow.towardGoal_mps = 1.f;
  without.ball_m = 8.f;
  for (const auto& a : {own, crowd, slow, without})
    EXPECT_FALSE(StopsPromisingAttack(a));
}

TEST(LawsTest, FreeKickInsideTheGoalArea) {
  EXPECT_FLOAT_EQ(FreeKickX(53.f, 3.f, 55.f, true), 49.5f);
  EXPECT_FLOAT_EQ(FreeKickX(-53.f, 3.f, 55.f, true), -49.5f);
  EXPECT_FLOAT_EQ(FreeKickX(53.f, 3.f, 55.f, false), 53.f);
  EXPECT_FLOAT_EQ(FreeKickX(53.f, 14.f, 55.f, true), 53.f);
  EXPECT_FLOAT_EQ(FreeKickX(30.f, 3.f, 55.f, true), 30.f);
}

TEST(LawsTest, ContactsThatAreFouls) {
  using namespace GameplayTuning;
  ContactFacts c;
  c.victimBallDistance = .5f;
  c.tripperApproach = 6.4f;  // a run into his side at 23 km/h
  EXPECT_EQ(JudgeContact(c), ContactCall::Foul);
  c.tripperPlayedBall = true;
  EXPECT_EQ(JudgeContact(c), ContactCall::PlayOn);
  c.tripperPlayedBall = false;
  c.tripperApproach = 4.6f;  // shoulder to shoulder
  EXPECT_EQ(JudgeContact(c), ContactCall::PlayOn);
  c.victimApproach = 3.f;  // the carrier runs into a man who waits for him
  c.tripperApproach = 2.f;
  c.fromBehind = -.9f;
  c.tackling = true;
  EXPECT_EQ(JudgeContact(c), ContactCall::PlayOn);
  // A tackle at speed that takes the man only.
  c.victimApproach = 1.f;
  c.tripperApproach = 4.5f;
  EXPECT_EQ(JudgeContact(c), ContactCall::Foul);
}
