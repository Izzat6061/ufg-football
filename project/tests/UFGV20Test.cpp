// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#undef NDEBUG
#include "mobile_competitions.hpp"
#include "onthepitch/mobilebreakpresentation.hpp"
#include "systems/audio/rendering/mobile_audio_mixer.hpp"
#include "sqlite3.h"
#include "base/log.hpp"
#include <cassert>
#include <filesystem>
#include <chrono>
#include <cstdio>
using namespace ufg::competition;
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& message) {
  std::fprintf(stderr, "%s\n", message.c_str());
  std::abort();
}
}
int main(int argc, char** argv) {
  assert(argc == 2);
  const auto path = std::string(argv[1]) + "/resume_" +
                    std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
                    ".sqlite";
  std::vector<Club> a = {{1, 1, "Madrid", "a"},
                         {2, 1, "Barcelona", "b"},
                         {3, 1, "Atletico", "c"},
                         {4, 1, "Betis", "d"}},
                    b = {{5, 2, "Milan", "e"}, {6, 2, "Inter", "f"}};
  int fixture = 0, season = 0, draw = 0;
  {
    Store s;
    assert(s.Open(path));
    assert(!s.LastSelection("league").user);
    assert(s.Enter("league", 1, 2, a));
    fixture = s.Read().next.id;
    season = s.Read().id;
    assert(s.Arm(fixture));
    assert(s.Finish(2, 1, "stats"));
    fixture = s.Read().next.id;
    assert(s.Arm(fixture));
    assert(s.Enter("champions", 0, 2, a));
    draw = s.Read().fixtures[0].id;
    assert(s.Enter("cup", 2, 5, b));
  }
  {
    Store s;
    assert(s.Open(path));
    auto selected = s.LastSelection("league");
    assert(selected.league == 1 && selected.user == 2);
    assert(s.Enter("league", selected.league, selected.user, a));
    assert(s.Read().id == season && s.Read().next.id == fixture && s.Pending().id == fixture);
    assert(s.Read().fixtures[0].played || s.Read().fixtures[1].played);
    assert(s.LastSelection("champions").user == 2);
    assert(s.Enter("champions", 0, 2, a));
    assert(s.Read().fixtures[0].id == draw);
    assert(s.LastSelection("cup").league == 2);
    assert(s.Enter("league", 2, 5, b));
    assert(s.LastSelection("league").user == 5);
    assert(s.Enter("league", 1, 2, a));
    assert(s.Read().id == season);
  }
  // Old-install migration: no preference/config file is required, no draw reset.
  {
    sqlite3* db = nullptr;
    assert(sqlite3_open(path.c_str(), &db) == SQLITE_OK);
    assert(sqlite3_exec(db, "DROP TABLE selections", nullptr, nullptr, nullptr) == SQLITE_OK);
    sqlite3_close(db);
    Store s;
    assert(s.Open(path));
    auto selected = s.LastSelection("champions");
    assert(selected.user == 2 && selected.league == 0);
    assert(s.Enter("champions", 0, 2, a));
    assert(s.Read().fixtures[0].id == draw);
  }
  puts(
      "PASS V20 SQLite direct resume: persisted per-type league/club, reopen, migration without config, played results/pending fixture/draw unchanged, explicit switching");
  blunted::MobileAudioMixer mixer;
  std::vector<float> pcm(4096, .4f);
  int crowd = mixer.Add(pcm, false);
  mixer.Find(crowd)->loop = true;
  mixer.Play(crowd);
  float out[1024];
  mixer.Mix(out, 512);
  assert(out[1000] > .2f);
  ufg::matchLoopsAudible = false;
  for (int i = 0; i < 4; i++) {
    mixer.Find(crowd)->gain = 1;
    mixer.Play(crowd);
    mixer.Mix(out, 512);
  }
  for (float v : out)
    assert(v == 0);
  std::vector<float> click(4096, .4f);
  int ui = mixer.Add(click, false);
  mixer.Play(ui);
  mixer.Mix(out, 512);
  assert(out[1000] > .2f);
  std::vector<float> retired;
  mixer.Remove(ui, retired);
  ufg::matchLoopsAudible = true;
  mixer.Mix(out, 512);
  assert(out[1000] > .2f);
  puts(
      "PASS V20 native callback gate: crowd silences within four 512-frame blocks (~43ms at 48k), late play/gain cannot revive it; UI remains audible and new match restores ambience");
  for (int id = 1; id <= 2000; id++)
    for (int step = 0; step < 120; step++) {
      const blunted::Vector3 origin(20, 12, 0);
      float t = step * .5f;
      auto half = ufg::BreakPresentationPose(1, id, origin, t),
           full = ufg::BreakPresentationPose(2, id, origin, t);
      assert(half.position.coords[1] < -34.f && half.position.coords[1] >= -47.f);
      assert(std::isfinite(half.angle));
      assert((full.position - origin).GetLength() <= 4.001f);
      assert(origin == blunted::Vector3(20, 12, 0));
      if (t > 8)
        assert(!full.walk);
      if (t > 20)
        assert(!half.walk);
    }
  auto f0 = ufg::BreakPresentationPose(2, 9, blunted::Vector3(20, 12, 0), 0),
       f3 = ufg::BreakPresentationPose(2, 9, blunted::Vector3(20, 12, 0), 3);
  assert((f3.position - f0.position).GetLength() > .2f);
  puts(
      "PASS V20 break presentation: 240000 halftime/fulltime trajectory pairs, teams always off-pitch at halftime, finite/staggered bounded final walk, no input-coordinate writes");
}
