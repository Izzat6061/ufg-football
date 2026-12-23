#ifndef _HPP_FOOTBALL_ONTHEPITCH_BALLPHYSICS
#define _HPP_FOOTBALL_ONTHEPITCH_BALLPHYSICS

#include "base/math/vector3.hpp"

struct BallPhysicsConfig {
  float ballRadius = 0.11f;
  // 2027.59: these are the numbers of the ball itself (ball.cpp reads them), so what plans a pass or
  // a shot beforehand uses the same ball; before it had its own, slower one.
  float bounce = 0.62f;        // 1 = full bounce, 0 = no bounce
  float linearBounce = 0.06f;  // bigger = more brake force
  // More aerodynamic drag: long balls and lofted passes fade realistically
  // instead of carrying flat at full pace all the way.
  // 2026.21.3: 0.017 -> 0.014. A real ball (Cd~0.2-0.25, 0.43 kg) is ~0.011;
  // 0.017 bled ~60% too much pace from shots and long balls in flight.
  float drag = 0.014f;
  // 2027.59: a ball let off a one metre ramp (3.1 m/s) has to roll 4 to 8 m on a good pitch; it
  // stopped after 2.9 m (0.04 and 1.38), as in tall grass. Now 4.4 m.
  float friction = 0.018f;
  float linearFriction = 0.95f;
  float gravity = -9.81f;
  float grassHeight = 0.025f;

  // Weather effects (roadmap 3.8). Defaults are zero so a calm, dry pitch
  // behaves identically to the original physics.
  // Wind is an acceleration (m/s^2) applied to the ball while it is airborne;
  // it bends passes, crosses and long shots off-line.
  blunted::Vector3 wind = blunted::Vector3(0.0f, 0.0f, 0.0f);
  // Pitch wetness in [0, 1]. A wet pitch is slicker, so the ball skids and
  // retains more speed along the ground (less grass friction).
  float wetness = 0.0f;
  // 2027.60: how hard it rains, for the water that stands on the grass (wetpitch.hpp).
  float rain = 0.0f;
};

struct BallPhysicsState {
  blunted::Vector3 position;
  blunted::Vector3 momentum;
};

struct BallGroundInteraction {
  float frictionFactor = 0.0f;
  float grassInfluenceBias = 0.0f;
};

BallGroundInteraction ApplyBallMotionForces(BallPhysicsState& state, const BallPhysicsConfig& config,
                                            float timeStep_s);

#endif
