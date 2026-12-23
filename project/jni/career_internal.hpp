// UFG_MODIFIED_NOTICE: UFG Football 2027 career: helpers shared by the career sources, 2026-12-23.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include "mobile_career.hpp"

namespace ufg::career::detail {
inline std::uint32_t Next(std::uint32_t& s) {
  if (!s)
    s = 2027;
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  return s;
}
inline int Roll(std::uint32_t& seed, int lo, int hi) {
  return lo + int(Next(seed) % std::uint32_t(hi - lo + 1));
}
inline int Roll(Profile& p, int lo, int hi) { return Roll(p.seed, lo, hi); }
inline int Clamp(int v, int lo, int hi) { return std::max(lo, std::min(hi, v)); }
inline void Add(int& v, int d) { v = Clamp(v + d, 0, 100); }
inline std::string Tenths(int value) {
  char text[16];
  std::snprintf(text, sizeof text, "%d.%d", value / 10, value % 10);
  return text;
}
// "First Last" -> "Last".
inline std::string Surname(const std::string& name) {
  const auto space = name.rfind(' ');
  return space == std::string::npos || name.size() - space <= 4 ? name : name.substr(space + 1);
}
// Respect is won quickly at first and slowly at the top.
inline void Earn(int& value, int gain) {
  if (gain > 0 && value > 50)
    gain = (gain * (108 - std::min(value, 100)) + 29) / 58;
  Add(value, gain);
}
// Adds experience to one attribute; every 100 points is +1 (cap 99). Returns points gained.
int AddXp(Profile& p, int attribute, int amount);
}  // namespace ufg::career::detail
