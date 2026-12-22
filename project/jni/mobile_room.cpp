// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_room.hpp"
#include "main.hpp"
#include "hid/touchgamepad.hpp"
#include "data/donorcatalog.hpp"
#include "onthepitch/match.hpp"
#include "onthepitch/mobilegoalcelebration.hpp"
#include <jni.h>
using namespace blunted;
namespace ufg::room {
namespace {
// 2027.53: Query() returns null when the statement cannot be prepared (a damaged database file).
bool HasRow(const std::string& sql, std::string* first = nullptr) {
  auto* db = GetDB();
  auto result = db ? db->Query(sql) : nullptr;
  if (!result || result->data.empty() || result->data[0].empty())
    return false;
  if (first)
    *first = result->data[0][0];
  return true;
}
}  // namespace
bool NormalizeRoster(Roster& r) {
  if (!r.valid() || !GetDB())
    return false;
  if (!HasRow("select id from teams where id=" + std::to_string(r.team)))
    return false;
  const auto& cards = DonorCatalog();
  for (size_t i = 0; i < r.ids.size(); i++) {
    if (!r.sources.empty() && !r.sources[i].empty()) {
      auto card = std::find_if(cards.begin(), cards.end(),
                               [&](const auto& c) { return c.sourceID == r.sources[i]; });
      if (card == cards.end())
        return false;
      r.ids[i] = card->databaseID;
    }
    if (!HasRow("select id from players where id=" + std::to_string(r.ids[i])))
      return false;
  }
  if (!r.valid())
    return false;
  std::string role;
  return HasRow("select role from players where id=" + std::to_string(r.ids[0]), &role) &&
         role.find("GK") != std::string::npos;
}
bool ApplyRosters(TeamData* home, TeamData* away) {
  if (!Active())
    return false;
  const bool ok = home && away && home->GetDatabaseID() == homeRoster.team &&
                  away->GetDatabaseID() == awayRoster.team &&
                  home->ReplaceCareerRoster(homeRoster.ids) &&
                  away->ReplaceCareerRoster(awayRoster.ids);
  if (!ok) {
    lost = true;
    Post(Lost, {}, "Tarkibni yuklab bo'lmadi. Xonaga qayta ulaning.");
  }
  return ok;
}
void ApplyRemoteInput() {
  auto* remote = TouchGamepad::GetRemote();
  if (!remote)
    return;
  if (!Host() || !Active() || !TouchGamepad::IsGameplayMode()) {
    remote->Reset();
    return;
  }
  for (const auto& i : DrainRemoteInput()) {
    if (!i.playing) {
      remote->Reset();
      continue;
    }
    remote->SubmitSnapshot(i.x, i.y, i.mask, i.playing, i.charge);
  }
}
namespace {
template <class T>
Transform ReadNode(T node) {
  Transform t;
  if (!node)
    return t;
  auto p = node->GetPosition();
  auto q = node->GetRotation();
  for (int i = 0; i < 3; i++)
    t.p[i] = p.coords[i];
  for (int i = 0; i < 4; i++)
    t.q[i] = q.elements[i];
  return t;
}
template <class T>
void ApplyNode(T node, const Transform& a, const Transform& b, float blend) {
  if (!node)
    return;
  Vector3 p;
  for (int i = 0; i < 3; i++)
    p.coords[i] = a.p[i] * (1 - blend) + b.p[i] * blend;
  Quaternion from(a.q[0], a.q[1], a.q[2], a.q[3]), to(b.q[0], b.q[1], b.q[2], b.q[3]);
  from.MakeSameNeighborhood(to);
  node->SetPosition(p, false);
  node->SetRotation(from.GetSlerped(blend, to).GetNormalized(), false);
}
std::vector<PlayerBase*> Actors(Match* m, int side) {
  std::vector<PlayerBase*> out;
  if (side == 2)
    m->GetOfficialPlayers(out);
  else {
    const auto& ps = m->GetTeam(side)->GetAllPlayers();
    for (size_t i = 0; i < std::min(size_t(11), ps.size()); i++)
      out.push_back(ps[i].get());
  }
  return out;
}
Actor Capture(PlayerBase* p, int side, int slot) {
  Actor a;
  a.side = side;
  a.id = slot;
  if (!p)
    return a;
  a.active = p->IsActive();
  const auto body = p->GetFullbodyNode();
  a.hidden = !body || body->GetPosition().coords[2] < -100;
  a.nodes[0] = ReadNode(p->GetHumanoidNode());
  const auto& map = p->GetNodeMap();
  for (int i = 0; i < 13; i++) {
    auto n = map.find(film::BoneName(i));
    if (n != map.end())
      a.nodes[i + 1] = ReadNode(n->second);
  }
  return a;
}
void Apply(PlayerBase* p, const Actor& a, const Actor& b, float blend) {
  const auto humanoid = p ? p->GetHumanoidNode() : nullptr;
  if (!humanoid)
    return;
  ApplyNode(humanoid, a.nodes[0], b.nodes[0], blend);
  const auto& map = p->GetNodeMap();
  for (int i = 0; i < 13; i++) {
    auto n = map.find(film::BoneName(i));
    if (n != map.end())
      ApplyNode(n->second, a.nodes[i + 1], b.nodes[i + 1], blend);
  }
  humanoid->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
  p->UpdateFullbodyNodes();
  if ((blend < .5f ? a.hidden || !a.active : b.hidden || !b.active))
    p->HideMobileReplica();
}
}
Player* GuestPlayer(Match* m) {
  if (!Guest() || !Active() || !m)
    return nullptr;
  const auto& ps = m->GetTeam(1)->GetAllPlayers();
  int i = guestSelected.load() - 1;
  return i >= 0 && i < 11 && i < int(ps.size()) && ReplicaActive(1, i) ? ps[i].get() : nullptr;
}
void Render(Match* m) {
  if (!m || !Active() || !connected || lost || !localLoaded)
    return;
  if (Host()) {
    static std::uint32_t last = 0, seq = 0;
    auto now = Now();
    if (std::uint32_t(now - last) < 33)
      return;
    last = now;
    Frame f;
    f.sequence = ++seq;
    f.stamp = now;
    f.actual = m->GetActualTime_ms();
    f.clock = m->GetMatchTime_ms();
    f.home = m->GetScore(0);
    f.away = m->GetScore(1);
    f.guestSelected = guestSelected;
    f.guestContext = guestContext;
    f.guestPower = guestPower;
    if (!m->GetCamera() || !m->GetBall())
      return;
    f.camera = ReadNode(m->GetCamera());
    f.cameraNode = ReadNode(m->GetRoomCameraNode());
    f.ball = ReadNode(m->GetBall()->GetBallGeom());
    f.fov = m->GetCamera()->GetFOV();
    m->GetCamera()->GetCapping(f.nearCap, f.farCap);
    // Slots are stable within the exchanged XI, even when donor database IDs differ on two phones.
    for (int side = 0; side < 3; side++) {
      auto ps = Actors(m, side);
      for (size_t i = 0; i < ps.size(); i++)
        f.actors.push_back(Capture(ps[i], side, i));
    }
    if (f.actors.size() >= 22 && f.actors.size() <= 25)
      Send(Pose, EncodeFrame(f));
  } else {
    KeepInputAlive();
    Frame a, b;
    float blend;
    {
      std::lock_guard<std::mutex> lock(timelineMutex);
      if (!timeline.Sample(Now(), a, b, blend))
        return;
    }
    std::uint32_t activeMasks[2] = {0, 0};
    for (int side = 0; side < 3; side++) {
      auto ps = Actors(m, side);
      for (const auto& to : b.actors)
        if (to.side == side && to.id >= 0 && to.id < int(ps.size())) {
          if (side < 2 && to.active)
            activeMasks[side] |= 1u << to.id;
          auto from = std::find_if(a.actors.begin(), a.actors.end(),
                                   [&](const auto& v) { return v.side == side && v.id == to.id; });
          Apply(ps[to.id], from == a.actors.end() ? to : *from, to, blend);
        }
    }
    replicaHomeMask = activeMasks[0];
    replicaAwayMask = activeMasks[1];
    const auto cameraNode = m->GetRoomCameraNode();
    const auto camera = m->GetCamera();
    ApplyNode(cameraNode, a.cameraNode, b.cameraNode, blend);
    ApplyNode(camera, a.camera, b.camera, blend);
    if (cameraNode)
      cameraNode->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
    if (camera) {
      camera->SetFOV(a.fov * (1 - blend) + b.fov * blend);
      camera->SetCapping(b.nearCap, b.farCap);
    }
    auto ball = m->GetBall() ? m->GetBall()->GetBallGeom() : nullptr;
    ApplyNode(ball, a.ball, b.ball, blend);
    if (ball)
      ball->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
    m->PutRoomHud();
  }
}
}
namespace {
ufg::room::Bytes FromJava(JNIEnv* env, jbyteArray a, size_t max) {
  if (!a)
    return {};
  int n = env->GetArrayLength(a);
  if (n < 0 || size_t(n) > max)
    return {};
  ufg::room::Bytes b(n);
  env->GetByteArrayRegion(a, 0, n, reinterpret_cast<jbyte*>(b.data()));
  return b;
}
jbyteArray ToJava(JNIEnv* env, const ufg::room::Bytes& b) {
  auto a = env->NewByteArray(b.size());
  if (a && !b.empty())
    env->SetByteArrayRegion(a, 0, b.size(), reinterpret_cast<const jbyte*>(b.data()));
  return a;
}
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_org_libsdl_app_UFGActivity_nativeRoomRoster(JNIEnv* e,
                                                                                         jclass) {
  return ToJava(e, ufg::room::GetLocalRoster());
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_org_libsdl_app_UFGActivity_nativeRoomPoll(JNIEnv* e,
                                                                                       jclass) {
  return ToJava(e, ufg::room::Poll());
}
extern "C" JNIEXPORT jint JNICALL Java_org_libsdl_app_UFGActivity_nativeRoomFlags(JNIEnv*, jclass) {
  using namespace ufg::room;
  return role.load() | (inMatch ? 4 : 0) | (localLoaded ? 8 : 0) | (firstFrame ? 16 : 0) |
         (lost ? 32 : 0) | (connected ? 64 : 0);
}
extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_UFGActivity_nativeRoomBegin(JNIEnv*, jclass,
                                                                                  jint role) {
  if (role >= 1 && role <= 2) {
    ufg::room::role = role;
    ufg::room::connected = false;
    ufg::room::inMatch = false;
    ufg::room::Post(ufg::room::BeginEvent, {static_cast<std::uint8_t>(role)});
  }
}
extern "C" JNIEXPORT void JNICALL
Java_org_libsdl_app_UFGActivity_nativeRoomReceive(JNIEnv* e, jclass, jint type, jbyteArray data) {
  ufg::room::Receive(type, FromJava(e, data, 65535));
}
extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_UFGActivity_nativeRoomEvent(JNIEnv* e, jclass,
                                                                                  jint type,
                                                                                  jbyteArray data,
                                                                                  jstring text) {
  std::string s;
  if (text) {
    const char* p = e->GetStringUTFChars(text, nullptr);
    if (p) {
      s = std::string(p).substr(0, 512);
      e->ReleaseStringUTFChars(text, p);
    }
  }
  if (type == ufg::room::Lost) {
    ufg::room::lost = true;
    ufg::room::connected = false;
    ufg::room::guestContext = 0;
  }
  ufg::room::Post(type, FromJava(e, data, 4096), s);
}
