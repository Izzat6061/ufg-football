#include "systems/graphics/skinrotation.hpp"
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <random>
#include <vector>
using namespace blunted;
int main() {
  std::mt19937 rng(202607);
  std::uniform_real_distribution<float> random(-1, 1);
  float maxError = 0;
  std::vector<Quaternion> joints(32);
  std::vector<SkinRotation> cache;
  for (int joint = 0; joint < 32; ++joint) {
    float norm = 0;
    for (int i = 0; i < 4; ++i) {
      joints[joint].elements[i] = random(rng);
      norm += joints[joint].elements[i] * joints[joint].elements[i];
    }
    for (int i = 0; i < 4; ++i)
      joints[joint].elements[i] /= std::sqrt(norm);
    cache.emplace_back(joints[joint]);
  }
  // Both normalized joint orientations and mildly non-unit interpolated values.
  for (int n = 0; n < 200000; ++n) {
    Quaternion q = joints[n % 32];
    if (n % 2)
      for (int i = 0; i < 4; ++i)
        q.elements[i] *= 1.01f;
    Vector3 a(random(rng) * 4, random(rng) * 4, random(rng) * 4), b = a;
    a.Rotate(q);
    SkinRotation(q).Rotate(b);
    for (int i = 0; i < 3; ++i)
      maxError = std::max(maxError, std::fabs(a.coords[i] - b.coords[i]));
  }
  if (maxError > 0.000006f) {
    std::printf("FAIL rotation max error %.9f\n", maxError);
    return 1;
  }
  std::vector<Vector3> original(160000), cached;
  for (auto& v : original)
    v = Vector3(random(rng), random(rng), random(rng));
  cached = original;
  auto now = []() { return std::chrono::steady_clock::now(); };
  auto start = now();
  for (int k = 0; k < 40; ++k)
    for (size_t i = 0; i < original.size(); ++i)
      original[i].Rotate(joints[i % 32]);
  auto mid = now();
  for (int k = 0; k < 40; ++k)
    for (size_t i = 0; i < cached.size(); ++i)
      cache[i % 32].Rotate(cached[i]);
  auto end = now();
  volatile float consume = original[30].coords[0] + cached[60].coords[2];
  (void)consume;
  std::printf(
      "PASS: 200000 transforms, max absolute error %.9f; host benchmark old %.2f ms, cached %.2f ms (not phone FPS)\n",
      maxError, std::chrono::duration<double, std::milli>(mid - start).count(),
      std::chrono::duration<double, std::milli>(end - mid).count());
}
