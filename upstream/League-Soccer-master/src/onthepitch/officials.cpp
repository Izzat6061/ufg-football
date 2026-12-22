#include "officials.hpp"
#include <cstdlib>
#include <cstdio>

#include "../data/playerdata.hpp"
#include "../main.hpp"
#include "linesmanflag.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "player/humanoid/humanoidbase.hpp"
#include "player/playerofficial.hpp"
#include "scene/objectfactory.hpp"
#include "scene/scene3d/scene3d.hpp"
#include "utils/objectloader.hpp"

Officials::Officials(Match* match, boost::intrusive_ptr<Node> fullbodySourceNode,
                     std::map<Vector3, Vector3>& colorCoords,
                     boost::intrusive_ptr<Resource<Surface>> kit,
                     std::shared_ptr<AnimCollection>)
    : match(match) {
  ObjectLoader loader;
  boost::intrusive_ptr<Node> playerNode =
      loader.LoadObject(GetScene3D(), "media/objects/players/player.object");
  playerNode->SetName("player");
  playerNode->SetLocalMode(e_LocalMode_Absolute);

  playerData = std::unique_ptr<PlayerData>(new PlayerData());
  referee = std::make_unique<PlayerOfficial>(e_OfficialType_Referee, match, playerData.get());
  linesmen[0] = std::make_unique<PlayerOfficial>(e_OfficialType_Linesman, match, playerData.get());
  linesmen[1] = std::make_unique<PlayerOfficial>(e_OfficialType_Linesman, match, playerData.get());

  referee->Activate(playerNode, fullbodySourceNode, colorCoords, kit, match->GetAnimCollection());
  linesmen[0]->Activate(playerNode, fullbodySourceNode, colorCoords, kit,
                        match->GetAnimCollection());
  linesmen[1]->Activate(playerNode, fullbodySourceNode, colorCoords, kit,
                        match->GetAnimCollection());
  playerNode->Exit();
  playerNode.reset();

  referee->CastHumanoid()->ResetPosition(Vector3(10, -10, 0), Vector3(0));
  linesmen[0]->CastHumanoid()->ResetPosition(Vector3(25, -36.5, 0), Vector3(0));
  linesmen[1]->CastHumanoid()->ResetPosition(Vector3(-25, 36.5, 0), Vector3(0));

  boost::intrusive_ptr<Resource<GeometryData>> geometry =
      ResourceManagerPool::GetInstance()
          .GetManager<GeometryData>(e_ResourceType_GeometryData)
          ->Fetch("media/objects/officials/yellowcard.ase", true);
  yellowCard = boost::static_pointer_cast<Geometry>(
      ObjectFactory::GetInstance().CreateObject("yellowcard", e_ObjectType_Geometry));
  GetScene3D()->CreateSystemObjects(yellowCard);
  yellowCard->SetGeometryData(geometry);
  yellowCard->SetLocalMode(e_LocalMode_Absolute);
  yellowCard->SetPosition(Vector3(0, 0, -10));

  geometry = ResourceManagerPool::GetInstance()
                 .GetManager<GeometryData>(e_ResourceType_GeometryData)
                 ->Fetch("media/objects/officials/redcard.ase", true);
  redCard = boost::static_pointer_cast<Geometry>(
      ObjectFactory::GetInstance().CreateObject("redcard", e_ObjectType_Geometry));
  GetScene3D()->CreateSystemObjects(redCard);
  redCard->SetGeometryData(geometry);
  redCard->SetLocalMode(e_LocalMode_Absolute);
  redCard->SetPosition(Vector3(0, 0, -10));

  // 2027.44: each assistant referee carries a flag (tools/graphics/make_linesman_flag.py).
  geometry = ResourceManagerPool::GetInstance()
                 .GetManager<GeometryData>(e_ResourceType_GeometryData)
                 ->Fetch("media/objects/officials/flag.ase", true);
  for (int i = 0; i < 2; i++) {
    flags[i] = boost::static_pointer_cast<Geometry>(
        ObjectFactory::GetInstance().CreateObject(i == 0 ? "flag0" : "flag1", e_ObjectType_Geometry));
    GetScene3D()->CreateSystemObjects(flags[i]);
    // 2027.53: a copy each - the cloth of every flag moves on its own.
    boost::intrusive_ptr<Resource<GeometryData>> cloth(
        new Resource<GeometryData>(*geometry, "flag_cloth" + std::to_string(i)));
    cloth->GetResource()->SetDynamic(true);
    flags[i]->SetGeometryData(cloth);
    for (const auto& mesh : cloth->GetResource()->GetTriangleMeshesRef()) {
      const int floats = mesh.verticesDataSize / GetTriangleMeshElementCount();
      flagRest[i].insert(flagRest[i].end(), mesh.vertices, mesh.vertices + floats);
    }
    flags[i]->SetLocalMode(e_LocalMode_Absolute);
    flags[i]->SetPosition(Vector3(0, 0, -10));
  }
}

Officials::~Officials() {
  if (Verbose())
    printf("exiting officials.. ");
  referee.reset();
  linesmen[0].reset();
  linesmen[1].reset();
  playerData.reset();

  redCard.reset();
  yellowCard.reset();
  flags[0].reset();
  flags[1].reset();
  if (Verbose())
    printf("done\n");
}

void Officials::GetPlayers(std::vector<PlayerBase*>& players) {
  players.push_back(referee.get());
  players.push_back(linesmen[0].get());
  players.push_back(linesmen[1].get());
}

// 2027.53: bend the cloth (about 130 vertices): positions and normals, the stick stays put.
void Officials::WaveFlag(int i, float speed, float time_s) {
  auto data = flags[i]->GetGeometryData();
  data->resourceMutex.lock();
  size_t at = 0;
  for (auto& mesh : data->GetResource()->GetTriangleMeshesRef()) {
    const int floats = mesh.verticesDataSize / GetTriangleMeshElementCount();
    float *position = mesh.vertices, *normal = mesh.vertices + floats;
    if (at + floats > flagRest[i].size())
      break;
    for (int v = 0; v < floats; v += 3) {
      const float* rest = &flagRest[i][at + v];
      if (rest[0] <= ufg::flag::kStickX + .0005f)
        continue;
      const float u = (rest[0] - ufg::flag::kStickX) / ufg::flag::kClothLength;
      const float along = (rest[2] - ufg::flag::kTopZ) / ufg::flag::kClothHeight;
      const auto wave = ufg::flag::Sample(u, along, time_s + i * 3.7f, speed);
      position[v] = rest[0] - wave.shrink;
      position[v + 1] = rest[1] + wave.y;
      const float side = rest[1] < 0.f ? -1.f : 1.f;
      const Vector3 n = Vector3(-wave.dydx, 1.f, -wave.dydz).GetNormalized(Vector3(0, 1, 0)) * side;
      normal[v] = n.coords[0];
      normal[v + 1] = n.coords[1];
      normal[v + 2] = n.coords[2];
    }
    at += floats;
  }
  data->resourceMutex.unlock();
  flags[i]->OnUpdateGeometryData(false);
}

void Officials::HideCards() {
  yellowCard->SetPosition(Vector3(0, 0, -10));
  redCard->SetPosition(Vector3(0, 0, -10));
}

void Officials::Process() {
  // 2027.53: an offside call stops the assistant where he is and turns him square to the pitch, so
  // the flag clip starts at once instead of at the end of his running step.
  static const bool flagDebug = std::getenv("UFG_FLAG_DEBUG") != nullptr;
  for (int i = 0; i < 2; i++) {
    const Vector3 at = linesmen[i]->GetPosition();
    const bool raised = match->GetReferee() && (match->GetReferee()->OffsideFlagRaised(at.coords[1]) ||
                                                (flagDebug && at.coords[1] < 0));
    if (raised && !flagRaised[i]) {
      linesmen[i]->CastHumanoid()->ResetPosition(at.Get2D(), Vector3(at.coords[0], 0, 0));
      // The reset begins the idle clip at a random frame; it would run to its end first.
      linesmen[i]->CastHumanoid()->EndCurrentAnim();
    }
    flagRaised[i] = raised;
  }
  referee->Process();
  linesmen[0]->Process();
  linesmen[1]->Process();
}

void Officials::PreparePutBuffers(unsigned long snapshotTime_ms) {
  referee->PreparePutBuffers(snapshotTime_ms);
  linesmen[0]->PreparePutBuffers(snapshotTime_ms);
  linesmen[1]->PreparePutBuffers(snapshotTime_ms);
}

void Officials::FetchPutBuffers(unsigned long putTime_ms) {
  referee->FetchPutBuffers(putTime_ms);
  linesmen[0]->FetchPutBuffers(putTime_ms);
  linesmen[1]->FetchPutBuffers(putTime_ms);
}

namespace {
// 2027.30: the card between the fingers - its centre a little past the drawn hand along the
// forearm (the card is 15 cm long, so its lower third is in the fist).
Vector3 CardInHand(HumanoidBase* body, const Vector3& hand, const Vector3& skeletonElbow) {
  const float scale = body->GetHeightScale();
  const Vector3 forearm = (hand - body->VisiblePoint(skeletonElbow)).GetNormalized(Vector3(0, 0, 1));
  return hand + forearm * (.05f * scale);
}
}  // namespace

void Officials::Put() {
  referee->Put();
  linesmen[0]->Put();
  linesmen[1]->Put();
  // 2027.30: the hands of the pose just put, not of the previous drawn frame (the card trailed
  // below the hand while the arm was being raised).
  if (HumanoidBase* body = referee->CastHumanoid())
    body->RefreshVisibleHands();

  // 2027.44: the flag in the assistant's drawn hand, along the forearm (down by his leg while he
  // runs the line, above his head when the card animation lifts the arm for an offside).
  for (int i = 0; i < 2; i++) {
    PlayerOfficial* linesman = linesmen[i].get();
    HumanoidBase* body = linesman ? linesman->CastHumanoid() : nullptr;
    if (!body || !flags[i])
      continue;
    body->RefreshVisibleHands();
    const auto* linesmanAnim = linesman->GetCurrentAnim();
    const bool mirror = linesman->GetCurrentFunctionType() == e_FunctionType_Special &&
                        linesmanAnim && linesmanAnim->anim &&
                        linesmanAnim->anim->GetName().find("mirror") != std::string::npos;
    const auto elbow = linesman->GetNodeMap().find(mirror ? "left_elbow" : "right_elbow");
    Vector3 hand;
    const bool handOk = elbow != linesman->GetNodeMap().end() && body->VisibleHand(mirror ? 0 : 1, hand);
    static const bool flagDebug = std::getenv("UFG_FLAG_DEBUG") != nullptr;
    static int flagPrinted = 0;
    if (flagDebug && flagPrinted++ % 120 == 0)
      std::printf("[flag] linesman %d at (%.1f %.1f) hand ok=%d (%.2f %.2f %.2f)\n", i,
                  linesman->GetPosition().coords[0], linesman->GetPosition().coords[1], int(handOk),
                  hand.coords[0], hand.coords[1], hand.coords[2]);
    if (handOk) {
      // 2027.53: along the drawn forearm, with a slight tremor of the wrist, and moving cloth.
      const float seconds = EnvironmentManager::GetInstance().GetTime_ms() * .001f;
      const bool still = match->GetPause();
      if (!still)
        flagTime[i] = seconds;
      float aboutX = 0.f, aboutY = 0.f;
      ufg::flag::Tremor(flagTime[i] + i * 1.3f, aboutX, aboutY);
      Quaternion tiltX, tiltY;
      tiltX.SetAngleAxis(aboutX, Vector3(1, 0, 0));
      tiltY.SetAngleAxis(aboutY, Vector3(0, 1, 0));
      flags[i]->SetPosition(hand);
      Quaternion held = (elbow->second->GetDerivedRotation() * tiltX * tiltY).GetNormalized();
      // 2027.56: with the stick lowered over the pitch the cloth hangs from it, it does not stand out.
      const Vector3 stick = held * Vector3(0, 0, 1), cloth = held * Vector3(1, 0, 0);
      const float level = std::sqrt(std::max(0.f, 1.f - float(stick.coords[2] * stick.coords[2])));
      Vector3 hang = Vector3(0, 0, -1) + stick * float(stick.coords[2]);
      if (level > .3f && linesman->GetCurrentFunctionType() == e_FunctionType_Special) {
        hang.Normalize(cloth);
        const float angle = std::atan2(float(stick.GetDotProduct(cloth.GetCrossProduct(hang))),
                                       float(cloth.GetDotProduct(hang)));
        Quaternion roll;
        roll.SetAngleAxis(angle * std::clamp((level - .3f) / .4f, 0.f, 1.f) * .9f, stick);
        held = (roll * held).GetNormalized();
      }
      flags[i]->SetRotation(held);
      if (!still)
        WaveFlag(i, linesman->GetFloatVelocity(), flagTime[i]);
    }
  }

  // 2027.28 check on the PC preview: UFG_CARD_DEBUG=1 keeps the yellow card in the
  // referee's drawn right hand all the time.
  static const bool cardDebug = std::getenv("UFG_CARD_DEBUG") != nullptr;
  if (cardDebug) {
    HumanoidBase* body = referee->CastHumanoid();
    Vector3 hand;
    static int printed = 0;
    const auto e = referee->GetNodeMap().find("right_elbow");
    if (printed++ % 60 == 0) {
      const bool ok = body && body->VisibleHand(1, hand);
      const Vector3 r = referee->GetPosition();
      const Vector3 elbow = e != referee->GetNodeMap().end() && body
                                ? body->VisiblePoint(e->second->GetDerivedPosition()) : Vector3(0);
      std::printf("[card-debug] referee (%.2f %.2f %.2f) hand ok=%d (%.2f %.2f %.2f) elbow (%.2f %.2f %.2f) "
                  "hand-elbow %.2f m\n", r.coords[0], r.coords[1], r.coords[2], int(ok), hand.coords[0],
                  hand.coords[1], hand.coords[2], elbow.coords[0], elbow.coords[1], elbow.coords[2],
                  (hand - elbow).GetLength());
    }
    if (body && body->VisibleHand(1, hand) && e != referee->GetNodeMap().end()) {
      yellowCard->SetPosition(CardInHand(body, hand, e->second->GetDerivedPosition()));
      yellowCard->SetRotation(e->second->GetDerivedRotation());
      return;
    }
  }
  // 2027.53: the referee publishes what he holds (an atomic); the card is out of sight whenever he
  // holds none, whatever clip he is in.
  const int card = match->GetReferee() ? match->GetReferee()->GetCardInHand() : 0;
  const auto* refereeAnim = referee->GetCurrentAnim();
  if (card != 0 && referee->GetCurrentFunctionType() == e_FunctionType_Special && refereeAnim &&
      refereeAnim->anim) {
    (card == 2 ? yellowCard : redCard)->SetPosition(Vector3(0, 0, -10));
    std::string bodyPartName = "right_elbow";
    if (refereeAnim->anim->GetName().find("mirror") != std::string::npos)
      bodyPartName = "left_elbow";

    const NodeMap& nodeMap = referee->GetNodeMap();
    std::map<const std::string, boost::intrusive_ptr<Node>>::const_iterator bodyPartIter =
        nodeMap.find(bodyPartName);
    if (bodyPartIter != nodeMap.end()) {
      boost::intrusive_ptr<Spatial> bodyPart = bodyPartIter->second;
      // 2027.20: in the hand the player sees - the elbow through the same height scale as the
      // drawn body, then the forearm and palm (0.30 m, scaled too). It was the unscaled
      // skeleton: with the referee's body drawn smaller, the card floated below the hand.
      HumanoidBase* body = referee->CastHumanoid();
      const float scale = body ? body->GetHeightScale() : 1.f;
      const Vector3 elbow =
          body ? body->VisiblePoint(bodyPart->GetDerivedPosition()) : bodyPart->GetDerivedPosition();
      Vector3 position = elbow + bodyPart->GetDerivedRotation() * Vector3(0.03f, 0.0f, -0.30f) * scale;
      // 2027.28: the hand the player sees (donor referee: arms skinned about the model's own
      // pivots - the skeleton point above sat near the armpit). The card stands a little above
      // the palm, between the fingers.
      Vector3 hand;
      if (body && body->VisibleHand(bodyPartName == "left_elbow" ? 0 : 1, hand))
        position = CardInHand(body, hand, bodyPart->GetDerivedPosition());
      if (card == 1) {
        yellowCard->SetPosition(position);
        yellowCard->SetRotation(bodyPart->GetDerivedRotation());
      } else {
        redCard->SetPosition(position);
        redCard->SetRotation(bodyPart->GetDerivedRotation());
      }
    }
  } else {
    HideCards();
  }
}
