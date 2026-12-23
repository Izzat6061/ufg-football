// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_metrics.hpp"
#include "mobile_runtime.hpp"
#include "../../sprintmodel.hpp"
#include "../../wetpitch.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include "../../../main.hpp"
#include "../../AIsupport/AIfunctions.hpp"
#include "../../humanspeed.hpp"
#include "../../match.hpp"
#include "../../donorplayers.hpp"
#include "../../mobiletraining.hpp"
#include "data/donorcatalog.hpp"
#include <unordered_map>
#include "../playerbase.hpp"
#include "humanoid.hpp"
#include "humanoid_utils.hpp"
#include "playeridle.hpp"
#include "../../mobilebreakpresentation.hpp"
#include "../../mobilematchintro.hpp" // UFG_BREAK_RENDER_INCLUDE
#include "../../assetexists.hpp"
#include "../../mobiletrailer.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"
#include "utils/animationextensions/footballanimationextension.hpp"

const float bodyRotationSmoothingFactor = 1.0f;
const float bodyRotationSmoothingMaxAngle = 0.25f * pi;
const float initialReQueueDelayFrames = 32;

void FillTemporalHumanoidNodes(boost::intrusive_ptr<Node> targetNode,
                               std::vector<TemporalHumanoidNode>& temporalHumanoidNodes) {
  // printf("%s\n", targetNode->GetName().c_str());
  TemporalHumanoidNode temporalHumanoidNode;
  temporalHumanoidNode.actualNode = targetNode;
  temporalHumanoidNode.cachedPosition = targetNode->GetPosition();
  temporalHumanoidNode.cachedOrientation = targetNode->GetRotation();
  // initial values, not sure if really needed
  temporalHumanoidNode.position.SetValue(targetNode->GetPosition(),
                                         EnvironmentManager::GetInstance().GetTime_ms());
  temporalHumanoidNode.orientation.SetValue(targetNode->GetRotation(),
                                            EnvironmentManager::GetInstance().GetTime_ms());
  temporalHumanoidNodes.push_back(temporalHumanoidNode);

  std::vector<boost::intrusive_ptr<Node>> gatherNodes;
  targetNode->GetNodes(gatherNodes);
  for (unsigned int i = 0; i < gatherNodes.size(); i++) {
    FillTemporalHumanoidNodes(gatherNodes.at(i), temporalHumanoidNodes);
  }
}

HumanoidBase::HumanoidBase(PlayerBase* player, Match* match,
                           boost::intrusive_ptr<Node> humanoidSourceNode,
                           boost::intrusive_ptr<Node> fullbodySourceNode,
                           std::map<Vector3, Vector3>& colorCoords,
                           std::shared_ptr<AnimCollection> animCollection,
                           boost::intrusive_ptr<Node> fullbodyTargetNode,
                           boost::intrusive_ptr<Resource<Surface>> kit, int bodyUpdatePhaseOffset)
    : fullbodyTargetNode(fullbodyTargetNode),
      match(match),
      player(player),
      anims(animCollection),
      buf_bodyUpdatePhaseOffset(bodyUpdatePhaseOffset) {
  interruptAnim = e_InterruptAnim_None;
  reQueueDelayFrames = 0;

  buf_LowDetailMode = false;
  fetchedbuf_previousSnapshotTime_ms = 0;

  currentAnim = new Anim();
  previousAnim = new Anim();

  decayingPositionOffset = Vector3(0);
  decayingDifficultyFactor = 0.0f;

  _cache_AgilityFactor =
      GetConfiguration()->GetReal("gameplay_agilityfactor", _default_AgilityFactor);
  _cache_AccelerationFactor =
      GetConfiguration()->GetReal("gameplay_accelerationfactor", _default_AccelerationFactor);

  allowedBodyDirVecs.push_back(Vector3(0, -1, 0));
  allowedBodyDirVecs.push_back(Vector3(0, -1, 0).GetRotated2D(-0.25f * pi));
  allowedBodyDirVecs.push_back(Vector3(0, -1, 0).GetRotated2D(0.25f * pi));
  allowedBodyDirVecs.push_back(Vector3(0, -1, 0).GetRotated2D(-0.75f * pi));
  allowedBodyDirVecs.push_back(Vector3(0, -1, 0).GetRotated2D(0.75f * pi));

  allowedBodyDirAngles.push_back(0.0f * pi);
  allowedBodyDirAngles.push_back(0.25f * pi);
  allowedBodyDirAngles.push_back(-0.25f * pi);
  allowedBodyDirAngles.push_back(0.75f * pi);
  allowedBodyDirAngles.push_back(-0.75f * pi);

  preferredDirectionVecs.push_back(Vector3(0, -1, 0));
  preferredDirectionVecs.push_back(Vector3(0, -1, 0).GetRotated2D(0.111f * pi));
  preferredDirectionVecs.push_back(Vector3(0, -1, 0).GetRotated2D(-0.111f * pi));
  preferredDirectionVecs.push_back(Vector3(0, -1, 0).GetRotated2D(0.25f * pi));
  preferredDirectionVecs.push_back(Vector3(0, -1, 0).GetRotated2D(-0.25f * pi));
  preferredDirectionVecs.push_back(Vector3(0, -1, 0).GetRotated2D(0.5f * pi));
  preferredDirectionVecs.push_back(Vector3(0, -1, 0).GetRotated2D(-0.5f * pi));
  preferredDirectionVecs.push_back(Vector3(0, -1, 0).GetRotated2D(0.75f * pi));
  preferredDirectionVecs.push_back(Vector3(0, -1, 0).GetRotated2D(-0.75f * pi));
  preferredDirectionVecs.push_back(Vector3(0, -1, 0).GetRotated2D(0.999f * pi));
  preferredDirectionVecs.push_back(Vector3(0, -1, 0).GetRotated2D(-0.999f * pi));

  preferredDirectionAngles.push_back(0.0f * pi);
  preferredDirectionAngles.push_back(0.111f * pi);  // 20
  preferredDirectionAngles.push_back(-0.111f * pi);
  preferredDirectionAngles.push_back(0.25f * pi);  // 45
  preferredDirectionAngles.push_back(-0.25f * pi);
  preferredDirectionAngles.push_back(0.5f * pi);  // 90
  preferredDirectionAngles.push_back(-0.5f * pi);
  preferredDirectionAngles.push_back(0.75f * pi);  // 135
  preferredDirectionAngles.push_back(-0.75f * pi);
  preferredDirectionAngles.push_back(0.999f * pi);  // 180
  preferredDirectionAngles.push_back(-0.999f * pi);

  assert(match);

  float playerHeight = player->GetPlayerData()->GetHeight();
  zMultiplier = (1.0f / defaultPlayerHeight) * playerHeight;

  boost::intrusive_ptr<Node> bla(new Node(*humanoidSourceNode.get(), "", GetScene3D()));
  humanoidNode = bla;
  humanoidNode->SetLocalMode(e_LocalMode_Absolute);

  boost::intrusive_ptr<Resource<Surface>> skin;
  skin = ResourceManagerPool::GetInstance()
             .GetManager<Surface>(e_ResourceType_Surface)
             ->Fetch("media/objects/players/textures/skin0" +
                         int_to_str(player->GetPlayerData()->GetSkinColor()) + ".png",
                     true, true);

  boost::intrusive_ptr<Node> bla2(
      new Node(*fullbodySourceNode.get(), int_to_str(player->GetID()), GetScene3D()));
  fullbodyNode = bla2;
  fullbodyNode->SetLocalMode(e_LocalMode_Absolute);
  fullbodyTargetNode->AddNode(fullbodyNode);

  boost::intrusive_ptr<Resource<GeometryData>> bodyGeom =
      boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))->GetGeometryData();
  std::map<Vector3,Vector3> donorColors;
#ifdef __ANDROID__
  auto donorGeometry=boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"));
  if(auto* footballer=dynamic_cast<Player*>(player)){
    // 2027.18: the shirt number goes onto the model's number layer before the mesh is shared.
    const int number=ufg::ShirtNumber(footballer->GetTeam()?footballer->GetTeam()->GetTeamData():nullptr,player->GetPlayerData()->GetDatabaseID());
    donorBody=ufg::AttachDonorPlayer(player->GetPlayerData(),player->GetID(),donorGeometry.get(),donorColors,number);
    if(donorBody)donorBootSoleTiltRad=ufg::DonorBootSoleTiltForPlayer(player->GetPlayerData());
  }
  else{
    // 2027.16: officials; 2027.46: a squad body instead of generic_mp (the moustached man).
    donorBody=ufg::AttachDonorModel(ufg::OfficialDonorModel(player->GetID()),player->GetID(),donorGeometry.get(),donorColors);
    if(donorBody)donorBootSoleTiltRad=ufg::DonorBootSoleTiltRad(ufg::OfficialDonorModel(player->GetID()));
    if(donorBody)ufg::ApplyOfficialLook(donorGeometry->GetGeometryData()->GetResource()->GetTriangleMeshesRef());
  }
  bodyGeom=donorGeometry->GetGeometryData();
#endif
  bodyGeom->resourceMutex.lock();
  std::vector<MaterializedTriangleMesh>& tmesh = bodyGeom->GetResource()->GetTriangleMeshesRef();
  for (unsigned int i = 0; i < tmesh.size(); i++) {
    if (tmesh.at(i).material.diffuseTexture != boost::intrusive_ptr<Resource<Surface>>()) {
      if (tmesh.at(i).material.diffuseTexture->GetIdentString() == "skin.jpg") {
        tmesh.at(i).material.diffuseTexture = skin;
        tmesh.at(i).material.specular_amount = 0.002f;
        tmesh.at(i).material.shininess = 0.2f;
      }
    }
  }
  bodyGeom->resourceMutex.unlock();

  boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))->OnUpdateGeometryData();

  kitDiffuseTextureIdentString = "kit_template.png";
  SetKit(kit);

  scene3D = GetScene3D();

  FillNodeMap(humanoidNode, nodeMap);
  FillTemporalHumanoidNodes(humanoidNode, buf_TemporalHumanoidNodes);

  PrepareFullbodyModel(donorBody?donorColors:colorCoords);
  buf_bodyUpdatePhase = 0;

  // hairstyle

  boost::intrusive_ptr<Resource<GeometryData>> geometry =
      ResourceManagerPool::GetInstance()
          .GetManager<GeometryData>(e_ResourceType_GeometryData)
          ->Fetch("media/objects/players/hairstyles/" + player->GetPlayerData()->GetHairStyle() +
                      ".ase",
                  true, true);
  hairStyle = boost::static_pointer_cast<Geometry>(
      ObjectFactory::GetInstance().CreateObject("hairstyle", e_ObjectType_Geometry));

  scene3D->CreateSystemObjects(hairStyle);
  hairStyle->SetLocalMode(e_LocalMode_Absolute);
  hairStyle->SetGeometryData(geometry);
  fullbodyTargetNode->AddObject(hairStyle);

  boost::intrusive_ptr<Resource<Surface>> hairTexture;
  hairTexture = ResourceManagerPool::GetInstance()
                    .GetManager<Surface>(e_ResourceType_Surface)
                    ->Fetch("media/objects/players/textures/hair/" +
                                player->GetPlayerData()->GetHairColor() + ".png",
                            true, true);

  std::vector<MaterializedTriangleMesh>& hairtmesh =
      hairStyle->GetGeometryData()->GetResource()->GetTriangleMeshesRef();

  for (unsigned int i = 0; i < hairtmesh.size(); i++) {
    if (hairtmesh.at(i).material.diffuseTexture != boost::intrusive_ptr<Resource<Surface>>()) {
      hairtmesh.at(i).material.diffuseTexture = hairTexture;
      hairtmesh.at(i).material.specular_amount = 0.01f;
      hairtmesh.at(i).material.shininess = 0.05f;
    }
  }
  hairStyle->OnUpdateGeometryData();

  ResetPosition(Vector3(0), Vector3(0));

  currentMentalImage = 0;
}

HumanoidBase::~HumanoidBase() {
  if (Verbose())
    printf("exiting humanoidbase.. ");
  // printf("\n\nfullbodytargetnode:\n");
  // fullbodyTargetNode->PrintTree();
  // printf("\nhumanoidnode:\n");
  // humanoidNode->PrintTree();
  // printf("\n\n");
  humanoidNode->Exit();
  humanoidNode.reset();
  fullbodyTargetNode->DeleteNode(fullbodyNode);
  fullbodyTargetNode->DeleteObject(hairStyle);

  buf_TemporalHumanoidNodes.clear();

  for (unsigned int i = 0; i < uniqueFullbodyMesh.size(); i++) {
    delete[] uniqueFullbodyMesh.at(i).data;
  }

  for (unsigned int i = 0; i < uniqueIndicesVec.size(); i++) {
    delete[] uniqueIndicesVec.at(i);
  }

  // the other full body mesh ref is connected to a geometry object which has taken over ownership
  // and will clean it up

  delete currentAnim;
  delete previousAnim;
  if (Verbose())
    printf("done\n");
}

void HumanoidBase::PrepareFullbodyModel(std::map<Vector3, Vector3>& colorCoords) {
  if (Verbose())
    printf("prepare full body model.. ");

  // base anim with default angles - all anims' joints will be inversely rotated by the joints in
  // this anim. this way, the fullbody mesh doesn't need to have 0 degree angles
  Animation* baseAnim = new Animation();
  baseAnim->Load(donorBody?"media/animations/straight.anim.util":"media/animations/base.anim.util");
  AnimApplyBuffer animApplyBuffer;
  animApplyBuffer.anim = baseAnim;
  animApplyBuffer.frameNum = 0;
  animApplyBuffer.smooth = false;
  animApplyBuffer.smoothFactor = 0.0f;
  animApplyBuffer.position = Vector3(0);
  animApplyBuffer.orientation = 0;
  animApplyBuffer.offsets.clear();
  animApplyBuffer.anim->Apply(nodeMap, animApplyBuffer.frameNum, 0, animApplyBuffer.smooth,
                              animApplyBuffer.smoothFactor, animApplyBuffer.position,
                              animApplyBuffer.orientation, animApplyBuffer.offsets, 0, false, true);
  std::vector<boost::intrusive_ptr<Node>> jointsVec;
  humanoidNode->GetNodes(jointsVec, true);

  // joints

  for (unsigned int i = 0; i < jointsVec.size(); i++) {
    Joint joint;
    joint.node = jointsVec[i];
    joint.origPos = jointsVec[i]->GetDerivedPosition();
    joints.push_back(joint);
  }

  boost::intrusive_ptr<Resource<GeometryData>> fullbodyGeometryData =
      boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))->GetGeometryData();
  fullbodyGeometryData->resourceMutex.lock();
  std::vector<MaterializedTriangleMesh>& materializedTriangleMeshes =
      fullbodyGeometryData->GetResource()->GetTriangleMeshesRef();

  fullbodySubgeomCount = materializedTriangleMeshes.size();
  // 2027.18: build. The catalogue's weight and height (BMI) widen or narrow the donor body
  // (0.92-1.10 across, not taller): every vertex moves away from its weighted bone origin,
  // horizontally only (the bind pose has the arms and legs hanging down). Head, hair and feet
  // keep their size.
  float girth = 1.f;
  if (donorBody && player->GetPlayerData()) {
    if (const auto* card = ufg::FindDonorCard(player->GetPlayerData()->GetDatabaseID())) {
      const float h = std::max(1.5f, card->height);
      girth = std::clamp(1.f + (card->weight / (h * h) - 23.2f) * .03f, .92f, 1.10f);
    }
  }

  for (unsigned int subgeom = 0; subgeom < fullbodySubgeomCount; subgeom++) {
    std::vector<WeightedVertex> weightedVertexVector;
    weightedVerticesVec.push_back(weightedVertexVector);

    FloatArray meshRef;
    meshRef.data = materializedTriangleMeshes.at(subgeom).vertices;
    meshRef.size = materializedTriangleMeshes.at(subgeom).verticesDataSize;

    FloatArray uniqueMesh;
    const auto& numberTexture = materializedTriangleMeshes.at(subgeom).material.diffuseTexture;
    const bool numberLayer =
        donorBody && numberTexture &&
        numberTexture->GetIdentString().find("ufg_numbers") != std::string::npos;

    int elementOffset = meshRef.size / GetTriangleMeshElementCount();  // was: fullbodyMeshSize

    // map is used for duplicate 'search'
    std::vector<std::vector<Vector3>> uniqueVertices;
    std::unordered_map<std::string,int> donorUnique;

    // generate list of unique vertices and an array linking vertexIDs with uniqueVertexIDs
    int* uniqueIndices = new int[elementOffset / 3];
    for (int v = 0; v < elementOffset; v += 3) {
      std::vector<Vector3> elementalVertex;
      for (int e = 0; e < GetTriangleMeshElementCount(); e++) {
        elementalVertex.push_back(Vector3(meshRef.data[v + e * elementOffset],
                                          meshRef.data[v + e * elementOffset + 1],
                                          meshRef.data[v + e * elementOffset + 2]));
        // test: if (e == 2) elementalVertex.at(elementalVertex.size() - 1) += 0.2f;
      }

      // see if this one already exists; if not, add
      bool duplicate = false;
      int index = 0;
      if(donorBody){
        float key[6];for(int k=0;k<3;k++){key[k]=elementalVertex[0].coords[k]==0?0:elementalVertex[0].coords[k];key[k+3]=elementalVertex[2].coords[k]==0?0:elementalVertex[2].coords[k];}
        std::string bytes(reinterpret_cast<const char*>(key),sizeof(key));const auto found=donorUnique.find(bytes);
        if(found!=donorUnique.end()){duplicate=true;index=found->second;}
        else donorUnique.emplace(std::move(bytes),int(uniqueVertices.size()));
      }else for (unsigned int i = 0; i < uniqueVertices.size(); i++) {
        if (uniqueVertices[i][0] == elementalVertex[0] &&
            uniqueVertices[i][2] == elementalVertex[2]) {  // texcoord also needs to be shared
          duplicate = true;
          index = i;
          break;
        }
      }
      if (!duplicate) {
        uniqueVertices.push_back(elementalVertex);
        index = uniqueVertices.size() - 1;
      }
      uniqueIndices[v / 3] = index;
    }

    // printf("vertices: %i, unique vertices: %i\n", elementOffset / 3, uniqueVertices.size());
    // printf("meshRef.size: %i, uniqueIndices.size: %i\n", meshRef.size, elementOffset / 3);

    uniqueMesh.size = uniqueVertices.size() * 3 * GetTriangleMeshElementCount();
    uniqueMesh.data = new float[uniqueMesh.size];

    int uniqueElementOffset = uniqueMesh.size / GetTriangleMeshElementCount();

    assert((unsigned int)uniqueMesh.size ==
           uniqueVertices.size() * GetTriangleMeshElementCount() * 3);

    for (unsigned int v = 0; v < uniqueVertices.size(); v++) {
      for (int e = 0; e < GetTriangleMeshElementCount(); e++) {
        uniqueMesh.data[v * 3 + e * uniqueElementOffset + 0] = uniqueVertices.at(v).at(e).coords[0];
        uniqueMesh.data[v * 3 + e * uniqueElementOffset + 1] = uniqueVertices.at(v).at(e).coords[1];
        uniqueMesh.data[v * 3 + e * uniqueElementOffset + 2] = uniqueVertices.at(v).at(e).coords[2];
      }
    }

    for (int v = 0; v < uniqueElementOffset; v += 3) {
      Vector3 vertexPos(uniqueMesh.data[v], uniqueMesh.data[v + 1], uniqueMesh.data[v + 2]);

      WeightedVertex weightedVertex;
      weightedVertex.vertexID = v / 3;

      if (colorCoords.find(vertexPos) == colorCoords.end()) {
        printf("color coord not found: %f, %f, %f\n", vertexPos.coords[0], vertexPos.coords[1],
               vertexPos.coords[2]);
      }
      assert(colorCoords.find(vertexPos) != colorCoords.end());
      const Vector3& color = colorCoords.find(vertexPos)->second;
      uniqueMesh.data[v + 0] *= zMultiplier;
      uniqueMesh.data[v + 1] *= zMultiplier;
      uniqueMesh.data[v + 2] *= zMultiplier;

      float totalWeight = 0.0;
      WeightedBone weightedBones[3];
      for (int c = 0; c < 3; c++) {
        int jointID = floor(color.coords[c] * 0.1);
        float weight = (color.coords[c] - jointID * 10.0) / 9.0;

        weightedBones[c].jointID = jointID;
        weightedBones[c].weight = weight;

        totalWeight += weight;
      }

      // total weight has to be 1.0;
      for (int c = 0; c < 3; c++) {
        if (c == 0) {
          if (weightedBones[c].weight == 0.f)
            printf("offending jointID: %i (coord %i) (vertexpos %f, %f, %f)\n",
                   weightedBones[c].jointID, c, vertexPos.coords[0], vertexPos.coords[1],
                   vertexPos.coords[2]);
          assert(weightedBones[c].weight != 0.f);
        }
        if (weightedBones[c].weight > 0.01f) {
          weightedBones[c].weight /= totalWeight;
          weightedVertex.bones.push_back(weightedBones[c]);
        }
      }

      if (girth != 1.f && !weightedVertex.bones.empty()) {
        Vector3 origin(0);
        float rigid = 0;
        for (const auto& bone : weightedVertex.bones) {
          origin += joints[bone.jointID].origPos * zMultiplier * bone.weight;
          if (bone.jointID == 2 || bone.jointID == 9 || bone.jointID == 12)
            rigid += bone.weight;  // neck/head, feet
        }
        const float k = 1.f + (girth - 1.f) * (1.f - std::min(1.f, rigid));
        // 2027.20: mostly across; front-to-back only 35 % (full depth made heavy players'
        // backs bulge like a barrel when running).
        uniqueMesh.data[v] = origin.coords[0] + (uniqueMesh.data[v] - origin.coords[0]) * k;
        uniqueMesh.data[v + 1] = origin.coords[1] +
                                 (uniqueMesh.data[v + 1] - origin.coords[1]) * (1.f + (k - 1.f) * .35f);
      }
      // 2027.30: the shirt number floats 9 mm above the cloth in the model; its vertices carry the
      // blended weights of the cloth under them, so in a stretched pose (and on wider bodies) the
      // shirt's own folds came through the digits (a white patch inside the "4"). 8 mm more,
      // along the number's normal - invisible from the match camera, no more poke-through.
      if (numberLayer) {
        for (int c = 0; c < 3; c++)
          uniqueMesh.data[v + c] += uniqueMesh.data[v + uniqueElementOffset + c] * .008f * zMultiplier;
      }
      weightedVerticesVec.at(subgeom).push_back(weightedVertex);
    }

    uniqueFullbodyMesh.push_back(uniqueMesh);
    uniqueIndicesVec.push_back(uniqueIndices);

    // update geometry object so that it uses indices & shared vertices

    assert(materializedTriangleMeshes.at(subgeom).verticesDataSize /
               GetTriangleMeshElementCount() ==
           elementOffset);
    assert(uniqueMesh.size == uniqueElementOffset * GetTriangleMeshElementCount());
    delete[] materializedTriangleMeshes.at(subgeom).vertices;
    materializedTriangleMeshes.at(subgeom).vertices = new float[uniqueMesh.size];
    memcpy(materializedTriangleMeshes.at(subgeom).vertices, uniqueMesh.data,
           uniqueMesh.size * sizeof(float));
    materializedTriangleMeshes.at(subgeom).verticesDataSize = uniqueMesh.size;
    materializedTriangleMeshes.at(subgeom).indices.clear();
    for (int v = 0; v < elementOffset; v += 3) {
      materializedTriangleMeshes.at(subgeom).indices.push_back(uniqueIndices[v / 3]);
    }

    /*
        printf("\n");
        printf("optimized: ");
        for (int i = 0; i < elementOffset; i += 3) {
          printf("%f, ", materializedTriangleMeshes.at(subgeom).vertices[uniqueIndices[i / 3] * 3 +
       uniqueElementOffset * 2]);
        }
        printf("\n");
        printf("\n");
    */

  }  // subgeom

  fullbodyGeometryData->resourceMutex.unlock();
  boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))->OnUpdateGeometryData();

  for (unsigned int i = 0; i < joints.size(); i++) {
    joints.at(i).orientation = jointsVec[i]->GetDerivedRotation().GetInverse().GetNormalized();
  }

  Animation* straightAnim = new Animation();
  straightAnim->Load("media/animations/straight.anim.util");
  animApplyBuffer.anim = straightAnim;
  animApplyBuffer.anim->Apply(nodeMap, animApplyBuffer.frameNum, 0, animApplyBuffer.smooth,
                              animApplyBuffer.smoothFactor, animApplyBuffer.position,
                              animApplyBuffer.orientation, animApplyBuffer.offsets, 0, false, true);

  for (unsigned int i = 0; i < joints.size(); i++) {
    joints.at(i).position = jointsVec[i]->GetDerivedPosition();  // * zMultiplier;
  }

  if (Verbose())
    printf("6\n");

  UpdateFullbodyModel(true);
  boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))
      ->OnUpdateGeometryData(false);

  for (unsigned int i = 0; i < joints.size(); i++) {
    joints.at(i).origPos = jointsVec[i]->GetDerivedPosition();
  }

  delete straightAnim;
  delete baseAnim;

  // printf("vertexcount: %i, unique vertexcount: %i\n", elementOffset / 3, uniqueElementOffset /
  // 3);
}

void HumanoidBase::UpdateFullbodyNodes() {
  Vector3 previousFullbodyOffset = fullbodyOffset;
  fullbodyOffset = humanoidNode->GetPosition().Get2D();
  fullbodyNode->SetPosition(fullbodyOffset);
  if (bodyTurned) {
    fullbodyNode->SetRotation(Quaternion(QUATERNION_IDENTITY));
    bodyTurned = false;
  }

  for (unsigned int i = 0; i < joints.size(); i++) {
    joints[i].orientation = joints[i].node->GetDerivedRotation();
    joints[i].position = joints[i].node->GetDerivedPosition() - fullbodyOffset;
  }
  // todo: something is wrong with the hairdo update logic, so just always update now
  /*
  if (NeedsModelUpdate()) {
    hairStyle->SetRotation(joints[2].orientation, false);
    hairStyle->SetPosition(joints[2].position * zMultiplier + fullbodyOffset, false);
    hairStyle->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
  } else {
    hairStyle->SetPosition(hairStyle->GetPosition() + (fullbodyOffset - previousFullbodyOffset),
  false); hairStyle->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
  }
  */
  hairStyle->SetRotation(joints[2].orientation, false);
  hairStyle->SetPosition(donorBody?Vector3(1000,1000,-1000):joints[2].position * zMultiplier + fullbodyOffset, false);
  hairStyle->RecursiveUpdateSpatialData(e_SpatialDataType_Both);

  // hairStyle->SetRotation(nodeMap.find("neck")->second->GetDerivedRotation());
  // hairStyle->SetPosition(nodeMap.find("neck")->second->GetDerivedPosition() +
  // joints[2].orientation * Vector3(0, 0, player->GetPlayerData()->GetHeight() -
  // defaultPlayerHeight));
}

bool HumanoidBase::NeedsModelUpdate() {
  if (buf_LowDetailMode && buf_bodyUpdatePhase != 1 - buf_bodyUpdatePhaseOffset)
    return false;
  else
    return true;
}

void HumanoidBase::UpdateFullbodyModel(bool updateSrc) {
  ufg::metrics::Scope metric(ufg::metrics::Skin);
  // UFG_RENDER_SKIN_BEGIN: render math only, legacy initialization stays intact.
#ifdef __ANDROID__
  PrepareMobileSkin();if(!updateSrc){UpdateMobileSkin();return;} // UFG_ROOM: same affine CPU palette for officials
#endif
  // UFG_RENDER_SKIN_END
  int uploadVertices = true;
  int uploadNormals = true;
  int uploadTangents = true;
  int uploadBitangents = true;

  boost::intrusive_ptr<Resource<GeometryData>> fullbodyGeometryData =
      boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))->GetGeometryData();
  fullbodyGeometryData->resourceMutex.lock();
  std::vector<MaterializedTriangleMesh>& materializedTriangleMeshes =
      fullbodyGeometryData->GetResource()->GetTriangleMeshesRef();

  skinRotations.clear();
  skinRotations.reserve(joints.size());
  for (const auto& joint : joints) skinRotations.emplace_back(joint.orientation);

  for (unsigned int subgeom = 0; subgeom < fullbodySubgeomCount; subgeom++) {
    FloatArray& uniqueMesh = uniqueFullbodyMesh.at(subgeom);

    const std::vector<WeightedVertex>& weightedVertices = weightedVerticesVec.at(subgeom);

    int uniqueVertexCount = weightedVertices.size();

    int uniqueElementOffset = uniqueMesh.size / GetTriangleMeshElementCount();

    Vector3 origVertex;
    Vector3 origNormal;
    Vector3 origTangent;
    Vector3 origBitangent;
    Vector3 resultVertex;
    Vector3 resultNormal;
    Vector3 resultTangent;
    Vector3 resultBitangent;
    Vector3 adaptedVertex;
    Vector3 adaptedNormal;
    Vector3 adaptedTangent;
    Vector3 adaptedBitangent;

    for (int v = 0; v < uniqueVertexCount; v++) {
      if (uploadVertices)
        memcpy(origVertex.coords, &uniqueMesh.data[weightedVertices[v].vertexID * 3],
               3 * sizeof(float));  // was: uniqueFullbodyMeshSrc
      if (uploadNormals)
        memcpy(origNormal.coords,
               &uniqueMesh.data[weightedVertices[v].vertexID * 3 + uniqueElementOffset],
               3 * sizeof(float));
      if (uploadTangents)
        memcpy(origTangent.coords,
               &uniqueMesh.data[weightedVertices[v].vertexID * 3 + uniqueElementOffset * 3],
               3 * sizeof(float));
      if (uploadBitangents)
        memcpy(origBitangent.coords,
               &uniqueMesh.data[weightedVertices[v].vertexID * 3 + uniqueElementOffset * 4],
               3 * sizeof(float));

      if (weightedVertices[v].bones.size() == 1) {
        if (uploadVertices) {
          resultVertex = origVertex;
          resultVertex -= joints[weightedVertices[v].bones[0].jointID].origPos * zMultiplier;
          skinRotations[weightedVertices[v].bones[0].jointID].Rotate(resultVertex);
          resultVertex += joints[weightedVertices[v].bones[0].jointID].position * zMultiplier;
        }

        if (uploadNormals) {
          resultNormal = origNormal;
          skinRotations[weightedVertices[v].bones[0].jointID].Rotate(resultNormal);
        }

        if (uploadTangents) {
          resultTangent = origTangent;
          skinRotations[weightedVertices[v].bones[0].jointID].Rotate(resultTangent);
        }

        if (uploadBitangents) {
          resultBitangent = origBitangent;
          skinRotations[weightedVertices[v].bones[0].jointID].Rotate(resultBitangent);
        }

      } else {
        if (uploadVertices)
          resultVertex.Set(0);
        if (uploadNormals)
          resultNormal.Set(0);
        if (uploadTangents)
          resultTangent.Set(0);
        if (uploadBitangents)
          resultBitangent.Set(0);

        for (unsigned int b = 0; b < weightedVertices[v].bones.size(); b++) {
          if (uploadVertices) {
            adaptedVertex = origVertex;
            adaptedVertex -= joints[weightedVertices[v].bones[b].jointID].origPos * zMultiplier;
            skinRotations[weightedVertices[v].bones[b].jointID].Rotate(adaptedVertex);
            adaptedVertex += joints[weightedVertices[v].bones[b].jointID].position * zMultiplier;
            resultVertex += adaptedVertex * weightedVertices[v].bones[b].weight;
          }

          if (uploadNormals) {
            adaptedNormal = origNormal;
            skinRotations[weightedVertices[v].bones[b].jointID].Rotate(adaptedNormal);
            resultNormal += adaptedNormal * weightedVertices[v].bones[b].weight;
          }

          if (uploadTangents) {
            adaptedTangent = origTangent;
            skinRotations[weightedVertices[v].bones[b].jointID].Rotate(adaptedTangent);
            resultTangent += adaptedTangent * weightedVertices[v].bones[b].weight;
          }

          if (uploadBitangents) {
            adaptedBitangent = origBitangent;
            skinRotations[weightedVertices[v].bones[b].jointID].Rotate(adaptedBitangent);
            resultBitangent += adaptedBitangent * weightedVertices[v].bones[b].weight;
          }
        }

        if (uploadNormals)
          resultNormal.FastNormalize();
        if (uploadTangents)
          resultTangent.FastNormalize();
        if (uploadBitangents)
          resultBitangent.FastNormalize();
      }

      if (updateSrc) {
        if (uploadVertices)
          memcpy(&uniqueMesh.data[weightedVertices[v].vertexID * 3], resultVertex.coords,
                 3 * sizeof(float));
        if (uploadNormals)
          memcpy(&uniqueMesh.data[weightedVertices[v].vertexID * 3 + uniqueElementOffset],
                 resultNormal.coords, 3 * sizeof(float));
        if (uploadTangents)
          memcpy(&uniqueMesh.data[weightedVertices[v].vertexID * 3 + uniqueElementOffset * 3],
                 resultTangent.coords, 3 * sizeof(float));
        if (uploadBitangents)
          memcpy(&uniqueMesh.data[weightedVertices[v].vertexID * 3 + uniqueElementOffset * 4],
                 resultBitangent.coords, 3 * sizeof(float));
      }

      if (uploadVertices)
        memcpy(&materializedTriangleMeshes[subgeom].vertices[weightedVertices[v].vertexID * 3],
               resultVertex.coords, 3 * sizeof(float));
      if (uploadNormals)
        memcpy(&materializedTriangleMeshes[subgeom]
                    .vertices[weightedVertices[v].vertexID * 3 + uniqueElementOffset],
               resultNormal.coords, 3 * sizeof(float));
      if (uploadTangents)
        memcpy(&materializedTriangleMeshes[subgeom]
                    .vertices[weightedVertices[v].vertexID * 3 + uniqueElementOffset * 3],
               resultTangent.coords, 3 * sizeof(float));
      if (uploadBitangents)
        memcpy(&materializedTriangleMeshes[subgeom]
                    .vertices[weightedVertices[v].vertexID * 3 + uniqueElementOffset * 4],
               resultBitangent.coords, 3 * sizeof(float));
    }

  }  // subgeom

  fullbodyGeometryData->resourceMutex.unlock();
}

/* moved this to gametask upload thread, so it can be multithreaded, whilst assuring its lifetime
void HumanoidBase::UploadFullbodyModel() {
  boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))->OnUpdateGeometryData(false);
}
*/

void HumanoidBase::Process() {
  _cache_AgilityFactor =
      GetConfiguration()->GetReal("gameplay_agilityfactor", _default_AgilityFactor);
  _cache_AccelerationFactor =
      GetConfiguration()->GetReal("gameplay_accelerationfactor", _default_AccelerationFactor);

  decayingPositionOffset *= 0.95f;
  if (decayingPositionOffset.GetLength() < 0.005)
    decayingPositionOffset.Set(0);
  decayingDifficultyFactor = clamp(decayingDifficultyFactor - 0.002f, 0.0f, 1.0f);

  assert(match);

  if (!currentMentalImage) {
    currentMentalImage = match->GetMentalImage(0);
  }

  CalculateSpatialState();
  spatialState.positionOffsetMovement = Vector3(0);

  currentAnim->frameNum++;
  previousAnim->frameNum++;

  if (currentAnim->frameNum == currentAnim->anim->GetFrameCount() - 1 &&
      interruptAnim == e_InterruptAnim_None) {
    interruptAnim = e_InterruptAnim_Switch;
  }

  bool mayReQueue = false;

  // already some anim interrupt waiting?

  if (mayReQueue) {
    if (interruptAnim != e_InterruptAnim_None) {
      mayReQueue = false;
    }
  }

  // okay, see if we need to requeue

  if (mayReQueue) {
    interruptAnim = e_InterruptAnim_ReQueue;
  }

  if (interruptAnim != e_InterruptAnim_None) {
    PlayerCommandQueue commandQueue;

    if (interruptAnim == e_InterruptAnim_Trip && tripType != 0) {
      AddTripCommandToQueue(commandQueue, tripDirection, tripType);
      tripType = 0;
      commandQueue.push_back(GetBasicMovementCommand(
          tripDirection,
          spatialState.floatVelocity));  // backup, if there's no applicable trip anim
    } else {
      player->RequestCommand(commandQueue);
    }

    // iterate through the command queue and pick the first that is applicable

    bool found = false;
    for (unsigned int i = 0; i < commandQueue.size(); i++) {
      const PlayerCommand& command = commandQueue.at(i);

      found = SelectAnim(command, interruptAnim);
      if (found)
        break;
    }

    if (interruptAnim != e_InterruptAnim_ReQueue && !found) {
      printf("RED ALERT! NO APPLICABLE ANIM FOUND FOR HUMANOIDBASE! NOOOO!\n");
      printf("currentanimtype: %s\n", currentAnim->anim->GetVariable("type").c_str());
      for (unsigned int i = 0; i < commandQueue.size(); i++) {
        printf("desiredanimtype: %i\n", commandQueue.at(i).desiredFunctionType);
      }
    }

    if (found) {
      startPos = spatialState.position;
      startAngle = spatialState.angle;

      CalculatePredictedSituation(nextStartPos, nextStartAngle);

      animApplyBuffer.anim = currentAnim->anim;
      animApplyBuffer.smooth = true;
      animApplyBuffer.smoothFactor = (interruptAnim == e_InterruptAnim_Switch) ? 0.6f : 1.0f;

      // decaying difficulty
      float animDiff = atof(currentAnim->anim->GetVariable("animdifficultyfactor").c_str());
      if (animDiff > decayingDifficultyFactor)
        decayingDifficultyFactor = animDiff;
      // if (player->GetDebug()) printf("difficulty: %f\n", decayingDifficultyFactor);

      // if we just requeued, for example, from movement to ballcontrol, there's no reason we can
      // not immediately requeue to another ballcontrol again (next time). only apply the initial
      // requeue delay on subsequent anims of the same type (so we can have a fast ballcontrol ->
      // ballcontrol requeue, but after that, use the initial delay)
      if (interruptAnim == e_InterruptAnim_ReQueue &&
          previousAnim->functionType == currentAnim->functionType) {
        reQueueDelayFrames = initialReQueueDelayFrames;  // don't try requeueing (some types of
                                                         // anims, see selectanim()) too often
      }
    }
  }
  reQueueDelayFrames = clamp(reQueueDelayFrames - 1, 0, 10000);

  interruptAnim = e_InterruptAnim_None;

  if (startPos.coords[2] != 0.f) {
    // the z coordinate not being 0 denotes something went horribly wrong :P
    Log(e_FatalError, "HumanoidBase", "Process",
        "BWAAAAAH FLYING PLAYERS!! height: " + real_to_str(startPos.coords[2]));
  }

  // movement/rotation smuggle

  // start with +1, because we want to influence the first frame as well
  // as for finishing, finish with frameBias = 1.0, even if the last frame is 'spiritually' the
  // one-to-last, since the first frame of the next anim is actually 'same-tempered' as the current
  // anim's last frame. however, it works best to have all values 'done' at this one-to-last frame,
  // so the next anim can read out these correct (new starting) values.
  float frameBias =
      (currentAnim->frameNum + 1) / (float)(currentAnim->anim->GetEffectiveFrameCount() + 1);

  // not sure if this is correct!
  // radian beginAngle = currentAnim->rotationSmuggle.begin;// * (1.0f - frameBias); // more
  // influence in the beginning; act more like it was 0 later on. (yes, next one is a bias within a
  // bias) *edit: disabled, looks better without currentAnim->rotationSmuggleOffset = beginAngle *
  // (1.0f - frameBias) +
  //                                      currentAnim->rotationSmuggle.end * frameBias;

  currentAnim->rotationSmuggleOffset = currentAnim->rotationSmuggle.begin * (1.0f - frameBias) +
                                       currentAnim->rotationSmuggle.end * frameBias;

  // next frame

  animApplyBuffer.frameNum = currentAnim->frameNum;
  animApplyBuffer.entryFrame = currentAnim->entryFrame;

  if (currentAnim->positions.size() > (unsigned int)currentAnim->frameNum) {
    animApplyBuffer.position =
        startPos + currentAnim->actionSmuggleOffset + currentAnim->actionSmuggleSustainOffset +
        currentAnim->movementSmuggleOffset + currentAnim->positions.at(currentAnim->frameNum);
    animApplyBuffer.orientation = startAngle + currentAnim->rotationSmuggleOffset;
    animApplyBuffer.noPos = true;
  } else {
    if (player->GetDebug())
      printf("ERROR: %u, %u (%s)\n", (unsigned int)currentAnim->positions.size(),
             (unsigned int)currentAnim->frameNum, currentAnim->anim->GetName().c_str());
    animApplyBuffer.position = startPos + currentAnim->actionSmuggleOffset +
                               currentAnim->actionSmuggleSustainOffset +
                               currentAnim->movementSmuggleOffset;
    animApplyBuffer.orientation = startAngle;
    animApplyBuffer.noPos = false;
  }

  animApplyBuffer.offsets = offsets;
}

void HumanoidBase::PreparePutBuffers(unsigned long snapshotTime_ms) {
  // offsets
  CalculateGeomOffsets();
  EaseGeomOffsets();  // todo: in a perfect world, we don't want to do cpu intensive and/or
                           // stuff that uses a lot of mutex locking in this here function

  buf_animApplyBuffer = animApplyBuffer;
  buf_animApplyBuffer.snapshotTime_ms = snapshotTime_ms;
  /*
  // some temporal buffers fail when switching anims - can't interpolate between these values from
  previous and new anim if (currentAnim->frameNum == 0) {
    buf_animApplyBuffer_TemporalOrientationOffset.Clear();
    buf_animApplyBuffer_FrameNum.Clear();
  }
  buf_animApplyBuffer_TemporalPosition.SetValue(animApplyBuffer.position);
  buf_animApplyBuffer_TemporalOrientationOffset.SetValue(animApplyBuffer.orientationOffset);
  buf_animApplyBuffer_FrameNum.SetValue(animApplyBuffer.frameNum);
  */

  // display humanoids farther away from action at half FPS
  buf_LowDetailMode = false;
  if (!player->GetExternalController() && !match->GetPause()) {
    Vector3 focusPos = match->GetBall()->Predict(100).Get2D();
    if (match->GetDesignatedPossessionPlayer()) {
      focusPos = focusPos * 0.5f + match->GetDesignatedPossessionPlayer()->GetPosition() * 0.5f;
    }

    if ((spatialState.position - focusPos).GetLength() > 14.0f)
      buf_LowDetailMode = true;
  }
}

void HumanoidBase::FetchPutBuffers(unsigned long putTime_ms) {
  fetchedbuf_animApplyBuffer = buf_animApplyBuffer;
  assert(fetchedbuf_animApplyBuffer.anim == buf_animApplyBuffer.anim);

  fetchedbuf_LowDetailMode = buf_LowDetailMode;
  buf_bodyUpdatePhase++;
  if (buf_bodyUpdatePhase == 2)
    buf_bodyUpdatePhase = 0;
  fetchedbuf_bodyUpdatePhase = buf_bodyUpdatePhase;
  fetchedbuf_bodyUpdatePhaseOffset = buf_bodyUpdatePhaseOffset;
}

void HumanoidBase::Put() {
  // unsigned long timeDiff_ms =
  // match->GetTimeSincePreviousPut_ms();//EnvironmentManager::GetInstance().GetTime_ms() -
  // match->GetPreviousTime_ms();
  //  the apply function doesn't know better than that it is displaying snapshot times, so continue
  //  this hoax into the timeDiff_ms value. then, the temporalsmoother will convert it to 'realtime'
  //  once again
  // UFG_RENDER_SNAPSHOT_BEGIN: animation sampling is once per distinct snapshot.
  const auto snapshot=fetchedbuf_animApplyBuffer.snapshotTime_ms;
  const bool fresh=!hasRenderSnapshot || snapshot!=fetchedbuf_previousSnapshotTime_ms;
  if(fresh){
    if(!hasRenderSnapshot || snapshot<fetchedbuf_previousSnapshotTime_ms)
      for(auto& node:buf_TemporalHumanoidNodes){node.position.Clear();node.orientation.Clear();}
    hasRenderSnapshot=true;
  unsigned long timeDiff_ms = fetchedbuf_animApplyBuffer.snapshotTime_ms >= fetchedbuf_previousSnapshotTime_ms ?
      fetchedbuf_animApplyBuffer.snapshotTime_ms-fetchedbuf_previousSnapshotTime_ms : 10;
  // printf("diff: %lu\n", timeDiff_ms);
  timeDiff_ms = clamp(timeDiff_ms, 10, 50);
  fetchedbuf_previousSnapshotTime_ms = fetchedbuf_animApplyBuffer.snapshotTime_ms;

  for (unsigned int i = 0; i < buf_TemporalHumanoidNodes.size(); i++) {
    // first, restore the previous non-temporal-smoothed values, so the Apply() function can use
    // them for smoothing
    buf_TemporalHumanoidNodes.at(i).actualNode->SetPosition(
        buf_TemporalHumanoidNodes.at(i).cachedPosition, false);
    buf_TemporalHumanoidNodes.at(i).actualNode->SetRotation(
        buf_TemporalHumanoidNodes.at(i).cachedOrientation, false);
  }

  humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);

  // printf("anim ptr: %i\n", fetchedbuf_animApplyBuffer.anim);
  // printf("nodemap size: %i\n", nodeMap.size());
  // 2027.60: ApplyPoseCrossfade alone takes care of the way from one clip into the next.
  static const bool carried = GetConfiguration()->GetBool("pose_crossfade", true);
  const Animation* clip = fetchedbuf_animApplyBuffer.anim;
  const bool newClip = carried && (clip != appliedAnim || fetchedbuf_animApplyBuffer.frameNum < appliedFrame);
  appliedAnim = clip;
  appliedFrame = fetchedbuf_animApplyBuffer.frameNum;
  fetchedbuf_animApplyBuffer.anim->Apply(
      nodeMap, fetchedbuf_animApplyBuffer.frameNum, -1, fetchedbuf_animApplyBuffer.smooth && !carried,
      fetchedbuf_animApplyBuffer.smoothFactor, fetchedbuf_animApplyBuffer.position,
      fetchedbuf_animApplyBuffer.orientation, fetchedbuf_animApplyBuffer.offsets, &movementHistory,
      timeDiff_ms, fetchedbuf_animApplyBuffer.noPos, false,
      fetchedbuf_animApplyBuffer.entryFrame);

  humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
  if (newClip)
    StartClip();

  // we've just set the humanoid positions for time fetchedbuf_animApplyBuffer.snapshotTime_ms.
  // however, it's eventually going to be displayed in a historic position, for temporal smoothing.
  // thus; read out the current values we've just set, insert them in the temporal smoother, and get
  // the historic spatial data instead (GetValue).
  for (unsigned int i = 0; i < buf_TemporalHumanoidNodes.size(); i++) {
    // save the non-historic version in cachedNode
    buf_TemporalHumanoidNodes.at(i).cachedPosition =
        buf_TemporalHumanoidNodes.at(i).actualNode->GetPosition();
    buf_TemporalHumanoidNodes.at(i).cachedOrientation =
        buf_TemporalHumanoidNodes.at(i).actualNode->GetRotation();

    // sudden realisation: by only SetValue'ing here instead of in prepareputbuffers, aren't we
    // missing out on valuable interpolateable data?
    buf_TemporalHumanoidNodes.at(i).position.SetValue(
        buf_TemporalHumanoidNodes.at(i).actualNode->GetPosition(),
        fetchedbuf_animApplyBuffer.snapshotTime_ms);
    buf_TemporalHumanoidNodes.at(i).orientation.SetValue(
        buf_TemporalHumanoidNodes.at(i).actualNode->GetRotation(),
        fetchedbuf_animApplyBuffer.snapshotTime_ms);

  }
  }
  // Duplicate render frames only interpolate the cached native pose.
  for(auto& node:buf_TemporalHumanoidNodes){
    node.actualNode->SetPosition(node.position.GetValue(match->GetPreviousPutTime_ms()),false);
    node.actualNode->SetRotation(node.orientation.GetValue(match->GetPreviousPutTime_ms()),false);
  }
  // UFG_RENDER_SNAPSHOT_END

  humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);

  ApplyPoseCrossfade();
  ApplyBodyLean();
  ApplyKickShape();
  ApplyBodyLife();
  ApplyHeadLook();
  ApplyFootIK();
  ApplyStrikeIK();
  ApplyKeeperHandIK();

  UpdateFullbodyNodes();
}

namespace {
// Clips whose foot motion is the point of the move keep it untouched.
bool FootIkAllowedFor(const std::string& type) {
  return type != "sliding" && type != "deflect" && type != "trip" && type != "special" &&
         type != "celebration";
}

struct FootSlideReport {
  ufg::footik::SlideMetrics metrics;
  // Same measure split by clip origin: motion-captured (ufg_mocap) vs the engine's own clips
  // of the same type (movement), so an A/B inside one match is not drowned by match variance.
  ufg::footik::SlideMetrics mocapMovement, engineMovement, mocapShot, engineShot;
  long plants = 0, driftReleases = 0;
  std::mutex mutex;
  const bool enabled = std::getenv("UFG_FOOT_METRICS") != nullptr;
  ~FootSlideReport() { Print(); }
  void Print() const {
    if (!enabled || metrics.samples == 0)
      return;
    std::printf(
        "[foot-metrics] planted %.1f s (%ld of %ld foot-frames), slide %.2f m, %.2f cm/s\n",
        metrics.contactSeconds, metrics.plantedSamples, metrics.samples, metrics.slideMeters,
        metrics.contactSeconds > 0 ? 100.0 * metrics.slideMeters / metrics.contactSeconds : 0.0);
    const char* stateName[3] = {"unlocked", "blending", "pinned"};
    for (int i = 0; i < 3; i++)
      std::printf("[foot-metrics]   %-8s %8.1f s  slide %8.2f m  %6.2f cm/s\n", stateName[i],
                  metrics.stateSeconds[i], metrics.stateSlide[i],
                  metrics.stateSeconds[i] > 0 ? 100.0 * metrics.stateSlide[i] / metrics.stateSeconds[i]
                                               : 0.0);
    std::printf("[foot-metrics] clip ankle speed in contact (0.25 m/s bins):");
    for (long bin : metrics.speedBins)
      std::printf(" %ld", bin);
    std::printf("\n[foot-metrics] plants %ld, leash frames %ld\n", plants, driftReleases);
    auto rate = [](const ufg::footik::SlideMetrics& m) {
      return m.contactSeconds > 0 ? 100.0 * m.slideMeters / m.contactSeconds : 0.0;
    };
    std::printf("[foot-metrics] movement clips: mocap %.1f s planted, %.2f cm/s; engine %.1f s "
                "planted, %.2f cm/s\n",
                mocapMovement.contactSeconds, rate(mocapMovement), engineMovement.contactSeconds,
                rate(engineMovement));
    std::printf("[foot-metrics] shot clips: mocap %.1f s planted, %.2f cm/s; engine %.1f s "
                "planted, %.2f cm/s\n",
                mocapShot.contactSeconds, rate(mocapShot), engineShot.contactSeconds, rate(engineShot));
  }
};
FootSlideReport footSlideReport;
}  // namespace

struct PoseJerkReport {
  // Per displayed frame: fastest joint rotation (deg/s) of each humanoid.
  long frames = 0, snaps = 0;
  double sumMax = 0;
  // 2027.60 how smoothly the joints move: the change of their speed (rad/s2, mean over the joints),
  // in the .2 s after a change of clip and otherwise; and how fast they move just before and after it.
  double jolt[2] = {0, 0}, pace[8] = {0};
  long jolts[2] = {0, 0}, paces[8] = {0};
  long pops[2] = {0, 0};  // a joint changes its speed by more than 25 rad/s from one picture to the next
  std::mutex mutex;
  const bool enabled = std::getenv("UFG_FOOT_METRICS") != nullptr;
  ~PoseJerkReport() { Print(); }
  void Print() const {
    if (!enabled || !frames)
      return;
    std::printf("[pose-metrics] frames %ld, mean fastest joint %.0f deg/s, snaps (>900 deg/s) %.2f%%\n",
                frames, sumMax / frames, 100.0 * snaps / frames);
    std::printf("[pose-metrics] joint acceleration %.1f rad/s2 after a change of clip, %.1f otherwise; joint speed",
                jolt[1] / std::max(1L, jolts[1]), jolt[0] / std::max(1L, jolts[0]));
    for (int i = 0; i < 8; i++)
      std::printf(" %+d:%.2f", i * 25 - 25, pace[i] / std::max(1L, paces[i]));
    std::printf(" (ms from the change: rad/s); pops %.2f%% after a change, %.2f%% otherwise\n",
                100. * pops[1] / std::max(1L, jolts[1]), 100. * pops[0] / std::max(1L, jolts[0]));
  }
};
PoseJerkReport poseJerkReport;

void HumanoidBase::StartClip() {
  // What is drawn lies 20 ms back, between two snapshots; the last ones are still of the old clip,
  // so for a picture or two neither clip would be on the joints. The new one gets a past of its own:
  // where its joints would have been, by the speed they have now.
  const auto& now = fetchedbuf_animApplyBuffer;
  const size_t count = buf_TemporalHumanoidNodes.size();
  clipSpin.assign(count, Vector3(0));
  clipMove.assign(count, Vector3(0));
  const int last = now.anim->GetFrameCount() - 1;
  const int from = std::clamp(now.frameNum, 0, std::max(0, last - 3)), to = std::min(from + 3, last);
  const unsigned long back_ms = temporalSmoother_history_ms;
  for (size_t i = 1; i < count; i++) {  // 0 is where he stands
    TemporalHumanoidNode& node = buf_TemporalHumanoidNodes[i];
    const std::string name = node.actualNode->GetName();
    if (to > from) {
      Quaternion a, b;
      Vector3 pa, pb;
      now.anim->GetKeyFrame(name, from, a, pa);
      now.anim->GetKeyFrame(name, to, b, pb);
      const float seconds = (to - from) * .01f;
      Vector3 spin = ufg::TurnBetween(a, b) * (1.f / seconds), move = (pb - pa) * (1.f / seconds);
      if (name == "body")
        spin.Rotate2D(now.orientation);
      clipSpin[i] = ufg::Limited(spin, 14.f);
      clipMove[i] = ufg::Limited(move, 2.f);
    }
    if (now.snapshotTime_ms <= back_ms)
      continue;
    node.orientation.Clear();
    node.position.Clear();
    const float before = back_ms * -.001f;
    node.orientation.SetValue(
        (ufg::TurnOf(clipSpin[i] * before) * node.actualNode->GetRotation()).GetNormalized(),
        now.snapshotTime_ms - back_ms);
    node.position.SetValue(node.actualNode->GetPosition() + clipMove[i] * before,
                           now.snapshotTime_ms - back_ms);
  }
}

void HumanoidBase::ApplyPoseCrossfade() {
  static const bool enabled = GetConfiguration()->GetBool("pose_crossfade", true);
  const unsigned long now_ms = match->GetPreviousPutTime_ms();
  const size_t count = buf_TemporalHumanoidNodes.size();
  if (fadeLastRotation.size() != count) {
    fadeLastRotation.assign(count, Quaternion(QUATERNION_IDENTITY));
    fadeLastPosition.assign(count, Vector3(0));
    fadeSpin = fadeMove = fadeLastPosition;
    fadeCarry.assign(count, ufg::PoseCarry());
    fadeHasLast = false;
  }
  const bool discontinuity =
      !fadeHasLast || now_ms < fadePrevious_ms || now_ms - fadePrevious_ms > 250;
  const unsigned long dt_ms = discontinuity ? 0 : now_ms - fadePrevious_ms;
  const float dt = dt_ms * .001f;
  fadePrevious_ms = now_ms;

  const Animation* anim = fetchedbuf_animApplyBuffer.anim;
  const int frame = fetchedbuf_animApplyBuffer.frameNum;
  const bool switched = anim != fadeAnim || frame < fadeFrame;
  fadeAnim = anim;
  fadeFrame = frame;
  if (discontinuity) {
    fadeActive = false;
    fadeSpin.assign(count, Vector3(0));
    fadeMove = fadeSpin;
  } else if (switched && enabled) {
    const std::string& type = anim ? anim->GetAnimType() : std::string();
    // Getting up from the turf (a clip starting in a special state such as lay_front) takes longest:
    // the lying pose at the end of a fall and the first pose of the get-up clip can differ by tens
    // of degrees per limb. A kick or a touch is there soonest: the foot has to meet the ball.
    const float seconds = anim && anim->GetVariable("incoming_special_state") != "" ? .34f
                          : type == "movement"                                      ? .20f
                                                                                    : .14f;
    fadeRate = 5.f / seconds;
    // Counted from the last picture, so that every picture gets nearer to the new clip, also when
    // clips change in each of them or the telephone draws only ten a second.
    for (size_t i = 1; i < count; i++) {
      Node* node = buf_TemporalHumanoidNodes[i].actualNode.get();
      const bool known = clipSpin.size() == count;
      fadeCarry[i].Begin(fadeLastRotation[i], fadeLastPosition[i], fadeSpin[i], fadeMove[i],
                         node->GetRotation(), node->GetPosition(), known ? clipSpin[i] : Vector3(0),
                         known ? clipMove[i] : Vector3(0), dt);
    }
    fadeStart_ms = now_ms - dt_ms;
    fadeActive = true;
  }
  if (fadeActive) {
    const float t = (now_ms - fadeStart_ms) * .001f;
    if (fadeRate * t > 7.f) {
      fadeActive = false;
    } else {
      // Index 0 is the humanoid root (world placement): never blended.
      for (size_t i = 1; i < count; i++) {
        Node* node = buf_TemporalHumanoidNodes[i].actualNode.get();
        const ufg::PoseCarry& carry = fadeCarry[i];
        node->SetRotation(carry.Turned(node->GetRotation(), fadeRate, t), false);
        node->SetPosition(carry.Moved(node->GetPosition(), fadeRate, t), false);
      }
      humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
    }
  }
  float fastest = 0;
  if (poseJerkReport.enabled && !discontinuity && dt_ms > 0) {
    poseTurn.resize(count, Vector3(0));
    if (switched)
      poseSince_ms = 0;
    double change = 0, speed = 0;
    float most = 0.f;
    for (size_t i = 1; i < count; i++) {
      Quaternion was = fadeLastRotation[i];
      const Quaternion is = buf_TemporalHumanoidNodes[i].actualNode->GetRotation();
      was.MakeSameNeighborhood(is);
      radian angle = 0;
      Vector3 axis;
      (is * was.GetInverse()).GetNormalized().GetAngleAxis(angle, axis);
      if (angle > pi)
        angle -= 2.f * pi;
      const Vector3 turn = axis * (float(angle) * 1000.f / float(dt_ms));
      change += (turn - poseTurn[i]).GetLength() * 1000.f / float(dt_ms);
      speed += turn.GetLength();
      most = std::max(most, float((turn - poseTurn[i]).GetLength()));
      poseTurn[i] = turn;
    }
    std::lock_guard<std::mutex> guard(poseJerkReport.mutex);
    const int after = poseSince_ms < 200;
    poseJerkReport.jolt[after] += change / (count - 1);
    poseJerkReport.jolts[after]++;
    poseJerkReport.pops[after] += most > 25.f;
    if (switched) {
      poseJerkReport.pace[0] += posePace;
      poseJerkReport.paces[0]++;
    }
    posePace = float(speed / (count - 1));
    const int slot = 1 + int(poseSince_ms / 25);
    if (slot < 8) {
      poseJerkReport.pace[slot] += posePace;
      poseJerkReport.paces[slot]++;
    }
    poseSince_ms += dt_ms;
  }
  for (size_t i = 0; i < count; i++) {
    Node* node = buf_TemporalHumanoidNodes[i].actualNode.get();
    const Quaternion now = node->GetRotation();
    if (dt_ms > 0 && i > 0) {
      Quaternion previous = fadeLastRotation[i];
      previous.MakeSameNeighborhood(now);
      fastest = std::max(fastest, previous.GetRotationAngle(now) * 57.29578f * 1000.0f / float(dt_ms));
      fadeSpin[i] = ufg::Limited(ufg::TurnBetween(previous, now) * (1.f / dt), 14.f);
      fadeMove[i] = ufg::Limited((node->GetPosition() - fadeLastPosition[i]) * (1.f / dt), 2.f);
    }
    fadeLastRotation[i] = now;
    fadeLastPosition[i] = node->GetPosition();
  }
  fadeHasLast = true;
  if (poseJerkReport.enabled && dt_ms > 0) {
    std::lock_guard<std::mutex> guard(poseJerkReport.mutex);
    poseJerkReport.frames++;
    poseJerkReport.sumMax += fastest;
    if (fastest > 900.0f)
      poseJerkReport.snaps++;
    if (poseJerkReport.frames % 1000 == 0) {  // the program may be stopped at any time
      poseJerkReport.Print();
      footSlideReport.Print();
      std::fflush(stdout);
    }
  }
}

void HumanoidBase::ApplyBodyLean() {
  static const bool enabled = GetConfiguration()->GetBool("body_lean", true);
  if (!enabled)
    return;
  if (!leanTrunk) {
    auto found = nodeMap.find("middle"), body = nodeMap.find("body");
    if (found == nodeMap.end())
      return;
    leanTrunk = found->second;
    if (body != nodeMap.end() && leanTrunk->GetParent() == body->second.get())
      leanBody = body->second;
  }
  const unsigned long now_ms = match->GetPreviousPutTime_ms();
  const Vector3 pos = humanoidNode->GetDerivedPosition().Get2D();
  const bool continuous = leanHasPrev && now_ms > leanPrevious_ms && now_ms - leanPrevious_ms < 250 &&
                          (pos - leanPrevPos).GetLength() < 3.f;
  float dt = 0.f;
  if (!continuous) {
    if (now_ms != leanPrevious_ms || !leanHasPrev) {
      leanVel = Vector3(0);
      leanPrevVel = Vector3(0);
      leanAcc = Vector3(0);
      leanPitch = leanRoll = 0.f;
    }
  } else {
    dt = (now_ms - leanPrevious_ms) * 0.001f;
    const Vector3 rawVel = (pos - leanPrevPos) / dt;
    leanVel = leanVel + (rawVel - leanVel) * std::min(1.0f, dt / 0.15f);
    const Vector3 rawAcc = (leanVel - leanPrevVel) / dt;
    leanAcc = leanAcc + (rawAcc - leanAcc) * std::min(1.0f, dt / 0.20f);
    leanPrevVel = leanVel;
  }
  leanHasPrev = true;
  leanPrevious_ms = now_ms;
  leanPrevPos = pos;

  // 2027.60: the whole body leans, from the feet, as one who runs a curve or brakes has to: by half
  // of what the pull asks for (the clips have the other part), the trunk a little more. It comes and
  // goes softly, also when a kick or a tackle begins (their clips keep their own trunk).
  const Animation* anim = fetchedbuf_animApplyBuffer.anim;
  const std::string& type = anim ? anim->GetAnimType() : std::string();
  const bool runs = type == "movement" || type == "ballcontrol";
  const float speed = leanVel.GetLength();
  float wantPitch = 0.f, wantRoll = 0.f;
  if (runs && speed > 1.f) {
    const Vector3 forward = leanVel / speed;
    const Vector3 lateral(-forward.coords[1], forward.coords[0], 0);  // left of travel
    const float ramp = std::min(1.0f, (speed - 1.0f) / 2.0f);
    wantPitch = clamp(leanAcc.GetDotProduct(forward) * .034f, -.13f, .20f) * ramp;
    wantRoll = clamp(leanAcc.GetDotProduct(lateral) * .046f, -.27f, .27f) * ramp;
    leanForward = forward;
  }
  const float follow = dt > 0.f ? std::min(1.f, dt / .09f) : 0.f;
  leanPitch += (wantPitch - leanPitch) * follow;
  leanRoll += (wantRoll - leanRoll) * follow;
  if (std::fabs(leanPitch) + std::fabs(leanRoll) < .003f)
    return;
  const Vector3 lateral(-leanForward.coords[1], leanForward.coords[0], 0);
  const auto lean = [&](float share) {
    Quaternion pitchRot, rollRot;
    pitchRot.SetAngleAxis(leanPitch * share, lateral);
    rollRot.SetAngleAxis(-leanRoll * share, leanForward);
    return pitchRot * rollRot;
  };
  const auto turn = [](Node* node, const Quaternion& q) {
    const Quaternion world = node->GetDerivedRotation(), parent = node->GetParent()->GetDerivedRotation();
    node->SetRotation((parent.GetInverse() * (q * world)).GetNormalized(), false);
  };
  const float ofBody = leanBody ? .6f : 0.f;
  if (leanBody) {
    // About the turf under him, so that the feet stay and the hips go into the curve.
    const Quaternion q = lean(ofBody);
    const Vector3 hips = leanBody->GetDerivedPosition();
    const Vector3 ground(hips.coords[0], hips.coords[1], 0.f);
    const Vector3 to = ground + q * (hips - ground) - hips;
    leanBody->SetPosition(leanBody->GetPosition() +
                              leanBody->GetParent()->GetDerivedRotation().GetInverse() * to, false);
    turn(leanBody.get(), q);
    leanBody->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
  }
  turn(leanTrunk.get(), lean(1.f - ofBody));
  humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
}

void HumanoidBase::ApplyKickShape() {
  static const bool enabled = GetConfiguration()->GetBool("kick_shape", true);
  if (!enabled)
    return;
  const Animation* anim = fetchedbuf_animApplyBuffer.anim;
  if (!anim)
    return;
  // Motion-captured kicks (tools/mocap) already have a real backswing and follow-through.
  // Only a cannon (2027.56) adds a bigger swing to them.
  const bool recorded = anim->GetVariable("ufg_mocap") == "1";
  const float force =
      fetchedbuf_animApplyBuffer.kickForce - (recorded ? 1.f : 0.f);
  if (force < .01f) {
    kickAnim = nullptr;
    return;
  }
  const std::string& type = anim->GetAnimType();
  float back = 0, knee = 0, follow = 0, trunk = 0, arm = 0;
  if (type == "shot") {
    back = .34f; knee = .55f; follow = .40f; trunk = .05f; arm = .55f;
  } else if (type == "highpass" || type == "longpass") {
    back = .30f; knee = .45f; follow = .50f; trunk = -.13f; arm = .60f;
  } else if (type == "shortpass") {
    back = .12f; knee = .20f; follow = .18f; trunk = 0; arm = .18f;
  } else {
    kickAnim = nullptr;
    return;
  }
  back *= force;
  knee *= std::min(force, 1.35f);
  follow *= force;
  arm *= std::min(force, 1.4f);
  if (anim != kickAnim) {
    kickAnim = anim;
    kickSide = -1;
  }
  const int touch = atoi(anim->GetVariable("touchframe").c_str());
  if (touch <= 0)
    return;
  const float d = float(fetchedbuf_animApplyBuffer.frameNum - touch);
  if (d < -12.f || d > 25.f)
    return;
  if (!kickNodes[0]) {
    const char* names[9] = {"left_thigh", "right_thigh", "left_knee", "right_knee",
                            "left_shoulder", "right_shoulder", "middle", "left_ankle", "right_ankle"};
    for (int i = 0; i < 9; i++) {
      auto found = nodeMap.find(names[i]);
      if (found == nodeMap.end())
        return;
      kickNodes[i] = found->second;
    }
  }
  const Vector3 root = humanoidNode->GetDerivedPosition();
  if (kickSide < 0) {
    // The kicking foot is the one lifted off the turf in the backswing.
    const float lz = kickNodes[7]->GetDerivedPosition().coords[2] - root.coords[2];
    const float rz = kickNodes[8]->GetDerivedPosition().coords[2] - root.coords[2];
    if (std::fabs(lz - rz) < .02f && d < -4.f)
      return;  // not decided yet
    kickSide = lz > rz ? 0 : 1;
  }
  Vector3 forward = kickNodes[6]->GetDerivedRotation() * Vector3(0, -1, 0);
  forward.coords[2] = 0;
  forward.Normalize(Vector3(0, -1, 0));
  const Vector3 lateral(-forward.coords[1], forward.coords[0], 0);
  auto rotateWorld = [&](Node* node, const Vector3& axis, float angle) {
    if (std::fabs(angle) < 1e-4f)
      return;
    Quaternion q;
    q.SetAngleAxis(angle, axis);
    const Quaternion world = node->GetDerivedRotation();
    node->SetRotation((node->GetParent()->GetDerivedRotation().GetInverse() * (q * world)).GetNormalized(),
                      false);
    humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
  };
  const float pi_ = 3.14159265f;
  // Backswing (-12..0): leg drawn back, heel up; strike at 0; follow-through (0..25).
  const float swing = d < 0 ? std::sin(pi_ * (d + 12.f) / 12.f) : 0.f;
  const float through = d >= 0 ? std::pow(std::sin(pi_ * d / 25.f), .8f) : 0.f;
  const float whole = std::sin(pi_ * (d + 12.f) / 37.f);
  Node* thigh = kickNodes[kickSide].get();
  Node* shin = kickNodes[2 + kickSide].get();
  Node* supportShin = kickNodes[2 + (1 - kickSide)].get();
  rotateWorld(thigh, lateral, back * swing - follow * through);
  rotateWorld(shin, lateral, knee * swing + .22f * follow * through);
  rotateWorld(supportShin, lateral, .14f * whole);
  // Opposite arm out for balance (+ about forward = towards the left).
  Node* arm_ = kickNodes[4 + (1 - kickSide)].get();
  rotateWorld(arm_, forward, (kickSide == 1 ? 1.f : -1.f) * arm * whole);
  // Lofted balls: lean back through contact; shots: over the ball.
  rotateWorld(kickNodes[6].get(), lateral, trunk * std::sin(pi_ * std::clamp((d + 6.f) / 22.f, 0.f, 1.f)));
}

void HumanoidBase::ApplyBodyLife() {
  static const bool enabled = GetConfiguration()->GetBool("body_life", true);
  if (!enabled)
    return;
  if (!lifeNodes[0]) {
    const char* names[6] = {"middle",     "left_shoulder", "right_shoulder",
                            "left_elbow", "right_elbow",   "neck"};
    for (int i = 0; i < 6; i++) {
      auto found = nodeMap.find(names[i]);
      if (found == nodeMap.end())
        return;
      lifeNodes[i] = found->second;
    }
  }
  const unsigned long now_ms = match->GetPreviousPutTime_ms();
  const float dt = now_ms > lifePrevious_ms && now_ms - lifePrevious_ms < 250
                       ? (now_ms - lifePrevious_ms) * 0.001f
                       : 0.f;
  lifePrevious_ms = now_ms;

  const Animation* anim = fetchedbuf_animApplyBuffer.anim;
  const std::string& type = anim ? anim->GetAnimType() : std::string();
  const bool locomotion = type == "movement" || type == "ballcontrol" || type == "trap";
  // Fade in/out over ~150 ms so kicks, tackles and dives keep their authored arms.
  const float follow = dt > 0.f ? std::min(1.f, dt / 0.15f) : 1.f;
  const float speed = leanVel.GetLength();
  const float runBlend = locomotion ? 1.f : 0.f;

  Node* trunk = lifeNodes[0].get();
  Vector3 forward = trunk->GetDerivedRotation() * Vector3(0, -1, 0);
  forward.coords[2] = 0;
  forward.Normalize(Vector3(0, -1, 0));
  const Vector3 lateral(-forward.coords[1], forward.coords[0], 0);

  // 2027.55 breathing, weight shift, glances and small gestures while (nearly) standing
  // (playeridle.hpp). Each player has his own rhythm; tired players breathe deeper and faster.
  // The feet stay where they are: ApplyFootIK runs after this.
  const float wantIdle = locomotion ? 1.f - clamp((speed - 0.35f) / 1.1f, 0.f, 1.f) : 0.f;
  lifeIdle += (wantIdle - lifeIdle) * (dt > 0.f ? std::min(1.f, dt / 0.35f) : 1.f);
  float idleElbow[2] = {0.f, 0.f};
  if (lifeIdle > 0.01f) {
#ifdef __ANDROID__
    const bool beforeKickOff = match->IsMobilePreMatchPresentationActive();
#else
    const bool beforeKickOff = false;
#endif
    const float tired = 1.f - clamp(player->GetFatigueFactorInv(), 0.f, 1.f);
    ufg::IdlePose idle =
        ufg::SampleIdle(unsigned(player->GetID()) * 97u + 13u, now_ms * 0.001, tired,
                        beforeKickOff ? 1.f : 0.f);
#ifdef __ANDROID__
    // In his close-up the star of the team turns his eyes to the lens.
    unsigned long heroTime = 0;
    int heroSide = 0;
    if (beforeKickOff && match->GetIntroHero(heroTime, heroSide) == player) {
      const float t = heroTime * .001f;
      const float w = .92f * ufg::IdleSmooth((t - .55f) / .75f);
      const float lens = (heroSide == 0 ? 1.f : -1.f) * (.72f - .34f * t / (ufg::kHeroShot_ms * .001f));
      idle.headYaw += (lens * .88f - idle.headYaw) * w;
      idle.headPitch += (-.02f + .05f * ufg::IdleSmooth((t - 1.9f) / .35f) *
                                      ufg::IdleSmooth((2.45f - t) / .4f) - idle.headPitch) * w;
      idle.headRoll *= 1.f - .8f * w;
    }
#endif
    const Vector3 up(0, 0, 1);
    const float k = lifeIdle;
    // Turns a node about an axis of the world.
    const auto turn = [](Spatial* node, float angle, const Vector3& axis) {
      Quaternion q;
      q.SetAngleAxis(angle, axis);
      const Quaternion world = node->GetDerivedRotation();
      node->SetRotation(
          (node->GetParent()->GetDerivedRotation().GetInverse() * (q * world)).GetNormalized(),
          false);
      node->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
    };
    const auto shift = [](Spatial* node, const Vector3& offset) {
      node->SetPosition(node->GetPosition() +
                            node->GetParent()->GetDerivedRotation().GetInverse() * offset,
                        false);
      node->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
    };
    Spatial* pelvis = trunk->GetParent();
    if (pelvis && pelvis != humanoidNode.get()) {
      shift(pelvis, lateral * (idle.hip * k) - up * (idle.drop * k));
      turn(pelvis, idle.hipRoll * k, forward);
    }
    turn(trunk, idle.trunkPitch * k, lateral);
    turn(trunk, idle.trunkRoll * k, forward);
    turn(trunk, idle.trunkYaw * k, up);
    for (int side = 0; side < 2; side++) {
      Node* shoulder = lifeNodes[1 + side].get();
      const float outward = side == 0 ? 1.f : -1.f;
      shift(shoulder, up * (idle.shrug * k));
      turn(shoulder, -outward * idle.armOut[side] * k, forward);
      turn(shoulder, -idle.armSwing[side] * k, lateral);
      idleElbow[side] = idle.elbow[side] * k;
    }
    Node* neck = lifeNodes[5].get();
    turn(neck, idle.headRoll * k - .6f * idle.trunkRoll * k, forward);
    turn(neck, (idle.headPitch - .8f * idle.trunkPitch) * k, lateral);
    turn(neck, idle.headYaw * k, up);
  }

  // Elbow flex: ~20 deg standing, ~55 deg jogging, ~85 deg sprinting. Only the part the
  // clip lacks is added (measured against the clip's own elbow angle), so already bent
  // arms are untouched; the forearm swings towards the body front, as a runner's does.
  const float targetFlex =
      (0.35f + 1.13f * clamp(speed / sprintVelocity, 0.f, 1.f)) * runBlend;
  for (int side = 0; side < 2; side++) {
    Node* shoulder = lifeNodes[1 + side].get();
    Node* elbow = lifeNodes[3 + side].get();
    const Vector3 upper = (elbow->GetDerivedPosition() - shoulder->GetDerivedPosition()).GetNormalized(Vector3(0, 0, -1));
    const Quaternion world = elbow->GetDerivedRotation();
    const Vector3 fore = (world * Vector3(0, 0, -1)).GetNormalized(Vector3(0, 0, -1));
    const float current = std::acos(clamp(upper.GetDotProduct(fore), -1.f, 1.f));
    const float wanted = clamp(targetFlex - current, 0.f, 0.9f) + idleElbow[side];
    lifeElbowFlex[side] += (wanted - lifeElbowFlex[side]) * follow;
    if (lifeElbowFlex[side] < 0.005f)
      continue;
    Vector3 axis = fore.GetCrossProduct(forward);
    if (axis.GetLength() < 0.05f)
      axis = lateral;  // forearm already points forward/back: bend in the sagittal plane
    axis.Normalize(lateral);
    Quaternion bend;
    bend.SetAngleAxis(lifeElbowFlex[side], axis);
    elbow->SetRotation(
        (elbow->GetParent()->GetDerivedRotation().GetInverse() * (bend * world)).GetNormalized(),
        false);
  }
  humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
}

void HumanoidBase::ApplyHeadLook() {
  // The neck turns to the ball to the side with the clip (Humanoid::CalculateGeomOffsets); this is the
  // way up: 2027.60 he follows a cross or a high clearance with his head.
  static const bool enabled = GetConfiguration()->GetBool("look_up", true);
  if (!enabled)
    return;
  if (!lookNeck) {
    auto found = nodeMap.find("neck");
    if (found == nodeMap.end())
      return;
    lookNeck = found->second;
  }
  const unsigned long now_ms = match->GetPreviousPutTime_ms();
  const float dt = now_ms > lookPrevious_ms && now_ms - lookPrevious_ms < 250
                       ? (now_ms - lookPrevious_ms) * .001f : 0.f;
  lookPrevious_ms = now_ms;
  // Clips whose head motion is the point (celebrations, dives, falls) keep it.
  const Animation* anim = fetchedbuf_animApplyBuffer.anim;
  const std::string& type = anim ? anim->GetAnimType() : std::string();
  float want = 0.f;
  if (type == "movement" && match->IsInPlay() && !match->GetBallRetainer()) {
    const Vector3 to = match->GetBall()->Predict(0) - (lookNeck->GetDerivedPosition() + Vector3(0, 0, .12f));
    const float away = to.Get2D().GetLength();
    if (to.coords[2] > .3f && away < 45.f)
      want = clamp(std::atan2(to.coords[2], std::max(away, 1.5f)) * .85f, 0.f, .62f);
  }
  lookUp += (want - lookUp) * (dt > 0.f ? std::min(1.f, dt / .22f) : 0.f);
  if (lookUp < .01f)
    return;
  const Quaternion world = lookNeck->GetDerivedRotation();
  Vector3 forward = world * Vector3(0, -1, 0);
  const float already = std::asin(clamp(forward.coords[2], -1.f, 1.f));  // the clip may look up itself
  const float more = std::min(lookUp, lookUp - already);
  forward = forward.Get2D().GetNormalized(Vector3(0, -1, 0));
  if (more < .01f)
    return;
  Quaternion up;
  up.SetAngleAxis(-more, Vector3(-forward.coords[1], forward.coords[0], 0));
  lookNeck->SetRotation((lookNeck->GetParent()->GetDerivedRotation().GetInverse() * (up * world)).GetNormalized(), false);
  humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
}

void HumanoidBase::SplashFrom(const Vector3& place, float least) {
#ifdef __ANDROID__
  const float rain = ufg::rainIntensity.load();
  const float speed = leanVel.Get2D().GetLength();
  const float water = ufg::wet::Water(place.coords[0], place.coords[1], rain);
  if (speed < 2.f && water < .1f)
    return;
  ufg::wet::Splash splash;
  splash.x = place.coords[0];
  splash.y = place.coords[1];
  splash.z = .03f;
  splash.vx = leanVel.coords[0] * .32f;
  splash.vy = leanVel.coords[1] * .32f;
  splash.strength = clamp((least + .055f * std::max(0.f, speed - 2.f)) * (.4f + .6f * rain) + .45f * water, 0.f, 1.f);
  splash.vz = .6f + 1.3f * splash.strength;
  splash.at = ufg::crowdTimeSeconds.load();
  ufg::wet::splashes.Add(splash);
#else
  (void)place;
  (void)least;
#endif
}

void HumanoidBase::ApplyFootIK() {
  static const bool enabled = GetConfiguration()->GetBool("foot_ik", true);
  const ufg::footik::FootLockParams params;

  const unsigned long now_ms = match->GetPreviousPutTime_ms();
  const long delta_ms = footIkHasTime ? long(now_ms) - long(footIkPreviousTime_ms) : 0;
  const bool discontinuity = !footIkHasTime || delta_ms < 0 || delta_ms > 250;
  footIkHasTime = true;
  footIkPreviousTime_ms = now_ms;
  const float dt_ms = discontinuity ? 0.0f : float(delta_ms);

  if (fetchedbuf_animApplyBuffer.anim != footIkAnim) {
    footIkAnim = fetchedbuf_animApplyBuffer.anim;
    footIkAnimAllowed = footIkAnim && FootIkAllowedFor(footIkAnim->GetAnimType());
  }

  static const char* const names[2][3] = {{"left_thigh", "left_knee", "left_ankle"},
                                          {"right_thigh", "right_knee", "right_ankle"}};
  bool changed = false;
  for (int side = 0; side < 2; side++) {
    auto& nodes = footIkNodes[side];
    if (!nodes[0]) {
      for (int j = 0; j < 3; j++) {
        auto found = nodeMap.find(names[side][j]);
        if (found == nodeMap.end())
          return;  // not a standard player skeleton
        nodes[j] = found->second;
      }
    }
    ufg::footik::FootLock& lock = footLocks[side];
    if (discontinuity)
      lock.Reset();

    const Vector3 hip = nodes[0]->GetDerivedPosition();
    const Vector3 knee = nodes[1]->GetDerivedPosition();
    const Vector3 ankle = nodes[2]->GetDerivedPosition();
    const int plantsBefore = lock.plants, driftBefore = lock.driftReleases;
    const Vector3 target =
        ufg::footik::UpdateFootLock(lock, ankle, enabled && footIkAnimAllowed, dt_ms, params);
#ifdef __ANDROID__
    if (lock.plants != plantsBefore && ufg::rainIntensity.load() > .05f)
      SplashFrom(ankle, .10f);  // 2027.60: every step on a wet pitch throws up a little water
#endif
    if (footSlideReport.enabled &&
        (lock.plants != plantsBefore || lock.driftReleases != driftBefore)) {
      std::lock_guard<std::mutex> guard(footSlideReport.mutex);
      footSlideReport.plants += lock.plants - plantsBefore;
      footSlideReport.driftReleases += lock.driftReleases - driftBefore;
    }
    Vector3 safeTarget = target;
    // Boots stay above the turf. 2027.56: also when the foot is not locked - between two clips the
    // hips sank up to 7 cm lower than the legs were bent, and a boot disappeared in the grass.
    if (footIkAnimAllowed || (target - ankle).GetLength() >= 0.001f)
      safeTarget.coords[2] = std::max(safeTarget.coords[2], 0.085f);
    if ((safeTarget - ankle).GetLength() < 0.001f)
      continue;

    const Vector3 forward = Quaternion(nodes[0]->GetDerivedRotation()) * Vector3(0, -1, 0);
    const auto solved = ufg::footik::SolveTwoBone(hip, knee, ankle, safeTarget, forward);
    const Quaternion thighWorld = nodes[0]->GetDerivedRotation();
    const Quaternion kneeWorld = nodes[1]->GetDerivedRotation();
    const Quaternion ankleWorld = nodes[2]->GetDerivedRotation();
    const Quaternion swingThigh = ufg::footik::RotationBetween(knee - hip, solved.knee - hip);
    const Quaternion newThighWorld = (swingThigh * thighWorld).GetNormalized();
    const Quaternion swingKnee =
        ufg::footik::RotationBetween(swingThigh * (ankle - knee), solved.ankle - solved.knee);
    const Quaternion newKneeWorld = (swingKnee * swingThigh * kneeWorld).GetNormalized();

    const Quaternion parentWorld = nodes[0]->GetParent()->GetDerivedRotation();
    nodes[0]->SetRotation((parentWorld.GetInverse() * newThighWorld).GetNormalized(), false);
    nodes[1]->SetRotation((newThighWorld.GetInverse() * newKneeWorld).GetNormalized(), false);
    // The foot keeps the clip's world orientation (heel/toe roll).
    nodes[2]->SetRotation((newKneeWorld.GetInverse() * ankleWorld).GetNormalized(), false);
    changed = true;
  }
#ifdef __ANDROID__
  // Donor boot meshes carry a nose-up bind-pose tilt (~13.7 deg on most models,
  // plus ~4.8 deg in the idle clip), so toes point skyward when standing on the pitch.
  // Level the planted/presentation boot sole gently onto the turf (render-only).
  const std::string bootAnimType = fetchedbuf_animApplyBuffer.anim ? fetchedbuf_animApplyBuffer.anim->GetAnimType() : "";
  const bool bootLevelAllowed = bootAnimType != "sliding" && bootAnimType != "trip";
  if (!bootLevelAllowed && ufg::rainIntensity.load() > .05f && now_ms >= slideSpray_ms + 40) {
    slideSpray_ms = now_ms;  // 2027.60: a man who slides ploughs through the water
    if (leanVel.Get2D().GetLength() > 1.6f)
      SplashFrom(humanoidNode->GetDerivedPosition() + leanVel.Get2D() * .05f, .45f);
  }
  if (donorBody && bootLevelAllowed) {
    const bool inIntro = match && match->IsMobilePreMatchPresentationActive();
    for (int side = 0; side < 2; side++) {
      Node* ankleNode = footIkNodes[side][2].get();
      Node* kneeNode = footIkNodes[side][1].get();
      if (!ankleNode || !kneeNode)
        continue;
      const float z = ankleNode->GetDerivedPosition().coords[2];
      const float groundW = clamp((0.24f - z) / 0.07f, 0.0f, 1.0f);
      const float w = inIntro ? std::max(groundW, 0.95f)
                              : (footLocks[side].contact ? std::max(groundW, footLocks[side].weight)
                                                         : groundW * 0.85f);
      if (w < 0.02f)
        continue;
      const Quaternion ankleWorld = ankleNode->GetDerivedRotation();
      const Vector3 fwd = ankleWorld * Vector3(0.0f, -1.0f, 0.0f);
      const float currentPitch = std::asin(clamp(fwd.coords[2], -1.0f, 1.0f));
      const float targetPitch = -donorBootSoleTiltRad;  // exact per-model boot sole tilt
      const float delta = clamp(currentPitch - targetPitch, 0.0f, 0.36f) * w;
      if (delta > 0.004f) {
        Quaternion levelDown;
        levelDown.SetAngleAxis(delta, Vector3(1.0f, 0.0f, 0.0f));
        const Quaternion newAnkleWorld = (ankleWorld * levelDown).GetNormalized();
        const Quaternion kneeWorld = kneeNode->GetDerivedRotation();
        ankleNode->SetRotation((kneeWorld.GetInverse() * newAnkleWorld).GetNormalized(), false);
        changed = true;
      }
    }
  }
#endif
  if (changed)
    humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);

  if (footSlideReport.enabled) {
    std::lock_guard<std::mutex> guard(footSlideReport.mutex);
    for (int side = 0; side < 2; side++) {
      if (!footIkNodes[side][2])
        continue;
      const Vector3 shown = footIkNodes[side][2]->GetDerivedPosition();
      if (!discontinuity && dt_ms > 0)
        footSlideReport.metrics.Add(footIkDisplayedAnkle[side], shown, dt_ms,
                                    footLocks[side].contact);
      if (!discontinuity && dt_ms > 0 && footIkAnim &&
          (footIkAnim->GetAnimType() == "movement" || footIkAnim->GetAnimType() == "shot")) {
        const bool mocap = footIkAnim->GetVariable("ufg_mocap") == "1";
        auto& bucket = footIkAnim->GetAnimType() == "shot"
                           ? (mocap ? footSlideReport.mocapShot : footSlideReport.engineShot)
                           : (mocap ? footSlideReport.mocapMovement : footSlideReport.engineMovement);
        bucket.Add(footIkDisplayedAnkle[side], shown, dt_ms, footLocks[side].contact);
      }
        if (footLocks[side].contact) {
          const auto& lock = footLocks[side];
          const int state = lock.weight >= 1.0f ? 2 : (lock.weight > 0.0f ? 1 : 0);
          footSlideReport.metrics.AddState(state, dt_ms,
                                           (shown - footIkDisplayedAnkle[side]).Get2D().GetLength(),
                                           lock.lastAnimSpeed);
        }
      footIkDisplayedAnkle[side] = shown;
    }
  }
}

namespace {
// UFG_ANIM_USAGE=1: at exit, how often each touch clip (shots, passes, traps...) was chosen.
struct AnimUsageReport {
  std::map<std::string, long> counts;
  std::mutex mutex;
  const bool enabled = std::getenv("UFG_ANIM_USAGE") != nullptr;
  ~AnimUsageReport() {
    if (!enabled)
      return;
    for (const auto& [name, count] : counts)
      std::printf("[anim-usage] %6ld %s\n", count, name.c_str());
  }
};
AnimUsageReport animUsageReport;
}  // namespace

void HumanoidBase::CountAnimUsage(const Animation* anim) {
  // Movement clips are counted only when motion-captured (ufg_mocap), the rest is noise.
  if (!animUsageReport.enabled || !anim ||
      (anim->GetAnimType() == "movement" && anim->GetVariable("ufg_mocap") != "1"))
    return;
  std::lock_guard<std::mutex> guard(animUsageReport.mutex);
  animUsageReport.counts[anim->GetAnimType() + " " + anim->GetName()]++;
}

namespace {
struct StrikeReport {
  ufg::footik::StrikeMetrics metrics;
  std::mutex mutex;
  const bool enabled = std::getenv("UFG_FOOT_METRICS") != nullptr;
  ~StrikeReport() {
    if (!enabled || !metrics.touches)
      return;
    std::printf("[strike-metrics] touches %ld, foot-ball error at the touch: before %.1f cm "
                "(%.0f%% > 10 cm), after %.1f cm (%.0f%% > 10 cm)\n",
                metrics.touches, 100.0 * metrics.before / metrics.touches,
                100.0 * metrics.beforeOver10 / metrics.touches,
                100.0 * metrics.after / metrics.touches,
                100.0 * metrics.afterOver10 / metrics.touches);
    if (metrics.speedSamples)
      std::printf("[strike-metrics] speed added to the ankle: mean %.2f m/s, max %.2f m/s, "
                  "%.1f%% of frames > 3 m/s (%ld frames)\n",
                  metrics.speedSum / metrics.speedSamples, metrics.speedMax,
                  100.0 * metrics.speedOver3 / metrics.speedSamples, metrics.speedSamples);
  }
};
StrikeReport strikeReport;
}  // namespace

// 2027.12 strike IK. A touch clip stores the ball position at its touch frame; the simulation
// steers the player so that point meets the ball, with some error, so on screen the boot
// swings past the ball. Around the touch, the kicking leg is bent (two-bone IK) by the
// remaining offset between the real ball and the clip's ball. Render-only: physics, the touch
// itself and the AI are unchanged. Feet only: hand saves, headers and chest traps keep the clip.
void HumanoidBase::ApplyStrikeIK() {
  static const bool enabled = GetConfiguration()->GetBool("strike_ik", true);
  Animation* anim = fetchedbuf_animApplyBuffer.anim;
  if (!anim || !footIkNodes[0][0] || !footIkNodes[1][0])
    return;
  if (anim != strikeAnim) {
    strikeAnim = anim;
    strikeSide = -1;
    strikeTouch = -1;
    strikeMeasured = false;
    const std::string& type = anim->GetAnimType();
    auto extension =
        std::static_pointer_cast<FootballAnimationExtension>(anim->GetExtension("football"));
    Vector3 ball;
    int touch = -1;
    if (type == "movement" || type == "deflect" || type == "trip" || type == "special" ||
        type == "celebration" || !extension || !extension->GetFirstTouch(ball, touch) ||
        ball.coords[2] > .45f)
      return;
    // Kicking foot: the ankle nearest to the ball at the touch, by forward kinematics of the
    // clip itself (the live pose may still be mid-blend from the previous clip).
    Quaternion q;
    Vector3 root;
    anim->GetKeyFrame("player", touch, q, root);
    Quaternion bodyRot;
    Vector3 dummy;
    anim->GetKeyFrame("body", touch, bodyRot, dummy);
    const Vector3 body = root + nodeMap.find("body")->second->GetPosition();
    static const char* const legNames[2][3] = {{"left_thigh", "left_knee", "left_ankle"},
                                               {"right_thigh", "right_knee", "right_ankle"}};
    float best = 1e9f;
    for (int side = 0; side < 2; side++) {
      Quaternion world = bodyRot;
      Vector3 position = body;
      for (int j = 0; j < 3; j++) {
        Node* node = footIkNodes[side][j].get();
        Quaternion local;
        anim->GetKeyFrame(legNames[side][j], touch, local, dummy);
        position = position + world * node->GetPosition();
        world = world * local;
      }
      const float distance = (position - ball).GetLength();
      if (distance < best) {
        best = distance;
        strikeSide = side;
      }
    }
    strikeTouch = touch;
    // 2027.55: relative to the player at the touch. The clip's ball includes the way he has
    // travelled in the clip, and so does animApplyBuffer.position: it was counted twice, the
    // offset grew past the limit and a running strike was never corrected.
    strikeBallAnim = ball - root.Get2D();
    strikeOffset = Vector3(0);
    strikePrevious_ms = 0;
  }
  if (strikeSide < 0)
    return;
  const int frame = fetchedbuf_animApplyBuffer.frameNum;
  const float weight = ufg::footik::StrikeWeight(float(frame - strikeTouch));
  if (weight <= 0.f) {
    strikeApplied = Vector3(0);
    strikePrevious_ms = 0;
    return;
  }
  // Where the clip wants the ball, and where the ball really is at the touch moment.
  Vector3 expected = strikeBallAnim;
  expected.Rotate2D(fetchedbuf_animApplyBuffer.orientation);
  expected += fetchedbuf_animApplyBuffer.position;
  const unsigned long touchTime_ms =
      fetchedbuf_animApplyBuffer.snapshotTime_ms + std::max(0, strikeTouch - frame) * 10;
  const Vector3 ball = match->GetBall()->GetSnapshotPosition(touchTime_ms);
  // Before the touch the ball's position at the touch is only known as the snapshots arrive,
  // so the raw offset can jump; ease towards it (~60 ms) to keep the leg from snapping.
  const unsigned long now_ms = match->GetPreviousPutTime_ms();
  const float dt_ms = strikePrevious_ms && now_ms > strikePrevious_ms && now_ms - strikePrevious_ms < 100
                          ? float(now_ms - strikePrevious_ms) : 0.f;
  const Vector3 wanted = ufg::footik::LimitStrikeOffset(ball - expected);
  strikeOffset = dt_ms > 0.f ? strikeOffset + (wanted - strikeOffset) * std::min(1.f, dt_ms / 60.f)
                             : wanted;
  strikePrevious_ms = now_ms;
  const Vector3 offset = strikeOffset;
  if (strikeReport.enabled && dt_ms > 0.f) {
    const Vector3 applied = offset * weight;
    std::lock_guard<std::mutex> guard(strikeReport.mutex);
    strikeReport.metrics.AddSpeed((applied - strikeApplied).GetLength() / (dt_ms * .001f));
    strikeApplied = applied;
  } else {
    strikeApplied = offset * weight;
  }

  auto& nodes = footIkNodes[strikeSide];
  const Vector3 hip = nodes[0]->GetDerivedPosition();
  const Vector3 knee = nodes[1]->GetDerivedPosition();
  const Vector3 ankle = nodes[2]->GetDerivedPosition();
  Vector3 reached = ankle;
  if (enabled && offset.GetLength() > .005f) {
    const Vector3 forward = Quaternion(nodes[0]->GetDerivedRotation()) * Vector3(0, -1, 0);
    Vector3 strikeTarget = ankle + offset * weight;
    if (strikeTarget.coords[2] < 0.085f) strikeTarget.coords[2] = 0.085f;  // keep kicking boot above turf
    const auto solved = ufg::footik::SolveTwoBone(hip, knee, ankle, strikeTarget, forward);
    const Quaternion thighWorld = nodes[0]->GetDerivedRotation();
    const Quaternion kneeWorld = nodes[1]->GetDerivedRotation();
    const Quaternion ankleWorld = nodes[2]->GetDerivedRotation();
    const Quaternion swingThigh = ufg::footik::RotationBetween(knee - hip, solved.knee - hip);
    const Quaternion newThighWorld = (swingThigh * thighWorld).GetNormalized();
    const Quaternion swingKnee =
        ufg::footik::RotationBetween(swingThigh * (ankle - knee), solved.ankle - solved.knee);
    const Quaternion newKneeWorld = (swingKnee * swingThigh * kneeWorld).GetNormalized();
    const Quaternion parentWorld = nodes[0]->GetParent()->GetDerivedRotation();
    nodes[0]->SetRotation((parentWorld.GetInverse() * newThighWorld).GetNormalized(), false);
    nodes[1]->SetRotation((newThighWorld.GetInverse() * newKneeWorld).GetNormalized(), false);
    nodes[2]->SetRotation((newKneeWorld.GetInverse() * ankleWorld).GetNormalized(), false);
    humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
    reached = nodes[2]->GetDerivedPosition();
  }
  // Metric (UFG_FOOT_METRICS=1): at the first shown frame at/after the touch, how far the
  // boot is from where the clip's boot meets the ball, before and after the correction.
  if (strikeReport.enabled && !strikeMeasured && frame >= strikeTouch) {
    strikeMeasured = true;
    const Vector3 rawOffset = ball - expected;
    if (rawOffset.GetLength() < .45f) {
      std::lock_guard<std::mutex> guard(strikeReport.mutex);
      strikeReport.metrics.Add(rawOffset.GetLength(), (rawOffset - (reached - ankle)).GetLength());
    }
  }
}

namespace {
struct HandReachReport {
  long touches = 0;
  double before = 0, after = 0;
  std::mutex mutex;
  const bool enabled = std::getenv("UFG_KEEPER_DEBUG") != nullptr;
  ~HandReachReport() {
    if (enabled && touches)
      std::printf("[keeper-hands] %ld save touches: hand-ball %.1f cm without IK, %.1f cm with\n",
                  touches, 100.0 * before / touches, 100.0 * after / touches);
  }
};
HandReachReport handReachReport;
}  // namespace

// 2027.30 keeper hand IK. A save clip stores where the ball is at its touch frame; the
// simulation moves the keeper so that point meets the ball, but not fully (part of the move is
// discarded so the dive keeps its momentum, and the ball's height is only matched within
// ~25 cm), so the ball turned back before reaching the glove or hit the keeper's belly. Around
// the touch, the arm(s) the clip saves with are bent (two-bone IK, shoulder and elbow) by the
// remaining offset between the real ball and the clip's ball. Render-only, like ApplyStrikeIK.
void HumanoidBase::ApplyKeeperHandIK() {
  static const bool enabled = GetConfiguration()->GetBool("keeper_hand_ik", true);
  Animation* anim = fetchedbuf_animApplyBuffer.anim;
  if (!enabled || !anim)
    return;
  static const char* const armNames[2][2] = {{"left_shoulder", "left_elbow"},
                                             {"right_shoulder", "right_elbow"}};
  if (!handIkNodes[0][0]) {
    for (int side = 0; side < 2; side++)
      for (int j = 0; j < 2; j++) {
        auto found = nodeMap.find(armNames[side][j]);
        if (found == nodeMap.end())
          return;
        handIkNodes[side][j] = found->second;
      }
  }
  constexpr float forearm = .30f;  // elbow to the middle of the hand (as the held-ball code)
  if (anim != handIkAnim) {
    handIkAnim = anim;
    handIkTouch = -1;
    handIkUse[0] = handIkUse[1] = false;
    handIkPrevious_ms = 0;
    auto extension =
        std::static_pointer_cast<FootballAnimationExtension>(anim->GetExtension("football"));
    Vector3 ball;
    int touch = -1;
    if (anim->GetAnimType() != "deflect" || !extension || !extension->GetFirstTouch(ball, touch))
      return;
    // The saving hand(s): forward kinematics of the clip at its touch frame (body -> shoulder ->
    // elbow -> hand); every hand within 35 cm of the clip's ball, else the nearest one.
    Quaternion q;
    Vector3 root, dummy;
    anim->GetKeyFrame("player", touch, q, root);
    Quaternion bodyRot;
    anim->GetKeyFrame("body", touch, bodyRot, dummy);
    const auto bodyNode = nodeMap.find("body");
    if (bodyNode == nodeMap.end())
      return;
    float distance[2] = {1e9f, 1e9f};
    for (int side = 0; side < 2; side++) {
      std::vector<Node*> chain;
      for (Node* n = handIkNodes[side][1].get(); n && n != bodyNode->second.get();
           n = static_cast<Node*>(n->GetParent()))
        chain.insert(chain.begin(), n);
      if (chain.empty() || chain.front()->GetParent() != bodyNode->second.get())
        return;  // not the standard skeleton
      Quaternion world = bodyRot;
      Vector3 position = root + bodyNode->second->GetPosition();
      for (Node* n : chain) {
        Quaternion local;
        anim->GetKeyFrame(n->GetName(), touch, local, dummy);
        position = position + world * n->GetPosition();
        world = world * local;
      }
      const Vector3 hand = position + world * Vector3(0, 0, -forearm);
      distance[side] = (hand - ball).GetLength();
    }
    const int nearest = distance[0] <= distance[1] ? 0 : 1;
    for (int side = 0; side < 2; side++)
      handIkUse[side] = distance[side] < .35f || side == nearest;
    handIkTouch = touch;
    handIkMeasured = false;
    handIkBallAnim = ball - root.Get2D();  // 2027.55: see strikeBallAnim
    handIkOffset = Vector3(0);
  }
  if (handIkTouch < 0)
    return;
  const int frame = fetchedbuf_animApplyBuffer.frameNum;
  const float weight = ufg::footik::StrikeWeight(float(frame - handIkTouch), 14.f, 8.f);
  if (weight <= 0.f) {
    handIkPrevious_ms = 0;
    return;
  }
  Vector3 expected = handIkBallAnim;
  expected.Rotate2D(fetchedbuf_animApplyBuffer.orientation);
  expected += fetchedbuf_animApplyBuffer.position;
  const unsigned long touchTime_ms =
      fetchedbuf_animApplyBuffer.snapshotTime_ms + std::max(0, handIkTouch - frame) * 10;
  const Vector3 ball = match->GetBall()->GetSnapshotPosition(touchTime_ms);
  // Hands reach further than a leg, up and down too (a diving keeper stretches); beyond that
  // the simulation itself did not reach the ball and stretching would look worse.
  const Vector3 wanted = ufg::footik::LimitStrikeOffset(ball - expected, .45f, .75f, .40f);
  const unsigned long now_ms = match->GetPreviousPutTime_ms();
  const float dt_ms = handIkPrevious_ms && now_ms > handIkPrevious_ms && now_ms - handIkPrevious_ms < 100
                          ? float(now_ms - handIkPrevious_ms) : 0.f;
  handIkOffset = dt_ms > 0.f ? handIkOffset + (wanted - handIkOffset) * std::min(1.f, dt_ms / 50.f)
                             : wanted;
  handIkPrevious_ms = now_ms;
  const Vector3 offset = handIkOffset * weight;
  const bool correct = offset.GetLength() >= .005f;
  float before = 1e9f, after = 1e9f;
  for (int side = 0; side < 2; side++) {
    if (!handIkUse[side])
      continue;
    auto& nodes = handIkNodes[side];
    const Vector3 shoulder = nodes[0]->GetDerivedPosition();
    const Vector3 elbow = nodes[1]->GetDerivedPosition();
    const Quaternion shoulderWorld = nodes[0]->GetDerivedRotation();
    const Quaternion elbowWorld = nodes[1]->GetDerivedRotation();
    const Vector3 hand = elbow + elbowWorld * Vector3(0, 0, -forearm);
    before = std::min(before, (hand - ball).GetLength());
    if (!correct) {
      after = std::min(after, (hand - ball).GetLength());
      continue;
    }
    const Vector3 pole = shoulderWorld * Vector3(0, 1, 0);  // elbows bend backwards
    const auto solved = ufg::footik::SolveTwoBone(shoulder, elbow, hand, hand + offset, pole);
    const Quaternion swingShoulder = ufg::footik::RotationBetween(elbow - shoulder, solved.knee - shoulder);
    const Quaternion newShoulderWorld = (swingShoulder * shoulderWorld).GetNormalized();
    const Quaternion swingElbow =
        ufg::footik::RotationBetween(swingShoulder * (hand - elbow), solved.ankle - solved.knee);
    const Quaternion newElbowWorld = (swingElbow * swingShoulder * elbowWorld).GetNormalized();
    const Quaternion parentWorld = nodes[0]->GetParent()->GetDerivedRotation();
    nodes[0]->SetRotation((parentWorld.GetInverse() * newShoulderWorld).GetNormalized(), false);
    nodes[1]->SetRotation((newShoulderWorld.GetInverse() * newElbowWorld).GetNormalized(), false);
    humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
    const Vector3 reached =
        nodes[1]->GetDerivedPosition() + nodes[1]->GetDerivedRotation() * Vector3(0, 0, -forearm);
    after = std::min(after, (reached - ball).GetLength());
  }
  // UFG_KEEPER_DEBUG=1: at the first shown frame at/after the touch, the distance from the ball
  // to the nearest hand without and with the correction (printed at exit), once per clip.
  if (handReachReport.enabled && frame >= handIkTouch && !handIkMeasured && after < 1e8f &&
      before < .9f) {
    handIkMeasured = true;
    std::lock_guard<std::mutex> guard(handReachReport.mutex);
    handReachReport.touches++;
    handReachReport.before += before;
    handReachReport.after += after;
  }
}

// UFG_BREAK_RENDER_METHOD_BEGIN
void HumanoidBase::PutMobileBreakPresentation(int mode,unsigned long wallTime_ms){
#ifdef __ANDROID__
  if(mode!=breakRenderMode){
    if(breakRenderMode){
      for(const auto& saved:breakRenderSaved){saved.node->SetPosition(saved.position,false);saved.node->SetRotation(saved.rotation,false);}
      breakRenderSaved.clear();humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);UpdateFullbodyNodes();
    }
    breakRenderMode=mode;breakRenderStarted_ms=wallTime_ms;
    if(mode){
      breakRenderOrigin=humanoidNode->GetPosition();
      for(const auto& entry:nodeMap)breakRenderSaved.push_back({entry.second,entry.second->GetPosition(),entry.second->GetRotation()});
      breakWalk=breakIdle=nullptr;float walkScore=1e9f,idleScore=1e9f;
      for(auto* a:anims->GetAnimations()){
        if(a->GetAnimType()!="movement"||!a->GetVariable("incoming_special_state").empty()||!a->GetVariable("outgoing_special_state").empty()||a->GetEffectiveFrameCount()<2)continue;
        const float turn=std::fabs(a->GetOutgoingAngle())*5.f+std::fabs(a->GetIncomingBodyAngle())+std::fabs(a->GetOutgoingBodyAngle());
        float w=std::fabs(a->GetIncomingVelocity()-1.45f)+std::fabs(a->GetOutgoingVelocity()-1.45f)+turn;
        float i=a->GetIncomingVelocity()+a->GetOutgoingVelocity()+turn;
        if(w<walkScore){walkScore=w;breakWalk=a;}if(i<idleScore){idleScore=i;breakIdle=a;}
      }
    }
  }
  if(!mode||!breakIdle||!breakWalk)return;
  const float seconds=float(wallTime_ms-breakRenderStarted_ms)*.001f;
  const ufg::BreakPose pose=ufg::BreakPresentationPose(mode,player->GetID(),breakRenderOrigin,seconds);
  Animation* clip=pose.walk?breakWalk:breakIdle;
  const unsigned long cycle=unsigned(clip->GetEffectiveFrameCount())*10;
  const unsigned long phase=(wallTime_ms-breakRenderStarted_ms+unsigned(player->GetID())*137u)%cycle;
  // Render sampling only. Never replace currentAnim, its frame or root motion,
  // and never call player Process/ResetPosition/contacts during a break.
  clip->Apply(nodeMap,int(phase/10),int(phase%10),false,1.f,pose.position,pose.angle,emptyOffsets,nullptr,10,true,false);
  const float blend=std::min(1.f,seconds/.35f);
  if(blend<1)for(const auto& saved:breakRenderSaved){
    auto rotation=saved.rotation;auto target=saved.node->GetRotation();rotation.MakeSameNeighborhood(target);
    saved.node->SetRotation(rotation.GetSlerped(blend,target),false);
    if(saved.node!=humanoidNode)saved.node->SetPosition(saved.position*(1-blend)+saved.node->GetPosition()*blend,false);
  }
  humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);UpdateFullbodyNodes();
#endif
}
// UFG_BREAK_RENDER_METHOD_END
void HumanoidBase::PutFilmPose(const ufg::film::Pose& pose, const Vector3& origin, float yaw) {
#ifdef __ANDROID__
  Quaternion turn;
  turn.SetAngleAxis(yaw, Vector3(0, 0, 1));
  const Vector3 root = turn * pose.root;
  humanoidNode->SetPosition(Vector3(origin.coords[0] + root.coords[0], origin.coords[1] + root.coords[1], 0.f), false);
  humanoidNode->SetRotation(Quaternion(), false);
  for (int i = 0; i < ufg::film::BoneCount; i++) {
    auto node = nodeMap.find(ufg::film::BoneName(i));
    if (node == nodeMap.end())
      continue;
    const bool body = i == 0;
    node->second->SetRotation((body ? turn * pose.q[i] : pose.q[i]).GetNormalized(), false);
    node->second->SetPosition(body ? Vector3(0, 0, ufg::film::PelvisHeight + origin.coords[2] + pose.root.coords[2])
                                   : ufg::film::JointOffset(i), false);
  }
  humanoidNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
  UpdateFullbodyNodes();
#else
  (void)pose;
  (void)origin;
  (void)yaw;
#endif
}
void HumanoidBase::CalculateGeomOffsets() {
  /* todo
  SetOffset("middle", 0.0, QUATERNION_IDENTITY);
  SetOffset("neck", 0.0, QUATERNION_IDENTITY);
  SetOffset("left_shoulder", 0.0, QUATERNION_IDENTITY);
  SetOffset("right_shoulder", 0.0, QUATERNION_IDENTITY);
  SetOffset("left_elbow", 0.0, QUATERNION_IDENTITY);
  SetOffset("right_elbow", 0.0, QUATERNION_IDENTITY);
  SetOffset("body", 0.0, QUATERNION_IDENTITY);

  if (currentAnim->functionType == e_FunctionType_Movement && match->IsInPlay()) {

    // aim a bit towards ball

    Vector3 toBall = (currentMentalImage->GetBallPrediction(10) -
  spatialState.position).GetNormalized(spatialState.directionVec);

    // middle
    radian bx, by, bz;
    nodeMap.find("body")->second->GetDerivedRotation().GetAngles(bx, by, bz);

    // head
    radian mx, my, mz;
    nodeMap.find("middle")->second->GetDerivedRotation().GetAngles(mx, my, mz);

    // middle
    radian angle = FixAngle(toBall.GetAngle2D() - bz);
    if (fabs(angle) < 0.8 * pi) {
      angle = clamp(angle, -0.5 * pi, 0.5 * pi);
      Quaternion middleOrientation;
      middleOrientation.SetAngleAxis(angle, Vector3(0, 0, 1));
      Quaternion rotX;
      rotX.SetAngleAxis(0.05f * pi, Vector3(1, 0, 0));
      middleOrientation = rotX * middleOrientation;
      float bias = clamp(0.25f * pi - (fabs(mx) + fabs(my)) - 0.15f, 0, 0.25f * pi) * 0.4f;
      SetOffset("middle", bias, middleOrientation.GetNormalized());
    }

    // head
    angle = FixAngle(toBall.GetAngle2D() - mz);
    if (fabs(angle) < 0.8 * pi) {
      angle = clamp(angle, -0.5 * pi, 0.5 * pi);
      Quaternion neckOrientation;
      neckOrientation.SetAngleAxis(angle, Vector3(0, 0, 1));
      SetOffset("neck", 0.6, neckOrientation.GetNormalized());
    }
  }
  */
}

void HumanoidBase::EaseGeomOffsets() {
  constexpr float step = .10f;  // of the way in a tick of 10 ms: nine tenths of it in a fifth of a second
  for (auto& [name, offset] : offsets) {
    if (offset.bias == 0.f && !shownOffsets.count(name))
      continue;
    BiasedOffset& shown = shownOffsets[name];
    if (shown.bias < .02f) {  // from nothing: his own pose, then more and more of this one
      shown.orientation = offset.orientation;
      shown.isRelative = offset.isRelative;
    }
    const bool same = offset.bias != 0.f && shown.isRelative == offset.isRelative;
    shown.bias += ((same ? offset.bias : 0.f) - shown.bias) * step;
    if (same) {
      Quaternion from = shown.orientation;
      from.MakeSameNeighborhood(offset.orientation);
      shown.orientation = from.GetSlerped(step * 1.5f, offset.orientation).GetNormalized();
    }
    if (shown.bias < .005f)
      shown.bias = 0.f;
    offset = shown;
  }
}

void HumanoidBase::SetOffset(const std::string& nodeName, float bias, const Quaternion& orientation,
                             bool isRelative) {
  std::map<std::string, BiasedOffset>::iterator iter = offsets.find(nodeName);
  if (iter == offsets.end()) {
    if (bias != 0) {
      BiasedOffset biasedOffset;
      biasedOffset.bias = bias;
      biasedOffset.orientation = orientation;
      biasedOffset.isRelative = isRelative;
      offsets.insert(std::pair<std::string, BiasedOffset>(nodeName, biasedOffset));
    }
  } else {
    if (bias != 0) {
      BiasedOffset biasedOffset;
      biasedOffset.bias = bias;
      biasedOffset.orientation = orientation;
      biasedOffset.isRelative = isRelative;
      iter->second = biasedOffset;
    } else {
      offsets.erase(iter);
    }
  }
}

int HumanoidBase::GetIdleMovementAnimID() {
  CrudeSelectionQuery query;
  query.byFunctionType = true;
  query.functionType = e_FunctionType_Movement;
  query.byIncomingVelocity = true;
  query.incomingVelocity = e_Velocity_Idle;
  query.byOutgoingVelocity = true;
  query.outgoingVelocity = e_Velocity_Idle;

  DataSet dataSet;
  anims->CrudeSelection(dataSet, query);
  if (Verbose())
    if (dataSet.size() == 0)
      printf("no animations to begin with\n");

  int desiredIdleLevel = 1;
  SetNumericVariableSimilarityPredicate("idlelevel", desiredIdleLevel);
#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareNumericVariable(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareNumericVariable(a, b); });
#endif

  SetIncomingBodyDirectionSimilarityPredicate(Vector3(0, -1, 0));
#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareIncomingBodyDirectionSimilarity(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareIncomingBodyDirectionSimilarity(a, b); });
#endif

  SetIncomingVelocitySimilarityPredicate(e_Velocity_Idle);
#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareIncomingVelocitySimilarity(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareIncomingVelocitySimilarity(a, b); });
#endif

  SetMovementSimilarityPredicate(Vector3(0, -1, 0), e_Velocity_Idle);
  SetBodyDirectionSimilarityPredicate(
      spatialState.position + Vector3(0, -10, 0).GetRotated2D(spatialState.angle));  // lookat
#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareBodyDirectionSimilarity(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareBodyDirectionSimilarity(a, b); });
#endif

#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareMovementSimilarity(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareMovementSimilarity(a, b); });
#endif

  // printf("%s\n", anims->GetAnim(*dataSet.begin())->GetName().c_str());

  return *dataSet.begin();
}

void HumanoidBase::EndCurrentAnim() {
  if (currentAnim && currentAnim->anim)
    currentAnim->entryFrame = 0;
    currentAnim->frameNum = std::max(0, int(currentAnim->anim->GetFrameCount()) - 2);
}

void HumanoidBase::ResetPosition(const Vector3& newPos, const Vector3& focusPos) {
  startPos = newPos;
  startAngle = FixAngle((focusPos - newPos).GetNormalized(Vector3(0, -1, 0)).GetAngle2D());
  nextStartPos = startPos;
  nextStartAngle = startAngle;
  previousPosition2D = startPos;

  spatialState.position = startPos;
  spatialState.angle = startAngle;
  spatialState.directionVec = Vector3(0, -1, 0).GetRotated2D(startAngle);
  spatialState.floatVelocity = 0;
  spatialState.enumVelocity = e_Velocity_Idle;
  spatialState.movement = Vector3(0);
  spatialState.relBodyDirectionVec = Vector3(0, -1, 0);
  spatialState.relBodyAngle = 0;
  spatialState.bodyDirectionVec = Vector3(0, -1, 0);
  spatialState.bodyAngle = 0;
  spatialState.foot = e_Foot_Right;

  int idleAnimID = GetIdleMovementAnimID();
  currentAnim->id = idleAnimID;
  currentAnim->anim = anims->GetAnim(currentAnim->id);
  currentAnim->positions.clear();
  currentAnim->positions = match->GetAnimPositionCache(currentAnim->anim);
  currentAnim->entryFrame = 0;
  currentAnim->frameNum = random(0, currentAnim->anim->GetEffectiveFrameCount() - 1);
  currentAnim->radiusOffset = 0.0;
  currentAnim->touchFrame = -1;
  currentAnim->originatingInterrupt = e_InterruptAnim_None;
  currentAnim->fullActionSmuggle = Vector3(0);
  currentAnim->actionSmuggle = Vector3(0);
  currentAnim->actionSmuggleOffset = Vector3(0);
  currentAnim->actionSmuggleSustain = Vector3(0);
  currentAnim->actionSmuggleSustainOffset = Vector3(0);
  currentAnim->movementSmuggle = Vector3(0);
  currentAnim->movementSmuggleOffset = Vector3(0);
  currentAnim->rotationSmuggle.begin = 0;
  currentAnim->rotationSmuggle.end = 0;
  currentAnim->rotationSmuggleOffset = 0;
  currentAnim->functionType = e_FunctionType_Movement;
  currentAnim->incomingMovement = Vector3(0);
  currentAnim->outgoingMovement = Vector3(0);
  currentAnim->positionOffset = Vector3(0);

  previousAnim->id = idleAnimID;
  previousAnim->anim = currentAnim->anim;
  previousAnim->positions.clear();
  previousAnim->positions = match->GetAnimPositionCache(previousAnim->anim);
  previousAnim->frameNum = 0;
  previousAnim->radiusOffset = 0.0;
  previousAnim->touchFrame = -1;
  previousAnim->originatingInterrupt = e_InterruptAnim_None;
  previousAnim->fullActionSmuggle = Vector3(0);
  previousAnim->actionSmuggle = Vector3(0);
  previousAnim->actionSmuggleOffset = Vector3(0);
  previousAnim->actionSmuggleSustain = Vector3(0);
  previousAnim->actionSmuggleSustainOffset = Vector3(0);
  previousAnim->movementSmuggle = Vector3(0);
  previousAnim->movementSmuggleOffset = Vector3(0);
  previousAnim->rotationSmuggle.begin = 0;
  previousAnim->rotationSmuggle.end = 0;
  previousAnim->rotationSmuggleOffset = 0;
  previousAnim->functionType = e_FunctionType_Movement;
  previousAnim->incomingMovement = Vector3(0);
  previousAnim->outgoingMovement = Vector3(0);
  previousAnim->positionOffset = Vector3(0);

  humanoidNode->SetPosition(startPos, false);

  animApplyBuffer.anim = currentAnim->anim;
  animApplyBuffer.smooth = false;
  animApplyBuffer.smoothFactor = 0.0f;
  animApplyBuffer.position = startPos;
  animApplyBuffer.orientation = startAngle;
  animApplyBuffer.offsets.clear();
  buf_animApplyBuffer = animApplyBuffer;

  interruptAnim = e_InterruptAnim_None;
  tripType = 0;

  decayingPositionOffset = Vector3(0);
  decayingDifficultyFactor = 0.0f;

  movementHistory.clear();

  // clear temporalsmoother vars
  // todo: not sure if we may access buf_ vars here
  /*
    for (unsigned int i = 0; i < buf_TemporalHumanoidNodes.size(); i++) {
      buf_TemporalHumanoidNodes.at(i).position.Clear();
      buf_TemporalHumanoidNodes.at(i).orientation.Clear();
    }
    buf_animApplyBuffer_TemporalPosition.Clear();
    buf_animApplyBuffer_TemporalOrientationOffset.Clear();
    buf_animApplyBuffer_FrameNum.Clear();
  */
}

void HumanoidBase::OffsetPosition(const Vector3& offset) {
  // todo: move this to team process or disable it altogether
  // ponder on the consequences and decide!
  // update: seems to function well as is atm

  assert(offset.coords[2] == 0.0f);

  float cheat = 1.0f;

  nextStartPos += offset * cheat;
  startPos += offset * cheat;
  spatialState.position += offset * cheat;
  spatialState.positionOffsetMovement += offset * 100.0f * cheat;
  decayingPositionOffset += offset * cheat;
  if (decayingPositionOffset.GetLength() > 0.1f)
    decayingPositionOffset = decayingPositionOffset.GetNormalized() * 0.1f;
  currentAnim->positionOffset += offset * cheat;
}

void HumanoidBase::TripMe(const Vector3& tripVector, int tripType) {
  if (match->GetBallRetainer() == player)
    return;
  if (currentAnim->anim->GetVariable("incoming_special_state").compare("") == 0 &&
      currentAnim->anim->GetVariable("outgoing_special_state").compare("") == 0) {
    if (this->interruptAnim == e_InterruptAnim_None &&
        (currentAnim->functionType != e_FunctionType_Trip ||
         (currentAnim->anim->GetVariable("triptype").compare("1") == 0 && tripType > 1)) &&
        currentAnim->functionType != e_FunctionType_Sliding) {
      this->interruptAnim = e_InterruptAnim_Trip;
      this->tripDirection = tripVector;
      this->tripType = tripType;
    }
  }
}

void HumanoidBase::SetKit(boost::intrusive_ptr<Resource<Surface>> newKit) {
  if (Verbose())
    printf("setting new kit: %s\n", newKit->GetIdentString().c_str());
  boost::intrusive_ptr<Resource<GeometryData>> bodyGeom =
      boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))->GetGeometryData();

  bodyGeom->resourceMutex.lock();

  std::vector<MaterializedTriangleMesh>& tmesh = bodyGeom->GetResource()->GetTriangleMeshesRef();

  if (newKit != boost::intrusive_ptr<Resource<Surface>>()) {
    if (donorBody) {
      bool wearBib = false;
#ifdef __ANDROID__
      if (ufg::training::ShouldReservesWearBibs()) {
        if (Player* footballer = dynamic_cast<Player*>(player)) {
          if (footballer->GetTeam() && footballer->GetTeam()->GetID() == 1 &&
              footballer->GetFormationEntry().role != e_PlayerRole_GK)
            wearBib = true;
        }
      }
#endif
      ufg::ApplyDonorKit(tmesh, newKit, wearBib);
    }
    for (unsigned int i = 0; i < tmesh.size(); i++) {
      if (tmesh.at(i).material.diffuseTexture != boost::intrusive_ptr<Resource<Surface>>()) {
        if (tmesh.at(i).material.diffuseTexture->GetIdentString() == kitDiffuseTextureIdentString) {
          tmesh.at(i).material.diffuseTexture = newKit;
          tmesh.at(i).material.specular_amount = 0.01f;  // 0.02f;//0.033f;//0.01f;
          tmesh.at(i).material.shininess = 0.01f;        // 0.005f;
        }
      } else if (Verbose())
        printf("no texture!\n");
    }
    kitDiffuseTextureIdentString = newKit->GetIdentString();
  }

  bodyGeom->resourceMutex.unlock();

  boost::static_pointer_cast<Geometry>(fullbodyNode->GetObject("fullbody"))->OnUpdateGeometryData();
}

void HumanoidBase::ResetSituation(const Vector3& focusPos) {
  currentMentalImage = 0;

  ResetPosition(spatialState.position, focusPos);
}

bool HumanoidBase::_HighOrBouncyBall() const {
  float ballHeight1 = match->GetBall()->Predict(10).coords[2];
  float ballHeight2 = match->GetBall()->Predict(defaultTouchOffset_ms).coords[2];
  float ballBounce = fabs(match->GetBall()->GetMovement().coords[2]);
  bool highBall = false;
  if (ballHeight1 > 0.3f || ballHeight2 > 0.3f) {
    highBall = true;
  } else if (ballBounce > 1.0f) {  // low balls are also treated as 'high ball' when there's a lot
                                   // of bounce going on (hard to control)
    highBall = true;
  }
  return highBall;
}

// ALERT: set sorting predicates before calling this function
void HumanoidBase::_KeepBestDirectionAnims(DataSet& dataSet, const PlayerCommand& command,
                                           bool strict, radian allowedAngle,
                                           int allowedVelocitySteps, int forcedQuadrantID) {
  assert(dataSet.size() != 0);

  int bestQuadrantID = forcedQuadrantID;
  if (bestQuadrantID == -1) {
#ifdef dataSetSortable
    dataSet.sort([this](int a, int b) { return CompareMovementSimilarity(a, b); });
#else
    std::stable_sort(dataSet.begin(), dataSet.end(),
                     [this](int a, int b) { return CompareMovementSimilarity(a, b); });
#endif

    // we want the best anim to be a baseanim, and compare other anims to it
    if (strict) {
      if (command.desiredFunctionType != e_FunctionType_Movement) {
#ifdef dataSetSortable
        dataSet.sort([this](int a, int b) { return CompareBaseanimSimilarity(a, b); });
#else
        std::stable_sort(dataSet.begin(), dataSet.end(),
                         [this](int a, int b) { return CompareBaseanimSimilarity(a, b); });
#endif
      }
    }

    Animation* bestAnim = anims->GetAnim(*dataSet.begin());

    bestQuadrantID = atoi(bestAnim->GetVariable("quadrant_id").c_str());
  }

  const Quadrant& quadrant = anims->GetQuadrant(bestQuadrantID);

  DataSet::iterator iter = dataSet.begin();
  iter++;
  while (iter != dataSet.end()) {
    Animation* anim = anims->GetAnim(*iter);

    if (strict) {
      if (atoi(anim->GetVariable("quadrant_id").c_str()) == bestQuadrantID) {
        // if (player->GetDebug() && bestAnim->GetAnimType().compare("movement") == 0)
        // printf("keeping %s\n", anim->GetName().c_str());
        iter++;
      } else {
        // if (player->GetDebug() && bestAnim->GetAnimType().compare("movement") == 0)
        // printf("deleting %s\n", anim->GetName().c_str());
        iter = dataSet.erase(iter);
      }
    } else {
      int quadrantID = atoi(anim->GetVariable("quadrant_id").c_str());
      const Quadrant& bestQuadrant = anims->GetQuadrant(bestQuadrantID);
      const Quadrant& quadrant = anims->GetQuadrant(quadrantID);

      bool predicate = true;

      if (anim->GetVariable("lastditch").compare("true") !=
          0) {  // last ditch anims may always change velo
        if (abs(GetVelocityID(quadrant.velocity, true) -
                GetVelocityID(bestQuadrant.velocity, true)) > allowedVelocitySteps)
          predicate = false;
      }
      if (fabs(quadrant.angle - bestQuadrant.angle) > allowedAngle)
        predicate = false;

      if (predicate) {
        // if (player->GetDebug() && bestAnim->GetAnimType().compare("movement") == 0)
        // printf("keeping %s\n", anim->GetName().c_str());
        iter++;
      } else {
        // if (player->GetDebug() && bestAnim->GetAnimType().compare("movement") == 0)
        // printf("deleting %s (quadrant.angle %f - bestQuadrant.angle %f)\n",
        // anim->GetName().c_str(), quadrant.angle, bestQuadrant.angle);
        iter = dataSet.erase(iter);
      }
    }
  }

  // if (player->GetDebug() && bestAnim->GetAnimType().compare("movement") == 0) printf("\n");
}

// ALERT: set sorting predicates before calling this function
void HumanoidBase::_KeepBestBodyDirectionAnims(DataSet& dataSet, const PlayerCommand& command,
                                               bool strict, radian allowedAngle) {
  // delete nonqualified bodydir quadrants

  assert(dataSet.size() != 0);

#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareBodyDirectionSimilarity(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareBodyDirectionSimilarity(a, b); });
#endif

  // we want the best anim to be a baseanim, and compare other anims to it
  if (strict) {
    if (command.desiredFunctionType != e_FunctionType_Movement) {
#ifdef dataSetSortable
      dataSet.sort([this](int a, int b) { return CompareBaseanimSimilarity(a, b); });
#else
      std::stable_sort(dataSet.begin(), dataSet.end(),
                       [this](int a, int b) { return CompareBaseanimSimilarity(a, b); });
#endif
    }
  }

  Animation* bestAnim = anims->GetAnim(*dataSet.begin());

  radian bestOutgoingBodyAngle =
      ForceIntoAllowedBodyDirectionAngle(bestAnim->GetOutgoingBodyAngle());
  radian bestOutgoingAngle = ForceIntoPreferredDirectionAngle(bestAnim->GetOutgoingAngle());
  radian bestLookAngle = bestOutgoingBodyAngle + bestOutgoingAngle;

  DataSet::iterator iter = dataSet.begin();
  iter++;
  while (iter != dataSet.end()) {
    Animation* anim = anims->GetAnim(*iter);

    radian animOutgoingBodyAngle = ForceIntoAllowedBodyDirectionAngle(anim->GetOutgoingBodyAngle());
    radian animOutgoingAngle = ForceIntoPreferredDirectionAngle(anim->GetOutgoingAngle());
    radian animLookAngle = animOutgoingBodyAngle + animOutgoingAngle;

    float adaptedAllowedAngle = 0.06f * pi;  // between 0 and 20 deg
    if (!strict) {
      adaptedAllowedAngle = allowedAngle;
    }
    if (fabs(animLookAngle - bestLookAngle) <= adaptedAllowedAngle) {
      // if (player->GetDebug() && bestAnim->GetAnimType().compare("ballcontrol") == 0)
      // printf("keeping %s (%f, %f (%f), %f)\n", anim->GetName().c_str(), animOutgoingBodyAngle,
      // animOutgoingAngle, anim->GetOutgoingAngle(), animLookAngle);
      iter++;
    } else {
      // if (player->GetDebug() && bestAnim->GetAnimType().compare("ballcontrol") == 0)
      // printf("deleting %s (%f, %f (%f), %f)\n", anim->GetName().c_str(), animOutgoingBodyAngle,
      // animOutgoingAngle, anim->GetOutgoingAngle(), animLookAngle);
      iter = dataSet.erase(iter);
    }
  }

  // if (player->GetDebug() && bestAnim->GetAnimType().compare("ballcontrol") == 0) printf("\n");
}

/* deprecated
void HumanoidBase::GetRatedDataSet(RatedDataSet &ratedDataSet, const DataSet &dataSet, const
IdealAnimDescription &idealAnimDescription, float weight_foot, float weight_incomingVelocity, float
weight_outgoingMovement, float weight_incomingBodyDirection, float weight_outgoingBodyDirection,
float weight_baseAnim, float weight_side, float penalty_nonLinearVelocity, float
penalty_nonLinearBodyDirection) { DataSet::const_iterator iter = dataSet.begin();

  while (iter != dataSet.end()) {

    Animation *anim = anims->GetAnim(*iter);


    // --- FOOT RATING

    float rating_foot = 0.0f;
    if (weight_foot > 0.0f) {
      if (anim->GetCurrentFoot() == idealAnimDescription.foot) rating_foot = 1.0f;
      if (FloatToEnumVelocity(anim->GetIncomingVelocity()) == e_Velocity_Idle) rating_foot = 1.0f;
// actually: disable weighting?
    }


    // --- INCOMING VELOCITY

    float rating_incomingVelocity = 0.0f;
    float rating_nonLinearVelocity = 0.0f;
    if (weight_incomingVelocity > 0.0f) {
      int currentVelocityID =
GetVelocityID(FloatToEnumVelocity(idealAnimDescription.incomingVelocityFloat));

      // rate difference anim incoming / actual incoming
      int anim_incomingVelocityID = GetVelocityID(FloatToEnumVelocity(anim->GetIncomingVelocity()));
      rating_incomingVelocity = 1.0f - pow(NormalizedClamp(fabs(anim_incomingVelocityID -
currentVelocityID), 0, 3), 0.5f);

      // also add a penalty for anim incoming velocities which aren't between actual incoming and
anim outgoing
      // todo: also make variable ratings per amount of excess?
      int anim_outgoingVelocityID = GetVelocityID(FloatToEnumVelocity(anim->GetOutgoingVelocity()));
      if (anim_incomingVelocityID > std::max(currentVelocityID, anim_outgoingVelocityID))
rating_nonLinearVelocity -= penalty_nonLinearVelocity; if (anim_incomingVelocityID <
std::min(currentVelocityID, anim_outgoingVelocityID)) rating_nonLinearVelocity -=
penalty_nonLinearVelocity;
    }


    // --- OUTGOING MOVEMENT

    float rating_outgoingMovement = 0.0f;
    if (weight_outgoingMovement > 0.0f) {
      //Vector3 animOutgoingMovement = anim->GetRangedOutgoingMovement();
      int quadrantID = atoi(anim->GetVariable("quadrant_id").c_str());
      const Quadrant &quadrant = anims->GetQuadrant(quadrantID);
      Vector3 animOutgoingMovement = quadrant.position;
      rating_outgoingMovement = 1.0f - pow(NormalizedClamp((idealAnimDescription.outgoingMovementRel
- animOutgoingMovement).GetLength(), 0.0f, sprintVelocity), 0.5f);

      // accel/decel anims are kinda chaotic so make them less likeable (HAX!)
      // if (FloatToEnumVelocity(anim->GetIncomingVelocity()) !=
FloatToEnumVelocity(anim->GetOutgoingVelocity())) rating_outgoingMovement *= 0.1f;
    }


    // --- INCOMING BODY DIRECTION

    float rating_incomingBodyDirection = 0.0f;
    float rating_nonLinearBodyDirection = 0.0f;
    if (weight_incomingBodyDirection > 0.0f) {
      rating_incomingBodyDirection = 1.0f -
pow(fabs(ForceIntoAllowedBodyDirectionVec(anim->GetIncomingBodyDirection()).GetAngle2D(ForceIntoAllowedBodyDirectionVec(idealAnimDescription.incomingBodyDirectionRel)))
/ pi, 0.5f); if (FloatToEnumVelocity(anim->GetIncomingVelocity()) == e_Velocity_Idle)
rating_incomingBodyDirection = 1.0f;

      bool nonLinearCondition = false;
      // if anim incoming body dir != between (including) query incoming and anim outgoing dir, then
this anim may look annoying
      // how do we check this?
      // 1. if we look at the smallest angles between (anim incoming -> query incoming) and (anim
incoming -> anim outgoing), one has to be positive, the other negative.
      // 2. the (absolute) angles added up have to be < pi radians. else, we could be on the 'other
side' of the 'virtual half circle' and still have the former condition met radian marginRadians =
0.06f * pi; // anims can deviate a few degrees from the desired (quantized) directions Vector3
incomingBodyDirRel = anim->GetIncomingBodyDirection(); Vector3 outgoingBodyDirRel = Vector3(0, -1,
0).GetRotated2D(anim->GetOutgoingBodyAngle() + anim->GetOutgoingAngle()); radian shortestAngle1 =
incomingBodyDirRel.GetAngle2D(outgoingBodyDirRel); radian shortestAngle2 =
incomingBodyDirRel.GetAngle2D(idealAnimDescription.incomingBodyDirectionRel); if ((shortestAngle1 >
marginRadians && shortestAngle2 >  marginRadians) || (shortestAngle1 < -marginRadians &&
shortestAngle2 < -marginRadians)) { nonLinearCondition = true;
      }
      if (nonLinearCondition) {
        if (fabs(shortestAngle1) + fabs(shortestAngle2) > pi + marginRadians) nonLinearCondition =
true; else nonLinearCondition = false;
      }

      if (nonLinearCondition) rating_nonLinearBodyDirection -= penalty_nonLinearBodyDirection;
    }


    // -- OUTGOING BODY DIRECTION (LOOKAT)

    float rating_outgoingBodyDirection = 0.0f;
    Vector3 relDesiredBodyDirection; // possibly used later in rotational side weighting
    if (weight_outgoingBodyDirection > 0.0f) {
      float translationFactor = 1.0f;
      relDesiredBodyDirection = ((idealAnimDescription.desiredLookAtAbs -
spatialState.position).Get2D().GetRotated2D(-spatialState.angle) - anim->GetTranslation() *
translationFactor).GetNormalized(Vector3(0, -1, 0));
      //relDesiredBodyDirection = ForceIntoAllowedBodyDirectionVec(relDesiredBodyDirection);
      //rating_outgoingBodyDirection = 1.0f -
pow(fabs(anim->GetOutgoingBodyDirection().GetRotated2D(anim->GetOutgoingAngle()).GetAngle2D(relDesiredBodyDirection))
/ pi, 0.5f); rating_outgoingBodyDirection = 1.0f -
pow(fabs(ForceIntoAllowedBodyDirectionVec(anim->GetOutgoingBodyDirection()).GetRotated2D(ForceIntoPreferredDirectionAngle(anim->GetOutgoingAngle())).GetAngle2D(relDesiredBodyDirection))
/ pi, 0.5f);
    }


    // --- BASE ANIM?

    float rating_baseAnim = 0.0f;
    if (weight_baseAnim > 0.0f) {
      if (anim->GetVariable("baseanim").compare("true") == 0) rating_baseAnim = 1.0f;
    }


    // --- ROTATION SIDE

    float rating_side = 0.0f;
    if (weight_side > 0.0f && weight_outgoingBodyDirection > 0.0f) {
      // anim direction
      Vector3 animIncomingBodyDir = anim->GetIncomingBodyDirection();
      Vector3 animOutgoingBodyDir =
anim->GetOutgoingDirection().GetRotated2D(anim->GetOutgoingBodyAngle()); radian animRotationAngle =
animOutgoingBodyDir.GetAngle2D(animIncomingBodyDir);
      // desired direction
      radian desiredRotationAngle = relDesiredBodyDirection.GetAngle2D(animIncomingBodyDir);

      //rating_side = 1.0f - (fabs(animRotationAngle - desiredRotationAngle) / (2.0f * pi));
      if (fabs(animRotationAngle) > 0.3f * pi && fabs(desiredRotationAngle) > 0.3f * pi &&
fabs(animRotationAngle - desiredRotationAngle) > 0.06f) { rating_side = (signSide(animRotationAngle)
== signSide(desiredRotationAngle)) ? 1.0f : 0.0f; } else rating_side = 1.0f;
    }


    // weight the shit out of that shit

    float rating = rating_foot                  * weight_foot +
                   rating_incomingVelocity      * weight_incomingVelocity +
                   rating_outgoingMovement      * weight_outgoingMovement +
                   rating_incomingBodyDirection * weight_incomingBodyDirection +
                   rating_outgoingBodyDirection * weight_outgoingBodyDirection +
                   rating_baseAnim              * weight_baseAnim +
                   rating_side                  * weight_side +
                   rating_nonLinearVelocity +
                   rating_nonLinearBodyDirection;

    RatedAnim ratedAnim;
    ratedAnim.ID = *iter;
    ratedAnim.rating = rating;
    ratedDataSet.push_back(ratedAnim);

    iter++;
  }
}
*/

bool HumanoidBase::SelectAnim(
    const PlayerCommand& command, e_InterruptAnim localInterruptAnim,
    bool preferPassAndShot) {  // returns false on no applicable anim found
  assert(command.desiredDirection.coords[2] == 0.0f);

  if (localInterruptAnim != e_InterruptAnim_ReQueue || currentAnim->frameNum > 12)
    CalculateFactualSpatialState();

  // CREATE A CRUDE SET OF POTENTIAL ANIMATIONS

  // if (player->GetDebug()) printf("time: %lu\n", match->GetActualTime_ms());
  CrudeSelectionQuery query;
  query.byFunctionType = true;
  query.functionType = command.desiredFunctionType;

  query.byFoot = false;
  query.foot = (spatialState.foot == e_Foot_Left) ? e_Foot_Right : e_Foot_Left;

  query.byIncomingVelocity = true;
  query.incomingVelocity = spatialState.enumVelocity;
  query.incomingVelocity_Strict = true;
  query.byIncomingBodyDirection = true;
  query.incomingBodyDirection_Strict = true;
  query.incomingBodyDirection = spatialState.relBodyDirectionVec;
  query.incomingVelocity_ForceLinearity = true;
  query.incomingBodyDirection_ForceLinearity = true;

  if (command.desiredFunctionType == e_FunctionType_Trip) {
    query.byTripType = true;
    query.tripType = command.tripType;
  }
  query.properties.Set("incoming_special_state",
                       currentAnim->anim->GetVariable("outgoing_special_state"));
  if (match->GetBallRetainer() == player)
    query.properties.Set("incoming_retain_state",
                         currentAnim->anim->GetVariable("outgoing_retain_state"));
  if (command.useSpecialVar1)
    query.properties.Set("specialvar1", command.specialVar1);
  if (command.useSpecialVar2)
    query.properties.Set("specialvar2", command.specialVar2);

  if (currentAnim->anim->GetVariable("outgoing_special_state") != "")
    query.incomingVelocity = e_Velocity_Idle;  // standing up anims always start out idle

  DataSet dataSet;
  anims->CrudeSelection(dataSet, query);
  if (dataSet.size() == 0) {
    if (command.desiredFunctionType == e_FunctionType_Movement) {
      // if (player->GetDebug()) printf("selected player: ");
      if (Verbose())
        printf("no movement animations to begin with (humanoidbase)\n");
      dataSet.push_back(
          GetIdleMovementAnimID());  // do with idle anim (should not happen too often, only after
                                     // weird bumps when there's for example a need for a sprint
                                     // anim at an impossible body angle, after a trip of whatever)
    } else
      return false;
  }

  // printf("dataset size after crude selection: %i\n", dataSet.size());

  // NOW SORT OUT THE RESULTING SET

  float adaptedDesiredVelocityFloat = command.desiredVelocityFloat;

  if (command.useDesiredMovement) {
    Vector3 relDesiredDirection = command.desiredDirection.GetRotated2D(-spatialState.angle);
    SetMovementSimilarityPredicate(relDesiredDirection,
                                   FloatToEnumVelocity(adaptedDesiredVelocityFloat));
    SetBodyDirectionSimilarityPredicate(command.desiredLookAt);
    // if (player->GetDebug()) printf("%f\n", adaptedDesiredVelocityFloat);

    if (command.desiredFunctionType == e_FunctionType_Movement) {
      _KeepBestDirectionAnims(dataSet, command);
      if (command.useDesiredLookAt)
        _KeepBestBodyDirectionAnims(dataSet, command);
    }

    else {  // undefined animtype
#ifdef dataSetSortable
      dataSet.sort([this](int a, int b) { return CompareMovementSimilarity(a, b); });
#else
      std::stable_sort(dataSet.begin(), dataSet.end(),
                       [this](int a, int b) { return CompareMovementSimilarity(a, b); });
#endif
    }
  }

  int desiredIdleLevel = 1;
  SetNumericVariableSimilarityPredicate("idlelevel", desiredIdleLevel);
#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareNumericVariable(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareNumericVariable(a, b); });
#endif

  SetFootSimilarityPredicate(spatialState.foot);
#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareFootSimilarity(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareFootSimilarity(a, b); });
#endif

  SetIncomingBodyDirectionSimilarityPredicate(spatialState.relBodyDirectionVec);
#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareIncomingBodyDirectionSimilarity(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareIncomingBodyDirectionSimilarity(a, b); });
#endif

  SetIncomingVelocitySimilarityPredicate(spatialState.enumVelocity);
#ifdef dataSetSortable
  dataSet.sort([this](int a, int b) { return CompareIncomingVelocitySimilarity(a, b); });
#else
  std::stable_sort(dataSet.begin(), dataSet.end(),
                   [this](int a, int b) { return CompareIncomingVelocitySimilarity(a, b); });
#endif

  if (command.useDesiredTripDirection) {
    Vector3 relDesiredTripDirection =
        command.desiredTripDirection.GetRotated2D(-spatialState.angle);
    SetTripDirectionSimilarityPredicate(relDesiredTripDirection);
#ifdef dataSetSortable
    dataSet.sort([this](int a, int b) { return CompareTripDirectionSimilarity(a, b); });
#else
    std::stable_sort(dataSet.begin(), dataSet.end(),
                     [this](int a, int b) { return CompareTripDirectionSimilarity(a, b); });
#endif

    // if (player->GetDebug() && command.desiredFunctionType == e_FunctionType_Trip)
    // SetRedDebugPilon(player->GetPosition() + command.desiredTripDirection * 5);
  }

  if (command.desiredFunctionType != e_FunctionType_Movement) {
#ifdef dataSetSortable
    dataSet.sort([this](int a, int b) { return CompareBaseanimSimilarity(a, b); });
#else
    std::stable_sort(dataSet.begin(), dataSet.end(),
                     [this](int a, int b) { return CompareBaseanimSimilarity(a, b); });
#endif
  }

  // process result

  int selectedAnimID = -1;
  std::vector<Vector3> positions_tmp;
  int touchFrame_tmp = -1;
  float radiusOffset_tmp = 0.0f;
  Vector3 touchPos_tmp;
  Vector3 fullActionSmuggle_tmp;
  Vector3 actionSmuggle_tmp;
  radian rotationSmuggle_tmp = 0;

  if (dataSet.size() == 0) {
    // if (Verbose()) if (player->GetDebug()) printf("selected player: ");
    if (Verbose())
      printf("no animations left\n");
    return false;
  }
  // if (player->GetDebug()) printf("chosen: %s\n",
  // anims->GetAnim(ratedDataSet.begin()->ID)->GetName().c_str());

  if (command.desiredFunctionType == e_FunctionType_Movement ||
      command.desiredFunctionType == e_FunctionType_Trip ||
      command.desiredFunctionType == e_FunctionType_Special) {
    // if (player->GetDebug()) printf("chosen: %s\n",
    // anims->GetAnim(ratedDataSet.begin()->ID)->GetName().c_str());
    selectedAnimID = *dataSet.begin();
    Animation* nextAnim = anims->GetAnim(selectedAnimID);
    Vector3 desiredMovement = command.desiredDirection * command.desiredVelocityFloat;
    if (command.desiredDirection.coords[2] != 0.0f) {
      command.desiredDirection.Print();
      printf("functiontype %i\n", command.desiredFunctionType);
    }
    assert(desiredMovement.coords[2] == 0.0f);
    Vector3 desiredBodyDirectionRel = Vector3(0, -1, 0);
    if (command.useDesiredLookAt)
      desiredBodyDirectionRel = ((command.desiredLookAt - spatialState.position)
                                     .Get2D()
                                     .GetRotated2D(-spatialState.angle) -
                                 nextAnim->GetTranslation())
                                    .GetNormalized(Vector3(0, -1, 0));
    Vector3 physicsVector = CalculatePhysicsVector(
        nextAnim, command.useDesiredMovement, desiredMovement, command.useDesiredLookAt,
        desiredBodyDirectionRel, positions_tmp, rotationSmuggle_tmp);
  }

  // check if we really want to requeue - only requeue movement to movement, for example, when we
  // want to go a different direction

  if (localInterruptAnim == e_InterruptAnim_ReQueue && selectedAnimID != -1 &&
      currentAnim->positions.size() > 1 && positions_tmp.size() > 1) {
    // don't requeue to same quadrant
    if (currentAnim->functionType == command.desiredFunctionType &&

        ((FloatToEnumVelocity(currentAnim->anim->GetOutgoingVelocity()) != e_Velocity_Idle &&
          currentAnim->anim->GetVariable("quadrant_id")
                  .compare(anims->GetAnim(selectedAnimID)->GetVariable("quadrant_id")) == 0) ||
         (FloatToEnumVelocity(currentAnim->anim->GetOutgoingVelocity()) == e_Velocity_Idle &&
          fabs((ForceIntoPreferredDirectionAngle(currentAnim->anim->GetOutgoingAngle()) -
                ForceIntoPreferredDirectionAngle(
                    anims->GetAnim(selectedAnimID)->GetOutgoingAngle()))) < 0.20f * pi))) {
      selectedAnimID = -1;
      if (player->GetDebug())
        printf("rejecting requeue anim for leading into the same quadrant\n");
    }
  }

  // make it so

  if (selectedAnimID != -1) {
    /*
    if (command.desiredFunctionType != e_FunctionType_Movement) {
      if (player->GetDebug()) {
        SetGreenDebugPilon(Vector3(0, 0, -1));
        SetYellowDebugPilon(Vector3(0, 0, -1));
        SetRedDebugPilon(Vector3(0, 0, -1));
      }
    }
    */

    *previousAnim = *currentAnim;

    currentAnim->anim = anims->GetAnim(selectedAnimID);
    currentAnim->id = selectedAnimID;
    CountAnimUsage(currentAnim->anim);
    currentAnim->functionType = command.desiredFunctionType;
    currentAnim->frameNum = currentAnim->entryFrame = 0;
    currentAnim->touchFrame = touchFrame_tmp;
    currentAnim->originatingInterrupt = localInterruptAnim;
    currentAnim->radiusOffset = radiusOffset_tmp;
    currentAnim->touchPos = touchPos_tmp;
    currentAnim->rotationSmuggle.begin =
        clamp(ModulateIntoRange(-pi, pi,
                                spatialState.relBodyAngleNonquantized -
                                    currentAnim->anim->GetIncomingBodyAngle()) *
                  bodyRotationSmoothingFactor,
              -bodyRotationSmoothingMaxAngle, bodyRotationSmoothingMaxAngle);
    currentAnim->rotationSmuggle.end = rotationSmuggle_tmp;
    currentAnim->rotationSmuggleOffset = 0;
    currentAnim->fullActionSmuggle = fullActionSmuggle_tmp;
    currentAnim->actionSmuggle = actionSmuggle_tmp;
    currentAnim->actionSmuggleOffset = Vector3(0);
    currentAnim->actionSmuggleSustain = Vector3(0);
    currentAnim->actionSmuggleSustainOffset = Vector3(0);
    currentAnim->movementSmuggle = Vector3(0);
    currentAnim->movementSmuggleOffset = Vector3(0);
    currentAnim->incomingMovement = spatialState.movement;
    currentAnim->outgoingMovement = CalculateOutgoingMovement(positions_tmp);
    currentAnim->positions.clear();
    currentAnim->positions.assign(positions_tmp.begin(), positions_tmp.end());
    currentAnim->positionOffset = 0.0;
    currentAnim->originatingCommand = command;

    return true;
  }

  return false;
}

void HumanoidBase::CalculatePredictedSituation(Vector3& predictedPos, radian& predictedAngle) {
  if (currentAnim->positions.size() > (unsigned int)currentAnim->frameNum) {
    assert(currentAnim->positions.size() >
           (unsigned int)currentAnim->anim->GetEffectiveFrameCount());
    predictedPos = spatialState.position +
                   currentAnim->positions.at(currentAnim->anim->GetEffectiveFrameCount()) +
                   currentAnim->actionSmuggle + currentAnim->actionSmuggleSustain +
                   currentAnim->movementSmuggle;
  } else {
    predictedPos = spatialState.position +
                   currentAnim->anim->GetTranslation().Get2D().GetRotated2D(spatialState.angle) +
                   currentAnim->actionSmuggle + currentAnim->actionSmuggleSustain +
                   currentAnim->movementSmuggle;
  }

  predictedAngle =
      spatialState.angle + currentAnim->anim->GetOutgoingAngle() + currentAnim->rotationSmuggle.end;
  predictedAngle = ModulateIntoRange(-pi, pi, predictedAngle);
  assert(predictedPos.coords[2] == 0.0f);
}

Vector3 HumanoidBase::CalculateOutgoingMovement(const std::vector<Vector3>& positions) const {
  if (positions.size() < 2)
    return 0;
  return (positions.at(positions.size() - 1) - positions.at(positions.size() - 2)) * 100.0f;
}

void HumanoidBase::CalculateSpatialState() {
  Vector3 position;
  if (currentAnim->positions.size() > (unsigned int)currentAnim->frameNum) {
    position = startPos + currentAnim->positions.at(currentAnim->frameNum) +
               currentAnim->actionSmuggleOffset + currentAnim->actionSmuggleSustainOffset +
               currentAnim->movementSmuggleOffset;
  } else {
    Quaternion orientation;
    currentAnim->anim->GetKeyFrame("player", currentAnim->frameNum, orientation, position);
    position.coords[2] = 0.0f;
    position = startPos + position.GetRotated2D(startAngle) + currentAnim->actionSmuggleOffset +
               currentAnim->actionSmuggleSustainOffset + currentAnim->movementSmuggleOffset;
  }

  if (currentAnim->frameNum > 12) {
    spatialState.foot = currentAnim->anim->GetOutgoingFoot();
  }

  assert(startPos.coords[2] == 0.0f);
  assert(currentAnim->actionSmuggleOffset.coords[2] == 0.0f);
  assert(currentAnim->movementSmuggleOffset.coords[2] == 0.0f);
  assert(position.coords[2] == 0.0f);

  spatialState.actualMovement = (position - previousPosition2D) * 100.0f / float(playedFrames);
  float positionOffsetMovementIgnoreFactor = 0.5f;
  spatialState.physicsMovement =
      spatialState.actualMovement - (spatialState.actionSmuggleMovement) -
      (spatialState.movementSmuggleMovement) -
      (spatialState.positionOffsetMovement * positionOffsetMovementIgnoreFactor);
  spatialState.animMovement = spatialState.physicsMovement;
  if (currentAnim->positions.size() > 0) {
    // this way, action cheating is being omitted from the current movement, making for better
    // requeues. however, keep in mind that movementoffsets, from bumping into other players, for
    // example, will also be ignored this way.
    const std::vector<Vector3>& origPositionCache = match->GetAnimPositionCache(currentAnim->anim);
    spatialState.animMovement =
        CalculateMovementAtFrame(origPositionCache, currentAnim->frameNum, 1)
            .GetRotated2D(startAngle);
  }
  // if (player->GetDebug()) SetRedDebugPilon(position + spatialState.physicsMovement);
  // if (player->GetDebug()) SetGreenDebugPilon(position + spatialState.animMovement);

  spatialState.movement = spatialState.physicsMovement;  // PICK DEFAULT

  // if (player->GetDebug()) SetRedDebugPilon(spatialState.actualMovement);

  Vector3 bodyPosition;
  Quaternion bodyOrientation;
  currentAnim->anim->GetKeyFrame("body", currentAnim->frameNum, bodyOrientation, bodyPosition);
  radian x, y, z;
  bodyOrientation.GetAngles(x, y, z);

  Vector3 quatDirection;
  quatDirection = bodyOrientation;

  Vector3 bodyDirectionVec =
      Vector3(0, -1, 0).GetRotated2D(z + startAngle + currentAnim->rotationSmuggleOffset);

  spatialState.floatVelocity = spatialState.movement.GetLength();
  spatialState.enumVelocity = FloatToEnumVelocity(spatialState.floatVelocity);

  if (spatialState.enumVelocity != e_Velocity_Idle) {
    spatialState.directionVec = spatialState.movement.GetNormalized();
  } else {
    // too slow for comfort, use body direction as global direction
    spatialState.directionVec = bodyDirectionVec;
  }

  spatialState.position = position;
  spatialState.angle = ModulateIntoRange(-pi, pi, FixAngle(spatialState.directionVec.GetAngle2D()));

  if (spatialState.enumVelocity != e_Velocity_Idle) {
    Vector3 adaptedBodyDirectionVec = bodyDirectionVec.GetRotated2D(-spatialState.angle);
    // prefer straight forward, so lie about the actual direction a bit
    // this may fix bugs of body dir being non-0 somewhere during 0 anims
    // but it may also cause other bugs (going 0 to 45 all over again each time)
    // adaptedBodyDirectionVec = (adaptedBodyDirectionVec * 0.95f + Vector3(0, -1, 0) *
    // 0.05f).GetNormalized(0); ForceIntoAllowedBodyDirectionVec(Vector3(0, -1, 0)).Print();

    bool preferCorrectVeloOverCorrectAngle =
        true;  // todo: for false, should also alter .movement, right?
    radian bodyAngleRel = adaptedBodyDirectionVec.GetAngle2D(Vector3(0, -1, 0));
    if (spatialState.enumVelocity == e_Velocity_Sprint && fabs(bodyAngleRel) >= 0.125f * pi) {
      if (preferCorrectVeloOverCorrectAngle) {
        // on impossible combinations of velocity and body angle, decrease body angle
        adaptedBodyDirectionVec =
            Vector3(0, -1, 0).GetRotated2D(0.12f * pi * signSide(bodyAngleRel));
      } else {
        // on impossible combinations of velocity and body angle, decrease velocity
        spatialState.floatVelocity = walkSprintSwitch - 0.1f;
        spatialState.enumVelocity = FloatToEnumVelocity(spatialState.floatVelocity);
      }
    } else if (spatialState.enumVelocity == e_Velocity_Walk && fabs(bodyAngleRel) >= 0.5f * pi) {
      if (preferCorrectVeloOverCorrectAngle) {
        // on impossible combinations of velocity and body angle, decrease body angle
        adaptedBodyDirectionVec =
            Vector3(0, -1, 0).GetRotated2D(0.495f * pi * signSide(bodyAngleRel));
      } else {
        // on impossible combinations of velocity and body angle, decrease velocity
        spatialState.floatVelocity = dribbleWalkSwitch - 0.1f;
        spatialState.enumVelocity = FloatToEnumVelocity(spatialState.floatVelocity);
      }
    }

    spatialState.relBodyDirectionVecNonquantized = adaptedBodyDirectionVec;
    spatialState.relBodyDirectionVec = ForceIntoAllowedBodyDirectionVec(adaptedBodyDirectionVec);
  } else {
    spatialState.relBodyDirectionVecNonquantized = Vector3(0, -1, 0);
    spatialState.relBodyDirectionVec = Vector3(0, -1, 0);
  }
  spatialState.relBodyAngle = spatialState.relBodyDirectionVec.GetAngle2D(Vector3(0, -1, 0));
  spatialState.relBodyAngleNonquantized =
      spatialState.relBodyDirectionVecNonquantized.GetAngle2D(Vector3(0, -1, 0));
  spatialState.bodyDirectionVec = spatialState.relBodyDirectionVec.GetRotated2D(
      spatialState.angle);  // rotate back, we now have it forced into allowed angle
  spatialState.bodyAngle = spatialState.bodyDirectionVec.GetAngle2D(Vector3(0, -1, 0));

  previousPosition2D = position;
}

void HumanoidBase::CalculateFactualSpatialState() {
  spatialState.foot = currentAnim->anim->GetOutgoingFoot();

  if (currentAnim->anim->GetVariable("outgoing_special_state").compare("") != 0) {
    spatialState.floatVelocity = 0;
    spatialState.enumVelocity = e_Velocity_Idle;
    spatialState.movement = Vector3(0);
  }
}

void HumanoidBase::AddTripCommandToQueue(PlayerCommandQueue& commandQueue,
                                         const Vector3& tripVector, int tripType) {
  if (tripType == 1) {
    commandQueue.push_back(GetTripCommand(tripDirection, tripType));
  } else {
    // allow both types 2 and 3, but prefer the right one
    int otherTripType = 3;
    if (tripType == 3)
      otherTripType = 2;
    commandQueue.push_back(GetTripCommand(tripDirection, tripType));
    commandQueue.push_back(GetTripCommand(tripDirection, otherTripType));
    commandQueue.push_back(GetTripCommand(tripDirection, 1));
  }
}

PlayerCommand HumanoidBase::GetTripCommand(const Vector3& tripVector, int tripType) {
  PlayerCommand command;
  command.desiredFunctionType = e_FunctionType_Trip;
  command.useDesiredMovement = false;
  command.useDesiredTripDirection = true;
  command.desiredTripDirection = tripVector;
  command.desiredVelocityFloat = spatialState.floatVelocity;  // e_Velocity_Sprint;
  command.useTripType = true;
  command.tripType = tripType;
  return command;
}

PlayerCommand HumanoidBase::GetBasicMovementCommand(const Vector3& desiredDirection,
                                                    float velocityFloat) {
  PlayerCommand command;
  command.desiredFunctionType = e_FunctionType_Movement;
  command.useDesiredMovement = true;
  command.useDesiredLookAt = true;
  command.desiredDirection = spatialState.directionVec;
  command.desiredVelocityFloat = velocityFloat;
  command.desiredLookAt = spatialState.position + command.desiredDirection * 10.0f;
  return command;
}

void HumanoidBase::SetFootSimilarityPredicate(e_Foot desiredFoot) const {
  predicate_DesiredFoot = desiredFoot;
}

bool HumanoidBase::CompareFootSimilarity(int animIndex1, int animIndex2) const {
  int one = 1;
  int two = 1;
  if (anims->GetAnim(animIndex1)->GetCurrentFoot() == predicate_DesiredFoot)
    one = 0;
  if (anims->GetAnim(animIndex2)->GetCurrentFoot() == predicate_DesiredFoot)
    two = 0;
  if (FloatToEnumVelocity(anims->GetAnim(animIndex1)->GetIncomingVelocity()) == e_Velocity_Idle)
    one = 0;
  if (FloatToEnumVelocity(anims->GetAnim(animIndex2)->GetIncomingVelocity()) == e_Velocity_Idle)
    two = 0;
  return one < two;
}

void HumanoidBase::SetIncomingVelocitySimilarityPredicate(e_Velocity velocity) const {
  predicate_IncomingVelocity = velocity;
}

bool HumanoidBase::CompareIncomingVelocitySimilarity(int animIndex1, int animIndex2) const {
  /* old version
  float rating1 = fabs(clamp(RangeVelocity(anims->GetAnim(animIndex1)->GetIncomingVelocity()) -
  EnumToFloatVelocity(predicate_IncomingVelocity), -sprintVelocity, sprintVelocity)); float rating2
  = fabs(clamp(RangeVelocity(anims->GetAnim(animIndex2)->GetIncomingVelocity()) -
  EnumToFloatVelocity(predicate_IncomingVelocity), -sprintVelocity, sprintVelocity));
  */

  int currentVelocityID = GetVelocityID(predicate_IncomingVelocity);

  // rate difference anim incoming / actual incoming
  int anim1_incomingVelocityID =
      GetVelocityID(FloatToEnumVelocity(anims->GetAnim(animIndex1)->GetIncomingVelocity()));
  int anim2_incomingVelocityID =
      GetVelocityID(FloatToEnumVelocity(anims->GetAnim(animIndex2)->GetIncomingVelocity()));
  float rating1 = fabs(clamp(anim1_incomingVelocityID - currentVelocityID, -3, 3));
  float rating2 = fabs(clamp(anim2_incomingVelocityID - currentVelocityID, -3, 3));

  // also add a penalty for anim incoming velocities which aren't between actual incoming and anim
  // outgoing
  int anim1_outgoingVelocityID =
      GetVelocityID(FloatToEnumVelocity(anims->GetAnim(animIndex1)->GetOutgoingVelocity()));
  int anim2_outgoingVelocityID =
      GetVelocityID(FloatToEnumVelocity(anims->GetAnim(animIndex2)->GetOutgoingVelocity()));
  if (anim1_incomingVelocityID > std::max(currentVelocityID, anim1_outgoingVelocityID))
    rating1 += 0.5f;
  if (anim1_incomingVelocityID < std::min(currentVelocityID, anim1_outgoingVelocityID))
    rating1 += 0.5f;
  if (anim2_incomingVelocityID > std::max(currentVelocityID, anim2_outgoingVelocityID))
    rating2 += 0.5f;
  if (anim2_incomingVelocityID < std::min(currentVelocityID, anim2_outgoingVelocityID))
    rating2 += 0.5f;

  return rating1 < rating2;
}

void HumanoidBase::SetMovementSimilarityPredicate(const Vector3& relDesiredDirection,
                                                  e_Velocity desiredVelocity) const {
  predicate_RelDesiredDirection = relDesiredDirection;
  predicate_DesiredVelocity = desiredVelocity;
  // if (relDesiredDirection.GetDotProduct(Vector3(0, -1, 0)) < 0) predicate_DesiredVelocity =
  // e_Velocity_Idle;
  //  this isn't working all too well: if targetmovement is set to 0 (aka corneringbias towards 1),
  //  both dribble @ 0 deg and dribble @ 90 deg will be the same distance (from 0), so still no
  //  preference for braking straight
  predicate_CorneringBias =
      CalculateBiasForFastCornering(Vector3(0, -1.0f * spatialState.floatVelocity, 0),
                                    relDesiredDirection * EnumToFloatVelocity(desiredVelocity),
                                    1.0f, 0.9f);  // anim space values!
}

float HumanoidBase::GetMovementSimilarity(int animIndex, const Vector3& relDesiredDirection,
                                          e_Velocity desiredVelocity, float corneringBias) const {
  Vector3 desiredMovement = relDesiredDirection * EnumToFloatVelocity(desiredVelocity);

  Vector3 outgoingDirection =
      ForceIntoPreferredDirectionVec(anims->GetAnim(animIndex)->GetOutgoingDirection());
  float outgoingVelocity = RangeVelocity(anims->GetAnim(animIndex)->GetOutgoingVelocity());
  Vector3 outgoingMovement = outgoingDirection * outgoingVelocity;

  // anims that end at lower velocities have an advantage: they don't get dragged into the
  // currentmovement that much thus: have a bias that is higher at higher outgoing velocities, which
  // means anim outgoingmovement gets more % of current movement and less % of their own disabled
  // for now - the new physics system disregards most of the anims movement anyway :) *enabled
  // again: altered the physics system so that it will regard anim movement more, so this became
  // useful again for proper hard cornering

  // alternative to this system (drags back movement)
  // outgoingMovement += -desiredMovement.GetNormalized(0) * outgoingMovement.GetLength() * 0.5f;
  // desiredMovement = desiredMovement.GetNormalized(0) * clamp(desiredMovement.GetLength() - 0.8f,
  // idleVelocity, sprintVelocity);

  desiredMovement = desiredMovement * (1.0f - corneringBias);

  float value = (desiredMovement - outgoingMovement).GetLength();

  value -= fabs(relDesiredDirection.GetDotProduct(outgoingDirection)) *
           4.0f;  // prefer straight lines (towards/away from desired outgoing)

  /* disabled quantization:
    // maximum quantization (20 degree angle @ dribble velocity, smallest distance to be measured)
    // faulty calculation (cornering distance instead of straight line) for optimization, makes
    little difference anyway for 20 degrees float maxQuant = (dribbleVelocity * 2.0f * pi) / (360.0f
    / 20.0f);// * (1.0 - velocityBias * 0.5) // == ~1.22 at the moment of writing
    //float maxQuant = sqrt(2.0f * pow(dribbleVelocity, 2.0f) * (1.0f - cos(pi / 180.0f * 20.0f)));
    // the actual correct calculation (straight line)

    // add safety
    maxQuant *= 0.8f;

    // quantize
    value /= maxQuant;
    value = round(value);
    value *= maxQuant;
  */

  // never turn the wrong way around ** BUGGY, causes weird acceleration when we want idle velo **
  // if (fabs(outgoingDirection.GetAngle2D() - relDesiredDirection.GetAngle2D()) > pi) value +=
  // 100000;

  return value;
}

bool HumanoidBase::CompareMovementSimilarity(int animIndex1, int animIndex2) const {
  float rating1 = GetMovementSimilarity(animIndex1, predicate_RelDesiredDirection,
                                        predicate_DesiredVelocity, predicate_CorneringBias);
  float rating2 = GetMovementSimilarity(animIndex2, predicate_RelDesiredDirection,
                                        predicate_DesiredVelocity, predicate_CorneringBias);
  return rating1 < rating2;
}

bool HumanoidBase::CompareDirectionSimilarity(int animIndex1, int animIndex2) const {
  float rating1 = fabs(
      predicate_RelDesiredDirection.GetAngle2D(anims->GetAnim(animIndex1)->GetOutgoingDirection()));
  float rating2 = fabs(
      predicate_RelDesiredDirection.GetAngle2D(anims->GetAnim(animIndex2)->GetOutgoingDirection()));
  return rating1 < rating2;
}

bool HumanoidBase::CompareOutgoingVelocitySimilarity(int animIndex1, int animIndex2) const {
  float rating1 = fabs(clamp(RangeVelocity(anims->GetAnim(animIndex1)->GetOutgoingVelocity()) -
                                 EnumToFloatVelocity(predicate_DesiredVelocity),
                             -sprintVelocity, sprintVelocity));
  float rating2 = fabs(clamp(RangeVelocity(anims->GetAnim(animIndex2)->GetOutgoingVelocity()) -
                                 EnumToFloatVelocity(predicate_DesiredVelocity),
                             -sprintVelocity, sprintVelocity));
  return rating1 < rating2;
}

void HumanoidBase::SetIncomingBodyDirectionSimilarityPredicate(
    const Vector3& relIncomingBodyDirection) const {
  predicate_RelIncomingBodyDirection = relIncomingBodyDirection;
}

bool HumanoidBase::CompareIncomingBodyDirectionSimilarity(int animIndex1, int animIndex2) const {
  float rating1 =
      fabs(ForceIntoAllowedBodyDirectionVec(anims->GetAnim(animIndex1)->GetIncomingBodyDirection())
               .GetAngle2D(ForceIntoAllowedBodyDirectionVec(predicate_RelIncomingBodyDirection))) /
      pi;
  float rating2 =
      fabs(ForceIntoAllowedBodyDirectionVec(anims->GetAnim(animIndex2)->GetIncomingBodyDirection())
               .GetAngle2D(ForceIntoAllowedBodyDirectionVec(predicate_RelIncomingBodyDirection))) /
      pi;
  if (FloatToEnumVelocity(anims->GetAnim(animIndex1)->GetIncomingVelocity()) == e_Velocity_Idle)
    rating1 = 0;  //-1;
  if (FloatToEnumVelocity(anims->GetAnim(animIndex2)->GetIncomingVelocity()) == e_Velocity_Idle)
    rating2 = 0;  //-1;

  return rating1 < rating2;
}

void HumanoidBase::SetBodyDirectionSimilarityPredicate(const Vector3& lookAt) const {
  predicate_LookAt = lookAt;
}

bool HumanoidBase::CompareBodyDirectionSimilarity(int animIndex1, int animIndex2) const {
  Animation* a1 = anims->GetAnim(animIndex1);
  Animation* a2 = anims->GetAnim(animIndex2);

  float translationFactor = 1.0f;
  Vector3 relDesiredBodyDirection1 =
      ((predicate_LookAt - spatialState.position).GetRotated2D(-spatialState.angle) -
       a1->GetTranslation() * translationFactor)
          .GetNormalized(Vector3(0, -1, 0));
  Vector3 relDesiredBodyDirection2 =
      ((predicate_LookAt - spatialState.position).GetRotated2D(-spatialState.angle) -
       a2->GetTranslation() * translationFactor)
          .GetNormalized(Vector3(0, -1, 0));

  /* this is quirky somehow; when accelerating, sometimes the humanoid will actually go 135 when it
  shouldn't. could debug it, but then again, maybe KISS is a better idea; this whole setup seems a
  bit overly complicated. probably should look for solution elsewhere

  // prefer 'lower angled' anim (so from 0 to 45, use 0, from 45 to 135, use 45)
  // doesn't work when ending idle
    if (anims->GetAnim(animIndex1)->GetAnimType().compare("movement") == 0) {
    if (anims->GetAnim(animIndex1)->GetOutgoingVelocity() > idleDribbleSwitch &&
        anims->GetAnim(animIndex2)->GetOutgoingVelocity() > idleDribbleSwitch) {

      float origAngleBias = 0.5f;

      radian a1 = relDesiredBodyDirection1.GetAngle2D(Vector3(0, -1, 0));
      radian d1 = 0;
      if (fabs(a1) > 0.75f * pi) d1 = 0.75f * pi * signSide(a1);
      else if (fabs(a1) > 0.25f * pi) d1 = 0.25f * pi * signSide(a1);
      relDesiredBodyDirection1 = Vector3(0, -1, 0).GetRotated2D(d1 * (1.0f - origAngleBias) + a1 *
  origAngleBias);

      radian a2 = relDesiredBodyDirection2.GetAngle2D(Vector3(0, -1, 0));
      radian d2 = 0;
      if (fabs(a2) > 0.75f * pi) d2 = 0.75f * pi * signSide(a2);
      else if (fabs(a2) > 0.25f * pi) d2 = 0.25f * pi * signSide(a2);
      relDesiredBodyDirection2 = Vector3(0, -1, 0).GetRotated2D(d2 * (1.0f - origAngleBias) + a2 *
  origAngleBias);
    }
  }
  */

  // this version corrects for rotation smuggle; we will probably end up walking in a direction a
  // bit rotated towards the user desired direction, instead of pure anim direction. we need some
  // heuristic to use that fact, because else, we may end up looking in the wrong direction somewhat
  // radian outgoingAngle1 = FixAngle(((a1->GetOutgoingDirection() + predicate_RelDesiredDirection *
  // 0.2f).GetNormalized()).GetAngle2D()); radian outgoingAngle2 =
  // FixAngle(((a2->GetOutgoingDirection() + predicate_RelDesiredDirection *
  // 0.2f).GetNormalized()).GetAngle2D());
  radian maxAngleSmuggle =
      0.1f *
      pi;  // mind you, for anims ending idle, this shouldn't be >= 0.125f * pi, because then we end
           // up allowing multiple outgoing angles. after all, outgoing direction will be skewed by
           // this value as max, which will make outgoing body direction follow in the same dir but
           // since idle anims don't have outgoing body directions, it will just change their
           // outgoing directions and they will be pointing in exactly the same direction
  radian outgoingAngle1 =
      a1->GetOutgoingDirection()
          .GetRotated2D(clamp(predicate_RelDesiredDirection.GetAngle2D(a1->GetOutgoingDirection()),
                              -maxAngleSmuggle, maxAngleSmuggle))
          .GetAngle2D(Vector3(0, -1, 0));
  radian outgoingAngle2 =
      a2->GetOutgoingDirection()
          .GetRotated2D(clamp(predicate_RelDesiredDirection.GetAngle2D(a2->GetOutgoingDirection()),
                              -maxAngleSmuggle, maxAngleSmuggle))
          .GetAngle2D(Vector3(0, -1, 0));
  Vector3 predictedOutgoingBodyDirection1 =
      a1->GetOutgoingBodyDirection().GetRotated2D(outgoingAngle1);
  Vector3 predictedOutgoingBodyDirection2 =
      a2->GetOutgoingBodyDirection().GetRotated2D(outgoingAngle2);
  radian rating1 = fabs(predictedOutgoingBodyDirection1.GetAngle2D(relDesiredBodyDirection1));
  radian rating2 = fabs(predictedOutgoingBodyDirection2.GetAngle2D(relDesiredBodyDirection2));

  // penalty for body angles (as opposed to straight forward), to get a slight preference for
  // forward angles
  rating1 += fabs(a1->GetOutgoingBodyAngle()) * 0.05f;
  rating2 += fabs(a2->GetOutgoingBodyAngle()) * 0.05f;

  // quantize
  // rating1 = round(rating1 * 4.0);
  // rating2 = round(rating2 * 4.0);
  // rating1 = round((rating1 / pi) * 4.0);
  // rating2 = round((rating2 / pi) * 4.0);

  return rating1 < rating2;
}

void HumanoidBase::SetTripDirectionSimilarityPredicate(
    const Vector3& relDesiredTripDirection) const {
  predicate_RelDesiredTripDirection = relDesiredTripDirection;
}

bool HumanoidBase::CompareTripDirectionSimilarity(int animIndex1, int animIndex2) const {
  float rating1 = -GetVectorFromString(anims->GetAnim(animIndex1)->GetVariable("bumpdirection"))
                       .GetDotProduct(predicate_RelDesiredTripDirection);
  float rating2 = -GetVectorFromString(anims->GetAnim(animIndex2)->GetVariable("bumpdirection"))
                       .GetDotProduct(predicate_RelDesiredTripDirection);
  return rating1 < rating2;
}

void HumanoidBase::SetBallDirectionSimilarityPredicate(
    const Vector3& relDesiredBallDirection) const {
  predicate_RelDesiredBallDirection = relDesiredBallDirection;
}

bool HumanoidBase::CompareBallDirectionSimilarity(int animIndex1, int animIndex2) const {
  float rating1 = -GetVectorFromString(anims->GetAnim(animIndex1)->GetVariable("balldirection"))
                       .Get2D()
                       .GetDotProduct(predicate_RelDesiredBallDirection);
  float rating2 = -GetVectorFromString(anims->GetAnim(animIndex2)->GetVariable("balldirection"))
                       .Get2D()
                       .GetDotProduct(predicate_RelDesiredBallDirection);
  return rating1 < rating2;
}

bool HumanoidBase::CompareBaseanimSimilarity(int animIndex1, int animIndex2) const {
  bool isBase1 = (anims->GetAnim(animIndex1)->GetVariable("baseanim").compare("true") == 0);
  bool isBase2 = (anims->GetAnim(animIndex2)->GetVariable("baseanim").compare("true") == 0);

  if (isBase1 == true && isBase2 == false)
    return true;
  return false;
}

bool HumanoidBase::CompareCatchOrDeflect(int animIndex1, int animIndex2) const {
  bool catch1 = (anims->GetAnim(animIndex1)->GetVariable("outgoing_retain_state").compare("") != 0);
  bool catch2 = (anims->GetAnim(animIndex2)->GetVariable("outgoing_retain_state").compare("") != 0);

  if (catch1 == true && catch2 == false)
    return true;
  return false;
}

void HumanoidBase::SetNumericVariableSimilarityPredicate(const std::string& varName,
                                                         float desiredValue) const {
  predicate_NumericVariableName = varName;
  predicate_NumericVariableValue = desiredValue;
}

bool HumanoidBase::CompareNumericVariable(int animIndex1, int animIndex2) const {
  return fabs(atof(anims->GetAnim(animIndex1)
                       ->GetVariable(predicate_NumericVariableName.c_str())
                       .c_str()) -
              predicate_NumericVariableValue) <
         fabs(atof(anims->GetAnim(animIndex2)
                       ->GetVariable(predicate_NumericVariableName.c_str())
                       .c_str()) -
              predicate_NumericVariableValue);
}

Vector3 HumanoidBase::CalculatePhysicsVector(Animation* anim, bool useDesiredMovement,
                                             const Vector3& desiredMovement,
                                             bool useDesiredBodyDirection,
                                             const Vector3& desiredBodyDirectionRel,
                                             std::vector<Vector3>& positions_ret,
                                             radian& rotationOffset_ret) const {
  positions_ret.clear();

  int animTouchFrame = atoi(anim->GetVariable("touchframe").c_str());
  bool touch = (animTouchFrame > 0);

  float stat_agility = player->GetStat("physical_agility");
  float stat_acceleration = player->GetStat("physical_acceleration");
  float stat_velocity = player->GetStat("physical_velocity");
  float stat_dribble = player->GetStat("technical_dribble");

  float incomingSwitchBias = 0.0f;  // anything other than 0.0 may result in unpuristic behavior
  float outgoingSwitchBias = 0.0f;

  const std::string& animType = anim->GetAnimType();

  if (animType == "ballcontrol") {
    outgoingSwitchBias = 0.0f;
  } else if (animType == "trap") {
    outgoingSwitchBias = 0.0f;
  } else if (animType == "interfere") {
    outgoingSwitchBias = 0.0f;
  } else if (animType == "deflect") {
    outgoingSwitchBias = 1.0f;
  } else if (animType == "sliding") {
    outgoingSwitchBias = 0.0f;
  } else if (animType == "special") {
    outgoingSwitchBias = 1.0f;
  } else if (animType == "trip") {
    outgoingSwitchBias = 0.5f;  // direction partly predecided by collision function in match class
  } else if (touch) {
    outgoingSwitchBias = 1.0f;
  }

  if (anim->GetVariable("incoming_special_state").compare("") != 0 ||
      anim->GetVariable("outgoing_special_state").compare("") != 0)
    outgoingSwitchBias = 1.0f;

  Vector3 animIncomingMovement = Vector3(0, -1, 0).GetRotated2D(spatialState.angle) *
                                 RangeVelocity(anim->GetIncomingVelocity());
  Vector3 adaptedCurrentMovement = animIncomingMovement * incomingSwitchBias +
                                   spatialState.movement * (1.0f - incomingSwitchBias);

  Vector3 predictedOutgoingMovement = anim->GetOutgoingMovement().GetRotated2D(spatialState.angle);
  Vector3 velocifiedDesiredMovement =
      (useDesiredMovement) ? desiredMovement : predictedOutgoingMovement;

  assert(desiredMovement.coords[2] == 0.0f);

  Vector3 adaptedDesiredMovement = predictedOutgoingMovement * outgoingSwitchBias +
                                   velocifiedDesiredMovement * (1.0f - outgoingSwitchBias);
  assert(predictedOutgoingMovement.coords[2] == 0.0f);
  assert(velocifiedDesiredMovement.coords[2] == 0.0f);
  assert(adaptedDesiredMovement.coords[2] == 0.0f);

  float maxVelocity = player->GetMaxVelocity();
  // Running with the ball costs pace; good dribblers lose less (2026.21.4, was a flat 0.92).
  if (touch)
    maxVelocity *= 0.86f + 0.08f * clamp(stat_dribble, 0.0f, 1.0f);

  Vector3 resultingMovement;

  const int timeStep_ms = 10;

  bool isBaseAnim = (anim->GetVariable("baseanim").compare("true") == 0);

  float difficultyFactor = atof(anim->GetVariable("animdifficultyfactor").c_str());
  float difficultyPenaltyFactor =
      std::pow(clamp((difficultyFactor - 0.0f) *
                         (1.0f - (stat_agility * 0.2f + stat_acceleration * 0.2f)) * 2.0f,
                     0.0f, 1.0f),
               0.7f);

  float powerFactor =
      1.0f -
      clamp(
          std::pow(player->GetLastTouchBias(1000), 0.8f) * (0.8f - stat_dribble * 0.3f), 0.0f,
          0.4f);  // todo: put lasttouchbias thing in loop, so it'll change over time (in that loop)
  // moved to per ms timeloop penalty
  powerFactor *= 1.0f - clamp(decayingPositionOffset.GetLength() *
                                      (10.0f - player->GetStat("physical_balance") * 5.0f) -
                                  0.1f,
                              0.0f, 0.3f);

  // if (player->GetDebug()) printf("physicsvector factors: %f, %f\n", difficultyPenaltyFactor,
  // powerFactor);

  Vector3 temporalMovement = adaptedCurrentMovement;

  assert(adaptedCurrentMovement.coords[2] == 0.0f);
  assert(adaptedDesiredMovement.coords[2] == 0.0f);

  // orig anim positions

  const std::vector<Vector3>& origPositionCache = match->GetAnimPositionCache(anim);

  Vector3 currentPosition;

  // amount of pure physics that 'shines through' pure anim
  float physicsBias = 1.0f;
  // angle deviation away from anim
  radian maxAngleMod_underAnimAngle = 0.125f * pi;
  radian maxAngleMod_overAnimAngle = 0.125f * pi;
  radian maxAngleMod_straightAnimAngle = 0.125f * pi;
  if (touch) {
    float bonus =
        1.0f - std::pow(NormalizedClamp(
                            (adaptedCurrentMovement + predictedOutgoingMovement).GetLength() * 0.5f,
                            0, sprintVelocity),
                        0.8f) *
                   0.8f;
    bonus *=
        0.6f + 0.4f * player->GetStat("technical_ballcontrol");  // todo: shouldn't this be agility?
    maxAngleMod_underAnimAngle = 0.2f * pi * bonus;
    maxAngleMod_overAnimAngle = 0;
    maxAngleMod_straightAnimAngle = 0.1f * pi * bonus;
  }
  if (animType == "sliding") {
    maxAngleMod_underAnimAngle = 0.5f * pi;
    maxAngleMod_overAnimAngle = 0.5f * pi;
    maxAngleMod_straightAnimAngle = 0.5f * pi;
  }

  if (animType == "movement") {
    physicsBias *= 1.0f;
  }

  if (animType == "ballcontrol") {
    physicsBias *= 1.0f;
  }
  if (animType == "trap") {
    physicsBias *= 1.0f;
  }

  if (animType == "shortpass") {
    physicsBias *= 0.0f;
  }
  if (animType == "highpass") {
    physicsBias *= 0.0f;
  }
  if (animType == "shot") {
    physicsBias *= 0.0f;
  }

  if (animType == "interfere") {
    physicsBias *= 0.5f;
  }
  if (animType == "deflect") {
    physicsBias *= 0.0f;
  }

  if (animType == "sliding") {
    physicsBias *= 1.0f;
  }
  if (animType == "trip") {
    if (anim->GetVariable("triptype").compare("1") == 0)
      physicsBias *= 0.5f;
    else
      physicsBias *= 0.0f;
  }

  if (animType == "special") {
    physicsBias *= 0.0f;
  }
  if (anim->GetVariable("incoming_special_state").compare("") != 0) {
    physicsBias *= 0.0f;
  }

  bool mod_AllowRotation = true;
  bool mod_CorneringBraking = false;
  bool mod_PointinessCurve = true;
  bool mod_MaximumAccelDecel = false;
  bool mod_BrakeOnTouch = false;  // may be too pointy for anims near 90 degree
  bool mod_MaxCornering = true;
  bool mod_MaxChange = true;
  bool mod_AirResistance = true;
  bool mod_CheatBodyDirection = false;

  float accelerationMultiplier = 0.5f + _cache_AccelerationFactor;

  // rotate anim towards desired angle

  radian toDesiredAngle_capped = 0;
  if (mod_AllowRotation && physicsBias > 0.0f) {
    Vector3 animOutgoingVector = predictedOutgoingMovement.GetNormalized(0);
    if (FloatToEnumVelocity(predictedOutgoingMovement.GetLength()) == e_Velocity_Idle)
      animOutgoingVector = anim->GetOutgoingDirection().GetRotated2D(spatialState.angle);
    Vector3 desiredVector = adaptedDesiredMovement.GetNormalized(0);
    if (FloatToEnumVelocity(adaptedDesiredMovement.GetLength()) == e_Velocity_Idle)
      desiredVector = desiredBodyDirectionRel.GetRotated2D(spatialState.angle);
    radian toDesiredAngle = desiredVector.GetAngle2D(animOutgoingVector);
    if (fabs(toDesiredAngle) <= 0.5f * pi ||
        animType == "sliding") {  // if we want > x degrees, just skip it to next anim,
                                  // it'll only look weird otherwise

      radian animChange = animOutgoingVector.GetAngle2D(spatialState.directionVec);
      if (fabs(animChange) > 0.06f * pi) {
        int sign = signSide(animChange);
        if (signSide(toDesiredAngle) == sign) {
          toDesiredAngle_capped =
              clamp(toDesiredAngle, -maxAngleMod_overAnimAngle, maxAngleMod_overAnimAngle);
        } else {
          toDesiredAngle_capped =
              clamp(toDesiredAngle, -maxAngleMod_underAnimAngle, maxAngleMod_underAnimAngle);
        }
      } else {
        // straight ahead anim, has no specific side.
        toDesiredAngle_capped =
            clamp(toDesiredAngle, -maxAngleMod_straightAnimAngle, maxAngleMod_straightAnimAngle);
      }
      // printf("animChange: %f radians, to desired angle: %f radians, sign: %i, sign side of to
      // desired angle: %i, resulting capped angle: %f radians\n", animChange, toDesiredAngle, sign,
      // signSide(toDesiredAngle), toDesiredAngle_capped);
    }
  }

  float maximumOutgoingVelocity = sprintVelocity;
  // brake on cornering
  if (mod_CorneringBraking) {
    float brakeBias = 0.8f;
    brakeBias *= (touch) ? 1.0f : 0.8f;
    brakeBias *= (1.0f - stat_agility * 0.2f);

    Vector3 animOutgoingMovement = anim->GetOutgoingMovement();
    animOutgoingMovement.Rotate2D(toDesiredAngle_capped);
    brakeBias *=
        std::pow(NormalizedClamp(spatialState.floatVelocity, idleVelocity, sprintVelocity - 0.5f),
                 0.8f);  // 0.5f);
    float maxVelo =
        sprintVelocity *
        ((1.0f - brakeBias) +
         ((1.0f -
           std::pow(fabs(animOutgoingMovement.GetNormalized(0).GetAngle2D(Vector3(0, -1, 0)) / pi),
                    0.5f)) *
          brakeBias));
    maximumOutgoingVelocity = maxVelo;
  }

  // --- loop da loop
  // ------------------------------------------------------------------------------------------------------------------------------------------
  for (int time_ms = 0; time_ms < anim->GetFrameCount() * 10; time_ms += timeStep_ms) {
    // start with +1, because we want to influence the first frame as well
    // as for finishing, finish with frameBias = 1.0, even if the last frame is 'spiritually' the
    // one-to-last, since the first frame of the next anim is actually 'same-tempered' as the
    // current anim's last frame. however, it works best to have all values 'done' at this
    // one-to-last frame, so the next anim can read out these correct (new starting) values.
    float frameBias = (time_ms + 10) / (float)((anim->GetEffectiveFrameCount() + 1) * 10);

    float lagExp = 1.0f;
    if (mod_PointinessCurve && physicsBias > 0.0f &&
        (animType == "ballcontrol" || animType == "movement")) {
      lagExp = 1.4f - _cache_AgilityFactor * 0.8f;
      lagExp *= 1.2f - stat_agility * 0.4f;
      if (touch) {
        lagExp += -0.1f + clamp(difficultyFactor * 0.4f, 0.0f, 0.5f);
      } else {
        lagExp += -0.2f + clamp(difficultyFactor * 0.2f, 0.0f, 0.2f);
      }

      // 2027.55: under the thumb the body goes the new way at once, not in the second half of
      // the clip (straight running is unaffected: there the curve has nothing to turn).
      if (player->GetExternalController() && std::fabs(anim->GetOutgoingAngle()) > .45f)
        lagExp *= .62f;

      lagExp = clamp(lagExp, 0.25f, 4.0f);
      if (touch && time_ms < animTouchFrame * 10)
        lagExp = std::max(
            lagExp,
            0.7f);  // else, we could 'miss' the ball because we're already turned around too much

      lagExp = lagExp * physicsBias + 1.0f * (1.0f - physicsBias);
    }
    float adaptedFrameBias = pow(frameBias, lagExp);
    Vector3 animMovement =
        CalculateMovementAtFrame(origPositionCache,
                                 anim->GetEffectiveFrameCount() * adaptedFrameBias, 1)
            .GetRotated2D(spatialState.angle);

    float animVelo = animMovement.GetLength();
    Vector3 adaptedAnimMovement = animMovement;
    float adaptedAnimVelo = animVelo;

    const bool scalableMovementAnimation =
        animType == "movement" || animType == "ballcontrol" || animType == "trap";

    // Scale human-controlled dribble and run root movement while leaving the
    // canonical numeric bands intact for animation selection.
    if (player->GetExternalController() && scalableMovementAnimation) {
      const e_Velocity animationVelocity = FloatToEnumVelocity(anim->GetOutgoingVelocity());
      float configuredVelocity = 0.0f;
      float canonicalVelocity = 0.0f;
      if (animationVelocity == e_Velocity_Dribble) {
        configuredVelocity =
            ReadConfiguredHumanSpeed(*GetConfiguration(), HumanSpeedType::SlowDribble);
        canonicalVelocity = dribbleVelocity;
      } else if (animationVelocity == e_Velocity_Walk) {
        configuredVelocity = ReadConfiguredHumanSpeed(*GetConfiguration(), HumanSpeedType::Run);
        canonicalVelocity = walkVelocity;
      }
      if (canonicalVelocity > 0.0f) {
        adaptedAnimVelo = animVelo * configuredVelocity / canonicalVelocity;
        adaptedAnimMovement = adaptedAnimMovement.GetNormalized(0) * adaptedAnimVelo;
      }
    }

    // adapt sprint velocity to player's max velocity stat

    if (animVelo > walkSprintSwitch && scalableMovementAnimation) {
      // Human sprint settings are an explicit cap as well as a boost. Without
      // scaling down here, the animation's canonical 8 m/s root motion leaves
      // the lowest slider values stuck above their requested speed.
      const bool humanControlled = player->GetExternalController() != nullptr;
      if (humanControlled || maxVelocity > animVelo) {
        adaptedAnimVelo = StretchSprintTo(animVelo, animSprintVelocity, maxVelocity);
        adaptedAnimMovement = adaptedAnimMovement.GetNormalized(0) * adaptedAnimVelo;
      }
    }

    float maxSlower = 1.6f;  // rationale: don't want to end up below dribbleVelocity -
                             // idleDribbleSwitch (= change velocity)
    if (touch)
      maxSlower = 1.2f;
    float maxFaster = 0.0f;
    if (touch)
      maxFaster = 0.0f;
    if (temporalMovement.GetLength() > adaptedAnimVelo)
      maxFaster = std::min(
          0.0f + 1.0f * (1.0f - frameBias),
          std::max(maxFaster,
                   temporalMovement.GetLength() -
                       adaptedAnimVelo));  // ..already going faster.. well okay, allow this
    if (maxFaster > 0)
      maxFaster *= std::max(0.0f, adaptedAnimMovement.GetNormalizedMax(1.0f).GetDotProduct(
                                      adaptedDesiredMovement.GetNormalized(
                                          0)));  // only go faster if it's in the right direction
    if (animType == "sliding")
      maxFaster = 100;
    float desiredVelocity = adaptedDesiredMovement.GetLength();
    adaptedAnimVelo =
        clamp(desiredVelocity, adaptedAnimVelo - maxSlower, adaptedAnimVelo + maxFaster);
    adaptedAnimMovement = adaptedAnimMovement.GetNormalized(0) * adaptedAnimVelo;

    if (mod_CorneringBraking) {
      float frameBiasedMaximumOutgoingVelocity =
          sprintVelocity * (1.0f - frameBias) + maximumOutgoingVelocity * frameBias;
      if (adaptedAnimVelo > frameBiasedMaximumOutgoingVelocity) {
        adaptedAnimVelo = frameBiasedMaximumOutgoingVelocity;
        adaptedAnimMovement = adaptedAnimMovement.GetNormalized(0) * adaptedAnimVelo;
      }
    }

    if (mod_MaximumAccelDecel) {
      // this is basically meant to enforce transitions to be smoother, disallowing bizarre steps.
      // however, with low enough max values, it can also serve as a physics slowness thing. in that
      // regard, the maxaccel part is somewhat similar to the air resistance mod below. they can
      // live together; this one can serve as a constant maximum, and the air resistance as a
      // velocity-based maximum. update: decided to not let them live together, this should now
      // purely be used for capping transition speed
      float maxAccelMPS = 20.0f;
      float maxDecelMPS = 20.0f;
      float currentVelo = temporalMovement.GetLength();
      float veloChangeMPS = (adaptedAnimVelo - currentVelo) / ((float)timeStep_ms * 0.001f);
      if (veloChangeMPS < -maxDecelMPS || veloChangeMPS > maxAccelMPS) {
        adaptedAnimVelo = currentVelo + clamp(veloChangeMPS, -maxDecelMPS, maxAccelMPS) *
                                            ((float)timeStep_ms * 0.001f);
        adaptedAnimMovement = adaptedAnimMovement.GetNormalized(0) * adaptedAnimVelo;
      }
    }

    Vector3 resultingPhysicsMovement = adaptedAnimMovement;

    // angle
    resultingPhysicsMovement = resultingPhysicsMovement.GetRotated2D(
        toDesiredAngle_capped * frameBias);  // * pow(frameBias, 0.6f));

    // --- stay true to anim?
    // -----------------------------------------------------------------------------------------------------------------------

    resultingPhysicsMovement =
        resultingPhysicsMovement * physicsBias + animMovement * (1.0f - physicsBias);

    // that's it, we now know where we want to go in life

    Vector3 toDesired = (resultingPhysicsMovement - temporalMovement);

    // --- end
    // --------------------------------------------------------------------------------------------------------------------------------------

    assert(toDesired.coords[2] == 0.0f);

    float penaltyBreakFactor = 0.0f;
    if (mod_BrakeOnTouch) {
      // slow down after touching ball
      // (precalc at touchframe, because temporalMovement will change because of this, so if we
      // don't precalc then changing numBrakeFrames will change the amount of effect)
      int numBrakeFrames = 15;
      if (touch && time_ms >= animTouchFrame * 10 &&
          time_ms < (animTouchFrame + numBrakeFrames) * 10) {
        int brakeFramesInto = (time_ms - (animTouchFrame * 10)) / 10;
        float brakeFrameFactor = std::pow(1.0f - (brakeFramesInto / (float)numBrakeFrames), 0.5f);

        float touchBrakeFactor = 0.3f;

        float touchDifficultyFactor =
            clamp((difficultyFactor + 0.7f) * (1.0f - stat_dribble * 0.4f), 0.0, 1.0f);
        touchDifficultyFactor *=
            1.0f - std::pow(fabs(anim->GetOutgoingAngle()) / pi,
                            0.75f);  // don't help with braking (when going nearer 180 deg)

        float veloFactor =
            NormalizedClamp(temporalMovement.GetLength(), walkVelocity, sprintVelocity);

        penaltyBreakFactor =
            touchDifficultyFactor * veloFactor * brakeFrameFactor * touchBrakeFactor;
      }
    }

    /* part of new method, but needs some debugging/unittesting
    // increase over multiple frames for smoother effect, and so we get a proper effect even if
    maxChange isn't very high int numBrakeFrames = 5; if (touch && time_ms >= animTouchFrame * 10 &&
    time_ms < (animTouchFrame + numBrakeFrames) * 10) { int framesInto = (time_ms - (animTouchFrame
    * 10)) / 10; toDesired += -temporalMovement.GetNormalized(0) * (ballTouchSlowdownAmount /
    (float)(numBrakeFrames - framesInto));
      // if (player->GetDebug()) {
      //   printf("divisor: %i, frame %i, time: %i, vector: ", numBrakeFrames, animTouchFrame,
    time_ms);
      //   ballTouchSlowdownVector.Print();
      // }
    }
    */

    if (mod_MaxCornering) {
      Vector3 predictedMovement = temporalMovement + toDesired;
      float startVelo = idleDribbleSwitch;
      if (temporalMovement.GetLength() > startVelo && predictedMovement.GetLength() > startVelo) {
        radian angle =
            predictedMovement.GetNormalized().GetAngle2D(temporalMovement.GetNormalized());
        float maxAngleFactor = 1.0f * (timeStep_ms / 1000.0f);
        maxAngleFactor *= (0.7f + 0.3f * stat_agility);
        if (!touch)
          maxAngleFactor *= 1.5f;
        else
          // 2026.21.14: with the ball, the dribbling rating decides how sharply a player can
          // cut (x0.97 for a 0.3 dribbler, x1.25 for a 0.9 one); before it was agility only.
          maxAngleFactor *= 0.83f + 0.47f * clamp(stat_dribble, 0.0f, 1.0f);
        radian maxAngle = maxAngleFactor * pi;
        float veloFactor =
            std::pow(NormalizedClamp(temporalMovement.GetLength(), 0, sprintVelocity), 1.0f);
        maxAngle /= (veloFactor + 0.01f);

        if (fabs(angle) > maxAngle) {
          int mode = 1;  // 0: restrict max angle, 1: restrict velocity

          if (mode == 0) {
            Vector3 restrictedPredictedMovement =
                predictedMovement.GetRotated2D((fabs(angle) - maxAngle) * -signSide(angle));
            Vector3 newToDesired = restrictedPredictedMovement - temporalMovement;
            toDesired = newToDesired;
          } else if (mode == 1) {
            radian overAngle = fabs(angle) - maxAngle;                                  // > 0
            toDesired += -temporalMovement * clamp(overAngle / pi * 3.0f, 0.0f, 1.0f);  // was: 3
          }
        }
      }
    }

    if (mod_MaxChange) {
      float maxChange = 0.03f;
      if (animType == "trip")
        maxChange *= 0.7f;
      if (animType == "sliding")
        maxChange = 0.1f;
      // no power first few frames, so transitions are smoother
      // maxChange *= 0.3f + 0.7f * curve(NormalizedClamp(time_ms, 0.0f, 80.0f), 1.0f);
      float veloFactor =
          std::pow(NormalizedClamp(temporalMovement.GetLength(), 0, sprintVelocity), 1.5f);
      float firstStepFactor = veloFactor;
      if (animType == "movement")
        firstStepFactor *= 0.4f;
      maxChange *= (1.0f - firstStepFactor) +
                   firstStepFactor * curve(NormalizedClamp(time_ms, 0.0f, 160.0f), 1.0f);

      maxChange *= 1.2f - veloFactor * 0.4f;

      maxChange *= 0.75f + _cache_AgilityFactor * 0.5f;

      // lose power 'around' touch

      // if (touch && time_ms >= animTouchFrame * 10) {
      //   int influenceFrames = 16; // number of frames to slow down on each 'side' of the
      //   balltouch
      //   //float frameBias = NormalizedClamp(fabs((animTouchFrame * 10) - time_ms), 0,
      //   influenceFrames * 10) * 0.7f + 0.3f; float frameBias = NormalizedClamp(time_ms -
      //   (animTouchFrame * 10), 0, influenceFrames * 10) * 1.0f;// + 0.1f; frameBias =
      //   curve(frameBias, 1.0f); maxChange *= clamp(frameBias, 0.1f, 1.0f);
      // }

      maxChange *= powerFactor;

      float desiredLength = toDesired.GetLength();
      float maxAddition = maxChange * timeStep_ms;

      toDesired.NormalizeMax(std::min(desiredLength, maxAddition));
    }

    // air resistance

    if (mod_AirResistance && animType != "sliding" && animType != "deflect") {
      float veloExp = 1.8f;
      float accelPower = 11.0f * accelerationMultiplier;
      float falloffStartVelo = idleDribbleSwitch;

      if ((temporalMovement + toDesired).GetLength() > falloffStartVelo) {
        // less accelpower on tough anims
        accelPower *= 1.0f - difficultyPenaltyFactor * 0.4f;

        // wolfram alpha to show difference in sin before/after exp order: 10 * (sin(((1.0 - x
        // ^ 2.0) - 0.5) * pi) * 0.5 + 0.5), 10 * ((1.0 - (sin((x - 0.5) * pi) * 0.5 + 0.5)) ^ 2.0)
        // | from x = 0.0 to 1.0

        float veloAirResistanceFactor =
            clamp(std::pow(clamp((temporalMovement.GetLength() - falloffStartVelo) /
                                     (player->GetMaxVelocity() - falloffStartVelo),
                                 0.0f, 1.0f),
                           veloExp),
                  0.0f, 1.0f);

        // simulate footsteps - powered in the middle
        // veloAirResistanceFactor = 1.0f - ((1.0f - veloAirResistanceFactor) * pow(sin(frameBias *
        // pi), 2.0f));

        // circular version
        Vector3 forwardVector;
        if ((temporalMovement + toDesired).GetLength() >
            temporalMovement.GetLength()) {  // outside the 'velocity circle'
          Vector3 destination = temporalMovement + toDesired;
          float velo = temporalMovement.GetLength();
          float accel = destination.GetLength() - velo;
          forwardVector = destination.GetNormalized(0) * accel;
        }

        float accelerationAddition = forwardVector.GetLength();
        // 2026.21.14: biomechanical sprint start (see sprintmodel.hpp); the difficulty penalty
        // of awkward clips still applies. veloAirResistanceFactor/accelPower remain for clarity.
        (void)veloAirResistanceFactor;
        float maxAccelerationMPS =
            ufg::SprintAccelerationLimit(temporalMovement.GetLength(), player->GetMaxVelocity(),
                                         stat_acceleration, _cache_AccelerationFactor) *
            (1.0f - difficultyPenaltyFactor * 0.4f) * player->GetCondition().acceleration;
        float maxAccelerationAddition = maxAccelerationMPS * (timeStep_ms / 1000.0f);
        if (accelerationAddition > maxAccelerationAddition) {
          float remainingFactor = maxAccelerationAddition / accelerationAddition;
          toDesired = toDesired - forwardVector * (1.0f - remainingFactor);
        }
      }
    }

    // 2027.59: the grip of the studs. A clip that ends standing gets there in its own time, evenly.
    if (animType == "movement" || animType == "ballcontrol" || animType == "trap" || animType == "interfere") {
      float grip = ufg::GripLimit(stat_agility, ufg::wet::Grip(match->GetBall()->GetWeatherWetness())) * player->GetCondition().turn;
      if (FloatToEnumVelocity(anim->GetOutgoingVelocity()) == e_Velocity_Idle) {
        const float left = std::max(.02f, (anim->GetFrameCount() - 2) * .01f - time_ms * .001f);
        grip = std::max(grip, temporalMovement.GetLength() / left);
      }
      toDesired.NormalizeMax(grip * (timeStep_ms / 1000.0f));
    }

    // MAKE IT SEW! http://static.wixstatic.com/media/fc58ad_c0ef2d69d98f4f7ba8e7e488f0e28ece.jpg

    Vector3 tmpTemporalMovement = temporalMovement + toDesired;

    // make sure outgoing velocity is of the same idleness as the anim
    if (time_ms >= (anim->GetFrameCount() - 2) * 10) {
      bool hardQuantize = true;
      if (!hardQuantize && anim->GetVariable("outgoing_special_state").compare("") != 0)
        hardQuantize = true;

      if (!hardQuantize) {
        // soft version
        if (FloatToEnumVelocity(anim->GetOutgoingVelocity()) == e_Velocity_Idle &&
            FloatToEnumVelocity(tmpTemporalMovement.GetLength()) != e_Velocity_Idle)
          tmpTemporalMovement.NormalizeTo(idleDribbleSwitch - 0.01f);
        else if (FloatToEnumVelocity(anim->GetOutgoingVelocity()) != e_Velocity_Idle &&
                 FloatToEnumVelocity(tmpTemporalMovement.GetLength()) == e_Velocity_Idle)
          tmpTemporalMovement = anim->GetOutgoingMovement()
                                    .GetRotated2D(spatialState.angle)
                                    .GetNormalizedTo(idleDribbleSwitch + 0.01f);
      } else {
        // hard version
        if (FloatToEnumVelocity(anim->GetOutgoingVelocity()) == e_Velocity_Idle &&
            FloatToEnumVelocity(tmpTemporalMovement.GetLength()) != e_Velocity_Idle)
          tmpTemporalMovement = 0;
        else if (FloatToEnumVelocity(anim->GetOutgoingVelocity()) != e_Velocity_Idle &&
                 FloatToEnumVelocity(tmpTemporalMovement.GetLength()) == e_Velocity_Idle)
          tmpTemporalMovement = anim->GetOutgoingMovement()
                                    .GetRotated2D(spatialState.angle)
                                    .GetNormalizedTo(dribbleVelocity);
      }
    }

    assert(tmpTemporalMovement.coords[2] == 0.0f);
    temporalMovement = tmpTemporalMovement;

    if (time_ms >= (anim->GetFrameCount() - 2) * 10)
      penaltyBreakFactor = 0.0f;
    currentPosition += temporalMovement * (1.0f - penaltyBreakFactor) * (timeStep_ms / 1000.0f);
    assert(currentPosition.coords[2] == 0.0f);

    if (time_ms % 10 == 0) {
      positions_ret.push_back(currentPosition);
    }

    /*
    // dynamic timestep: more precision at high velocities
    if ((int)time_ms % 10 == 0) {
      //if (temporalMovement.GetLength() > walkVelocity) timeStep_ms = 5; else timeStep_ms = 10;
      timeStep_ms = 10;
    }
    */
  }

  assert(positions_ret.size() >= (unsigned int)anim->GetFrameCount());
  resultingMovement = temporalMovement;

  if (FloatToEnumVelocity(anim->GetOutgoingVelocity()) != e_Velocity_Idle &&
      FloatToEnumVelocity(resultingMovement.GetLength()) != e_Velocity_Idle) {
    rotationOffset_ret =
        resultingMovement.GetRotated2D(-spatialState.angle).GetAngle2D(anim->GetOutgoingMovement());
  } else {
    rotationOffset_ret = toDesiredAngle_capped * physicsBias;
  }

  // body direction assist
  if (mod_CheatBodyDirection && useDesiredBodyDirection && animType == "movement") {
    float angleFactor = 0.5f;
    radian maxAngle = 0.25f * pi;

    radian predictedAngleRel =
        anim->GetOutgoingAngle() + anim->GetOutgoingBodyAngle() + rotationOffset_ret;
    radian desiredRotationOffset =
        desiredBodyDirectionRel.GetRotated2D(-predictedAngleRel).GetAngle2D(Vector3(0, -1, 0));

    if (fabs(desiredRotationOffset) < 0.5f * pi) {  // else: too much

      float outgoingVelocityFactorInv =
          1.0f -
          NormalizedClamp(resultingMovement.GetLength(), idleDribbleSwitch, sprintVelocity - 1.0f) *
              1.0f;
      float animLengthFactor = NormalizedClamp(anim->GetFrameCount(), 0, 25);
      radian maximizedRotationOffset =
          clamp(desiredRotationOffset,
                outgoingVelocityFactorInv * animLengthFactor * angleFactor * -maxAngle,
                outgoingVelocityFactorInv * animLengthFactor * angleFactor * maxAngle);

      // if (player->GetDebug() && animType == "movement") {
      //   //printf("rotationOffset: %f radians\n", rotationOffset);
      //   SetYellowDebugPilon(spatialState.position + positions_ret.back() +
      //   resultingMovement.GetNormalized(0) * 3.0f); SetGreenDebugPilon(spatialState.position +
      //   positions_ret.back() + Vector3(0, -1, 0).GetRotated2D(spatialState.angle +
      //   predictedAngleRel + rotationOffset) * 3.1f); SetRedDebugPilon(spatialState.position +
      //   positions_ret.back() + Vector3(0, -1, 0).GetRotated2D(spatialState.angle +
      //   predictedAngleRel + rotationOffset + maximizedRotationOffset) * 3.2f);
      // }
      rotationOffset_ret += maximizedRotationOffset;

      // if (player->GetDebug() && animType == "movement") {
      //   SetYellowDebugPilon(spatialState.position + Vector3(GetDirectionVec()) * 3.0f);
      //   SetGreenDebugPilon(spatialState.position +
      //   Vector3(GetDirectionVec().GetRotated2D(maximizedRotationOffset)) * 3.0f);
      // }

      // mee bezig. zie ook eerder in deze functie, moet ook aangepast, maximum angle shizzle, wil
      // niet over 180 graden if (fabs(predictedAngleRel + rotationOffset) > 0.75f * pi &&
      // SignSide(maximizedRotationOffset) == SignSide(predictedAngleRel)) {
      // }
    }
  }

  assert(resultingMovement.coords[2] == 0.0f);

  return resultingMovement;
}

Vector3 HumanoidBase::ForceIntoAllowedBodyDirectionVec(const Vector3& src) const {
  // check what allowed dir this vector is closest to
  float bestDot = -1.0f;
  int bestIndex = 0;
  for (unsigned int i = 0; i < allowedBodyDirVecs.size(); i++) {
    float nDotL = allowedBodyDirVecs.at(i).GetDotProduct(src);
    if (nDotL > bestDot) {
      bestDot = nDotL;
      bestIndex = i;
    }
  }

  return allowedBodyDirVecs.at(bestIndex);
}

radian HumanoidBase::ForceIntoAllowedBodyDirectionAngle(radian angle) const {
  float bestAngleDiff = 10000.0;
  int bestIndex = 0;
  for (unsigned int i = 0; i < allowedBodyDirAngles.size(); i++) {
    float diff = fabs(allowedBodyDirAngles.at(i) - angle);
    if (diff < bestAngleDiff) {
      bestAngleDiff = diff;
      bestIndex = i;
    }
  }

  return allowedBodyDirAngles.at(bestIndex);
}

Vector3 HumanoidBase::ForceIntoPreferredDirectionVec(const Vector3& src) const {
  float bestDot = -1.0f;
  int bestIndex = 0;
  for (unsigned int i = 0; i < preferredDirectionVecs.size(); i++) {
    float nDotL = preferredDirectionVecs.at(i).GetDotProduct(src);
    if (nDotL > bestDot) {
      bestDot = nDotL;
      bestIndex = i;
    }
  }

  return preferredDirectionVecs.at(bestIndex);
}

radian HumanoidBase::ForceIntoPreferredDirectionAngle(radian angle) const {
  float bestAngleDiff = 10000.0;
  int bestIndex = 0;
  for (unsigned int i = 0; i < preferredDirectionAngles.size(); i++) {
    float diff = fabs(preferredDirectionAngles.at(i) - angle);
    if (diff < bestAngleDiff) {
      bestAngleDiff = diff;
      bestIndex = i;
    }
  }

  return preferredDirectionAngles.at(bestIndex);
}
