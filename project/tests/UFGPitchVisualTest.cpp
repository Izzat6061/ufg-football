// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Compiles the exact old/current production diffuse functions, with only SDL,
// configuration and deterministic random adapters. Texture sampling is production.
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
struct Vector3 {
  float coords[3];
  explicit Vector3(float value = 0) : coords{value, value, value} {}
  Vector3(float x, float y, float z) : coords{x, y, z} {}
  Vector3 operator+(const Vector3& other) const {
    return Vector3(coords[0] + other.coords[0], coords[1] + other.coords[1],
                   coords[2] + other.coords[2]);
  }
  Vector3 operator-(const Vector3& other) const {
    return Vector3(coords[0] - other.coords[0], coords[1] - other.coords[1],
                   coords[2] - other.coords[2]);
  }
  Vector3 operator*(float value) const {
    return Vector3(coords[0] * value, coords[1] * value, coords[2] * value);
  }
  Vector3& operator+=(const Vector3& other) {
    *this = *this + other;
    return *this;
  }
  Vector3& operator*=(float value) {
    *this = *this * value;
    return *this;
  }
  float GetLength() const {
    return std::sqrt(coords[0] * coords[0] + coords[1] * coords[1] + coords[2] * coords[2]);
  }
};
template <typename T, typename L, typename H>
T clamp(T x, L lo, H hi) {
  return std::clamp(x, T(lo), T(hi));
}
struct Config {
  float GetReal(const char*, float fallback) { return fallback; }
};
Config* GetConfiguration() {
  static Config config;
  return &config;
}
float fastrandom(float a, float b) {
  return (a + b) * .5f;
}
struct SDL_Surface {
  void* format = nullptr;
};
Uint32 SDL_MapRGB(void*, Uint8 r, Uint8 g, Uint8 b) {
  return Uint32(r) << 16 | Uint32(g) << 8 | b;
}
float pitchHalfW = 55, pitchHalfH = 36, pitchFullHalfW = 60, pitchFullHalfH = 40;
float* perlinTex = nullptr;
int perlinTexW = 1, perlinTexH = 1;
Vector3* seamlessTex = nullptr;
int seamlessTexW = 1, seamlessTexH = 1;
Vector3* overlayTex = nullptr;
float* overlay_alphaTex = nullptr;
int overlayTexW = 1, overlayTexH = 1;
#include "pitch_diffuse_fixture.hpp"
void check(bool value, const char* message) {
  if (!value) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}
unsigned red(Uint32 c) {
  return c >> 16 & 255;
}
unsigned green(Uint32 c) {
  return c >> 8 & 255;
}
unsigned blue(Uint32 c) {
  return c & 255;
}
std::vector<unsigned char> load(const char* path, int& w, int& h) {
  std::ifstream file(path, std::ios::binary);
  check(file.good(), "actual texture opens");
  stbi_io_callbacks cb;
  cb.read = [](void* p, char* data, int n) {
    auto& f = *(std::ifstream*)p;
    f.read(data, n);
    return int(f.gcount());
  };
  cb.skip = [](void* p, int n) { ((std::ifstream*)p)->seekg(n, std::ios::cur); };
  cb.eof = [](void* p) { return ((std::ifstream*)p)->eof() ? 1 : 0; };
  int channels = 0;
  auto* image = stbi_load_from_callbacks(&cb, &file, &w, &h, &channels, 4);
  check(image, "actual texture decodes");
  std::vector<unsigned char> data(image, image + w * h * 4);
  stbi_image_free(image);
  return data;
}
void bmp(const char* path, const std::vector<unsigned char>& pixels, int w, int h) {
  unsigned char header[54] = {'B', 'M'};
  auto u32 = [&](int at, unsigned x) {
    for (int i = 0; i < 4; i++)
      header[at + i] = x >> (i * 8);
  };
  u32(2, 54 + pixels.size());
  u32(10, 54);
  u32(14, 40);
  u32(18, w);
  u32(22, h);
  header[26] = 1;
  header[28] = 24;
  u32(34, pixels.size());
  std::ofstream f(path, std::ios::binary);
  f.write((char*)header, 54);
  f.write((char*)pixels.data(), pixels.size());
  check(f.good(), "production visual BMP written");
}
int main(int argc, char** argv) {
  check(argc == 5, "grass,overlay,before,after arguments");
  SDL_Surface surface;
  Vector3 grass(60, 99, 39), line(210, 210, 210);
  float alpha = 0, noise = .5f;
  seamlessTex = &grass;
  overlayTex = &line;
  overlay_alphaTex = &alpha;
  perlinTex = &noise;
  const auto center = CurrentDiffuse(&surface, 0, 0), edge = CurrentDiffuse(&surface, 70, 50),
             oldCenter = PreviousDiffuse(&surface, 0, 0),
             oldEdge = PreviousDiffuse(&surface, 70, 50);
  check(green(center) > 120 && green(center) < 125 && blue(center) < 30,
        "actual diffuse warm green grade");
  check(green(edge) >= green(center) * .94f,
        "actual diffuse outer vignette at most 5 percent plus quantization");
  check(green(oldEdge) < green(oldCenter) * .84f,
        "baseline comparison exercises old 18 percent vignette");
  alpha = 1;
  const auto chalk = CurrentDiffuse(&surface, 15, 20);
  check(red(chalk) == 247 && red(chalk) == green(chalk) && green(chalk) == blue(chalk),
        "actual chalk lift stays crisp neutral white");
  alpha = .25f;
  const auto antialias = CurrentDiffuse(&surface, 0, 0);
  check(red(antialias) == unsigned(64 * .75f + 247.8f * .25f) &&
            green(antialias) == unsigned(122 * .75f + 247.8f * .25f),
        "chalk alpha coverage unchanged");
  alpha = .01f;
  const auto faint = CurrentDiffuse(&surface, 0, 0);
  check(red(faint) == unsigned(64.0f * .99f + 210 * .01f), "very faint line avoids opaque lift");
  line = Vector3(81, 68, 43);
  alpha = 1;
  check(CurrentDiffuse(&surface, 0, 0) == PreviousDiffuse(&surface, 0, 0),
        "worn soil receives no chalk lift");
  line = Vector3(210, 210, 210);
  std::puts(
      "PASS production diffuse: warm natural green, <=5% edge vignette, neutral 247 chalk, original alpha coverage");
  auto photo = load(argv[1], seamlessTexW, seamlessTexH);
  std::vector<Vector3> tex(seamlessTexW * seamlessTexH);
  for (size_t i = 0; i < tex.size(); i++)
    tex[i] = Vector3(photo[i * 4], photo[i * 4 + 1], photo[i * 4 + 2]);
  pitchsampling::FilterGrassSource(tex.data(), seamlessTexW, seamlessTexH);
  seamlessTex = tex.data();
  auto overlay = load(argv[2], overlayTexW, overlayTexH);
  std::vector<Vector3> lines(overlayTexW * overlayTexH);
  std::vector<float> coverage(lines.size());
  for (size_t i = 0; i < lines.size(); i++) {
    lines[i] = Vector3(overlay[i * 4], overlay[i * 4 + 1], overlay[i * 4 + 2]);
    coverage[i] = overlay[i * 4 + 3] / 255.f;
  }
  overlayTex = lines.data();
  overlay_alphaTex = coverage.data();
  const int w = 1024, h = 640;
  std::vector<unsigned char> before(w * h * 3), after(w * h * 3);
  double oldLuma = 0, newLuma = 0, variance = 0, squared = 0;
  size_t turfCount = 0, markings = 0, soil = 0;
  unsigned clipped = 0;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      float wx = (x + .5f) / w * 120 - 60, wy = (y + .5f) / h * 80 - 40;
      auto old = PreviousDiffuse(&surface, wx, wy), now = CurrentDiffuse(&surface, wx, wy);
      auto desktopA = PreviousDesktopDiffuse(&surface, wx, wy),
           desktopB = CurrentDesktopDiffuse(&surface, wx, wy);
      check(desktopA == desktopB, "non-Android diffuse path exact equality");
      const int at = ((h - 1 - y) * w + x) * 3;
      for (int c = 0; c < 3; c++) {
        before[at + c] = (old >> (8 * c)) & 255;
        after[at + c] = (now >> (8 * c)) & 255;
      }
      float a = pitchsampling::BilinearSample(
          overlay_alphaTex, ((wx / 60) * .5f + .5f) * overlayTexW,
          ((wy / 40) * .5f + .5f) * overlayTexH, overlayTexW, overlayTexH);
      if (a < .001f && std::abs(wx) < 52.5f && std::abs(wy) < 34) {
        oldLuma += red(old) * .2126 + green(old) * .7152 + blue(old) * .0722;
        double l = red(now) * .2126 + green(now) * .7152 + blue(now) * .0722;
        newLuma += l;
        variance += l;
        squared += l * l;
        turfCount++;
        if (green(now) == 255 || red(now) == 255 || blue(now) == 255)
          clipped++;
      }
      if (a > .01f) {
        auto ink = pitchsampling::BilinearSample(overlayTex, ((wx / 60) * .5f + .5f) * overlayTexW,
                                                 ((wy / 40) * .5f + .5f) * overlayTexH, overlayTexW,
                                                 overlayTexH);
        float low = std::min(ink.coords[0], std::min(ink.coords[1], ink.coords[2])),
              high = std::max(ink.coords[0], std::max(ink.coords[1], ink.coords[2]));
        // The shipped white artwork has alpha128, so its grass background remains
        // visible. Require a brighter line at the same coverage, not fictitious
        // fully opaque source pixels or a neutral output from a mixed green pixel.
        if (a > .45f && low > 240 && high - low < .01f) {
          auto unlifted = UnliftedDiffuse(&surface, wx, wy);
          check(red(now) >= red(unlifted) + 18 && green(now) >= green(unlifted) + 18 &&
                    blue(now) >= blue(unlifted) + 18,
                "actual semi-transparent chalk lift independently visible");
          markings++;
        } else if (low < 170 || high - low >= 12) {
          if (a > .99999f)
            check(old == now, "opaque nonchalk overlay byte-identical");
          soil++;
        }
      }
    }
  check(turfCount > 300000 && markings > 100,
        "actual image covers grass and opaque white field lines");
  check(newLuma / oldLuma > 1.20 && newLuma / oldLuma < 1.55,
        "actual source luminance improves without excessive exposure");
  double sd = std::sqrt(squared / turfCount - std::pow(variance / turfCount, 2));
  check(sd > 3, "actual source retains grass tonal texture");
  check(clipped < turfCount * .001, "actual source does not clip turf highlights");
  bmp(argv[3], before, w, h);
  bmp(argv[4], after, w, h);
  std::printf(
      "PASS actual production grass+overlay: %zu turf, %zu alpha128 line pixels lifted >=18 levels; mean luminance %.3f -> %.3f (%.3fx); tonal SD %.3f, clipped %u; %zu worn-soil pixels exercised; %d desktop pixels byte-identical\n",
      turfCount, markings, oldLuma / turfCount, newLuma / turfCount, newLuma / oldLuma, sd, clipped,
      soil, w * h);
}
