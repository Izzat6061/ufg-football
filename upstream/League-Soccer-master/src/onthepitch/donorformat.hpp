// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
#include "donorvisualrig.hpp"
namespace ufg {
struct DonorVertex {
  std::array<float, 8> data;
};
struct DonorPart {
  std::string texture;
  bool kit;
  std::vector<DonorVertex> vertices;
  std::vector<uint32_t> indices;
};
struct DonorAsset {
  std::vector<std::array<float, 6>> weights;
  std::vector<DonorPart> parts;
  DonorVisualRig rig;
};
inline DonorAsset ParseDonorAsset(const std::string& bytes) {
  size_t at = 0;
  auto need = [&](size_t n) {
    if (n > bytes.size() - at)
      throw std::runtime_error("Truncated donor player asset");
  };
  auto u32 = [&]() {
    need(4);
    uint32_t v;
    std::memcpy(&v, bytes.data() + at, 4);
    at += 4;
    return v;
  };
  auto real = [&]() {
    need(4);
    float v;
    std::memcpy(&v, bytes.data() + at, 4);
    at += 4;
    if (!std::isfinite(v))
      throw std::runtime_error("Non-finite donor mesh");
    return v;
  };
  need(16);
  const bool hasRig = std::memcmp(bytes.data(), "UFGDNR2\0", 8) == 0;
  if (!hasRig && std::memcmp(bytes.data(), "UFGDNR1\0", 8))
    throw std::runtime_error("Invalid donor schema");
  at = 8;
  const uint32_t count = u32(), weights = u32();
  if (count < 1 || count > 32 || weights < 1 || weights > 200000)
    throw std::runtime_error("Invalid donor counts");
  DonorAsset asset;
  asset.weights.resize(weights);
  for (auto& w : asset.weights)
    for (float& v : w)
      v = real();
  for (uint32_t i = 0; i < count; i++) {
    DonorPart part;
    const uint32_t text = u32();
    if (text < 1 || text > 256)
      throw std::runtime_error("Invalid donor material path");
    need(text);
    part.texture = bytes.substr(at, text);
    at += text;
    if (part.texture.find("..") != std::string::npos ||
        part.texture.find("media/objects/players/donor/") != 0)
      throw std::runtime_error("Unsafe donor material path");
    part.kit = u32() != 0;
    const uint32_t vertices = u32(), indices = u32();
    if (!vertices || vertices > 200000 || !indices || indices > 600000 || indices % 3)
      throw std::runtime_error("Invalid donor mesh size");
    part.vertices.resize(vertices);
    part.indices.resize(indices);
    for (auto& v : part.vertices)
      for (float& f : v.data)
        f = real();
    for (auto& index : part.indices) {
      index = u32();
      if (index >= vertices)
        throw std::runtime_error("Invalid donor mesh index");
    }
    asset.parts.push_back(std::move(part));
  }
  if (hasRig) {
    asset.rig.present = true;
    for (auto& joint : asset.rig.bind)
      for (auto& value : joint) {
        value = real();
        if (std::fabs(value) > 4.f)
          throw std::runtime_error("Invalid visual bind position");
      }
    if (std::fabs(asset.rig.bind[0][0]) > .0001f || std::fabs(asset.rig.bind[0][1]) > .0001f ||
        std::fabs(asset.rig.bind[0][2] - .96f) > .0001f)
      throw std::runtime_error("Visual root does not match native root");
  }
  if (at != bytes.size())
    throw std::runtime_error("Unexpected donor asset trailer");
  for (const auto& w : asset.weights) {
    float total = 0;
    for (int i = 3; i < 6; i++) {
      const int bone = int(std::floor(w[i] * .1f));
      const float weight = (w[i] - bone * 10) / 9;
      if (bone < 0 || bone >= 13 || weight < -.0001f || weight > 1.0001f)
        throw std::runtime_error("Invalid native donor bone weight");
      total += weight;
    }
    if (std::fabs(total - 1) > 0.0001f)
      throw std::runtime_error("Unnormalized donor weights");
  }
  return asset;
}
}
