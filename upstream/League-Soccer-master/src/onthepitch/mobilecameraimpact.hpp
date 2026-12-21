#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>

namespace ufg {
namespace cameraimpact {

inline std::atomic<unsigned long> gStartMs{0};
inline std::atomic<unsigned long> gDurationMs{0};
inline std::atomic<float> gIntensity{0.0f};

// Triggers a brief broadcast-safe micro-shake (render-only, never alters gameplay).
inline void Trigger(unsigned long nowMs, float intensity, unsigned long durationMs) {
  intensity = std::max(0.0f, std::min(1.0f, intensity));
  if (intensity <= 0.01f || durationMs == 0)
    return;
  const unsigned long oldStart = gStartMs.load(std::memory_order_relaxed);
  const unsigned long oldDur = gDurationMs.load(std::memory_order_relaxed);
  const float oldInt = gIntensity.load(std::memory_order_relaxed);
  const float remaining =
      (nowMs >= oldStart && oldDur > 0 && nowMs < oldStart + oldDur)
          ? oldInt * (1.0f - float(nowMs - oldStart) / float(oldDur))
          : 0.0f;
  if (intensity >= remaining * 0.85f) {
    gStartMs.store(nowMs, std::memory_order_relaxed);
    gDurationMs.store(durationMs, std::memory_order_relaxed);
    gIntensity.store(intensity, std::memory_order_relaxed);
  }
}

// Returns damped high-frequency camera position offset in meters.
inline void Sample(unsigned long nowMs, float& outX, float& outY, float& outZ) {
  outX = outY = outZ = 0.0f;
  const unsigned long start = gStartMs.load(std::memory_order_relaxed);
  const unsigned long dur = gDurationMs.load(std::memory_order_relaxed);
  if (dur == 0 || nowMs < start || nowMs >= start + dur)
    return;
  const float t = float(nowMs - start) / float(dur);
  const float env = (1.0f - t) * (1.0f - t) * gIntensity.load(std::memory_order_relaxed);
  const float s = float(nowMs - start);
  // Subtle amplitude (~0.25 m max at broadcast distance = crisp punch without nausea).
  outX = std::sin(s * 0.095f) * env * 0.24f;
  outY = std::cos(s * 0.123f) * env * 0.14f;
  outZ = std::sin(s * 0.147f + 0.9f) * env * 0.18f;
}

}  // namespace cameraimpact
}  // namespace ufg
