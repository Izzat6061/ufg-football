// UFG_MODIFIED_NOTICE: UFG Football 2027 cinematic trailer director, 2026-12-22.
// Included once at the end of match.cpp. 2027.57: the film of Uzbekistan - Spain as a function of
// its own time (mobiletrailer.hpp). The match behind it stands: PutTrailer gives every drawn frame
// its lens, its bodies, its ball and its stands.
namespace {
using namespace ufg::trailer;
// Defensive order used to cast the opponents: centre-backs first, then full-backs, ...
inline int TrailerDefensiveRank(e_PlayerRole role) {
  switch (role) {
    case e_PlayerRole_CB: return 0;
    case e_PlayerRole_LB:
    case e_PlayerRole_RB: return 1;
    case e_PlayerRole_DM: return 2;
    case e_PlayerRole_CM: return 3;
    default: return 4;
  }
}
void TrailerLook(const Vector3& eye, const Vector3& focus, Quaternion& orientation,
                 Quaternion& nodeOrientation) {
  const Vector3 delta = focus - eye;
  const float horizontal = std::hypot(delta.coords[0], delta.coords[1]);
  orientation.SetAngleAxis(std::atan2(horizontal, eye.coords[2] - focus.coords[2]), Vector3(1, 0, 0));
  nodeOrientation.SetAngleAxis(delta.GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
}
unsigned TrailerSeed(const PlayerBase* p) {
  return unsigned(p->GetID()) * 2654435761u;
}
}  // namespace

// The stars of the home side, however the database looks: a missing one is played by a team mate.
void Match::CastTrailer() {
  auto& T = trailer;
  std::vector<Player*> own, guests;
  teams[0]->GetActivePlayers(own);
  teams[1]->GetActivePlayers(guests);
  std::fill(std::begin(T.star), std::end(T.star), nullptr);
  for (auto* p : own) {
    const int star = p->GetPlayerData() ? StarOf(p->GetPlayerData()->GetDatabaseID()) : -1;
    if (star >= 0 && !T.star[star])
      T.star[star] = p;
  }
  // The most attacking men first: the last star in the list is the scorer.
  std::stable_sort(own.begin(), own.end(), [](Player* x, Player* y) {
    return AI_GetMindSet(x->GetFormationEntry().role) > AI_GetMindSet(y->GetFormationEntry().role);
  });
  const auto star = [&](Player* p) {
    return std::find(std::begin(T.star), std::end(T.star), p) != std::end(T.star);
  };
  for (int i = StarCount - 1; i >= 0; i--)
    for (auto* p : own)
      if (!T.star[i] && p->GetFormationEntry().role != e_PlayerRole_GK && !star(p))
        T.star[i] = p;
  // The order of the walk-out.
  for (int side = 0; side < 2; side++) {
    std::vector<Player*> players;
    teams[side]->GetActivePlayers(players);
    std::stable_sort(players.begin(), players.end(), [](Player* x, Player* y) {
      auto rank = [](Player* p) {
        const int r = int(p->GetFormationEntry().role);
        return r == e_PlayerRole_CB ? 0 : r == e_PlayerRole_GK ? 1 : 2 + r;
      };
      return rank(x) < rank(y);
    });
    std::vector<Player*> column(players.size(), nullptr);
    if (side == 0)
      for (int i = 0; i < StarCount; i++)
        if (T.star[i] && size_t(WalkOrder(i)) < column.size())
          column[WalkOrder(i)] = T.star[i];
    size_t free = 0;
    for (auto* p : players) {
      if (std::find(column.begin(), column.end(), p) != column.end())
        continue;
      while (free < column.size() && column[free])
        free++;
      if (free < column.size())
        column[free] = p;
    }
    T.column[side] = column;
  }
  // Who plays whom in the recorded scene.
  std::stable_sort(guests.begin(), guests.end(), [](Player* x, Player* y) {
    return TrailerDefensiveRank(x->GetFormationEntry().role) <
           TrailerDefensiveRank(y->GetFormationEntry().role);
  });
  T.cast.clear();
  const auto part = [&](Player* p, const std::string& name) {
    if (const auto* track = p ? T.reel.motion.Find(name) : nullptr)
      T.cast.push_back({p, track});
  };
  static const char* const names[StarCount] = {"farrukh", "abdu", "neymar", "messi", "ronaldo"};
  for (int i = 0; i < StarCount; i++) {
    part(T.star[i], names[i]);
    part(T.star[i], std::string("joy_") + names[i]);
  }
  int spare = 0;
  for (auto* p : own)
    if (p->GetFormationEntry().role != e_PlayerRole_GK && !star(p))
      part(p, "uz" + std::to_string(spare++));
  spare = 0;
  for (auto* p : guests)
    part(p, p->GetFormationEntry().role == e_PlayerRole_GK ? std::string("keeper")
                                                           : "es" + std::to_string(spare++));
  for (int i = 0; i < WalkCount; i++)
    T.walk[i] = T.reel.motion.Find("walk" + std::to_string(i));
  T.ball = T.reel.motion.Find("ball");
}

bool Match::StartTrailer() {
  auto& T = trailer;
  if (!T.reel.Load("media/film/trailer.ufm") || !T.plan.Read(T.reel)) {
    SDL_Log("[trailer] the recordings are missing");
    T.finished = true;
    return false;
  }
  CastTrailer();
  // Where the ball meets the cords: its deepest place behind the line.
  ufg::film::Pose flight;
  for (float t = NetLine; T.ball && t < NetLine + 1.f; t += 1.f / 120.f)
    if (T.reel.Body(T.ball, t, flight) &&
        std::fabs(flight.root.coords[0]) > std::fabs(T.hit.coords[0]))
      T.hit = flight.root;
  T.ready = T.ball && T.star[Ronaldo] && T.walk[0] && T.walk[1] && T.walk[2] && T.walk[3];
  T.finished = !T.ready;
  SDL_Log("[trailer] film of %.1f s: %d bodies, %d recorded shots, strike %.2f, net %.2f",
          T.plan.end * .001f, int(T.cast.size()), T.reel.ShotCount(), T.plan.strike * .001f,
          T.plan.net * .001f);
  return T.ready;
}

std::vector<unsigned long> Match::TrailerPlan() const {
  const auto& p = trailer.plan;
  return {TitleEnd, WalkSideEnd, StarShot, AttackStart, p.strike, p.net, p.last, p.end};
}
std::string Match::TrailerName(int star) const {
  return star >= 0 && star < StarCount && trailer.star[star]
             ? trailer.star[star]->GetPlayerData()->GetLastName() : std::string();
}

// The lens of the opening.
static Shot TrailerOpening(float ms, Player* const* star) {
  if (ms < StadiumEnd)
    return StadiumShot(std::max(ms, float(TitleEnd)));
  const auto along = [&](unsigned long from, unsigned long to) {
    return (ms - float(from)) / float(to - from);
  };
  if (ms < HomeFansEnd)
    return FanShot(false, along(StadiumEnd, HomeFansEnd));
  if (ms < AwayFansEnd)
    return FanShot(true, along(HomeFansEnd, AwayFansEnd));
  if (ms < BannerEnd)
    return ShotOf(ufg::SampleTifoShot(2.4f + (ms - float(AwayFansEnd)) * .00095f));
  const float walk = (ms - float(WalkStart)) * .001f;
  if (ms < WalkFrontEnd)
    return WalkFrontShot(walk);
  if (ms < WalkSideEnd)
    return WalkSideShot((ms - float(WalkFrontEnd)) * .001f);
  const float at = std::min(ms, float(WalkEnd - 1)) - float(WalkSideEnd);
  const int i = std::min(int(at / float(StarShot)), int(StarCount) - 1);
  const auto place = WalkoutPlace(0, WalkOrder(i), TrailerSeed(star[i]));
  return StarWalkShot(i, place.position + Vector3(0, WalkDistance((WalkSideEnd - WalkStart) * .001f + at * .001f), 0),
                      star[i]->GetPlayerData()->GetHeight(), (at - float(i * StarShot)) * .001f);
}

#if UFG_STUDIO_BUILD
static Vector3 TrailerStarHead(float ms, Player* const* star) {
  const float at = std::min(ms, float(WalkEnd - 1)) - float(WalkSideEnd);
  const int i = std::clamp(int(at / float(StarShot)), 0, int(StarCount) - 1);
  const auto place = WalkoutPlace(0, WalkOrder(i), TrailerSeed(star[i]));
  return place.position + Vector3(0, WalkDistance((WalkSideEnd - WalkStart) * .001f + at * .001f),
                                  star[i]->GetPlayerData()->GetHeight() * .92f);
}
#endif
void Match::PutTrailer() {
#ifdef __ANDROID__
  auto& T = trailer;
  if (!T.ready)
    return;
  // --- the time of this frame
  if (ufg::filmRecording.load()) {
    // One frame after another, each once: the next is drawn when the last is in the video.
    const int written = ufg::filmWritten.load();
    if (written > T.frame)
      T.frame = written;
#if UFG_STUDIO_BUILD
    T.clock.shown = T.clock.real = ufg::studio::TimeOf(T.frame);
#else
    T.clock.shown = T.clock.real = double(T.frame) * 1000. / ufg::kFilmRate;
#endif
    T.clock.before = -1;
    ufg::filmFrame.store(T.frame);
  } else {
    T.clock.Tick(ufg::RealTime_us(), pause || T.finished || !ufg::filmShown.load());
  }
  const float ms = std::min(float(T.clock.shown), float(T.plan.end));
  trailerMs.store(ms);
  if (T.clock.shown >= double(T.plan.end))
    T.finished = true;
  const float film = (ms - float(AttackStart)) * .001f;
  // --- the lens
  Shot shot;
  float scene = -1.f;
  int id = 0;
  if (ms < AttackStart) {
    shot = TrailerOpening(ms, T.star);
    id = ms < StadiumEnd ? 1 : ms < HomeFansEnd ? 2 : ms < AwayFansEnd ? 3 : ms < BannerEnd ? 4
         : ms < WalkFrontEnd ? 5 : ms < WalkSideEnd ? 6
         : 10 + std::min(int((ms - WalkSideEnd) / StarShot), int(StarCount) - 1);
  } else {
    ufg::film::Lens lens;
    // After the last recorded moment the picture stays where it ended, under the emblem.
    const float at = std::min(film, T.reel.End());
    const int recorded = T.reel.ShotAt(at);
    if (T.reel.LensAt(recorded, at, lens)) {
      shot.eye = lens.eye;
      shot.focus = lens.focus;
      shot.fov = lens.fov;
      scene = lens.scene;
      id = 20 + recorded;
    } else {
      // The stand explodes.
      const float k = (ms - float(T.plan.fans)) / float(T.plan.joy - T.plan.fans);
      shot = FanShot(false, std::clamp(k, 0.f, 1.f));
      shot.eye += Hand(film * 2.2f, .03f);  // the operator jumps as well
      shot.fov -= 8.f;
      id = 18;
    }
  }
  if (id != T.lastShot) {
    T.lastShot = id;
    static const bool debug = std::getenv("UFG_TRAILER_DEBUG") != nullptr;
    if (debug)
      SDL_Log("[trailer] shot %d at %.2f s (scene %.2f)", id, ms * .001f, scene);
  }
  TrailerLook(shot.eye, shot.focus, fetchedbuf_cameraOrientation, fetchedbuf_cameraNodeOrientation);
  fetchedbuf_cameraNodePosition = shot.eye;
  fetchedbuf_cameraFOV = shot.fov;
  camera->SetPosition(Vector3(0, 0, 0), false);
  camera->SetRotation(fetchedbuf_cameraOrientation, false);
  cameraNode->SetPosition(shot.eye, false);
  cameraNode->SetRotation(fetchedbuf_cameraNodeOrientation, false);
  camera->SetFOV(ufg::MobileCameraFOV(shot.fov));
  camera->SetCapping(ms < WalkStart ? .8f : .3f, 260.f);
  // --- the people
  std::vector<PlayerBase*> crew;
  std::vector<Player*> everyone;
  GetActiveTeamPlayers(0, everyone);
  GetActiveTeamPlayers(1, everyone);
  GetOfficialPlayers(crew);
  std::set<PlayerBase*> shown;
  ufg::film::Pose pose;
  if (ms >= WalkStart && ms < AttackStart) {
    const float walk = (ms - float(WalkStart)) * .001f;
    const auto put = [&](PlayerBase* p, int team, int order) {
      const auto place = WalkoutPlace(team, order, TrailerSeed(p));
      if (!ufg::film::Motion::Sample(*T.walk[place.walk], place.from + walk, pose))
        return;
      p->PutFilmPose(pose, place.position - Vector3(0, WalkDistance(place.from), 0), 0.f);
      shown.insert(p);
    };
    for (int side = 0; side < 2; side++)
      for (size_t i = 0; i < T.column[side].size(); i++)
        if (T.column[side][i])
          put(T.column[side][i], side, int(i));
  } else if (scene >= 0.f) {
    for (const auto& part : T.cast)
      if (T.reel.Body(part.track, scene, pose)) {
        part.player->PutFilmPose(pose, Vector3(0), 0.f);
        shown.insert(part.player);
      }
  }
  crew.insert(crew.end(), everyone.begin(), everyone.end());
  for (auto* p : crew)
    if (!shown.count(p))
      p->HideMobileBody();
  officials->GetFlagGeom(0)->SetPosition(Vector3(0, 0, -1000), false);
  officials->GetFlagGeom(1)->SetPosition(Vector3(0, 0, -1000), false);
  // --- the ball and the net
  const float stands = T.plan.CrowdSeconds(ms);
  Vector3 at(0, 0, -1000);
  const bool played = scene >= 0.f && T.reel.Body(T.ball, scene, pose);
  if (played) {
    at = pose.root;
    ball->GetBallGeom()->SetRotation(pose.q[0], false);
  }
  ball->PutAt(at);
  const bool inNet = played && scene >= NetLine && std::fabs(at.coords[0]) > pitchHalfW;
  if (inNet) {
    // the wave starts where the ball hit, not where it lies afterwards
    ufg::netImpactX.store(T.hit.coords[0]);
    ufg::netImpactY.store(T.hit.coords[1]);
    ufg::netImpactZ.store(T.hit.coords[2]);
    ufg::netImpactStrength.store(.42f);
    // from the moment the ball is at the cords, not from the line; it ripples at the pace of the shot
    float touch = NetLine;
    ufg::film::Pose there;
    while (touch < NetLine + .5f && T.reel.Body(T.ball, touch, there) &&
           std::fabs(there.root.coords[0]) < std::fabs(T.hit.coords[0]) - .3f)
      touch += .005f;
    ufg::netImpactStart.store(stands - (scene - touch));
    ufg::frameShakeSide.store(at.coords[0] < 0.f ? -1.f : 1.f);
    ufg::frameShakeStrength.store(.7f);
    ufg::frameShakeStart.store(stands - (scene - NetLine));
  } else if (!played || scene < NetLine) {
    // (the goal is seen twice: before the second look at it the net hangs still again)
    ufg::netImpactStrength.store(0.f);
    ufg::netImpactStart.store(-100.f);
    ufg::frameShakeStart.store(-100.f);
  }
  UpdateGoalNetting(inNet);
#if UFG_STUDIO_BUILD
  ufg::studio::Lens lens;
  for (int i = 0; i < 3; i++)
    lens.eye[i] = shot.eye.coords[i], lens.focus[i] = shot.focus.coords[i], lens.ball[i] = at.coords[i];
  lens.shot = id;
  lens.ms = ms;
  if (id >= 10 && id < 15) {
    // the close-ups of the walk-out: on the face of the star
    const Vector3 to = TrailerStarHead(ms, T.star) - shot.eye, ahead = (shot.focus - shot.eye).GetNormalized();
    lens.sharp = to.GetDotProduct(ahead) - .06f;
    lens.blur = 1.25f;
  }
  ufg::studio::SetLens(lens);
#endif
  // --- the stands
  ufg::crowdTimeSeconds.store(stands);
  ufg::filmStandsSeconds.store(stands);
  ufg::crowdCelebration.store(true);
  ufg::crowdExcitement.store(Noise(T.plan, ms));
  if (ms >= WalkEnd && ufg::flagBearersShown.load()) {
    // The men with the big flags leave the pitch before the football.
    for (size_t i = crowdIntroFans.size() - std::min<size_t>(crowdIntroFans.size(), ufg::kFlagBearerCount);
         i < crowdIntroFans.size(); ++i)
      crowdIntroFans[i]->SetPosition(Vector3(0, 0, -200));
    ufg::flagBearersShown.store(false);
  }
  GetDynamicNode()->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
#endif
}
