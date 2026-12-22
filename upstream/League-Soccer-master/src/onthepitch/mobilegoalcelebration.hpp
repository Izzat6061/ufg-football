// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>
#include "filmreel.hpp"
// 2027.57: how a goal is celebrated. Six directed scenes (media/film/joy_*.ufm, made by
// tools/mocap/film_scenes.py from recordings of living people): the scorer runs to the stand, does
// what everybody in the stadium understands at once - the airplane, the slide on the knees, the leap
// with a turn, the fists, the hands to the sky, "louder!" - and four team mates run in and hug him.
// The bodies and the shots come from the same recording and are drawn straight from it. Display
// only: the simulation, the replay and the score know nothing of it.
namespace ufg {
constexpr int GoalActorCount = 5;            // the scorer and the four who reach him
constexpr unsigned long GoalStart = 600;     // ms after the goal: the cut to the scene
// The scorer of the leap lands 2.74 s into his scene (joy_leap.ufm); the stand takes breath .55 s
// before (tools/audio/make_stand_call.py).
constexpr unsigned long GoalLandingTime = GoalStart + 3070, GoalCallTime = GoalLandingTime - 550;
constexpr unsigned long GoalWipeTime = 380;  // the last of the scene lies under the wipe to the replay
enum GoalJoy { JoyWings, JoyKnees, JoyLeap, JoyFists, JoySky, JoyCrowd, GoalJoyCount };
inline const char* GoalJoyName(int joy) {
  static const char* const names[GoalJoyCount] = {"wings", "knees", "leap", "fists", "sky", "crowd"};
  return joy >= 0 && joy < GoalJoyCount ? names[joy] : "";
}
// Those the stadium knows by their joy celebrate in their own way at every goal (2027.58: Ronaldo's
// leap with the turn, Messi's hands to the sky, Neymar's play with the stand, Mbappe's fists).
inline int GoalJoyForModel(const std::string& model) {
  static constexpr struct { const char* model; GoalJoy joy; } own[] = {
      {"ronaldo", JoyLeap}, {"messi", JoySky},   {"neymar", JoyCrowd},     {"mbappe", JoyFists},
      {"farrukh", JoyWings}, {"abdujabborov", JoyKnees}, {"israilov", JoyLeap}};
  for (const auto& one : own)
    if (model == one.model)
      return one.joy;
  return -1;
}
// The others: another one from goal to goal.
inline int GoalJoyForSeed(unsigned seed) {
  // UFG_GOAL_STYLE=<0..5> pins one celebration (checks on the PC preview).
  if (const char* pinned = std::getenv("UFG_GOAL_STYLE"))
    return std::abs(std::atoi(pinned)) % GoalJoyCount;
  seed ^= seed >> 13;
  seed *= 2654435761u;
  return int((seed >> 7) % unsigned(GoalJoyCount));
}
// The recordings of all six, loaded with the match.
class GoalReels {
public:
  bool Load() {
    bool all = true;
    for (int i = 0; i < GoalJoyCount; i++)
      all = reels[i].Load(std::string("media/film/joy_") + GoalJoyName(i) + ".ufm") && all;
    return all;
  }
  film::Reel& operator[](int joy) { return reels[std::clamp(joy, 0, int(GoalJoyCount) - 1)]; }
  const film::Reel& operator[](int joy) const { return reels[std::clamp(joy, 0, int(GoalJoyCount) - 1)]; }
  // ms after the goal
  unsigned long End(int joy) const {
    const auto& reel = (*this)[joy];
    return reel.Loaded() ? GoalStart + (unsigned long)(reel.End() * 1000.f) : GoalStart + 1400;
  }
  unsigned long Wipe(int joy) const { return End(joy) - GoalWipeTime; }

private:
  film::Reel reels[GoalJoyCount];
};
struct GoalActor {
  int id = -1, team = -1;
  bool keeper = false;
  Vector3 position = Vector3(0);
};
struct GoalScene {
  unsigned long serial = 0;
  bool ready = false;
  int joy = 0;
  std::array<int, GoalActorCount> ids{{-1, -1, -1, -1, -1}};
  Vector3 landing = Vector3(0), run = Vector3(1, 0, 0);
  float Yaw() const { return std::atan2(run.coords[1], run.coords[0]) - 1.57079633f; }
};
inline GoalScene BuildGoalScene(unsigned long serial, int scoringTeam, int heroID, int scoringSide, int joy,
                                const std::vector<GoalActor>& players, float halfLength = 52.5f,
                                float halfWidth = 34.f) {
  GoalScene s;
  s.serial = serial;
  s.joy = joy;
  const GoalActor* hero = nullptr;
  for (const auto& p : players)
    if (p.team == scoringTeam && p.id == heroID)
      hero = &p;
  if (!hero)  // an own goal: the most advanced man celebrates
    for (const auto& p : players)
      if (p.team == scoringTeam && !p.keeper &&
          (!hero || p.position.coords[0] * -scoringSide > hero->position.coords[0] * -scoringSide))
        hero = &p;
  if (!hero)
    return s;
  s.ids[0] = hero->id;
  const float flank = hero->position.coords[1] < 0 ? -1.f : 1.f;
  s.run = Vector3(-scoringSide * .5f, flank, 0).GetNormalized();
  s.landing = Vector3(-scoringSide * (halfLength - 6.f), flank * (halfWidth - 5.5f), 0);
  // The nearest team mates come to him.
  std::vector<const GoalActor*> mates;
  for (const auto& p : players)
    if (p.team == scoringTeam && p.id != hero->id && !p.keeper)
      mates.push_back(&p);
  std::sort(mates.begin(), mates.end(), [&](const GoalActor* a, const GoalActor* b) {
    const float da = (a->position - hero->position).GetLength(), db = (b->position - hero->position).GetLength();
    return da != db ? da < db : a->id < b->id;
  });
  for (int i = 1; i < GoalActorCount && i <= int(mates.size()); i++)
    s.ids[i] = mates[i - 1]->id;
  s.ready = true;
  return s;
}
// The lens of the scene `ms` after the goal, in the stadium. false: the scene is not on the screen.
inline bool GoalLensAt(const GoalScene& s, const film::Reel& reel, unsigned long ms, film::Lens& out, int& shot) {
  if (!s.ready || ms < GoalStart)
    return false;
  const float seconds = std::min(float(ms - GoalStart) * .001f, reel.End());
  shot = reel.ShotAt(seconds);
  if (!reel.LensAt(shot, seconds, out))
    return false;
  const float yaw = s.Yaw();
  out.eye = s.landing + out.eye.Get2D().GetRotated2D(yaw) + Vector3(0, 0, out.eye.coords[2]);
  out.focus = s.landing + out.focus.Get2D().GetRotated2D(yaw) + Vector3(0, 0, out.focus.coords[2]);
  return true;
}
inline bool GoalReplayDue(unsigned long t, unsigned long end, bool skip, bool paused) {
  return !paused && t >= GoalStart && (t >= end || skip);
}
}  // namespace ufg
