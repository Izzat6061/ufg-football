// League Soccer — Gameplay Audit Test Suite
// Covers: AI tactics, first-touch, fatigue workload, goal-mouth detection,
// passing/dribble AI heuristics, zone pressure, offside trapping, and
// counter-attack strategy parameters.

#include "onthepitch/sprintmodel.hpp"
#include <gtest/gtest.h>

#include "onthepitch/aitactics.hpp"
#include "onthepitch/gameplaytuning.hpp"
#include "onthepitch/AIsupport/teamspacing.hpp"
#include "onthepitch/pressingsystem.hpp"
#include "onthepitch/sprinttap.hpp"
#include "onthepitch/shotaim.hpp"
#include "onthepitch/pendingcautions.hpp"
#include "onthepitch/setpiecerules.hpp"

namespace {

// ============================================================
// GameplayTuning — First Touch Context Penalty
// ============================================================

TEST(FirstTouchTest, NoPenaltyInIdealConditions) {
  // Far opponent, calm player, slow ball straight on = near-zero penalty
  float penalty = GameplayTuning::GetFirstTouchContextPenalty(
      /*opponentDistance=*/5.0f, /*calmness=*/1.0f, /*balance=*/1.0f,
      /*ballSpeed=*/2.0f, /*facingAlignment=*/0.9f, /*condition=*/3);
  EXPECT_NEAR(penalty, 0.0f, 0.005f);
}

TEST(FirstTouchTest, MaxPenaltyUnderHeavyPressure) {
  // Very close opponent, low composure, hard fast ball from blind side
  float penalty = GameplayTuning::GetFirstTouchContextPenalty(
      /*opponentDistance=*/0.1f, /*calmness=*/0.0f, /*balance=*/0.0f,
      /*ballSpeed=*/16.0f, /*facingAlignment=*/-1.0f, /*condition=*/1);
  EXPECT_GT(penalty, 0.15f);   // must be meaningfully large
  EXPECT_LE(penalty, 0.25f);   // capped
}

TEST(FirstTouchTest, PoorConditionAddsExtraPenalty) {
  float good = GameplayTuning::GetFirstTouchContextPenalty(
      2.0f, 0.5f, 0.5f, 8.0f, 0.0f, /*condition=*/5);
  float poor = GameplayTuning::GetFirstTouchContextPenalty(
      2.0f, 0.5f, 0.5f, 8.0f, 0.0f, /*condition=*/1);
  EXPECT_GT(poor, good);
}

TEST(FirstTouchTest, PenaltyIsAlwaysNonNegative) {
  // Even best-case condition should never produce a negative penalty
  float penalty = GameplayTuning::GetFirstTouchContextPenalty(
      10.0f, 1.0f, 1.0f, 1.0f, 1.0f, /*condition=*/5);
  EXPECT_GE(penalty, 0.0f);
}

// ============================================================
// GameplayTuning — Fatigue Workload
// ============================================================

TEST(FatigueTest, JoggingCheaperThanSprinting) {
  const float maxSpeed = 8.0f;
  float jog = GameplayTuning::GetFatigueWorkloadFactor(4.0f, maxSpeed, false);
  float sprint = GameplayTuning::GetFatigueWorkloadFactor(8.0f, maxSpeed, false);
  EXPECT_LT(jog, sprint);
}

TEST(FatigueTest, CarryingBallIncreasesSprintLoad) {
  const float maxSpeed = 8.0f;
  float noBall = GameplayTuning::GetFatigueWorkloadFactor(8.0f, maxSpeed, false);
  float withBall = GameplayTuning::GetFatigueWorkloadFactor(8.0f, maxSpeed, true);
  EXPECT_GT(withBall, noBall);
}

TEST(FatigueTest, IdleSpeedNearBaseWorkload) {
  // Standing still should be close to 0.90 (base workload at zero sprint load)
  float idle = GameplayTuning::GetFatigueWorkloadFactor(0.0f, 8.0f, false);
  EXPECT_NEAR(idle, 0.90f, 0.05f);
}

TEST(FatigueTest, ZeroMaxSpeedReturnsOne) {
  // Guard against division by zero
  float result = GameplayTuning::GetFatigueWorkloadFactor(5.0f, 0.0f, false);
  EXPECT_FLOAT_EQ(result, 1.0f);
}

// ============================================================
// GameplayTuning — Goal Mouth Threat
// ============================================================

TEST(GoalMouthTest, BallCentredInGoalIsThreat) {
  EXPECT_TRUE(GameplayTuning::IsGoalMouthThreat(
      /*lateral=*/0.0f, /*ballHeight=*/0.5f,
      /*goalHalfWidth=*/3.66f, /*goalHeight=*/2.44f, /*anticipation=*/1.0f));
}

TEST(GoalMouthTest, BallWideOfGoalIsNotThreat) {
  EXPECT_FALSE(GameplayTuning::IsGoalMouthThreat(
      /*lateral=*/5.0f, /*ballHeight=*/0.5f,
      /*goalHalfWidth=*/3.66f, /*goalHeight=*/2.44f, /*anticipation=*/1.0f));
}

TEST(GoalMouthTest, BallOverCrossbarIsNotThreat) {
  EXPECT_FALSE(GameplayTuning::IsGoalMouthThreat(
      /*lateral=*/0.0f, /*ballHeight=*/3.0f,
      /*goalHalfWidth=*/3.66f, /*goalHeight=*/2.44f, /*anticipation=*/1.0f));
}

TEST(GoalMouthTest, AnticipationWidensWindow) {
  // Ball 4m wide; not a threat at 1.0 anticipation but is at 1.2
  EXPECT_FALSE(GameplayTuning::IsGoalMouthThreat(
      4.0f, 0.5f, 3.66f, 2.44f, /*anticipation=*/1.0f));
  EXPECT_TRUE(GameplayTuning::IsGoalMouthThreat(
      4.0f, 0.5f, 3.66f, 2.44f, /*anticipation=*/1.15f));
}

// ============================================================
// AITactics — Attacking Run Threshold
// ============================================================

TEST(AttackingRunTest, NeutralThresholdIsInRange) {
  // At counter_attack=0.5, threshold should be near the mid-range value (0.48)
  float threshold = AITactics::GetAttackingRunThreshold(0.5f);
  EXPECT_GE(threshold, 0.35f);
  EXPECT_LE(threshold, 0.62f);
}

TEST(AttackingRunTest, HighCounterAttackLowersThreshold) {
  // Aggressive counter: players run earlier (lower threshold)
  float aggressive = AITactics::GetAttackingRunThreshold(1.0f);
  float conservative = AITactics::GetAttackingRunThreshold(0.0f);
  EXPECT_LT(aggressive, conservative);
}

TEST(AttackingRunTest, DurationIncreasesWithCounterAttack) {
  unsigned int slowDuration = AITactics::GetAttackingRunDuration_ms(0.0f);
  unsigned int fastDuration = AITactics::GetAttackingRunDuration_ms(1.0f);
  EXPECT_GT(fastDuration, slowDuration);
  // Must be positive
  EXPECT_GT(slowDuration, 0u);
}

// ============================================================
// AITactics — Attacking Territory
// ============================================================

TEST(TerritoryTest, BallAtOwnGoalReturnsPlusOneForTeamSideOne) {
  // Ball at the defending team's goal from our attacking frame = +1
  float territory = AITactics::GetAttackingTerritory(
      /*ballX=*/-50.0f, /*teamSide=*/1, /*pitchHalfLength=*/50.0f);
  EXPECT_NEAR(territory, 1.0f, 0.01f);
}

TEST(TerritoryTest, BallAtOpponentGoalReturnsNegativeOneForTeamSideOne) {
  float territory = AITactics::GetAttackingTerritory(50.0f, 1, 50.0f);
  EXPECT_NEAR(territory, -1.0f, 0.01f);
}

TEST(TerritoryTest, BallAtCentreIsZero) {
  float territory = AITactics::GetAttackingTerritory(0.0f, 1, 50.0f);
  EXPECT_NEAR(territory, 0.0f, 0.01f);
}

TEST(TerritoryTest, TeamSideFlipsMirrorsTerritorySign) {
  // Flipping teamSide (−1 vs +1) should mirror the territory
  float team0 = AITactics::GetAttackingTerritory(20.0f, 1, 50.0f);
  float team1 = AITactics::GetAttackingTerritory(20.0f, -1, 50.0f);
  EXPECT_NEAR(team0, -team1, 0.01f);
}

// ============================================================
// AITactics — Zone Pressure Decision
// ============================================================

TEST(ZonePressureTest, NoPressureSettingNeverTriggers) {
  // pressure=0 means completely passive
  EXPECT_FALSE(AITactics::ShouldStartZonePressure(0.0f, 0.9f, 3.0f));
  EXPECT_FALSE(AITactics::ShouldStartZonePressure(0.0f, 0.5f, 1.0f));
}

TEST(ZonePressureTest, MaxPressureTriggersEvenDeep) {
  // High pressure with close primary defender and opponent in our half
  EXPECT_TRUE(AITactics::ShouldStartZonePressure(1.0f, -0.3f, 8.0f));
}

TEST(ZonePressureTest, PressureDoesNotTriggerWhenDefenderFarAway) {
  // Even at max pressure, don't trigger if our nearest defender is 25m away
  EXPECT_FALSE(AITactics::ShouldStartZonePressure(1.0f, 0.9f, 25.0f));
}

TEST(ZonePressureTest, DurationScalesWithPressureSetting) {
  unsigned int low = AITactics::GetZonePressureDuration_ms(0.0f);
  unsigned int high = AITactics::GetZonePressureDuration_ms(1.0f);
  EXPECT_GT(high, low);
}

// ============================================================
// AITactics — Support Web & Dribble Drive
// ============================================================

TEST(SupportWebTest, HighSettingExpandsWebScale) {
  float compact = AITactics::GetSupportWebScale(0.0f);
  float spread = AITactics::GetSupportWebScale(1.0f);
  EXPECT_GT(spread, compact);
}

TEST(SupportWebTest, NeutralWebScaleInBounds) {
  float neutral = AITactics::GetSupportWebScale(0.5f);
  EXPECT_GE(neutral, 0.65f);
  EXPECT_LE(neutral, 0.85f);
}

TEST(DribbleTest, HighOffensivenessIncreasesForwardDrive) {
  float passive = AITactics::GetDribbleForwardDrive(0.0f, 0.0f);
  float aggressive = AITactics::GetDribbleForwardDrive(1.0f, 1.0f);
  EXPECT_GT(aggressive, passive);
}

// ============================================================
// AITactics — Defender Support Scale
// ============================================================

TEST(DefenderSupportTest, CentreBacksHaveLowerScaleThanFullBacks) {
  // roleMindset near 0 = deep defender (CB), near 1 = attacker
  float cb = AITactics::GetDefenderSupportScale(0.0f);
  float fb = AITactics::GetDefenderSupportScale(0.5f);
  EXPECT_LT(cb, fb);
}

TEST(DefenderSupportTest, ScaleIsAlwaysPositive) {
  EXPECT_GT(AITactics::GetDefenderSupportScale(0.0f), 0.0f);
  EXPECT_GT(AITactics::GetDefenderSupportScale(1.0f), 0.0f);
}

// ============================================================
// AITactics — Support Pass Decision
// ============================================================

TEST(SupportPassTest, ShouldPassWhenTeammateHasMoreSpace) {
  // Current player is under pressure, teammate has good space
  EXPECT_TRUE(AITactics::ShouldConsiderSupportPass(
      /*curTactical=*/0.6f, /*curSpace=*/0.1f,
      /*mateTactical=*/0.55f, /*mateSpace=*/0.5f,
      /*longPossession=*/0.8f));
}

TEST(SupportPassTest, ShouldNotPassWhenBothHaveEqualSpace) {
  EXPECT_FALSE(AITactics::ShouldConsiderSupportPass(
      0.6f, 0.5f, 0.6f, 0.5f, 0.3f));
}

TEST(SupportPassTest, SupportPassBonusScalesWithSpaceGain) {
  float small = AITactics::GetSupportPassBonus(0.5f, 0.6f, 0.4f);
  float large = AITactics::GetSupportPassBonus(0.1f, 0.9f, 0.8f);
  EXPECT_GT(large, small);
}

TEST(SupportPassTest, SupportPassBonusAlwaysNonNegative) {
  EXPECT_GE(AITactics::GetSupportPassBonus(0.5f, 0.5f, 0.5f), 0.0f);
  EXPECT_GE(AITactics::GetSupportPassBonus(0.0f, 0.0f, 0.0f), 0.0f);
}

// ============================================================
// Pressing and tackling (pressingsystem.hpp), 2027.60
// ============================================================

namespace {
// Our goal is at +55; their man has the ball at the origin and runs at it.
ufg::PressMan PressMate(int id, float x, float y, bool user = false) {
  ufg::PressMan m;
  m.id = id;
  m.position = blunted::Vector3(x, y, 0);
  m.user = user;
  return m;
}
const blunted::Vector3 kOurGoal(55, 0, 0), kBall(0, 0, 0), kRun(4, 0, 0);
float Tackle(blunted::Vector3 man, blunted::Vector3 run, float ball, float timing = 1.f) {
  ufg::TackleInput t;
  t.man = man;
  t.manVelocity = run;
  t.ball = blunted::Vector3(ball, 0, 0);
  t.carrierVelocity = blunted::Vector3(3, 0, 0);
  t.facing = (t.ball - man).GetNormalized(blunted::Vector3(1, 0, 0));
  t.timing = timing;
  return ufg::TackleQuality(t);
}
}  // namespace

TEST(PressingTest, SecondManCoversTheLineAtAnAngle) {
  ufg::PressSquad own, theirs;
  own.Add(PressMate(1, 1.8f, 0, true));
  own.Add(PressMate(2, 8, 9));
  own.Add(PressMate(3, 20, -14));
  theirs.Add(PressMate(20, 0, 0));
  theirs.Add(PressMate(21, 14, 10));
  const auto danger = ufg::MostDangerousLine(kBall, 20, theirs, own, kOurGoal);
  const int i = ufg::SecondMan(own, kBall, kRun, 1, -1, danger, kOurGoal);
  ASSERT_GE(i, 0);
  EXPECT_EQ(own.man[i].id, 2);
  const auto spot = ufg::CoverSpot(kBall, own.man[i].position, own.man[0].position, danger, kOurGoal);
  // Not head on behind the first man, and between the ball and our goal.
  EXPECT_GT(std::fabs(spot.GetAngle2D(own.man[0].position)), .5f);
  EXPECT_GT(spot.coords[0], 0.f);
  // A man on his way back is not sent again.
  own.man[1].rests = true;
  const int other = ufg::SecondMan(own, kBall, kRun, 1, -1, danger, kOurGoal);
  EXPECT_TRUE(other < 0 || own.man[other].id != 2);
}

TEST(PressingTest, PressingHasALimitAndACooldown) {
  ufg::PressClock clock;
  unsigned long now = 1000;
  float seconds = 0.f;
  while (clock.Press(.01f, .6f, now) && seconds < 20.f)
    seconds += .01f, now += 10;
  EXPECT_GE(seconds, 2.9f);
  EXPECT_LE(seconds, 4.1f);
  EXPECT_TRUE(clock.Resting(now + 2000));
  EXPECT_FALSE(clock.Press(.01f, .6f, now + 2000));
  EXPECT_FALSE(clock.Resting(now + 6000));
}

TEST(PressingTest, NextManStandsRight) {
  ufg::PressSquad own;
  own.Add(PressMate(1, -9, 0, true));
  own.Add(PressMate(2, -4, 1));  // the nearest, but behind the ball
  own.Add(PressMate(3, 7, 2));
  own.Add(PressMate(4, 24, -8));
  ufg::SwitchView v;
  v.ball = blunted::Vector3(.5f, 0, .1f);
  v.carrier = kBall;
  v.carrierVelocity = kRun;
  v.ourGoal = kOurGoal;
  const int i = ufg::NextDefender(own, v, ufg::PressDanger(), -1);
  ASSERT_GE(i, 0);
  EXPECT_EQ(own.man[i].id, 3);
  // The ball is on its way to the other side: the man who meets it there.
  v.atFeet = false;
  v.ball = blunted::Vector3(3, -2, .1f);
  v.ballVelocity = blunted::Vector3(16, -5, 0);
  const int far = ufg::NextDefender(own, v, ufg::PressDanger(), -1);
  ASSERT_GE(far, 0);
  EXPECT_EQ(own.man[far].id, 4);
}

TEST(PressingTest, TackleIsPositionAndTiming) {
  const blunted::Vector3 front(1.3f, 0, 0), behind(-1, 0, 0), step(-1.5f, 0, 0);
  const auto& c = ufg::Pressing;
  EXPECT_GE(Tackle(front, step, .5f), c.tackleWins);
  EXPECT_GE(Tackle(front, step, .9f), c.tackleClean);        // the ball away from his foot
  EXPECT_LT(Tackle(behind, blunted::Vector3(4, 0, 0), .5f), c.tackleWins);   // through his back
  EXPECT_LT(Tackle(front, blunted::Vector3(-6, 0, 0), .5f), c.tackleWins);   // flying in
  EXPECT_LT(Tackle(front, step, .5f, c.spentTiming), Tackle(front, step, .5f));  // tired
}

TEST(PressingTest, SoftAssistHelpsAndObeys) {
  const blunted::Vector3 man(2.4f, 0, 0), away(0, 1, 0);
  ufg::SoftAssist help;
  // The thumb points past him by some twenty degrees.
  const blunted::Vector3 thumb = blunted::Vector3(-1, -.3f, 0).GetNormalized(blunted::Vector3(0));
  blunted::Vector3 way = thumb, before = thumb;
  float speed = 7.5f;
  for (int i = 0; i < 60; i++) {
    way = thumb;
    speed = 7.5f;
    help.Step(way, speed, man, kBall, kRun, kOurGoal, true, .01f);
    EXPECT_LT(std::fabs(way.GetAngle2D(before)), .06f);  // no jerk
    before = way;
  }
  EXPECT_LT(speed, 7.5f);  // he does not fly past
  // The stick away from the ball is left alone.
  help.Reset();
  for (int i = 0; i < 60; i++) {
    way = away;
    speed = 7.5f;
    help.Step(way, speed, man, kBall, kRun, kOurGoal, false, .01f);
  }
  EXPECT_NEAR(way.GetAngle2D(away), 0.f, .01f);
  EXPECT_FLOAT_EQ(speed, 7.5f);
}

// ============================================================
// Clamp utility (GameplayTuning)
// ============================================================

TEST(ClampUtilTest, Clamp01AlwaysInRange) {
  EXPECT_FLOAT_EQ(GameplayTuning::Clamp01(-5.0f), 0.0f);
  EXPECT_FLOAT_EQ(GameplayTuning::Clamp01(5.0f), 1.0f);
  EXPECT_FLOAT_EQ(GameplayTuning::Clamp01(0.5f), 0.5f);
}



TEST(SprintTapTest, FirstPressAtKickoffDoesNotKnockOn) {
  SprintTap tap;
  tap.Update(0, true, true);
  EXPECT_FALSE(tap.Consume());
  tap.Update(100, true, true);
  EXPECT_TRUE(tap.Consume());
  EXPECT_FALSE(tap.Consume());
}

TEST(SprintTapTest, SlowSecondPressDoesNotKnockOn) {
  SprintTap tap;
  tap.Update(100, true, true);
  tap.Update(380, true, true);
  EXPECT_FALSE(tap.Consume());
}

TEST(SprintTapTest, UnconsumedKnockOnExpires) {
  SprintTap tap;
  tap.Update(100, true, true);
  tap.Update(200, true, true);
  tap.Update(480, false, true);
  EXPECT_FALSE(tap.Consume());
}

TEST(SprintTapTest, SuperCancelOrStoppageDiscardsPendingTouch) {
  SprintTap tap;
  tap.Update(100, true, true);
  tap.Update(200, true, true);
  tap.Update(210, false, false);
  EXPECT_FALSE(tap.Consume());
  tap.Update(220, true, true);
  EXPECT_FALSE(tap.Consume());
}

TEST(SprintTapTest, PlayerSwitchResetsDoubleTapHistory) {
  SprintTap tap;
  tap.Update(100, true, true);
  tap.Reset();
  tap.Update(200, true, true);
  EXPECT_FALSE(tap.Consume());
}

TEST(SprintTapTest, HeldButtonDoesNotCreateDoubleTap) {
  SprintTap tap;
  tap.Update(100, true, true);
  tap.Update(110, false, true);
  tap.Update(120, false, true);
  EXPECT_FALSE(tap.Consume());
}

TEST(AdvantageTest, EarlyMatchFoulKeepsItsGracePeriod) {
  using namespace GameplayTuning;
  EXPECT_EQ(EvaluateAdvantage(100, 100, true), AdvantageDecision::Continue);
  EXPECT_EQ(EvaluateAdvantage(700, 100, true), AdvantageDecision::Continue);
  EXPECT_EQ(EvaluateAdvantage(701, 100, true), AdvantageDecision::RecallFoul);
}

TEST(AdvantageTest, PossessionLossWithinWindowRecallsFoul) {
  using namespace GameplayTuning;
  EXPECT_EQ(EvaluateAdvantage(1500, 100, false), AdvantageDecision::Continue);
  EXPECT_EQ(EvaluateAdvantage(1500, 100, true), AdvantageDecision::RecallFoul);
  EXPECT_EQ(EvaluateAdvantage(3600, 100, true), AdvantageDecision::RecallFoul);
  EXPECT_EQ(EvaluateAdvantage(3601, 100, true), AdvantageDecision::PlayedOut);
}

TEST(AdvantageTest, WindowIsRelativeToFoulTime) {
  using namespace GameplayTuning;
  EXPECT_EQ(EvaluateAdvantage(500100, 500000, true), AdvantageDecision::Continue);
  EXPECT_EQ(EvaluateAdvantage(500601, 500000, true), AdvantageDecision::RecallFoul);
  EXPECT_EQ(EvaluateAdvantage(503501, 500000, false), AdvantageDecision::PlayedOut);
}

TEST(PendingCautionsTest, AdvantageKeepsCautionUntilPlayStops) {
  PendingCautions<int> cautions;
  int player = 0;
  cautions.Add(&player);
  EXPECT_TRUE(cautions.TakeAtStoppage(true).empty());
  EXPECT_EQ(cautions.CountFor(&player), 1);
  const auto issued = cautions.TakeAtStoppage(false);
  ASSERT_EQ(issued.size(), 1u);
  EXPECT_EQ(issued[0], &player);
  EXPECT_TRUE(cautions.TakeAtStoppage(false).empty());
  EXPECT_EQ(cautions.CountFor(&player), 0);
}

TEST(PendingCautionsTest, LaterOffenceDoesNotEraseEarlierOffender) {
  PendingCautions<int> cautions;
  int first = 0, second = 0;
  cautions.Add(&first);
  cautions.Add(&second);
  const auto issued = cautions.TakeAtStoppage(false);
  ASSERT_EQ(issued.size(), 2u);
  EXPECT_EQ(issued[0], &first);
  EXPECT_EQ(issued[1], &second);
}

TEST(PendingCautionsTest, DistinctOffencesBySamePlayerAreRetained) {
  PendingCautions<int> cautions;
  int player = 0;
  cautions.Add(&player);
  cautions.Add(&player);
  EXPECT_EQ(cautions.CountFor(&player), 2);
  EXPECT_EQ(cautions.TakeAtStoppage(false).size(), 2u);
}

TEST(PendingCautionsTest, MissingOffenderIsIgnored) {
  PendingCautions<int> cautions;
  cautions.Add(nullptr);
  EXPECT_TRUE(cautions.TakeAtStoppage(false).empty());
}

TEST(SetPieceRulesTest, DirectGoalKickCornerAndThrowInAreOffsideExempt) {
  EXPECT_TRUE(IsOffsideExemptRestart(e_SetPiece_GoalKick));
  EXPECT_TRUE(IsOffsideExemptRestart(e_SetPiece_Corner));
  EXPECT_TRUE(IsOffsideExemptRestart(e_SetPiece_ThrowIn));
}

TEST(SetPieceRulesTest,OpenPlayAndOtherRestartsStillCheckOffside) {
  EXPECT_FALSE(IsOffsideExemptRestart(e_SetPiece_None));
  EXPECT_FALSE(IsOffsideExemptRestart(e_SetPiece_FreeKick));
  EXPECT_FALSE(IsOffsideExemptRestart(e_SetPiece_KickOff));
  EXPECT_FALSE(IsOffsideExemptRestart(e_SetPiece_Penalty));
}
TEST(ShotAimTest, SmallLateCorrectionReachesRequestedDirection) {
  const blunted::Vector3 committed(1, 0, 0);
  const auto requested = committed.GetRotated2D(0.1f);
  const auto result = RefineShotDirection(committed, requested, 0.3f);
  EXPECT_NEAR(result.GetDistance(requested), 0.0f, 0.0001f);
}

TEST(ShotAimTest, LargeCorrectionsStayWithinCommitmentInBothDirections) {
  const blunted::Vector3 committed(1, 0, 0);
  for (float direction : {-1.0f, 1.0f}) {
    const auto requested = committed.GetRotated2D(direction * 1.0f);
    const auto result = RefineShotDirection(committed, requested, 0.3f);
    EXPECT_NEAR(result.GetAngle2D(committed), direction * 0.3f, 0.0001f);
    EXPECT_NEAR(result.GetLength(), 1.0f, 0.0001f);
  }
}

TEST(ShotAimTest, CorrectionAcrossAngleWrapUsesShortPath) {
  const auto committed = blunted::Vector3(1, 0, 0).GetRotated2D(3.1f);
  const auto requested = blunted::Vector3(1, 0, 0).GetRotated2D(-3.1f);
  const auto result = RefineShotDirection(committed, requested, 0.3f);
  EXPECT_NEAR(result.GetDistance(requested), 0.0f, 0.0001f);
}

TEST(ShotAimTest, ZeroAllowanceKeepsCommittedDirection) {
  const blunted::Vector3 committed(1, 0, 0);
  const blunted::Vector3 requested(0, 1, 0);
  EXPECT_NEAR(RefineShotDirection(committed, requested, 0).GetDistance(committed), 0, 0.0001f);
}

TEST(ShotStyleTest, IndividualModifiersKeepTheirStyle) {
  EXPECT_EQ(ResolveShotStyle(false, false), ShotStyle::Normal);
  EXPECT_EQ(ResolveShotStyle(true, false), ShotStyle::Chip);
  EXPECT_EQ(ResolveShotStyle(false, true), ShotStyle::Finesse);
}

TEST(ShotStyleTest, CombinedModifiersUseChipWithoutFinesseBonuses) {
  EXPECT_EQ(ResolveShotStyle(true, true), ShotStyle::Chip);
}
TEST(TeammateRunsTest, SpaceProbeLooksTowardsOpponentGoalForEitherSide) {
  EXPECT_FLOAT_EQ(AITactics::GetAttackingProbeX(20, 1, 10), 10);
  EXPECT_FLOAT_EQ(AITactics::GetAttackingProbeX(-20, -1, 10), -10);
  EXPECT_FLOAT_EQ(AITactics::GetAttackingProbeX(0, 1, 26), -26);
  EXPECT_FLOAT_EQ(AITactics::GetAttackingProbeX(0, -1, 26), 26);
}

TEST(TeammateRunsTest, EligibleOutfieldTeammateCanRun) {
  EXPECT_TRUE(AITactics::IsAutomaticRunnerEligible(true, false, false, false));
}

TEST(TeammateRunsTest, KeeperCarrierHumanAndInactivePlayersAreExcluded) {
  EXPECT_FALSE(AITactics::IsAutomaticRunnerEligible(true, false, true, false));
  EXPECT_FALSE(AITactics::IsAutomaticRunnerEligible(true, false, false, true));
  EXPECT_FALSE(AITactics::IsAutomaticRunnerEligible(true, true, false, false));
  EXPECT_FALSE(AITactics::IsAutomaticRunnerEligible(false, false, false, false));
}

TEST(ContinuousPressTest, TriggersAndLimits) {
  // Ball in their third, defender close: medium pressing doubles up.
  EXPECT_TRUE(AITactics::ShouldPressCarrier(.5f, .7f, 4.f, false, false, false));
  // Midfield, nothing special: stay in shape.
  EXPECT_FALSE(AITactics::ShouldPressCarrier(.5f, 0.f, 4.f, false, false, false));
  // Midfield, but the carrier is facing his own goal: press.
  EXPECT_TRUE(AITactics::ShouldPressCarrier(.5f, 0.f, 4.f, true, false, false));
  // Trapped at the touchline right after receiving: press.
  EXPECT_TRUE(AITactics::ShouldPressCarrier(.5f, 0.f, 4.f, false, true, true));
  // First defender not engaged: never.
  EXPECT_FALSE(AITactics::ShouldPressCarrier(1.f, .9f, 20.f, true, true, true));
  // Passive tactic: never.
  EXPECT_FALSE(AITactics::ShouldPressCarrier(0.f, .9f, 3.f, true, true, true));
}
// 2026.21.14 sprint model: realistic time to 90% of top speed, and the acceleration rating
// decides chases.
static float TimeTo90(float stat) {
  float v = 1.8f, t = 0.f;
  while (v < 7.2f && t < 5.f) {
    v = std::min(8.f, v + ufg::SprintAccelerationLimit(v, 8.f, stat) * .01f);
    t += .01f;
  }
  return t;
}
TEST(SprintModelTest, RealisticAndRatingDependent) {
  EXPECT_NEAR(TimeTo90(.5f), .97f, .08f);
  EXPECT_LT(TimeTo90(.9f), TimeTo90(.5f) * .85f);
  EXPECT_GT(TimeTo90(.3f), TimeTo90(.5f));
}
// 2027.59: a body has a limit; the agile hold a sharper turn.
TEST(SprintModelTest, GripIsHuman) {
  EXPECT_GT(ufg::GripLimit(.9f), ufg::GripLimit(.3f));
  EXPECT_GT(ufg::GripLimit(0.f), 10.f);
  EXPECT_LT(ufg::GripLimit(1.f), 17.f);
}
TEST(SprintModelTest, BreathIsSpentInASprintAndComesBack) {
  ufg::SprintBreath breath;
  const auto run = [&](float speed, float stamina, float seconds) {
    for (int i = 0; i < int(seconds * 100.f); i++)
      breath.Run(speed, 8.f, stamina, .01f);
  };
  run(7.8f, .6f, 3.f);
  EXPECT_FLOAT_EQ(ufg::Condition(1.f, breath.left).speed, 1.f);  // a normal burst costs nothing
  run(7.8f, .6f, 7.f);
  EXPECT_NEAR(ufg::Condition(1.f, breath.left).speed, ufg::Pressing.spentSpeed, .001f);
  EXPECT_LT(ufg::Condition(1.f, breath.left).turn, .8f);
  run(6.2f, .6f, 5.f);
  EXPECT_NEAR(ufg::Condition(1.f, breath.left).speed, ufg::Pressing.spentSpeed, .001f);  // still running hard: nothing comes back
  run(3.f, .6f, 5.f);
  EXPECT_GT(ufg::Condition(1.f, breath.left).speed, .98f);
  // Pressing costs two to two and a half times as much.
  ufg::SprintBreath runs, presses;
  for (int i = 0; i < 200; i++)
    runs.Run(7.8f, 8.f, .6f, .01f), presses.Run(7.8f, 8.f, .6f, .01f, ufg::Pressing.pressBreath);
  const float cost = (1.f - presses.left) / (1.f - runs.left);
  EXPECT_GE(cost, 2.f);
  EXPECT_LE(cost, 2.5f);
  ufg::SprintBreath strong = breath = ufg::SprintBreath(), weak;
  for (int i = 0; i < 600; i++)
    strong.Run(7.8f, 8.f, .95f, .01f), weak.Run(7.8f, 8.f, .2f, .01f);
  EXPECT_GT(strong.left, weak.left);
}

}  // namespace

TEST(GameplayAudit, BodiesKeepApartExceptForSlidingReach) {
  EXPECT_GT(GameplayTuning::MinimumBodyDistance(false), .45f);  // torso width
  EXPECT_LT(GameplayTuning::MinimumBodyDistance(true), GameplayTuning::MinimumBodyDistance(false));
  EXPECT_GT(GameplayTuning::MinimumBodyDistance(true), .3f);
}

TEST(GameplayAudit, OffTheBallSpotsKeepApartFromTeammates) {
  using blunted::Vector3;
  const Vector3 ball(30, 0, 0);
  // A spot right on top of a teammate, far from the ball, moves away by a clear margin.
  const Vector3 spread = ufg::SpreadFromTeammates(Vector3(0, 0, 0), {Vector3(0, .5f, 0)}, ball);
  EXPECT_GT((spread - Vector3(0, .5f, 0)).GetLength(), 2.f);
  // Nobody near: unchanged.
  const Vector3 alone = ufg::SpreadFromTeammates(Vector3(0, 0, 0), {Vector3(10, 0, 0)}, ball);
  EXPECT_FLOAT_EQ(alone.GetLength(), 0.f);
  // Next to the ball (support play) the push is weaker, and it is always bounded.
  const Vector3 nearBall = ufg::SpreadFromTeammates(ball, {ball + Vector3(0, .5f, 0)}, ball);
  EXPECT_LT((nearBall - ball).GetLength(), (spread - Vector3(0, 0, 0)).GetLength());
  const Vector3 crowd = ufg::SpreadFromTeammates(
      Vector3(0, 0, 0), {Vector3(0, .2f, 0), Vector3(.2f, 0, 0), Vector3(0, .3f, 0), Vector3(.1f, .1f, 0)},
      ball);
  EXPECT_LE(crowd.GetLength(), 4.001f);
}
