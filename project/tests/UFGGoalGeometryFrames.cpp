// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "onthepitch/mobilegoalcelebration.hpp"
#include "base/log.hpp"
#include <cstdio>
using namespace ufg;
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string&) {
  std::abort();
}
}
int main() {
  std::printf("[");
  bool first = true;
  for (int side : {-1, 1})
    for (float x : {-54.f, 0.f, 54.f})
      for (float y : {-35.f, 0.f, 35.f}) {
        std::vector<GoalActor> cast;
        for (int i = 0; i < 10; i++)
          cast.push_back({i, 0, false, Vector3(x - i * .5f, y - i * .3f, 0), 1.85f});
        cast.push_back({10, 0, true, Vector3(side * 51, 0, 0), 1.85f});
        for (int i = 0; i < 10; i++)
          cast.push_back(
              {11 + i, 1, false, Vector3(-side * (52.f - i * .5f), i * 1.3f - 6, 0), 1.85f});
        cast.push_back({21, 1, true, Vector3(-side * 51, 0, 0), 1.85f});
        auto scene = BuildGoalScene(42, 0, 0, side, cast, 55, 36);
        for (float aspect : {4.f / 3.f, 16.f / 9.f, 20.f / 9.f})
          for (int t : {600, 1000, 2400, 2900, 3370, 3800, 4900, 6500, 7300}) {
            auto c = SampleGoalCamera(scene, t, aspect);
            std::printf("%s{\"position\":[%f,%f,%f],\"targets\":[", first ? "" : ",",
                        c.position.coords[0], c.position.coords[1], c.position.coords[2]);
            first = false;
            int begin = 0, end = 0;
            bool firstTarget = true;
            for (int actor = begin; actor <= end; actor++) {
              auto p = SampleGoalPose(scene, actor, t);
              for (float z : {.05f, .85f, 1.85f}) {
                std::printf("%s[%f,%f,%f]", firstTarget ? "" : ",", p.position.coords[0],
                            p.position.coords[1], p.position.coords[2] + z);
                firstTarget = false;
              }
            }
            std::printf("]}");
          }
      }
  std::puts("]");
}
