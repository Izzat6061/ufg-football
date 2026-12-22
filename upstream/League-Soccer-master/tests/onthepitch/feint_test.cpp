// UFG_MODIFIED_NOTICE: Checks of the 2027.58 feints for UFG Football Android, 2026-12-22.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#include "onthepitch/feint.hpp"

using namespace ufg;

namespace {
// The variables of a clip as it is shipped, and the places of his hips.
struct Clip {
  std::string name;
  std::map<std::string, std::string> vars;
  std::vector<Vector3> root;  // every second frame
  int frames = 0;
};
std::vector<Clip> Clips() {
  std::vector<Clip> all;
  for (const auto& entry : std::filesystem::directory_iterator(UFG_ANIM_DIR "/special")) {
    const std::string name = entry.path().filename().string();
    if (name.rfind("ufg_feint_", 0) != 0)
      continue;
    Clip clip;
    clip.name = name;
    std::ifstream in(entry.path());
    std::string line, key;
    while (std::getline(in, line)) {
      if (line.rfind("player,", 0) == 0) {
        std::stringstream row(line.substr(7));
        std::string f, x, y, z;
        while (std::getline(row, f, ',') && std::getline(row, x, ',') && std::getline(row, y, ',') &&
               std::getline(row, z, ',')) {
          clip.root.push_back(Vector3(std::stof(x), std::stof(y), std::stof(z)));
          clip.frames = std::stoi(f) + 1;
        }
      } else if (line.size() > 2 && line[0] == '<' && line[1] != '/') {
        key = line.substr(1, line.find('>') - 1);
      } else if (!line.empty() && line[0] == '\t') {
        clip.vars[key] = line.substr(1);
      }
    }
    all.push_back(clip);
  }
  return all;
}
FeintTrack TrackOf(const Clip& c, bool mirrored = false) {
  return ReadFeintTrack(c.vars.at("ufg_ball"), c.vars.at("ufg_release"), c.vars.at("ufg_speed"), mirrored);
}
}  // namespace

TEST(Feint, EveryFeintHasItsClips) {
  std::map<int, int> count;
  for (const Clip& c : Clips()) {
    EXPECT_EQ(c.vars.at("type"), "special") << c.name;
    count[std::atoi(c.vars.at("specialvar1").c_str())]++;
  }
  EXPECT_EQ(count[int(Feint::Step)], 3);
  EXPECT_EQ(count[int(Feint::DoubleStep)], 3);
  EXPECT_EQ(count[int(Feint::Drop)], 3);
  EXPECT_EQ(count[int(Feint::Rainbow)], 2);
  for (const auto& [id, n] : count)
    EXPECT_TRUE(IsFeint(id)) << id;
  EXPECT_FALSE(IsFeint(4));
  EXPECT_FALSE(IsFeint(45));
}

TEST(Feint, TheBallStaysAtHisFeetAndNeverJumps) {
  for (const Clip& c : Clips()) {
    const FeintTrack track = TrackOf(c);
    ASSERT_TRUE(track.Good()) << c.name;
    EXPECT_LT(track.release, c.frames - 10) << c.name;
    EXPECT_GT(track.speed, 1.5f) << c.name;
    const bool flick = std::atoi(c.vars.at("specialvar1").c_str()) == int(Feint::Rainbow);
    for (int f = 0; f < track.release; f++) {
      const Vector3 a = track.At(f), b = track.At(f + 1);
      EXPECT_LT((b - a).GetLength() * 100.f, flick ? 9.f : 8.6f) << c.name << " " << f;
      EXPECT_GE(a.coords[2], .10f) << c.name << " " << f;
      const Vector3 hips = c.root.at(std::size_t(f / 2)).Get2D();
      EXPECT_LT((a.Get2D() - hips).GetLength(), .95f) << c.name << " " << f;
      if (!flick) {
        EXPECT_LT(a.coords[2], .13f) << c.name << " " << f;
      }
    }
  }
}

TEST(Feint, AfterwardsHeGoesToTheSideAskedFor) {
  for (const Clip& c : Clips()) {
    const Vector3 last = c.root.back(), before = c.root[c.root.size() - 5];
    if (std::atoi(c.vars.at("specialvar1").c_str()) == int(Feint::Rainbow)) {
      EXPECT_LT(last.coords[1], before.coords[1]) << c.name;
      continue;
    }
    EXPECT_LT(last.coords[0], before.coords[0] - .01f) << c.name;  // made to his right (-x)
    EXPECT_LT(last.coords[1], before.coords[1]) << c.name;
    // and the mirrored one has the ball on the other side
    const FeintTrack right = TrackOf(c), left = TrackOf(c, true);
    for (int f = 0; f <= right.release; f += 3) {
      EXPECT_NEAR(right.At(f).coords[0], -left.At(f).coords[0], 1e-5f);
      EXPECT_NEAR(right.At(f).coords[1], left.At(f).coords[1], 1e-5f);
    }
  }
}

TEST(Feint, ABrokenClipIsRefusedNotPlayed) {
  EXPECT_FALSE(ReadFeintTrack("", "60", "4", false).Good());
  EXPECT_FALSE(ReadFeintTrack("0 -0.5 0.11 0 -0.6", "60", "4", false).Good());
  EXPECT_FALSE(ReadFeintTrack("nan nan nan", "60", "4", false).Good());
  const FeintTrack tooLong = ReadFeintTrack("0 0 .11 0 -1 .11 0 -2 .11", "600", "0", false);
  EXPECT_EQ(tooLong.release, 8);
  EXPECT_NEAR(tooLong.speed, 4.f, 1e-6f);
  EXPECT_NEAR(tooLong.At(999).coords[1], -2.f, 1e-5f);
  EXPECT_NEAR(tooLong.At(-5).coords[1], 0.f, 1e-5f);
}

TEST(Feint, WhoMakesWhich) {
  EXPECT_EQ(SidewaysFeint(.50f, false, 3.f), Feint::Step);
  EXPECT_EQ(SidewaysFeint(.85f, false, 3.f), Feint::DoubleStep);
  EXPECT_EQ(SidewaysFeint(.85f, true, 3.f), Feint::Drop);
  EXPECT_EQ(SidewaysFeint(.85f, false, 1.f), Feint::Step);  // no time for two
}

TEST(Feint, OnlyWithTheBallAtHisFeet) {
  EXPECT_TRUE(FeintBallReady(Feint::Step, .6f, .1f, .11f, .5f));
  EXPECT_FALSE(FeintBallReady(Feint::None, .6f, .1f, .11f, .5f));
  EXPECT_FALSE(FeintBallReady(Feint::Step, 2.f, .1f, .11f, .5f));   // it runs away
  EXPECT_FALSE(FeintBallReady(Feint::Step, -.4f, .1f, .11f, .5f));  // behind him
  EXPECT_FALSE(FeintBallReady(Feint::Step, .6f, .9f, .11f, .5f));   // beside him
  EXPECT_FALSE(FeintBallReady(Feint::Step, .6f, .1f, .8f, .5f));    // in the air
  EXPECT_FALSE(FeintBallReady(Feint::Step, .6f, .1f, .11f, 9.f));   // a pass flying past
}

TEST(Feint, TheStartIsSmooth) {
  EXPECT_NEAR(FeintGap(0), 1.f, 1e-6f);
  EXPECT_NEAR(FeintGap(kFeintFade), 0.f, 1e-6f);
  for (int f = 0; f < kFeintFade; f++)
    EXPECT_GE(FeintGap(f), FeintGap(f + 1));
  for (float speed : {.5f, 2.f, 4.f, 6.5f, 8.f})
    for (float clip : {2.4f, 4.f, 6.f}) {
      const FeintPace pace = PaceOfFeint(speed, clip);
      // the first step goes as fast as he was going (as far as legs can)
      const float first = pace.scale * clip * .01f + pace.Rest(1) - pace.Rest(0);
      if (std::fabs(speed - pace.scale * clip) < 3.4f) {
        EXPECT_NEAR(first, speed * .01f, .0015f) << speed << " " << clip;
      }
      // and nobody walks backwards
      for (int f = 0; f < 60; f++)
        EXPECT_GT(pace.scale * clip * .01f + pace.Rest(f + 1) - pace.Rest(f), -.012f);
    }
}

TEST(Feint, AGoodDribblerFoolsMoreAndAGoodDefenderLess) {
  const auto share = [](Feint kind, float dribble, float eye, float level, float distance) {
    int n = 0;
    for (int i = 0; i < 1000; i++)
      n += FeintFools(kind, dribble, eye, level, distance, (i + .5f) / 1000.f);
    return n / 1000.f;
  };
  EXPECT_GT(share(Feint::DoubleStep, .9f, .6f, 0, 2.f), share(Feint::DoubleStep, .5f, .6f, 0, 2.f) + .15f);
  EXPECT_GT(share(Feint::DoubleStep, .8f, .4f, 0, 2.f), share(Feint::DoubleStep, .8f, .9f, 0, 2.f) + .15f);
  EXPECT_GT(share(Feint::Step, .8f, .6f, -.2f, 2.f), share(Feint::Step, .8f, .6f, .2f, 2.f) + .2f);
  EXPECT_EQ(share(Feint::Step, .9f, .1f, 0, 6.f), 0.f);
  // never a certainty, never hopeless
  EXPECT_LT(share(Feint::Rainbow, 1.f, 0.f, -.2f, 2.f), .95f);
  EXPECT_GT(share(Feint::Step, .3f, 1.f, .2f, 2.f), .10f);
  EXPECT_GT(FeintFallsAfter_ms(.9f), FeintFallsAfter_ms(.2f));
  EXPECT_GT(FeintStaysFooled_ms(.9f, .4f), FeintStaysFooled_ms(.5f, .9f));
}

TEST(Feint, TheFlickGoesOverHisHeadAndHeCanReachIt) {
  for (float speed : {2.f, 3.5f, 6.f})
    for (float dribble : {.55f, .8f, .95f})
      for (float luck : {0.f, .5f, 1.f}) {
        const FeintFlick flick = FlickOf(speed, dribble, luck, 1.f);
        // a free flight from the heel, half a metre behind him and half a metre high
        const float over = .5f / (flick.metres / flick.seconds - speed);  // when it is above him
        EXPECT_GT(FlickHeight(flick, .53f, over), dribble > .7f ? 1.98f : 1.85f)
            << speed << " " << dribble << " " << luck;
        EXPECT_LT(FlickHeight(flick, .53f, flick.seconds * .5f), 3.4f);
        EXPECT_NEAR(FlickHeight(flick, .53f, flick.seconds), .11f, 1e-3f);
        EXPECT_LT(flick.metres - .5f - speed * flick.seconds, 3.f);  // and he runs onto it
        EXPECT_LT(std::fabs(flick.aside), .2f);
      }
  EXPECT_LT(std::fabs(FlickOf(4, .95f, 1, 1).aside), std::fabs(FlickOf(4, .55f, 1, 1).aside));
}

TEST(Feint, TheComputerUsesThemWithMeasure) {
  EXPECT_EQ(CpuFeintChance(.4f, 1.f, 2.5f), 0.f);
  EXPECT_EQ(CpuFeintChance(.9f, 1.f, 8.f), 0.f);
  EXPECT_EQ(CpuFeintChance(.9f, 1.f, 1.f), 0.f);
  EXPECT_GT(CpuFeintChance(.9f, .6f, 2.5f), CpuFeintChance(.6f, .6f, 2.5f));
  EXPECT_LE(CpuFeintChance(1.f, 1.f, 2.5f), .35f);
}
