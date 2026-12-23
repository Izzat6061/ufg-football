// UFG_MODIFIED_NOTICE: Checks of the 2027.60 change between clips for UFG Football Android, 2026-12-23.
#include <gtest/gtest.h>
#include <vector>

#include "onthepitch/player/humanoid/posecarry.hpp"

using namespace ufg;
using blunted::QUATERNION_IDENTITY;

namespace {
constexpr float kRate = 25.f;  // movement: .20 s
Quaternion Turn(float x, float y = 0.f, float z = 0.f) { return TurnOf(Vector3(x, y, z)); }
float Apart(const Quaternion& a, const Quaternion& b) { return TurnBetween(a, b).GetLength(); }

// A joint swinging about x: the old clip at `old` rad/s, then, from picture 10 on, a clip `gap` rad
// away that swings at `fresh`. Returns the shown angles.
std::vector<float> Swing(float dt, float old, float gap, float fresh, int pictures) {
  std::vector<float> shown;
  PoseCarry carry;
  float last = 0.f, spin = old, start = 0.f;
  for (int i = 0; i < pictures; i++) {
    const float now = i * dt;
    const float clip = i < 10 ? old * now : old * 9 * dt + gap + fresh * (now - 9 * dt);
    float x = clip;
    if (i == 10) {
      carry.Begin(Turn(last), Vector3(0), Vector3(spin, 0, 0), Vector3(0), Turn(clip), Vector3(0),
                  Vector3(fresh, 0, 0), Vector3(0), dt);
      start = now - dt;
    }
    if (i >= 10)
      x = TurnBetween(QUATERNION_IDENTITY, carry.Turned(Turn(clip), kRate, now - start)).coords[0];
    spin = (x - last) / dt;
    last = x;
    shown.push_back(x);
  }
  return shown;
}
}  // namespace

TEST(PoseCarryTest, TurnsThereAndBack) {
  const Quaternion a = Turn(.4f, -.7f, .2f), b = Turn(-1.1f, .3f, .9f);
  EXPECT_NEAR(Apart(TurnOf(TurnBetween(a, b)) * a, b), 0.f, 1e-3f);
  EXPECT_NEAR(TurnBetween(a, a).GetLength(), 0.f, 1e-3f);
  // The other sign of the same quaternion is no turn at all.
  const Quaternion other(-a.elements[0], -a.elements[1], -a.elements[2], -a.elements[3]);
  EXPECT_NEAR(Apart(a, other), 0.f, 1e-3f);
}

TEST(PoseCarryTest, KeepsTheSwingAtTheChange) {
  const auto x = Swing(1.f / 60.f, 4.f, -.3f, 3.f, 40);
  const float before = (x[9] - x[8]) * 60.f, at = (x[10] - x[9]) * 60.f, next = (x[11] - x[10]) * 60.f;
  EXPECT_NEAR(before, 4.f, .05f);
  EXPECT_GT(at, 1.f);  // the old cross-fade: 0
  EXPECT_LT(std::fabs(at - before), 3.f);
  EXPECT_LT(std::fabs(next - at), 3.f);
  // A fifth of a second later the new clip plays alone.
  EXPECT_NEAR(x[25], 4.f * 9 / 60.f - .3f + 3.f * 16 / 60.f, .02f);
}

TEST(PoseCarryTest, NeverFliesAwayAtAnyRate) {
  for (float fps : {8.f, 12.f, 20.f, 30.f, 45.f, 60.f, 90.f})
    for (float old : {-12.f, 0.f, 12.f})
      for (float gap : {-1.2f, .0f, 1.2f}) {
        const float dt = 1.f / fps;
        const auto x = Swing(dt, old, gap, 2.f, 10 + int(.4f * fps) + 2);
        for (size_t i = 10; i < x.size(); i++) {
          const float clip = old * 9 * dt + gap + 2.f * (i - 9) * dt;
          const float off = std::fabs(std::remainder(x[i] - clip, 2.f * 3.14159265f));
          EXPECT_LT(off, std::fabs(gap) + .45f) << fps << " " << old << " " << gap;
        }
      }
}

TEST(PoseCarryTest, ANewClipInEveryPictureStillEndsInTheClip) {
  // Ten pictures a second and a change in each: the pose must follow, not swing on by itself.
  for (float fps : {10.f, 20.f, 30.f, 60.f}) {
    const float dt = 1.f / fps;
    Quaternion shown = Turn(1.5f);
    Vector3 at(0, 0, .4f), spin(10.f, 0, 0), move(0, 0, 2.f);
    for (int i = 0; i < int(fps); i++) {
      PoseCarry carry;
      carry.Begin(shown, at, spin, move, QUATERNION_IDENTITY, Vector3(0), Vector3(0), Vector3(0), dt);
      const Quaternion now = carry.Turned(QUATERNION_IDENTITY, kRate, dt);
      const Vector3 there = carry.Moved(Vector3(0), kRate, dt);
      spin = Limited(TurnBetween(shown, now) * (1.f / dt), 14.f);
      move = Limited((there - at) * (1.f / dt), 2.f);
      shown = now;
      at = there;
    }
    EXPECT_LT(Apart(shown, QUATERNION_IDENTITY), .05f) << fps;
    EXPECT_LT(at.GetLength(), .02f) << fps;
  }
}
