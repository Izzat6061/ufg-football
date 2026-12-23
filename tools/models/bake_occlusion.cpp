// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-23.
// 2027.59: how much of the sky a body leaves free at every vertex of a donor model: under the chin,
// inside a sleeve, under the hem of the shorts, between the legs, round the eyes. Written next to the
// model as <model>.ao (see donorocclusion.hpp); the shader (mobile.frag) darkens the light that comes
// from everywhere by it.
//   g++ -O2 -std=c++17 -pthread -I upstream/League-Soccer-master/src tools/models/bake_occlusion.cpp -o bake
//   bake project/app/src/main/assets/media/objects/players/donor/*.ufgp
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <numeric>
#include <sstream>
#include <thread>
#include "onthepitch/donorformat.hpp"
namespace {
struct V { float x, y, z; };
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V operator*(V a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V unit(V a) { const float l = std::sqrt(dot(a, a)); return l > 1e-9f ? a * (1 / l) : V{0, 0, 1}; }
float at(V a, int i) { return i == 0 ? a.x : i == 1 ? a.y : a.z; }
constexpr float kReach = .34f;  // nothing farther than a hand's length shades
struct Triangle { V a, ab, ac; int limb; };
struct Node { V lo, hi; int first, count, right; };
struct Body {
  std::vector<Triangle> t;
  std::vector<Node> n;
  int Build(int first, int count) {
    const int me = int(n.size());
    n.push_back({{9, 9, 9}, {-9, -9, -9}, first, count, 0});
    for (int i = first; i < first + count; i++)
      for (V p : {t[i].a, t[i].a + t[i].ab, t[i].a + t[i].ac}) {
        n[me].lo = {std::min(n[me].lo.x, p.x), std::min(n[me].lo.y, p.y), std::min(n[me].lo.z, p.z)};
        n[me].hi = {std::max(n[me].hi.x, p.x), std::max(n[me].hi.y, p.y), std::max(n[me].hi.z, p.z)};
      }
    if (count <= 4)
      return me;
    const V size = n[me].hi - n[me].lo;
    const int axis = size.x > size.y && size.x > size.z ? 0 : size.y > size.z ? 1 : 2;
    const auto middle = [&](const Triangle& q) { return at(q.a * 3 + q.ab + q.ac, axis); };
    std::nth_element(t.begin() + first, t.begin() + first + count / 2, t.begin() + first + count,
                     [&](const Triangle& p, const Triangle& q) { return middle(p) < middle(q); });
    n[me].count = 0;
    Build(first, count / 2);
    const int right = Build(first + count / 2, count - count / 2);
    n[me].right = right;
    return me;
  }
  // The nearest thing in the way, kReach when there is none. An arm hangs beside the body only in
  // this pose, so arm and body do not shade each other.
  float Hit(V o, V d, int limb) const {
    const V inv{1 / (std::fabs(d.x) > 1e-7f ? d.x : 1e-7f), 1 / (std::fabs(d.y) > 1e-7f ? d.y : 1e-7f),
                1 / (std::fabs(d.z) > 1e-7f ? d.z : 1e-7f)};
    float best = kReach;
    int stack[64], top = 0;
    stack[top++] = 0;
    while (top) {
      const Node& q = n[stack[--top]];
      float near = 0, far = best;
      for (int i = 0; i < 3; i++) {
        float a = (at(q.lo, i) - at(o, i)) * at(inv, i), b = (at(q.hi, i) - at(o, i)) * at(inv, i);
        if (a > b) std::swap(a, b);
        near = std::max(near, a), far = std::min(far, b);
      }
      if (near > far)
        continue;
      if (!q.count) {
        stack[top++] = q.right;
        stack[top++] = int(&q - n.data()) + 1;
        continue;
      }
      for (int i = q.first; i < q.first + q.count; i++) {
        const Triangle& s = t[i];
        if (s.limb && limb && s.limb != limb)
          continue;
        const V p = cross(d, s.ac);
        const float det = dot(s.ab, p);
        if (std::fabs(det) < 1e-12f)
          continue;
        const V r = o - s.a;
        const float u = dot(r, p) / det;
        if (u < 0 || u > 1)
          continue;
        const V e = cross(r, s.ab);
        const float v = dot(d, e) / det;
        if (v < 0 || u + v > 1)
          continue;
        const float w = dot(s.ac, e) / det;
        if (w > 1e-4f && w < best)
          best = w;
      }
    }
    return best;
  }
};
void Bake(const std::string& file) {
  std::ifstream in(file, std::ios::binary);
  std::stringstream raw;
  raw << in.rdbuf();
  const auto asset = ufg::ParseDonorAsset(raw.str());
  // 1: the body, 2 / 3: an arm (bones 3-6), 0: the shoulder, which belongs to both.
  std::map<std::array<float, 3>, int> limbs;
  for (const auto& w : asset.weights) {
    float arm[2] = {0, 0};
    for (int i = 3; i < 6; i++) {
      const int bone = int(std::floor(w[i] * .1f));
      if (bone >= 3 && bone <= 6)
        arm[(bone - 3) % 2] += (w[i] - bone * 10) / 9;
    }
    const float most = std::max(arm[0], arm[1]);
    limbs[{w[0], w[1], w[2]}] = most > .85f ? (arm[0] > arm[1] ? 2 : 3) : most < .15f ? 1 : 0;
  }
  const auto limb = [&](const ufg::DonorVertex& v) {
    const auto f = limbs.find({v.data[0], v.data[1], v.data[2]});
    return f == limbs.end() ? 0 : f->second;
  };
  const auto point = [](const ufg::DonorVertex& v, int i) { return V{v.data[i], v.data[i + 1], v.data[i + 2]}; };
  Body body;
  for (const auto& part : asset.parts) {
    if (part.texture.find("ufg_numbers") != std::string::npos)
      continue;  // a film on the shirt: shades nothing
    for (size_t i = 0; i < part.indices.size(); i += 3) {
      const auto &a = part.vertices[part.indices[i]], &b = part.vertices[part.indices[i + 1]],
                 &c = part.vertices[part.indices[i + 2]];
      const int la = limb(a), lb = limb(b), lc = limb(c);
      body.t.push_back({point(a, 0), point(b, 0) - point(a, 0), point(c, 0) - point(a, 0),
                        la == lb && lb == lc ? la : 0});
    }
  }
  body.Build(0, int(body.t.size()));
  struct Place { V p, n; int limb; std::vector<uint8_t*> to; };
  std::map<std::array<int, 6>, Place> places;
  std::vector<std::vector<uint8_t>> out;
  for (const auto& part : asset.parts)
    out.emplace_back(part.vertices.size());
  for (size_t k = 0; k < asset.parts.size(); k++)
    for (size_t i = 0; i < asset.parts[k].vertices.size(); i++) {
      const auto& v = asset.parts[k].vertices[i];
      std::array<int, 6> key;
      for (int j = 0; j < 6; j++)
        key[j] = int(std::lround(v.data[j] * (j < 3 ? 10000 : 20)));
      auto& q = places[key];
      q.p = point(v, 0), q.n = unit(point(v, 3)), q.limb = limb(v);
      q.to.push_back(&out[k][i]);
    }
  std::vector<Place*> work;
  for (auto& q : places)
    work.push_back(&q.second);
  constexpr int kRays = 144;
  std::atomic<size_t> next{0};
  std::vector<std::thread> pool;
  for (int w = 0; w < 4; w++)
    pool.emplace_back([&] {
      for (size_t i; (i = next.fetch_add(1)) < work.size();) {
        Place& q = *work[i];
        const V side = unit(cross(std::fabs(q.n.z) < .9f ? V{0, 0, 1} : V{1, 0, 0}, q.n)), up = cross(q.n, side);
        float shade = 0;
        for (int r = 0; r < kRays; r++) {  // cosine weighted, a Fibonacci spiral
          const float s = (r + .5f) / kRays, l = std::sqrt(s), a = 2.39996323f * r;
          const V d = side * (l * std::cos(a)) + up * (l * std::sin(a)) + q.n * std::sqrt(1 - s);
          const float hit = body.Hit(q.p + q.n * .0035f, d, q.limb);
          const float f = 1 - hit / kReach;
          shade += f * f * (3 - 2 * f);
        }
        const float value = std::min(1.f, std::max(0.f, (shade / kRays - .06f) / .94f));
        for (uint8_t* to : q.to)
          *to = uint8_t(std::lround(value * 255));
      }
    });
  for (auto& t : pool)
    t.join();
  const std::string name = file.substr(0, file.rfind('.')) + ".ao";
  std::ofstream to(name, std::ios::binary);
  const auto u32 = [&](uint32_t v) { to.write(reinterpret_cast<const char*>(&v), 4); };
  to.write("UFGOCC1\0", 8);
  u32(uint32_t(out.size()));
  double sum = 0, count = 0;
  for (const auto& part : out) {
    u32(uint32_t(part.size()));
    to.write(reinterpret_cast<const char*>(part.data()), std::streamsize(part.size()));
    sum += std::accumulate(part.begin(), part.end(), 0.), count += double(part.size());
  }
  std::printf("%s: %zu triangles, %zu places, mean shade %.3f\n", name.substr(name.rfind('/') + 1).c_str(),
              body.t.size(), work.size(), sum / count / 255);
}
}
int main(int argc, char** argv) {
  for (int i = 1; i < argc; i++)
    Bake(argv[i]);
}
