// UFG_MODIFIED_NOTICE: UFG Football 2027 footballer career: place in the squad, key moments of a
// match, skills, own staff and the marks explained, 2026-12-23.
#pragma once
#include "mobile_career.hpp"

namespace ufg::career {
// ---- place in the squad --------------------------------------------------------------------
enum Status { kOutside = 0, kBench, kRotation, kStarter, kLeader };
Status SquadStatus(const Profile& p);
const char* StatusName(Status s);
// What is missing for the next step ("" for a leader).
std::string StatusHint(const Profile& p, const std::string& rivalName, int rivalRating);

// ---- how hard to train ---------------------------------------------------------------------
enum Load { kLight = 0, kNormal, kHard, kLoads };
const char* LoadName(int load);
int LoadEnergy(int load, int attribute);
int InjuryRisk(const Profile& p, int load);  // percent

// ---- skills (a point at every third level of the overall from 72) ----------------------------
enum Perk { kPerkFinisher = 0, kPerkLongShot, kPerkFirstTouch, kPerkBurst, kPerkVision, kPerkIron,
            kPerkHeader, kPerkTackler, kPerkCold, kPerks };
const char* PerkName(int perk);
const char* PerkNote(int perk);
int PerkPoints(const Profile& p);  // free points
bool HasPerk(const Profile& p, int perk);
bool TakePerk(Profile& p, int perk, std::string& message);
// Extra points of an engine stat ("technical_shot", ...) from the skills.
int PerkBonus(int perks, const std::string& stat);

// ---- own staff, paid from the salary after every match ---------------------------------------
enum Staff { kTrainer = 0, kPhysio, kPsychologist, kStaff };
const char* StaffName(int who);
const char* StaffNote(int who);
std::int64_t StaffFee(const Profile& p, int who, int level);  // a match week
bool HireStaff(Profile& p, int who, std::string& message);    // next level, 0..3; from 3 to none

// ---- the key moments of a match ---------------------------------------------------------------
struct Moment {
  int minute = 0, id = -1;
  std::string title;
  std::vector<std::string> choices;
  std::vector<int> attribute, chance;  // what it needs and how likely it is (percent)
};
struct MomentLine {
  int minute = 0, kind = 0;  // 0 text, 1 our goal, 2 their goal, 3 good, 4 bad
  std::string text;
};
struct Moments {
  bool active = false, finished = false, sub = false, home = true;
  int next = 0, minute = 0, from = 0;
  std::uint32_t seed = 2027;
  float own = .6f, other = .6f;
  std::vector<int> minutes, used;
  Moment now;
  std::vector<MomentLine> feed;
  PlayerMatch line;
  int good = 0, bad = 0;
};
void StartMoments(Moments& m, const Profile& p, float own, float other, bool home);
void PlayMoments(Moments& m, const Profile& p);              // up to the next moment or the end
std::string Act(Moments& m, const Profile& p, int choice);   // its outcome ("" if invalid)

// ---- the mark, line by line --------------------------------------------------------------------
struct MarkPart {
  int value = 0;  // tenths
  std::string why;
};
std::vector<MarkPart> MarkParts(const PlayerMatch& m);
}  // namespace ufg::career
