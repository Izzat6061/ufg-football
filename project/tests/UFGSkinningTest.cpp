// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "systems/graphics/mobile_skinning.hpp"
#include "systems/graphics/mobile_render_policy.hpp"
#include "onthepitch/donorformat.hpp"
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>
static void check(bool ok, const char* text) {
  if (!ok) {
    std::fprintf(stderr, "FAIL %s\n", text);
    std::exit(1);
  }
}
struct Sample {
  std::array<float, 15> input, old{}, fast{};
  ufg::SkinInfluence w;
};
struct Joint {
  float r[9], original[3], position[3];
};
static void legacy(const Joint* joints, const ufg::SkinInfluence& w, const float* in, float* out) {
  for (int a : {0, 1, 3, 4})
    for (int row = 0; row < 3; row++) {
      float value = 0;
      for (int b = 0; b < w.count; b++) {
        const auto& j = joints[w.id[b]];
        float rotated = 0;
        for (int k = 0; k < 3; k++)
          rotated += j.r[row * 3 + k] * (in[a * 3 + k] - (a == 0 ? j.original[k] : 0));
        if (a == 0)
          rotated += j.position[row];
        value += rotated * (w.count == 1 ? 1 : w.weight[b]);
      }
      out[a * 3 + row] = value;
    }
}
int main(int argc, char** argv) {
  check(argc == 2, "asset path");
  std::vector<Sample> samples;
  int models = 0;
  for (const auto& file : std::filesystem::directory_iterator(argv[1]))
    if (file.path().extension() == ".ufgp") {
      std::ifstream stream(file.path(), std::ios::binary);
      const std::string bytes((std::istreambuf_iterator<char>(stream)), {});
      const auto asset = ufg::ParseDonorAsset(bytes);
      size_t v = 0;
      models++;
      for (const auto& part : asset.parts)
        for (const auto& vertex : part.vertices) {
          Sample s{};
          for (int k = 0; k < 3; k++) {
            s.input[k] = vertex.data[k];
            s.input[3 + k] = vertex.data[3 + k];
          }
          s.input[6] = vertex.data[6];
          s.input[7] = vertex.data[7];
          s.input[9] = 1;
          s.input[13] = 1;
          float total = 0;
          for (int k = 3; k < 6; k++) {
            const auto packed = asset.weights[v][k];
            const int id = std::floor(packed * .1f);
            const float weight = (packed - id * 10) / 9;
            total += weight;
          }
          for (int k = 3; k < 6; k++) {
            const auto packed = asset.weights[v][k];
            const int id = std::floor(packed * .1f);
            const float weight = (packed - id * 10) / 9;
            if (weight > .01f) {
              s.w.id[s.w.count] = id;
              s.w.weight[s.w.count] = weight / total;
              s.w.count++;
            }
          }
          check(s.w.count > 0, "nonempty weights");
          s.fast = s.old = s.input;
          samples.push_back(s);
          v++;
        }
    }
  std::array<Joint, 13> joints;
  std::array<ufg::SkinAffine, 13> palette;
  for (int i = 0; i < 13; i++) {
    const float a = .13f * i, c = std::cos(a), s = std::sin(a);
    joints[i] = {
        {c, -s, 0, s, c, 0, 0, 0, 1}, {.03f * i, 0, .1f * i}, {-.02f * i, .01f * i, .12f * i}};
    palette[i] = ufg::MakeSkinAffine(joints[i].r, joints[i].original, joints[i].position, 1);
  }
  float maxError = 0;
  for (auto& s : samples) {
    legacy(joints.data(), s.w, s.input.data(), s.old.data());
    ufg::SkinVertex(palette.data(), s.w, s.input.data(), 3, s.fast.data());
    for (int i = 0; i < 15; i++) {
      check(std::isfinite(s.fast[i]), "finite vertex");
      maxError = std::max(maxError, std::fabs(s.old[i] - s.fast[i]));
    }
    check(s.fast[6] == s.input[6] && s.fast[7] == s.input[7], "UV untouched");
  }
  check(maxError < .00001f, "skin equivalence tolerance");
  check(ufg::PlayerVisibleForSmoothSkin(50, 80, 30), "distant on-screen player full cadence");
  check(ufg::PlayerVisibleForSmoothSkin(0, 120, 90), "partially visible body full cadence");
  check(!ufg::PlayerVisibleForSmoothSkin(150, 50, 40), "offscreen old cadence allowed");
  check(ufg::PresentationSleepMs(16666667, 1000000000) == 15,
        "floor plus vsync guard, no 17ms ceil");
  check(ufg::PresentationSleepMs(500000, 1000000000) == 0, "no sub-ms oversleep");
  auto bench = [&](bool fast) {
    const auto start = std::chrono::steady_clock::now();
    for (int repeat = 0; repeat < 12; repeat++)
      for (auto& s : samples) {
        if (fast)
          ufg::SkinVertex(palette.data(), s.w, s.input.data(), 3, s.fast.data());
        else
          legacy(joints.data(), s.w, s.input.data(), s.old.data());
      }
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
        .count();
  };
  std::vector<double> oldTimes, fastTimes;
  for (int i = 0; i < 5; i++) {
    oldTimes.push_back(bench(false));
    fastTimes.push_back(bench(true));
  }
  std::sort(oldTimes.begin(), oldTimes.end());
  std::sort(fastTimes.begin(), fastTimes.end());
  volatile float proof = samples[100].fast[0] + samples[100].old[0];
  (void)proof;
  std::printf(
      "PASS %d actual models, %zu vertices, max CPU skin error %.8f; UVs preserved; visible full cadence and vsync guard\n",
      models, samples.size(), maxError);
  std::printf(
      "HOST BENCH only (not phone FPS): 12 batches, median legacy %.2f ms, palette %.2f ms, ratio %.2fx\n",
      oldTimes[2], fastTimes[2], oldTimes[2] / fastTimes[2]);
}
