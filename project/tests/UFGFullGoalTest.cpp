// UFG_MODIFIED_NOTICE: 20.14 exercise the actual native 52-bone sampler/skinner.
#include "onthepitch/fullgoalformat.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>
int main(int argc, char** argv) {
  if (argc != 3)
    return 2;
  std::ofstream out(argv[2]);
  out << std::setprecision(9);
  size_t samples = 0;
  for (const auto* model : {"farrukh", "abdujabborov", "israilov"}) {
    std::ifstream file(std::string(argv[1]) + "/media/reveal/" + model + ".ufgf", std::ios::binary);
    std::string raw((std::istreambuf_iterator<char>(file)), {});
    auto asset = ufg::ParseFullGoal(raw);
    std::array<float, 624> pose;
    for (float time : {-2000.f, -500.f, -100.f, 0.f, 350.f, 1200.f, float(asset.duration)}) {
      const float distance = 3.7f, speed = 2.8f, heading = .71f, height = .987f;
      asset.Palette(time, distance, speed, pose);
      for (size_t p = 0; p < asset.parts.size(); p++)
        for (size_t i = 0; i < asset.parts[p].vertices.size();
             i += std::max<size_t>(1, asset.parts[p].vertices.size() / 80)) {
          float xyz[3], normal[3];
          ufg::SkinFullGoal(asset.parts[p].vertices[i], pose, heading, height, xyz, normal);
          float length = 0;
          for (int k = 0; k < 3; k++) {
            if (!std::isfinite(xyz[k]) || !std::isfinite(normal[k]))
              return 3;
            length += normal[k] * normal[k];
          }
          if (std::fabs(length - 1) > .001)
            return 4;
          out << model << ',' << time << ',' << p << ',' << i << ',' << distance << ',' << speed
              << ',' << heading << ',' << height;
          for (float x : xyz)
            out << ',' << x;
          for (float x : normal)
            out << ',' << x;
          out << '\n';
          samples++;
        }
    }
    bool rejected = false;
    try {
      ufg::ParseFullGoal(raw.substr(0, raw.size() - 1));
    } catch (...) {
      rejected = true;
    }
    if (!rejected)
      return 5;
    raw[12] = 13;
    rejected = false;
    try {
      ufg::ParseFullGoal(raw);
    } catch (...) {
      rejected = true;
    }
    if (!rejected)
      return 6;
  }
  std::cout
      << "PASS actual native 52-bone sampler/skinner: " << samples
      << " body/hand/foot samples, normalized normals, complete clip bounds, malformed/truncated data rejection; exported for independent NumPy comparison.\n";
}
