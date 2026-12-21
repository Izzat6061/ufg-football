// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#ifdef __ANDROID__
#include <android/log.h>
#endif
namespace ufg {
namespace metrics {
enum Stage {
  Skin,
  Mesh,
  Upload,
  Draw,
  Swap,
  Audio,
  Gpu,
  Tick,
  Simulation,
  ReplayCapture,
  ReplayApply,
  MentalSnapshot,
  Tactics,
  CrowdDraw,
  CrowdInstance,
  Count
};
struct Counter {
  std::atomic<unsigned long long> ns{0}, calls{0};
};
inline Counter counters[Count];
// Diagnostic builds (-DUFG_PERF_OVERLAY=1) always measure and show the numbers
// on screen (UFGActivity polls OverlayText through JNI).
inline constexpr bool kOverlayBuild =
#ifdef UFG_PERF_OVERLAY
    true;
#else
    false;
#endif
inline std::mutex overlayMutex;
inline std::string overlayText, deviceText;
inline std::string OverlayText() {
  std::lock_guard<std::mutex> lock(overlayMutex);
  return overlayText.empty() ? std::string() : overlayText + "\n" + deviceText;
}
inline void SetDeviceText(const std::string& text) {
  std::lock_guard<std::mutex> lock(overlayMutex);
  deviceText = text;
}
inline bool Enabled() {
  static const bool value = kOverlayBuild || std::getenv("UFG_METRICS") != nullptr;
  return value;
}
inline unsigned long long Clock() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}
inline void Add(Stage stage, unsigned long long ns) {
  counters[stage].ns.fetch_add(ns, std::memory_order_relaxed);
  counters[stage].calls.fetch_add(1, std::memory_order_relaxed);
}
struct Scope {
  Stage stage;
  unsigned long long start;
  explicit Scope(Stage value) : stage(value), start(Enabled() ? Clock() : 0) {}
  ~Scope() {
    if (start)
      Add(stage, Clock() - start);
  }
};
inline void Report() {
  if (!Enabled())
    return;
  static unsigned long long previous = Clock();
  static unsigned frames = 0;
  ++frames;
  const auto now = Clock();
  if (now - previous < (kOverlayBuild ? 1000000000ULL : 2000000000ULL))
    return;
  unsigned long long snapshot[Count] = {}, snapshotCalls[Count] = {};
  char line[2400];
  int used = std::snprintf(line, sizeof(line), "{\"seconds\":%.3f,\"fps\":%.2f",
                           (now - previous) / 1e9, frames * 1e9 / (now - previous));
  const char* names[] = {"skin",         "mesh",           "upload",        "draw_submit",
                         "present_wait", "audio",          "gpu",           "tick",
                         "simulation",   "replay_capture", "replay_apply",  "mental_snapshot",
                         "tactics",      "crowd_draw",     "crowd_instance"};
  for (int i = 0; i < Count; ++i) {
    const auto ns = counters[i].ns.exchange(0);
    const auto calls = counters[i].calls.exchange(0);
    snapshot[i] = ns;
    snapshotCalls[i] = calls;
    used += std::snprintf(line + used, sizeof(line) - used, ",\"%s\":{\"ms\":%.3f,\"calls\":%llu}",
                          names[i], ns / 1e6, calls);
  }
  std::snprintf(line + used, sizeof(line) - used, "}");
  if (kOverlayBuild) {
    // Per displayed frame, so the parts can be compared with the frame time.
    const double perFrame = frames ? 1.0 / frames : 0.0;
    auto ms = [&](Stage stage) { return snapshot[stage] / 1e6 * perFrame; };
    char text[512];
    std::snprintf(text, sizeof(text),
                  "FPS %.1f  frame %.1f ms | GPU %.1f | draw %.1f | wait %.1f | skin %.1f | "
                  "mesh %.1f | upload %.1f\nsim %.1f ms/frame (%llu ticks/s) | tactics %.1f | "
                  "mental %.1f | audio %.2f | crowd %llu draws",
                  frames * 1e9 / (now - previous), (now - previous) / 1e6 / frames, ms(Gpu),
                  ms(Draw), ms(Swap), ms(Skin), ms(Mesh), ms(Upload), ms(Simulation),
                  snapshotCalls[Tick], ms(Tactics), ms(MentalSnapshot), ms(Audio),
                  snapshotCalls[CrowdDraw] / (frames ? frames : 1));
    std::lock_guard<std::mutex> lock(overlayMutex);
    overlayText = text;
  }
#ifdef __ANDROID__
  __android_log_write(ANDROID_LOG_INFO, "UFGPerf", line);
#else
  std::puts(line);
#endif
  previous = now;
  frames = 0;
}
}
}
