// UFG_MODIFIED_NOTICE: UFG Football 2027.57 checks of the recorded scenes, 2026-12-22.
#pragma once
#include <gtest/gtest.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "onthepitch/filmreel.hpp"

// What a living body never does, looked for in every frame of a recorded scene as it is drawn at
// 60 frames a second: a limb that jumps, a boot in the turf, a man floating over it, a knee or an
// elbow bent the wrong way, a foot that slides while it carries him.
namespace filmcheck {
using namespace ufg;

inline std::vector<std::uint8_t> Read(const std::string& name) {
  std::ifstream in(std::string(UFG_FILM_DIR) + "/" + name, std::ios::binary);
  return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(in), {});
}
struct Body {
  Vector3 joint[film::BoneCount];
  Quaternion world[film::BoneCount];
  Vector3 sole[2], hand[2], head;
};
inline Body Stand(const film::Pose& pose) {
  static const int parent[film::BoneCount] = {-1, 0, 1, 1, 1, 3, 4, 0, 0, 7, 8, 9, 10};
  Body b;
  for (int i = 0; i < film::BoneCount; i++) {
    const int p = parent[i];
    b.world[i] = p < 0 ? pose.q[i] : (b.world[p] * pose.q[i]).GetNormalized();
    b.joint[i] = p < 0 ? pose.root + Vector3(0, 0, film::PelvisHeight)
                       : b.joint[p] + b.world[p] * film::JointOffset(i);
  }
  for (int s = 0; s < 2; s++) {
    b.sole[s] = b.joint[11 + s] + b.world[11 + s] * Vector3(0, -.08f, -.09f);
    b.hand[s] = b.joint[5 + s] + b.world[5 + s] * Vector3(0, 0, -.30f);
  }
  b.head = b.joint[2] + b.world[2] * Vector3(0, 0, .16f);
  return b;
}
// 2027.57.3: a man as the game draws him: in his own height, with the trunk and the arms on the joints
// of his model (donorvisualrig.hpp; here those of a middling one). What happens between two men has
// to be measured on this body.
struct Drawn {
  Vector3 joint[7];  // the pelvis, the chest, the neck, the shoulders, the elbows
  Quaternion world[film::BoneCount];
  Vector3 arm[2][5];  // the elbow, the forearm, the wrist, the palm, the fingers
  float tall;
};
inline Drawn Draw(const film::Pose& pose, float tall = 1.82f / 1.92f) {
  static const Vector3 rest[7] = {{0, 0, .96f}, {0, .002f, 1.065f}, {0, .055f, 1.54f}, {.205f, .035f, 1.49f},
                                  {-.205f, .035f, 1.49f}, {.195f, .035f, 1.162f}, {-.195f, .035f, 1.162f}};
  static const int parent[7] = {-1, 0, 1, 1, 1, 3, 4};
  Drawn d;
  d.tall = tall;
  const Body skeleton = Stand(pose);
  for (int i = 0; i < film::BoneCount; i++)
    d.world[i] = skeleton.world[i];
  d.joint[0] = pose.root + Vector3(0, 0, film::PelvisHeight);
  for (int i = 1; i < 7; i++)
    d.joint[i] = d.joint[parent[i]] + d.world[parent[i]] * (rest[i] - rest[parent[i]]);
  const Vector3 foot(pose.root.coords[0], pose.root.coords[1], 0);
  for (auto& j : d.joint)
    j = foot + (j - foot) * tall;
  for (int s = 0; s < 2; s++)
    for (int k = 0; k < 5; k++)
      d.arm[s][k] = d.joint[5 + s] + d.world[5 + s] * Vector3(0, 0, -.11f * float(k) * tall);
  return d;
}
// Is a point deep in his trunk: more than six centimetres under the shirt from the front, the back or
// the side?
inline bool Inside(const Drawn& d, const Vector3& point) {
  const Vector3 q = d.world[1].GetInverse() * (point - d.joint[1]) * (1.f / d.tall) + Vector3(0, .002f, 1.065f);
  const float x = q.coords[0] / .13f, y = (q.coords[1] - .02f) / .095f;
  return q.coords[2] > 1.f && q.coords[2] < 1.42f && x * x + y * y < 1.f;
}
inline float Angle(const Quaternion& a, const Quaternion& b) {
  float d = 0;
  for (int i = 0; i < 4; i++)
    d += a.elements[i] * b.elements[i];
  return 2.f * std::acos(std::min(1.f, std::fabs(d))) * 57.29578f;
}
struct Limits {
  float turn = 40.f;     // degrees a joint may turn in 1/60 s: the leg of a hard shot, a sprinter's arm
  float jerk = 13.f;     // ... and how much of it may come from nowhere, against the frames around it
  float speed = 18.5f;   // m/s of a hand (a sprinter's) or half of a boot's
  float air = .06f;      // m the lower boot may be over the turf ...
  float longest = .55f;  // ... for no longer than this (s)
  float slide = 2.2f;    // m/s at the stillest moment of a step: a sprinter only brushes the turf ...
  bool runs = true;      // ... who does not run stands on it
  bool lies = false;     // he goes to the ground (a slide on the knees, a dive)
};
inline void Alive(const film::Track& track, const std::string& who, const Limits& limits = Limits()) {
  std::vector<Body> body;
  for (float t = track.start; t <= track.End(); t += 1.f / 60.f) {
    film::Pose pose;
    ASSERT_TRUE(film::Motion::Sample(track, t, pose)) << who;
    body.push_back(Stand(pose));
  }
  const auto second = [&](size_t i) { return track.start + float(i) / 60.f; };
  float slide = 0, air = 0, longest = 0, lowest = 1, jerk = 0, bent = 0, still[2] = {}, slideAt = 0;
  int down[2] = {};
  for (size_t i = 1; i < body.size(); i++) {
    const Body &now = body[i], &before = body[i - 1];
    const float low = std::min(now.sole[0].coords[2], now.sole[1].coords[2]);
    lowest = std::min(lowest, low);
    air = low > limits.air ? air + 1.f / 60.f : 0.f;
    longest = std::max(longest, air);
    for (int b = 0; b < film::BoneCount; b++) {
      const float turn = Angle(now.world[b], before.world[b]);
      EXPECT_LT(turn, limits.turn) << who << " " << film::BoneName(b) << " at " << second(i);
      if (i >= 3 && i + 3 < body.size()) {
        const float around = std::max(Angle(body[i - 1].world[b], body[i - 2].world[b]),
                                      Angle(body[i + 1].world[b], now.world[b]));
        jerk = std::max(jerk, turn - around);
        EXPECT_LT(turn - around, limits.jerk) << who << " " << film::BoneName(b) << " at " << second(i);
      }
    }
    for (int s = 0; s < 2; s++) {
      EXPECT_LT((now.hand[s] - before.hand[s]).GetLength() * 60.f, limits.speed) << who << " hand at " << second(i);
      const float over = (now.sole[s] - before.sole[s]).Get2D().GetLength() * 60.f;
      EXPECT_LT(over, limits.speed * 2.f) << who << " boot at " << second(i);
      // A step: the boot is down for a tenth of a second or more. Some time in it, it stands still - or
      // the other one does, and this one only swings past it.
      const float beside = (now.sole[1 - s] - before.sole[1 - s]).Get2D().GetLength() * 60.f;
      if (now.sole[s].coords[2] < .05f) {
        still[s] = down[s]++ ? std::min(still[s], std::min(over, beside)) : over;
      } else {
        if (down[s] >= 6 && still[s] > slide) {
          slide = still[s];
          slideAt = second(i);
        }
        down[s] = 0;
      }
      // A knee bends one way: the shin never goes past the thigh towards the toes.
      const Vector3 thigh = (now.joint[9 + s] - now.joint[7 + s]).GetNormalized(),
                    shin = (now.joint[11 + s] - now.joint[9 + s]).GetNormalized(),
                    toes = now.world[11 + s] * Vector3(0, -1, 0);
      const float past = (shin - thigh).GetDotProduct(toes - shin * toes.GetDotProduct(shin));
      bent = std::max(bent, past);
      EXPECT_LT(past, .30f) << who << " knee at " << second(i);
    }
  }
  if (std::getenv("UFG_FILM_REPORT"))
    std::printf("film %-22s slide %.2f m/s, in the air %.2f s, lowest %.3f m, jerk %.1f, knee %.2f\n", who.c_str(),
                slide, longest, lowest, jerk, bent);
  if (!limits.lies) {
    EXPECT_GT(lowest, -.07f) << who;
    EXPECT_LE(longest, limits.longest) << who;
    EXPECT_LT(slide, limits.runs ? limits.slide : .2f) << who << " at " << slideAt;
  }
}
// Nobody's arm goes through a body, not his own and not another's.
struct Man {
  const film::Track* track;
  float tall;
  std::string who;
};
inline void ArmsOutside(const std::vector<Man>& men, float from, float to) {
  int inside = 0;
  for (float t = from; t < to; t += .04f) {
    std::vector<Drawn> all;
    for (const auto& m : men) {
      film::Pose pose;
      ASSERT_TRUE(film::Motion::Sample(*m.track, t, pose)) << m.who;
      all.push_back(Draw(pose, m.tall));
    }
    for (size_t a = 0; a < all.size(); a++)
      for (size_t b = 0; b < all.size(); b++)
        for (int s = 0; s < 2; s++)
          for (int k = a == b ? 1 : 0; k < 5; k++)
            if (Inside(all[b], all[a].arm[s][k])) {
              inside++;
              EXPECT_TRUE(false) << men[a].who << (s ? " right" : " left") << " arm in " << men[b].who << " at " << t;
              k = 5;
            }
  }
  if (std::getenv("UFG_FILM_REPORT"))
    std::printf("film %-22s arms in bodies: %d\n", men[0].who.c_str(), inside);
}
// The shots of a reel: one after another without a hole, no jump inside a shot, never in the turf.
inline void Shots(const film::Reel& reel, float from, float to, float gap, float step = .16f) {
  int previous = reel.ShotAt(from);
  ASSERT_GE(previous, 0);
  film::Lens before, now;
  ASSERT_TRUE(reel.LensAt(previous, from, before));
  float hole = 0;
  // A frame of the game may fall on any moment: a hole of a few milliseconds between two shots
  // would show another camera for one frame. A hole is either meant (the fans) or not there.
  int empty = 0;
  for (int ms = 0; from + float(ms) * .001f < to; ms++) {
    if (reel.ShotAt(from + float(ms) * .001f) < 0) {
      empty++;
      continue;
    }
    EXPECT_TRUE(empty == 0 || empty > 500) << empty << " ms without a lens before " << from + float(ms) * .001f;
    empty = 0;
  }
  EXPECT_EQ(empty, 0);
  for (float t = from + 1.f / 60.f; t < to; t += 1.f / 60.f) {
    const int shot = reel.ShotAt(t);
    if (shot < 0) {
      hole += 1.f / 60.f;
      ASSERT_LE(hole, gap) << t;
      previous = -1;
      continue;
    }
    hole = 0;
    ASSERT_TRUE(reel.LensAt(shot, t, now));
    EXPECT_GT(now.eye.coords[2], .12f) << t;
    EXPECT_GT(now.fov, 8.f) << t;
    EXPECT_LT(now.fov, 75.f) << t;
    EXPECT_GT((now.focus - now.eye).GetLength(), .8f) << t;
    if (shot == previous) {
      EXPECT_LT((now.eye - before.eye).GetLength(), step) << t;
      const Vector3 a = (now.focus - now.eye).GetNormalized(), b = (before.focus - before.eye).GetNormalized();
      EXPECT_LT((a - b).GetLength() * 57.3f, 3.2f) << t;  // degrees in a frame: a pan, never a jerk
      EXPECT_GE(now.scene, before.scene) << t;
    }
    previous = shot;
    before = now;
  }
}
}  // namespace filmcheck
