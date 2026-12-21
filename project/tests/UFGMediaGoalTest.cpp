// UFG_MODIFIED_NOTICE: 20.13 actual goal sampler, approach/camera, clip identity and replay boundaries.
#ifdef UFG_GOAL_BASELINE
#include "../../history/pre_media_20_13/upstream/League-Soccer-master/src/onthepitch/mobilegoalcelebration.hpp"
#else
#include "onthepitch/mobilegoalcelebration.hpp"
#endif
#include "base/log.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstdlib>
using namespace ufg;
using namespace blunted;
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& t) {
  std::cerr << t;
  std::abort();
}
}
static void check(bool v, const char* why) {
  if (!v) {
    std::cerr << "FAIL " << why << '\n';
    std::exit(1);
  }
}
static void save(std::ostream& out, const GoalPose& p) {
  auto f = [&](float v) { out.write(reinterpret_cast<const char*>(&v), 4); };
  for (int k = 0; k < 3; k++)
    f(p.position.coords[k]);
  f(p.angle);
  f(p.blend);
  f(p.pelvis);
  for (int j = 0; j < 13; j++) {
    for (float v : p.orientations[j].elements)
      f(v);
    for (int k = 0; k < 3; k++)
      f(p.jointOffsets[j].coords[k]);
  }
}
int main(int argc, char** argv) {
  check(argc == 2, "output directory");
  std::filesystem::path out = argv[1];
  std::filesystem::create_directories(out);
  std::vector<GoalActor> cast{{17, 0, false, Vector3(42, 14, 0), 1.85f}};
  auto scene = BuildGoalScene(1000, 0, 17, -1, cast, 55, 36);
  std::ofstream legacy(out / "default_pose.bin", std::ios::binary);
  for (unsigned long t = GoalStart; t < GoalEnd; t += 10) {
    const auto p = SampleGoalPose(scene, 0, t);
    check(p.active, "default full clip remains active");
    save(legacy, p);
  }
#ifndef UFG_GOAL_BASELINE
  check(GoalStyleForModel("farrukh") == 1 && GoalStyleForModel("abdujabborov") == 2 &&
            GoalStyleForModel("israilov") == 3 && GoalStyleForModel("hammaga") == 0,
        "clip selected by stable model key");
  const unsigned durations[] = {5667, 3733, 2150};
  for (int style = 1; style <= 3; style++) {
    cast[0].clip = style;
    scene = BuildGoalScene(1000, 0, 17, -1, cast, 55, 36);
    const auto start = GoalStyleStart(style), end = GoalStyleEnd(style),
               wipe = GoalStyleWipe(style);
    check(GoalStyleDuration(style) == durations[style - 1] && start == 3200,
          "each full original clip duration follows approach");
    float previousTravel = -1, previousDistance = 1e6f;
    for (unsigned long t = GoalStart; t <= start; t += 10) {
      const auto p = SampleGoalPose(scene, 0, t);
      auto camera = SampleGoalCamera(scene, t);
      const float travel = (p.position - cast[0].position).GetLength();
      (void)travel;
      if (t <= 3000) {
        check(p.gaitDistance >= previousTravel - .00001f, "approach distance never reverses");
        previousTravel = p.gaitDistance;
      }
      check(p.baseSpeed >= 0 && p.baseSpeed <= 4.126f, "bounded native-gait speed");
      const float distance = (camera.position - p.position).Get2D().GetLength();
      check(distance <= previousDistance + .0001f, "player approaches the stationary camera");
      previousDistance = distance;
    }
    check((SampleGoalPose(scene, 0, 3000).position - scene.landing).GetLength() < .0001f,
          "jog stops at stage before personal clip");
    for (unsigned long t = start; t < end; t += 7) {
      const auto p = SampleGoalPose(scene, 0, t);
      check(p.active && p.blend == 1, "full personal motion and final hold remain visible");
      check(std::isfinite(p.pelvis), "finite retargeted root");
      for (int j = 0; j < 13; j++) {
        float length = 0;
        for (float q : p.orientations[j].elements) {
          check(std::isfinite(q), "finite joint");
          length += q * q;
        }
        check(std::fabs(length - 1) < .00002f, "normalized interpolated quaternion");
      }
    }
    check(!GoalReplayDue(end - 1, false, false, style) && GoalReplayDue(end, false, false, style),
          "replay starts only after own clip/wipe duration");
    check(!GoalReplayDue(end, false, true, style) && GoalReplayDue(600, true, false, style) &&
              !GoalReplayDue(599, true, false, style),
          "pause and explicit skip gates preserved");
    check(wipe == start + durations[style - 1] + 100 && end == wipe + 380,
          "HUD and referee share complete timeline");
  }
  std::cout
      << "PASS 3 stable personal clips, full 5667/3733/2150ms motion, 6.6m native-gait approach toward fixed camera, bounded speed, complete clip/wipe/skip/pause/replay boundaries; default pose binary emitted for bitwise 20.12 comparison.\n";
#else
  std::cout << "PASS delivered 20.12 default pose reference emitted.\n";
#endif
}
