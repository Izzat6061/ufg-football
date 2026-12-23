// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-23.
#include <gtest/gtest.h>

#include "onthepitch/bodycontact.hpp"
#include "onthepitch/mobiledribble.hpp"
using blunted::Vector3;

namespace {
ufg::DribbleRun Chase(Vector3 run, Vector3 ball, Vector3 rolls, Vector3 stick, float wants = 5.5f) {
  return ufg::RunToOwnBall(Vector3(0), run, ball, rolls, stick, wants, 8.3f);
}
}  // namespace

TEST(DribbleTouch, StaysCloserWithARivalNear) {
  ufg::DribbleTouch free, near;
  near.opponent = 1.f;
  for (float pace = 1.f; pace <= 8.5f; pace += .5f) {
    free.pace = near.pace = free.wants = near.wants = pace;
    EXPECT_LE(ufg::NextTouch(near), ufg::NextTouch(free));
    EXPECT_LE(ufg::DribblePush(near), ufg::DribblePush(free) + .05f);
    // never slower than his run, never so fast that it runs away from him
    EXPECT_GT(ufg::DribblePush(near), pace - .6f);
    EXPECT_LT(ufg::DribblePush(free), pace + 1.5f);
  }
}
TEST(DribbleTouch, ABallThatIsFarAheadIsPushedLess) {
  ufg::DribbleTouch at, ahead;
  at.ahead = .2f, ahead.ahead = 1.f;
  EXPECT_GT(ufg::DribblePush(at), ufg::DribblePush(ahead));
}
TEST(DribbleRun, LeavesTheThumbAloneWithTheBallAtHisFeet) {
  EXPECT_FALSE(Chase({5.5f, 0, 0}, {.35f, .05f, 0}, {5.6f, 0, 0}, {1, 0, 0}).active);
  EXPECT_FALSE(Chase({5.5f, 0, 0}, {6.f, 0, 0}, {5.6f, 0, 0}, {1, 0, 0}).active);
}
TEST(DribbleRun, GoesAfterABallThatRanOn) {
  const auto r = Chase({5.5f, 0, 0}, {1.4f, 0, 0}, {6.f, 0, 0}, {0, 1, 0});
  ASSERT_TRUE(r.active);
  EXPECT_GT(r.direction.coords[0], .8f);  // to the ball first, the thumb's way after the touch
  EXPECT_GT(r.velocity, 6.f);
}
TEST(DribbleRun, TurnsBackToABallBehindHim) {
  const auto r = Chase({5.f, 0, 0}, {-.8f, 0, 0}, {.5f, 0, 0}, {1, 0, 0});
  ASSERT_TRUE(r.active);
  EXPECT_LT(r.direction.coords[0], -.5f);
  EXPECT_LE(r.velocity, 8.3f);
}
TEST(BodyContact, ShoulderToShoulderIsNoCollision) {
  const float together = ufg::BumpShare({5.5f, 0, 0}, {5.2f, .4f, 0});
  const float headOn = ufg::BumpShare({5.5f, 0, 0}, {-3.f, 0, 0});
  EXPECT_NEAR(together, ufg::BodyContact.softShare, .001f);
  EXPECT_NEAR(headOn, 1.f, .001f);
  EXPECT_LT(ufg::BumpShare({5, 0, 0}, {3, 0, 0}), ufg::BumpShare({5, 0, 0}, {2, 0, 0}));
}
