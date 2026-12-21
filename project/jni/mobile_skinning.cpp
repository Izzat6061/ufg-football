// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "onthepitch/player/humanoid/humanoidbase.hpp"
#include "onthepitch/player/playerbase.hpp"
#include "onthepitch/player/player.hpp"
#include <algorithm>
#include <cmath>
#include "onthepitch/donorplayers.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include "base/geometry/trianglemeshutils.hpp"

void HumanoidBase::PrepareMobileSkin() {
  if (!mobileSkinCache.empty())
    return;
  mobileSkinCache.resize(weightedVerticesVec.size());
  for (size_t s = 0; s < weightedVerticesVec.size(); s++) {
    auto& cache = mobileSkinCache[s];
    cache.reserve(weightedVerticesVec[s].size());
    for (const auto& v : weightedVerticesVec[s]) {
      ufg::SkinInfluence i{};
      i.vertex = v.vertexID;
      i.count = static_cast<std::uint8_t>(v.bones.size());
      assert(i.count > 0 && i.count <= 3);
      for (int b = 0; b < i.count; b++) {
        i.id[b] = v.bones[b].jointID;
        i.weight[b] = v.bones[b].weight;
      }
      cache.push_back(i);
    }
  }
}
// 2027.30: the bone palette the body is drawn with, from the current joints (shared by the
// skinning below and RefreshVisibleHands).
const ufg::DonorVisualRig* HumanoidBase::BuildMobilePalette(std::array<ufg::SkinAffine, 32>& palette) {
  assert(joints.size() <= palette.size());
  std::array<ufg::DonorJointPose, 13> visualJoints;
  const auto* visualRig =
      donorBody && joints.size() == 13 ? ufg::DonorRigFor(player->GetPlayerData()) : nullptr;
  for (size_t i = 0; i < joints.size(); i++) {
    const SkinRotation r(joints[i].orientation);
    palette[i] =
        ufg::MakeSkinAffine(r.m, joints[i].origPos.coords, joints[i].position.coords, zMultiplier);
    if (visualRig) {
      auto& v = visualJoints[i];
      std::memcpy(v.rotation, r.m, sizeof(v.rotation));
      std::memcpy(v.original, joints[i].origPos.coords, sizeof(v.original));
      std::memcpy(v.position, joints[i].position.coords, sizeof(v.position));
    }
  }
  if (visualRig)
    ufg::ApplyDonorUpperRig(*visualRig, visualJoints.data(), palette.data(), zMultiplier);
  return visualRig;
}
// The drawn hands (mean of the palm/finger vertices) through `palette`, in world space.
void HumanoidBase::ComputeVisibleHands(const std::array<ufg::SkinAffine, 32>& palette) {
  for (int e = 0; e < 2; e++) {
    visibleHandValid[e] = false;
    if (handVertices[e].empty())
      continue;
    Vector3 sum(0);
    for (const auto& hv : handVertices[e]) {
      const auto& v = mobileSkinCache[hv.first][hv.second];
      const float* p = uniqueFullbodyMesh[hv.first].data + v.vertex * 3;
      for (int b = 0; b < v.count; b++) {
        const float w = v.count == 1 ? 1.f : v.weight[b];
        const auto& a = palette[v.id[b]].m;
        for (int row = 0; row < 3; row++)
          sum.coords[row] += w * (a[row * 4] * p[0] + a[row * 4 + 1] * p[1] + a[row * 4 + 2] * p[2] +
                                  a[row * 4 + 3]);
      }
    }
    // Mesh space (the palette already carries the height scale) -> world: the fullbody node.
    visibleHand[e] = sum / float(handVertices[e].size()) + fullbodyOffset;
    visibleHandValid[e] = true;
  }
}
// 2027.30: the card was placed from the hands of the previous drawn frame (the skin is updated
// after Match::Put), so while the referee raised his arm the card trailed below the hand. Put
// calls this right after the pose is set, so things held in the hand use this frame's hand.
bool HumanoidBase::RefreshVisibleHands() {
  if (!handVerticesReady || joints.empty() || mobileSkinCache.empty())
    return false;
  std::array<ufg::SkinAffine, 32> palette;
  BuildMobilePalette(palette);
  if (turfLift > .001f)
    for (size_t i = 0; i < joints.size(); i++)
      palette[i].m[11] += turfLift;
  ComputeVisibleHands(palette);
  return visibleHandValid[0] || visibleHandValid[1];
}
void HumanoidBase::UpdateMobileSkin() {
  auto geometry =
      boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))->GetGeometryData();
  geometry->resourceMutex.lock();
  auto& parts = geometry->GetResource()->GetTriangleMeshesRef();
  std::array<ufg::SkinAffine, 32> palette;
  const auto* visualRig = BuildMobilePalette(palette);
  // 2027.28: nothing but the boots goes into the turf. Keeper dives and get-ups (CMU and the
  // engine's own clips alike) put hands, knees or hips 3-8 cm below the turf on the bulkier
  // donor bodies. When the body is low (pelvis under 0.7 m) a sample of the skinned vertices,
  // feet excluded, gives the lowest point, and the whole drawn body is lifted by that much
  // (visual only - simulation, contacts and the ball are untouched); the lift fades out.
  {
    if (ankleJoints[0] == -2) {
      const char* names[2] = {"left_ankle", "right_ankle"};
      for (int e = 0; e < 2; e++) {
        ankleJoints[e] = -1;
        const auto found = nodeMap.find(names[e]);
        if (found != nodeMap.end())
          for (size_t j = 0; j < joints.size(); j++)
            if (joints[j].node == found->second)
              ankleJoints[e] = int(j);
      }
    }
    float target = 0.f;
    if (!joints.empty() && joints[0].position.coords[2] < .7f) {
      float lowest = 1e9f;
      for (size_t s = 0; s < mobileSkinCache.size(); s++) {
        const float* data = uniqueFullbodyMesh[s].data;
        for (size_t k = 0; k < mobileSkinCache[s].size(); k += 5) {
          const auto& v = mobileSkinCache[s][k];
          int strongest = 0;
          for (int b = 1; b < v.count; b++)
            if (v.weight[b] > v.weight[strongest])
              strongest = b;
          if (v.id[strongest] == ankleJoints[0] || v.id[strongest] == ankleJoints[1])
            continue;
          const float* p = data + v.vertex * 3;
          float z = 0.f;
          for (int b = 0; b < v.count; b++) {
            const auto& a = palette[v.id[b]].m;
            z += (v.count == 1 ? 1.f : v.weight[b]) * (a[8] * p[0] + a[9] * p[1] + a[10] * p[2] + a[11]);
          }
          lowest = std::min(lowest, z);
        }
      }
      if (lowest < 1e8f)
        target = std::clamp(.01f - lowest, 0.f, .15f);
    }
    turfLift = target > turfLift ? target : turfLift * .8f + target * .2f;
    if (turfLift > .001f)
      for (size_t i = 0; i < joints.size(); i++)
        palette[i].m[11] += turfLift;
  }
  // 2027.28: the drawn hands. Once: the far 15% of each forearm (vertices bound to an elbow,
  // farthest from it) - the palm and fingers. Every frame: those vertices through the final
  // palette, so the card in the referee's hand follows the arm the player actually sees.
  if (!handVerticesReady) {
    handVerticesReady = true;
    const char* names[2] = {"left_elbow", "right_elbow"};
    for (int e = 0; e < 2; e++) {
      const auto found = nodeMap.find(names[e]);
      int elbow = -1;
      if (found != nodeMap.end())
        for (size_t j = 0; j < joints.size(); j++)
          if (joints[j].node == found->second)
            elbow = int(j);
      if (elbow < 0)
        continue;
      std::vector<std::pair<float, std::pair<int, int>>> candidates;
      float farthest = 0.f;
      for (size_t s = 0; s < mobileSkinCache.size(); s++) {
        const float* data = uniqueFullbodyMesh[s].data;
        for (size_t k = 0; k < mobileSkinCache[s].size(); k++) {
          const auto& v = mobileSkinCache[s][k];
          int strongest = 0;
          for (int b = 1; b < v.count; b++)
            if (v.weight[b] > v.weight[strongest])
              strongest = b;
          if (v.id[strongest] != elbow || (v.count > 1 && v.weight[strongest] <= .8f))
            continue;
          const Vector3 at(data[v.vertex * 3] / zMultiplier, data[v.vertex * 3 + 1] / zMultiplier,
                           data[v.vertex * 3 + 2] / zMultiplier);
          // Donor models skin the arm about their own elbow (rig bind), others about the joint.
          const Vector3 pivot = visualRig ? Vector3(visualRig->bind[elbow][0], visualRig->bind[elbow][1],
                                                    visualRig->bind[elbow][2])
                                          : joints[elbow].origPos;
          const float d = (at - pivot).GetLength();
          if (d > .7f)
            continue;
          farthest = std::max(farthest, d);
          candidates.push_back({d, {int(s), int(k)}});
        }
      }
      for (const auto& c : candidates)
        if (farthest > .15f && c.first >= farthest * .85f)
          handVertices[e].push_back(c.second);
      if (std::getenv("UFG_CARD_DEBUG"))
        std::printf("[card-debug] %s elbow joint %d: %zu forearm vertices, farthest %.2f m, hand %zu\n",
                    names[e], elbow, candidates.size(), farthest, handVertices[e].size());
    }
  }
  ComputeVisibleHands(palette);
  // Donor parts have albedo-only materials. Reuse their unused tangent streams
  // for the existing (maximum three) joint IDs/weights, retaining all positions,
  // normals, UVs, triangles and texture pixels. No per-frame vertex upload.
  bool supported =
      donorBody && joints.size() == 13;  // Keep official normal-map tangent streams intact.
  for (const auto& part : parts)
    if (part.material.normalTexture)
      supported = false;
  if (supported) {
    const bool initialize = !mobileGpuPalette;
    if (initialize) {
      mobileGpuPalette = std::make_shared<ufg::MobileSkinPalette>();
      mobileGpuPalette->playerID = player->GetID();
      // 2027.6 keeper gloves: the hands hang off the elbow joints (the rig has no wrist).
      // Hand vertices are the far 40% of each forearm; their first weight carries
      // 2 * (1 + q) on top, q = 0..7 the position from the cuff to the fingertips.
      int elbows[2] = {-1, -1};
      Player* keeper = dynamic_cast<Player*>(player);
      if (keeper && keeper->GetFormationEntry().role == e_PlayerRole_GK) {
        const char* names[2] = {"left_elbow", "right_elbow"};
        for (int e = 0; e < 2; e++) {
          const auto found = nodeMap.find(names[e]);
          if (found != nodeMap.end())
            for (size_t j = 0; j < joints.size(); j++)
              if (joints[j].node == found->second)
                elbows[e] = int(j);
        }
      }
      float reach[2] = {0.f, 0.f};
      auto handDistance = [&](const ufg::SkinInfluence& v, const float* data, int& side) {
        side = -1;
        int strongest = 0;
        for (int b = 1; b < v.count; b++)
          if (v.weight[b] > v.weight[strongest])
            strongest = b;
        for (int e = 0; e < 2; e++)
          if (elbows[e] >= 0 && v.id[strongest] == elbows[e] &&
              (v.count == 1 || v.weight[strongest] > .8f))
            side = e;
        if (side < 0)
          return 0.f;
        const Vector3 at(data[v.vertex * 3] / zMultiplier, data[v.vertex * 3 + 1] / zMultiplier,
                         data[v.vertex * 3 + 2] / zMultiplier);
        return (at - joints[elbows[side]].origPos).GetLength();
      };
      if (elbows[0] >= 0 || elbows[1] >= 0)
        for (size_t s = 0; s < mobileSkinCache.size(); s++)
          for (const auto& v : mobileSkinCache[s]) {
            int side;
            const float d = handDistance(v, uniqueFullbodyMesh[s].data, side);
            if (side >= 0 && d < .7f)
              reach[side] = std::max(reach[side], d);
          }
      for (size_t s = 0; s < mobileSkinCache.size(); s++) {
        auto& part = parts[s];
        const auto& source = uniqueFullbodyMesh[s];
        std::memcpy(part.vertices, source.data, source.size * sizeof(float));
        const int stride = source.size / GetTriangleMeshElementCount();
        for (const auto& v : mobileSkinCache[s]) {
          for (int b = 0; b < 3; b++) {
            part.vertices[3 * stride + v.vertex * 3 + b] = b < v.count ? v.id[b] : 0;
            part.vertices[4 * stride + v.vertex * 3 + b] =
                b < v.count ? (v.count == 1 ? 1.f : v.weight[b]) : 0.f;
          }
          int side;
          const float d = handDistance(v, source.data, side);
          if (side >= 0 && reach[side] > .2f) {
            const float t = (d / reach[side] - .60f) / .40f;
            if (t >= 0.f && t <= 1.05f)
              part.vertices[4 * stride + v.vertex * 3] +=
                  2.f * (1.f + std::min(7.f, std::floor(t * 8.f)));
          }
        }
        part.material.mobileSkin = mobileGpuPalette;
      }
    }
    {
      std::lock_guard<std::mutex> lock(mobileGpuPalette->mutex);
      for (size_t i = 0; i < joints.size(); i++) {
        const auto& a = palette[i];
        for (int column = 0; column < 4; column++)
          for (int row = 0; row < 3; row++)
            mobileGpuPalette->columns[i * 12 + column * 3 + row] = a.m[row * 4 + column];
      }
    }
    geometry->resourceMutex.unlock();
    if (initialize)
      boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))
          ->OnUpdateGeometryData(true);
    return;
  }
  for (size_t s = 0; s < mobileSkinCache.size(); s++) {
    const auto& input = uniqueFullbodyMesh[s];
    const int stride = input.size / GetTriangleMeshElementCount();
    float* output = parts[s].vertices;
    for (const auto& v : mobileSkinCache[s]) {
      ufg::SkinVertex(palette.data(), v, input.data + v.vertex * 3, stride, output + v.vertex * 3);
      if (v.count > 1)
        for (const int attribute : {1, 3, 4}) {
          Vector3 value;
          float* out = output + attribute * stride + v.vertex * 3;
          std::memcpy(value.coords, out, 3 * sizeof(float));
          value.FastNormalize();
          std::memcpy(out, value.coords, 3 * sizeof(float));
        }
    }
  }
  geometry->resourceMutex.unlock();
}
