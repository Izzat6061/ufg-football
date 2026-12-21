// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <memory>
#include <map>
#include <string>
#include "onthepitch/mobilegoalcelebration.hpp"
#include "base/log.hpp"
using namespace blunted;
using namespace ufg;
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& m) {
  std::fprintf(stderr, "%s\n", m.c_str());
  std::abort();
}
}
constexpr int e_SpatialDataType_Both = 0;
struct Node {
  std::string name;
  std::shared_ptr<Node> parent;
  Vector3 position = Vector3(0), restPosition = Vector3(0);
  Quaternion rotation;
  Vector3 GetPosition() const { return position; }
  Quaternion GetRotation() const { return rotation; }
  void SetPosition(Vector3 v, bool) { position = v; }
  void SetRotation(Quaternion q, bool) { rotation = q; }
  Vector3 GetDerivedPosition() const {
    return parent ? parent->GetDerivedPosition() + parent->GetDerivedRotation() * position
                  : position;
  }
  Quaternion GetDerivedRotation() const {
    return parent ? parent->GetDerivedRotation() * rotation : rotation;
  }
  void RecursiveUpdateSpatialData(int) {}
};
using Nodes = std::map<const std::string, std::shared_ptr<Node>>;
struct KeyFrame {
  Quaternion orientation;
  Vector3 position = Vector3(0);
};
struct WeighedKey {
  KeyFrame keyFrame;
  int frame = 0;
  float influence = 0;
};
struct Animation {
  std::map<std::string, std::map<int, KeyFrame>> channels;
  float speed = 0;
  int frames = 25, applies = 0;
  unsigned lastPhase = 0;
  std::string type = "movement";
  Animation() = default;
  Animation(const std::string& file, float velocity) : speed(velocity) {
    std::ifstream input(file);
    assert(input);
    std::string line;
    while (std::getline(input, line)) {
      std::stringstream stream(line);
      std::string word;
      std::vector<std::string> fields;
      while (std::getline(stream, word, ','))
        fields.push_back(word);
      if (fields.size() < 3)
        continue;
      const auto name = fields[0];
      int stride = name == "player" ? 4 : 5;
      for (std::size_t i = 1; i + stride <= fields.size(); i += stride) {
        int frame = std::stoi(fields[i]);
        KeyFrame k;
        if (name == "player")
          k.position =
              Vector3(std::stof(fields[i + 1]), std::stof(fields[i + 2]), std::stof(fields[i + 3]));
        else
          k.orientation = Quaternion(std::stof(fields[i + 1]), std::stof(fields[i + 2]),
                                     std::stof(fields[i + 3]), std::stof(fields[i + 4]));
        channels[name][frame] = k;
        frames = std::max(frames, frame + 1);
      }
    }
  }
  int GetFrameCount() const { return frames; }
  int GetEffectiveFrameCount() const { return frames - 1; }
  const std::string& GetAnimType() const { return type; }
  const std::string& GetVariable(const char*) const {
    static const std::string empty;
    return empty;
  }
  float GetIncomingVelocity() const { return speed; }
  float GetOutgoingVelocity() const { return speed; }
  float GetOutgoingAngle() const { return 0; }
  float GetIncomingBodyAngle() const { return 0; }
  float GetOutgoingBodyAngle() const { return 0; }
  Vector3 GetTranslation() const {
    const auto& c = channels.at("player");
    return c.rbegin()->second.position - c.begin()->second.position;
  }
  void GetInterpolatedValues(const std::map<int, KeyFrame>& animation, int frame,
                             Quaternion& orientation, Vector3& position, bool getOrientation = true,
                             bool getPosition = true) const;
  void Apply(const Nodes& nodes, int frame, int offset, bool smooth, float, Vector3 base,
             float angle, std::map<std::string, int>&, void*, int, bool noPos, bool) {
    assert(!smooth && noPos);
    applies++;
    lastPhase = unsigned(frame * 10 + offset);
    for (const auto& entry : channels) {
      auto n = nodes.find(entry.first);
      if (n == nodes.end())
        continue;
      Quaternion a, b;
      Vector3 pa, pb;
      GetInterpolatedValues(entry.second, frame, a, pa);
      GetInterpolatedValues(entry.second, frame + 1, b, pb);
      a.MakeSameNeighborhood(b);
      const float bias = std::clamp(offset / 10.f, 0.f, 1.f);
      auto q = a.GetLerped(bias, b).GetNormalized();
      auto p = pa * (1 - bias) + pb * bias;
      if (entry.first == "player")
        n->second->SetPosition(base + Vector3(0, 0, p.coords[2]), false);
      else {
        if (entry.first == "body") {
          Quaternion yaw;
          yaw.SetAngleAxis(angle, Vector3(0, 0, 1));
          q = yaw * q;
        }
        n->second->SetRotation(q, false);
      }
    }
  }
};
struct AnimCollection {
  std::vector<Animation*> clips;
  const std::vector<Animation*>& GetAnimations() { return clips; }
};
struct Player {
  int id = 0;
  int GetID() { return id; }
};
struct HumanoidBase {
  Player* player = nullptr;
  AnimCollection* anims = nullptr;
  Nodes nodeMap;
  std::shared_ptr<Node> humanoidNode;
  Animation *goalRenderIdle = nullptr, *goalRenderWalk = nullptr, *goalRenderRun = nullptr;
  std::map<std::string, int> emptyOffsets;
  int fullUpdates = 0, hidden = 0;
  void Hide() { hidden++; }
  void UpdateFullbodyNodes() { fullUpdates++; }
  void PutMobileGoalPresentation(const GoalScene& scene, int actor, unsigned long time_ms);
};
