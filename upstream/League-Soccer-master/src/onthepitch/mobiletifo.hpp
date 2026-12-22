// UFG_MODIFIED_NOTICE: Important matches and the supporters' banner for UFG Football Android, 2026-12-22.
#pragma once
#include <algorithm>
#include <string>
namespace ufg {
// 2027.54 how much is at stake. The supporters prepare the giant UFG banner for everything above
// kOrdinaryMatch, and the presentation gets one more shot, of the banner.
enum MatchImportance {
  kOrdinaryMatch = 0,
  kBigMatch = 1,      // every fourth match of a league, a group stage, a career, friendlies
  kPlayoff = 2,       // the play-off round and the 1/16 and 1/8 finals
  kQuarterFinal = 3,
  kSemiFinal = 4,
  kFinal = 5
};
constexpr int kBigMatchEvery = 4;
// type: competition type of mobile_competitions; roundMatches: fixtures in this round (it tells
// the stage of a knock-out); userMatch: 1 for the first match of the user's team in the season.
inline int CompetitionImportance(const std::string& type, int round, int roundMatches,
                                 int userMatch, bool lastOfLeague) {
  const bool knockout =
      type == "cup" || ((type == "champions" || type == "nations") && round >= 9);
  if (knockout) {
    if (type == "champions" && round == 9) return kPlayoff;
    return roundMatches <= 1   ? kFinal
           : roundMatches == 2 ? kSemiFinal
           : roundMatches <= 4 ? kQuarterFinal
                               : kPlayoff;
  }
  return (userMatch > 0 && userMatch % kBigMatchEvery == 0) || lastOfLeague ? kBigMatch
                                                                           : kOrdinaryMatch;
}
inline int SeriesImportance(int matchNumber) {
  return matchNumber > 0 && matchNumber % kBigMatchEvery == 0 ? kBigMatch : kOrdinaryMatch;
}

// The banner hangs behind the goal, from the front edge of the roof (29 m) down to the first
// rows (metres; x is the distance from the halfway line).
constexpr float kTifoLowerX = 66.4f, kTifoLowerZ = 2.5f, kTifoUpperX = 71.2f, kTifoUpperZ = 25.4f;
constexpr float kTifoWidth = 41.0f;  // 16:9, as the picture
constexpr float kTifoRaiseSeconds = 7.0f;
// 0 folded .. 1 hanging: pulled up by the ropes, slowing down towards the roof.
inline float TifoRaise(float seconds) {
  const float t = std::clamp(seconds / kTifoRaiseSeconds, 0.f, 1.f);
  return 1.f - (1.f - t) * (1.f - t) * (1.f + .35f * t);
}
// At the left end (seen by the presentation camera); in a semi-final and a final at both ends.
inline bool TifoAtBothEnds(int importance) { return importance >= kSemiFinal; }
// 2027.56 the presentation: the flight over the empty ground (with the match card), the two fan
// clubs, the banner of an important match, the star of each team at the touchline, the line-ups.
constexpr unsigned long kDescent_ms = 4600, kLongDescent_ms = 7000;  // without / with no 3D fans
constexpr unsigned long kFanShots_ms = 3800, kHomeFanShot_ms = 2000;
constexpr unsigned long kTifoShotLength_ms = 10000;
constexpr unsigned long kHeroShot_ms = 2500, kHeroShots_ms = 2 * kHeroShot_ms;
constexpr unsigned long kLineUp_ms = 4000;  // each of the two line-ups
inline unsigned long TifoShotStart_ms(bool fans) {
  return fans ? kDescent_ms + kFanShots_ms : kLongDescent_ms;
}
// on the match clock: the banner has just left the rows when the shot begins
inline float TifoStartSeconds(bool fans) { return TifoShotStart_ms(fans) * .001f - .6f; }

// Supporters with big flags on the pitch before kick-off (yaw: the plane they swing the flag in).
struct FlagBearer {
  float x, y, z, yaw;
  int pattern;
};
constexpr FlagBearer kFlagBearers[] = {
    {-44.f, 25.5f, 0.f, 1.35f, 1}, {-41.f, -29.5f, 0.f, 1.80f, 2},
    {-14.f, 27.f, 0.f, .10f, 0},   {15.f, 27.f, 0.f, -.10f, 1},
};
constexpr int kFlagBearerCount = int(sizeof(kFlagBearers) / sizeof(kFlagBearers[0]));
}  // namespace ufg
