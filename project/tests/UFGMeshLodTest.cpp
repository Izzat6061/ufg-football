#undef NDEBUG
#include "systems/graphics/rendering/mobile_mesh_lod.hpp"
#include "onthepitch/donorformat.hpp"
#include "../vendor/meshoptimizer/allocator.cpp"
#include "../vendor/meshoptimizer/vcacheoptimizer.cpp"
#include "../vendor/meshoptimizer/simplifier.cpp"
#include <fstream>
#include <filesystem>
#include <iterator>
#include <cstdio>
#include <cstdlib>
#undef assert
#define assert(c)                                                              \
  do {                                                                         \
    if (!(c)) {                                                                \
      std::fprintf(stderr, "LOD assertion failed %s line %d\n", #c, __LINE__); \
      std::exit(1);                                                            \
    }                                                                          \
  } while (false)
int main(int argc, char** argv) {
  assert(argc == 3);
  std::filesystem::create_directories(argv[2]);
  assert(!ufg::UseSkinLod(0, 4, 1080));
  assert(!ufg::UseSkinLod(20, 4, 1080));
  assert(ufg::UseSkinLod(90, 4, 1080));
  assert(!ufg::UseSkinLod(40, 4, 1440));
  assert(!ufg::UseSkinLod(50, 9, 1080));
  size_t fullTotal = 0, lodTotal = 0, models = 0, parts = 0;
  float worst = 0;
  for (auto& file : std::filesystem::directory_iterator(argv[1]))
    if (file.path().extension() == ".ufgp") {
      std::ifstream f(file.path(), std::ios::binary);
      const std::string raw((std::istreambuf_iterator<char>(f)), {});
      auto asset = ufg::ParseDonorAsset(raw);
      size_t nv = 0;
      for (auto& p : asset.parts)
        nv += p.vertices.size();
      assert(nv == asset.weights.size());
      const size_t stride = nv * 3;
      std::vector<float> data(nv * 15, 0);
      std::vector<unsigned> indices;
      std::vector<std::pair<size_t, size_t>> ranges;
      size_t vertex = 0;
      for (auto& p : asset.parts) {
        const size_t base = vertex, start = indices.size();
        for (auto& v : p.vertices) {
          for (int k = 0; k < 3; k++) {
            data[vertex * 3 + k] = v.data[k];
            data[stride + vertex * 3 + k] = v.data[3 + k];
          }
          data[stride * 2 + vertex * 3] = v.data[6];
          data[stride * 2 + vertex * 3 + 1] = v.data[7];
          const auto& enc = asset.weights[vertex];
          std::array<float, 3> weights{};
          float total = 0;
          for (int k = 0; k < 3; k++) {
            const int bone = int(std::floor(enc[3 + k] * .1f));
            const float w = (enc[3 + k] - bone * 10) / 9.f;
            if (w > .01f) {
              data[stride * 3 + vertex * 3 + k] = bone;
              weights[k] = w;
              total += w;
            }
          }
          assert(total > 0);
          for (int k = 0; k < 3; k++)
            data[stride * 4 + vertex * 3 + k] = weights[k] / total;
          ++vertex;
        }
        for (auto i : p.indices)
          indices.push_back(base + i);
        ranges.push_back({start, p.indices.size()});
      }
      const auto originalData = data;
      const auto originalIndices = indices;
      assert(ufg::IsSkinLodStream(data.data(), data.size()));
      std::ofstream out(std::filesystem::path(argv[2]) / (file.path().stem().string() + ".json"));
      out << "{\"parts\":[";
      size_t pi = 0;
      for (const auto& range : ranges) {
        auto lod = ufg::BuildSkinLod(data.data(), data.size(), indices, range.first, range.second);
        fullTotal += range.second;
        lodTotal += lod.indices.empty() ? range.second : lod.indices.size();
        worst = std::max(worst, lod.error);
        assert(lod.indices.empty() || lod.error <= .003001f);
        for (auto i : lod.indices)
          assert(i < nv);
        if (pi++)
          out << ',';
        out << "{\"fullCount\":" << range.second << ",\"errorM\":" << lod.error << ",\"indices\":[";
        const size_t base = indices[range.first] - asset.parts[pi - 1].indices[0];
        for (size_t i = 0; i < lod.indices.size(); i++) {
          assert(lod.indices[i] >= base &&
                 lod.indices[i] < base + asset.parts[pi - 1].vertices.size());
          if (i)
            out << ',';
          out << lod.indices[i] - base;
        }
        out << "]}";
        ++parts;
      }
      out << "]}\n";
      assert(data == originalData && indices == originalIndices);
      ++models;
    }
  assert(models >= 10 && lodTotal < fullTotal * .85);
  std::printf(
      "PASS real donor LOD: %zu models / %zu original material parts, %zu -> %zu indices (%.1f%% retained), max simplifier absolute error %.6fm; original positions/normals/UVs/bone streams and full-close geometry unchanged; screen-size guards passed.\n",
      models, parts, fullTotal, lodTotal, 100.0 * lodTotal / fullTotal, worst);
}
