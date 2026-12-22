// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
// Modified for UFG Android, 2026-10-16: match-specific supporter clothing only.
#include <atomic>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <mutex>
#include <string>
namespace ufg {
inline std::atomic<uint32_t> crowdHomePrimary{0xffffff}, crowdHomeSecondary{0xc8c8c8};
inline std::atomic<uint32_t> crowdAwayPrimary{0x004d98}, crowdAwaySecondary{0xa50044};
// 2027.55 the flag of the nation or the crest of the club for the supporters' flags. Written when
// the match is loaded, read by the renderer when `version` changes.
struct CrowdBadge {
  std::string path;
  bool nation = false;  // the picture is the whole flag, not a crest on the club's colours
};
struct CrowdBadges {
  std::mutex mutex;
  CrowdBadge home, away;
  std::atomic<int> version{0};
};
inline CrowdBadges crowdBadges;
// images_teams/nations/uzb.png is the crest of a national team, .../flags/uzb.png its flag.
inline CrowdBadge BadgeForLogo(const std::string& logo) {
  const auto at = logo.find("/nations/");
  if (at == std::string::npos)
    return {logo, false};
  return {logo.substr(0, at) + "/nations/flags/" + logo.substr(at + 9), true};
}
inline void SetCrowdBadges(const std::string& homeLogo, const std::string& awayLogo) {
  std::lock_guard<std::mutex> lock(crowdBadges.mutex);
  crowdBadges.home = BadgeForLogo(homeLogo);
  crowdBadges.away = BadgeForLogo(awayLogo);
  ++crowdBadges.version;
}
// The sectors of the fan clubs, as in simple.vert (fanSector): -1 home, 1 away, 0 nobody's.
inline int FanSector(float x, float y, float z) {
  if (z > 8.5f)
    return 0;
  if (std::fabs(x) > 62.f && std::fabs(y) < 27.f)
    return x < 0 ? -1 : 1;
  if (y > 44.f && std::fabs(x) > 8.f && std::fabs(x) < 34.f)
    return x < 0 ? -1 : 1;
  return 0;
}
// The steps of the lower tier: row 0 is the first one. Seats are 2/3 m apart; a supporter stands
// kFanDepth behind the edge of his step, his seat (seat_rows.bin) is right behind him.
constexpr float kSeatPitch = 2.f / 3.f, kFanDepth = .40f;
constexpr float kFirstRowSide = 44.8f, kFirstRowEnd = 64.8f, kRowDepth = .8f, kRowRise = .3f,
                kFirstFloor = .6f;
constexpr float kFanGroupX = 14.f;  // middle of the two blocks with 3D people (far stand)
struct FanPlace {
  float x, y, z, yaw;
};
// 3D supporter number `column` of `columns` (even) in the group of one side (-1 / 1). yaw turns
// the mesh, which looks along -y, to where the shader turns the pictures: the pitch in front and
// a little towards the centre circle.
inline FanPlace FanGroupPlace(int side, int row, int column, int columns) {
  FanPlace p;
  p.x = side * kFanGroupX + (column - (columns - 1) * .5f) * kSeatPitch;
  p.y = kFirstRowSide + row * kRowDepth + kFanDepth;
  p.z = kFirstFloor + row * kRowRise;
  const float length = std::hypot(p.x, p.y);
  float lookX = -.45f * p.x / length, lookY = -1.f - .45f * p.y / length;
  p.yaw = std::atan2(lookX, -lookY);
  return p;
}
// Two of the second row carry flags (the same test is in simple.vert).
inline bool FanGroupBearer(float x, float y) {
  return std::fabs(y - (kFirstRowSide + kRowDepth + kFanDepth)) < .2f &&
         std::fabs(std::fabs(std::fabs(x) - kFanGroupX) - 1.667f) < .2f;
}
// Hands on the pole in the bearer's clip (make_supporters.py, pole): ahead of the body, height.
constexpr float kPoleAhead = .33f, kPoleHeight = 1.31f;
inline uint32_t PackCrowdColor(float r, float g, float b) {
  return (uint32_t(std::clamp(r, 0.f, 255.f)) << 16) | (uint32_t(std::clamp(g, 0.f, 255.f)) << 8) |
         uint32_t(std::clamp(b, 0.f, 255.f));
}
}
