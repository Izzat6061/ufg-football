// UFG_MODIFIED_NOTICE: Actual model bind/production render-palette regression, 2026-10-18.
#include "onthepitch/donorformat.hpp"
#include "onthepitch/mobilegoalcelebration.hpp"
#include "systems/graphics/skinrotation.hpp"
#include "base/log.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <map>
#include <set>
#include <cstring>
#include <iostream>
#include <iomanip>
using namespace blunted;
using namespace ufg;
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& s) {
  std::cerr << s;
  std::abort();
}
}
static void check(bool v, const std::string& m) {
  if (!v) {
    std::cerr << "FAIL " << m << '\n';
    std::exit(1);
  }
}
static constexpr float bind[13][3] = {
    {0, 0, .96},        {0, 0, 1.11},       {0, -.03, 1.61},   {.16, -.01, 1.59}, {.15, -.01, 1.26},
    {-.16, -.01, 1.59}, {-.15, -.01, 1.26}, {.087, 0, .95},    {.087, 0, .53},    {.087, -.04, .09},
    {-.087, 0, .95},    {-.087, 0, .53},    {-.087, -.04, .09}};
static const char* names[] = {"body",       "middle",         "neck",        "left_shoulder",
                              "left_elbow", "right_shoulder", "right_elbow", "left_thigh",
                              "left_knee",  "left_ankle",     "right_thigh", "right_knee",
                              "right_ankle"};
static const int goalOrder[] = {0, 1, 2, 3, 5, 4, 6, 7, 9, 11, 8, 10, 12};
struct Pose {
  std::array<Quaternion, 13> local;
  std::array<Vector3, 13> offsets;
  std::string label;
};
static Pose rest() {
  Pose p;
  for (int i = 0; i < 13; i++) {
    int parent = DonorVisualParents[i];
    p.offsets[i] =
        Vector3(bind[i][0], bind[i][1], bind[i][2]) -
        (parent < 0 ? Vector3(0) : Vector3(bind[parent][0], bind[parent][1], bind[parent][2]));
  }
  p.label = "bind";
  return p;
}
static std::string bytes(const std::filesystem::path& p) {
  std::ifstream f(p, std::ios::binary);
  check(bool(f), "read " + p.string());
  return std::string((std::istreambuf_iterator<char>(f)), {});
}
static void build(const Pose& p, const DonorAsset& asset, float scale,
                  std::array<SkinAffine, 13>& old, std::array<SkinAffine, 13>& now,
                  float& worstOld) {
  std::array<Quaternion, 13> rotations;
  std::array<Vector3, 13> positions;
  std::array<DonorJointPose, 13> joints{};
  for (int i = 0; i < 13; i++) {
    int parent = DonorVisualParents[i];
    rotations[i] = parent < 0 ? p.local[i] : rotations[parent] * p.local[i];
    positions[i] = parent < 0 ? p.offsets[i] : positions[parent] + rotations[parent] * p.offsets[i];
    SkinRotation r(rotations[i]);
    std::memcpy(joints[i].rotation, r.m, sizeof r.m);
    std::memcpy(joints[i].position, positions[i].coords, 12);
    std::memcpy(joints[i].original, bind[i], 12);
    old[i] = MakeSkinAffine(r.m, bind[i], positions[i].coords, scale);
  }
  const auto originalJoints = joints;
  now = old;
  ApplyDonorUpperRig(asset.rig, joints.data(), now.data(), scale);
  check(std::memcmp(joints.data(), originalJoints.data(), sizeof joints) == 0,
        "render conversion never mutates native pose");
  check(std::memcmp(now[0].m, old[0].m, sizeof(SkinAffine)) == 0, "root palette unchanged");
  for (int i = 7; i < 13; i++)
    check(std::memcmp(now[i].m, old[i].m, sizeof(SkinAffine)) == 0,
          "leg/foot palette bit-identical");
  // Independent quaternion FK of the model rig, including existing animated
  // shoulder translation. The production helper uses float matrices instead.
  std::array<Vector3, 7> expected;
  expected[0] = positions[0];
  for (int i = 1; i < 7; i++) {
    int parent = DonorVisualParents[i];
    Vector3 newOffset(asset.rig.bind[i][0] - asset.rig.bind[parent][0],
                      asset.rig.bind[i][1] - asset.rig.bind[parent][1],
                      asset.rig.bind[i][2] - asset.rig.bind[parent][2]);
    expected[i] =
        expected[parent] +
        rotations[parent] * (newOffset + p.offsets[i] -
                             (Vector3(bind[i][0], bind[i][1], bind[i][2]) -
                              Vector3(bind[parent][0], bind[parent][1], bind[parent][2])));
    Vector3 pivot(asset.rig.bind[i][0] * scale, asset.rig.bind[i][1] * scale,
                  asset.rig.bind[i][2] * scale),
        fresh, prior;
    for (int row = 0; row < 3; row++) {
      fresh.coords[row] = now[i].m[row * 4 + 3];
      prior.coords[row] = old[i].m[row * 4 + 3];
      for (int col = 0; col < 3; col++) {
        fresh.coords[row] += now[i].m[row * 4 + col] * pivot.coords[col];
        prior.coords[row] += old[i].m[row * 4 + col] * pivot.coords[col];
      }
    }
    check((fresh - expected[i] * scale).GetLength() < .00001f,
          "model pivot agrees with independent FK: " + p.label);
    worstOld = std::max(worstOld, (prior - fresh).GetLength());
  }
}
static std::vector<Pose> movement(const std::filesystem::path& assets) {
  std::vector<Pose> result;
  for (const auto* group : {"idle", "walk", "dribble", "sprint"}) {
    auto dir = assets / "media/animations/movement" / group;
    std::vector<std::filesystem::path> paths;
    for (const auto& f : std::filesystem::directory_iterator(dir))
      if (f.path().extension() == ".anim")
        paths.push_back(f.path());
    std::sort(paths.begin(), paths.end());
    check(!paths.empty(), "real native movement clips");
    for (size_t clip = 0; clip < std::min<size_t>(3, paths.size()); clip++) {
      std::map<std::string, std::map<int, Quaternion>> tracks;
      std::ifstream file(paths[clip]);
      std::string line;
      while (std::getline(file, line)) {
        std::stringstream in(line);
        std::vector<std::string> fields;
        std::string v;
        while (std::getline(in, v, ','))
          fields.push_back(v);
        if (fields.empty() ||
            std::find(std::begin(names), std::end(names), fields[0]) == std::end(names))
          continue;
        for (size_t i = 1; i + 4 < fields.size(); i += 5)
          tracks[fields[0]][std::stoi(fields[i])] =
              Quaternion(std::stof(fields[i + 1]), std::stof(fields[i + 2]),
                         std::stof(fields[i + 3]), std::stof(fields[i + 4]));
      }
      std::set<int> keys;
      for (const auto& t : tracks)
        for (const auto& k : t.second)
          keys.insert(k.first);
      for (int key : keys) {
        auto p = rest();
        p.label =
            std::string(group) + "/" + paths[clip].filename().string() + "/" + std::to_string(key);
        for (int i = 0; i < 13; i++) {
          auto& track = tracks[names[i]];
          if (track.empty())
            continue;
          auto hi = track.lower_bound(key);
          if (hi == track.end())
            p.local[i] = track.rbegin()->second;
          else if (hi == track.begin() || hi->first == key)
            p.local[i] = hi->second;
          else {
            auto lo = std::prev(hi);
            auto q = lo->second;
            q.MakeSameNeighborhood(hi->second);
            p.local[i] =
                q.GetSlerped(float(key - lo->first) / float(hi->first - lo->first), hi->second)
                    .GetNormalized();
          }
        }
        result.push_back(p);
      }
    }
  }
  return result;
}
static void output(std::ostream& f, const SkinAffine* p) {
  f << '[';
  for (int i = 0; i < 13; i++)
    for (int col = 0; col < 4; col++)
      for (int row = 0; row < 3; row++)
        f << (i || col || row ? "," : "") << p[i].m[row * 4 + col];
  f << ']';
}
int main(int argc, char** argv) {
  check(argc == 3, "assets and output folder required");
  const std::filesystem::path assets = argv[1], out = argv[2];
  std::filesystem::create_directories(out);
  auto poses = movement(assets);
  std::vector<Pose> renders{rest()};
  for (const auto* group : {"idle", "walk", "sprint"}) {
    auto p = std::find_if(poses.begin(), poses.end(),
                          [&](const Pose& p) { return p.label.rfind(group, 0) == 0; });
    check(p != poses.end(), "render movement");
    renders.push_back(*p);
  }
  std::vector<GoalActor> actors{{17, 0, false, Vector3(42, 14, 0), 1.85f}};
  auto scene = BuildGoalScene(1000, 0, 17, -1, actors, 55, 36);
  for (unsigned long t = GoalClipStart; t <= GoalClipFinish; t += 10) {
    auto source = SampleGoalPose(scene, 0, t);
    auto p = rest();
    p.label = "goal/" + std::to_string(t - GoalClipStart);
    for (int i = 0; i < 13; i++) {
      p.local[i] = source.orientations[goalOrder[i]];
      p.offsets[i] = source.jointOffsets[goalOrder[i]];
      if (i == 0)
        p.offsets[i] = Vector3(0, 0, source.pelvis);
    }
    poses.push_back(p);
    if (t == GoalClipStart + 3000 || t == GoalClipStart + 6000)
      renders.push_back(p);
  }
  std::ofstream rendered(out / "palette_frames.json");
  rendered << std::setprecision(9) << '[';
  bool first = true;
  size_t modelCount = 0, samples = 0;
  float worstOld = 0;
  for (const auto& f : std::filesystem::directory_iterator(assets / "media/objects/players/donor"))
    if (f.path().extension() == ".ufgp") {
      auto raw = bytes(f.path());
      auto asset = ParseDonorAsset(raw);
      check(asset.rig.present, "all 20 models have matching pivots");
      modelCount++;
      auto oldraw = raw.substr(0, raw.size() - 156);
      oldraw[6] = '1';
      check(!ParseDonorAsset(oldraw).rig.present, "legacy schema fallback");
      bool invalid = false;
      try {
        ParseDonorAsset(raw.substr(0, raw.size() - 1));
      } catch (...) {
        invalid = true;
      }
      check(invalid, "truncated rig rejected");
      for (const auto& p : poses)
        for (float scale : {.90f, 1.f, 1.10f}) {
          std::array<SkinAffine, 13> a, b;
          build(p, asset, scale, a, b, worstOld);
          samples++;
        }
      std::array<SkinAffine, 13> a, b;
      build(rest(), asset, 1, a, b, worstOld);
      for (const auto& part : asset.parts)
        for (const auto& v : part.vertices)
          for (int i = 0; i < 7; i++)
            for (int row = 0; row < 3; row++) {
              float before = a[i].m[row * 4 + 3], after = b[i].m[row * 4 + 3];
              for (int col = 0; col < 3; col++) {
                before += a[i].m[row * 4 + col] * v.data[col];
                after += b[i].m[row * 4 + col] * v.data[col];
              }
              check(std::fabs(before - after) < .000001f, "neutral source mesh/face remains exact");
            }
      const auto model = f.path().stem().string();
      const int style = GoalStyleForModel(model);
      auto renderPoses = renders;
      if (style) {
        std::vector<GoalActor> cast{{17, 0, false, Vector3(42, 14, 0), 1.85f, style}};
        auto personal = BuildGoalScene(1000, 0, 17, -1, cast, 55, 36);
        for (unsigned long time = GoalStyleStart(style);
             time < GoalStyleStart(style) + GoalStyleDuration(style); time += 10) {
          auto source = SampleGoalPose(personal, 0, time);
          auto p = rest();
          p.label = "personal/" + std::to_string(time - GoalStyleStart(style));
          for (int i = 0; i < 13; i++) {
            p.local[i] = source.orientations[goalOrder[i]];
            p.offsets[i] = source.jointOffsets[goalOrder[i]];
            if (i == 0)
              p.offsets[i] = Vector3(0, 0, source.pelvis);
          }
          std::array<SkinAffine, 13> a, b;
          for (float scale : {.9f, 1.f, 1.1f}) {
            build(p, asset, scale, a, b, worstOld);
            samples++;
          }
          if (time == GoalStyleStart(style) + 500 || time == GoalStyleStart(style) + 1000 ||
              time == GoalStyleStart(style) + 1500)
            renderPoses.push_back(p);
        }
      }
      if (f.path().stem() == "hammaga" || f.path().stem() == "ronaldo" ||
          f.path().stem() == "izzat" || style)
        for (const auto& p : renderPoses) {
          build(p, asset, 1, a, b, worstOld);
          rendered << (first ? "" : ",") << "{\"model\":\"" << f.path().stem().string()
                   << "\",\"pose\":\"" << p.label << "\",\"old\":";
          output(rendered, a.data());
          rendered << ",\"corrected\":";
          output(rendered, b.data());
          rendered << '}';
          first = false;
        }
    }
  rendered << ']';
  // 2027.21: every shipped model (20 until 2027.16 added football_player, man_player, Neymar).
  size_t shipped = 0;
  for (const auto& f : std::filesystem::directory_iterator(assets / "media/objects/players/donor"))
    shipped += f.path().extension() == ".ufgp";
  check(modelCount == shipped && shipped >= 20 && worstOld > .04,
        "all models exercised and previous deformation reproduced");
  std::cout
      << "PASS " << modelCount << " actual donor models / " << samples
      << " production-palette samples using idle/walk/dribble/sprint and full imported goal clip at three heights; independent quaternion FK agrees <0.01mm; native pose, root and six leg/foot palettes bit-identical; neutral mesh/face unchanged; old v1 fallback and truncated v2 rejection. Maximum previous upper-body displacement "
      << worstOld << "m.\n";
}
