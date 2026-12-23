// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-23.
// 2027.59: how much work a player on the screen is worth, and when a phone gets less of it.
#pragma once
#include <algorithm>
#include <atomic>
namespace ufg {
// 3: the colour of the players for every sample (SSAA), 2: for half of the samples, 1: plain MSAA,
// 0: also no shadows of a player on himself. Set by PlayerDetailGovernor (render thread).
constexpr int kFullPlayerDetail = 3;
inline std::atomic<int> playerDetailLevel{kFullPlayerDetail};
inline float PlayerSampleShare(int level) {
  return level >= 3 ? 1.f : level == 2 ? .5f : 0.f;
}
// 2027.62: of a player this many pixels tall. What the extra samples calm down - folds, seams and
// highlights finer than a pixel - is there while they are small. Close to the camera a pixel is less
// than a thread of the shirt: there the edges (MSAA) are all that is left to smooth, and a face that
// fills half of the picture used to be worked out four times.
inline float PlayerSampleShare(int level, float height) {
  const float share = PlayerSampleShare(level);
  return height > 620.f ? 0.f : height > 380.f ? std::min(share, .5f) : share;
}
inline bool PlayerSelfShadows(int level, int quality) {
  return level > 0 && quality > 0;
}
// A player this many pixels tall: nothing below 130 (the usual view of play), all of it from 200.
inline float SelfShadowStrength(float height) {
  const float t = std::min(1.f, std::max(0.f, (height - 130.f) / 70.f));
  return t * t * (3.f - 2.f * t);
}
// The squares along one side of the depth picture: few players get large ones.
inline int SelfShadowGrid(int players) {
  return players <= 4 ? 2 : players <= 9 ? 3 : 4;
}
// Watches the time between two pictures while a match runs. Too many late ones: one step less work
// at once, without a hitch (nothing is rebuilt). 2027.62: more is only tried again in a break (a menu,
// the end of a half), never while the ball is in play, and later and later when that did not work.
class PlayerDetailGovernor {
 public:
  // `interval`: milliseconds since the picture before; `wanted`: what it should be (16.7 or 33.3).
  int Frame(float interval, float wanted, bool live) {
    if (!live || interval > 250.f) {  // a menu, a loading pause
      frames_ = late_ = 0;
      if (!live && calm_ > wait_ && level_ < kFullPlayerDetail) {
        ++level_;
        raised_ = true;
        calm_ = 0.f;
      }
      return level_;
    }
    ++frames_;
    calm_ += interval;
    if (interval > wanted * 1.35f)
      ++late_;
    if (frames_ < kWindow)
      return level_;
    const bool slow = late_ * 8 > frames_;  // more than one in eight
    frames_ = late_ = 0;
    if (slow) {
      if (level_ > 0) {
        --level_;
        if (raised_)
          wait_ = std::min(wait_ * 2.f, 600000.f);
      }
      raised_ = false;
      calm_ = 0.f;
    }
    return level_;
  }
  int Level() const { return level_; }

 private:
  static constexpr int kWindow = 60;
  int level_ = kFullPlayerDetail, frames_ = 0, late_ = 0;
  float calm_ = 0.f, wait_ = 30000.f;
  bool raised_ = false;
};
}  // namespace ufg
