// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-23.
// 2027.59: the shade a body throws into its own corners, one byte a vertex (tools/models/bake_occlusion.cpp).
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "donorformat.hpp"
namespace ufg {
// In the order of asset.parts and their vertices; empty when the file does not belong to the model.
inline std::vector<std::vector<uint8_t>> ParseDonorOcclusion(const std::string& bytes, const DonorAsset& asset) {
  std::vector<std::vector<uint8_t>> out;
  size_t at = 8;
  const auto u32 = [&](uint32_t& v) {
    if (bytes.size() < at + 4)
      return false;
    std::memcpy(&v, bytes.data() + at, 4);
    at += 4;
    return true;
  };
  uint32_t count = 0;
  if (bytes.size() < 12 || std::memcmp(bytes.data(), "UFGOCC1\0", 8) != 0 || !u32(count) || count != asset.parts.size())
    return out;
  for (const auto& part : asset.parts) {
    uint32_t size = 0;
    if (!u32(size) || size != part.vertices.size() || bytes.size() - at < size)
      return {};
    out.emplace_back(bytes.begin() + long(at), bytes.begin() + long(at + size));
    at += size;
  }
  return at == bytes.size() ? out : std::vector<std::vector<uint8_t>>{};
}
}  // namespace ufg
