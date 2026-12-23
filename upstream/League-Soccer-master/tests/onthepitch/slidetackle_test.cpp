// UFG_MODIFIED_NOTICE: The sliding tackle for UFG Football Android, 2026-12-23.
#include "onthepitch/slidetackle.hpp"

#include <gtest/gtest.h>

#include <vector>

namespace {
using blunted::Vector3;
// He runs along +x at 6 m/s; the dribbler comes from the side.
ufg::SlideInput Chase(const Vector3& ball, const Vector3& carrier, const Vector3& pace, const Vector3& stick) {
  ufg::SlideInput in;
  in.man = Vector3(0);
  in.manVelocity = Vector3(6, 0, 0);
  in.facing = Vector3(1, 0, 0);
  in.stick = stick;
  in.ball = ball;
  in.carried = true;
  in.carrier = carrier;
  in.carrierVelocity = pace;
  return in;
}
std::vector<Vector3> Straight(float speed) {
  std::vector<Vector3> path;
  for (int i = 0; i < 62; i++)
    path.push_back(Vector3(ufg::SlideRun(speed, std::min(.55f, i * .01f)), 0, 0));
  return path;
}

TEST(SlideTackleTest, TheThumbGivesTheWayAndTheHelpFindsTheBall) {
  const auto read = ufg::ReadSlide(Chase(Vector3(2.f, .9f, .11f), Vector3(2.f, 1.5f, 0), Vector3(0, -1.f, 0), Vector3(1, 0, 0)));
  EXPECT_TRUE(read.reach);
  EXPECT_TRUE(read.clean);
  EXPECT_GT(read.way.coords[1], .15f);
  EXPECT_LE(std::fabs(read.way.GetAngle2D(Vector3(1, 0, 0))), ufg::Slide.help + .01f);
}

TEST(SlideTackleTest, AThumbThatPointsElsewhereIsObeyed) {
  const auto read = ufg::ReadSlide(Chase(Vector3(2.f, .3f, .11f), Vector3(2.4f, .3f, 0), Vector3(0), Vector3(-.2f, -1, 0)));
  EXPECT_FALSE(read.clean);
  EXPECT_LT(read.way.coords[1], -.9f);
}

TEST(SlideTackleTest, ARestingThumbSlidesAtTheBall) {
  const auto read = ufg::ReadSlide(Chase(Vector3(2.f, -.8f, .11f), Vector3(2.5f, -.8f, 0), Vector3(0), Vector3(0)));
  EXPECT_TRUE(read.clean);
  EXPECT_LT(read.way.coords[1], -.2f);
}

TEST(SlideTackleTest, NoLightThroughTheManOutOfReachOrInTheAir) {
  // from behind: the man is between him and the ball
  EXPECT_FALSE(ufg::ReadSlide(Chase(Vector3(2.4f, 0, .11f), Vector3(1.8f, 0, 0), Vector3(3, 0, 0), Vector3(1, 0, 0))).clean);
  EXPECT_FALSE(ufg::ReadSlide(Chase(Vector3(9.f, 0, .11f), Vector3(9.5f, 0, 0), Vector3(0), Vector3(1, 0, 0))).reach);
  EXPECT_FALSE(ufg::ReadSlide(Chase(Vector3(2.f, 0, 1.2f), Vector3(2.5f, 0, 0), Vector3(0), Vector3(1, 0, 0))).reach);
}

TEST(SlideTackleTest, TheLegFollowsABallThatIsMovedOnButNotForEver) {
  auto path = Straight(6.f);
  float steer = ufg::Slide.steer;
  EXPECT_LT(ufg::SteerSlide(path, Vector3(1, 0, 0), Vector3(2.4f, .6f, .11f), Vector3(0), 0, steer), .1f);
  EXPECT_NEAR(steer, ufg::Slide.steer - .6f, .12f);
  // the dribbler takes it a little further: what is left is used up, no more
  ufg::SteerSlide(path, Vector3(1, 0, 0), Vector3(2.4f, 1.4f, .11f), Vector3(0), 12, steer);
  EXPECT_GE(steer, -1e-4f);
  for (std::size_t i = 1; i < path.size(); i++)
    EXPECT_LT((path[i] - path[i - 1]).GetLength(), .16f) << i;  // never a jump
  auto other = Straight(6.f);
  float untouched = ufg::Slide.steer;
  ufg::SteerSlide(other, Vector3(1, 0, 0), Vector3(2.f, 4.f, .11f), Vector3(0), 0, untouched);
  EXPECT_FLOAT_EQ(untouched, ufg::Slide.steer);  // far off: he slides past it
}

TEST(SlideTackleTest, TheBallGoesToAMateOrStaysNearAndNeverFliesOff) {
  ufg::SlideStrike s;
  s.way = Vector3(1, 0, 0);
  s.skill = .8f;
  s.luck = .1f;
  s.mate = Vector3(7, 3, 0);
  const Vector3 pass = ufg::SlideBall(s);
  EXPECT_LT(std::fabs(pass.GetAngle2D(s.mate)), .01f);
  s.mate = Vector3(0);
  EXPECT_LT(ufg::SlideBall(s).GetLength(), 4.f);
  s.luck = .99f;
  EXPECT_LT(ufg::SlideBall(s).coords[2], 1.1f);
  s.ballVelocity = Vector3(-22, 0, 0);  // a shot
  const Vector3 block = ufg::SlideBall(s);
  EXPECT_GT(block.coords[0], 0.f);
  EXPECT_LT(block.GetLength(), 12.f);
}
}  // namespace
