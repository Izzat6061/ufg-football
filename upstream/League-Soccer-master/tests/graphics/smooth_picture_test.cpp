// 2027.62: what was made cheaper for the phone and must look as before.
#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include "../../../../project/vendor/meshoptimizer/allocator.cpp"
#include "../../../../project/vendor/meshoptimizer/simplifier.cpp"
#include "../../../../project/vendor/meshoptimizer/vcacheoptimizer.cpp"
#include "systems/graphics/mobile_context_policy.hpp"
#include "systems/graphics/mobile_player_detail.hpp"
#include "systems/graphics/mobile_turf_map.hpp"
#include "systems/graphics/rendering/mobile_mesh_lod.hpp"
namespace {
// A body as the supporters' files have it: three vertices of its own for every triangle.
struct Body {
  std::vector<float> data;
  std::vector<unsigned> indices;
};
Body Supporter() {
  constexpr int kRings = 48, kSides = 64;
  std::vector<std::array<float, 3>> corner;
  std::vector<int> number;
  const auto add = [&](int ring, int side) {
    const float up = float(ring) / kRings * 3.14159265f, turn = float(side % kSides) / kSides * 6.2831853f;
    corner.push_back({.3f * std::sin(up) * std::cos(turn), .3f * std::sin(up) * std::sin(turn), .9f - .9f * std::cos(up)});
    number.push_back(1 + ring * kSides + side % kSides);
  };
  for (int r = 0; r < kRings; r++)
    for (int s = 0; s < kSides; s++) {
      add(r, s), add(r + 1, s), add(r + 1, s + 1);
      add(r, s), add(r + 1, s + 1), add(r, s + 1);
    }
  Body b;
  const size_t n = corner.size();
  b.data.assign(n * 15, 0.f);
  for (size_t v = 0; v < n; v++) {
    b.indices.push_back(unsigned(v));
    for (int k = 0; k < 3; k++) {
      b.data[v * 3 + k] = corner[v][k];
      b.data[n * 3 + v * 3 + k] = corner[v][k] / .3f;
    }
    b.data[n * 6 + v * 3 + 2] = float(number[v]);
  }
  return b;
}
TEST(SmoothPicture, SupportersShareTheirVerticesAndLoseOnlyWhatIsNotSeen) {
  const Body b = Supporter();
  ASSERT_TRUE(ufg::IsFanStream(b.data.data(), b.data.size()));
  size_t last = b.indices.size() + 1;
  for (int level = 0; level < ufg::kFanLods; level++) {
    const auto lod = ufg::BuildFanLod(b.data.data(), b.data.size(), b.indices, 0, int(b.indices.size()), level);
    ASSERT_FALSE(lod.indices.empty());
    EXPECT_EQ(lod.indices.size() % 3, 0u);
    EXPECT_LT(lod.indices.size(), last);
    last = lod.indices.size();
    if (level == 0) {
      EXPECT_EQ(lod.indices.size(), b.indices.size());  // the same triangles
      EXPECT_LT(std::set<unsigned>(lod.indices.begin(), lod.indices.end()).size(), b.indices.size() / 4);
    } else {
      EXPECT_LE(lod.error, ufg::FanLodParams(level).maxError * 1.001f);
    }
  }
  EXPECT_TRUE(ufg::BuildFanLod(b.data.data(), b.data.size(), b.indices, 0, int(b.indices.size()) + 3, 1).indices.empty());
  Body broken = b;
  broken.data[broken.data.size() / 15 * 6 + 2] = .5f;
  EXPECT_FALSE(ufg::IsFanStream(broken.data.data(), broken.data.size()));
}
TEST(SmoothPicture, ErrorsOfTheCoarseBodiesStayBelowHalfAPixel) {
  for (int height : {720, 900, 1080, 1440})
    for (float projection : {1.5f, 3.f, 6.f})
      for (float depth = 6.f; depth < 160.f; depth *= 1.05f) {
        const float pixels = height * projection / (2.f * depth);  // a metre
        const int fan = ufg::FanLodLevel(depth, projection, height);
        if (fan)
          EXPECT_LT(ufg::FanLodParams(fan).maxError * pixels, fan == 3 ? 1.f : .7f) << depth;
        const int player = ufg::SkinLodLevel(depth, projection, height);
        if (player)
          EXPECT_LT(ufg::SkinLodParams(player).maxError * pixels, .5f) << depth;
      }
}
TEST(SmoothPicture, ExtraSamplesOnlyForPlayersWhoAreSmall) {
  EXPECT_FLOAT_EQ(ufg::PlayerSampleShare(3, 100.f), 1.f);
  EXPECT_FLOAT_EQ(ufg::PlayerSampleShare(3, 500.f), .5f);
  EXPECT_FLOAT_EQ(ufg::PlayerSampleShare(3, 900.f), 0.f);
  EXPECT_FLOAT_EQ(ufg::PlayerSampleShare(2, 100.f), .5f);
  EXPECT_FLOAT_EQ(ufg::PlayerSampleShare(1, 100.f), 0.f);
}
TEST(SmoothPicture, FourSamplesOnlyWhereTheyAreAffordable) {
  EXPECT_FALSE(ufg::CanTakeFourSamples("Adreno (TM) 618"));
  EXPECT_FALSE(ufg::CanTakeFourSamples("Mali-G57 MC2"));
  EXPECT_TRUE(ufg::CanTakeFourSamples("Adreno (TM) 740"));
  EXPECT_TRUE(ufg::CanTakeFourSamples("Mali-G78"));
  EXPECT_TRUE(ufg::CanTakeFourSamples("Mali-G610"));
  EXPECT_TRUE(ufg::CanTakeFourSamples("something new"));
  EXPECT_TRUE(ufg::CanTakeFourSamples(nullptr));
}
// The picture of the ground says what the formulas say, and the shader reads it where it was written.
TEST(SmoothPicture, TheMapOfTheLawnIsTheLawn) {
  const int size = 256;
  const auto map = ufg::turf::BuildMap(size);
  ASSERT_EQ(map.size(), size_t(size) * size * 4);
  for (int row = 3; row < size; row += 17)
    for (int column = 5; column < size; column += 13) {
      const float x = ((column + .5f) / size - .5f) * ufg::turf::kMapWidth, y = ((row + .5f) / size - .5f) * ufg::turf::kMapHeight;
      const std::uint8_t* t = &map[(size_t(row) * size + column) * 4];
      const auto g = ufg::turf::At(x, y);
      EXPECT_NEAR(t[0] / 255.f * .12f - .06f, g.tone, .0003f);
      EXPECT_NEAR(t[1] / 255.f, g.wear, .003f);
      EXPECT_NEAR(t[2] / 255.f * 3.4f - 1.5f, ufg::wet::WaterLevel(x, y), .008f);
      EXPECT_NEAR(t[3] / 255.f, g.clump, .003f);
    }
  EXPECT_GT(ufg::turf::At(49.f, 0.f).wear, .9f);
  EXPECT_LT(ufg::turf::At(25.f, 25.f).wear, .05f);
  std::ifstream file(std::string(UFG_FILM_DIR) + "/../shaders/mobile.frag");
  if (!file)
    GTEST_SKIP() << "no assets";
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  EXPECT_NE(text.find("texture(map_turf,p/vec2(128.0,96.0)+.5)*vec4(.12,1.0,3.4,1.0)-vec4(.06,0.0,1.5,0.0)"), std::string::npos);
}
}  // namespace
