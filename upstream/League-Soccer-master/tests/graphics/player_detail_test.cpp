// 2027.59: the smoothed, shaded players: who gets how much of it, and how a slow phone gets less.
#include <gtest/gtest.h>
#include <vector>
#include "onthepitch/donorocclusion.hpp"
#include "systems/graphics/mobile_context_policy.hpp"
#include "systems/graphics/mobile_player_detail.hpp"
namespace {
int Frames(ufg::PlayerDetailGovernor& g, int count, float ms, bool live = true) {
  int level = g.Level();
  for (int i = 0; i < count; i++)
    level = g.Frame(ms, 16.7f, live);
  return level;
}
TEST(PlayerDetail, SmoothGameKeepsEverything) {
  ufg::PlayerDetailGovernor g;
  EXPECT_EQ(Frames(g, 3600, 16.7f), 3);
  // A single hitch now and then is not a slow phone.
  for (int i = 0; i < 30; i++) {
    Frames(g, 59, 16.7f);
    EXPECT_EQ(Frames(g, 1, 60.f), 3);
  }
}
TEST(PlayerDetail, SlowPhoneGetsLessAtOnceAndNotForMenus) {
  ufg::PlayerDetailGovernor g;
  EXPECT_EQ(Frames(g, 1000, 33.f, false), 3);  // a menu
  EXPECT_EQ(Frames(g, 5, 900.f), 3);           // loading
  EXPECT_EQ(Frames(g, 60, 33.f), 2);
  EXPECT_EQ(Frames(g, 60, 33.f), 1);
  EXPECT_EQ(Frames(g, 60, 33.f), 0);
  EXPECT_EQ(Frames(g, 600, 33.f), 0);
}
TEST(PlayerDetail, ReturnsInABreakAfterACalmWhileAndWaitsLongerWhenItFails) {
  ufg::PlayerDetailGovernor g;
  Frames(g, 60, 33.f);
  EXPECT_EQ(Frames(g, 60 * 25, 16.7f), 2);
  EXPECT_EQ(Frames(g, 10, 16.7f, false), 2);  // too early
  EXPECT_EQ(Frames(g, 60 * 600, 16.7f), 2);   // 2027.62: never while the ball is in play
  EXPECT_EQ(Frames(g, 10, 16.7f, false), 3);
  EXPECT_EQ(Frames(g, 60, 33.f), 2);          // it did not work: the next try after a minute
  EXPECT_EQ(Frames(g, 60 * 45, 16.7f), 2);
  EXPECT_EQ(Frames(g, 10, 16.7f, false), 2);
  EXPECT_EQ(Frames(g, 60 * 25, 16.7f), 2);
  EXPECT_EQ(Frames(g, 10, 16.7f, false), 3);
}
TEST(PlayerDetail, SharesAndShadows) {
  EXPECT_FLOAT_EQ(ufg::PlayerSampleShare(3), 1.f);
  EXPECT_FLOAT_EQ(ufg::PlayerSampleShare(2), .5f);
  EXPECT_FLOAT_EQ(ufg::PlayerSampleShare(1), 0.f);
  EXPECT_FALSE(ufg::PlayerSelfShadows(3, 0));
  EXPECT_FALSE(ufg::PlayerSelfShadows(0, 2));
  EXPECT_TRUE(ufg::PlayerSelfShadows(1, 1));
  EXPECT_FLOAT_EQ(ufg::SelfShadowStrength(120.f), 0.f);
  EXPECT_FLOAT_EQ(ufg::SelfShadowStrength(260.f), 1.f);
  EXPECT_LT(ufg::SelfShadowStrength(150.f), ufg::SelfShadowStrength(170.f));
  for (int n = 1; n <= 16; n++)
    EXPECT_GE(ufg::SelfShadowGrid(n) * ufg::SelfShadowGrid(n), n);
}
TEST(PlayerDetail, ContextFallsBackToWhatTheDeviceHas) {
  std::vector<int> asked;
  const auto device = [&](int most) {
    return [&asked, most](int samples, bool) {
      asked.push_back(samples);
      return samples <= most;
    };
  };
  EXPECT_TRUE(ufg::CreateMobileContext(2, device(4)));
  EXPECT_EQ(asked, (std::vector<int>{4}));
  asked.clear();
  EXPECT_TRUE(ufg::CreateMobileContext(1, device(4)));
  EXPECT_EQ(asked, (std::vector<int>{2}));
  asked.clear();
  EXPECT_TRUE(ufg::CreateMobileContext(2, device(0)));  // no multisampling at all
  EXPECT_EQ(asked.back(), 0);
  asked.clear();
  EXPECT_TRUE(ufg::CreateMobileContext(0, device(4)));
  EXPECT_EQ(asked, (std::vector<int>{0}));
}
TEST(DonorOcclusion, ReadsOnlyAFileOfThisModel) {
  ufg::DonorAsset asset;
  asset.parts.resize(2);
  asset.parts[0].vertices.resize(3);
  asset.parts[1].vertices.resize(1);
  const auto u32 = [](uint32_t v) { return std::string(reinterpret_cast<const char*>(&v), 4); };
  const std::string good = std::string("UFGOCC1\0", 8) + u32(2) + u32(3) + "\x01\x02\x03" + u32(1) + "\x09";
  const auto shade = ufg::ParseDonorOcclusion(good, asset);
  ASSERT_EQ(shade.size(), 2u);
  EXPECT_EQ(shade[0], (std::vector<uint8_t>{1, 2, 3}));
  EXPECT_EQ(shade[1], (std::vector<uint8_t>{9}));
  for (size_t n = 0; n < good.size(); n++)  // cut off anywhere: nothing, and no crash
    EXPECT_TRUE(ufg::ParseDonorOcclusion(good.substr(0, n), asset).empty());
  EXPECT_TRUE(ufg::ParseDonorOcclusion(good + "x", asset).empty());
  asset.parts[1].vertices.resize(2);  // the model was changed: its old shade does not fit
  EXPECT_TRUE(ufg::ParseDonorOcclusion(good, asset).empty());
}
}  // namespace
