// UFG_MODIFIED_NOTICE: Checks of the 2027.56 trailer for UFG Football Android, 2026-12-22.
#include <gtest/gtest.h>

#include "onthepitch/mobiletrailer.hpp"

using namespace ufg::trailer;

TEST(Trailer, TheOpeningRunsInOrder) {
  const unsigned long parts[] = {0, TitleEnd, StadiumEnd, HomeFansEnd, AwayFansEnd, BannerEnd,
                                 WalkFrontEnd, WalkEnd, PreparePlaces, PresentationDuration, LineEnd};
  for (size_t i = 1; i < std::size(parts); ++i)
    EXPECT_GT(parts[i], parts[i - 1]) << i;
  EXPECT_EQ(WalkEnd - WalkFrontEnd, StarCount * StarShot);
  EXPECT_LT(LineEnd, 40000ul);  // nobody waits longer than that for the football
}

TEST(Trailer, TheTeamsTakeTheirPlacesInTheDark) {
  for (unsigned long t = WalkEnd; t <= LineEnd; t += 10)
    ASSERT_FLOAT_EQ(PresentationBlack(t), 1.f) << t;
  EXPECT_FLOAT_EQ(PresentationBlack(0), 1.f);
  float previous = 1.f;
  for (unsigned long t = TitleEnd; t < TitleEnd + 900; t += 10) {
    const float now = PresentationBlack(t);
    EXPECT_LE(now, previous);
    EXPECT_LT(previous - now, .05f);  // a fade, never a jump
    previous = now;
  }
  EXPECT_FLOAT_EQ(PresentationBlack((StadiumEnd + WalkEnd) / 2), 0.f);
}

TEST(Trailer, EveryWritingFadesAndComesInItsTime) {
  int seen[16] = {};
  float last = 0.f;
  int lastCard = 0;
  for (unsigned long t = 0; t < LineEnd; t += 10) {
    float alpha = -1.f;
    const int card = CardAt(t, alpha);
    ASSERT_GE(alpha, 0.f);
    ASSERT_LE(alpha, 1.f);
    ASSERT_LT(card, 15);
    if (card == lastCard)
      ASSERT_LT(std::fabs(alpha - last), .13f) << t;
    else
      ASSERT_LT(alpha, .1f) << t;  // a new one starts from nothing
    seen[card]++;
    last = alpha;
    lastCard = card;
    if (card >= 10) {
      EXPECT_EQ((t - WalkFrontEnd) / StarShot, (unsigned long)(card - 10));
      EXPECT_FLOAT_EQ(t < WalkEnd - (unsigned long)SleepMs ? PresentationBlack(t) : 0.f, 0.f);
    }
  }
  for (int card : {1, 3, 4, 10, 11, 12, 13, 14})
    EXPECT_GT(seen[card], 100) << card;
}

TEST(Trailer, TheCastIsUniqueAndHasItsPlaces) {
  for (int i = 0; i < StarCount; ++i) {
    EXPECT_EQ(StarOf(StarIds[i]), i);
    for (int j = 0; j < i; ++j) {
      EXPECT_NE(WalkOrder(i), WalkOrder(j));
      EXPECT_GE(std::abs(WalkOrder(i) - WalkOrder(j)), 2);  // nobody behind a face in close-up
    }
  }
  EXPECT_EQ(StarOf(NeymarFallback), int(Neymar));
  EXPECT_EQ(StarOf(12345678), -1);
  EXPECT_EQ(WalkOrder(-1), -1);
  EXPECT_EQ(WalkOrder(StarCount), -1);
}

TEST(Trailer, TheBallGoesFromManToMan) {
  EXPECT_EQ(Legs[0].from, Farrukh);
  EXPECT_EQ(Legs[LegCount - 1].to, Ronaldo);
  for (int i = 0; i < LegCount; ++i) {
    if (i)
      EXPECT_EQ(Legs[i].from, Legs[i - 1].to);
    EXPECT_LT(std::fabs(Legs[i].meet.x), 50.f);
    EXPECT_LT(std::fabs(Legs[i].meet.y), 32.f);
    const Place from = i ? Legs[i - 1].meet : Starts[Farrukh];
    const float way = std::hypot(Legs[i].meet.x - from.x, Legs[i].meet.y - from.y);
    EXPECT_GT(way, 6.f) << i;
    EXPECT_LT(way / Legs[i].speed, 2.f) << i;
  }
  // "From distance": the shot is taken well outside the box.
  EXPECT_LT(Legs[LegCount - 1].meet.x, 55.f - 22.f);
}

TEST(Trailer, TheShotGoesIntoTheTopCorner) {
  for (float side : {-1.f, 1.f})
    for (float shooter : {-4.f, 4.f}) {
      const Vector3 corner = TopCorner(side, shooter);
      EXPECT_LT(std::fabs(corner.coords[1]), 3.66f - .11f);
      EXPECT_GT(std::fabs(corner.coords[1]), 3.0f);
      EXPECT_LT(corner.coords[2], 2.44f - .11f);
      EXPECT_GT(corner.coords[2], 1.9f);
      EXPECT_LT(corner.coords[1] * shooter, 0.f);  // across the goal
      EXPECT_GT(corner.coords[0] * side, 55.f);
    }
}

TEST(Trailer, TheDiveRisesHoldsAndLands) {
  EXPECT_FLOAT_EQ(DiveStretch(0.f), 0.f);
  EXPECT_FLOAT_EQ(DiveStretch(900.f), 0.f);
  EXPECT_GT(DiveStretch(330.f), .95f);  // the ball passes him at about .3 s
  float previous = 0.f;
  for (float t = 0; t < 1000.f; t += 5.f) {
    const float now = DiveStretch(t);
    EXPECT_LT(std::fabs(now - previous), .05f) << t;
    previous = now;
  }
}

TEST(Trailer, TheCamerasStayInTheStadium) {
  for (unsigned long t = TitleEnd; t <= StadiumEnd; t += 50) {
    const Shot s = StadiumShot(t);
    EXPECT_LT(std::fabs(s.eye.coords[0]), 60.f);
    EXPECT_LT(std::fabs(s.eye.coords[1]), 60.f);
    EXPECT_GT(s.eye.coords[2], 1.f);
    EXPECT_LT(s.eye.coords[2], 34.f);
  }
  for (int star = 0; star < StarCount; ++star)
    for (float t = 0; t <= 1.7f; t += .1f) {
      const Vector3 at(-1.05f, -10.f, 0);
      const Shot s = StarWalkShot(star, at, 1.8f, t);
      EXPECT_GT((s.eye - at).Get2D().GetLength(), 2.f) << star;  // never inside anybody
      EXPECT_LT(s.eye.coords[2], 1.9f);
      EXPECT_GT(s.eye.coords[2], .8f);
    }
}
