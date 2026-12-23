#include "onthepitch/shotsolver.hpp"
#include <gtest/gtest.h>

#include "onthepitch/ballphysics.hpp"

namespace {

constexpr float kEpsilon = 1e-4f;

TEST(BallPhysicsTest, GravityActsBeforeDrag) {
  BallPhysicsConfig config;
  config.drag = 0.0f;
  config.friction = 0.0f;
  config.linearFriction = 0.0f;

  BallPhysicsState state{blunted::Vector3(0.0f, 0.0f, 1.0f), blunted::Vector3(10.0f, 0.0f, 10.0f)};
  ApplyBallMotionForces(state, config, 0.1f);

  EXPECT_NEAR(state.momentum.coords[0], 10.0f, kEpsilon);
  EXPECT_NEAR(state.momentum.coords[1], 0.0f, kEpsilon);
  EXPECT_NEAR(state.momentum.coords[2], 9.019f, kEpsilon);
}

TEST(BallPhysicsTest, DragReducesAirborneSpeed) {
  BallPhysicsConfig config;
  config.gravity = 0.0f;
  config.friction = 0.0f;
  config.linearFriction = 0.0f;

  BallPhysicsState state{blunted::Vector3(0.0f, 0.0f, 1.0f), blunted::Vector3(10.0f, 0.0f, 0.0f)};
  ApplyBallMotionForces(state, config, 0.1f);

  // Quadratic drag: v - drag * v^2 * dt (independent of the tuned coefficient).
  EXPECT_NEAR(state.momentum.GetLength(), 10.0f - config.drag * 100.0f * 0.1f, kEpsilon);
  EXPECT_LT(state.momentum.GetLength(), 10.0f);
}

TEST(BallPhysicsTest, BounceClampsBallToGroundAndReturnsImpactStrength) {
  BallPhysicsConfig config;
  config.gravity = 0.0f;
  config.drag = 0.0f;
  config.friction = 0.0f;
  config.linearFriction = 0.0f;

  BallPhysicsState state{blunted::Vector3(0.0f, 0.0f, 0.05f), blunted::Vector3(0.0f, 0.0f, -10.0f)};
  const BallGroundInteraction interaction = ApplyBallMotionForces(state, config, 0.1f);

  EXPECT_NEAR(state.position.coords[2], config.ballRadius, kEpsilon);
  EXPECT_NEAR(state.momentum.coords[2], 6.14f, kEpsilon);  // 10 * bounce - linearBounce
  EXPECT_NEAR(interaction.frictionFactor, 9.5f / 12.0f, kEpsilon);
}

// 2027.43: hard landings keep less of their speed; a wet pitch bounces lower.
TEST(BallPhysicsTest, HardLandingAndWetPitchBounceLower) {
  BallPhysicsConfig config;
  config.gravity = 0.0f;
  config.drag = 0.0f;
  config.friction = 0.0f;
  config.linearFriction = 0.0f;
  config.linearBounce = 0.0f;
  BallPhysicsState soft{blunted::Vector3(0.0f, 0.0f, 0.05f), blunted::Vector3(0.0f, 0.0f, -8.0f)};
  BallPhysicsState hard{blunted::Vector3(0.0f, 0.0f, 0.05f), blunted::Vector3(0.0f, 0.0f, -25.0f)};
  ApplyBallMotionForces(soft, config, 0.01f);
  ApplyBallMotionForces(hard, config, 0.01f);
  EXPECT_NEAR(soft.momentum.coords[2] / 8.0f, config.bounce, kEpsilon);
  EXPECT_NEAR(hard.momentum.coords[2] / 25.0f, config.bounce * 0.75f, kEpsilon);
  BallPhysicsConfig wet = config;
  wet.wetness = 1.0f;
  BallPhysicsState wetState{blunted::Vector3(0.0f, 0.0f, 0.05f), blunted::Vector3(0.0f, 0.0f, -8.0f)};
  ApplyBallMotionForces(wetState, wet, 0.01f);
  EXPECT_NEAR(wetState.momentum.coords[2] / 8.0f, config.bounce * 0.9f, kEpsilon);
}

TEST(BallPhysicsTest, GroundFrictionSlowsRollingBall) {
  BallPhysicsConfig config;
  config.gravity = 0.0f;
  config.drag = 0.0f;

  BallPhysicsState state{
      blunted::Vector3(0.0f, 0.0f, config.ballRadius), blunted::Vector3(5.0f, 0.0f, 0.0f)};
  const BallGroundInteraction interaction = ApplyBallMotionForces(state, config, 0.1f);

  EXPECT_NEAR(state.momentum.coords[0], 4.86f, kEpsilon);
  EXPECT_NEAR(state.momentum.coords[1], 0.0f, kEpsilon);
  EXPECT_NEAR(interaction.grassInfluenceBias, 1.0f, kEpsilon);
}

// 2027.59: the test of a real pitch: let off a one metre ramp (3.1 m/s) a ball rolls 4 to 8 m. And a
// pass along the ground still has pace after 20 m, as a real one has.
TEST(BallPhysicsTest, RollsAsFarAsOnARealPitch) {
  const auto roll = [](float speed, float until, float& left) {
    const BallPhysicsConfig config;
    BallPhysicsState state{blunted::Vector3(0.0f, 0.0f, config.ballRadius), blunted::Vector3(speed, 0.0f, 0.0f)};
    for (int i = 0; i < 2000 && state.momentum.coords[0] > 0.01f && state.position.coords[0] < until; i++) {
      ApplyBallMotionForces(state, config, 0.01f);
      state.position += state.momentum * 0.01f;
    }
    left = state.momentum.coords[0];
    return state.position.coords[0];
  };
  float left = 0.0f;
  const float ramp = roll(3.1f, 100.0f, left);
  EXPECT_GT(ramp, 4.0f);
  EXPECT_LT(ramp, 8.0f);
  EXPECT_GE(roll(15.0f, 20.0f, left), 20.0f);
  EXPECT_GT(left, 4.0f);
  EXPECT_LT(left, 9.0f);
}

TEST(BallPhysicsTest, AirborneBallAvoidsGrassFriction) {
  BallPhysicsConfig config;
  config.gravity = 0.0f;
  config.drag = 0.0f;

  BallPhysicsState state{blunted::Vector3(0.0f, 0.0f, config.ballRadius + config.grassHeight + 0.05f),
                         blunted::Vector3(5.0f, 1.0f, 0.0f)};
  const BallGroundInteraction interaction = ApplyBallMotionForces(state, config, 0.1f);

  EXPECT_NEAR(state.momentum.coords[0], 5.0f, kEpsilon);
  EXPECT_NEAR(state.momentum.coords[1], 1.0f, kEpsilon);
  EXPECT_NEAR(interaction.grassInfluenceBias, 0.0f, kEpsilon);
}

TEST(BallPhysicsTest, WindBendsAirborneBall) {
  BallPhysicsConfig config;
  config.gravity = 0.0f;
  config.drag = 0.0f;
  config.friction = 0.0f;
  config.linearFriction = 0.0f;
  config.wind = blunted::Vector3(5.0f, 0.0f, 0.0f);

  // High above the grass, so the ball is fully airborne (airborneFactor == 1).
  BallPhysicsState state{blunted::Vector3(0.0f, 0.0f, 1.0f), blunted::Vector3(10.0f, 0.0f, 0.0f)};
  ApplyBallMotionForces(state, config, 0.1f);

  // Wind acceleration of 5 m/s^2 over 0.1s adds 0.5 m/s downwind.
  EXPECT_NEAR(state.momentum.coords[0], 10.5f, kEpsilon);
  EXPECT_NEAR(state.momentum.coords[1], 0.0f, kEpsilon);
}

TEST(BallPhysicsTest, WindDoesNotShoveGroundedBall) {
  BallPhysicsConfig config;
  config.gravity = 0.0f;
  config.drag = 0.0f;
  config.wind = blunted::Vector3(5.0f, 0.0f, 0.0f);

  // Resting in the grass: friction dominates and wind is shielded out, so the
  // result matches GroundFrictionSlowsRollingBall exactly.
  BallPhysicsState state{blunted::Vector3(0.0f, 0.0f, config.ballRadius),
                         blunted::Vector3(5.0f, 0.0f, 0.0f)};
  ApplyBallMotionForces(state, config, 0.1f);

  EXPECT_NEAR(state.momentum.coords[0], 4.86f, kEpsilon);
  EXPECT_NEAR(state.momentum.coords[1], 0.0f, kEpsilon);
}

TEST(BallPhysicsTest, WetPitchLetsBallSkid) {
  BallPhysicsConfig dryConfig;
  dryConfig.gravity = 0.0f;
  dryConfig.drag = 0.0f;

  BallPhysicsConfig wetConfig = dryConfig;
  wetConfig.wetness = 1.0f;

  BallPhysicsState dryState{blunted::Vector3(0.0f, 0.0f, dryConfig.ballRadius),
                            blunted::Vector3(5.0f, 0.0f, 0.0f)};
  BallPhysicsState wetState{blunted::Vector3(0.0f, 0.0f, wetConfig.ballRadius),
                            blunted::Vector3(5.0f, 0.0f, 0.0f)};

  ApplyBallMotionForces(dryState, dryConfig, 0.1f);
  ApplyBallMotionForces(wetState, wetConfig, 0.1f);

  // A soaked pitch halves ground friction, so the ball keeps more speed.
  EXPECT_NEAR(dryState.momentum.coords[0], 4.86f, kEpsilon);
  EXPECT_NEAR(wetState.momentum.coords[0], 4.93f, kEpsilon);
  EXPECT_GT(wetState.momentum.coords[0], dryState.momentum.coords[0]);
}

}  // namespace

// 2026.21.14: a 25 m shot at 26 m/s with a defender 9 m in front clears him and dips under the
// bar thanks to topspin (Magnus dip integrated the way Ball::Process does).
TEST(ShotSolverTest, LongShotClearsDefenderAndDipsUnderBar) {
  using blunted::Vector3;
  const Vector3 origin(27.5f, 0.f, .11f), dir(1.f, 0.f, 0.f), defender(36.5f, .3f, 0.f);
  BallPhysicsConfig physics;
  const float h =
      ufg::SolveShotElevation(origin, dir, 26.f, 25.f, 1.5f, &defender, 1, .06f, physics, 24.f);
  EXPECT_GT(h, .06f);
  BallPhysicsState s{origin, (dir + Vector3(0, 0, h)).GetNormalized() * 26.f};
  const Vector3 spin(0, 24.f * .007f, 0);
  float atDefender = -1, atGoal = -1;
  for (int n = 0; n < 400 && atGoal < 0; n++) {
    ApplyBallMotionForces(s, physics, .01f);
    const float x = std::min(1.f, s.momentum.GetLength() / 70.f);
    s.momentum += (s.momentum.GetNormalized(Vector3(0)) * (std::pow(std::sin(x * 3.14159265f * .94f), 2.6f) * 30.f))
                      .GetCrossProduct(-spin) * .01f;
    s.position += s.momentum * .01f;
    if (atDefender < 0 && s.position.coords[0] >= 36.5f) atDefender = s.position.coords[2];
    if (s.position.coords[0] >= 52.5f) atGoal = s.position.coords[2];
  }
  EXPECT_GE(atDefender, 2.0f);
  EXPECT_GT(atGoal, .2f);
  EXPECT_LT(atGoal, 2.44f);
}

TEST(ShotSolverTest, ClearLaneKeepsFallback) {
  using blunted::Vector3;
  const Vector3 origin(27.5f, 0.f, .11f), dir(1.f, 0.f, 0.f), aside(34.5f, 4.f, 0.f);
  EXPECT_FLOAT_EQ(ufg::SolveShotElevation(origin, dir, 30.f, 25.f, 1.5f, &aside, 1, .06f), .06f);
}

