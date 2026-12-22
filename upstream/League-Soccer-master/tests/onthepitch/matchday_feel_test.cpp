// UFG Football 2027.54: preferred foot, quicker kicks, meeting the ball, important matches and
// the presentation shot of the supporters' banner.
#include <gtest/gtest.h>

#include <cmath>

#include "data/preferredfoot.hpp"
#include "onthepitch/mobiledribble.hpp"
#include "onthepitch/mobilematchintro.hpp"
#include "onthepitch/mobiletifo.hpp"
#include "onthepitch/receptionmove.hpp"

namespace {
using namespace ufg;
using blunted::Vector3;

TEST(PreferredFootTest, KnownPlayersHaveTheirRealFoot) {
  EXPECT_TRUE(PrefersLeftFoot("Lionel Messi", 1, FootSide::RightWing));
  EXPECT_TRUE(PrefersLeftFoot("Erling Haaland", 2, FootSide::Other));
  EXPECT_FALSE(PrefersLeftFoot("Vini Jr.", 3, FootSide::LeftWing));
  EXPECT_FALSE(PrefersLeftFoot("João Cancelo", 4, FootSide::LeftBack));
}

TEST(PreferredFootTest, TheRestFollowTheirPosition) {
  for (FootSide side : {FootSide::Keeper, FootSide::LeftBack, FootSide::LeftWing,
                        FootSide::RightBack, FootSide::RightWing, FootSide::CentreBack,
                        FootSide::Other}) {
    int left = 0;
    for (int id = 1; id <= 10000; id++)
      left += PrefersLeftFoot("Somebody", id, side);
    EXPECT_NEAR(left / 100.f, float(LeftFootShare(side)), 2.5f);
    EXPECT_EQ(PrefersLeftFoot("Somebody", 77, side), PrefersLeftFoot("Somebody", 77, side));
  }
}

TEST(MobileKickTest, OnlyTheLongBackSwingIsCut) {
  EXPECT_EQ(MobileKickEntryFrame(10), 0);
  EXPECT_EQ(MobileKickEntryFrame(MobileKickBackSwing), 0);
  for (int touch = 1; touch < 60; touch++) {
    const int entry = MobileKickEntryFrame(touch);
    EXPECT_GE(entry, 0);
    EXPECT_LE(entry, 12);
    EXPECT_GE(touch - entry, std::min(touch, MobileKickBackSwing));
  }
}

TEST(MobileKickTest, AFinishedTouchIsLeftWhenTheThumbAsksForSomethingElse) {
  EXPECT_FALSE(MobileTailLeaves(0, 2.f, 0.f));  // the foot is still on the ball
  EXPECT_TRUE(MobileTailLeaves(MobileTailFrames, 1.f, 0.f));
  EXPECT_TRUE(MobileTailLeaves(MobileTailFrames, 0.f, 3.f));
  EXPECT_FALSE(MobileTailLeaves(30, .1f, .2f));  // same direction, same pace: play it out
  EXPECT_FALSE(MobileTouchMayBeRechosen(10, 12, 2.f));  // too close to the contact
}

TEST(MeetTheBallTest, HeComesToABallRolledAtHim) {
  const Vector3 man(0, 0, 0), ball(12, 0, .11f), none(0);
  const auto hard = MeetTheBall(man, ball, Vector3(-14, 0, 0), 20.f, 7.f, none);
  ASSERT_TRUE(hard.active);
  EXPECT_GT(hard.direction.coords[0], .9f);
  EXPECT_GE(hard.velocity, 2.4f);
  const auto slow = MeetTheBall(man, ball, Vector3(-5, 0, 0), 20.f, 7.f, none);
  const auto pressed = MeetTheBall(man, ball, Vector3(-5, 0, 0), 2.f, 7.f, none);
  EXPECT_GT(slow.velocity, hard.velocity);
  EXPECT_GT(pressed.velocity, slow.velocity);
  EXPECT_LE(pressed.velocity, 7.f);
  // short steps just before the touch
  const auto late = MeetTheBall(man, Vector3(2, 0, .11f), Vector3(-10, 0, 0), 20.f, 7.f, none);
  EXPECT_LT(late.velocity, hard.velocity);
}

TEST(MeetTheBallTest, HeKeepsOutOfItOtherwise) {
  const Vector3 man(0, 0, 0), ball(12, 0, .11f), none(0);
  EXPECT_FALSE(MeetTheBall(man, ball, Vector3(9, 0, 0), 20.f, 7.f, none).active);    // away
  EXPECT_FALSE(MeetTheBall(man, ball, Vector3(-2, 9, 0), 20.f, 7.f, none).active);   // past him
  EXPECT_FALSE(MeetTheBall(man, Vector3(12, 0, 3), Vector3(-9, 0, 0), 20.f, 7.f, none).active);
}

TEST(MeetTheBallTest, AThumbHeldTheWayOfThePassSendsHimOnWithTheBall) {
  const Vector3 man(0, 0, 0), ball(12, 0, .11f), on(-1, 0, 0), aside(0, 1, 0);
  const auto run = MeetTheBall(man, ball, Vector3(-12, 0, 0), 20.f, 7.f, on);
  ASSERT_TRUE(run.active);
  EXPECT_LT(run.direction.coords[0], -.9f);
  EXPECT_GT(run.velocity, 3.f);
  EXPECT_LT(run.velocity, 12.f * .5f);  // the ball catches up with him
  // a slow ball, an opponent close, or a thumb to the side: he comes to it
  EXPECT_GT(MeetTheBall(man, ball, Vector3(-5, 0, 0), 20.f, 7.f, on).direction.coords[0], .9f);
  EXPECT_GT(MeetTheBall(man, ball, Vector3(-12, 0, 0), 2.f, 7.f, on).direction.coords[0], .9f);
  EXPECT_GT(MeetTheBall(man, ball, Vector3(-12, 0, 0), 20.f, 7.f, aside).direction.coords[0], .9f);
}

TEST(ImportantMatchTest, EveryFourthMatchAndEveryKnockOut) {
  for (int n = 1; n <= 12; n++) {
    EXPECT_EQ(CompetitionImportance("league", n, 10, n, false),
              n % 4 == 0 ? kBigMatch : kOrdinaryMatch);
    EXPECT_EQ(SeriesImportance(n), n % 4 == 0 ? kBigMatch : kOrdinaryMatch);
  }
  EXPECT_EQ(CompetitionImportance("league", 34, 9, 34, true), kBigMatch);
  EXPECT_EQ(CompetitionImportance("cup", 1, 16, 1, false), kPlayoff);
  EXPECT_EQ(CompetitionImportance("cup", 3, 4, 3, false), kQuarterFinal);
  EXPECT_EQ(CompetitionImportance("cup", 4, 2, 4, false), kSemiFinal);
  EXPECT_EQ(CompetitionImportance("cup", 5, 1, 5, false), kFinal);
  EXPECT_EQ(CompetitionImportance("champions", 9, 8, 9, false), kPlayoff);
  EXPECT_EQ(CompetitionImportance("champions", 3, 18, 3, false), kOrdinaryMatch);
  EXPECT_EQ(CompetitionImportance("nations", 10, 4, 4, false), kQuarterFinal);
}

TEST(ImportantMatchTest, TheBannerRisesOnceAndStays) {
  EXPECT_FLOAT_EQ(TifoRaise(-1.f), 0.f);
  float before = 0;
  for (float t = 0; t < 9.f; t += .05f) {
    const float now = TifoRaise(t);
    EXPECT_GE(now, before - 1e-5f);
    EXPECT_LE(now, 1.f);
    before = now;
  }
  EXPECT_FLOAT_EQ(before, 1.f);
}

TEST(ImportantMatchTest, TheShotIsSlowAndTheRestOfThePresentationIsUnchanged) {
  for (bool fans : {false, true}) {
    const unsigned long from = TifoShotStart_ms(fans), to = from + kTifoShotLength_ms;
    for (unsigned long ms = 0; ms < from; ms += 100)
      EXPECT_LT((SampleMatchIntro(ms, fans, true).eye - SampleMatchIntro(ms, fans).eye).GetLength(),
                1e-4f);
    for (unsigned long ms = to; ms <= to + 14000; ms += 100) {
      const auto a = SampleMatchIntro(ms, fans, true),
                 b = SampleMatchIntro(ms - kTifoShotLength_ms, fans);
      EXPECT_LT((a.eye - b.eye).GetLength(), 1e-4f);
    }
    MatchIntroFrame last = SampleMatchIntro(from, fans, true);
    for (unsigned long ms = from + 10; ms < to; ms += 10) {
      const auto f = SampleMatchIntro(ms, fans, true);
      EXPECT_LT((f.eye - last.eye).GetLength(), .05f);       // below 5 m/s: a man walking
      EXPECT_LT((f.focus - last.focus).GetLength(), .05f);
      EXPECT_LT(std::fabs(f.fov - last.fov), .06f);
      EXPECT_GT(f.eye.coords[2], 1.5f);
      EXPECT_LT(std::fabs(f.eye.coords[0]), 50.f);
      last = f;
    }
    // The whole banner is in the frame at the end (16:9, vertical field of view).
    const Vector3 d = last.focus - last.eye;
    const float pitch = std::atan2(d.coords[2], d.Get2D().GetLength()) * 57.29578f;
    const auto elevation = [&](float x, float z) {
      return std::atan2(z - last.eye.coords[2], std::fabs(-x - last.eye.coords[0])) * 57.29578f;
    };
    EXPECT_GT(elevation(kTifoLowerX, kTifoLowerZ), pitch - last.fov * .5f);
    EXPECT_LT(elevation(kTifoUpperX, kTifoUpperZ), pitch + last.fov * .5f);
  }
}
}  // namespace

// 2027.56: a short match card, nobody on the pitch, black while the teams take their places.
TEST(PresentationTest, ThePlanIsShortAndEndsBehindBlack) {
  for (bool fans : {false, true})
    for (bool tifo : {false, true}) {
      const IntroPlan p = PlanIntro(fans, tifo);
      EXPECT_LE(p.cardEnd - p.cardStart, 3000ul);
      EXPECT_LE(p.cardEnd, p.fans);
      EXPECT_LE(p.fans, p.tifo);
      EXPECT_LE(p.tifo, p.heroes);
      EXPECT_LT(p.heroes, p.homeLineUp);
      EXPECT_LT(p.homeLineUp, p.awayLineUp);
      EXPECT_LT(p.awayLineUp, p.fade);
      EXPECT_LT(p.end, tifo ? 33000ul : 23500ul);
      // places taken, camera changed: both inside the black; the whistle after it has opened
      EXPECT_GE(kIntroPlaces_ms, kIntroFade_ms);
      EXPECT_LT(kIntroPlaces_ms, kIntroEnd_ms);
      EXPECT_LT(kIntroEnd_ms, kIntroFade_ms + kIntroBlack_ms);
      EXPECT_GT(kIntroWhistle_ms, kIntroOut_ms + 500);
      unsigned long since = 0;
      EXPECT_EQ(HeroShotAt(p.heroes - 10, fans, tifo, since), 0);
      EXPECT_EQ(HeroShotAt(p.heroes, fans, tifo, since), 1);
      EXPECT_EQ(HeroShotAt(p.homeLineUp - 10, fans, tifo, since), 2);
      EXPECT_EQ(HeroShotAt(p.homeLineUp, fans, tifo, since), 0);
      // inside each shot the camera never jumps
      MatchIntroFrame last = SampleMatchIntro(p.homeLineUp, fans, tifo);
      for (unsigned long ms = p.homeLineUp + 10; ms < p.end; ms += 10) {
        const auto f = SampleMatchIntro(ms, fans, tifo);
        EXPECT_LT((f.eye - last.eye).GetLength(), .06f);
        last = f;
      }
    }
  // the star stands outside the pitch (its half width is 36 m)
  EXPECT_GT(HeroSpot(1).coords[1], 37.f);
  EXPECT_GT(HeroSpot(2).coords[1], 37.f);
}
