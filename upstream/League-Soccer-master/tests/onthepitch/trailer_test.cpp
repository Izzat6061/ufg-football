// UFG_MODIFIED_NOTICE: Checks of the 2027.57 trailer for UFG Football Android, 2026-12-22.
#include <gtest/gtest.h>

#include "film_check.hpp"
#include "onthepitch/mobiletrailer.hpp"

using namespace ufg::trailer;
namespace film = ufg::film;

namespace {
const film::Reel& Recording() {
  static film::Reel reel;
  if (!reel.Loaded())
    reel.Parse(filmcheck::Read("trailer.ufm"));
  return reel;
}
Vector3 At(const char* name, float scene) {
  film::Pose p;
  const auto* track = Recording().motion.Find(name);
  return track && film::Motion::Sample(*track, scene, p) ? p.root : Vector3(999, 999, 0);
}
const char* const Stars[StarCount] = {"farrukh", "abdu", "neymar", "messi", "ronaldo"};
constexpr float Tall[StarCount] = {1.82f / 1.92f, 1.82f / 1.92f, 1.75f / 1.92f, 1.69f / 1.92f, 1.87f / 1.92f};
constexpr float Strike = 12.0f, Goal = 55.f;
}  // namespace

TEST(Trailer, TheFilmRunsInOrder) {
  Plan plan;
  ASSERT_TRUE(plan.Read(Recording()));
  const unsigned long parts[] = {0,          TitleEnd,    StadiumEnd,  HomeFansEnd, AwayFansEnd, BannerEnd, WalkFrontEnd,
                                 WalkSideEnd, AttackStart, plan.strike, plan.net,   plan.fans,   plan.joy,  plan.last,
                                 plan.end};
  for (size_t i = 1; i < std::size(parts); ++i)
    EXPECT_GT(parts[i], parts[i - 1]) << i;
  EXPECT_EQ(WalkEnd - WalkSideEnd, StarCount * StarShot + LastStarStays);
  EXPECT_EQ(WalkEnd, AttackStart);  // a plain cut, no emblem between the two halves (2027.57.1)
  EXPECT_EQ(plan.end, plan.last + EndCard);
  EXPECT_LT(plan.end, 80000ul);
  // A recording may run many times slower than the film: the match waits behind it all the same.
  EXPECT_GT(PreparePlaces, plan.end * 20);
}

TEST(Trailer, TheClockIsEvenAndTrue) {
  FilmClock clock;
  long long now = 5000000;
  double last = clock.Tick(now, false);
  EXPECT_DOUBLE_EQ(last, 0.);
  unsigned noise = 7;
  double worst = 0;
  for (int i = 1; i < 3600; i++) {
    noise = noise * 1103515245u + 12345u;
    now = 5000000 + (long long)(i * 16666.7) + (noise >> 16) % 6000;  // a trembling clock at 60 Hz
    const double shown = clock.Tick(now, false);
    ASSERT_GE(shown, last);
    if (i > 60)
      worst = std::max(worst, std::fabs(shown - last - 16.6667));
    ASSERT_NEAR(shown, i * 16.6667, 90.) << i;
    last = shown;
  }
  EXPECT_LT(worst, 2.);  // of the 6 ms the clock trembles by
  EXPECT_DOUBLE_EQ(clock.Tick(now + 900000, true), last);  // a pause holds the picture
  EXPECT_LT(clock.Tick(now + 916667, false) - last, 40.);
  EXPECT_GT(clock.Tick(now + 1116667, false) - last, 150.);  // a long hitch is made up at once
}

TEST(Trailer, TheStandsNeverFreeze) {
  Plan plan;
  ASSERT_TRUE(plan.Read(Recording()));
  for (float ms = 0; ms < float(plan.end) - 40.f; ms += 100.f / 6.f) {
    const float pace = (plan.CrowdSeconds(ms + 16.667f) - plan.CrowdSeconds(ms)) / .016667f;
    ASSERT_GT(pace, .55f) << ms;
    ASSERT_LT(pace, 1.1f) << ms;
    ASSERT_GE(Noise(plan, ms), .5f);
    ASSERT_LE(Noise(plan, ms), 1.f);
  }
  EXPECT_LT(Noise(plan, float(plan.net) + 300.f), .90f);  // one after the other
  EXPECT_FLOAT_EQ(Noise(plan, float(plan.net) + 900.f), 1.f);
  EXPECT_GE(plan.nets.size(), 1u);
}

TEST(Trailer, TheCastIsUniqueAndHasItsPlaces) {
  for (int i = 0; i < StarCount; ++i) {
    EXPECT_EQ(StarOf(StarIds[i]), i);
    for (int j = 0; j < i; ++j)
      EXPECT_GE(std::abs(WalkOrder(i) - WalkOrder(j)), 2);  // nobody behind a face in close-up
  }
  EXPECT_EQ(StarOf(NeymarFallback), int(Neymar));
  EXPECT_EQ(StarOf(12345678), -1);
  EXPECT_EQ(WalkOrder(-1), -1);
  EXPECT_EQ(WalkOrder(StarCount), -1);
}

TEST(Trailer, TwoColumnsWalkOutLikeMen) {
  for (int i = 0; i < WalkCount; i++) {
    const std::string name = "walk" + std::to_string(i);
    const auto* walk = Recording().motion.Find(name);
    ASSERT_NE(walk, nullptr);
    filmcheck::Limits limits;
    limits.longest = .12f;  // a walk never leaves the ground
    limits.runs = false;
    filmcheck::Alive(*walk, name, limits);
    // long enough for the latest start in it
    EXPECT_GT(walk->End(), 96 * .02f + (WalkEnd - WalkStart) * .001f);
  }
  for (int team = 0; team < 2; team++)
    for (int order = 0; order < 11; order++)
      for (unsigned id = 1; id < 40; id++) {
        const auto p = WalkoutPlace(team, order, id * 2654435761u);
        EXPECT_LT(std::fabs(std::fabs(p.position.coords[0]) - 1.18f), .13f);
        EXPECT_NEAR(p.position.coords[1], WalkLead - order * WalkGap, .17f);
        EXPECT_GE(p.walk, 0);
        EXPECT_LT(p.walk, WalkCount);
        // Nobody walks like the man before him, behind him or beside him.
        if (order > 0)
          EXPECT_NE(p.walk, WalkoutPlace(team, order - 1, id * 2654435761u).walk);
        if (team > 0)
          EXPECT_NE(p.walk, WalkoutPlace(0, order, id * 2654435761u).walk);
      }
}

// 2027.57.2: a man does not repeat the same step over and over, and nobody marches in step.
TEST(Trailer, NoWalkIsAnEndlessLoop) {
  for (int i = 0; i < WalkCount; i++) {
    const auto* walk = Recording().motion.Find("walk" + std::to_string(i));
    ASSERT_NE(walk, nullptr);
    float alike = 1e9f;
    for (float shift = .85f; shift < 2.7f; shift += .02f) {  // whatever the length of a double step
      float apart = 0;
      int n = 0;
      for (float t = 3.f; t < 12.f; t += .1f, n++) {
        film::Pose a, b;
        film::Motion::Sample(*walk, t, a);
        film::Motion::Sample(*walk, t + shift, b);
        const auto one = filmcheck::Stand(a), two = filmcheck::Stand(b);
        for (int s = 0; s < 2; s++)
          apart += ((one.hand[s] - one.joint[0]) - (two.hand[s] - two.joint[0])).GetLength();
      }
      alike = std::min(alike, apart / float(n * 2));
    }
    EXPECT_GT(alike, .012f) << "walk" << i;  // the hands: more than a centimetre from step to step
  }
}

// 2027.57.2: the ball leaves when the boot is at it - nobody kicks the air.
TEST(Trailer, TheBootMeetsTheBall) {
  const auto* ball = Recording().motion.Find("ball");
  ASSERT_NE(ball, nullptr);
  int kicks = 0;
  for (float t = .2f; t < Strike + .05f; t += .01f) {
    const float before = (At("ball", t) - At("ball", t - .02f)).GetLength() / .02f,
                after = (At("ball", t + .03f) - At("ball", t + .01f)).GetLength() / .02f;
    if (after - before < 6.f)
      continue;
    kicks++;
    float gap = 9;
    for (float at = t; at < t + .035f; at += .005f)  // the jump of the speed lies in these hundredths
      for (int i = 0; i < StarCount; i++) {
        film::Pose pose;
        film::Motion::Sample(*Recording().motion.Find(Stars[i]), at, pose);
        const auto body = filmcheck::Stand(pose);
        for (int s = 0; s < 2; s++)
          for (float along = -.06f; along < .19f; along += .03f)  // the boot from the heel to the toes
            gap = std::min(gap, float((body.joint[11 + s] + body.world[11 + s] * Vector3(0, -along, -.05f) -
                                       At("ball", at)).GetLength()));
      }
    EXPECT_LT(gap, .25f) << t;  // the ball's radius, half a boot and half a hundredth of a second
    t += .3f;
  }
  EXPECT_EQ(kicks, 5);  // four passes and the shot
}

TEST(Trailer, TheFootballersMoveLikeMen) {
  for (const char* name : {"farrukh", "abdu", "neymar", "messi", "ronaldo", "es0", "es1", "es2", "es3", "es4", "es5",
                           "es6", "es7", "es8", "es9", "uz0", "uz1", "uz2", "joy_ronaldo", "joy_messi", "joy_neymar",
                           "joy_abdu", "joy_farrukh"}) {
    const auto* track = Recording().motion.Find(name);
    ASSERT_NE(track, nullptr) << name;
    filmcheck::Limits limits;
    filmcheck::Alive(*track, name, limits);
  }
  filmcheck::Limits keeper;
  keeper.lies = true;
  ASSERT_NE(Recording().motion.Find("keeper"), nullptr);
  filmcheck::Alive(*Recording().motion.Find("keeper"), "keeper", keeper);
}

// 2027.57.3: the ball never jumps from one boot to the other: whenever it changes its way or its speed at
// once, a boot is at it.
TEST(Trailer, OnlyABootTurnsTheBall) {
  const auto way = [](float t) { return (At("ball", t + .01f) - At("ball", t - .01f)) * 50.f; };
  for (float t = .3f; t < Strike; t += .01f) {
    EXPECT_LT((At("ball", t) - At("ball", t - .01f)).GetLength(), .33f) << t;
    if ((way(t + .015f) - way(t - .015f)).Get2D().GetLength() < 2.2f)
      continue;
    float gap = 9;
    for (float at = t - .03f; at < t + .031f; at += .01f)
      for (int i = 0; i < StarCount; i++) {
        film::Pose pose;
        film::Motion::Sample(*Recording().motion.Find(Stars[i]), at, pose);
        const auto body = filmcheck::Stand(pose);
        const Vector3 foot(pose.root.coords[0], pose.root.coords[1], 0);
        for (int s = 0; s < 2; s++)
          for (float along = -.08f; along < .19f; along += .03f) {
            const Vector3 boot = body.joint[11 + s] + body.world[11 + s] * Vector3(0, -along, -.05f);
            gap = std::min(gap, float((foot + (boot - foot) * Tall[i] - At("ball", at)).GetLength()));
          }
      }
    EXPECT_LT(gap, .24f) << t;
  }
}

// 2027.57.3: ... and between two touches it only rolls. Seen from the man who has it, it is never on the
// other side of him within three frames: that looked as if it were put there.
TEST(Trailer, TheBallNeverJumpsBetweenTheFeet) {
  const struct {
    int man;
    float from, to;
  } spells[] = {{0, .2f, 1.95f}, {1, 3.6f, 4.45f}, {2, 5.98f, 7.95f}, {3, 9.6f, 10.45f}};
  for (const auto& spell : spells) {
    float most = 0, when = 0;
    for (float t = spell.from + .05f; t < spell.to; t += .01f) {
      const Vector3 now = At("ball", t) - At(Stars[spell.man], t),
                    before = At("ball", t - .05f) - At(Stars[spell.man], t - .05f);
      const float step = (now - before).Get2D().GetLength();
      if (step > most) {
        most = step;
        when = t;
      }
    }
    if (std::getenv("UFG_FILM_REPORT"))
      std::printf("film %-10s the ball moves %.3f m against him in 0.05 s at %.2f\n", Stars[spell.man], most, when);
    EXPECT_LT(most, .24f) << Stars[spell.man] << " at " << when;
  }
}

// 2027.57.3: the others do not look on while four men pass the ball: they run at it.
TEST(Trailer, TheOtherTeamPresses) {
  const float passes[] = {2.05f, 4.55f, 8.05f, 10.55f};
  for (float pass : passes) {
    const Vector3 ball = At("ball", pass - .1f);
    int running = 0, near = 0;
    for (int i = 0; i < 10; i++) {
      const std::string who = "es" + std::to_string(i);
      if ((At(who.c_str(), pass) - ball).Get2D().GetLength() > 11.f)
        continue;
      near++;
      float path = 0;
      for (float t = pass - 1.f; t < pass; t += .05f)
        path += (At(who.c_str(), t + .05f) - At(who.c_str(), t)).Get2D().GetLength();
      running += path > 2.4f;  // metres in the second before the pass; a walk is 1.4
    }
    if (std::getenv("UFG_FILM_REPORT"))
      std::printf("film pass at %.2f: %d near, %d of them running\n", pass, near, running);
    EXPECT_GE(running, 2) << pass;
    EXPECT_GE(running * 3, near * 2) << pass;  // two of three at least
  }
}

// 2027.57.3: the embrace of the five.
TEST(Trailer, NoArmGoesThroughABody) {
  std::vector<filmcheck::Man> men;
  for (int i : {4, 3, 2, 1, 0})
    men.push_back({Recording().motion.Find(std::string("joy_") + Stars[i]), Tall[i], std::string("joy_") + Stars[i]});
  filmcheck::ArmsOutside(men, 20.f, 30.9f);
  for (int i = 0; i < StarCount; i++)
    filmcheck::ArmsOutside({{Recording().motion.Find(Stars[i]), Tall[i], Stars[i]}}, .75f, 13.f);
}

TEST(Trailer, TheBallGoesFromManToManAndIntoTheTopCorner) {
  // Someone has it at his feet until it is played, and nobody else then.
  int owner = -1, passes = 0;
  std::vector<int> order;
  for (float t = 0.f; t < Strike + .02f; t += .02f) {
    const Vector3 ball = At("ball", t);
    ASSERT_GT(ball.coords[2], .08f) << t;  // never in the turf
    for (int i = 0; i < StarCount; i++)
      if ((At(Stars[i], t) - ball).Get2D().GetLength() < .75f && i != owner) {
        owner = i;
        order.push_back(i);
        passes++;
      }
  }
  EXPECT_EQ(order, (std::vector<int>{Farrukh, Abdujabborov, Neymar, Messi, Ronaldo}));
  // From distance, and it goes in under the bar, inside the post.
  float best = 9.f, when = 0.f;
  Vector3 cross;
  for (float t = Strike - .3f; t < 14.f; t += .005f) {
    const Vector3 ball = At("ball", t);
    if (ball.coords[0] >= Goal && best > 8.f) {
      best = 0.f;
      when = t;
      cross = ball;
    }
  }
  ASSERT_GT(when, 0.f);
  EXPECT_NEAR(when, NetLine, .06f);
  EXPECT_LT(std::fabs(cross.coords[1]), 3.66f - .11f);
  EXPECT_GT(std::fabs(cross.coords[1]), 2.7f);
  EXPECT_LT(cross.coords[2], 2.44f - .11f);
  EXPECT_GT(cross.coords[2], 1.7f);
  // The keeper throws himself to that side, near it and not through it.
  film::Pose pose;
  const auto* keeper = Recording().motion.Find("keeper");
  float reach = 9.f;
  for (float t = when - .35f; t < when + .1f; t += .01f) {
    ASSERT_TRUE(film::Motion::Sample(*keeper, t, pose));
    const auto body = filmcheck::Stand(pose);
    for (const auto& hand : body.hand)
      reach = std::min(reach, (hand - At("ball", t)).GetLength());
  }
  EXPECT_LT(reach, 1.6f);
  EXPECT_GT(reach, .12f);
}

TEST(Trailer, TheRecordedShotsFlowOneIntoAnother) {
  const auto& reel = Recording();
  Plan plan;
  ASSERT_TRUE(plan.Read(reel));
  // The fans and the emblem lie in the gaps of the reel.
  filmcheck::Shots(reel, 0.f, (plan.last - AttackStart) * .001f - .02f, 2.2f, .62f);
}

TEST(Trailer, TheCamerasStayInTheStadium) {
  for (unsigned long t = TitleEnd; t <= StadiumEnd; t += 50) {
    const Shot s = StadiumShot(float(t));
    EXPECT_LT(std::fabs(s.eye.coords[0]), 60.f);
    EXPECT_LT(std::fabs(s.eye.coords[1]), 60.f);
    EXPECT_GT(s.eye.coords[2], 1.f);
    EXPECT_LT(s.eye.coords[2], 34.f);
  }
  Shot before[2] = {WalkFrontShot(0), WalkSideShot(0)};
  for (float t = 1.f / 60.f; t < 2.55f; t += 1.f / 60.f) {
    const Shot now[2] = {WalkFrontShot(t), WalkSideShot(t)};
    for (int i = 0; i < 2; i++) {
      EXPECT_LT((now[i].eye - before[i].eye).GetLength(), .2f);
      EXPECT_GT(now[i].eye.coords[2], .25f);
      before[i] = now[i];
    }
    // From the front nobody is nearer to the lens than the captains.
    EXPECT_GT(now[0].eye.coords[1] - (WalkLead + WalkDistance(t)), 6.f);
  }
  for (int star = 0; star < StarCount; star++)
    for (float t = 0; t < StarShot * .001f; t += .1f) {
      const Vector3 at(-1.18f, -10.f, 0);
      const Shot s = StarWalkShot(star, at, 1.85f, t);
      EXPECT_GT((s.eye - at).Get2D().GetLength(), 2.4f);
      EXPECT_LT(s.focus.coords[2] - s.eye.coords[2], .8f);
      EXPECT_NEAR(s.focus.coords[2], 1.6f, .1f);
    }
}
