// UFG_MODIFIED_NOTICE: Checks of the walk of a sent-off player (2027.57), 2026-12-22.
#include <gtest/gtest.h>

#include "film_check.hpp"
#include "onthepitch/cardsequence.hpp"
#include "onthepitch/sentoff.hpp"

using namespace ufg;

TEST(SentOff, HeWalksLikeAMan) {
  film::Motion motion;
  ASSERT_TRUE(motion.Parse(filmcheck::Read("sent_off.ufm")));
  filmcheck::Limits limits;
  limits.longest = .15f;  // he does not run and does not jump
  limits.runs = false;
  for (const char* name : {"anger", "walk"}) {
    ASSERT_NE(motion.Find(name), nullptr);
    filmcheck::Alive(*motion.Find(name), name, limits);
  }
  // The recording is longer than the scene plays of it.
  sentoff::Scene scene;
  EXPECT_LE(scene.TrackTime(1, sentoff::WalkCut), motion.Find("anger")->End());
  EXPECT_LE(scene.TrackTime(2, sentoff::TunnelCut), motion.Find("walk")->End());
  EXPECT_LE(scene.TrackTime(3, sentoff::Dark), motion.Find("walk")->End());
}

TEST(SentOff, FromEveryPlaceTheLensSeesHimAndHeLeavesOverTheLine) {
  film::Motion motion;
  ASSERT_TRUE(motion.Parse(filmcheck::Read("sent_off.ufm")));
  for (float x : {-50.f, -20.f, 0.f, 33.f, 52.f})
    for (float y : {-34.f, -12.f, 0.f, 20.f, 35.f})
      for (float a = 0; a < 6.2f; a += 1.1f) {
        sentoff::Scene s;
        s.Start(7, 90000, Vector3(x, y, 0), Vector3(std::cos(a), std::sin(a), 0), 55.f, 36.f);
        ASSERT_TRUE(s.active);
        sentoff::Lens before;
        int shotBefore = 0;
        for (int ms = sentoff::CutIn; ms < sentoff::Dark; ms += 33) {
          const int shot = s.Shot(ms);
          const auto lens = s.LensAt(motion, ms, 1.85f);
          film::Pose pose;
          ASSERT_TRUE(film::Motion::Sample(*motion.Find(s.TrackName(shot)), s.TrackTime(shot, ms), pose));
          const Vector3 chest = s.Origin(motion, shot) + sentoff::Turned(pose.root, s.yaw[shot]) + Vector3(0, 0, 1.3f);
          ASSERT_GT((chest - lens.eye).GetLength(), 1.6f) << ms;
          const float off = std::acos(std::min(1.f, float((chest - lens.eye).GetNormalized().GetDotProduct(
                                              (lens.focus - lens.eye).GetNormalized())))) * 57.3f;
          ASSERT_LT(off, lens.fov * .45f) << ms << " from " << x << "," << y;
          ASSERT_GT(lens.eye.coords[2], .3f);
          ASSERT_LT(std::fabs(lens.eye.coords[1]), 44.f);
          if (shot == shotBefore)
            ASSERT_LT((lens.eye - before.eye).GetLength(), .12f) << ms;
          before = lens;
          shotBefore = shot;
        }
        // The last shot: over the line in front of the main stand.
        film::Pose last;
        film::Motion::Sample(*motion.Find("walk"), s.TrackTime(3, sentoff::Dark), last);
        EXPECT_LT((s.Origin(motion, 3) + sentoff::Turned(last.root, s.yaw[3])).coords[1], -35.8f);
      }
}

TEST(SentOff, TheCardWaitsForHimToLeave) {
  CardSequence c;
  c.Start(7, true, false, 1000);
  c.walkOff_ms = sentoff::Dark;
  unsigned long leaving = 0, done = 0, prepare = 1200;
  for (unsigned long now = 1000; now < 40000 && !done; now += 10) {
    c.Update(now, 1.f, 1.f, c.phase == CardPhase::Approaching ? c.WantsClip(now) : true);
    if (c.phase == CardPhase::Leaving && !leaving)
      leaving = now;
    if (c.phase == CardPhase::Leaving) {
      EXPECT_TRUE(c.Active());
      EXPECT_FALSE(c.CardInHand(now));
      EXPECT_EQ(c.EffectiveAt_ms(now), leaving + sentoff::Dark);
      EXPECT_GT(c.HoldRestart(prepare, now), now);
    }
    if (c.phase == CardPhase::Done)
      done = now;
  }
  ASSERT_GT(leaving, 0ul);
  EXPECT_NEAR(double(done - leaving), sentoff::Dark + CardSequence::kAfterWalk_ms, 11.);
  EXPECT_EQ(c.HoldRestart(prepare + 99999, done), done);  // prepared in the dark
  // A tap closes the picture early.
  c.Start(7, false, true, 1000);
  c.walkOff_ms = sentoff::Dark;
  for (unsigned long now = 1000; now < 9000; now += 10) {
    c.Update(now, 1.f, 1.f, c.phase == CardPhase::Approaching ? c.WantsClip(now) : true);
    if (c.phase == CardPhase::Leaving && now == c.leavingAt_ms + 1000)
      c.HurryWalk(now, sentoff::SkipClose);
    if (c.phase == CardPhase::Leaving && now > c.leavingAt_ms + 1000)
      EXPECT_EQ(c.EffectiveAt_ms(now), c.leavingAt_ms + 1000 + sentoff::SkipClose);
  }
  EXPECT_EQ(c.phase, CardPhase::Done);
}
