#include "onthepitch/player/humanoid/footik.hpp"

#include <gtest/gtest.h>

using blunted::Quaternion;
using blunted::Vector3;
using namespace ufg::footik;

namespace {
float Dist(const Vector3& a, const Vector3& b) {
  return (a - b).GetLength();
}
}  // namespace

TEST(FootIkTest, RotationBetweenMapsDirection) {
  const Vector3 from(0, 0, -1), to(0.6f, -0.8f, 0);
  const Vector3 rotated = RotationBetween(from, to) * from;
  EXPECT_LT(Dist(rotated, to), 1e-4f);
  // Opposite directions still produce a valid half turn.
  EXPECT_LT(Dist(RotationBetween(from, -from) * from, -from), 1e-4f);
  // Identical directions give identity.
  EXPECT_LT(Dist(RotationBetween(to, to) * Vector3(1, 2, 3), Vector3(1, 2, 3)), 1e-4f);
}

TEST(FootIkTest, TwoBoneReachesTargetAndKeepsBoneLengths) {
  // Standing leg (hip 0.95 m, knee bent slightly forward = -y).
  const Vector3 hip(0.09f, 0, 0.95f), knee(0.09f, -0.04f, 0.53f), ankle(0.09f, 0, 0.09f);
  const float upper = Dist(hip, knee), lower = Dist(knee, ankle);
  const Vector3 target(0.11f, 0.06f, 0.12f);  // anchor a bit behind and outward

  const TwoBoneResult r = SolveTwoBone(hip, knee, ankle, target, Vector3(0, -1, 0));
  EXPECT_TRUE(r.reached);
  EXPECT_LT(Dist(r.ankle, target), 1e-4f);
  EXPECT_NEAR(Dist(hip, r.knee), upper, 1e-4f);
  EXPECT_NEAR(Dist(r.knee, r.ankle), lower, 1e-4f);
  // Knee still bends forward (same side as the clip's knee).
  EXPECT_LT(r.knee.coords[1], (hip.coords[1] + target.coords[1]) * 0.5f);
}

TEST(FootIkTest, TwoBoneClampsUnreachableTarget) {
  const Vector3 hip(0, 0, 0.95f), knee(0, -0.02f, 0.53f), ankle(0, 0, 0.09f);
  const TwoBoneResult r = SolveTwoBone(hip, knee, ankle, Vector3(0, 0, -1.0f), Vector3(0, -1, 0));
  EXPECT_FALSE(r.reached);
  EXPECT_NEAR(Dist(hip, r.knee), Dist(hip, knee), 1e-4f);
  EXPECT_NEAR(Dist(r.knee, r.ankle), Dist(knee, ankle), 1e-4f);
  EXPECT_LT(r.ankle.coords[2], ankle.coords[2]);  // straightened towards the target
}

TEST(FootIkTest, PlantedFootStaysOnAnchorWhileRootDrifts) {
  FootLock lock;
  Vector3 animAnkle(0, 0, 0.09f);
  Vector3 shown;
  for (int frame = 0; frame < 20; frame++) {  // root drifts 0.5 cm per 10 ms frame
    shown = UpdateFootLock(lock, animAnkle, true, 10.0f);
    animAnkle.coords[0] += 0.005f;
  }
  EXPECT_TRUE(lock.locked);
  EXPECT_FLOAT_EQ(lock.weight, 1.0f);
  // Plant is detected on the second frame, once the foot's speed is known.
  EXPECT_LT(Dist(shown.Get2D(), Vector3(0.005f, 0, 0)), 1e-5f);
  EXPECT_FLOAT_EQ(shown.coords[2], 0.09f);  // height follows the clip
}

TEST(FootIkTest, LiftOffBlendsBackToClip) {
  FootLock lock;
  Vector3 ankle(0, 0, 0.09f);
  for (int i = 0; i < 10; i++)
    UpdateFootLock(lock, ankle, true, 10.0f);
  ankle = Vector3(0.05f, 0, 0.20f);  // foot leaves the ground
  Vector3 shown;
  for (int i = 0; i < 12; i++)
    shown = UpdateFootLock(lock, ankle, true, 10.0f);
  EXPECT_FALSE(lock.locked);
  EXPECT_FLOAT_EQ(lock.weight, 0.0f);
  EXPECT_LT(Dist(shown, ankle), 1e-6f);
}

TEST(FootIkTest, LargeDriftDragsAnchorInsteadOfSnapping) {
  FootLockParams params;
  FootLock lock;
  Vector3 ankle(0, 0, 0.09f);
  for (int i = 0; i < 3; i++)
    UpdateFootLock(lock, ankle, true, 10.0f, params);
  ASSERT_TRUE(lock.locked);
  Vector3 previous = UpdateFootLock(lock, ankle, true, 10.0f, params);
  for (int i = 0; i < 40; i++) {  // root correction walks the clip foot away at 0.5 m/s
    ankle.coords[0] += 0.005f;
    const Vector3 shown = UpdateFootLock(lock, ankle, true, 10.0f, params);
    // Never faster than the clip foot itself: no snap.
    EXPECT_LE((shown - previous).Get2D().GetLength(), 0.005f + 1e-5f);
    previous = shown;
  }
  EXPECT_TRUE(lock.locked);
  EXPECT_NEAR((ankle - lock.anchor).Get2D().GetLength(), params.leashDistance, 1e-4f);
}

TEST(FootIkTest, FastClipFootEndsContact) {
  FootLock lock;
  Vector3 ankle(0, 0, 0.09f);
  for (int i = 0; i < 3; i++)
    UpdateFootLock(lock, ankle, true, 10.0f);
  ASSERT_TRUE(lock.locked);
  ankle.coords[1] -= 0.03f;  // 3 m/s while still low: foot is sliding/swinging
  UpdateFootLock(lock, ankle, true, 10.0f);
  EXPECT_FALSE(lock.contact);
  EXPECT_FALSE(lock.locked);
}

TEST(FootIkTest, FastLowSwingDoesNotPlant) {
  FootLock lock;
  Vector3 ankle(0, 0, 0.08f);
  for (int i = 0; i < 10; i++) {  // 5 m/s swing skimming the grass
    UpdateFootLock(lock, ankle, true, 10.0f);
    ankle.coords[1] -= 0.05f;
  }
  EXPECT_FALSE(lock.locked);
  EXPECT_FLOAT_EQ(lock.weight, 0.0f);
}

TEST(FootIkTest, DisallowedClipNeverLocks) {
  FootLock lock;
  const Vector3 ankle(0, 0, 0.05f);
  for (int i = 0; i < 10; i++)
    EXPECT_LT(Dist(UpdateFootLock(lock, ankle, false, 10.0f), ankle), 1e-6f);
  EXPECT_FALSE(lock.locked);
}

// 2027.12 strike IK -----------------------------------------------------------------------
TEST(StrikeIK, WeightPeaksAtTheTouchAndFadesBothWays) {
  using ufg::footik::StrikeWeight;
  EXPECT_FLOAT_EQ(StrikeWeight(0), 1.f);
  EXPECT_FLOAT_EQ(StrikeWeight(-12), 0.f);
  EXPECT_FLOAT_EQ(StrikeWeight(10), 0.f);
  EXPECT_FLOAT_EQ(StrikeWeight(-20), 0.f);
  EXPECT_GT(StrikeWeight(-2), StrikeWeight(-7));
  EXPECT_GT(StrikeWeight(1), StrikeWeight(6));
  for (float d = -12; d <= 10; d += .25f) {
    EXPECT_GE(StrikeWeight(d), 0.f);
    EXPECT_LE(StrikeWeight(d), 1.f);
  }
}

TEST(StrikeIK, OffsetIsLimitedAndBigMissesAreLeftAlone) {
  using ufg::footik::LimitStrikeOffset;
  const Vector3 small(.12f, -.05f, .02f);
  EXPECT_FLOAT_EQ((LimitStrikeOffset(small) - small).GetLength(), 0.f);
  // Vertical reach is capped (no leg stretched up to a bouncing ball).
  EXPECT_FLOAT_EQ(LimitStrikeOffset(Vector3(0, 0, .25f)).coords[2], .12f);
  // A real miss (simulation) is not hidden by a 50 cm leg stretch.
  EXPECT_FLOAT_EQ(LimitStrikeOffset(Vector3(.5f, 0, 0)).GetLength(), 0.f);
  // Between full and zero the correction fades continuously.
  const float a = LimitStrikeOffset(Vector3(.31f, 0, 0)).GetLength();
  const float b = LimitStrikeOffset(Vector3(.40f, 0, 0)).GetLength();
  EXPECT_GT(a, b);
  EXPECT_GT(b, 0.f);
  EXPECT_NEAR(LimitStrikeOffset(Vector3(.30f, 0, 0)).GetLength(), .30f, 1e-6f);
}
