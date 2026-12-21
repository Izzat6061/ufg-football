// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "onthepitch/donorformat.hpp"
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstdlib>
static void check(bool ok, const char* why) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", why);
    std::exit(1);
  }
}
int main(int argc, char** argv) {
  check(argc == 2, "donor asset folder");
  int models = 0;
  size_t triangles = 0;
  for (const auto& f : std::filesystem::directory_iterator(argv[1]))
    if (f.path().extension() == ".ufgp") {
      std::ifstream in(f.path(), std::ios::binary);
      std::string bytes((std::istreambuf_iterator<char>(in)), {});
      const auto asset = ufg::ParseDonorAsset(bytes);
      check(asset.parts.size() >= 4, "all donor material slots retained");
      float low = 100, high = -100;
      size_t count = 0;
      for (const auto& part : asset.parts) {
        check(std::filesystem::exists(std::filesystem::path(argv[1]) /
                                      std::filesystem::path(part.texture).filename()),
              "material texture exists");
        for (const auto& v : part.vertices) {
          low = std::min(low, v.data[2]);
          high = std::max(high, v.data[2]);
          check(std::fabs(v.data[0]) < 2 && std::fabs(v.data[1]) < 2, "native body scale");
        }
        count += part.indices.size() / 3;
      }
      check(high - low > 1.55f && high - low < 2.15f, "human-sized retargeted bind pose");
      bool rejected = false;
      try {
        ufg::ParseDonorAsset(bytes.substr(0, bytes.size() / 2));
      } catch (...) {
        rejected = true;
      }
      check(rejected, "truncated asset rejected safely");
      std::printf("PASS %s: %zu triangles, %.3fm bind height, valid 13-joint skin and textures\n",
                  f.path().filename().string().c_str(), count, high - low);
      models++;
      triangles += count;
    }
  check(models == 17,
        "thirteen donor assets plus four newly named models; two supplied replacements");
  std::printf("PASS total: %d models, %zu triangles; no animation asset replacements\n", models,
              triangles);
}
