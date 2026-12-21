// UFG_MODIFIED_NOTICE: 20.14 complete source rig only in render-time goal presentation.
#include "onthepitch/player/humanoid/humanoidbase.hpp"
#include "onthepitch/player/playerbase.hpp"
#include "onthepitch/fullgoalformat.hpp"
#include "data/donorcatalog.hpp"
#include "main.hpp"
#include "mobile_metrics.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"
#include <android/log.h>
#include <map>
#include <memory>
#include <atomic>
namespace ufg {
struct FullGoalVisual {
  std::shared_ptr<const FullGoalAsset> source;
  boost::intrusive_ptr<blunted::Geometry> geometry;
  std::vector<std::vector<std::array<float, 6>>> unique;
  std::array<float, 624> pose{};
  bool active = false;
  std::string model;
  unsigned frames = 0;
  unsigned long long totalNs = 0, maxNs = 0;
};
static std::map<std::string, std::weak_ptr<const FullGoalAsset>> cache;
static std::shared_ptr<const FullGoalAsset> FullAsset(const std::string& model) {
  auto found = cache[model].lock();
  if (found)
    return found;
  const std::string path = "media/reveal/" + model + ".ufgf";
  SDL_RWops* file = SDL_RWFromFile(path.c_str(), "rb");
  if (!file)
    throw std::runtime_error("Missing full goal " + path);
  Sint64 size = SDL_RWsize(file);
  if (size < 40 || size > 12 * 1024 * 1024) {
    SDL_RWclose(file);
    throw std::runtime_error("Full goal file bounds");
  }
  std::string raw(size, '\0');
  const size_t read = SDL_RWread(file, &raw[0], 1, size);
  SDL_RWclose(file);
  if (read != size_t(size))
    throw std::runtime_error("Full goal read");
  auto asset = std::make_shared<FullGoalAsset>(ParseFullGoal(raw));
  cache[model] = asset;
  return asset;
}
}
void HumanoidBase::PrepareFullGoalVisual(boost::intrusive_ptr<Resource<Surface>> kit) {
  if (fullGoalVisual || !donorBody)
    return;
  const auto* card = ufg::FindDonorCard(player->GetPlayerData()->GetDatabaseID());
  if (!card || ufg::GoalStyleForModel(card->model) == 0)
    return;
  try {
    auto v = std::make_shared<ufg::FullGoalVisual>();
    v->source = ufg::FullAsset(card->model);
    v->model = card->model;
    static std::atomic<unsigned long> serial{0};
    bool exists = false;
    auto data = ResourceManagerPool::GetInstance()
                    .GetManager<GeometryData>(e_ResourceType_GeometryData)
                    ->Fetch("ufg_full_goal_" + std::to_string(player->GetID()) + "_" +
                                std::to_string(++serial),
                            false, exists, true);
    if (exists)
      throw std::runtime_error("Duplicate full goal instance");
    data->GetResource()->SetDynamic(true);
    v->unique.resize(v->source->parts.size());
    for (size_t s = 0; s < v->source->parts.size(); s++) {
      const auto& part = v->source->parts[s];
      const size_t count = part.indices.size() + 6, stride = count * 3;
      float* mesh = new float[stride * 5]{};
      v->unique[s].resize(part.vertices.size());
      for (size_t i = 0; i < part.indices.size(); i++) {
        const auto& p = part.vertices[part.indices[i]];
        for (int r = 0; r < 3; r++) {
          mesh[i * 3 + r] = p[r];
          mesh[stride + i * 3 + r] = p[3 + r];
        }
        mesh[stride * 2 + i * 3] = p[6];
        mesh[stride * 2 + i * 3 + 1] = p[7];
        mesh[stride * 3 + i * 3] = 1;
        mesh[stride * 4 + i * 3 + 1] = 1;
      }
      // Two zero-area triangles bound the full clip, including raised hands. They
      // contribute no pixels; the legacy GeometryData AABB cache stays conservative.
      for (int b = 0; b < 6; b++) {
        size_t i = part.indices.size() + b;
        mesh[i * 3] = b < 3 ? -3.2f : 3.2f;
        mesh[i * 3 + 1] = b < 3 ? -3.2f : 3.2f;
        mesh[i * 3 + 2] = b < 3 ? -1.f : 4.f;
        mesh[stride + i * 3 + 2] = 1;
      }
      Material material{};
      material.diffuseTexture = part.club ? kit
                                          : ResourceManagerPool::GetInstance()
                                                .GetManager<Surface>(e_ResourceType_Surface)
                                                ->Fetch(part.texture, true, true);
      material.shininess = .10f;
      material.specular_amount = .003f;
      material.self_illumination = Vector3(0);
      data->GetResource()->AddTriangleMesh(material, mesh, int(stride * 5), {});
    }
    v->geometry = boost::static_pointer_cast<Geometry>(
        ObjectFactory::GetInstance().CreateObject("full_goal52", e_ObjectType_Geometry));
    GetScene3D()->CreateSystemObjects(v->geometry);
    v->geometry->SetLocalMode(e_LocalMode_Relative);
    v->geometry->SetGeometryData(data);
    v->geometry->Disable();
    fullbodyNode->AddObject(v->geometry);
    v->geometry->OnUpdateGeometryData();
    fullGoalVisual = v;
    __android_log_print(ANDROID_LOG_INFO, "UFGFullGoal", "prepared model=%s bones=52 fingers=30",
                        v->model.c_str());
  } catch (const std::exception& e) {
    __android_log_print(ANDROID_LOG_ERROR, "UFGFullGoal", "prepare failed: %s", e.what());
  }
}
void HumanoidBase::RestoreFullGoalVisual() {
  if (fullGoalVisual && fullGoalVisual->active) {
    fullGoalVisual->geometry->Disable();
    boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))->Enable();
    fullGoalVisual->active = false;
  }
}
void HumanoidBase::SetFullGoalKit(boost::intrusive_ptr<Resource<Surface>> kit) {
  if (!fullGoalVisual || !kit)
    return;
  auto data = fullGoalVisual->geometry->GetGeometryData();
  {
    std::lock_guard<std::mutex> lock(data->resourceMutex);
    auto& parts = data->GetResource()->GetTriangleMeshesRef();
    for (size_t i = 0; i < parts.size(); i++)
      if (fullGoalVisual->source->parts[i].club)
        parts[i].material.diffuseTexture = kit;
  }
  fullGoalVisual->geometry->OnUpdateGeometryData();
}
void HumanoidBase::PutFullGoalVisual(const ufg::GoalScene& scene, int actor, unsigned long ms) {
  if (!fullGoalVisual || actor != 0)
    return;
  // 2027.17: a personal rig only plays its own clip (e.g. not when this player stands in for
  // an own-goal scorer with a generic celebration).
  if (ufg::GoalStyleForModel(fullGoalVisual->model) != scene.actors[0].clip)
    return;
  const auto native = ufg::SampleGoalPose(scene, actor, ms);
  if (!native.active)
    return;
  auto& v = *fullGoalVisual;
  const auto start = ufg::GoalStyleStart(scene.actors[0].clip);
  const float elapsed = float(ms) - float(start);
  // Native motion and replay bones have already been captured. This separate,
  // disabled-during-play geometry is the only state changed below.
  const auto measured = ufg::metrics::Enabled() ? ufg::metrics::Clock() : 0;
  v.source->Palette(elapsed, native.gaitDistance, native.baseSpeed, v.pose);
  fullbodyNode->SetPosition(ms < start ? native.position : scene.landing);
  auto data = v.geometry->GetGeometryData();
  data->resourceMutex.lock();
  auto& parts = data->GetResource()->GetTriangleMeshesRef();
  const float headingCos = std::cos(native.angle), headingSin = std::sin(native.angle);
  for (size_t p = 0; p < parts.size(); p++) {
    const auto& part = v.source->parts[p];
    auto& unique = v.unique[p];
    const size_t stride = (part.indices.size() + 6) * 3;
    float* out = parts[p].vertices;
    for (size_t i = 0; i < part.vertices.size(); i++)
      ufg::SkinFullGoalHeading(part.vertices[i], v.pose, headingCos, headingSin, zMultiplier,
                               unique[i].data(), unique[i].data() + 3);
    for (size_t i = 0; i < part.indices.size(); i++) {
      const auto& point = unique[part.indices[i]];
      std::memcpy(out + i * 3, point.data(), 12);
      std::memcpy(out + stride + i * 3, point.data() + 3, 12);
    }
  }
  data->resourceMutex.unlock();
  v.geometry->OnUpdateGeometryData(false);
  v.geometry->Enable();
  boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))->Disable();
  v.active = true;
  if (measured) {
    const auto ns = ufg::metrics::Clock() - measured;
    v.totalNs += ns;
    v.maxNs = std::max(v.maxNs, ns);
    if (v.frames > 0 && v.frames % 120 == 0)
      __android_log_print(ANDROID_LOG_INFO, "UFGFullGoal",
                          "model=%s cpuAvgMs=%.3f cpuMaxMs=%.3f frames=%u", v.model.c_str(),
                          double(v.totalNs) / double(v.frames + 1) / 1e6, double(v.maxNs) / 1e6,
                          v.frames + 1);
  }
  if (v.frames++ == 0)
    __android_log_print(ANDROID_LOG_INFO, "UFGFullGoal",
                        "render model=%s bones=52 full source clip=%u ms", v.model.c_str(),
                        v.source->duration);
}
