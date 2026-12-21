// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "onthepitch/pitchappearance.hpp"
#include "onthepitch/pitchsampling.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>
#include <cstdint>
#include <climits>
using Uint8 = uint8_t;
using Uint16 = uint16_t;
using Uint32 = uint32_t;
using Sint16 = int16_t;
using Sint32 = int32_t;
#define IMG_SetError(...) std::fprintf(stderr, __VA_ARGS__)
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "stb_image.h"

static void check(bool ok, const char* message) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}

int main(int argc, char** argv) {
  using namespace pitchappearance;
  for (int i = 1; i <= 4; ++i) {
    check(IsPitchAlbedo("media/textures/pitch/pitch_0" + std::to_string(i) + ".png"),
          "four pitch materials");
  }
  for (const auto& name : {"pitch_normal_01.png", "pitch_specular_01.png", "green_kit.png",
                           "crowd01.png", "pitch_05.png", "pitch_01.png.bak", "mypitch_01.png"})
    check(!IsPitchAlbedo(name), "non-pitch material must not be treated as turf");
  const auto middle = MobileGrass(60, 99, 39, 0, 0);
  float constant[16];
  std::fill(constant, constant + 16, 73.f);
  pitchsampling::FilterGrassSource(constant, 4, 4);
  for (float value : constant)
    check(std::fabs(value - 73) < 1e-5f, "source filter preserves constant/mean");
  float noise[64];
  for (int i = 0; i < 64; i++)
    noise[i] = i % 2 ? 0.f : 100.f;
  pitchsampling::FilterGrassSource(noise, 8, 8);
  for (float value : noise)
    check(std::fabs(value - 50) < 1e-5f, "band-limit alternating alias without additive colour");
  check(middle.g > 120 && middle.g < 125 && middle.r > 63 && middle.r < 66 && middle.b > 27 &&
            middle.b < 30,
        "natural green source has warm emerald floodlight response");
  const auto black = MobileGrass(0, 0, 0, 0, 0), neutral = MobileGrass(100, 100, 100, 0, 0);
  check(black.r == 0 && black.g == 0 && black.b == 0, "no additive colour overlay/lift");
  check(std::fabs(neutral.r - neutral.g) < 1e-5f && std::fabs(neutral.b - neutral.g) < 1e-5f,
        "neutral source stays neutral");
  const auto other = MobileGrass(99, 60, 39, 0, 0);
  check(other.r > other.g && middle.g > middle.r, "source hue retained, never forced green");
  for (float x = -70; x < 70; x += .017f) {
    const float direction = MowDirection(x);
    check(std::isfinite(direction) && std::fabs(direction) <= 1.00001f, "bounded mower lanes");
    check(std::fabs(direction - MowDirection(x + .001f)) < .01f, "continuous lane borders");
    const auto color = MobileGrass(0, 255, 0, std::sin(x), x);
    check(std::isfinite(color.g) && color.g > 170 && color.g <= 255,
          "detail bounded with extreme input");
    check(std::fabs(color.r - color.b) < .0001f,
          "neutral spatial response adds no coloured speckles");
  }
  std::puts(
      "PASS: exact pitch material isolation, natural reflectance, continuous 5.5m mowing, neutral detail");
  if (argc < 3)
    return 0;
  int tw, th, channels;
  std::ifstream image(argv[1], std::ios::binary);
  stbi_io_callbacks callbacks;
  callbacks.read = [](void* p, char* data, int n) {
    auto& f = *(std::ifstream*)p;
    f.read(data, n);
    return (int)f.gcount();
  };
  callbacks.skip = [](void* p, int n) { ((std::ifstream*)p)->seekg(n, std::ios::cur); };
  callbacks.eof = [](void* p) { return ((std::ifstream*)p)->eof() ? 1 : 0; };
  auto* source = stbi_load_from_callbacks(&callbacks, &image, &tw, &th, &channels, 3);
  check(source != nullptr, "production grass detail image decodes");
  const int w = 1024, h = 640, rowBytes = w * 3;
  std::vector<unsigned char> pixels(rowBytes * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const float wx = x / float(w) * 120 - 60, wy = y / float(h) * 80 - 40;
      const int tx = int(x / float(w) * tw * 5.76f) % tw;
      const int ty = int(y / float(h) * th * 3.84f) % th;
      const int from = (ty * tw + tx) * 3;
      const float noise =
          .2f * std::sin(wx * .08f + std::sin(wy * .12f)) + .08f * std::sin(wy * .51f + wx * .17f);
      auto color = MobileGrass(source[from], source[from + 1], source[from + 2], noise, wx);
      const float darkness =
          1 - std::pow(std::clamp(std::hypot(wx / 52.5f, wy / 34.f) * .7f, 0.f, 1.f), 1.5f) * .05f;
      const int to = ((h - 1 - y) * w + x) * 3;
      pixels[to] = (unsigned char)(color.b * darkness);
      pixels[to + 1] = (unsigned char)(color.g * darkness);
      pixels[to + 2] = (unsigned char)(color.r * darkness);
    }
  stbi_image_free(source);
  unsigned char header[54] = {'B', 'M'};
  auto u32 = [&](int at, unsigned value) {
    for (int i = 0; i < 4; ++i)
      header[at + i] = value >> (i * 8);
  };
  u32(2, 54 + pixels.size());
  u32(10, 54);
  u32(14, 40);
  u32(18, w);
  u32(22, h);
  header[26] = 1;
  header[28] = 24;
  u32(34, pixels.size());
  std::ofstream out(argv[2], std::ios::binary);
  out.write((char*)header, 54);
  out.write((char*)pixels.data(), pixels.size());
  check(out.good(), "native turf diagnostic BMP written");
}
