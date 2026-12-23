// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-23.
// 2027.59 UFG_MATCH_STATS: how the players run, against what is measured on real ones: how fast they
// get going, stop and turn, how far they run and at what speeds; how far a pass carries.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>
#include "base/math/vector3.hpp"
namespace ufg::motionstats {
struct Runner {
  std::array<blunted::Vector3, 21> way{};  // the last 0.2 s
  int count = 0, at = 0;
  float distance = 0, sprint = 0, lastSpeed = 0;
  float since = -1;  // seconds since he stood
  float to5 = 0, to7 = 0;
};
inline std::map<int, Runner> runners;
inline std::vector<float> speedUp, slowDown, sideways, start5, start7;
inline std::map<int, std::vector<float>> hardness;  // all of it together, by what he was doing
inline double seconds = 0;
inline float Share(std::vector<float>& v, float q) {
  if (v.empty())
    return 0;
  std::sort(v.begin(), v.end());
  return v[std::min(v.size() - 1, size_t(q * float(v.size())))];
}
// Every 10 ms of open play.
inline void Add(int id, const blunted::Vector3& position, int doing = 0) {
  Runner& r = runners[id];
  const blunted::Vector3 p = position.Get2D();
  const auto back = [&](int n) { return r.way[size_t((r.at + 21 - n) % 21)]; };
  if (r.count > 0 && (p - back(0)).GetLength() > .3f)
    r.count = 0;  // set down somewhere else
  r.at = (r.at + 1) % 21;
  r.way[size_t(r.at)] = p;
  r.count = std::min(r.count + 1, 21);
  if (r.count < 21)
    return;
  const blunted::Vector3 now = (p - back(10)) * 10.f, before = (back(10) - back(20)) * 10.f;
  const float speed = now.GetLength(), old = before.GetLength();
  r.distance += (p - back(1)).GetLength();
  if (speed > 7.f)
    r.sprint += .01f;
  const float along = (speed - old) * 10.f;
  if (r.at % 10 == 0) {
    if (speed + old > 3.f)
      hardness[doing].push_back((now - before).GetLength() * 10.f);
    if (speed > 1.f && old > 1.f) {
      (along > 0 ? speedUp : slowDown).push_back(std::fabs(along));
      const blunted::Vector3 way = before / old;
      const float side = std::fabs(now.coords[0] * way.coords[1] - now.coords[1] * way.coords[0]);
      if (old > 4.f)
        sideways.push_back(side * 10.f);
    }
  }
  if (speed < .6f)
    r.since = 0, r.to5 = r.to7 = 0;
  else if (r.since >= 0) {
    r.since += .01f;
    if (!r.to5 && speed > 5.f)
      start5.push_back(r.to5 = r.since);
    if (!r.to7 && speed > 7.f)
      start7.push_back(r.to7 = r.since);
    if (r.since > 6.f)
      r.since = -1;
  }
}
inline void Print(double played) {
  double run = 0, sprint = 0;
  for (const auto& r : runners)
    run += r.second.distance, sprint += r.second.sprint;
  const double n = std::max<size_t>(1, runners.size());
  std::printf("[motion] a player runs %.0f m a minute, %.1f %% of it above 7 m/s\n", run / n / std::max(.01, played / 60),
              100 * sprint / n / std::max(.01, played));
  std::printf("[motion] speeding up (m/s2): half %.1f, 1 in 20 %.1f, 1 in 100 %.1f; braking %.1f %.1f %.1f; "
              "sideways above 4 m/s %.1f %.1f %.1f\n",
              Share(speedUp, .5f), Share(speedUp, .95f), Share(speedUp, .99f), Share(slowDown, .5f),
              Share(slowDown, .95f), Share(slowDown, .99f), Share(sideways, .5f), Share(sideways, .95f),
              Share(sideways, .99f));
  std::printf("[motion] change of movement (m/s2) by action, half / 1 in 20 / 1 in 100:");
  for (auto& h : hardness)
    std::printf(" %d: %.0f %.0f %.0f (%zu)", h.first, Share(h.second, .5f), Share(h.second, .95f), Share(h.second, .99f), h.second.size());
  std::printf("\n[motion] from standing to 5 m/s: quickest tenth %.2f s, half %.2f s (%zu); to 7 m/s: %.2f s, %.2f s (%zu)\n",
              Share(start5, .1f), Share(start5, .5f), start5.size(), Share(start7, .1f), Share(start7, .5f), start7.size());
}
}  // namespace ufg::motionstats
