// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#undef NDEBUG
#include <cassert>
#include <map>
#include <memory>
#include <vector>
#include <cstdio>
#include "base/math/vector3.hpp"
#include "base/log.hpp"
using namespace blunted;
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string&) {
  std::abort();
}
}
enum { e_SpatialDataType_Both };
struct Node {
  Vector3 position = Vector3(0);
  Quaternion rotation = Quaternion(0, 0, 0, 1);
  int updates = 0;
  void SetPosition(Vector3 v, bool) { position = v; }
  void SetRotation(Quaternion q, bool) { rotation = q; }
  Vector3 GetPosition() { return position; }
  Quaternion GetRotation() { return rotation; }
  void RecursiveUpdateSpatialData(int) { updates++; }
};
template <class T>
struct Smoother {
  std::vector<std::pair<unsigned long, T>> values;
  int writes = 0, clears = 0;
  void Clear() {
    values.clear();
    clears++;
  }
  void SetValue(T value, unsigned long time) {
    values.emplace_back(time, value);
    writes++;
  }
  T GetValue(unsigned long now) {
    if (values.empty())
      return T();
    if (values.size() == 1)
      return values[0].second;
    auto a = values[values.size() - 2], b = values.back();
    float mix = std::clamp((float(now) - float(a.first)) / float(std::max(1ul, b.first - a.first)),
                           0.f, 1.f);
    return a.second * (1 - mix) + b.second * mix;
  }
};
struct TemporalNode {
  std::shared_ptr<Node> actualNode;
  Vector3 cachedPosition = Vector3(0);
  Quaternion cachedOrientation = Quaternion(0, 0, 0, 1);
  Smoother<Vector3> position;
  Smoother<Quaternion> orientation;
};
struct Clip {
  int applies = 0;
  template <class... Args>
  void Apply(std::map<std::string, std::shared_ptr<Node>>& map, int frame, Args...) {
    applies++;
    for (auto& n : map)
      n.second->position = Vector3(frame * .1f, 0, 0);
  }
};
struct Buffer {
  Clip* anim;
  unsigned long snapshotTime_ms = 0;
  int frameNum = 0;
  bool smooth = true, noPos = true;
  float smoothFactor = .5f, orientation = 0;
  Vector3 position = Vector3(0);
  int offsets = 0;
};
struct Match {
  unsigned long time = 0;
  unsigned long GetPreviousPutTime_ms() { return time; }
};
struct HumanoidBase {
  Buffer fetchedbuf_animApplyBuffer;
  unsigned long fetchedbuf_previousSnapshotTime_ms = 0;
  bool hasRenderSnapshot = false;
  std::vector<TemporalNode> buf_TemporalHumanoidNodes;
  std::shared_ptr<Node> humanoidNode;
  std::map<std::string, std::shared_ptr<Node>> nodeMap;
  int movementHistory = 0, fullUpdates = 0;
  Match* match;
  void UpdateFullbodyNodes() { fullUpdates++; }
  void Put();
};
