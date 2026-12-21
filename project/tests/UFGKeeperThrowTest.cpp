// UFG_MODIFIED_NOTICE: UFG Football 2027 goalkeeper distribution test, 2026-12-10.
// 2027.26: the rules of keeperthrow.hpp, and - when UFG_ANIM_DIR is set - that the one-handed
// throw clips are selectable only from the hands and only as the long-throw style, while the
// engine's two-handed throws stay the short-throw style.
#include "onthepitch/keeperthrow.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

static void check(bool ok, const char* message) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}

// <key>\n\tvalue\n</key> blocks and the football extension line of an .anim file.
static std::map<std::string, std::string> Variables(const std::string& path, float* ballHeight) {
  std::ifstream in(path);
  std::map<std::string, std::string> out;
  std::string line, key;
  while (std::getline(in, line)) {
    if (line.rfind("extension,football,", 0) == 0 && ballHeight) {
      std::stringstream parts(line);
      std::string field;
      for (int i = 0; i < 6 && std::getline(parts, field, ','); i++)
        if (i == 5) *ballHeight = std::stof(field);
    } else if (line.size() > 2 && line[0] == '<' && line[1] != '/') {
      key = line.substr(1, line.find('>') - 1);
    } else if (!key.empty() && line.rfind("</", 0) != 0) {
      const auto first = line.find_first_not_of(" \t"), last = line.find_last_not_of(" \t\r");
      out[key] = first == std::string::npos ? "" : line.substr(first, last - first + 1);
      key.clear();
    }
  }
  check(!out.empty(), ("cannot read " + path).c_str());
  return out;
}

int main() {
  // Style: short pass to a close team-mate = two hands; far, through or lofted = one hand.
  check(ufg::KeeperThrowStyle(false, 9.f) == 0, "short throw to a close team-mate is two-handed");
  check(ufg::KeeperThrowStyle(false, 0.f) == 0, "a pass without a receiver stays two-handed");
  check(ufg::KeeperThrowStyle(false, 25.f) == 1, "a far receiver gets the one-handed throw");
  check(ufg::KeeperThrowStyle(true, 9.f) == 1, "through / lofted passes from the hands are one-handed");

  // Control: only while holding the ball in open play, and not forever.
  check(ufg::HumanControlsHoldingKeeper(true, true, false, 0), "human takes the keeper at the catch");
  check(ufg::HumanControlsHoldingKeeper(true, true, false, ufg::kKeeperHumanHold_ms - 1),
        "human keeps the keeper until the hold limit");
  check(!ufg::HumanControlsHoldingKeeper(true, true, false, ufg::kKeeperHumanHold_ms),
        "CPU distributes after the hold limit");
  check(!ufg::HumanControlsHoldingKeeper(false, true, false, 0), "no control without the ball");
  check(!ufg::HumanControlsHoldingKeeper(true, false, false, 0), "no control out of play");
  check(!ufg::HumanControlsHoldingKeeper(true, true, true, 0), "set pieces keep their own taker");

  // Movement of the human keeper with the ball. Own goal at x = +52.5 (side +1 team).
  {
    float x = 1, y = 0, v = 5.5f;
    ufg::KeeperHoldingInput(x, y, v, 45.f, 52.5f, 200, 5.f);
    check(v == 0.f, "keeper stands still right after the catch");
    x = 1, y = 0, v = 5.5f;
    ufg::KeeperHoldingInput(x, y, v, 45.f, 52.5f, 900, 5.f);
    check(v == 5.f && x == 1.f, "away from the line he may walk back, capped at a walk");
    x = 1, y = 0, v = 5.5f;
    ufg::KeeperHoldingInput(x, y, v, 50.f, 52.5f, 900, 5.f);
    check(v == 0.f, "near his line a stick held backwards does not carry the ball into the net");
    x = .7f, y = .7f, v = 5.f;
    ufg::KeeperHoldingInput(x, y, v, 50.f, 52.5f, 900, 5.f);
    check(x == 0.f && y == 1.f && v > 3.f && v < 4.f, "near his line he can still walk sideways");
    x = -1, y = 0, v = 5.f;
    ufg::KeeperHoldingInput(x, y, v, 50.f, 52.5f, 900, 5.f);
    check(x == -1.f && v == 5.f, "he can always walk out toward the pitch");
    x = -1, y = 0, v = 5.f;  // mirrored: own goal at -52.5
    ufg::KeeperHoldingInput(x, y, v, -50.f, -52.5f, 900, 5.f);
    check(v == 0.f, "the guard works for both ends of the pitch");
  }

  {
    float x = .8f;
    ufg::KeeperThrowAwayFromOwnGoal(x, 52.5f);
    check(x == -.8f, "a backward throw is turned toward the pitch");
    x = -.5f;
    ufg::KeeperThrowAwayFromOwnGoal(x, 52.5f);
    check(x == -.5f, "a forward throw is kept");
    x = -.8f;
    ufg::KeeperThrowAwayFromOwnGoal(x, -52.5f);
    check(x == .8f, "the other end too");
  }

  // Shots that make a keeper dive even when no save reaches (own goal at x = +52.5).
  check(ufg::ShotThreatensGoalMouth(44.f, 0.f, .3f, 30.f, 9.f, 2.f, 52.5f),
        "hard shot into the corner, 0.28 s from the line: dive");
  check(!ufg::ShotThreatensGoalMouth(44.f, 0.f, .3f, 30.f, 20.f, 2.f, 52.5f), "wide shot: no dive");
  check(!ufg::ShotThreatensGoalMouth(44.f, 0.f, .3f, 30.f, 0.f, 12.f, 52.5f), "over the bar: no dive");
  check(ufg::ShotThreatensGoalMouth(30.f, 0.f, .3f, 30.f, 3.f, 2.f, 52.5f),
        "0.75 s away: the keeper already dives (the dive saves only what it really reaches)");
  check(!ufg::ShotThreatensGoalMouth(20.f, 0.f, .3f, 30.f, 3.f, 2.f, 52.5f), "1.1 s away: not yet");
  check(!ufg::ShotThreatensGoalMouth(44.f, 0.f, .1f, 6.f, 0.f, 0.f, 52.5f), "slow ball: no dive");
  check(!ufg::ShotThreatensGoalMouth(44.f, 0.f, .3f, -30.f, 0.f, 2.f, 52.5f), "ball going away: no dive");
  check(ufg::ShotThreatensGoalMouth(-44.f, 0.f, .3f, -30.f, -9.f, 2.f, -52.5f), "other end too");

  if (const char* dir = std::getenv("UFG_ANIM_DIR")) {
    const std::string root(dir);
    for (const char* folder : {"pass", "highpass"}) {
      for (int i = 0; i < 2; i++) {
        float height = 0;
        const auto v = Variables(root + "/" + folder + "/idle/special/ufg_cmu_gk_throw_" +
                                     std::to_string(i) + ".anim",
                                 &height);
        check(v.at("incoming_retain_state") == "right_elbow", "one-hand throw starts from the hands");
        check(std::atof(v.at("specialvar1").c_str()) == 1, "one-hand throw is the long style");
        check(v.at("type") == (std::string(folder) == "pass" ? "shortpass" : "highpass"),
              "clip type matches its folder");
        check(v.at("ufg_mocap") == "1", "clip is marked as motion capture");
        check(height > 1.5f && height < 2.1f, "ball leaves the hand above the head");
      }
      const auto engine = Variables(root + "/" + folder + "/idle/special/000_throw.anim", nullptr);
      check(engine.count("specialvar1") == 0, "engine two-handed throw stays the short style");
      check(engine.at("incoming_retain_state") == "right_elbow", "engine throw is from the hands");
    }
    std::printf("throw clips checked in %s\n", dir);
  }
  std::printf("UFGKeeperThrowTest OK\n");
  return 0;
}
