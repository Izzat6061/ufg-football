// UFG_MODIFIED_NOTICE: UFG Football 2027 career match hooks, 2026-12-03.
#pragma once
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
namespace ufg {
// Rotation (radians) applied to the touch joystick while the footballer camera looks along the
// pitch: screen "up" then means "towards the opponent goal". 0 for every other camera.
inline std::atomic<float>& TouchInputYaw() {
  static std::atomic<float> yaw{0.f};
  return yaw;
}
inline void RotateTouchInput(float& x, float& y) {
  const float yaw = TouchInputYaw().load();
  if (yaw == 0.f)
    return;
  const float c = std::cos(yaw), s = std::sin(yaw), rx = x * c - y * s, ry = x * s + y * c;
  x = rx;
  y = ry;
}
// Yaw for a camera looking along world direction (ax, ay): rotates screen-up (0,1) onto it.
inline float ChaseInputYaw(float ax, float ay) {
  return std::atan2(ay, ax) - 1.5707963f;
}
// 2027.61: the coach's career - how much better (or worse) a team plays than its level because of the
// decisions on the bench (-.3 .. .3, computer teams only); 0 in every other match.
inline std::atomic<float>& TeamEdge(int team) {
  static std::atomic<float> edge[2] = {{0.f}, {0.f}};
  return edge[team == 1];
}
// The career footballer: how gladly team mates pass to him (-1 .. 1).
inline std::atomic<float>& CareerPassTrust() {
  static std::atomic<float> trust{0.f};
  return trust;
}
// New tactics of both teams, sent by the career screen and taken by the simulation.
struct CoachOrders {
  std::mutex mutex;
  std::atomic<bool> pending{false};
  std::vector<std::pair<std::string, float>> tactics[2];
};
inline CoachOrders& Orders() {
  static CoachOrders orders;
  return orders;
}
// Coach touchline instruction during a live match: -1 none, 0 defend, 1 balance, 2 attack.
inline std::atomic<int>& CoachInstruction() {
  static std::atomic<int> value{-1};
  return value;
}
// Team the call is for in a normal match (-1: the career coach team).
inline std::atomic<int>& CoachTeam() {
  static std::atomic<int> value{-1};
  return value;
}
}  // namespace ufg
