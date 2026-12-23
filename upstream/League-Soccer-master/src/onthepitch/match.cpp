// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "motionstats.hpp"
#include "match.hpp"
#include "bodycontact.hpp"
#include "mobilecameraimpact.hpp"
#include "mobiletraining.hpp"
#include "mobileoffside.hpp"
#include "base/sdl_surface.hpp"
#include "data/donorcatalog.hpp"
#ifdef __ANDROID__
#include "mobile_room.hpp"
#endif
#include "onthepitch/careercamera.hpp"  // 2027.39
#include "onthepitch/mobilematchintro.hpp"  // header-only; also used by the desktop camera preview
#include "onthepitch/player/humanoid/humanoid_utils.hpp"
#include "mobile_metrics.hpp"
#include "onthepitch/crashnote.hpp"
#include "onthepitch/assetexists.hpp"

#include <algorithm>
#include <random>

#include "../main.hpp"
#include "AIsupport/AIfunctions.hpp"
#include "base/geometry/triangle.hpp"
#include "base/log.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "matchduration.hpp"
#include "menu/pagefactory.hpp"
#include "menu/startmatch/loadingmatch.hpp"
#include "player/playerofficial.hpp"
#include "proceduralpitch.hpp"
#include "pitchsampling.hpp"
#include "gameplaytuning.hpp"
#include "wetpitch.hpp"
#include "scene/objectfactory.hpp"
#include "scene/objects/light.hpp"
#include "scene/resources/soundbuffer.hpp"
#include "utils/directoryparser.hpp"
#include "utils/localization.hpp"
#include "utils/splitgeometry.hpp"
// UFG_MOBILE_LINEUP_BEGIN
#include "mobile_runtime.hpp"
#ifdef __ANDROID__
#include "mobile_broadcast.hpp"
#include "systems/graphics/mobile_player_visual.hpp"
#include "mobilecrowd.hpp"
#include "menu/career/career_database.hpp"
#include "data/donortrade.hpp"
#endif
// UFG_MOBILE_LINEUP_END

const unsigned int replaySize_ms = 10000;
const unsigned int camPosSize = 28;           // 180; //130
const float excitementEventDecayRate = 0.99f;  // per 10ms tick
const float crowdGainUpdateThreshold = 0.001f;
#ifdef __ANDROID__
namespace { std::atomic<unsigned long> firstMobileReplayFrame{0},lastMobileReplayFrame{0}; }
namespace ufg {
unsigned long FirstMobileReplayFrame(){return firstMobileReplayFrame.load();}
unsigned long LastMobileReplayFrame(){return lastMobileReplayFrame.load();}
}
#endif

Match::Match(MatchData* matchData, const std::vector<IHIDevice*>& controllers)
    : matchData(matchData), controllers(controllers) {
  Log(e_Notice, "Match", "Match", "Starting Match");

  _positionLogging = false;

  // shared ptr to menutask, because menutask shouldn't die before match does
  menuTask = GetMenuTask();

  iterations.SetData(0);
  actualTime_ms = 0;
  preMatchPresentationSkipped = false;
  buf_matchTime_ms = 0;
  buf_actualTime_ms = 0;
  goalScoredTimer = 0;
#ifdef __ANDROID__
  ufg::broadcastPhase=0;ufg::broadcastStarted=0;firstMobileReplayFrame=0;lastMobileReplayFrame=0;
#endif
  // 2027.52: the offside state is global and its clock is the match clock, which starts again at
  // 0 in every match. A call from the previous match (say at minute 30) kept the offside
  // sideline camera "live" for the first minutes of the next one: after the presentation the
  // camera flew to the touchline near a corner flag.
  ufg::offside::Reset();
  // 2027.54: what is at stake (set with the fixture by mobile_ui.cpp); no banner in training.
  matchImportance = ufg::training::IsTrainingActive()
                        ? 0
                        : GetConfiguration()->GetInt("mobile_match_importance", 0);
#ifdef __ANDROID__
#ifndef __aarch64__
  if (const char* forced = SDL_getenv("UFG_MATCH_IMPORTANCE"))
    matchImportance = std::atoi(forced);  // preview: look at the banner without a tournament
#endif
  ufg::stadiumCloth.store(false);  // the crowd of this match is not built yet
#endif
  replayState->dirty = false;

  resetNetting = false;
  nettingHasChanged = false;

  matchDurationMinutes = kDefaultMatchDurationMinutes;
  if (GetConfiguration()->Exists("match_duration_minutes")) {
    matchDurationMinutes =
        GetConfiguration()->GetReal("match_duration_minutes", kDefaultMatchDurationMinutes);
  } else {
    matchDurationMinutes = MatchDurationMinutesFromLegacySlider(
        GetConfiguration()->GetReal("match_duration", _default_MatchDuration));
  }
  matchDurationFactor = MatchDurationFactorFromMinutes(matchDurationMinutes);
  matchTimeScale = std::max(1.0f, GetConfiguration()->GetReal("menu_smoke_match_time_scale", 1.0f));
  matchDifficulty = GetConfiguration()->GetReal("match_difficulty", _default_Difficulty);

  Log(e_Notice, "Match", "Match", "Creating dynamicNode");

  dynamicNode = boost::intrusive_ptr<Node>(new Node("dynamicNode"));
  GetScene3D()->AddNode(dynamicNode);

  Log(e_Notice, "Match", "Match", "Adding debugpilons");

  dynamicNode->AddObject(GetGreenDebugPilon());
  dynamicNode->AddObject(GetBlueDebugPilon());
  dynamicNode->AddObject(GetYellowDebugPilon());
  dynamicNode->AddObject(GetRedDebugPilon());
  dynamicNode->AddObject(GetSmallDebugCircle1());
  dynamicNode->AddObject(GetSmallDebugCircle2());
  dynamicNode->AddObject(GetLargeDebugCircle());

  // ball

  Log(e_Notice, "Match", "Match", "Creating a ball");

  ball = std::make_unique<Ball>(this);

  // animation database

  Log(e_Notice, "Match", "Match", "Loading player animations");

  anims = std::shared_ptr<AnimCollection>(new AnimCollection(GetScene3D()));
  anims->Load("media/animations");

  // cache animation positions

  Log(e_Notice, "Match", "Match", "Caching animation positions");

  const std::vector<Animation*>& animationsTmp = anims->GetAnimations();
  for (unsigned int i = 0; i < animationsTmp.size(); i++) {
    std::vector<Vector3> positions;
    Animation* someAnim = animationsTmp.at(i);
    Quaternion dud;
    Vector3 position;
    // printf("name: %s\n", someAnim->GetName().c_str());
    for (int frame = 0; frame < someAnim->GetFrameCount(); frame++) {
      someAnim->GetKeyFrame("player", frame, dud, position, false, true);
      position.coords[2] = 0.0f;
      positions.push_back(position);
      // position.Print();
    }
    // printf("\n");
    animPositionCache.insert(std::pair<Animation*, std::vector<Vector3>>(someAnim, positions));
  }

  // full body model template

  Log(e_Notice, "Match", "Match", "Loading fullbody object");

  ObjectLoader loader;
  fullbodyNode = loader.LoadObject(GetScene3D(), "media/objects/players/fullbody.object");

  Log(e_Notice, "Match", "Match", "Fullbody object: getting vertex colors");

  GetVertexColors(colorCoords);

  designatedPossessionPlayer = 0;

  // teams

  Log(e_Notice, "Match", "Match", "Creating teams/players");

  assert(matchData != 0);

  teams[0] = nullptr;
  teams[1] = nullptr;
  // UFG_MOBILE_LINEUP_BEGIN
#ifdef __ANDROID__
  auto& career=blunted::CareerDatabase::GetInstance();
  if(ufg::room::Active()){ufg::room::ApplyRosters(matchData->GetTeamData(0),matchData->GetTeamData(1));}
  else if(career.HasPendingFixture()&&career.GetActiveSave()){
    auto* save=career.GetActiveSave();const auto& fixture=career.GetPendingFixture();
    const int side=fixture.isHome?0:1;
    if(matchData->GetTeamData(side)->GetDatabaseID()==fixture.userTeamDBID&&matchData->GetTeamData(1-side)->GetDatabaseID()==fixture.opponentTeamDBID){
      const auto owned=ufg::DonorMatchRoster(*save);
      if(matchData->GetTeamData(side)->ReplaceCareerRoster(owned)){
        std::vector<int> other;for(const auto& p:matchData->GetTeamData(1-side)->GetPlayerData())if(std::find(owned.begin(),owned.end(),p->GetDatabaseID())==owned.end())other.push_back(p->GetDatabaseID());
        matchData->GetTeamData(1-side)->ReplaceCareerRoster(other);
      }
    }
  }else{ufg::ui::ApplyMobileLineup(matchData->GetTeamData(0));ufg::ui::ApplyMobileLineup(matchData->GetTeamData(1));}  // owner may be the away club
#endif
  // UFG_MOBILE_LINEUP_END
  teams[0] = std::make_unique<Team>(0, this, matchData->GetTeamData(0));
  teams[1] = std::make_unique<Team>(1, this, matchData->GetTeamData(1));
  teams[0]->InitPlayers(fullbodyNode, colorCoords);
  teams[1]->InitPlayers(fullbodyNode, colorCoords);
  // UFG_CAREER_FOCUS_BEGIN: consumed once, so no other match inherits the career setup.
  ufg::TouchInputYaw() = 0.f;
  ufg::CoachInstruction() = -1;
  ufg::TeamEdge(0) = 0.f;
  ufg::TeamEdge(1) = 0.f;
  ufg::CareerPassTrust() = 0.f;
  ufg::Orders().pending = false;
  if (const int focusDB = GetConfiguration()->GetInt("mobile_career_focus", 0); focusDB > 0) {
    GetConfiguration()->Set("mobile_career_focus", 0);
    for (int t = 0; t < 2 && !careerFocus; t++)
      for (const auto& p : teams[t]->GetAllPlayers())
        if (p->GetPlayerData() && p->GetPlayerData()->GetDatabaseID() == focusDB) {
          careerFocus = p.get();
          careerFocusTeam = t;
          teams[t]->SetLockedPlayerID(p->GetID());
          break;
        }
    careerChase = careerFocus && GetConfiguration()->GetBool("mobile_career_chase", true);
  }
  if (const int coachDB = GetConfiguration()->GetInt("mobile_career_coach", 0); coachDB > 0) {
    GetConfiguration()->Set("mobile_career_coach", 0);
    for (int t = 0; t < 2; t++)
      if (matchData->GetTeamData(t)->GetDatabaseID() == coachDB)
        careerCoachTeam = t;
    matchDifficulty = .55f;  // 2027.61: the bench decides here, not the level of the menu
  }
  // UFG_CAREER_FOCUS_END
  // UFG_TRAILER_INIT: consumed once, like the career setup.
  if (GetConfiguration()->GetBool("mobile_trailer", false)) {
    GetConfiguration()->SetBool("mobile_trailer", false);
    trailer.active = true;
    matchImportance = ufg::kFinal;  // the film is of a final: the banner goes up behind the goal
    StartTrailer();
  }

#ifdef __ANDROID__
  if (!goalReels.Load())
    SDL_Log("UFG goals: a celebration is missing");
#endif
  std::vector<Player*> activePlayers;
  teams[0]->GetActivePlayers(activePlayers);
  designatedPossessionPlayer = activePlayers.at(0);
  ballRetainer = 0;

  // officials

  Log(e_Notice, "Match", "Match", "Creating referee/linesmen models");

  std::string kitFilename = "media/objects/players/textures/referee_kit.png";
  boost::intrusive_ptr<Resource<Surface>> kit = ResourceManagerPool::GetInstance()
                                                    .GetManager<Surface>(e_ResourceType_Surface)
                                                    ->Fetch(kitFilename);
  // 2027.18: the referee's shirt is the colour (of six) that reads furthest from both teams'
  // shirts as worn (kit 1 or 2), not only black against yellow teams (2027.9). The yellow
  // referee kit is recoloured, keeping its folds and shading.
  {
    SDL_Surface* source = kit && kit->GetResource() ? kit->GetResource()->GetData() : nullptr;
    const Vector3 options[6] = {Vector3(222, 200, 40), Vector3(26, 28, 33), Vector3(200, 34, 44),
                                Vector3(40, 160, 226), Vector3(140, 206, 44), Vector3(120, 56, 168)};
    Vector3 worn[2];
    for (int t = 0; t < 2; t++) {
      TeamData* team = matchData->GetTeamData(t);
      worn[t] = GetMenuTask() && GetMenuTask()->GetTeamKitNum(t) == 2 ? team->GetColor2()
                                                                      : team->GetColor1();
    }
    auto separation = [](const Vector3& a, const Vector3& b) {
      const float la = a.coords[0] * .3f + a.coords[1] * .59f + a.coords[2] * .11f;
      const float lb = b.coords[0] * .3f + b.coords[1] * .59f + b.coords[2] * .11f;
      return (a - b).GetLength() + 1.2f * std::fabs(la - lb);
    };
    int choice = 0;
    float best = -1;
    for (int i = 0; i < 6; i++) {
      const float s = std::min(separation(options[i], worn[0]), separation(options[i], worn[1])) +
                      (i == 0 ? 30.f : i == 1 ? 15.f : 0.f);  // yellow, then black, by default
      if (s > best) {
        best = s;
        choice = i;
      }
    }
    if (source && choice != 0) {
      bool exists = false;
      auto recoloured = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)
                            ->Fetch("ufg_referee_kit_" + std::to_string(choice), false, exists, true);
      if (!exists) {
        const Vector3 c = options[choice];
        SDL_Surface* out = CreateSDLSurface(source->w, source->h);
        for (int y = 0; y < source->h; y++)
          for (int x = 0; x < source->w; x++) {
            Uint8 r, g, b, a;
            SDL_GetRGBA(sdl_getpixel(source, x, y), source->format, &r, &g, &b, &a);
            const bool shirt = r > 110 && g > 100 && b < g * .62f;
            if (shirt) {
              const float l = (r * .3f + g * .59f + b * .11f) / 210.f;
              r = Uint8(clamp(c.coords[0] * l, 0.f, 255.f));
              g = Uint8(clamp(c.coords[1] * l, 0.f, 255.f));
              b = Uint8(clamp(c.coords[2] * l, 0.f, 255.f));
            }
            sdl_putpixel(out, x, y, SDL_MapRGBA(out->format, r, g, b, a));
          }
        recoloured->GetResource()->SetData(out);
      }
      kit = recoloured;
    }
  }
  officials = std::make_unique<Officials>(this, fullbodyNode, colorCoords, kit, anims);

  dynamicNode->AddObject(officials->GetYellowCardGeom());
  dynamicNode->AddObject(officials->GetRedCardGeom());
  dynamicNode->AddObject(officials->GetFlagGeom(0));  // 2027.44
  dynamicNode->AddObject(officials->GetFlagGeom(1));

  // camera

  Log(e_Notice, "Match", "Match", "Creating camera objects");

  camera = boost::static_pointer_cast<Camera>(
      ObjectFactory::GetInstance().CreateObject("camera", e_ObjectType_Camera));
  GetScene3D()->CreateSystemObjects(camera);
  camera->Init();

  audioReceiver = boost::static_pointer_cast<AudioReceiver>(
      ObjectFactory::GetInstance().CreateObject("audioreceiver", e_ObjectType_AudioReceiver));
  GetScene3D()->CreateSystemObjects(audioReceiver);
  audioReceiver->Init();

  camera->SetFOV(25);
  cameraNode = boost::intrusive_ptr<Node>(new Node("cameraNode"));
  cameraNode->AddObject(camera);
  cameraNode->AddObject(audioReceiver);
  cameraNode->SetPosition(Vector3(40, 0, 100));
  GetDynamicNode()->AddNode(cameraNode);

  // Apply the mobile preset once on upgrade; old PC camera preferences would
  // otherwise silently override every new mobile default.
#ifdef __ANDROID__
  if (GetConfiguration()->GetInt("mobile_camera_revision", 0) < 16) {
    GetConfiguration()->Set("camera_zoom", 0.36f);
    GetConfiguration()->Set("camera_height", 0.30f);
    GetConfiguration()->Set("camera_fov", 0.46f);
    GetConfiguration()->Set("camera_anglefactor", 0.25f);
    GetConfiguration()->Set("mobile_camera_revision", 16);
  }
#endif
  cameraUserZoom = GetConfiguration()->GetReal("camera_zoom", _default_CameraZoom);
  cameraUserHeight = GetConfiguration()->GetReal("camera_height", _default_CameraHeight);
  cameraUserFOV = GetConfiguration()->GetReal("camera_fov", _default_CameraFOV);
  cameraUserAngleFactor =
      GetConfiguration()->GetReal("camera_anglefactor", _default_CameraAngleFactor);

  autoUpdateIngameCamera = true;

  // stadium

  Log(e_Notice, "Match", "Match", "Loading stadium");

  boost::intrusive_ptr<Node> tmpStadiumNode;
  if (!SuperDebug()) {
#ifdef __ANDROID__
    tmpStadiumNode = loader.LoadObject(GetScene3D(), "media/objects/stadiums/test/mobile_stadium.object");
#else
    tmpStadiumNode = loader.LoadObject(GetScene3D(), "media/objects/stadiums/test/test.object");
#endif
    RandomizeAdboards(tmpStadiumNode);
  }
  if (SuperDebug())
    tmpStadiumNode =
        loader.LoadObject(GetScene3D(), "media/objects/stadiums/test/pitchonly.object");
  std::list<boost::intrusive_ptr<Geometry>> stadiumGeoms;

  // split stadium geometry into multiple geometry objects, for more efficient culling
  tmpStadiumNode->GetObjects<Geometry>(e_ObjectType_Geometry, stadiumGeoms);
  assert(stadiumGeoms.size() != 0);

  stadiumNode = boost::intrusive_ptr<Node>(new Node("stadium"));

  std::list<boost::intrusive_ptr<Geometry>>::iterator iter = stadiumGeoms.begin();
  while (iter != stadiumGeoms.end()) {
    boost::intrusive_ptr<Node> tmpNode = SplitGeometry(GetScene3D(), *iter, 24);
    tmpNode->SetLocalMode(e_LocalMode_Absolute);
    stadiumNode->AddNode(tmpNode);

    iter++;
  }
  tmpStadiumNode->Exit();
  tmpStadiumNode.reset();

  stadiumNode->SetLocalMode(e_LocalMode_Absolute);
  GetScene3D()->AddNode(stadiumNode);

#ifdef __ANDROID__
  // Shared meshes with one material each and a skeleton that moves in the vertex shader (simple.vert,
  // fanBone): no Animator and no CPU skinning per fan.
  crowdDetailNode = boost::intrusive_ptr<Node>(new Node("mobile 3d foreground supporters"));
  const auto homePrimary=teams[0]->GetTeamData()->GetColor1(),homeSecondary=teams[0]->GetTeamData()->GetColor2();
  const auto awayPrimary=teams[1]->GetTeamData()->GetColor1(),awaySecondary=teams[1]->GetTeamData()->GetColor2();
  ufg::crowdHomePrimary=ufg::PackCrowdColor(homePrimary.coords[0],homePrimary.coords[1],homePrimary.coords[2]);
  ufg::crowdHomeSecondary=ufg::PackCrowdColor(homeSecondary.coords[0],homeSecondary.coords[1],homeSecondary.coords[2]);
  ufg::crowdAwayPrimary=ufg::PackCrowdColor(awayPrimary.coords[0],awayPrimary.coords[1],awayPrimary.coords[2]);
  ufg::crowdAwaySecondary=ufg::PackCrowdColor(awaySecondary.coords[0],awaySecondary.coords[1],awaySecondary.coords[2]);
  ufg::SetCrowdBadges(teams[0]->GetTeamData()->GetLogoUrl(), teams[1]->GetTeamData()->GetLogoUrl());
  // 2027.55 real 3D people in the first two rows of the two fan blocks of the far stand (12-13k
  // vertices each, three different ones): `columns` seats wide during the match and wider for the
  // supporters' shots of the presentation; the extra ones go once the match starts. The cards of
  // their seats are left out by the shader (crowddetailcolumns).
  const bool crowdOff = ufg::training::IsCrowdDisabled();
  const int quality3D = crowdOff ? 0 : ufg::graphicsQuality.load();
  crowdDetailBaseColumns = quality3D == 0 ? 0 : (quality3D == 1 ? 2 : 4);
  const bool introCrowd = quality3D > 0;
  // 2027.57.2: when the trailer is shot (tools/film/shoot.sh) time does not matter: six rows of them.
  const bool filmCrowd = trailer.active && introCrowd && std::getenv("UFG_FILM_FRAMES") != nullptr;
  const int introColumns = !introCrowd ? crowdDetailBaseColumns : filmCrowd ? 16 : (quality3D == 1 ? 6 : 8);
  const int fanRows = filmCrowd ? 6 : 2;
  static const char* const fanMeshes[] = {"media/objects/crowd/fan_amir.object",
                                          "media/objects/crowd/fan_luka.object",
                                          "media/objects/crowd/fan_marcus.object"};
  auto addFan = [&](int mesh, const Vector3& position, float yaw, bool introOnly) {
    boost::intrusive_ptr<Node> fan = loader.LoadObject(GetScene3D(), fanMeshes[mesh]);
    fan->SetPosition(position);
    Quaternion facing;
    facing.SetAngleAxis(yaw, Vector3(0, 0, 1));
    fan->SetRotation(facing);
    crowdDetailNode->AddNode(fan);
    if (introOnly)
      crowdIntroFans.push_back(fan);
    else {
      crowdDetailFans.push_back(fan);
      crowdDetailBasePositions.push_back(position);
    }
  };
  if (quality3D > 0) {
    for (int mesh = 0; mesh < 3; ++mesh)  // one mesh after another: they are drawn instanced
      for (int side = -1; side <= 1; side += 2)
        for (int row = 0; row < fanRows; ++row)
          for (int column = 0; column < introColumns; ++column) {
            if ((column * 2 + row + (side > 0 ? 1 : 0)) % 3 != mesh) continue;
            const auto p = ufg::FanGroupPlace(side, row, column, introColumns);
            // nobody stands exactly in line or looks exactly the same way
            const float a = std::sin(column * 12.9f + row * 78.2f + side * 3.1f);
            const float b = std::sin(column * 39.3f + row * 11.1f + side * 7.7f);
            const bool inside = row < 2 && std::fabs(column - (introColumns - 1) * .5f) <
                                               crowdDetailBaseColumns * .5f;
            addFan(mesh, Vector3(p.x + .05f * a, p.y + .04f * b, p.z), p.yaw + .16f * b, !inside);
          }
    // 2027.54: bearers of the big flags on the pitch before kick-off, the same people.
    if (introCrowd && !ufg::training::IsTrainingActive()) {
      int mesh = 0;
      for (const auto& bearer : ufg::kFlagBearers)
        addFan(mesh++ % 3, Vector3(bearer.x, bearer.y, 0), bearer.yaw, true);
    }
  }
  ufg::crowdDetailColumns.store(introColumns + 100 * (fanRows - 2));  // as simple.vert reads it
  crowdDetailNode->SetLocalMode(e_LocalMode_Absolute);
  GetScene3D()->AddNode(crowdDetailNode);
  ufg::matchImportance.store(matchImportance);
  ufg::tifoStart.store(trailer.active
                           ? ufg::trailer::AwayFansEnd * .001f - ufg::trailer::BannerLead
                           : ufg::TifoStartSeconds(quality3D > 0));
  ufg::flagBearersShown.store(introCrowd && !ufg::training::IsTrainingActive());
  ufg::stadiumCloth.store(!ufg::training::IsCrowdDisabled());
#endif

  // goal netting

  Log(e_Notice, "Match", "Match", "Preparing goal netting");

  goalsNode = loader.LoadObject(GetScene3D(), "media/objects/stadiums/goals.object");
  goalsNode->SetLocalMode(e_LocalMode_Absolute);
  GetScene3D()->AddNode(goalsNode);
  PrepareGoalNetting();

  // pitch

  Log(e_Notice, "Match", "Match", "Generating pitch");

  {  // 2027.12: by graphics quality, not by the debug flag (desktop: full size)
#ifdef __ANDROID__
    const int quality = ufg::graphicsQuality.load();
#else
    const int quality = 2;
#endif
    // 2027.37: the owner compares the original League Soccer turf with the UFG one.
#ifdef __ANDROID__
    ufg::turfOriginal.store(GetConfiguration()->Get("ufg_turf", "original") != "ufg");
#endif
    const auto size = pitchsampling::PitchTextureSizeFor(quality);
    GeneratePitch(size.diffuseX, size.diffuseY, size.specularX, size.specularY, size.normalX,
                  size.normalY);
  }

  // sun

  Log(e_Notice, "Match", "Match", "Loading sun object");

  sunNode = loader.LoadObject(GetScene3D(), "media/objects/lighting/generic.object");
  GetDynamicNode()->AddNode(sunNode);
  SetRandomSunParams();

  // human gamers

  Log(e_Notice, "Match", "Match", "Human gamer controller init");

  UpdateControllerSetup();

  // 12th man sound

  Log(e_Notice, "Match", "Match", "Loading crowd sounds");

  boost::intrusive_ptr<Resource<SoundBuffer>> soundBufferRes =
      ResourceManagerPool::GetInstance()
          .GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)
          ->Fetch("media/sounds/crowd01.wav", true, true);
  crowd01 = boost::static_pointer_cast<Sound>(
      ObjectFactory::GetInstance().CreateObject("crowd01sound", e_ObjectType_Sound));
  GetScene3D()->CreateSystemObjects(crowd01);
  crowd01->SetSoundBuffer(soundBufferRes);
  crowd01->SetGain(0.0f);
  crowd01->SetLoop(true);
  crowd01->Poke(e_SystemType_Audio);
  GetScene3D()->AddObject(crowd01);

  soundBufferRes = ResourceManagerPool::GetInstance()
                       .GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)
                       ->Fetch("media/sounds/crowd02.wav", true, true);
  crowd02 = boost::static_pointer_cast<Sound>(
      ObjectFactory::GetInstance().CreateObject("crowd02sound", e_ObjectType_Sound));
  GetScene3D()->CreateSystemObjects(crowd02);
  crowd02->SetSoundBuffer(soundBufferRes);
  crowd02->SetGain(0.0f);
  crowd02->SetLoop(true);
  crowd02->Poke(e_SystemType_Audio);
  GetScene3D()->AddObject(crowd02);
#ifdef __ANDROID__
  if (GetConfiguration()->Get("match_weather", "auto") != "clear") {  // 2027.60 tools/audio/make_rain.py
    soundBufferRes = ResourceManagerPool::GetInstance()
                         .GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)
                         ->Fetch("media/sounds/rain.wav", true, true);
    rainSound = boost::static_pointer_cast<Sound>(
        ObjectFactory::GetInstance().CreateObject("rainsound", e_ObjectType_Sound));
    GetScene3D()->CreateSystemObjects(rainSound);
    rainSound->SetSoundBuffer(soundBufferRes);
    rainSound->SetGain(0.0f);
    rainSound->SetLoop(true);
    rainSound->Poke(e_SystemType_Audio);
    GetScene3D()->AddObject(rainSound);
  }
#endif

  // match params

  matchTime_ms = 0;
  matchTimeExact_ms = 0.0;
  pause = false;
  inPlay = false;
  inSetPiece = false;
  goalScored = false;
  ballIsInGoal = false;
  lastGoalTeamID = 0;
  for (unsigned int i = 0; i < e_TouchType_SIZE; i++) {
    lastTouchTeamIDs[i] = -1;
  }
  lastTouchTeamID = -1;
  lastGoalScorer = 0;
  bestPossessionTeamID = -1;
  SetMatchPhase(e_MatchPhase_PreMatch);
#ifdef __ANDROID__
  {
    // 2026.21.3: about one match in three is played in the evening under
    // floodlights ("match_lighting": auto/day/night).
    // 2027.33: the owner asked for one general look instead of day and night - every match is
    // played in the tuned daylight grade; "match_lighting" is ignored.
    // 2027.48: the choice is back ("Время суток" in the match settings): "night" is an evening
    // match under floodlights with its own grade (mobile.frag, DrawMobileSky); "day" and "auto"
    // are the tuned daylight look.
    ufg::eveningMatch.store(GetConfiguration()->Get("match_lighting", "day") == "night");
    // 2026.21.13: about one match in six is played in the rain ("match_weather":
    // auto/clear/rain). Rain is drawn on screen, darkens and glosses the turf and makes the
    // ball skid (existing wet-pitch physics: less grass friction).
    const std::string weather = GetConfiguration()->Get("match_weather", "auto");
    const bool rain = weather == "rain" || (weather == "auto" && random(0.f, 1.f) < .16f);
    rainPeak = rain ? random(.65f, 1.f) : 0.f;
    if (const char* fixed = std::getenv("UFG_RAIN"))
      if (rain)
        rainPeak = std::strtof(fixed, nullptr);
    ufg::rainIntensity.store(ufg::wet::Fall(rainPeak, 0.f));
    ufg::kitSoak.store(rain ? .45f : 0.f);
    if (rain && ball)
      ball->SetWeather(ball->GetWeatherWind(), .45f + .45f * rainPeak);
  }
#endif

  gameSequenceInfo = GetScheduler()->GetTaskSequenceInfo("game");

  previousProcessTime_ms =
      EnvironmentManager::GetInstance().GetGameTime_ms() - gameSequenceInfo.startTime_ms;
  previousPutTime_ms =
      EnvironmentManager::GetInstance().GetGameTime_ms() - gameSequenceInfo.startTime_ms;
  timeSincePreviousProcess_ms = 0;
  timeSincePreviousPut_ms = 0;

  // everybody hates him, this poor bloke

  Log(e_Notice, "Match", "Match", "Creating referee functionality");

  referee = std::make_unique<Referee>(this);

  // GUI

  Log(e_Notice, "Match", "Match", "Creating GUI elements");

  Gui2Root* root = menuTask->GetWindowManager()->GetRoot();

  radar = std::make_unique<Gui2Radar>(
      menuTask->GetWindowManager(), "game_radar", 38, 78, 24, 18, this,
      matchData->GetTeamData(0)->GetColor1(), matchData->GetTeamData(0)->GetColor2(),
      matchData->GetTeamData(1)->GetColor1(), matchData->GetTeamData(1)->GetColor2());
  root->AddView(radar.get());
#ifdef __ANDROID__
  radar->Hide();
#else
  radar->Show();
#endif

  tacticsDebug = nullptr;
  if (1 == 2) {
    tacticsDebug = std::make_unique<Gui2TacticsDebug>(menuTask->GetWindowManager(),
                                                      "game_tacticsdebug", 22, 1.3f, 56, 26, this);
    root->AddView(tacticsDebug.get());
    tacticsDebug->Show();

    const TeamTactics& tactics = matchData->GetTeamData(0)->GetTactics();
    const map_Properties* userMods = tactics.userProperties.GetProperties();
    map_Properties::const_iterator tacIter = userMods->begin();
    int i = 0;
    while (tacIter != userMods->end()) {
      printf("adding tactical debug item %s (%s)\n", (*tacIter).first.c_str(),
             (*tacIter).second.c_str());
      Vector3 color(sin(i * 0.7f) * 0.5 + 0.5, cos(i * 0.9f) * 0.5 + 0.5,
                    sin(i * 1.1f) * 0.5 + 0.5);
      color = color.GetNormalized(0) * 255;
      color = color * 0.7f + Vector3(255, 255, 255) * 0.3f;
      Vector3 color1 = color * 0.6f;
      Vector3 color2 = color * 0.4f;
      Vector3 color3 = color * 1.0f;
      tacticsDebug->AddEntry((*tacIter).first, color1, color2, color3);
      tacIter++;
      i++;
    }
    tacticsDebug->Redraw();
  }

  scoreboard = std::make_unique<Gui2ScoreBoard>(menuTask->GetWindowManager(), this);
  root->AddView(scoreboard.get());
#ifdef __ANDROID__
  scoreboard->Hide();
#else
  scoreboard->Show();
#endif

  playerHUD = std::make_unique<Gui2PlayerHUD>(menuTask->GetWindowManager(), this);
  root->AddView(playerHUD.get());
  playerHUD->Show();

  statsOverlay = std::make_unique<Gui2StatsOverlay>(menuTask->GetWindowManager(), this);
  root->AddView(statsOverlay.get());
  statsOverlay->Hide();

  messageCaption =
      std::make_unique<Gui2Caption>(menuTask->GetWindowManager(), "game_messages", 0, 0, 80, 4, "");
  messageCaption->SetColor(Vector3(255, 255, 255));
  messageCaption->SetOutlineColor(Vector3(0, 0, 0));
  messageCaption->SetTransparency(0.0f);
  root->AddView(messageCaption.get());
  messageCaption->Hide();
  messageCaptionRemoveTime_ms = 0;

  // for usage in destructor
  scene3D = GetScene3D();

  // replays

  Log(e_Notice, "Match", "Match", "Initialising replay data array");

  std::list<boost::intrusive_ptr<Spatial>> spatials;
  GetReplaySpatials(spatials);

  std::list<boost::intrusive_ptr<Spatial>>::iterator spatialIter = spatials.begin();
  while (spatialIter != spatials.end()) {
    auto spatial = std::make_unique<ReplaySpatial>(GetReplaySize_ms() / 10);
    spatial->spatial = *spatialIter;
    replay.push_back(std::move(spatial));
    spatialIter++;
  }
  replayBallTouchesNetFrames =
      blunted::circular_buffer<ReplayBallTouchesNetFrame>(GetReplaySize_ms() / 10);

  excitement = 0.0f;
  excitementEventBoost = 0.0f;
  excitementEventTimer_ms = 0;
  crowdAmbientGain = 0.0f;
  crowdReactionGain = 0.0f;

  lastBodyBallCollisionTime_ms = 0;

  gameOver = false;

  possessionSideHistory = std::make_unique<ValueHistory<float>>(6000);

#ifdef __ANDROID__
  // Place both teams in legal kickoff halves BEFORE any presentation frame (nobody is drawn until
  // it is over); the scheduled prepare/whistle remains the normal referee handoff.
  if (ufg::training::GetMode() != ufg::training::Mode::None) {
    preMatchPresentationSkipped = true;
    ApplyTrainingFormation(true);
  } else {
    referee->PrepareSetPiece(e_SetPiece_KickOff);
  }
#endif

  Log(e_Notice, "Match", "Match", "Done creating match!");

  // light test

  int maxTestLights = 0;
  if (maxTestLights > 0) {
    std::vector<boost::intrusive_ptr<Light>> lightTest(maxTestLights);
    for (int li = 0; li < maxTestLights; li++) {
      lightTest[li] = boost::static_pointer_cast<Light>(ObjectFactory::GetInstance().CreateObject(
          "testLight #" + int_to_str(li), e_ObjectType_Light));
      scene3D->CreateSystemObjects(lightTest[li]);
      lightTest[li]->SetShadow(false);
      lightTest[li]->SetType(e_LightType_Point);
      lightTest[li]->SetColor(Vector3(sin(li) * 0.5f + 0.5f, sin(li + 0.66f * pi) * 0.5f + 0.5f,
                                      sin(li * 1.33f * pi) * 0.5f + 0.5f));
      lightTest[li]->SetPosition(Vector3(sin(li / (float)maxTestLights * 2 * pi) * 40,
                                         cos(li / (float)maxTestLights * 2 * pi) * 30, 0.5f));
      lightTest[li]->SetRadius(8.0f);
      scene3D->AddObject(lightTest[li]);
    }
  }

  if (_positionLogging)
    positionLogFile.open("positions.log", std::ios::out);

  if (Verbose())
    printf("ready..\n");
  sig_OnCreatedMatch(this);
  if (Verbose())
    printf("set..\n");
  LoadingMatchPage* loadingMatchPage = static_cast<LoadingMatchPage*>(
      menuTask->GetWindowManager()->GetPageFactory()->GetMostRecentlyCreatedPage());
  loadingMatchPage->Close();
  if (Verbose())
    printf("loadingmatchpage closed\n");
}

Match::~Match() {
#ifdef __ANDROID__
  ufg::filmStandsSeconds.store(-1.f);
#endif
  ufg::TouchInputYaw() = 0.f;
  ufg::CoachInstruction() = -1;
}

float Match::GetTeamDifficulty(int teamID) const {
#if defined(__ANDROID__) && !defined(__aarch64__)
  // PC preview only: UFG_HOME_DIFF=1 lets the home team play at a level of its own (balance runs).
  static const char* home = std::getenv("UFG_HOME_DIFF");
  if (home && teamID == 0)
    return clamp(float(std::atof(home)), 0.0f, 1.0f);
#endif
  return clamp(matchDifficulty + ufg::TeamEdge(teamID).load(std::memory_order_relaxed), 0.0f, 1.0f);
}

// UFG_MATCH_STATS: how a team attacks (every tenth of a second of open play).
namespace {
struct AttackStats {
  double possession_s = 0, forward_m = 0;
  int spells = 0, longSpells = 0, thirdEntries = 0, boxEntries = 0, backPasses = 0;
  double longest_s = 0, spell_s = 0;
  float lastX = 0;
  bool inThird = false, inBox = false;
} attackStats[2];
int attackTeam = -1;
void SampleAttack(Match* match) {
  Player* carrier = match->GetDesignatedPossessionPlayer();
  if (!carrier || !match->GetTeam(carrier->GetTeamID())->HasPossession())
    return;
  const int t = carrier->GetTeamID();
  const Vector3 ball = match->GetBall()->Predict(0);
  const float x = ball.coords[0] * -match->GetTeam(t)->GetSide();
  AttackStats& a = attackStats[t];
  if (t != attackTeam) {
    if (attackTeam >= 0 && attackStats[attackTeam].spell_s > 8.0)
      ++attackStats[attackTeam].longSpells;
    attackTeam = t;
    ++a.spells;
    a.spell_s = 0;
    a.lastX = x;
    a.inThird = a.inBox = false;
  }
  a.possession_s += .1;
  a.spell_s += .1;
  a.longest_s = std::max(a.longest_s, a.spell_s);
  a.forward_m += x - a.lastX;
  a.lastX = x;
  const bool third = x > pitchHalfW / 3.f;
  const bool box = x > pitchHalfW - 16.5f && std::fabs(ball.coords[1]) < 20.2f;
  a.thirdEntries += third && !a.inThird;
  a.boxEntries += box && !a.inBox;
  a.inThird = a.inThird || third;
  a.inBox = a.inBox || box;
}
void PrintAttack(Match* match) {
  for (int t = 0; t < 2; t++) {
    const AttackStats& a = attackStats[t];
    MatchData* d = match->GetMatchData();
    std::printf("[attack] t=%lu team %d level %.2f poss_s %.0f spells %d long %d longest %.0f "
                "fwd %.2f third %d box %d shots %d ontarget %d goals %d passes %d/%d fouls %d\n",
                match->GetActualTime_ms() / 1000, t, match->GetTeamDifficulty(t), a.possession_s,
                a.spells, a.longSpells, a.longest_s,
                a.possession_s > 0 ? a.forward_m / a.possession_s : 0., a.thirdEntries,
                a.boxEntries, d->GetShots(t), d->GetShotsOnTarget(t), match->GetScore(t),
                d->GetPassesCompleted(t), d->GetPassAttempts(t), d->GetFouls(t));
  }
  std::fflush(stdout);
}
}  // namespace

void Match::Exit() {
  // UFG_MATCH_STATS=1: one-line summary for automated CPU-vs-CPU balance runs.
  if (std::getenv("UFG_MATCH_STATS") && matchData) {
    auto* d = matchData;
    const double total = double(d->GetPossessionTime_ms(0)) + d->GetPossessionTime_ms(1);
    std::printf("[match-stats] goals %d-%d possession %.0f%% shots %d-%d on_target %d-%d "
                "passes %d/%d-%d/%d fouls %d-%d\n",
                GetScore(0), GetScore(1), total > 0 ? 100.0 * d->GetPossessionTime_ms(0) / total : 50.0,
                d->GetShots(0), d->GetShots(1), d->GetShotsOnTarget(0), d->GetShotsOnTarget(1),
                d->GetPassesCompleted(0), d->GetPassAttempts(0), d->GetPassesCompleted(1),
                d->GetPassAttempts(1), d->GetFouls(0), d->GetFouls(1));
    if (ufg::shotstats::count > 0)
      std::printf("[match-stats] shot speed avg %.1f m/s (%.0f km/h), max %.1f m/s, shots %ld\n",
                  ufg::shotstats::sumMilli / 1000.0 / ufg::shotstats::count,
                  ufg::shotstats::sumMilli / 1000.0 / ufg::shotstats::count * 3.6,
                  ufg::shotstats::maxMilli / 1000.0, ufg::shotstats::count.load());
    std::printf("[match-stats] attacking runs %ld\n", ufg::shotstats::runs.load());
    PrintAttack(this);
    ufg::motionstats::Print(ufg::motionstats::seconds);
    attackStats[0] = attackStats[1] = {};
    attackTeam = -1;
    std::printf("[match-stats] AI carrier decisions %ld: carry %ld, take on %ld\n",
                ufg::shotstats::carrierDecisions.load(), ufg::shotstats::carryDecisions.load(),
                ufg::shotstats::takeOns.load());
    std::printf("[match-stats] tackles in reach %ld, man brought down %ld\n",
                ufg::shotstats::tackleChecks.load(), ufg::shotstats::tackleTrips.load());
    if (ufg::shotstats::bunchSamples > 0)
      std::printf("[match-stats] bunched teammate pairs away from the ball: %.2f per sample "
                  "(%ld samples)\n",
                  double(ufg::shotstats::bunched.load()) / ufg::shotstats::bunchSamples,
                  ufg::shotstats::bunchSamples.load());
    {
      std::vector<ufg::speedstats::Entry> run;
      for (const auto& p : ufg::speedstats::players) run.push_back(p.second);
      std::sort(run.begin(), run.end(), [](const auto& a, const auto& b) { return a.stat < b.stat; });
      if (run.size() >= 4) {
        auto avg = [&](std::size_t from, std::size_t to, bool stat) {
          float sum = 0;
          for (std::size_t i = from; i < to; i++) sum += stat ? run[i].stat : run[i].top;
          return sum / float(to - from);
        };
        const std::size_t q = run.size() / 4;
        std::printf("[match-stats] top speed: slowest quarter (pace %.2f) %.2f m/s, fastest quarter "
                    "(pace %.2f) %.2f m/s\n",
                    avg(0, q, true), avg(0, q, false), avg(run.size() - q, run.size(), true),
                    avg(run.size() - q, run.size(), false));
      }
    }
    std::fflush(stdout);
  }
  if (Verbose())
    printf("exiting match.. ");

  if (Verbose())
    printf("\nscene3D tree before match Exit():\n");
  if (Verbose())
    scene3D->PrintTree();

  possessionSideHistory.reset();

  anims.reset();
  teams[0]->Exit();
  teams[1]->Exit();
  teams[0].reset();
  teams[1].reset();
  officials.reset();
  ball.reset();
  referee.reset();
  delete matchData;
  menuTask->SetMatchData(nullptr);

  mentalImages.clear();

  fullbodyNode->Exit();

  fullbodyNode.reset();

  // Exit() removes messageCaption from the GUI view tree (root) and cleans up
  // its own children; reset() then deletes the Gui2Caption exactly once.
  // Without this, root's cascading Exit() (triggered below by menuTask.reset())
  // would delete it first, leaving this unique_ptr dangling and causing a
  // heap-use-after-free when Match's destructor runs.
  messageCaption->Exit();
  messageCaption.reset();

  // remove, don't delete, because main.cpp is owner
  GetDynamicNode()->RemoveObject(GetGreenDebugPilon());
  GetDynamicNode()->RemoveObject(GetBlueDebugPilon());
  GetDynamicNode()->RemoveObject(GetYellowDebugPilon());
  GetDynamicNode()->RemoveObject(GetRedDebugPilon());
  GetDynamicNode()->RemoveObject(GetSmallDebugCircle1());
  GetDynamicNode()->RemoveObject(GetSmallDebugCircle2());
  GetDynamicNode()->RemoveObject(GetLargeDebugCircle());

  scene3D->DeleteNode(GetDynamicNode());
  scene3D->DeleteNode(stadiumNode);
  scene3D->DeleteNode(goalsNode);
#ifdef __ANDROID__
  if (crowdDetailNode) scene3D->DeleteNode(crowdDetailNode);
  ufg::stadiumCloth.store(false);
  ufg::flagBearersShown.store(false);
  crowdDetailFans.clear();
  crowdIntroFans.clear();
  crowdDetailBasePositions.clear();
  crowdDetailNode.reset();
#endif

  audioReceiver.reset();

  scene3D->DeleteObject(crowd01);
  scene3D->DeleteObject(crowd02);
  if (rainSound)
    scene3D->DeleteObject(rainSound);

  radar->Exit();
  radar.reset();
  if (playerHUD) {
    playerHUD->Exit();
    playerHUD.reset();
  }
  if (tacticsDebug) {
    tacticsDebug->Exit();
    tacticsDebug.reset();
  }

  scoreboard->Exit();
  scoreboard.reset();

  statsOverlay->Exit();
  statsOverlay.reset();

  animPositionCache.clear();

  menuTask.reset();
  if (Verbose())
    printf("remaining tree (should be none):\n");
  if (Verbose())
    scene3D->PrintTree();
  if (Verbose())
    printf("done printing\n");

  if (Verbose())
    printf("done\n");

  /*
    if (missingAnims.size() > 0) {
      printf("*** MISSING ANIMS ***\n");
      std::sort(missingAnims.begin(), missingAnims.end());
      for (unsigned int i = 0; i < missingAnims.size(); i++) {
        //printf("[%i times] dir %f, %f, %f; velo %i; bodydir(abs) %f, %f, %f\n",
    missingAnims.at(i).timesMissed, missingAnims.at(i).outgoingDirection.coords[0],
    missingAnims.at(i).outgoingDirection.coords[1], missingAnims.at(i).outgoingDirection.coords[2],
    missingAnims.at(i).outgoingVelocity, missingAnims.at(i).outgoingBodyDirectionAbs.coords[0],
    missingAnims.at(i).outgoingBodyDirectionAbs.coords[1],
    missingAnims.at(i).outgoingBodyDirectionAbs.coords[2]); printf("[%i times] dir %i; velo %i;
    bodydir(rel) %i; average difference: %i\n", missingAnims.at(i).timesMissed,
    int(round(missingAnims.at(i).outgoingDirection.GetAngle2D(Vector3(0, -1, 0)) / pi * 180.0f)),
    missingAnims.at(i).outgoingVelocity,
    int(round(missingAnims.at(i).outgoingBodyDirection.GetAngle2D(Vector3(0, -1, 0)) / pi *
    180.0f)), int(round(missingAnims.at(i).angleDifference / pi * 180.0f)));
      }
      printf("*********************\n");
      missingAnims.clear();
    }
  */

  if (_positionLogging)
    positionLogFile.close();

  sig_OnExitedMatch(this);
}

void Match::SetRandomSunParams() {
  if (Verbose())
    printf("setting random sun params\n");

  float brightness = 1.0f;

  Vector3 sunPos = Vector3(-1.2f, 0.4f, 1.0f);  // sane default
  float averageHeightMultiplier = 1.3f;
  sunPos = Vector3(clamp(random(-1.7f, 1.7f), -1.0, 1.0), clamp(random(-1.7f, 1.7f), -1.0, 1.0),
                   averageHeightMultiplier);
  // The film of the trailer is shot in pieces (tools/film): one light for all of them, the middle of
  // what a match can have.
  const bool film = ufg::filmRecording.load();
  if (film)
    sunPos = Vector3(-.85f, -.6f, averageHeightMultiplier);
  sunPos.Normalize();
  if (random(0, 1) > 0.5f && sunPos.coords[1] > 0.25f)
    sunPos.coords[1] = -sunPos.coords[1];  // sun more often on (default) camera side (coming from
                                           // front == clearer lighting on players)
  sunNode->GetObject("sun")->SetPosition(sunPos * 10000.0f);

  float defaultRadius = 1000000.0f;
  float sunRadius = defaultRadius;
  boost::static_pointer_cast<Light>(sunNode->GetObject("sun"))->SetRadius(sunRadius);

  Vector3 sunColorNoon(0.9, 0.8, 1.0);
  sunColorNoon *= 1.4f;
  Vector3 sunColorDusk(1.4, 0.9, 0.7);
  sunColorDusk *= 1.2f;

  float noonBias = pow(NormalizedClamp(sunPos.coords[2], 0.5f, 1.0f), 1.2f);
  Vector3 sunColor = sunColorNoon * noonBias + sunColorDusk * (1.0f - noonBias);

  Vector3 randomAddition(random(-0.1, 0.1), random(-0.1, 0.1), random(-0.1, 0.1));
  randomAddition *= film ? 0.f : 1.2f;
  sunColor += randomAddition;

  if (Verbose())
    printf("sunlight noonbias: %f, random addition: ", noonBias);
  if (Verbose())
    randomAddition.Print();

  boost::static_pointer_cast<Light>(sunNode->GetObject("sun"))->SetColor(sunColor * brightness);
}

void Match::RandomizeAdboards(boost::intrusive_ptr<Node> stadiumNode) {
  if (Verbose())
    printf("randomizing adboards..\n");

  // collect texture files

  DirectoryParser parser;
  std::vector<std::string> files;
  parser.Parse("media/textures/adboards/memes", "png", files, false);

  std::vector<boost::intrusive_ptr<Resource<Surface>>> adboardSurfaces;
  for (unsigned int i = 0; i < files.size(); i++) {
    Log(e_Notice, "Match", "RandomizeAdboards", "loading adboard file " + files.at(i));
    adboardSurfaces.push_back(ResourceManagerPool::GetInstance()
                                  .GetManager<Surface>(e_ResourceType_Surface)
                                  ->Fetch(files.at(i)));
  }
  if (Verbose())
    printf("%zu adboards loaded (out of %zu files)\n", adboardSurfaces.size(), files.size());
  if (adboardSurfaces.empty())
    return;

#ifdef __ANDROID__
  // 2027.28: every board gets the LED atlas (tools/graphics/led_atlas.py); mobile.frag cycles
  // each 16 m section through all the adverts like real perimeter screens.
  if (ufg::AssetExists("media/textures/adboards/led/ad_led_atlas.png")) {
    adboardSurfaces.assign(1, ResourceManagerPool::GetInstance()
                                  .GetManager<Surface>(e_ResourceType_Surface)
                                  ->Fetch("media/textures/adboards/led/ad_led_atlas.png"));
  }
#endif
  // Deal a shuffled rotation so every design is used before one repeats.
  std::mt19937 adboardRandom(std::random_device{}());
  std::shuffle(adboardSurfaces.begin(), adboardSurfaces.end(), adboardRandom);
  size_t nextAdboard = 0;

  // collect adboard geoms

  std::list<boost::intrusive_ptr<Geometry>> stadiumGeoms;
  stadiumNode->GetObjects<Geometry>(e_ObjectType_Geometry, stadiumGeoms, true);
  if (Verbose())
    printf("number of stadium objects: %zu\n", stadiumGeoms.size());

  // replace

  std::list<boost::intrusive_ptr<Geometry>>::const_iterator stadiumGeomsIter = stadiumGeoms.begin();
  while (stadiumGeomsIter != stadiumGeoms.end()) {
    boost::intrusive_ptr<Geometry> geomObject = *stadiumGeomsIter;
    assert(geomObject != boost::intrusive_ptr<Object>());
    boost::intrusive_ptr<Resource<GeometryData>> adboardGeom = geomObject->GetGeometryData();

    adboardGeom->resourceMutex.lock();

    std::vector<MaterializedTriangleMesh>& tmesh =
        adboardGeom->GetResource()->GetTriangleMeshesRef();

    for (unsigned int i = 0; i < tmesh.size(); i++) {
      if (tmesh.at(i).material.diffuseTexture != boost::intrusive_ptr<Resource<Surface>>()) {
        std::string identString = tmesh.at(i).material.diffuseTexture->GetIdentString();
        // printf("%s\n", identString.c_str());
        // 2027.51: the band between the tiers (abstractads.png, a static picture) becomes a
        // ribbon screen with the same LED programme as the perimeter boards (mobile.frag maps it
        // by world position, 12.8 m per advert).
        bool ribbon = false;
#ifdef __ANDROID__
        ribbon = identString.find("abstractads") != std::string::npos &&
                 ufg::AssetExists("media/textures/adboards/led/ad_led_atlas.png");
#endif
        if (identString.find("ad_placeholder") == 0 || ribbon) {
          tmesh.at(i).material.diffuseTexture =
              adboardSurfaces.at(nextAdboard++ % adboardSurfaces.size());
          tmesh.at(i).material.specular_amount = 0.2f;
          tmesh.at(i).material.shininess = 0.1f;
        }
      } else if (Verbose())
        printf("no diffuse texture\n");
    }

    adboardGeom->resourceMutex.unlock();

    geomObject->OnUpdateGeometryData();

    stadiumGeomsIter++;
  }
}

void Match::UpdateControllerSetup() {
  // remove current gamers
  teams[0]->DeleteHumanGamers();
  teams[1]->DeleteHumanGamers();

  // add new
  const std::vector<SideSelection> sides = menuTask->GetControllerSetup();
  for (unsigned int i = 0; i < sides.size(); i++) {
    const int controllerID = sides.at(i).controllerID;
    if ((sides.at(i).side == -1 || sides.at(i).side == 1) && controllerID >= 0 &&
        controllerID < static_cast<int>(controllers.size())) {
      int teamID = int(round(sides.at(i).side * 0.5 + 0.5));
      teams[teamID]->AddHumanGamer(controllers.at(controllerID),
                                   (e_PlayerColor)i);  // todo: proper color
      // printf("team id %i, %i\n", teamID, sides.at(i).controllerID);
    }
  }
}

void Match::SpamMessage(const std::string& msg, int time_ms) {
  // 2027.31: queued; the caption is drawn in Put (render thread), see match.hpp.
  std::lock_guard<std::mutex> lock(pendingMessageMutex);
  pendingMessage = msg;
  pendingMessageTime_ms = time_ms;
  pendingMessageStamp_ms = actualTime_ms;
}

Player* Match::GetPlayer(int playerID) {
  for (int t = 0; t < 2; t++) {
    for (unsigned int p = 0; p < teams[t]->GetAllPlayers().size(); p++) {
      if (teams[t]->GetAllPlayers().at(p)->GetID() == playerID) {
        return teams[t]->GetAllPlayers().at(p).get();
      }
    }
  }

  assert(1 == 2);  // shouldn't be here ;)
  return 0;
}

void Match::GetAllTeamPlayers(int teamID, std::vector<Player*>& players) {
  teams[teamID]->GetAllPlayers(players);
}

void Match::GetActiveTeamPlayers(int teamID, std::vector<Player*>& players) {
  teams[teamID]->GetActivePlayers(players);
}

void Match::GetOfficialPlayers(std::vector<PlayerBase*>& players) {
  officials->GetPlayers(players);
}

const MentalImage* Match::GetMentalImage(int history_ms) {
  // 2027.27: never at(-1) on an empty history (std::out_of_range = SIGABRT, the app closes).
  // The history is emptied by ResetSituation and the trailer's scripted attack; a snapshot of
  // now is the right answer until the next frame adds one.
  if (mentalImages.empty()) {
    auto now = std::make_shared<MentalImage>(this);
    now->TakeSnapshot();
    mentalImages.push_back(now);
  }
  int index = int(round((float)history_ms / 10.0));
  if (index >= (signed int)mentalImages.size())
    index = mentalImages.size() - 1;
  if (index < 0)
    index = 0;

  mentalImages.at(index)->SetTimeStampNeg_ms(index * 10.0f);

  return mentalImages.at(index).get();
}

void Match::UpdateLatestMentalImageBallPredictions() {
  if (mentalImages.size() > 0)
    mentalImages.at(0)->UpdateBallPredictions();
}

void Match::ResetSituation(const Vector3& focusPos) {
  camPos.clear();
#ifdef __ANDROID__
  mobileBroadcastCamera.Reset();
#endif
  SetBallRetainer(nullptr);
  SetGoalScored(false);
  mentalImages.clear();
  goalScored = false;
  ballIsInGoal = false;
  for (unsigned int i = 0; i < e_TouchType_SIZE; i++) {
    lastTouchTeamIDs[i] = -1;
  }
  lastTouchTeamID = -1;
  lastGoalScorer = 0;
  bestPossessionTeamID = -1;

  mentalImages.clear();
  possessionSideHistory->Clear();

  lastBodyBallCollisionTime_ms = 0;

  ball->ResetSituation(focusPos);
  teams[0]->ResetSituation(focusPos);
  teams[1]->ResetSituation(focusPos);

  // reset temporalsmoother vars
  // todo: not sure if we may access buf_ vars here
  /*
    buf_cameraOrientation.Clear();
    buf_cameraNodeOrientation.Clear();
    buf_cameraNodePosition.Clear();
    buf_cameraFOV.Clear();
  */
}

void Match::SetMatchPhase(e_MatchPhase newMatchPhase) {
  matchPhase = newMatchPhase;
  if (matchPhase == e_MatchPhase_1stHalf)
    matchTime_ms = 0;
  else if (matchPhase == e_MatchPhase_2ndHalf)
    matchTime_ms = 2700000;
  else if (matchPhase == e_MatchPhase_1stExtraTime)
    matchTime_ms = 5400000;
  else if (matchPhase == e_MatchPhase_2ndExtraTime)
    matchTime_ms = 6300000;
  else if (matchPhase == e_MatchPhase_Penalties)
    matchTime_ms = 7200000;

  matchTimeExact_ms = static_cast<double>(matchTime_ms);
  periodClock.Reset(matchTime_ms,(matchPhase==e_MatchPhase_1stExtraTime||matchPhase==e_MatchPhase_2ndExtraTime)?900000:2700000);

  if (matchPhase == e_MatchPhase_2ndHalf) {
    teams[0]->RelaxFatigue(0.05f);
    teams[1]->RelaxFatigue(0.05f);
  }
}

signed int Match::GetBestPossessionTeamID() {
  return bestPossessionTeamID;
}

void Match::GameOver() {
  gameOver = true;
}

void Match::ForgetPlayer(Player* gone) {
  if (!gone)
    return;
  if (ballRetainer == gone)
    SetBallRetainer(nullptr);
  Team* own = teams[gone->GetTeamID()].get();
  own->ForgetPlayer(gone);
  if (designatedPossessionPlayer == gone)
    designatedPossessionPlayer = own->GetDesignatedTeamPossessionPlayer();
  std::vector<Player*> opponents;
  teams[1 - gone->GetTeamID()]->GetActivePlayers(opponents);
  for (Player* p : opponents)
    if (p->GetManMarkingID() == gone->GetID())
      p->SetManMarkingID(-1);
}

// UFG_MOBILE_LINEUP_BEGIN
bool Match::SwapMobileLineup(int side,int firstID,int secondID) {
  if(side<0||side>1||!pause)return false;
  bool changed=teams[side]->SwapMobileLineup(firstID,secondID,fullbodyNode,colorCoords);
  if(changed&&!designatedPossessionPlayer->IsActive())designatedPossessionPlayer=teams[side]->GetDesignatedTeamPossessionPlayer();
  if(changed&&ballRetainer&&!ballRetainer->IsActive())SetBallRetainer(nullptr);
  return changed;
}
// UFG_MOBILE_LINEUP_END

void Match::AddExcitementBoost(float amount, int duration_ms) {
  if (amount <= 0.0f || duration_ms <= 0)
    return;
  amount = clamp(amount, 0.0f, 1.0f);
  if (amount > excitementEventBoost)
    excitementEventBoost = amount;
  if (duration_ms > excitementEventTimer_ms)
    excitementEventTimer_ms = duration_ms;
}

void Match::UpdateCrowdAudio() {
  if (!pause) {
    float currentExcitement = 0.24f;
    if (IsGoalScored()) {
      currentExcitement = 1.0f;
    } else if (IsInPlay() && GetBestPossessionTeamID() != -1) {
      Team* possessionTeam = teams[GetBestPossessionTeamID()].get();
      Player* possessionPlayer = GetPlayer(possessionTeam->GetBestPossessionPlayerID());
      if (possessionPlayer) {
        float distance = (Vector3(pitchHalfW * -possessionTeam->GetSide(), 0, 0) -
                          possessionPlayer->GetPosition())
                             .GetLength();
        distance = clamp(distance / 80.0f, 0.3f, 0.7f);
        currentExcitement = pow(1.0f - distance, 1.2f);
      }
    }

#ifdef __ANDROID__
    // 2026.21.3: follow the same excitement that stands supporters up, so
    // the roar and the standing crowd arrive together.
    currentExcitement = std::max(currentExcitement, ufg::crowdExcitement.load());
#endif
    if (currentExcitement > excitement) {
      // Rise about twice as fast as before (0.03 -> 0.06 per 10 ms tick).
      excitement = clamp(excitement * 0.90f + currentExcitement * 0.10f, 0.0f, 1.0f);
    } else {
      excitement = clamp(excitement * 0.997f + currentExcitement * 0.003f, 0.0f, 1.0f);
    }

    if (excitementEventTimer_ms > 0) {
      excitementEventTimer_ms = std::max(0, excitementEventTimer_ms - 10);
      excitementEventBoost *= excitementEventDecayRate;
      if (excitementEventTimer_ms == 0)
        excitementEventBoost = 0.0f;
    }
  }

  const float effectiveExcitement = clamp(excitement + excitementEventBoost, 0.0f, 1.0f);
  const float masterVolume = clamp(GetConfiguration()->GetReal("audio_volume", 0.5f), 0.0f, 1.0f);
  // The trailer brings its own stands (UFGTrailerMusic).
  const bool crowdMuted = masterVolume == 0.0f || ufg::training::IsCrowdDisabled() || IsTrailer();
  const float pauseFactor = pause ? 0.22f : 1.0f;
  const float targetGain01 = (0.26f + effectiveExcitement * 0.50f) * masterVolume * pauseFactor;
  const float targetGain02 =
      clamp((effectiveExcitement - 0.14f) / 0.86f, 0.0f, 1.0f) * 0.84f * masterVolume * pauseFactor;

  if (crowdMuted) {
    crowdAmbientGain = 0.0f;
    crowdReactionGain = 0.0f;
  } else {
    const float ambientSmoothing = targetGain01 > crowdAmbientGain ? 0.18f : 0.022f;
    const float reactionSmoothing = targetGain02 > crowdReactionGain ? 0.24f : 0.030f;
    crowdAmbientGain += (targetGain01 - crowdAmbientGain) * ambientSmoothing;
    crowdReactionGain += (targetGain02 - crowdReactionGain) * reactionSmoothing;
  }

  if ((crowdMuted && crowd01->GetGain() != 0.0f) ||
      fabs(crowd01->GetGain() - crowdAmbientGain) >= crowdGainUpdateThreshold)
    crowd01->SetGain(crowdAmbientGain);
  if ((crowdMuted && crowd02->GetGain() != 0.0f) ||
      fabs(crowd02->GetGain() - crowdReactionGain) >= crowdGainUpdateThreshold)
    crowd02->SetGain(crowdReactionGain);
#ifdef __ANDROID__
  if (rainSound) {
    const float rain = ufg::rainIntensity.load();
    const float gain = IsTrailer() || rain <= .05f
                           ? 0.0f
                           : (0.04f + 0.13f * rain) * masterVolume * (pause ? 0.35f : 1.0f);
    if (fabs(rainSound->GetGain() - gain) >= 0.004f || (gain == 0.0f && rainSound->GetGain() != 0.0f))
      rainSound->SetGain(gain);
  }
#endif
}

bool Match::ClaimWetSlip() {
  if (lastWetSlip_ms != 0 && actualTime_ms < lastWetSlip_ms + 110000)
    return false;
  lastWetSlip_ms = actualTime_ms;
  if (ufg::shotstats::Enabled())
    std::printf("[wet] slip at %lu\n", actualTime_ms);
  return true;
}

void Match::ToggleStatsOverlay() {
  if (statsOverlay->IsVisible()) {
    statsOverlay->Hide();
  } else {
    statsOverlay->UpdateStats();
    statsOverlay->Show();
  }
}

void Match::GetCameraParams(float& zoom, float& height, float& fov, float& angleFactor) {
  zoom = cameraUserZoom;
  height = cameraUserHeight;
  fov = cameraUserFOV;
  angleFactor = cameraUserAngleFactor;
}

void Match::SetCameraParams(float zoom, float height, float fov, float angleFactor) {
  cameraUserZoom = zoom;
  cameraUserHeight = height;
  cameraUserFOV = fov;
  cameraUserAngleFactor = angleFactor;
}

Player* Match::GetIntroHero(unsigned long& time_ms, int& side) {
#ifdef __ANDROID__
  if (!IsMobilePreMatchPresentationActive() || trailer.active)
    return nullptr;
  const int shot = ufg::HeroShotAt(actualTime_ms, ufg::crowdDetailColumns.load() > 0,
                                   matchImportance > 0, time_ms);
  if (shot == 0)
    return nullptr;
  side = shot - 1;
  if (introHeroes[side])
    return introHeroes[side];
  Player* best = nullptr;
  float bestValue = -1.f;
  for (const auto& entry : teams[side]->GetAllPlayers()) {
    Player* p = entry.get();
    if (!p->IsActive())
      continue;
    const auto role = p->GetFormationEntry().role;
    const auto* card = ufg::FindDonorCard(p->GetPlayerData()->GetDatabaseID());
    float value = card ? float(card->rating) : p->GetAverageStat() * 100.f;
    if (role == e_PlayerRole_GK)
      value -= 6.f;  // the stars in front of the goal come first
    else if (role == e_PlayerRole_CF || role == e_PlayerRole_AM || role == e_PlayerRole_LM ||
             role == e_PlayerRole_RM)
      value += 1.5f;
    if (value > bestValue) {
      bestValue = value;
      best = p;
    }
  }
  return introHeroes[side] = best;
#else
  return nullptr;
#endif
}

void Match::SkipMobilePreMatchPresentation() {
#ifdef __ANDROID__
  if (!IsMobilePreMatchPresentationActive() || matchPhase != e_MatchPhase_PreMatch) return;
  if (trailer.active) {
    preMatchPresentationSkipped = true;
    if (referee) referee->AlterSetPiecePrepareTime(actualTime_ms + 10);
    return;
  }
  if (GetIntroOut_ms() >= 0) return;  // already going
  presentationCut_ms = std::max(1ul, actualTime_ms) + ufg::kIntroEnd_ms;
  // Retain the referee's normal prepare -> whistle -> kickoff handoff instead
  // of jumping simulation time or directly changing match state.
  if (referee)
    referee->AlterSetPiecePrepareTime(actualTime_ms + ufg::kIntroPlaces_ms,
                                      ufg::kIntroWhistle_ms - ufg::kIntroPlaces_ms);
#endif
}

ufg::IntroPlan Match::GetIntroPlan() const {
#ifdef __ANDROID__
  return ufg::PlanIntro(ufg::crowdDetailColumns.load() > 0, matchImportance > 0);
#else
  return ufg::PlanIntro(false, matchImportance > 0);
#endif
}

long Match::GetIntroOut_ms() const {
#ifdef __ANDROID__
  if (preMatchPresentationSkipped || trailer.active || ufg::training::IsTrainingActive()) return -1;
  const long out = long(actualTime_ms) - long(MobilePresentationDuration_ms() - ufg::kIntroEnd_ms);
  return out >= 0 && out < long(ufg::kIntroOut_ms) ? out : -1;
#else
  return -1;
#endif
}

int Match::GetGoalCelebrationStyle() const {
 // The scorer's own celebration, else one picked per goal (the same man varies from goal to goal).
 const unsigned seed=unsigned(GetGoalReplayTime_ms()/100)+(lastGoalScorer?unsigned(lastGoalScorer->GetID())*977u:0u);
 if(!lastGoalScorer||mobileLastOwnGoal)return ufg::GoalJoyForSeed(seed);
 const auto* card=ufg::FindDonorCard(lastGoalScorer->GetPlayerData()->GetDatabaseID());
 const int personal=card?ufg::GoalJoyForModel(card->model):-1;
 return personal>=0?personal:ufg::GoalJoyForSeed(seed);
}
#if defined(__ANDROID__) || defined(UFG_DESKTOP_MOBILE_CAMERA)
// 2027.53: direction from the referee to the lens for the shot of the card. He faces the booked
// player, so the lens looks at him from ahead and aside; of the possible places it takes the one
// where nobody stands in the way of the two, preferring the side the match camera was on.
static Vector3 PickCardShotSide(const Vector3& refPos, const Player* offender,
                                const std::vector<Player*>& others, const Vector3& matchCamera) {
  const Vector3 toOffender =
      (offender->GetPosition() - refPos).Get2D().GetNormalized(Vector3(0, -1, 0));
  const Vector3 broadcast = (matchCamera - refPos).Get2D().GetNormalized(Vector3(0, -1, 0));
  Vector3 best = broadcast;
  float bestScore = -1000.f;
  for (const float angle : {.85f, -.85f, 1.15f, -1.15f, 1.5f, -1.5f, 1.9f, -1.9f, .6f, -.6f}) {
    const Vector3 side = toOffender.GetRotated2D(angle);
    const Vector3 eye = refPos + side * 6.f;
    float score = .35f * side.GetDotProduct(broadcast) - .25f * std::fabs(std::fabs(angle) - 1.f);
    if (std::fabs(eye.coords[0]) > pitchHalfW + 3.f || std::fabs(eye.coords[1]) > pitchHalfH + 3.f)
      score -= 3.f;  // the boards
    if (std::fabs(eye.coords[0]) > pitchHalfW - .5f && std::fabs(eye.coords[1]) < 4.5f)
      score -= 3.f;  // the goal
    for (const Player* p : others) {
      if (!p || p == offender)
        continue;
      const Vector3 at = (p->GetPosition() - refPos).Get2D();
      const float along = at.GetDotProduct(side);
      if (along < -.3f || along > 7.f)
        continue;
      // Distance from the line of sight; about 1.6 m of width is needed for the two of them.
      const float aside = (at - side * along).GetLength();
      const float needed = along > 4.f ? 1.f : 1.6f;
      if (aside < needed)
        score -= 2.f * (needed - aside) + (along > 3.f ? 1.f : 0.f);
    }
    if (score > bestScore) {
      bestScore = score;
      best = side;
    }
  }
  return best;
}
#endif

void Match::UpdateIngameCamera() {
  // camera
#if defined(__ANDROID__) || defined(UFG_DESKTOP_MOBILE_CAMERA)
  // UFG_GOAL_CAMERA_BEGIN
  if(IsGoalScored()&&goalScoredTimer>=600){
    chaseInit=false;
    if(!mobileGoalScene.ready||mobileGoalScene.serial!=GetGoalReplayTime_ms()){
      std::vector<ufg::GoalActor> cast;
      for(int side=0;side<2;side++)for(const auto& entry:teams[side]->GetAllPlayers()){
        auto* p=entry.get();if(p->IsActive())cast.push_back({p->GetID(),side,p->GetFormationEntry().role==e_PlayerRole_GK,p->GetPosition()});
      }
      const int joy=GetGoalCelebrationStyle();
      mobileGoalScene=ufg::BuildGoalScene(GetGoalReplayTime_ms(),GetLastGoalTeamID(),lastGoalScorer?lastGoalScorer->GetID():-1,teams[GetLastGoalTeamID()]->GetSide(),joy,cast,pitchHalfW,pitchHalfH);
      mobileGoalScene.ready=mobileGoalScene.ready&&goalReels[joy].Loaded();
    }
    if(ufg::GoalReplayDue(goalScoredTimer,GetGoalPresentationEnd_ms(),mobileGoalSkipRequested,pause)){mobileGoalSkipRequested=false;pause=true;sig_OnExtendedReplayMoment(this);}
    return;
  }
  mobileGoalScene.ready=false;mobileGoalSkipRequested=false;
  // UFG_GOAL_CAMERA_END
  if (!IsGoalScored() || goalScoredTimer < 600) {
    int width=0,heightPixels=0,bpp=0;GetScene2D()->GetContextSize(width,heightPixels,bpp);
    const float aspect=heightPixels>0?float(width)/heightPixels:16.f/9.f;
    Vector3 position=ball->Predict(0);const Vector3 velocity=ball->GetMovement();
    Player* carrier=GetDesignatedPossessionPlayer();
    if(carrier&&carrier->HasPossession()){
      // Blend towards the carrier smoothly with distance; a hard 2.5 m switch
      // made the camera target jump whenever the ball bounced off the foot.
      const float gap=(carrier->GetPosition()-position).Get2D().GetLength();
      const float w=.2f*ufg::CameraSmoothStep(3.5f,1.5f,gap);
      position.coords[0]+=(carrier->GetPosition().coords[0]-position.coords[0])*w;
      position.coords[1]+=(carrier->GetPosition().coords[1]-position.coords[1])*w;
    }
    const float possessionBlend=(teams[0]->GetFadingTeamPossessionAmount()-1.f)*-teams[0]->GetSide()+
        (teams[1]->GetFadingTeamPossessionAmount()-1.f)*-teams[1]->GetSide();
    const auto frame=mobileBroadcastCamera.Update({position.coords[0],position.coords[1],position.coords[2]},
        {velocity.coords[0],velocity.coords[1],velocity.coords[2]},std::clamp(possessionBlend,-1.f,1.f),IsInPlay(),actualTime_ms,aspect,
        ufg::DynamicWideLens(cameraUserZoom,cameraUserHeight,cameraUserFOV,cameraUserAngleFactor),pitchHalfW,pitchHalfH);
    cameraNodePosition=Vector3(frame.position.x,frame.position.y,frame.position.z);
    cameraOrientation.SetAngleAxis((90.f-frame.pitch)*pi/180.f,Vector3(1,0,0));
    cameraNodeOrientation.SetAngleAxis(frame.yaw*pi/180.f,Vector3(0,0,1));
    cameraFOV=frame.fov;cameraNearCap=.7f;cameraFarCap=220.f;
    if(careerChase&&careerFocus&&careerFocus->IsActive())CareerChaseCamera();
    else{chaseInit=false;ufg::TouchInputYaw()=0.f;}
  // UFG_MATCH_INTRO_BEGIN: cinematic stadium descent and corner lineup dolly.
#ifdef __ANDROID__
  ufg::mobileCloseUps.store(IsMobilePreMatchPresentationActive() || careerChase || trailer.active);
  ufg::mobileKeyLight.store(trailer.active ? 1.f : 0.f);
#endif
#ifdef __ANDROID__
  if (!crowdIntroFans.empty() && !IsMobilePreMatchPresentationActive()) {
    for (auto& fan : crowdIntroFans)
      fan->SetPosition(Vector3(0, 0, -200));  // out of every view; no scene-graph edits
    ufg::flagBearersShown.store(false);
    crowdIntroFans.clear();
    ufg::crowdDetailColumns.store(crowdDetailBaseColumns);
  }
#endif
  if (!pause && IsMobilePreMatchPresentationActive()) {
    #ifdef __ANDROID__
    const bool introFans=ufg::crowdDetailColumns.load()>0;
#else
    const bool introFans=false;
#endif
    auto intro=ufg::SampleMatchIntro(actualTime_ms,introFans,matchImportance>0);
    unsigned long heroTime=0;int heroSide=0;
    if(Player* hero=GetIntroHero(heroTime,heroSide))
      intro=ufg::SampleHeroShot(ufg::HeroSpot(heroSide+1),Vector3(0,-1,0),heroSide+1,heroTime,hero->GetPlayerData()->GetHeight());
    const Vector3 delta=intro.focus-intro.eye;
    const float horizontal=std::hypot(delta.coords[0],delta.coords[1]);
    cameraOrientation.SetAngleAxis(std::atan2(horizontal,intro.eye.coords[2]-intro.focus.coords[2]),Vector3(1,0,0));
    cameraNodeOrientation.SetAngleAxis(delta.GetAngle2D()+1.5f*pi,Vector3(0,0,1));
    cameraNodePosition=intro.eye;cameraFOV=intro.fov;cameraNearCap=.5f;cameraFarCap=260;
  }
  // UFG_MATCH_INTRO_END
  if (SentOffCamera())
    return;
    // 2026.21.5 TV close-up of the referee for cards: the camera eases in (0.45 s) to a
    // touchline-side shot at chest height, follows him while he runs to the player and shows
    // the card, then eases back to the broadcast lens. Replaces the old FollowCamera nudge,
    // which the mobile broadcast camera overwrote, so cards were seen from 40 m away.
    if (officials && officials->GetReferee()) {
      const unsigned long now = GetActualTime_ms();
      const float dt = refereeShotPrevious_ms && now > refereeShotPrevious_ms
                           ? std::min(0.1f, (now - refereeShotPrevious_ms) * 0.001f)
                           : 0.f;
      refereeShotPrevious_ms = now;
      const Vector3 refPos = officials->GetReferee()->GetPosition();
      // 2027.53: the lens leads him while he runs (it used to trail 1.5 m behind, so he left the
      // frame), and stands still with him when he stops.
      const Vector3 refAhead = refPos + officials->GetReferee()->GetMovement().Get2D() * .22f;
      if (refereeShot <= 0.f)
        refereeShotFocus = refAhead;
      refereeShot = clamp(refereeShot + (refereeCardShot ? dt / .45f : -dt / .60f), 0.f, 1.f);
      if (refereeShot > 0.f) {
        refereeShotFocus += (refAhead - refereeShotFocus) * std::min(1.f, dt / .22f);
        const float k = refereeShot * refereeShot * (3.f - 2.f * refereeShot);
        const Player* offender = referee ? referee->GetCardOffender() : nullptr;
        const bool arrived = refereeCardShot && offender && referee->GetCardSequence().Arrived();
        // Two shots: a medium one that travels with him to the player, then - as he stops - a cut to
        // the card itself, from a side where nobody stands in front of the lens.
        if (refereeShotStart_ms == 0 || (arrived && !refereeShotArrived)) {
          refereeShotStart_ms = now;
          refereeShotArrived = arrived;
          if (arrived) {
            std::vector<Player*> others;
            GetActiveTeamPlayers(0, others);
            GetActiveTeamPlayers(1, others);
            refereeShotSide = PickCardShotSide(refPos, offender, others, cameraNodePosition);
          } else {
            const Vector3 side = (cameraNodePosition - refereeShotFocus).Get2D();
            refereeShotSide = side.GetNormalized(Vector3(0, -1, 0)).GetRotated2D(.35f);
          }
        }
        const float held = std::min(1.f, (now - refereeShotStart_ms) * .001f / 5.f);
        // Boots, face and the raised card (2.4 m) are all in the picture; it pushes in slowly.
        Vector3 focus = refereeShotFocus + Vector3(0, 0, refereeShotArrived ? 1.30f : 1.15f);
        if (refereeShotArrived && offender)
          focus += (offender->GetPosition() - refPos).Get2D().GetNormalizedMax(2.5f) * .35f;
        const Vector3 toCamera = refereeShotSide.GetRotated2D((refereeShotArrived ? .10f : -.20f) * held);
        const Vector3 eye = refereeShotFocus +
                            toCamera * (refereeShotArrived ? 6.0f - 1.2f * held : 8.5f - 1.5f * held) +
                            Vector3(0, 0, refereeShotArrived ? 1.45f : 2.5f);
        const Vector3 delta = focus - eye;
        Quaternion closeTilt, closeYaw;
        closeTilt.SetAngleAxis(std::atan2(delta.Get2D().GetLength(), eye.coords[2] - focus.coords[2]),
                               Vector3(1, 0, 0));
        closeYaw.SetAngleAxis(delta.GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
        cameraNodePosition = cameraNodePosition * (1.f - k) + eye * k;
        cameraOrientation = cameraOrientation.GetSlerped(k, closeTilt);
        cameraNodeOrientation = cameraNodeOrientation.GetSlerped(k, closeYaw);
        cameraFOV = cameraFOV * (1.f - k) + 34.f * k;
        cameraNearCap = .3f;
      } else {
        refereeShotStart_ms = 0;
        refereeShotArrived = false;
      }
    }
    return; // No unused desktop camera-history work on the mobile path.
  }
#endif

  float fov;
  float zoom;
  float height;

  fov = 0.5f + cameraUserFOV * 0.5f;
  zoom = cameraUserZoom;
  height = cameraUserHeight * 1.5f;

  // Mobile broadcast framing: hold the ball closer to central field-of-view,
  // while keeping the existing prediction, possession and replays intact.
  float playerBias = 0.48f;
#ifdef __ANDROID__
  // Follow the ball continuously: the designated receiver can jump many
  // metres on a pass. Framing, FOV, height and distance remain unchanged.
  playerBias = 0.0f;
#endif
  Vector3 ballPos = ball->Predict(0) * (1.0f - playerBias) +
                    GetDesignatedPossessionPlayer()->GetPosition() * playerBias;
  // look in possession player's direction
#ifndef __ANDROID__
  ballPos += GetDesignatedPossessionPlayer()->GetDirectionVec() * 1.0f;
#endif
  // look in possession team's attacking direction
  ballPos += Vector3(((teams[0]->GetFadingTeamPossessionAmount() - 1.0f) * -teams[0]->GetSide() +
                      (teams[1]->GetFadingTeamPossessionAmount() - 1.0f) * -teams[1]->GetSide()) *
                         4.0f,
                     0, 0);

  ballPos.coords[2] *= 0.1f;
#ifdef __ANDROID__
  // Bound BEFORE history insertion; an out-of-play ball cannot drag the
  // broadcast camera into the crowd. Opening stadium shots stay unchanged.
  ballPos.coords[0]=clamp(ballPos.coords[0],-pitchHalfW,pitchHalfW);
  ballPos.coords[1]=clamp(ballPos.coords[1],-pitchHalfH,pitchHalfH);
  ballPos.coords[2]=clamp(ballPos.coords[2],0.f,.35f);
#endif

  float maxW = pitchHalfW * 0.84f * (1.0 / (zoom + 0.01f));  // * (height * 0.75f + 0.25f);
  float maxH = pitchHalfH * 0.60f * (1.0 / (zoom + 0.01f)) * (height * 0.75f + 0.25f);  // 0.52f
  if (fabs(ballPos.coords[0]) > maxW)
    ballPos.coords[0] = maxW * signSide(ballPos.coords[0]);
  if (fabs(ballPos.coords[1]) > maxH)
    ballPos.coords[1] = maxH * signSide(ballPos.coords[1]);

  // Broadcast camera: eliminate artificial shake, which is especially jarring
  // on a small display. Short weighted history follows passing lanes responsively.
  camPos.push_back(ballPos);
  if (camPos.size() > camPosSize)
    camPos.pop_front();

  Vector3 average;
  float totalWeight = 0.0f;
  float weight = 1.0f;
  // Newest frames carry more weight, with predictable CPU work (no per-frame
  // trigonometry/pow); player and ball remain visible through fast transitions.
  for (auto it = camPos.rbegin(); it != camPos.rend(); ++it) {
    average += *it * weight;
    totalWeight += weight;
#ifdef __ANDROID__
    weight *= 0.95f; // ~100ms mean history, avoiding abrupt pass handovers.
#else
    weight *= 0.89f;
#endif
  }
  if (totalWeight > 0.0f) average /= totalWeight;

  radian angleFac =
      1.0f - cameraUserAngleFactor * 0.4f;  // 0.0 == 90 degrees max, 1.0 == sideline view

  // normal cam

  int camMethod = 1;  // 1 == wide, 2 == birds-eye, 3 == tele

  if (!IsGoalScored() || (IsGoalScored() && goalScoredTimer < 1000)) {
    if (camMethod == 1) {
      // wide cam

      zoom = (0.6f + zoom * 1.0f) * (1.0f / fov);
      height = 4.0f + height * 10;

      float distRot = average.coords[1] / 800.0f;

      cameraOrientation.SetAngleAxis(distRot + (0.42f - height * 0.01f) * pi, Vector3(1, 0, 0));
      cameraNodeOrientation.SetAngleAxis(
          (-average.coords[0] / pitchHalfW) * (1.0f - angleFac) * 0.25f * pi * 1.24f,
          Vector3(0, 0, 1));
      cameraNodePosition =
          average *
              Vector3(1.0f * (1.0f - cameraUserAngleFactor * 0.2f) * (1.0f - cameraUserZoom * 0.3f),
                      0.9f - cameraUserZoom * 0.3f, 0.2f) +
          Vector3(0, -41.4f - (cameraUserFOV * 3.7f) + pow(height, 1.2f) * 0.46f, 10.0f + height) *
              zoom;
      cameraFOV = (fov * 28.0f) - (cameraNodePosition.coords[1] / 30.0f);
      cameraNearCap = cameraNodePosition.coords[2];
      cameraFarCap = 200;


    } else if (camMethod == 2) {
      // birds-eye cam

      cameraOrientation = QUATERNION_IDENTITY;
      cameraNodeOrientation = QUATERNION_IDENTITY;
      cameraNodePosition = average * Vector3(1, 1, 0) + Vector3(0, 0, 50 + zoom * 20.0);
      cameraFOV = 28;
      cameraNearCap = 40 + height - 5;
      cameraFarCap = 250;  // 65 + height * 1.2; doesn't work wtf?

    } else if (camMethod == 3) {
      // tele cam

      zoom = (0.6f + zoom * 1.0f) * (1.0f / fov);

      cameraOrientation.SetAngleAxis(0.3f * pi * height + 0.4f * pi * (1.0 - height),
                                     Vector3(1, 0, 0));
      cameraNodeOrientation = QUATERNION_IDENTITY;
      Vector3 offset =
          Vector3(0, -175.0f, 125.0f) * height + Vector3(0, -230.0f, 65.0f) * (1.0 - height);
      cameraNodePosition = average * Vector3(0.9f, 0.7f, 0.2f) + offset * zoom * 0.4f;
      cameraFOV = 15.0f;
      cameraNearCap = 50 + zoom * 10.0f;
      cameraFarCap = 300;
    }

  } else {
    // scorer cam

    Vector3 targetPos = ball->Predict(0).Get2D();
    if (lastGoalScorer) {
      targetPos = lastGoalScorer->GetPosition();
    }

    radian rot = (float)goalScoredTimer * 0.0005f;
    cameraOrientation.SetAngleAxis(0.45f * pi, Vector3(1, 0, 0));
    cameraNodeOrientation.SetAngleAxis(rot, Vector3(0, 0, 1));
    cameraNodePosition = targetPos + Vector3(0, -1, 0).GetRotated2D(rot) * 15.0f + Vector3(0, 0, 3);
    cameraFOV = 35.0f;

    cameraNearCap = 1;
    cameraFarCap = 220;

    if (goalScoredTimer == 6000) {
      pause = true;
      sig_OnExtendedReplayMoment(this);
    }
  }
#ifdef __ANDROID__
  {
    float sx = 0.0f, sy = 0.0f, sz = 0.0f;
    ufg::cameraimpact::Sample(actualTime_ms, sx, sy, sz);
    cameraNodePosition.coords[0] += sx;
    cameraNodePosition.coords[1] += sy;
    cameraNodePosition.coords[2] += sz;
  }
#endif
}

// THE SPICE

void Match::Get() {}

void Match::Process() {
  // UFG_ROOM_PROCESS_BEGIN: the guest displays the host; it never simulates a second match.
#ifdef __ANDROID__
  if(ufg::room::Active()){
    if(ufg::room::Guest()){
      actualTime_ms=ufg::room::guestActual.load();matchTime_ms=ufg::room::guestClock.load();
      matchData->SetGoalCount(0,ufg::room::guestHome.load());matchData->SetGoalCount(1,ufg::room::guestAway.load());
      iterations.Lock();iterations.data++;iterations.Unlock();return;
    }
    if(!ufg::room::connected||!ufg::room::peerReady||ufg::room::lost)return;
  }
#endif
  // UFG_ROOM_PROCESS_END
  if (const int call = ufg::CoachInstruction().exchange(-1); call >= 0)
    ApplyCoachInstruction(call);
  if (ufg::Orders().pending.load(std::memory_order_relaxed))
    TakeCoachOrders();
  ufg::metrics::Scope simulationMetric(ufg::metrics::Simulation);
  // The film does not need the match: once it has begun it only waits, and all the power of the
  // phone goes into the picture.
  if (trailer.active && iterations.GetData() > 12) {
    actualTime_ms += 10;
    iterations.Lock();
    iterations.data++;
    iterations.Unlock();
    return;
  }
  unsigned long time_ms =
      EnvironmentManager::GetInstance().GetGameTime_ms() - gameSequenceInfo.startTime_ms;
  timeSincePreviousProcess_ms = time_ms - GetPreviousProcessTime_ms();
  previousProcessTime_ms = time_ms;

  if (UserEventManager::GetInstance().GetKeyboardState(SDLK_F1)) {
    SetRandomSunParams();
    UserEventManager::GetInstance().SetKeyboardState(SDLK_F1, false);
  }

  if (gameOver) {
    // todonow: just once ^
    sig_OnGameOver(this);
  }

  if (!pause) {
    if (IsInPlay()) {
      CheckBallCollisions();  // todo: should not read geoms during process
    }

    // HIJ IS EEN HONDELUUUL

    referee->Process();

    // ball

    previousBallPos = ball->Predict(0);
    ball->Process();

    // create mental images for the AI to use

    auto mentalImage = std::make_shared<MentalImage>(this);
    mentalImage->TakeSnapshot();
    mentalImages.insert(mentalImages.begin(), mentalImage);
    if (mentalImages.size() > 30) {
      mentalImages.pop_back();
    }

    // obvious

    teams[0]->UpdateSwitch();
    teams[1]->UpdateSwitch();
    teams[0]->Process();
    teams[1]->Process();
    officials->Process();

    teams[0]->UpdatePossessionStats();
    teams[1]->UpdatePossessionStats();
    CalculateBestPossessionTeamID();

    if (GetBallRetainer() == 0) {
      signed int bestTeamID = GetBestPossessionTeamID();
      if (bestTeamID != -1) {
        Player* candidate = teams[GetBestPossessionTeamID()]->GetDesignatedTeamPossessionPlayer();
        if (candidate != GetDesignatedPossessionPlayer()) {
          unsigned int designatedTime =
              GetDesignatedPossessionPlayer()->GetTimeNeededToGetToBall_ms();
          unsigned int candidateTime = candidate->GetTimeNeededToGetToBall_ms();
          float timeRating = (float)(candidateTime + 10) / (float)(designatedTime + 10);
          if (timeRating < 0.85f)
            designatedPossessionPlayer = candidate;
        }
      } else {
        // just stick with current team
        designatedPossessionPlayer = teams[GetDesignatedPossessionPlayer()->GetTeamID()]
                                         ->GetDesignatedTeamPossessionPlayer();
      }
    } else {
      designatedPossessionPlayer = GetBallRetainer();
    }

    // if (GetDebugMode() == e_DebugMode_Tactical)
    // GetLargeDebugCircle()->SetPosition(designatedPossessionPlayer->GetPosition());

    CheckHumanoidCollisions();  // todo: should not read geoms during process
    // UFG_MATCH_STATS: bunching - teammate pairs within 3 m of each other, both more than
    // 10 m from the ball (where nothing calls them together), sampled twice a second.
    if (ufg::shotstats::Enabled() && IsInPlay() && !IsInSetPiece() && GetActualTime_ms() % 100 == 0)
      SampleAttack(this);
    if (ufg::shotstats::Enabled() && IsInPlay())
      ufg::motionstats::seconds += .01;
    if (ufg::shotstats::Enabled() && GetActualTime_ms() % 30000 == 0) {
      PrintAttack(this);
      ufg::motionstats::Print(ufg::motionstats::seconds);
    }
    if (std::getenv("UFG_MATCH_STATS") && IsInPlay() && !IsInSetPiece() &&
        GetActualTime_ms() % 500 == 0) {
      const Vector3 ball = GetBall()->Predict(0).Get2D();
      for (int t = 0; t < 2; t++) {
        std::vector<Player*> mates;
        GetTeam(t)->GetActivePlayers(mates);
        for (size_t a = 0; a < mates.size(); a++)
          for (size_t b = a + 1; b < mates.size(); b++) {
            const Vector3 pa = mates[a]->GetPosition().Get2D(), pb = mates[b]->GetPosition().Get2D();
            if ((pa - ball).GetLength() > 10.f && (pb - ball).GetLength() > 10.f &&
                (pa - pb).GetLength() < 3.f)
              ufg::shotstats::bunched++;
          }
      }
      ufg::shotstats::bunchSamples++;
    }

    // time

#ifdef __ANDROID__
    if(matchPhase!=e_MatchPhase_PreMatch&&matchPhase!=e_MatchPhase_Penalties&&!IsMobilePreMatchPresentationActive()){
      periodClock.Tick(MatchDurationGameTimeFromRealMilliseconds(10.0,matchDurationMinutes,matchTimeScale),IsInPlay()&&!IsInSetPiece(),!IsInPlay()||IsInSetPiece());
      matchTime_ms=periodClock.Time();matchTimeExact_ms=double(matchTime_ms);
    }
#else
    if (IsInPlay() && !IsInSetPiece()) {
      matchTimeExact_ms +=
          MatchDurationGameTimeFromRealMilliseconds(10.0, matchDurationMinutes, matchTimeScale);
      matchTime_ms = static_cast<unsigned long>(matchTimeExact_ms);
#ifdef __ANDROID__
      if (ufg::training::IsTrainingActive() && ufg::training::GetMode() != ufg::training::Mode::Match) {
        matchTime_ms = 0;
        matchTimeExact_ms = 0.0;
      }
#endif
    }
#endif
    actualTime_ms += 10;
    if (IsGoalScored())
      goalScoredTimer += 10;
    else
      goalScoredTimer = 0;

    if (IsInPlay() && !IsInSetPiece()) {
      const int side=matchData->LastStatisticsTouchTeam();
      if(side>=0)matchData->AddPossessionTime_10ms(side);
    } else matchData->CancelPendingPass();

    // Read native gravity/spin/drag-aware prediction, not a straight kick ray.
    // Statistical classification only; never changes the ball or animation.
    if(matchData->PendingShotTeam()>=0){
      const int shotTeam=matchData->PendingShotTeam();const float goalX=-teams[shotTeam]->GetSide()*pitchHalfW;
      bool onTarget=false;Vector3 previous=ball->Predict(0);
      for(int ms=10;ms<ballPredictionSize_ms;ms+=10){
        const Vector3 next=ball->Predict(ms);const float dx=next.coords[0]-previous.coords[0];
        if(fabs(dx)>.00001f&&(previous.coords[0]-goalX)*(next.coords[0]-goalX)<=0){
          const float t=(goalX-previous.coords[0])/dx;const Vector3 at=previous*(1-t)+next*t;
          onTarget=fabs(at.coords[1])<goalHalfWidth&&at.coords[2]>=0&&at.coords[2]<goalHeight;break;
        }previous=next;
      }matchData->FinalizeShotProjection(onTarget);
    }

#if defined(__ANDROID__) && !defined(__aarch64__)
    // 2027.54, PC preview only: UFG_GOAL_TEST=<seconds of play> puts the ball over the line for the
    // team that kicked it last, so celebrations can be looked at without waiting for a goal
    // (UFG_GOAL_TEAM=0|1: only when that team did).
    static const char* goalTest = std::getenv("UFG_GOAL_TEST");
    static const char* goalTeam = std::getenv("UFG_GOAL_TEAM");
    static long goalTestPlayed_ms = 0;
    if (goalTest && IsInPlay() && !IsInSetPiece() &&
        (goalTestPlayed_ms += 10) > std::atof(goalTest) * 1000) {
      const int kicker = GetLastTouchTeamID(e_TouchType_Intentional_Kicked);
      if (kicker >= 0 && kicker == GetLastTouchTeamID() &&  // not an own goal
          (!goalTeam || std::atoi(goalTeam) == kicker)) {
        const float side = -teams[kicker]->GetSide();
        ball->SetPosition(Vector3((pitchHalfW - .4f) * side, 2.6f, .6f));
        ball->SetMomentum(Vector3(18.f * side, .3f, 1.f));
        goalTest = nullptr;
        SDL_Log("[goal-test] ball over the line at %lu ms", actualTime_ms);
      }
    }
#endif

    // check for goals

    bool t1goal = CheckForGoal(teams[0]->GetSide());
    bool t2goal = CheckForGoal(teams[1]->GetSide());
    if (t1goal)
      ballIsInGoal = true;
    if (t2goal)
      ballIsInGoal = true;
    // 2027.60: straight from a throw-in or an indirect free kick, or from a restart into the own
    // goal, it does not count: the ball has gone out over the goal line (Referee::Process).
    if ((t1goal || t2goal) && IsInPlay() && !ufg::training::IsDrill() &&
        referee->JudgeGoal(t1goal ? 0 : 1) != ufg::laws::GoalCall::Goal) {
      t1goal = t2goal = false;
      SpamMessage(Localization::GetInstance().Translate("ingame_no_goal"), 3000);
    }
    // 2027.47: a goal in a training drill is counted by the drill director (referee.cpp) - no
    // score, celebration, replay or kick-off.
    if (IsInPlay() && !ufg::training::IsDrill()) {
      if (t1goal) {
        matchData->SetGoalCount(teams[1]->GetID(), matchData->GetGoalCount(1) + 1);
        scoreboard->SetGoalCount(1, matchData->GetGoalCount(1));
        goalScored = true;
        lastGoalTeamID = teams[1]->GetID();
        teams[1]->GetController()->UpdateTactics();
      }
      if (t2goal) {
        matchData->SetGoalCount(teams[0]->GetID(), matchData->GetGoalCount(0) + 1);
        scoreboard->SetGoalCount(0, matchData->GetGoalCount(0));
        goalScored = true;
        lastGoalTeamID = teams[0]->GetID();
        teams[0]->GetController()->UpdateTactics();
      }
      if (t1goal || t2goal) {
        AddExcitementBoost(1.0f, 5000);
#ifdef __ANDROID__
        ufg::cameraimpact::Trigger(actualTime_ms, 0.85f, 360);
#endif
        // 2027.26 diagnostics (UFG_KEEPER_DEBUG=1): what the beaten keeper was doing.
        if (std::getenv("UFG_KEEPER_DEBUG")) {
          Player* keeper = teams[t1goal ? 0 : 1]->GetGoalie();
          Player* scorer = teams[t1goal ? 1 : 0]->GetLastTouchPlayer();
          if (keeper)
            std::printf("[keeper] goal t=%lu conceded by team %d: keeper function %d, ball %.1f m "
                        "from him, shot %ld ms ago\n",
                        actualTime_ms, keeper->GetTeamID(), (int)keeper->GetCurrentFunctionType(),
                        (GetBall()->Predict(0) - keeper->GetPosition()).GetLength(),
                        scorer ? long(actualTime_ms) - long(scorer->GetLastTouchTime_ms()) : -1L);
        }

        const std::vector<IHIDevice*>& controllers = GetControllers();
        for (auto* controller : controllers) {
          if (controller->GetDeviceType() == e_HIDeviceType_Gamepad) {
            controller->SetRumble(0.8f, 0.8f, 1000);
          }
        }

        // find out who scored
        bool ownGoal = true;
        if (GetLastTouchTeamID(e_TouchType_Intentional_Kicked) == GetLastGoalTeamID() ||
            GetLastTouchTeamID(e_TouchType_Intentional_Nonkicked) == GetLastGoalTeamID())
          ownGoal = false;

        mobileLastOwnGoal=ownGoal;
        if (!ownGoal) {
          lastGoalScorer = teams[GetLastGoalTeamID()]->GetLastTouchPlayer();
#if defined(__ANDROID__) && !defined(__aarch64__)
          // PC preview: UFG_GOAL_SCORER=<donor model> lets that player celebrate (personal clips).
          if (const char* wanted = std::getenv("UFG_GOAL_SCORER"))
            for (const auto& entry : teams[GetLastGoalTeamID()]->GetAllPlayers()) {
              const auto* card = ufg::FindDonorCard(entry->GetPlayerData()->GetDatabaseID());
              if (entry->IsActive() && card && card->model == wanted)
                lastGoalScorer = entry.get();
            }
#endif
          if(lastGoalScorer)++mobileScorerGoals[lastGoalScorer->GetID()];
          if(lastGoalScorer){
            const auto& c=matchData->GetCounters();const int t=GetLastGoalTeamID();
            if(c.assistTo[t]==lastGoalScorer->GetID()&&c.assistFrom[t]>=0&&c.assistFrom[t]!=lastGoalScorer->GetID())
              ++mobileAssists[c.assistFrom[t]];
          }
          std::string goalWord = Localization::GetInstance().Translate("ingame_goal");
          if (lastGoalScorer) {
            SpamMessage(goalWord + "! " + matchData->GetTeamData(GetLastGoalTeamID())->GetName() +
                            " (" + lastGoalScorer->GetPlayerData()->GetLastName() + ")",
                        4000);
          } else {
            SpamMessage(goalWord + "!", 4000);
          }
        } else {  // own goal
          lastGoalScorer = teams[abs(GetLastGoalTeamID() - 1)]->GetLastTouchPlayer();
          std::string ownGoalWord = Localization::GetInstance().Translate("ingame_owngoal");
          if (lastGoalScorer) {
            SpamMessage(ownGoalWord + "! " + lastGoalScorer->GetPlayerData()->GetLastName(), 4000);
          } else {
            SpamMessage(ownGoalWord + "!", 4000);
          }
        }
      }
    }

    // average possession side

    if (IsInPlay()) {
      if (GetBestPossessionTeamID() >= 0) {
        float sideValue = 0;
        sideValue += (GetTeam(0)->GetFadingTeamPossessionAmount() - 0.5f) * GetTeam(0)->GetSide();
        sideValue += (GetTeam(1)->GetFadingTeamPossessionAmount() - 0.5f) * GetTeam(1)->GetSide();
        possessionSideHistory->Insert(sideValue);
      }
    }

    bool refereeWanted = false;
    // 2027.53: film him for as long as the card sequence runs. (The restart time used to be pulled
    // to one second away here as soon as the clip began, which broke the clip off.)
    if (GetReferee() && officials && officials->GetReferee() &&
        GetReferee()->GetCardSequence().Active() &&
        GetReferee()->GetCardSequence().phase != ufg::CardPhase::Leaving &&
        GetReferee()->GetBuffer().stopTime + 1000 < GetActualTime_ms())
      refereeWanted = true;
#if defined(__ANDROID__) || defined(UFG_DESKTOP_MOBILE_CAMERA)
    refereeCardShot = refereeWanted;
#else
    (void)refereeWanted;
#endif

  }  // end if !pause

  UpdateCrowdAudio();

#ifdef __ANDROID__
  ufg::crowdTimeSeconds.store(actualTime_ms * 0.001f);
  if (rainPeak > 0.f) {
    // 2027.60: showers come and go; the kits are wet through after some minute and a half.
    const float rain = ufg::wet::Fall(rainPeak, actualTime_ms * 0.001f);
    ufg::rainIntensity.store(rain);
    ufg::kitSoak.store(std::min(1.f, .45f + actualTime_ms * 0.001f / 160.f));
    ball->SetRain(rain);
  }
  ufg::crowdCelebration.store(IsGoalScored() || IsMobilePreMatchPresentationActive());
  {
    // Crowd excitement: rises quickly when play nears a goal, settles slowly.
    float target = 0.f;
    if (IsGoalScored()) {
      target = 1.f;
      ufg::crowdJoySide.store(GetLastGoalTeamID() == 0 ? -1.f : 1.f);
    } else if (IsMobilePreMatchPresentationActive()) {
      // 2027.19: before kick-off the stands rise and applaud (standing clip, small sway), no
      // jumping: .70 sits above most rows' stand-up point and below the .85 "jump" level.
      target = .70f;
    } else if (IsInPlay()) {
      const Vector3 b = ball->Predict(0);
      const float toGoal = std::hypot(pitchHalfW - std::fabs(b.coords[0]), b.coords[1]);
      const float t = std::clamp((30.f - toGoal) / 22.f, 0.f, 1.f);
      target = .8f * t * t * (3.f - 2.f * t);
    }
    {
      // Ball inside a goal (behind the line, between the posts, under the bar):
      // drive the net billow. A new entry restarts the ripple.
      static bool wasInNet = false;
      const Vector3 b = ball->Predict(0);
      const bool inNet = std::fabs(b.coords[0]) > pitchHalfW && std::fabs(b.coords[1]) < 3.9f &&
                         b.coords[2] < 2.6f && std::fabs(b.coords[0]) < pitchHalfW + 3.f;
      if (inNet) {
        if (!wasInNet) {
          ufg::netImpactStrength.store(
              std::clamp(ball->GetMovement().GetLength() / 28.f, .25f, 1.f));
          ufg::netImpactStart.store(actualTime_ms * 0.001f);
          ufg::ShakeGoalFrame(b.coords[0],
                              std::clamp((ball->GetMovement().GetLength() - 9.f) / 20.f, 0.f, .8f),
                              actualTime_ms * 0.001f);
        }
        ufg::netImpactX.store(b.coords[0]);
        ufg::netImpactY.store(b.coords[1]);
        ufg::netImpactZ.store(b.coords[2]);
      }
      wasInNet = inNet;
    }
    static float excitement = 0.f;
    // Per 10 ms tick. The last step up is slower: one jumps after the other, not all at once.
    const float step = target < excitement ? .0035f : excitement < .795f ? .015f : .003f;
    excitement += std::clamp(target - excitement, -step, step);
    ufg::crowdExcitement.store(excitement);
  }
#endif

  UpdateSentOff();
  if (autoUpdateIngameCamera)
    UpdateIngameCamera();

#ifdef __ANDROID__
  if(mobileBreakCamera.load()){
    const float t=EnvironmentManager::GetInstance().GetTime_ms()*.000075f;
    const Vector3 position(18.f*sin(t),-44.f+3.f*sin(t*.6f),19.f+sin(t*.4f));
    const Vector3 target(9.f*sin(t*.7f),0,0.7f),delta=target-position;
    const float horizontal=sqrt(delta.coords[0]*delta.coords[0]+delta.coords[1]*delta.coords[1]);
    cameraNodePosition=position;cameraOrientation.SetAngleAxis(atan2(horizontal,position.coords[2]-target.coords[2]),Vector3(1,0,0));
    cameraNodeOrientation.SetAngleAxis(delta.GetAngle2D()+1.5f*pi,Vector3(0,0,1));cameraFOV=34;cameraNearCap=1;cameraFarCap=220;
    ufg::crowdTimeSeconds.store(EnvironmentManager::GetInstance().GetTime_ms()*.001f);
  }
  {
    // 2027.33 corner camera (as in the big console games): while the human side aims a corner
    // the camera stands ~7 m behind the flag, above the boards, and looks over the ball into
    // the box, eased in over half a second and back to the broadcast view in a quarter once the
    // ball is struck. "Смена вида" (cornerViewWide) keeps the broadcast view.
    static float cornerBlend=0.f;
    const bool cornerAim=!mobileBreakCamera.load()&&IsInSetPiece()&&ufg::setPieceAimKind.load()==1&&
                         ufg::SetPieceAimLive()&&!ufg::cornerViewWide.load();
    cornerBlend=std::clamp(cornerBlend+(cornerAim?.02f:-.04f),0.f,1.f);
    if(cornerBlend>0.f){
      const Vector3 ballAt(ufg::passLineFromX.load(),ufg::passLineFromY.load(),0.f);
      const Vector3 aim(ufg::passLineToX.load(),ufg::passLineToY.load(),0.f);
      const float toward=ballAt.coords[0]>0.f?1.f:-1.f;
      // Look between the penalty spot and the aim, so the view follows the aim calmly; the
      // eye is behind the taker and a little towards the halfway line, so the ball sits low
      // in the frame and the lofted guide is seen curving into the box, not edge-on.
      const Vector3 box=Vector3(toward*(pitchHalfW-11.f),0.f,0.f)*.6f+aim*.4f;
      Vector3 back=(ballAt-box).Get2D();
      back.Normalize(Vector3(toward,ballAt.coords[1]>0.f?1.f:-1.f,0.f).GetNormalized());
      Vector3 side(-back.coords[1],back.coords[0],0.f);
      if(side.coords[0]*toward>0.f)side=-side;
      Vector3 focus=ballAt+(box-ballAt)*.36f;
      focus.coords[2]=.6f;
      const Vector3 eye=ballAt+back*8.5f+side*3.f+Vector3(0,0,3.6f),delta=focus-eye;
      const float horizontal=std::sqrt(delta.coords[0]*delta.coords[0]+delta.coords[1]*delta.coords[1]);
      Quaternion tilt,yaw;
      tilt.SetAngleAxis(std::atan2(horizontal,eye.coords[2]-focus.coords[2]),Vector3(1,0,0));
      yaw.SetAngleAxis(delta.GetAngle2D()+1.5f*pi,Vector3(0,0,1));
      const float k=cornerBlend*cornerBlend*(3.f-2.f*cornerBlend);
      cameraOrientation=cameraOrientation.GetSlerped(k,tilt);
      cameraNodeOrientation=cameraNodeOrientation.GetSlerped(k,yaw);
      cameraNodePosition=cameraNodePosition*(1.f-k)+eye*k;
      cameraFOV=cameraFOV*(1.f-k)+46.f*k;
      cameraNearCap=cameraNearCap*(1.f-k)+.5f*k;
    }
  }
  {
    // Close-up behind-the-taker camera for Penalties & Free Kicks (setPieceAimKind == 2).
    static float setPieceFkBlend = 0.f;
    const bool fkAim = !mobileBreakCamera.load() && IsInSetPiece() &&
                       ufg::setPieceAimKind.load() == 2 && ufg::SetPieceAimLive() &&
                       !ufg::cornerViewWide.load();
    // 2027.47: in the training drill the view is rebuilt under a black screen - ease in faster.
    const float fkIn = ufg::training::UsesSwipeShooting() ? .08f : .03f;
    setPieceFkBlend = std::clamp(setPieceFkBlend + (fkAim ? fkIn : -.05f), 0.f, 1.f);
    if (setPieceFkBlend > 0.f) {
      const Vector3 ballAt(ufg::passLineFromX.load(), ufg::passLineFromY.load(), 0.f);
      const float goalX = ballAt.coords[0] >= 0.f ? pitchHalfW : -pitchHalfW;
      const Vector3 goalCenter(goalX, 0.f, 1.2f);
      Vector3 toGoal = (goalCenter - ballAt).Get2D();
      if (toGoal.GetLength() < 1.f)
        toGoal = Vector3(ballAt.coords[0] >= 0.f ? 1.f : -1.f, 0.f, 0.f);
      toGoal.Normalize();
      const Vector3 back = -toGoal;
      const float distToGoal = (goalCenter - ballAt).Get2D().GetLength();
      const float camBack = distToGoal < 14.f ? 8.4f : 10.6f;   // elevated eFootball broadcast angle
      const float camHeight = distToGoal < 14.f ? 3.55f : 4.25f;
      const Vector3 eye = ballAt + back * camBack + Vector3(0.f, 0.f, camHeight);
      const Vector3 focus = ballAt + toGoal * std::min(distToGoal, 18.f) + Vector3(0.f, 0.f, 1.05f);
      const Vector3 delta = focus - eye;
      const float horizontal = std::sqrt(delta.coords[0] * delta.coords[0] + delta.coords[1] * delta.coords[1]);
      Quaternion tilt, yaw;
      tilt.SetAngleAxis(std::atan2(horizontal, eye.coords[2] - focus.coords[2]), Vector3(1, 0, 0));
      yaw.SetAngleAxis(delta.GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
      const float k = setPieceFkBlend * setPieceFkBlend * (3.f - 2.f * setPieceFkBlend);
      cameraOrientation = cameraOrientation.GetSlerped(k, tilt);
      cameraNodeOrientation = cameraNodeOrientation.GetSlerped(k, yaw);
      cameraNodePosition = cameraNodePosition * (1.f - k) + eye * k;
      cameraFOV = cameraFOV * (1.f - k) + 44.f * k;
      cameraNearCap = cameraNearCap * (1.f - k) + 0.45f * k;
    }
  }
  {
    // 2027.48 free-kick / penalty drills: one camera from the moment the kick is set up to the
    // next fade. Close (default): low behind the ball, the taker and his run-up in the frame,
    // the wall and the goal ahead. High ("Смена вида"): further back and up. It stays where it
    // is while the ball flies and turns to follow it (the broadcast camera used to cut in at the
    // kick, so nobody saw who struck the ball). Choosing the spot: high above the ball, which it
    // follows - the finger pushes the ball over the pitch (referee.cpp maps the drag).
    namespace tr = ufg::training;
    static float viewBlend = 0.f;
    static Vector3 drillFocus(0, 0, 0);
    const auto phase = static_cast<tr::Phase>(tr::gPhase.load());
    const bool placing = !mobileBreakCamera.load() && tr::gHideActors.load();
    const bool drill = !mobileBreakCamera.load() && tr::UsesSwipeShooting() && !placing &&
                       phase >= tr::Phase::Ready && phase <= tr::Phase::FadeIn;
    viewBlend = std::clamp(viewBlend + (tr::gViewHigh.load() ? .05f : -.05f), 0.f, 1.f);
    if (placing || drill) {
      const float toward = GetTeam(0)->GetSide() < 0 ? 1.f : -1.f;
      const Vector3 ballNow = ball->Predict(0);
      const Vector3 spot = placing ? ballNow.Get2D()
                                   : Vector3(tr::gSpotX.load(), tr::gSpotY.load(), 0.f);
      const Vector3 goal(toward * pitchHalfW, 0.f, 0.f);
      Vector3 toGoal = (goal - spot).Get2D();
      const float distance = std::max(toGoal.GetLength(), 1.f);
      toGoal.Normalize(Vector3(toward, 0, 0));
      Vector3 eye, focus;
      float fov;
      if (placing) {
        focus = spot;
        eye = spot - toGoal * 7.f + Vector3(0, 0, 17.f);
        fov = 44.f;
        drillFocus = focus;
      } else {
        const bool penalty = tr::GetMode() == tr::Mode::Penalty;
        const float k = viewBlend * viewBlend * (3.f - 2.f * viewBlend);
        const float back = (penalty ? 7.8f : 10.4f) * (1.f - k) + 17.f * k;
        const float height = (penalty ? 2.3f : 3.1f) * (1.f - k) + 8.f * k;
        // A little to the right: the taker stands left of the ball and must not hide the goal.
        const Vector3 right(toGoal.coords[1], -toGoal.coords[0], 0.f);
        eye = spot - toGoal * back + right * ((penalty ? .9f : .6f) * (1.f - k)) +
              Vector3(0, 0, height);
        const Vector3 aimFocus = spot + toGoal * std::min(distance * .62f, 15.f) +
                                 Vector3(0, 0, penalty ? .55f : .2f);
        fov = (penalty ? 40.f : 44.f) * (1.f - k) + 44.f * k;
        if (phase == tr::Phase::Flight || phase == tr::Phase::Result) {
          // Turn with the ball (never past the goal), no faster than the eye can follow.
          Vector3 target = ballNow;
          target.coords[2] = std::min(target.coords[2], 4.f) * .6f + .4f;
          drillFocus = drillFocus + (target - drillFocus) * .07f;
        } else {
          drillFocus = aimFocus;
        }
        focus = drillFocus;
      }
      const Vector3 delta = focus - eye;
      const float horizontal =
          std::sqrt(delta.coords[0] * delta.coords[0] + delta.coords[1] * delta.coords[1]);
      cameraOrientation.SetAngleAxis(std::atan2(horizontal, eye.coords[2] - focus.coords[2]),
                                     Vector3(1, 0, 0));
      cameraNodeOrientation.SetAngleAxis(delta.GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
      cameraNodePosition = eye;
      cameraFOV = fov;
      cameraNearCap = placing ? 1.f : .3f;
      cameraFarCap = 220.f;
    }
  }
  {
    // 2027.52 offside like a TV broadcast. Before, the moment the receiver touched the ball a
    // red line was drawn across the live pitch and the camera swung to the touchline. Now: the
    // whistle, the assistant raises his flag and the camera cuts to him; then a replay of the
    // run slows down and freezes on the pass, and the lines appear on that frame (ReplayPage,
    // mobile_shadows.cpp).
    const auto call = ufg::offside::Current();
    const unsigned long nowMs = GetActualTime_ms(), callMs = call.callTime_ms;
    const bool live = !mobileBreakCamera.load() && !ufg::training::IsTrainingActive() &&
                      ufg::offside::Active(call, nowMs) && callMs && nowMs >= callMs;
    // The cut to the assistant lasts until the replay; once the replay has been shown (or
    // dropped) the pending time is cleared and play returns to the match camera.
    if (!live || ufg::offside::replayDue_ms.load() == 0)
      offsideShotStart_ms = offsideFlagUp_ms = 0;
    if (live && nowMs >= callMs + ufg::offside::kFlagCut_ms &&
        ufg::offside::replayDue_ms.load() != 0) {
      const int flag = call.flagSide;
      std::vector<PlayerBase*> officialPlayers;
      GetOfficialPlayers(officialPlayers);
      PlayerBase* assistant = nullptr;
      float outermost = pitchHalfH * .8f;
      for (auto* official : officialPlayers) {
        const Vector3 p = official->GetPosition();
        if (std::fabs(p.coords[1]) > outermost && (p.coords[1] < 0 ? -1 : 1) == flag) {
          outermost = std::fabs(p.coords[1]);
          assistant = official;
        }
      }
      // Cut to him only with the flag already up: his clip starts raised, but the drawn pose
      // follows the simulation by a frame or two, so it has to have run for a moment.
      if (!assistant || assistant->GetCurrentFunctionType() != e_FunctionType_Special)
        offsideFlagUp_ms = 0;
      else if (offsideFlagUp_ms == 0)
        offsideFlagUp_ms = nowMs;
      if (assistant &&
          (offsideShotStart_ms != 0 ||
           (offsideFlagUp_ms != 0 && nowMs >= offsideFlagUp_ms + ufg::offside::kFlagSettle_ms) ||
           nowMs >= callMs + ufg::offside::kFlagCutLatest_ms)) {
        if (offsideShotStart_ms == 0) {
          offsideShotStart_ms = nowMs + ufg::offside::kCutIn_ms;
          ufg::SoftCut(ufg::offside::kCutIn_ms, ufg::offside::kCutIn_ms);
        }
        // 2027.56: four and a half seconds of him. The camera man walks half a circle round him while
        // the flag comes down, so the arm over the pitch is seen from the side, and steps closer.
        const float shot_s = (nowMs > offsideShotStart_ms ? nowMs - offsideShotStart_ms : 0) * .001f;
        const auto shake = ufg::offside::ShakeAt(shot_s);
        const float gone = std::clamp((shot_s - .9f) / 2.4f, 0.f, 1.f), walk = gone * gone * (3.f - 2.f * gone);
        const Vector3 p = assistant->GetPosition();
        const float side = p.coords[1] < 0 ? -1.f : 1.f, toward = p.coords[0] > 0 ? -1.f : 1.f;
        const Vector3 eye(p.coords[0] + toward * (4.2f + 3.2f * walk),
                          p.coords[1] - side * (8.0f - 3.6f * walk), 1.9f - .15f * walk);
        // From the boots to the tip of the raised flag (about 2.9 m), with some air around.
        const Vector3 focus = p + Vector3(0, -side * .55f * walk, 1.55f - .05f * walk),
                      delta = focus - eye;
        const float horizontal =
            std::sqrt(delta.coords[0] * delta.coords[0] + delta.coords[1] * delta.coords[1]);
        Quaternion roll;
        roll.SetAngleAxis(shake.roll, Vector3(0, 0, 1));
        cameraOrientation.SetAngleAxis(
            std::atan2(horizontal, eye.coords[2] - focus.coords[2]) + shake.pitch, Vector3(1, 0, 0));
        cameraOrientation = (cameraOrientation * roll).GetNormalized();
        cameraNodeOrientation.SetAngleAxis(delta.GetAngle2D() + 1.5f * pi + shake.yaw,
                                           Vector3(0, 0, 1));
        cameraNodePosition = eye;
        cameraFOV = shake.fov;
        cameraNearCap = .5f;
      }
    }
    // Cut to the replay (only if the run is still in the replay buffer; else play goes on).
    const unsigned long due = ufg::offside::replayDue_ms.load();
    // The picture closes on the assistant and opens on the replay (or on the match again).
    if (due && live && nowMs + ufg::offside::kCutOut_ms == due)
      ufg::SoftCut(ufg::offside::kCutOut_ms, ufg::offside::kCutOut_ms);
    if (due && (!live || IsGoalScored() || ufg::room::Active())) {
      ufg::offside::replayDue_ms.store(0);
    } else if (due && nowMs >= due && !pause) {
      ufg::offside::replayDue_ms.store(0);
      if (ufg::offside::ReplayWindow(ufg::FirstMobileReplayFrame(), ufg::LastMobileReplayFrame(),
                                     call.passTime_ms).available) {
        ufg::offside::replayStage.store(1);
        pause = true;
        sig_OnExtendedReplayMoment(this);
      }
    }
  }
#endif
  // 2027.30 checks on the PC preview: UFG_FOCUS_REFEREE=<degrees> puts the camera 3 m from the
  // referee at hand height (with UFG_CARD_DEBUG the card stays in his hand) to see it close up;
  // UFG_FOCUS_PLAYER=<team> <index> does the same for a player (shirt numbers, the keeper).
  const char* focusPlayer=std::getenv("UFG_FOCUS_PLAYER");
  if(const char* focus=std::getenv("UFG_FOCUS_REFEREE")){
    std::vector<PlayerBase*> officialPlayers;GetOfficialPlayers(officialPlayers);
    // 2027.44: UFG_FOCUS_OFFICIAL=1|2 - an assistant referee instead (his flag).
    if(const char* official=std::getenv("UFG_FOCUS_OFFICIAL")){const int k=std::atoi(official);
      if(k>0&&k<int(officialPlayers.size()))officialPlayers={officialPlayers[k]};}
    if(focusPlayer){
      int team=0,index=0;std::sscanf(focusPlayer,"%d %d",&team,&index);
      std::vector<Player*> squad;GetActiveTeamPlayers(std::clamp(team,0,1),squad);
      officialPlayers.clear();
      if(index==-1&&!squad.empty())index=int(EnvironmentManager::GetInstance().GetTime_ms()/2500%squad.size());  // -1: each in turn
      if(index>=0&&index<int(squad.size()))officialPlayers.push_back(squad[index]);
      if(index==-2){static PlayerBase* taker=nullptr;if(GetBallRetainer())taker=GetBallRetainer();if(taker)officialPlayers.push_back(taker);}  // who last held the ball in his hands
      static int shownIndex=-2;
      if(index!=shownIndex&&index>=0&&index<int(squad.size())){shownIndex=index;auto* d=squad[index]->GetPlayerData();
        std::printf("[focus] %d: %s %s id %d\n",index,d->GetFirstName().c_str(),d->GetLastName().c_str(),d->GetDatabaseID());std::fflush(stdout);}
    }
    if(!officialPlayers.empty()){
      float around=float(std::atof(focus))*pi/180.f;
      if(focusPlayer&&!std::getenv("UFG_FOCUS_WORLD"))around+=static_cast<Player*>(officialPlayers[0])->GetDirectionVec().GetAngle2D();  // relative to his facing
      const char* focusHeight=std::getenv("UFG_FOCUS_HEIGHT");  // 2027.44: look lower (hands, flag)
      const Vector3 at=officialPlayers[0]->GetPosition()+Vector3(0,0,focusHeight?float(std::atof(focusHeight)):1.75f);
      const char* focusFar=std::getenv("UFG_FOCUS_DISTANCE");const float far=focusFar?float(std::atof(focusFar)):3.f;
      const Vector3 position=at+Vector3(std::cos(around)*far,std::sin(around)*far,.35f+far*.06f),delta=at-position;
      const float horizontal=sqrt(delta.coords[0]*delta.coords[0]+delta.coords[1]*delta.coords[1]);
      cameraNodePosition=position;cameraOrientation.SetAngleAxis(atan2(horizontal,position.coords[2]-at.coords[2]),Vector3(1,0,0));
      cameraNodeOrientation.SetAngleAxis(delta.GetAngle2D()+1.5f*pi,Vector3(0,0,1));cameraFOV=40;cameraNearCap=.3f;cameraFarCap=220;
    }
  }



#ifndef __ANDROID__
  // Android presents an opaque native Canvas broadcast slate during these
  // same two pre-kickoff seconds. Keep its normal camera in place underneath.
  if (!pause) {
    unsigned int zoomTime = 2000;
    unsigned int startTime = 0;
    if (actualTime_ms < zoomTime + startTime) {  // nice effect at the start

      Quaternion initialOrientation = QUATERNION_IDENTITY;
      initialOrientation.SetAngleAxis(0.0f * pi, Vector3(1, 0, 0));
      Quaternion zOrientation = QUATERNION_IDENTITY;
      initialOrientation = zOrientation * initialOrientation;

      Vector3 initialPosition = Vector3(0.0f, 0.0f, 60.0);

      int subTime = clamp(actualTime_ms - startTime, 0, zoomTime);
      float bias = subTime / (float)(zoomTime);
      bias *= pi;
      bias = sin(bias - 0.5f * pi) * -0.5f + 0.5f;

      cameraOrientation = cameraOrientation.GetSlerped(bias, QUATERNION_IDENTITY);
      cameraNodeOrientation = cameraNodeOrientation.GetSlerped(bias, initialOrientation);
      cameraNodePosition = cameraNodePosition * (1.0f - bias) + initialPosition * bias;
      cameraFOV = cameraFOV * (1.0f - bias) + 40 * bias;
      cameraNearCap = cameraNearCap * (1.0f - bias) + 2.0f * bias;
    }
  }  // end if !pause
#endif

  // tactics debug

  if (tacticsDebug && actualTime_ms % 1000 == 0) {
    for (unsigned int teamID = 0; teamID < 2; teamID++) {
      const TeamTactics& tactics = matchData->GetTeamData(teamID)->GetTactics();
      const map_Properties* userMods = tactics.userProperties.GetProperties();
      map_Properties::const_iterator tacIter = userMods->begin();
      int i = 0;
      while (tacIter != userMods->end()) {
        // printf("setting tactical debug item %s (%s)\n", (*tacIter).first.c_str(),
        // (*tacIter).second.c_str());
        float userValue = atof((*tacIter).second.c_str());
        float autoValue = 0.0f;  // autoTacticsModifiers.GetReal((*tacIter).first.c_str(), 0.5f);
        // float liveValue = liveTacticsModifiers.GetReal((*tacIter).first.c_str(), 0.5f);
        // printf("%s for team %i (entry %i): %f %f %f\n", (*tacIter).first.c_str(), teamID, i,
        // userValue, autoValue, liveValue);
        tacticsDebug->SetValue(i, 0, teamID, userValue);
        tacticsDebug->SetValue(i, 1, teamID, autoValue);
        // tacticsDebug->SetValue(i, 2, teamID, liveValue);
        tacIter++;
        i++;
      }
    }
  }

  // log

  if (!pause && _positionLogging) {
    std::string frame = "frame" + int_to_str(GetActualTime_ms() / 10) + ":\n";
    positionLogFile << frame.c_str();

    Vector3 pos = ball->Predict(0);
    std::string bla = "    ball: " + real_to_str(pos.coords[0]) + ", " +
                      real_to_str(pos.coords[1]) + ", " + real_to_str(pos.coords[2]) + "\n";
    positionLogFile << bla.c_str();

    std::vector<Player*> playas;
    int count = 1;
    for (int teamID = 0; teamID < 2; teamID++) {
      bla = "    team" + int_to_str(teamID + 1) + ":\n";
      positionLogFile << bla.c_str();
      GetActiveTeamPlayers(teamID, playas);
      for (unsigned int i = 0; i < playas.size(); i++) {
        Vector3 pos = playas.at(i)->GetPosition();
        bla = "        player" + int_to_str(count) + ": " + real_to_str(pos.coords[0]) + ", " +
              real_to_str(pos.coords[1]) + ", 0\n";
        positionLogFile << bla.c_str();
        count++;
      }
      playas.clear();
    }

    positionLogFile << bla.c_str();
  }

  iterations.Lock();
  iterations.data++;
  iterations.Unlock();
}

void Match::PreparePutBuffers() {
#ifdef __ANDROID__
  if(ufg::room::Guest()&&ufg::room::Active())return; // UFG_ROOM
#endif
  gameSequenceInfo = GetScheduler()->GetTaskSequenceInfo("game");
  unsigned long time_ms =
      EnvironmentManager::GetInstance().GetGameTime_ms() - gameSequenceInfo.startTime_ms;
  timeSincePreviousPreparePut_ms = time_ms - GetPreviousPreparePutTime_ms();
  previousPreparePutTime_ms = time_ms;

  // snapshot time is the time that is 'represented' by the snapshot
  unsigned long snapshotTime_ms = gameSequenceInfo.timesRan * gameSequenceInfo.sequenceTime_ms;
  // printf("%lu, %lu\n", (GetIterations() - 1) * 10, gameSequenceInfo.timesRan *
  // gameSequenceInfo.sequenceTime_ms); printf("PREP time: %lu, snapshot time: %lu, actual time:
  // %lu\n", time_ms, snapshotTime_ms, actualTime_ms);

  if (!GetPause()) {
    ball->PreparePutBuffers(snapshotTime_ms);
    teams[0]->PreparePutBuffers(snapshotTime_ms);
    teams[1]->PreparePutBuffers(snapshotTime_ms);
    officials->PreparePutBuffers(snapshotTime_ms);
  }

  buf_mobileGoalScene=mobileGoalScene;buf_mobileGoalScene.ready=mobileGoalScene.ready&&!pause;
  buf_mobileGoalTime=goalScoredTimer;
  Quaternion renderCameraOrientation=cameraOrientation,renderNodeOrientation=cameraNodeOrientation;
#ifdef __ANDROID__
  // Camera only: do not change quaternion interpolation used by animations.
  // q and -q denote the same rotation, but the temporal linear blend can
  // otherwise pass through zero when the presentation returns to broadcast.
  static const Match* owner=nullptr;static unsigned long previousTime=0;
  static int previousShot=-1;static Quaternion previousCamera,previousNode;
  const bool reset=owner!=this||actualTime_ms<previousTime;
  const int shot=sentOff.active?2000+sentOff.Shot(int(actualTime_ms-sentOff.start_ms)):IsMobilePreMatchPresentationActive()?0:(!pause&&mobileGoalScene.ready?10:4);
  if(reset||shot!=previousShot){buf_cameraOrientation.Clear();buf_cameraNodeOrientation.Clear();buf_cameraNodePosition.Clear();buf_cameraFOV.Clear();}
  if(!reset){
    float cameraDot=0,nodeDot=0;for(int k=0;k<4;k++){cameraDot+=previousCamera.elements[k]*renderCameraOrientation.elements[k];nodeDot+=previousNode.elements[k]*renderNodeOrientation.elements[k];}
    if(cameraDot<0)renderCameraOrientation=-renderCameraOrientation;if(nodeDot<0)renderNodeOrientation=-renderNodeOrientation;
  }
  owner=this;previousTime=actualTime_ms;previousShot=shot;previousCamera=renderCameraOrientation;previousNode=renderNodeOrientation;
#endif
  buf_cameraOrientation.SetValue(renderCameraOrientation, snapshotTime_ms);
  buf_cameraNodeOrientation.SetValue(renderNodeOrientation, snapshotTime_ms);

  // test fun!
  // float xfun = sin((float)EnvironmentManager::GetInstance().GetTime_ms() * 0.001f) * 60;
  // float xfun = sin((float)(EnvironmentManager::GetInstance().GetTime_ms() +
  // PredictFrameTimeToGo_ms(7)) * 0.001f) * 60; float xfun = sin(snapshotTime_ms * 0.001f) * 60.0f;
  // buf_cameraNodePosition.SetValue(cameraNodePosition + Vector3(xfun, 0, 0), snapshotTime_ms);
  buf_cameraNodePosition.SetValue(cameraNodePosition, snapshotTime_ms);

  // printf("timetogo prediction: %i ms\n", PredictFrameTimeToGo_ms(7));

  buf_cameraFOV.SetValue(cameraFOV, snapshotTime_ms);
  buf_cameraNearCap = cameraNearCap;
  buf_cameraFarCap = cameraFarCap;

#ifdef __ANDROID__
  if (!pause && ufg::training::IsTrainingActive()) {
    const auto tm = ufg::training::GetMode();
    if (tm == ufg::training::Mode::Passing || tm == ufg::training::Mode::Dribbling ||
        tm == ufg::training::Mode::Shooting || tm == ufg::training::Mode::FreePlay ||
        tm == ufg::training::Mode::Penalty) {
      std::vector<Player*> homePl, awayPl;
      GetActiveTeamPlayers(0, homePl);
      GetActiveTeamPlayers(1, awayPl);
      auto keepOut = [](Player* p, int idx) {
        if (!p) return;
        const Vector3 pos = p->GetPosition();
        if (pos.coords[1] > -45.f) {
          p->ResetPosition(Vector3(-4.f + (idx % 6) * 2.f, -64.f - (idx / 6) * 2.f, 0.f),
                           Vector3(0.f, 0.f, 0.f));
        }
      };
      if (tm == ufg::training::Mode::Passing) {
        for (size_t i = 0; i < awayPl.size(); ++i) keepOut(awayPl[i], (int)i + 12);
        int kept = 0;
        for (size_t i = 0; i < homePl.size(); ++i) {
          if (homePl[i]->GetFormationEntry().role == e_PlayerRole_GK || kept >= 6)
            keepOut(homePl[i], (int)i);
          else
            kept++;
        }
      } else if (tm == ufg::training::Mode::Dribbling) {
        for (size_t i = 0; i < awayPl.size(); ++i) keepOut(awayPl[i], (int)i + 12);
        bool kept = false;
        for (size_t i = 0; i < homePl.size(); ++i) {
          if (!kept && homePl[i]->GetFormationEntry().role != e_PlayerRole_GK) kept = true;
          else keepOut(homePl[i], (int)i);
        }
      } else if (tm == ufg::training::Mode::Shooting) {
        for (size_t i = 0; i < awayPl.size(); ++i) {
          if (awayPl[i]->GetFormationEntry().role != e_PlayerRole_GK) keepOut(awayPl[i], (int)i + 12);
        }
        bool kept = false;
        for (size_t i = 0; i < homePl.size(); ++i) {
          if (!kept && homePl[i]->GetFormationEntry().role != e_PlayerRole_GK) kept = true;
          else keepOut(homePl[i], (int)i);
        }
      } else if (tm == ufg::training::Mode::FreePlay) {
        for (size_t i = 0; i < awayPl.size(); ++i) {
          if (awayPl[i]->GetFormationEntry().role != e_PlayerRole_GK) keepOut(awayPl[i], (int)i + 12);
        }
      } else if (tm == ufg::training::Mode::Penalty) {
        // 2027.48: a penalty drill is the taker and the keeper only (the rest used to rush the
        // box for the rebound). The taker is the home player nearest the spot.
        for (size_t i = 0; i < awayPl.size(); ++i) {
          if (awayPl[i]->GetFormationEntry().role != e_PlayerRole_GK) keepOut(awayPl[i], (int)i + 12);
        }
        const Vector3 spot(ufg::training::gSpotX.load(), ufg::training::gSpotY.load(), 0.f);
        Player* taker = nullptr;
        float best = 1e9f;
        for (auto* p : homePl) {
          const float d = (p->GetPosition().Get2D() - spot).GetLength();
          if (d < best) {
            best = d;
            taker = p;
          }
        }
        for (size_t i = 0; i < homePl.size(); ++i)
          if (homePl[i] != taker) keepOut(homePl[i], (int)i);
      }
    }
  }
#endif
  buf_matchTime_ms = matchTime_ms;
  buf_actualTime_ms = actualTime_ms;
}

void Match::FetchPutBuffers() {
#ifdef __ANDROID__
  if(ufg::room::Guest()&&ufg::room::Active())return; // UFG_ROOM
#endif
  if (GetIterations() < 1)
    return;  // no processes done yet

  unsigned long time_ms =
      EnvironmentManager::GetInstance().GetGameTime_ms() - gameSequenceInfo.startTime_ms;
  timeSincePreviousPut_ms = time_ms - GetPreviousPutTime_ms();
  previousPutTime_ms = time_ms;
  unsigned long putTime_ms =
      time_ms;  // - gameSequenceInfo.startTime_ms; // test: + PredictFrameTimeToGo_ms(7) - 15;
  // printf("FETCH time: %lu - seqstarttime: %lu = put time: %lu, times ran * 10: %i\n", time_ms,
  // gameSequenceInfo.startTime_ms, putTime_ms, (int)gameSequenceInfo.timesRan *
  // gameSequenceInfo.sequenceTime_ms); printf("FETCH buf - snapshot time delta: %i\n",
  // (int)putTime_ms - (int)gameSequenceInfo.timesRan * gameSequenceInfo.sequenceTime_ms);
  fetchedbuf_timeDelta =
      (int)putTime_ms - (int)gameSequenceInfo.timesRan * gameSequenceInfo.sequenceTime_ms;

  fetchedbuf_mobileGoalScene=buf_mobileGoalScene;fetchedbuf_mobileGoalTime=buf_mobileGoalTime;
  fetchedbuf_matchTime_ms = buf_matchTime_ms;
  fetchedbuf_actualTime_ms = buf_actualTime_ms;

  fetchedbuf_cameraOrientation = buf_cameraOrientation.GetValue(putTime_ms);
  fetchedbuf_cameraNodeOrientation = buf_cameraNodeOrientation.GetValue(putTime_ms);
  fetchedbuf_cameraNodePosition = buf_cameraNodePosition.GetValue(putTime_ms);
  fetchedbuf_cameraFOV = buf_cameraFOV.GetValue(putTime_ms);
  fetchedbuf_cameraNearCap = buf_cameraNearCap;
  fetchedbuf_cameraFarCap = buf_cameraFarCap;

  if (!GetPause()) {
    ball->FetchPutBuffers(putTime_ms);
    teams[0]->FetchPutBuffers(putTime_ms);
    teams[1]->FetchPutBuffers(putTime_ms);
    officials->FetchPutBuffers(putTime_ms);
  }
}

void Match::Put() {
  if (GetIterations() < 2)
    return;  // no processes done yet (todo: this is not the correct way to measure that :p)
  if (trailer.active) {
    PutTrailer();
    return;
  }

  // fun!
  // sunNode->SetPosition(Vector3(sin(buf_actualTime_ms * 0.001) * 3000, cos(buf_actualTime_ms *
  // 0.001) * 3000, 1000.0));

  /*
    unsigned long time_ms = EnvironmentManager::GetInstance().GetTime_ms();
    timeSincePreviousPut_ms = time_ms - GetPreviousPutTime_ms();
    previousPutTime_ms = time_ms;
    unsigned long putTime_ms = time_ms - gameSequenceInfo.startTime_ms; // test: +
    PredictFrameTimeToGo_ms(7) - 15;
    //printf("PUT time: %lu - seqstarttime: %lu = put time: %lu, times ran * 10: %i\n", time_ms,
    gameSequenceInfo.startTime_ms, putTime_ms, (int)gameSequenceInfo.timesRan *
    gameSequenceInfo.sequenceTime_ms);
    //printf("PUT put - snapshot time delta: %i\n", (int)putTime_ms - (int)gameSequenceInfo.timesRan
    * gameSequenceInfo.sequenceTime_ms);
  */

#ifdef __ANDROID__
  const unsigned long goalTime=(unsigned long)std::max(long(ufg::GoalStart),
      long(fetchedbuf_mobileGoalTime)+fetchedbuf_timeDelta-long(temporalSmoother_history_ms));
  PutGoalLens(goalTime);
  // The lens of the red card at the time its body is drawn at: at a cut both change in one frame.
  const unsigned long sentOffTime = (unsigned long)std::max(
      0l, long(fetchedbuf_actualTime_ms) + fetchedbuf_timeDelta - long(temporalSmoother_history_ms));
  if (sentOff.active && sentOffTime >= sentOff.start_ms + ufg::sentoff::CutIn) {
    Player* man = GetPlayer(sentOff.playerID);
    const auto lens = sentOff.LensAt(sentOffMotion, int(sentOffTime - sentOff.start_ms),
                                     man && man->GetPlayerData() ? man->GetPlayerData()->GetHeight() : 1.8f);
    const Vector3 delta = lens.focus - lens.eye;
    fetchedbuf_cameraOrientation.SetAngleAxis(
        std::atan2(delta.Get2D().GetLength(), lens.eye.coords[2] - lens.focus.coords[2]), Vector3(1, 0, 0));
    fetchedbuf_cameraNodeOrientation.SetAngleAxis(delta.GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
    fetchedbuf_cameraNodePosition = lens.eye;
    fetchedbuf_cameraFOV = lens.fov;
    fetchedbuf_cameraNearCap = .2f;
    fetchedbuf_cameraFarCap = 260.f;
  }
#endif
  camera->SetPosition(Vector3(0, 0, 0), false);
  camera->SetRotation(fetchedbuf_cameraOrientation, false);
  cameraNode->SetPosition(fetchedbuf_cameraNodePosition, false);
  /*
    int targetTime = EnvironmentManager::GetInstance().GetTime_ms() - 10;
    float bias = NormalizedClamp(targetTime, buf_testTime[0], buf_testTime[1] + 1);
    //printf("%i (%i - %i)\n", targetTime, buf_testTime[0], buf_testTime[1]);

    unsigned long time_ms = EnvironmentManager::GetInstance().GetTime_ms();
    int diff = buf_testTime[1] - buf_testTime[0];
    printf("%i to %i (%i)\n", buf_testTime[0] - time_ms, buf_testTime[1] - time_ms, diff);

    //printf("%f\n", bias);
    Vector3 resultPos = buf_testPos[0] * (1.0f - bias) + buf_testPos[1] * bias;
    cameraNode->SetPosition(resultPos, false);
  */

  cameraNode->SetRotation(fetchedbuf_cameraNodeOrientation, false);
#ifdef __ANDROID__
  camera->SetFOV(ufg::MobileCameraFOV(fetchedbuf_cameraFOV));  // 2027.30: life-size players
#else
  camera->SetFOV(fetchedbuf_cameraFOV);
#endif
  camera->SetCapping(fetchedbuf_cameraNearCap, fetchedbuf_cameraFarCap);

#ifdef __ANDROID__
  // UFG_BREAK_RENDER_BEGIN: all changes are to display nodes, never simulation.
  const int breakMode=GetPause()?mobileBreakPresentation.load():0;
  if(breakMode||mobileBreakRenderActive){
  std::vector<Player*> breakPlayers;GetActiveTeamPlayers(0,breakPlayers);GetActiveTeamPlayers(1,breakPlayers);
  const auto breakWallTime=EnvironmentManager::GetInstance().GetTime_ms();
  for(auto* p:breakPlayers)p->PutMobileBreakPresentation(breakMode,breakWallTime);
  std::vector<PlayerBase*> breakOfficials;GetOfficialPlayers(breakOfficials);
  for(auto* p:breakOfficials)p->PutMobileBreakPresentation(breakMode,breakWallTime);
  mobileBreakRenderActive=breakMode!=0;
  }
  // UFG_BREAK_RENDER_END
#endif

  if (!GetPause()) {
    if (GetDebugMode() == e_DebugMode_AI && GetDebugOverlay()) {
      int contextW, contextH, bpp;  // context
      GetScene2D()->GetContextSize(contextW, contextH, bpp);
      // fade out effect
      GetDebugOverlay()->SetAlpha(0.5f);
    }

    /*
        // side view hack
        Quaternion rot;
        rot.SetAngleAxis(pi * 0.5, Vector3(1, 0, 0));
        camera->SetPosition(Vector3(0, 0, 0), false);
        camera->SetRotation(rot, false);
        cameraNode->SetRotation(QUATERNION_IDENTITY, false);
        cameraNode->SetPosition(Vector3(0, -60, 1), false);
        camera->SetFOV(2);
    */

    ball->Put();
    teams[0]->Put();
    teams[1]->Put();
    officials->Put();
#ifdef __ANDROID__
    // 2027.30: the ball a keeper holds is drawn between the hands the player sees (palm and
    // finger vertices of this frame's pose), not at the skeleton's forearm point - with the
    // donor arms skinned about their own pivots the ball sat at the belly or under one arm.
    // Render only: the simulated ball (throws, kicks) is untouched. When the hands are apart
    // (ball tucked under one arm) the simulated position is kept.
    if (Player* holder = ballRetainer) {
      HumanoidBase* body = holder->CastHumanoid();
      Vector3 left, right;
      if (body && body->RefreshVisibleHands() && body->VisibleHand(0, left) &&
          body->VisibleHand(1, right)) {
        const float apart = (left - right).GetLength();
        const float w = 1.f - std::clamp((apart - .34f) / .2f, 0.f, 1.f);
        if (w > 0.f) {
          const Vector3 simulated = ball->GetBallGeom()->GetPosition();
          Vector3 shown = simulated * (1.f - w) + (left + right) * (.5f * w);
          shown.coords[2] = std::max(shown.coords[2], .11f);
          ball->GetBallGeom()->SetPosition(shown, false);
          ufg::ballShownX.store(shown.coords[0]);
          ufg::ballShownY.store(shown.coords[1]);
          ufg::ballShownZ.store(shown.coords[2]);
        }
      }
    }
#endif

  } else {  // pause
    ProcessReplayMessages();
  }
#ifdef __ANDROID__
  // 2027.31: on the result screen ("match over") the players, officials and ball stood frozen
  // in mid-stride behind the statistics card. The stadium stays, the people and the ball go.
  // 2027.47 training drills: no officials on the pitch, players parked beside the pitch are not
  // drawn, and while the free-kick spot is chosen only the stadium and the ball are seen.
  if (ufg::training::IsDrill()) {
    std::vector<PlayerBase*> officialPlayers;
    GetOfficialPlayers(officialPlayers);
    for (auto* p : officialPlayers)
      if (HumanoidBase* body = static_cast<PlayerOfficial*>(p)->CastHumanoid())
        body->HideMobileBody();
    officials->GetFlagGeom(0)->SetPosition(Vector3(0, 0, -1000), false);
    officials->GetFlagGeom(1)->SetPosition(Vector3(0, 0, -1000), false);
    const bool hideAll = ufg::training::gHideActors.load();
    std::vector<Player*> everyone;
    GetActiveTeamPlayers(0, everyone);
    GetActiveTeamPlayers(1, everyone);
    for (auto* p : everyone)
      if (hideAll || std::fabs(p->GetPosition().coords[1]) > pitchHalfH + 4.f)
        if (HumanoidBase* body = p->CastHumanoid())
          body->HideMobileBody();
  }
  // 2027.56: nobody is on the pitch while the match is being presented; only the star in close-up
  // is drawn, at the touchline in front of his supporters.
  if (IsMobilePreMatchPresentationActive()) {
    unsigned long heroTime = 0;
    int heroSide = 0;
    Player* hero = GetIntroHero(heroTime, heroSide);
    std::vector<Player*> everyone;
    GetActiveTeamPlayers(0, everyone);
    GetActiveTeamPlayers(1, everyone);
    for (auto* p : everyone)
      if (HumanoidBase* body = p->CastHumanoid()) {
        if (p == hero)
          body->ShowMobileBodyAt(ufg::HeroSpot(heroSide + 1), Vector3(0, -1, 0));
        else
          body->HideMobileBody();
      }
    std::vector<PlayerBase*> officialPlayers;
    GetOfficialPlayers(officialPlayers);
    for (auto* p : officialPlayers)
      if (HumanoidBase* body = static_cast<PlayerOfficial*>(p)->CastHumanoid())
        body->HideMobileBody();
    officials->GetFlagGeom(0)->SetPosition(Vector3(0, 0, -1000), false);
    officials->GetFlagGeom(1)->SetPosition(Vector3(0, 0, -1000), false);
  }
  if (mobileBreakPresentation.load() == 2) {
    std::vector<Player*> everyone;
    GetActiveTeamPlayers(0, everyone);
    GetActiveTeamPlayers(1, everyone);
    for (auto* p : everyone)
      if (HumanoidBase* body = p->CastHumanoid())
        body->HideMobileBody();
    std::vector<PlayerBase*> officialPlayers;
    GetOfficialPlayers(officialPlayers);
    for (auto* p : officialPlayers)
      if (HumanoidBase* body = static_cast<PlayerOfficial*>(p)->CastHumanoid())
        body->HideMobileBody();
    ball->GetBallGeom()->SetPosition(Vector3(0, 0, -1000), false);
    ufg::ballShownZ.store(-1.f);
  }
#endif

  GetDynamicNode()->RecursiveUpdateSpatialData(e_SpatialDataType_Both);

  if (!pause) {
    teams[0]->Put2D();
    teams[1]->Put2D();

    // if (buf_actualTime_ms % 100 == 0) { // a better way would be to count iterations (this modulo
    // is irregular since not all process runs are put)
    //  clock

#ifndef __ANDROID__
    int seconds = (int)(fetchedbuf_matchTime_ms / 1000.0) % 60;
    int minutes = (int)(fetchedbuf_matchTime_ms / 60000.0);

    std::string timeStr = "";
    if (minutes < 10)
      timeStr += "0";
    timeStr += int_to_str(minutes);
    timeStr += ":";
    if (seconds < 10)
      timeStr += "0";
    timeStr += int_to_str(seconds);
    scoreboard->SetTimeStr(timeStr);
#endif
    //}

    if (statsOverlay->IsVisible())
      statsOverlay->UpdateStats();

    {
      std::lock_guard<std::mutex> lock(pendingMessageMutex);
      if (pendingMessageTime_ms >= 0) {
        messageCaption->SetCaption(pendingMessage);
        float w = messageCaption->GetTextWidthPercent();
        messageCaption->SetPosition(50.0f - w * 0.5f, 7.2f);
        messageCaption->Show();
        messageCaptionRemoveTime_ms = pendingMessageStamp_ms + pendingMessageTime_ms;
        pendingMessageTime_ms = -1;
      }
    }
    if (messageCaptionRemoveTime_ms <= fetchedbuf_actualTime_ms)
      messageCaption->Hide();

    // radar & player HUD

#ifndef __ANDROID__
    radar->Put();
#endif
    if (playerHUD) {
#ifdef __ANDROID__
      // 2027.48: training drills show no player bars (name / role / stamina at the bottom).
      // (Hidden every drill frame: a new match's HUD starts shown.)
      static bool hudHidden = false;
      if (ufg::training::IsDrill()) {
        playerHUD->Hide();
        hudHidden = true;
      } else if (hudHidden) {
        playerHUD->Show();
        hudHidden = false;
      }
#endif
      playerHUD->Put();
    }

    if (tacticsDebug) {
      tacticsDebug->Redraw();
    }

    UpdateGoalNetting(GetBall()->BallTouchesNet());

    // replay
    // Preserve the last live six seconds instead of overwriting them with six
    // seconds of celebration. Bone poses are replayed, never re-simulated.
#ifdef __ANDROID__
    if(!IsMobilePreMatchPresentationActive()&&(!IsGoalScored() || goalScoredTimer<800))
#endif
      CaptureReplayFrame(fetchedbuf_actualTime_ms + fetchedbuf_timeDelta);

#ifdef __ANDROID__
    // UFG_GOAL_AFTER_REPLAY_BEGIN: keep the first 800ms of recorded native poses clean.
    PutGoalScene(goalTime);
    // UFG_GOAL_AFTER_REPLAY_END
    PutSentOff(sentOffTime);
#endif

    if (GetDebugMode() == e_DebugMode_AI && GetDebugOverlay())
      GetDebugOverlay()->OnChange();

  } else {
    teams[0]->Hide2D();
    teams[1]->Hide2D();
  }
}

boost::intrusive_ptr<Node> Match::GetDynamicNode() {
  return dynamicNode;
}

void Match::ApplyReplayFrame(unsigned long replayTime_ms) {
  ufg::metrics::Scope replayMetric(ufg::metrics::ReplayApply);
  for (unsigned int i = 0; i < replay.size(); i++) {
    /* todo: smoothing
    std::map<unsigned long, ReplayFrame>::iterator iter1 = replay.at(i).frames.find(first_ms);
    if (iter1 == replay.at(i).frames.end()) printf("FRAME NOT FOUND, SHOULD NOT HAPPEN AAARGHH\n");
    std::map<unsigned long, ReplayFrame>::iterator iter2 = replay.at(i).frames.find(last_ms);
    if (iter2 == replay.at(i).frames.end()) printf("FRAME NOT FOUND, SHOULD NOT HAPPEN AAARGHH\n");
    */

    blunted::circular_buffer<ReplaySpatialFrame>::iterator iter = replay.at(i)->frames.begin();
    while (iter != replay.at(i)->frames.end()) {
      if (iter->frameTime_ms >= replayTime_ms) {
        blunted::circular_buffer<ReplaySpatialFrame>::iterator iterPrev = iter;
        if (iterPrev != replay.at(i)->frames.begin())
          iterPrev--;
        const ReplaySpatialFrame& frame1 = *iterPrev;  //->frames.at(frame - 1);
        const ReplaySpatialFrame& frame2 = *iter;      //->frames.at(frame);
        int count = frame2.frameTime_ms - frame1.frameTime_ms;
        int offset = replayTime_ms - frame1.frameTime_ms;
        if (count == 0)
          count = 1;  // never divide by zero, will implode universe
        float bias = (float)offset / (float)count;
        // printf("bias: %f\n", bias);

        replay.at(i)->spatial->SetPosition(frame1.position * (1.0f - bias) + frame2.position * bias,
                                           false);
        // frame1.orientation.MakeSameNeighborhood(frame2.orientation); only needed for Lerp
        replay.at(i)->spatial->SetRotation(
            frame1.orientation.GetSlerped(bias, frame2.orientation).GetNormalized(), false);
        replay.at(i)->spatial->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
        break;
      }
      iter++;
    }
  }

  std::vector<Player*> players;
  GetActiveTeamPlayers(0, players);
  GetActiveTeamPlayers(1, players);
  for (unsigned int i = 0; i < players.size(); i++) {
    players.at(i)->UpdateFullbodyNodes();
  }
  std::vector<PlayerBase*> playerOfficials;
  GetOfficialPlayers(playerOfficials);
  for (unsigned int i = 0; i < playerOfficials.size(); i++) {
    playerOfficials.at(i)->UpdateFullbodyNodes();
  }

  blunted::circular_buffer<ReplayBallTouchesNetFrame>::iterator iter =
      replayBallTouchesNetFrames.begin();
  while (iter != replayBallTouchesNetFrames.end()) {
    if (iter->frameTime_ms >= replayTime_ms) {
      bool ballTouchesNet = (*iter).ballTouchesNet;
      UpdateGoalNetting(ballTouchesNet);
      break;
    }
    iter++;
  }
}

void Match::GetReplaySpatials(std::list<boost::intrusive_ptr<Spatial>>& spatials) {
  spatials.push_back(teams[0]->GetSceneNode());
  teams[0]->GetSceneNode()->GetSpatials(spatials);
  spatials.push_back(teams[1]->GetSceneNode());
  teams[1]->GetSceneNode()->GetSpatials(spatials);
  spatials.push_back(ball->GetBallGeom());
  spatials.push_back(GetGreenDebugPilon());
  spatials.push_back(GetBlueDebugPilon());
  spatials.push_back(GetYellowDebugPilon());
  spatials.push_back(GetRedDebugPilon());
  spatials.push_back(GetSmallDebugCircle1());
  spatials.push_back(GetSmallDebugCircle2());
  spatials.push_back(GetLargeDebugCircle());
  spatials.push_back(officials->GetYellowCardGeom());
  spatials.push_back(officials->GetRedCardGeom());
  spatials.push_back(officials->GetFlagGeom(0));  // 2027.44
  spatials.push_back(officials->GetFlagGeom(1));

  std::vector<Player*> players;
  GetActiveTeamPlayers(0, players);
  GetActiveTeamPlayers(1, players);
  for (unsigned int i = 0; i < players.size(); i++) {
    spatials.push_back(players.at(i)->GetHumanoidNode());
    players.at(i)->GetHumanoidNode()->GetSpatials(spatials);
  }
  std::vector<PlayerBase*> playerOfficials;
  GetOfficialPlayers(playerOfficials);
  for (unsigned int i = 0; i < playerOfficials.size(); i++) {
    spatials.push_back(playerOfficials.at(i)->GetHumanoidNode());
    playerOfficials.at(i)->GetHumanoidNode()->GetSpatials(spatials);
  }
}

void Match::CaptureReplayFrame(unsigned long replayTime_ms) {
  ufg::metrics::Scope replayMetric(ufg::metrics::ReplayCapture);
#ifdef __ANDROID__
  // Publish only captured render-pose bounds, never simulation predictions.
  // Menus can safely choose a short first-goal replay without reading the ring.
  lastMobileReplayFrame=replayTime_ms;
#endif
  for (unsigned int i = 0; i < replay.size(); i++) {
    Vector3 pos = replay.at(i)->spatial->GetPosition();
    Quaternion orient = replay.at(i)->spatial->GetRotation();

    ReplaySpatialFrame frame;
    frame.frameTime_ms = replayTime_ms;
    frame.position = pos;
    frame.orientation = orient;
    replay.at(i)->frames.push_back(frame);
#ifdef __ANDROID__
    if(i==0&&!replay.at(i)->frames.empty())firstMobileReplayFrame=replay.at(i)->frames.begin()->frameTime_ms;
#endif
  }

  ReplayBallTouchesNetFrame ballTouchesNetFrame;
  ballTouchesNetFrame.frameTime_ms = replayTime_ms;
  ballTouchesNetFrame.ballTouchesNet = GetBall()->BallTouchesNet();
  replayBallTouchesNetFrames.push_back(ballTouchesNetFrame);
}

bool Match::CheckForGoal(signed int side) {
  if (fabs(ball->Predict(10).coords[0]) < pitchHalfW - 1.0)
    return false;

  Line line;
  line.SetVertex(0, previousBallPos);
  line.SetVertex(1, ball->Predict(0));

  Triangle goal1;
  goal1.SetVertex(0, Vector3((pitchHalfW + lineHalfW + 0.11f) * side, 3.7f, 0));
  goal1.SetVertex(1, Vector3((pitchHalfW + lineHalfW + 0.11f) * side, -3.7f, 0));
  goal1.SetVertex(2, Vector3((pitchHalfW + lineHalfW + 0.11f) * side, 3.7f, 2.5f));
  goal1.SetNormals(Vector3(-side, 0, 0));
  Triangle goal2;
  goal2.SetVertex(0, Vector3((pitchHalfW + lineHalfW + 0.11f) * side, -3.7f, 0));
  goal2.SetVertex(1, Vector3((pitchHalfW + lineHalfW + 0.11f) * side, -3.7f, 2.5f));
  goal2.SetVertex(2, Vector3((pitchHalfW + lineHalfW + 0.11f) * side, 3.7f, 2.5f));
  goal2.SetNormals(Vector3(-side, 0, 0));

  // match->SetDebugPilon(Vector3(55 * side, 3.66, 2.44));
  // match->SetDebugPilon2(line.GetVertex(1));

  Vector3 intersectVec;
  bool intersect = goal1.IntersectsLine(line, intersectVec);
  if (!intersect) {
    intersect = goal2.IntersectsLine(line, intersectVec);
  }

  // extra check: ball could have gone 'in' via the side netting, if line begin == inside pitch, but
  // outside of post, and line end == in goal. disallow!
  if (fabs(previousBallPos.coords[1]) > 3.7 &&
      fabs(previousBallPos.coords[0]) > pitchHalfW - lineHalfW - 0.11)
    return false;

  if (intersect)
    return true;
  else
    return false;
}

void Match::CalculateBestPossessionTeamID() {
  if (GetBallRetainer() != 0) {
    int retainTeamID = GetBallRetainer()->GetTeamID();
    bestPossessionTeamID = retainTeamID;
  } else {
    int bestTime_ms[2] = {100000, 100000};
    for (int teamID = 0; teamID < 2; teamID++) {
      bestTime_ms[teamID] = teams[teamID]->GetTimeNeededToGetToBall_ms();
    }

    if (bestTime_ms[0] < bestTime_ms[1])
      bestPossessionTeamID = 0;
    else if (bestTime_ms[0] > bestTime_ms[1])
      bestPossessionTeamID = 1;
    else if (bestTime_ms[0] == bestTime_ms[1])
      bestPossessionTeamID = -1;
  }
}

void Match::CheckHumanoidCollisions() {
  std::vector<Player*> players;

  GetTeam(0)->GetActivePlayers(players);
  GetTeam(1)->GetActivePlayers(players);

  // outer vectors index == players[] index
  std::vector<std::vector<PlayerBounce>> playerBounces;

  // insert an empty entry for every player
  for (unsigned int i1 = 0; i1 < players.size(); i1++) {
    std::vector<PlayerBounce> bounce;
    playerBounces.push_back(bounce);
  }

  // check each combination of humanoids once
  for (unsigned int i1 = 0; i1 < players.size() - 1; i1++) {
    for (unsigned int i2 = i1 + 1; i2 < players.size(); i2++) {
      Vector3 tripVec1, tripVec2;
      CheckHumanoidCollision(players.at(i1), players.at(i2), playerBounces.at(i1),
                             playerBounces.at(i2));
    }
  }

  // do bouncy magic
  for (unsigned int i1 = 0; i1 < players.size(); i1++) {
    float totalForce = 0.0f;

    // if (playerBounces.at(i1).size() > 0) printf("  player %i.. ", players.at(i1)->GetID());

    for (unsigned int i2 = 0; i2 < playerBounces.at(i1).size(); i2++) {
      const PlayerBounce& bounce = playerBounces.at(i1).at(i2);
      totalForce += bounce.force;
    }

    if (totalForce > 0.0f) {
      // if (playerBounces.at(i1).size() > 0) printf("%f, %f; ", totalBias, multiplier);

      Vector3 bounceVec;
      for (unsigned int i2 = 0; i2 < playerBounces.at(i1).size(); i2++) {
        const PlayerBounce& bounce = playerBounces.at(i1).at(i2);
        bounceVec += (bounce.opp->GetMovement() - players.at(i1)->GetMovement()) * bounce.force *
                     (bounce.force / totalForce);

        // //SetGreenDebugPilon(bounce.opp->GetPosition() + bounce.opp->GetMovement());
        // if (players.at(i1)->GetTeamID() == 0) {
        //   SetRedDebugPilon(players.at(i1)->GetPosition() + players.at(i1)->GetMovement());
        // } else {
        //   SetGreenDebugPilon(players.at(i1)->GetPosition() + players.at(i1)->GetMovement());
        // }
      }

      // if (playerBounces.at(i1).size() > 0) printf("\n");
      //  okay, accumulated all, now distribute them in normalized fashion
      players.at(i1)->OffsetPosition(bounceVec * 0.01f * 1.0f);
      // printf("moving player %i\n", i1);
    }
  }

  // 2027.16: the bounce above is a soft velocity nudge, so in duels and tackles two bodies could
  // walk into each other. Hard floor on the distance between two players' centres: 0.52 m
  // standing (torso + arms), 0.38 m when one of them slides in (the leg must still reach).
  for (unsigned int i1 = 0; i1 + 1 < players.size(); i1++)
    for (unsigned int i2 = i1 + 1; i2 < players.size(); i2++) {
      Player* a = players.at(i1);
      Player* b = players.at(i2);
      const bool sliding = a->GetCurrentFunctionType() == e_FunctionType_Sliding ||
                           b->GetCurrentFunctionType() == e_FunctionType_Sliding;
      const float minimum = GameplayTuning::MinimumBodyDistance(sliding);
      const Vector3 d = (a->GetPosition() - b->GetPosition()).Get2D();
      const float distance = d.GetLength();
      if (distance >= minimum)
        continue;
      const Vector3 away = d.GetNormalized(Vector3(0, distance > 0 ? 1.f : -1.f, 0));
      const float push = (minimum - distance) * .5f;
      a->OffsetPosition(away * push);
      b->OffsetPosition(-away * push);
    }
}

void Match::CheckHumanoidCollision(Player* p1, Player* p2, std::vector<PlayerBounce>& p1Bounce,
                                   std::vector<PlayerBounce>& p2Bounce) {
  float distanceFactor = 0.72f;
  float bouncePlayerRadius = 0.5f * distanceFactor;
  float similarPlayerRadius = 0.8f * distanceFactor;
  float similarExp = 0.2f;           // 0.8f;
  float similarForceFactor = 0.25f;  // 0.5f would be the full effect

  Vector3 p1pos = p1->GetPosition();
  Vector3 p2pos = p2->GetPosition();

  float distance = (p1pos - p2pos).GetLength();

  Vector3 p1movement = p1->GetMovement();
  Vector3 p2movement = p2->GetMovement();
  assert(p1movement.coords[2] == 0.0f);
  assert(p2movement.coords[2] == 0.0f);

  float bounceBias = 0.0f;
  Vector3 bounceVec;
  float p1backFacing = 0.5f;
  float p2backFacing = 0.5f;

  if (distance < bouncePlayerRadius * 2.0f ||
      distance < (bouncePlayerRadius + similarPlayerRadius) * 2.0f) {
    bounceVec = (p1pos - p2pos).GetNormalized(Vector3(0, -1, 0));

    /*
        // skew a bit so the bounce is mostly sideways from possession player - this way, players
       are more likely to walk side by side in ball battles instead of behind each other if (p1 ==
       GetDesignatedPossessionPlayer() || p2 == GetDesignatedPossessionPlayer()) {
          //radian angle = GetDesignatedPossessionPlayer()->GetDirectionVec().GetAngle2D();
          radian angle =
       GetBall()->GetMovement().Get2D().GetNormalized(GetDesignatedPossessionPlayer()->GetDirectionVec()).GetAngle2D();
          bounceVec.Rotate2D(-angle);
          bounceVec.coords[0] *= 0.5f;
          bounceVec.Rotate2D(angle);
          bounceVec.Normalize();
        }
    */

    // back facing
    Vector3 p1facing = p1->GetDirectionVec().GetRotated2D(p1->GetRelBodyAngle() * 0.7f);
    Vector3 p2facing = p2->GetDirectionVec().GetRotated2D(p2->GetRelBodyAngle() * 0.7f);
    p1backFacing = clamp(p1facing.GetDotProduct(bounceVec) * 0.5f + 0.5f, 0.0f,
                         1.0f);  // 0 .. 1 == worst .. best
    p2backFacing = clamp(p2facing.GetDotProduct(-bounceVec) * 0.5f + 0.5f, 0.0f, 1.0f);

    if (distance < bouncePlayerRadius * 2.0f) {
      bounceBias += p1backFacing * 0.8f;
      bounceBias -= p2backFacing * 0.8f;

      // velocity, faster is worse
      float p1velocity = p1->GetFloatVelocity();
      float p2velocity = p2->GetFloatVelocity();
      bounceBias -= clamp(((p1velocity - p2velocity) / sprintVelocity) * 0.2f, -0.2f, 0.2f);

      if (p1->TouchPending() && p1->GetCurrentFunctionType() == e_FunctionType_Interfere)
        bounceBias += 0.1f + 0.4f * p1->GetStat("technical_standingtackle");
      if (p1->TouchPending() && p1->GetCurrentFunctionType() == e_FunctionType_Sliding)
        bounceBias += 0.1f + 0.4f * p1->GetStat("technical_slidingtackle");
      if (p2->TouchPending() && p2->GetCurrentFunctionType() == e_FunctionType_Interfere)
        bounceBias -= 0.1f + 0.4f * p2->GetStat("technical_standingtackle");
      if (p2->TouchPending() && p2->GetCurrentFunctionType() == e_FunctionType_Sliding)
        bounceBias -= 0.1f + 0.4f * p2->GetStat("technical_slidingtackle");

      // problem is, once possession is lost (usually directly after ball is touched), bias may turn
      // around the other way. (well, maybe that's not a problem. dunno.) if (p1->HasPossession() ==
      // true) bounceBias -= 0.3f; if (p2->HasPossession() == true) bounceBias += 0.3f;

      // UFG_PRESS_SHOULDER_BEGIN
      const auto activeDuel = [&](Player* defender, Player* carrier) {
        return carrier == GetDesignatedPossessionPlayer() && defender->GetTeamID() != carrier->GetTeamID() &&
            GetBall()->Predict(0).coords[2] <= .5f && AI_IsActivePressure(defender) &&
            (GetBall()->Predict(0).Get2D() - defender->GetPosition()).GetLength() <= 1.45f;
      };
      const bool press1 = activeDuel(p1, p2), press2 = activeDuel(p2, p1);
      if (press1) bounceBias += .38f + .35f * clamp(p1->GetStat("technical_standingtackle"), 0.f, 1.f);
      if (press2) bounceBias -= .38f + .35f * clamp(p2->GetStat("technical_standingtackle"), 0.f, 1.f);
      if (p1 == GetDesignatedPossessionPlayer() && !press2)
        bounceBias += 0.4f;
      if (p2 == GetDesignatedPossessionPlayer() && !press1)
        bounceBias -= 0.4f;
      // UFG_PRESS_SHOULDER_END

      // closest to ball
      if (p1 == p1->GetTeam()->GetDesignatedTeamPossessionPlayer() &&
          p2 == p2->GetTeam()->GetDesignatedTeamPossessionPlayer()) {
        float p1BallDistance = (GetBall()->Predict(10).Get2D() - p1->GetPosition()).GetLength();
        float p2BallDistance = (GetBall()->Predict(10).Get2D() - p2->GetPosition()).GetLength();
        float ballDistanceDiffFactor =
            clamp(std::min(p2BallDistance, 1.2f) - std::min(p1BallDistance, 1.2f), -0.6f, 0.6f) *
            1.0f;  // std::min is cap so difference won't matter if ball is far away (so only used
                   // in battles about the ball)
        bounceBias += ballDistanceDiffFactor;
      }

      bounceBias += p1->GetStat("physical_balance") * 1.0f;
      bounceBias -= p2->GetStat("physical_balance") * 1.0f;

      bounceBias = clamp(bounceBias, -1.0f, 1.0f);
      bounceBias *= 0.5f;

      // convert bounceBias to 0 .. 1 instead of -1 .. 1
      float bounceBias0to1 = bounceBias * 0.5f + 0.5f;
      // bounceBias0to1 = curve(bounceBias0to1, 0.5f); // more binary

      Vector3 offset1 = (p1pos - p2pos).GetNormalized(0) * (bouncePlayerRadius - distance * 0.5f) *
                        (1.0f - bounceBias0to1) * 2.0f;
      Vector3 offset2 = (p2pos - p1pos).GetNormalized(0) * (bouncePlayerRadius - distance * 0.5f) *
                        bounceBias0to1 * 2.0f;

      // slow down on contact
      /*
      Vector3 averageMomentum = (p1movement + p2movement) * 0.5f;
      offset1 -= averageMomentum * 0.001f;
      offset2 -= averageMomentum * 0.001f;
      */

      // make players snap to the side of opponents (rather, just a bit in front of them too)
      // todo: make less binary, and more based on stats. maybe make this whole push/pull thing a
      // separate system?

      if (GetDesignatedPossessionPlayer() == p2 && p2->HasPossession()) {
        Vector3 p2_leftside =
            p2pos + p2->GetDirectionVec().GetRotated2D(0.3f * pi) * bouncePlayerRadius * 2;
        Vector3 p2_rightside =
            p2pos + p2->GetDirectionVec().GetRotated2D(-0.3f * pi) * bouncePlayerRadius * 2;
        float p1_to_p2_left = (p1pos - p2_leftside).GetLength();
        float p1_to_p2_right = (p1pos - p2_rightside).GetLength();
        Vector3 p2side = p1_to_p2_left < p1_to_p2_right ? p2_leftside : p2_rightside;
        // SetYellowDebugPilon(p2side);
        offset1 +=
            (p2side - p1pos).GetNormalizedMax(0.01f) * p1->GetStat("physical_balance") * 0.3f;
      }

      else if (GetDesignatedPossessionPlayer() == p1 && p1->HasPossession()) {
        Vector3 p1_leftside =
            p1pos + p1->GetDirectionVec().GetRotated2D(0.3f * pi) * bouncePlayerRadius * 2;
        Vector3 p1_rightside =
            p1pos + p1->GetDirectionVec().GetRotated2D(-0.3f * pi) * bouncePlayerRadius * 2;
        float p2_to_p1_left = (p2pos - p1_leftside).GetLength();
        float p2_to_p1_right = (p2pos - p1_rightside).GetLength();
        Vector3 p1side = p2_to_p1_left < p2_to_p1_right ? p1_leftside : p1_rightside;
        // SetRedDebugPilon(p1side);
        offset2 +=
            (p1side - p2pos).GetNormalizedMax(0.01f) * p2->GetStat("physical_balance") * 0.3f;
      }

      // can not bump faster than sprint
      offset1.NormalizeMax(sprintVelocity * 0.01f);
      offset2.NormalizeMax(sprintVelocity * 0.01f);

      p1->OffsetPosition(offset1);
      p2->OffsetPosition(offset2);
    }

    // take over each others movement a bit (precalc phase)

    float similarBias = 0.0f;

    if (similarForceFactor > 0.0f && distance < (bouncePlayerRadius + similarPlayerRadius) * 2.0f) {
      float shellDistance = std::max(0.0f, distance - bouncePlayerRadius * 2.0f);

      bool verbose = false;
      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("similarbias: ");

      similarBias += p1backFacing * 0.8f;
      similarBias -= p2backFacing * 0.8f;

      // velocity, faster is worse
      float p1velocity = p1->GetFloatVelocity();
      float p2velocity = p2->GetFloatVelocity();
      similarBias -= clamp(((p1velocity - p2velocity) / sprintVelocity) * 0.2f, -0.2f, 0.2f);

      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("backfacing: %f; ", similarBias);

      if (p1 == GetDesignatedPossessionPlayer())
        similarBias += 0.6f;
      if (p2 == GetDesignatedPossessionPlayer())
        similarBias -= 0.6f;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("designated: %f; ", similarBias);

      // closest to ball
      if (p1 == p1->GetTeam()->GetDesignatedTeamPossessionPlayer() &&
          p2 == p2->GetTeam()->GetDesignatedTeamPossessionPlayer()) {
        float p1BallDistance = (GetBall()->Predict(10).Get2D() - p1->GetPosition()).GetLength();
        float p2BallDistance = (GetBall()->Predict(10).Get2D() - p2->GetPosition()).GetLength();
        float ballDistanceDiffFactor =
            clamp(std::min(p2BallDistance, 1.2f) - std::min(p1BallDistance, 1.2f), -0.6f, 0.6f) *
            1.0f;  // std::min is cap so difference won't matter if ball is far away (so only used
                   // in battles about the ball)
        similarBias += ballDistanceDiffFactor;
      }

      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("ball closeness: %f; ", similarBias);

      similarBias += p1->GetStat("physical_balance") * 1.0f;
      similarBias -= p2->GetStat("physical_balance") * 1.0f;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("balance stat: %f; ", similarBias);

      similarBias = clamp(similarBias, -1.0f, 1.0f);
      similarBias *= 0.9f;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("result: %f\n", similarBias);

      float similarForce = clamp(1.0f - (shellDistance / (similarPlayerRadius * 2.0f)), 0.0f, 1.0f);
      similarForce = pow(similarForce, similarExp);
      similarForce *= similarForceFactor;

      assert(similarForce >= 0.0f && similarForce <= 1.0f);

      float similarBias0to1 = similarBias * 0.5f + 0.5f;

      PlayerBounce player1Bounce;
      player1Bounce.opp = p2;
      player1Bounce.force = similarForce * (1.0f - similarBias0to1);
      p1Bounce.push_back(player1Bounce);

      PlayerBounce player2Bounce;
      player2Bounce.opp = p1;
      player2Bounce.force = similarForce * similarBias0to1;
      p2Bounce.push_back(player2Bounce);
    }

    // u b trippin?

    if (distance < bouncePlayerRadius * 2.0f) {
      bool verbose = false;
      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("trip sensitivity: ");

      float p1sensitivity = 0.0f;
      float p2sensitivity = 0.0f;

      p1sensitivity += (1.0f - p1backFacing) * 1.0f;
      p2sensitivity += (1.0f - p2backFacing) * 1.0f;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("backfacing: %f - %f; ", p1sensitivity, p2sensitivity);

      // velocity, faster is worse
      float p1velocity = p1->GetFloatVelocity();
      float p2velocity = p2->GetFloatVelocity();
      p1sensitivity += NormalizedClamp(p1velocity, idleVelocity, sprintVelocity) * 1.0f;
      p2sensitivity += NormalizedClamp(p2velocity, idleVelocity, sprintVelocity) * 1.0f;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("velocity: %f - %f; ", p1sensitivity, p2sensitivity);

      if (p1->HasBestPossession() == true)
        p1sensitivity += 1.0f;
      if (p2->HasBestPossession() == true)
        p2sensitivity += 1.0f;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("haspossession: %f - %f; ", p1sensitivity, p2sensitivity);

      float balanceWeight = 3.0f;
      p1sensitivity += (1.0f - p1->GetStat("physical_balance") * 1.0f) * balanceWeight;
      p2sensitivity += (1.0f - p2->GetStat("physical_balance") * 1.0f) * balanceWeight;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("balance: %f - %f; ", p1sensitivity, p2sensitivity);

      p1sensitivity += clamp(p1->GetDecayingPositionOffsetLength() * 10.0f, 0.0f, 1.0f);
      p2sensitivity += clamp(p2->GetDecayingPositionOffsetLength() * 10.0f, 0.0f, 1.0f);

      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("decposoffset: %f - %f", p1sensitivity, p2sensitivity);

      // penetration
      float penetrationWeight = 6.0f;
      float penetration = ((p1->GetPosition() + p1->GetMovement() * 0.03f) -
                           (p2->GetPosition() + p2->GetMovement() * 0.03f))
                              .GetLength();
      // if (p1->GetDebug() || p2->GetDebug()) printf("penetration: %f\n", pow(1.0f -
      // NormalizedClamp(penetration, 0.0f, bouncePlayerRadius * 2.0f), 0.4f));
      p1sensitivity +=
          pow(1.0f - NormalizedClamp(penetration, 0.0f, bouncePlayerRadius * 2.0f), 0.4f) *
          penetrationWeight;
      p2sensitivity +=
          pow(1.0f - NormalizedClamp(penetration, 0.0f, bouncePlayerRadius * 2.0f), 0.4f) *
          penetrationWeight;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("penetration: %f - %f\n", p1sensitivity, p2sensitivity);

      // ball proximity (usually means: stability is less because we sacrifice balance to control
      // the ball)
      float p1BallDistance = (GetBall()->Predict(10).Get2D() - p1->GetPosition()).GetLength();
      float p2BallDistance = (GetBall()->Predict(10).Get2D() - p2->GetPosition()).GetLength();
      p1sensitivity += 1.0f - NormalizedClamp(p1BallDistance, 0.0f, 0.7f);
      p2sensitivity += 1.0f - NormalizedClamp(p2BallDistance, 0.0f, 0.7f);

      if ((p1->GetDebug() || p2->GetDebug()) && verbose)
        printf("ball proximity: %f - %f\n", p1sensitivity, p2sensitivity);

      // divided by elements active
      p1sensitivity /= 5.0f + balanceWeight + penetrationWeight;
      p2sensitivity /= 5.0f + balanceWeight + penetrationWeight;
      const float bump = ufg::BumpShare(p1->GetMovement(), p2->GetMovement());  // bodycontact.hpp
      p1sensitivity *= bump;
      p2sensitivity *= bump;

      float trip0threshold = 0.38f;
      float trip1threshold = 0.48f;
      float trip2threshold = 0.58f;

      if (p1sensitivity > trip0threshold) {
        int tripType = 0;
        if (p1sensitivity > trip1threshold)
          tripType = 1;
        if (p1sensitivity > trip2threshold)
          tripType = 2;
        if (tripType > 0) {
          p1->TripMe((p1->GetMovement() * 0.1f + p2->GetMovement() * 0.06f + bounceVec * 1.0f)
                         .GetNormalized(bounceVec),
                     tripType);
          referee->TripNotice(p1, p2, tripType);
          p1->Injure(tripType * 0.04f);
          AddExcitementBoost(0.5f + tripType * 0.1f, 3000);
        }
      }
      if (p2sensitivity > trip0threshold) {
        int tripType = 0;
        if (p2sensitivity > trip1threshold)
          tripType = 1;
        if (p2sensitivity > trip2threshold)
          tripType = 2;
        if (tripType > 0) {
          p2->TripMe((p2->GetMovement() * 0.1f + p1->GetMovement() * 0.06f - bounceVec * 1.0f)
                         .GetNormalized(-bounceVec),
                     tripType);
          referee->TripNotice(p2, p1, tripType);
          p2->Injure(tripType * 0.04f);
          AddExcitementBoost(0.5f + tripType * 0.1f, 3000);
        }
      }

    }  // within either bump, similar or trip range
  }

  // check for tackling collisions

  int tackle = 0;
  if ((p1->GetCurrentFunctionType() == e_FunctionType_Sliding ||
       p1->GetCurrentFunctionType() == e_FunctionType_Interfere) &&
      p1->GetFrameNum() > 5 && p1->GetFrameNum() < 28)
    tackle += 1;
  if ((p2->GetCurrentFunctionType() == e_FunctionType_Sliding ||
       p2->GetCurrentFunctionType() == e_FunctionType_Interfere) &&
      p2->GetFrameNum() > 5 && p2->GetFrameNum() < 28)
    tackle += 2;
  if (distance < 2.0f && tackle > 0 && tackle < 3) {  // if tackle is 3, ignore both
    if (ufg::shotstats::Enabled() && distance < 1.f)
      ufg::shotstats::tackleChecks++;
    std::list<boost::intrusive_ptr<Geometry>> tacklerObjectList;
    std::list<boost::intrusive_ptr<Geometry>> victimObjectList;
    /*
    if (tackle == 0) { // todo: this way, p1 would have an advantage
      if (p1->GetCurrentFunctionType() == e_FunctionType_Trap ||
          p1->GetCurrentFunctionType() == e_FunctionType_ShortPass ||
          p1->GetCurrentFunctionType() == e_FunctionType_LongPass ||
          p1->GetCurrentFunctionType() == e_FunctionType_HighPass ||
          p1->GetCurrentFunctionType() == e_FunctionType_Shot ||
          p1->GetCurrentFunctionType() == e_FunctionType_Interfere) {
        p1->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, tacklerObjectList);
        p2->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, victimObjectList);
        p1action = true;
      }
      else if (p2->GetCurrentFunctionType() == e_FunctionType_Trap ||
               p2->GetCurrentFunctionType() == e_FunctionType_ShortPass ||
               p2->GetCurrentFunctionType() == e_FunctionType_LongPass ||
               p2->GetCurrentFunctionType() == e_FunctionType_HighPass ||
               p2->GetCurrentFunctionType() == e_FunctionType_Shot ||
               p2->GetCurrentFunctionType() == e_FunctionType_Interfere) {
        p2->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, tacklerObjectList);
        p1->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, victimObjectList);
        p2action = true;
      }
    }
    */
    if (tackle == 1) {
      p1->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, tacklerObjectList);
      p2->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, victimObjectList);
    }
    if (tackle == 2) {
      p2->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, tacklerObjectList);
      p1->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, victimObjectList);
    }

    // 2027.30: one knock per tackle. With the legs now able to hit, the loop below would trip,
    // injure and report the same man for every overlapping body part and every frame of contact.
    Player* victim = tackle == 1 ? p2 : p1;
    bool knocked = victim->GetCurrentFunctionType() == e_FunctionType_Trip;
    // iterate through all body parts of tackler
    std::list<boost::intrusive_ptr<Geometry>>::iterator objIter = tacklerObjectList.begin();
    while (objIter != tacklerObjectList.end() && !knocked) {
      AABB objAABB = (*objIter)->GetAABB();

      // make a tad smaller: AABBs are usually too large.
      // 2027.30: by at most a fifth of each side. A flat 10 cm turned a foot or shin (10-12 cm
      // thick) inside out (min > max), so only the trunk could ever hit: a sliding tackle that
      // took the man's legs did nothing.
      for (int axis = 0; axis < 3; axis++) {
        const float trim = std::min(.1f, .2f * (objAABB.maxxyz.coords[axis] - objAABB.minxyz.coords[axis]));
        objAABB.minxyz.coords[axis] += trim;
        objAABB.maxxyz.coords[axis] -= trim;
      }

      std::list<boost::intrusive_ptr<Geometry>>::iterator victimIter = victimObjectList.begin();
      while (victimIter != victimObjectList.end()) {
        std::string bodyPartName = (*victimIter)->GetName();
        if (bodyPartName == "left_foot" || bodyPartName == "right_foot" ||
            bodyPartName == "left_lowerleg" || bodyPartName == "right_lowerleg"
            /*bodyPartName == "left_upperleg" || bodyPartName == "right_upperleg"*/) {
          if (objAABB.Intersects((*victimIter)->GetAABB())) {
            // printf("HIT: %s hits %s\n", (*objIter)->GetName().c_str(),
            // (*victimIter)->GetName().c_str());

            if (tackle == 1) {
              if (p1->GetFrameNum() > 10 && p1->GetFrameNum() < p1->GetFrameCount() - 6) {
                // 2026.21.3: the victim is knocked along the tackle, not only
                // forward along its own run, and takes a knock that slows it.
                Vector3 tripVec = (p2->GetDirectionVec() * 0.6f +
                                   p1->GetMovement().GetNormalized(p2->GetDirectionVec()) * 0.4f)
                                      .GetNormalized(p2->GetDirectionVec());
                int tripType = 3;  // sliding
                if (p1->GetCurrentFunctionType() == e_FunctionType_Interfere)
                  tripType = 1;  // was 2
                p2->TripMe(tripVec, tripType);
                knocked = true;
                ufg::shotstats::tackleTrips++;
                p2->Injure(tripType == 3 ? 0.30f : 0.12f);
                referee->TripNotice(p2, p1, tripType);
                AddExcitementBoost(tripType == 3 ? 0.55f : 0.35f, tripType == 3 ? 2200 : 1500);
              }
            }
            if (tackle == 2) {
              if (p2->GetFrameNum() > 10 && p2->GetFrameNum() < p2->GetFrameCount() - 6) {
                // 2026.21.3: the victim is knocked along the tackle, not only
                // forward along its own run, and takes a knock that slows it.
                Vector3 tripVec = (p1->GetDirectionVec() * 0.6f +
                                   p2->GetMovement().GetNormalized(p1->GetDirectionVec()) * 0.4f)
                                      .GetNormalized(p1->GetDirectionVec());
                int tripType = 3;  // sliding
                if (p2->GetCurrentFunctionType() == e_FunctionType_Interfere)
                  tripType = 1;  // was 2
                p1->TripMe(tripVec, tripType);
                knocked = true;
                ufg::shotstats::tackleTrips++;
                p1->Injure(tripType == 3 ? 0.30f : 0.12f);
                referee->TripNotice(p1, p2, tripType);
                AddExcitementBoost(tripType == 3 ? 0.55f : 0.35f, tripType == 3 ? 2200 : 1500);
              }
            }
            break;
          }
        }

        victimIter++;
      }

      objIter++;
    }
  }
}

void Match::CheckBallCollisions() {
  // todo: rewrite this function, this SHIT is UNREADABLE!!!111 olololololo

  // printf("%i - %i hihi\n", actualTime_ms, lastBodyBallCollisionTime_ms + 150);
  if (actualTime_ms <= lastBodyBallCollisionTime_ms + 150)
    return;

  std::vector<Player*> players;
  GetTeam(0)->GetActivePlayers(players);
  GetTeam(1)->GetActivePlayers(players);

  std::list<boost::intrusive_ptr<Geometry>> objectList;
  Vector3 bounceVec;
  float bias = 0.0;
  int bounceCount =
      0;  // this shit is shit, average properly in combination with bias or something like that
  float tackleBallExcitement = 0.0f;

  // printf("lasttouchbias: %f, isnul?: %s\n", GetLastTouchBias(200), GetLastTouchBias(200) == 0.0f
  // ? "true" : "false");
  for (int i = 0; i < (signed int)players.size(); i++) {
    bool biggestRatio = false;
    int teamID = players[i]->GetTeam()->GetID();

    int touchTimeThreshold_ms = 200;  // 700;
    float oppLastTouchBias = GetTeam(abs(teamID - 1))->GetLastTouchBias(touchTimeThreshold_ms);
    float lastTouchBias = players[i]->GetLastTouchBias(touchTimeThreshold_ms);
    float oppLastTouchBiasLong = GetTeam(abs(teamID - 1))->GetLastTouchBias(1600);

    if (lastTouchBias <= 0.01f &&
        oppLastTouchBias >
            0.01f /* && ballTowardsPlayer*/) {  // cannot collide if opp didn't recently touch ball
                                                // (we would be able to predict ball by then), or if
                                                // player itself already did (to overcome the
                                                // 'perpetuum collision' problem, and to allow for
                                                // 'controlled ball collisions' in humanoid class)

      bool collisionAnim = false;
      if (players[i]->GetCurrentFunctionType() == e_FunctionType_Movement ||
          players[i]->GetCurrentFunctionType() == e_FunctionType_Trip ||
          players[i]->GetCurrentFunctionType() == e_FunctionType_Sliding ||
          players[i]->GetCurrentFunctionType() == e_FunctionType_Interfere ||
          players[i]->GetCurrentFunctionType() == e_FunctionType_Deflect)
        collisionAnim = true;
      bool onlyWhenDirectionChangedUnexpectedly = false;
      if (players[i]->GetCurrentFunctionType() == e_FunctionType_Interfere ||
          players[i]->GetCurrentFunctionType() == e_FunctionType_Deflect)
        onlyWhenDirectionChangedUnexpectedly = true;

      bool directionChangedUnexpectedly = false;
      if (onlyWhenDirectionChangedUnexpectedly) {
        float unexpectedDistance =
            (GetMentalImage(players[i]->GetController()->GetReactionTime_ms() +
                            players[i]->GetFrameNum() * 10)
                 ->GetBallPrediction(1000) -
             GetBall()->Predict(1000))
                .GetLength();  // mental image from when the anim began
        if (unexpectedDistance > 0.5f)
          directionChangedUnexpectedly = true;
      }
      // todo: this is the temp workaround version
      // if (onlyWhenDirectionChangedUnexpectedly) directionChangedUnexpectedly = true;

      if (Verbose())
        if (players[i]->GetCurrentFunctionType() == e_FunctionType_Deflect) {
          printf("onlyWhenDirectionChangedUnexpectedly: %i, directionChangedUnexpectedly: %i\n",
                 onlyWhenDirectionChangedUnexpectedly, directionChangedUnexpectedly);
        }

      if (collisionAnim && !players[i]->HasUniquePossession() &&
          (onlyWhenDirectionChangedUnexpectedly == directionChangedUnexpectedly)) {
        float boundingBoxSizeOffset =
            -0.1f;  // fake a big AABB for more blocking fun, or a small one for less bouncy bounce
        if (!players[i]->HasPossession())
          boundingBoxSizeOffset += 0.03f;
        else
          boundingBoxSizeOffset -= 0.03f;

        if (players[i]->GetCurrentFunctionType() == e_FunctionType_Sliding ||
            players[i]->GetCurrentFunctionType() == e_FunctionType_Interfere) {
          boundingBoxSizeOffset += 0.1f;
        }
        if (players[i]->GetCurrentFunctionType() == e_FunctionType_Deflect) {
          boundingBoxSizeOffset += 0.2f;
        }

        if (((players[i]->GetPosition() + Vector3(0, 0, 0.8f)) - ball->Predict(0)).GetLength() <
            2.5f) {  // premature optimization is the root of all evil :D
          players[i]->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, objectList);

          std::list<boost::intrusive_ptr<Geometry>>::iterator objIter = objectList.begin();
          while (objIter != objectList.end()) {
            AABB objAABB = (*objIter)->GetAABB();
            float ballRadius = 0.11f + boundingBoxSizeOffset;
            if (objAABB.Intersects(ball->Predict(0), ballRadius)) {
              if (Verbose())
                printf("HIT: %s\n", (*objIter)->GetName().c_str());

              if (players[i] == players[i]->GetTeam()->GetDesignatedTeamPossessionPlayer() &&
                  GetLastTouchBias(200) < 0.01f) {  // todo: use reaction time stat

                players[i]->TriggerControlledBallCollision();

              } else {
                // todonow: average bouncevec and bias together per hit
                float movementBias = oppLastTouchBias * 0.8f + 0.2f;
                bounceVec += (ball->Predict(0) - (*objIter)->GetDerivedPosition())
                                     .GetNormalized(Vector3(0)) *
                                 movementBias +
                             players[i]->GetMovement() * (1.0f - movementBias);
                bounceCount++;
                players[i]->GetTeam()->SetLastTouchPlayer(players[i], e_TouchType_Accidental);
                if (players[i]->GetCurrentFunctionType() == e_FunctionType_Sliding)
                  tackleBallExcitement = std::max(tackleBallExcitement, 0.35f);
                else if (players[i]->GetCurrentFunctionType() == e_FunctionType_Interfere)
                  tackleBallExcitement = std::max(tackleBallExcitement, 0.22f);
                Vector3 aabbCenter;
                objAABB.GetCenter(aabbCenter);
                bias += (1.0f - clamp(((ball->Predict(0) - aabbCenter).GetLength() - ballRadius) /
                                          objAABB.GetRadius(),
                                      0.0f, 1.0f)) *
                            0.9f +
                        0.1f;
              }
            }

            objIter++;
          }
        }
      }
    }
  }

  if (bias > 0.0f) {
    bounceVec /= (bounceCount * 1.0f);
    bounceVec.coords[2] *= 0.6f;
    bounceVec.Normalize();
    Vector3 currentMovement = ball->GetMovement();
    Vector3 fullCollisionVec = (bounceVec * 6.0f) +
                               (bounceVec * currentMovement.GetLength() * 0.6f) +
                               (currentMovement * -0.2f);
    bias = clamp(bias, 0.0f, 1.0f);
    bias = bias * 0.5f + 0.5f;
    Vector3 resultVector = fullCollisionVec * bias + currentMovement * (1.0f - bias);
    if (resultVector.GetLength() > currentMovement.GetLength())
      resultVector = resultVector.GetNormalized(0) * currentMovement.GetLength();
    // resultVector = resultVector.GetNormalized(0) * (currentMovement.GetLength() * 0.7f +
    // resultVector.GetLength() * 0.3f); // EXPERIMENT!
    resultVector *= 0.7f;

    ball->Touch(resultVector);
    ball->SetRotation(random(-30, 30), random(-30, 30), random(-30, 30), 0.5f * bias);
    ball->TriggerBallTouchSound(pow(NormalizedClamp(resultVector.GetLength(), 4.0f, 40.0f), 0.7f));

    if (tackleBallExcitement > 0.0f)
      AddExcitementBoost(tackleBallExcitement, 1400);

    lastBodyBallCollisionTime_ms = actualTime_ms;
  }
}

void Match::FollowCamera(Quaternion& orientation, Quaternion& nodeOrientation, Vector3& position,
                         float& FOV, const Vector3& targetPosition, float zoom) {
  orientation.SetAngleAxis(0.4f * pi, Vector3(1, 0, 0));
  nodeOrientation.SetAngleAxis(targetPosition.GetAngle2D() + 1.5 * pi, Vector3(0, 0, 1));
  position = targetPosition -
             targetPosition.Get2D().GetNormalized(Vector3(0, -1, 0)) * 10 * (1.0f / zoom) +
             Vector3(0, 0, 3);
  FOV = 60.0f;
}

void Match::SetReplayCamera(int camType, const Vector3& target, float modifierValue) {
  switch (camType) {
    // default wide view
    case 0: {
      float zoom = 1.0f + modifierValue * 0.5f;
      cameraFOV = 30 * zoom;
      cameraNodePosition = Vector3(target.coords[0], target.coords[1] - 50.0f, 20.0f);
      cameraOrientation.SetAngleAxis(0.37f * pi, Vector3(1, 0, 0));
      cameraNodeOrientation = QUATERNION_IDENTITY;
      cameraNearCap = 0.5f;
      cameraFarCap = 250.0f;
    } break;

    // behind goal
    case 1: {
      signed int side = -1;
      if (target.coords[0] > 0)
        side = 1;
      float zoom = 1.0f + modifierValue * 0.5f;
      cameraNodePosition = Vector3(70 * side, -30, 20);
      float targetDist = clamp((cameraNodePosition - target).GetLength() / 100.0f, 0.2f, 1.0f);
      cameraFOV = (56 - targetDist * 50) * zoom;
      cameraOrientation.SetAngleAxis((0.3f + targetDist * 0.15f) * pi, Vector3(1, 0, 0));
      cameraNodeOrientation.SetAngleAxis((target - cameraNodePosition).GetAngle2D() + 1.5f * pi,
                                         Vector3(0, 0, 1));
      cameraNearCap = 0.5f;
      cameraFarCap = 250.0;
    } break;

    // close, rotateable
    case 2: {
      radian rot = modifierValue * pi;
      cameraNodePosition = target + Vector3(sin(rot), cos(rot), 0.18f) * 10;
      // Stay on the pitch side of the advertising boards (2026.21.10).
      cameraNodePosition.coords[0] = clamp(cameraNodePosition.coords[0], -pitchHalfW - 3.f, pitchHalfW + 3.f);
      cameraNodePosition.coords[1] = clamp(cameraNodePosition.coords[1], -pitchHalfH - 3.f, pitchHalfH + 3.f);
      cameraFOV = 30;
      cameraOrientation.SetAngleAxis(0.45f * pi, Vector3(1, 0, 0));
      cameraNodeOrientation.SetAngleAxis((target - cameraNodePosition).GetAngle2D() + 1.5f * pi,
                                         Vector3(0, 0, 1));
      cameraNearCap = 1.0;
      cameraFarCap = 250.0;
    } break;

    // birds-eye
    case 3: {
      cameraNodePosition = target + Vector3(0, 0, 40 + modifierValue * 20);
      cameraFOV = 30;
      cameraOrientation = QUATERNION_IDENTITY;
      cameraNodeOrientation = QUATERNION_IDENTITY;
      cameraNearCap = 0.5f;
      cameraFarCap = 100.0;
    } break;

    // 2027.52 offside replay: from the main stand, square to the pitch. It follows the ball
    // through the run and settles on the defenders' line for the pass, so that line runs
    // straight up the screen on the freeze frame; then a slow push-in.
    // modifierValue: 0..1 replay progress, 1..2 freeze frame.
    case 4: {
      const float p = clamp(modifierValue, 0.f, 1.f), f = clamp(modifierValue - 1.f, 0.f, 1.f);
      const float k = p * p * (3.f - 2.f * p);
      const auto call = ufg::offside::Current();
      const float lx = call.lineX, ay = call.attackerY;
      const float camX = target.coords[0] * (1.f - k) + lx * k;
      const float focusY = target.coords[1] * (1.f - k) + ay * .55f * k;
      const Vector3 eye(camX, -pitchHalfH - 11.f + 3.f * f, 15.f - 2.f * f);
      const Vector3 focus(camX, focusY, .6f), delta = focus - eye;
      const float horizontal =
          std::sqrt(delta.coords[0] * delta.coords[0] + delta.coords[1] * delta.coords[1]);
      // About 30 m of pitch across the frame at the depth of the play.
      const float fov = 2.f * std::atan(15.f / std::max(20.f, horizontal)) * 57.29578f;
      cameraFOV = clamp(fov * (1.f - .12f * f), 16.f, 40.f);
      cameraNodePosition = eye;
      cameraOrientation.SetAngleAxis(std::atan2(horizontal, eye.coords[2] - focus.coords[2]),
                                     Vector3(1, 0, 0));
      cameraNodeOrientation.SetAngleAxis(delta.GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
      cameraNearCap = 0.5f;
      cameraFarCap = 250.0f;
    } break;

    default:
      break;
  }
}

int Match::GetReplaySize_ms() {
  return replaySize_ms;
}

int Match::GetReplayCamCount() {
  return 4;
}

void Match::ProcessReplayMessages() {
  replayState.Lock();
  if (replayState->dirty) {
    // printf("dirty replay state\n");
    ApplyReplayFrame(replayState->viewTime_ms);
    Vector3 replayTarget = GetBall()->GetBallGeom()->GetDerivedPosition();
#ifdef __ANDROID__
    replayTarget.coords[0]=clamp(replayTarget.coords[0],-pitchHalfW,pitchHalfW);
    replayTarget.coords[1]=clamp(replayTarget.coords[1],-pitchHalfH,pitchHalfH);
    replayTarget.coords[2]=clamp(replayTarget.coords[2],0.f,2.5f);
#endif
    SetReplayCamera(replayState->cam, replayTarget, replayState->modifierValue);
    // Replay owns its visible camera while simulation is paused. Apply in this
    // render Put, not through the following simulation camera snapshot.
    camera->SetRotation(cameraOrientation,false);cameraNode->SetPosition(cameraNodePosition,false);
    cameraNode->SetRotation(cameraNodeOrientation,false);
#ifdef __ANDROID__
    camera->SetFOV(ufg::MobileCameraFOV(cameraFOV));  // 2027.30: life-size players
#else
    camera->SetFOV(cameraFOV);
#endif
    camera->SetCapping(cameraNearCap,cameraFarCap);
    replayState->dirty = false;
  }
  replayState.Unlock();
}

void Match::ApplyTrainingFormation(bool spawnProps) {
#ifdef __ANDROID__
  const auto tMode = ufg::training::GetMode();
  if (tMode == ufg::training::Mode::None) return;

  std::vector<Player*> homePlayers, awayPlayers;
  GetActiveTeamPlayers(0, homePlayers);
  GetActiveTeamPlayers(1, awayPlayers);

  const float toward = (GetTeam(0)->GetSide() < 0) ? 1.f : -1.f;
  const float goalX = pitchHalfW * toward;
  const Vector3 goalLook(goalX, 0.f, 0.f);
  auto parkOffPitch = [&](Player* pl, int idx) {
    if (!pl) return;
    pl->ResetPosition(Vector3(-2.f + (idx % 6) * 2.f, -52.f - (idx / 6) * 2.f, 0.f),
                      Vector3(0.f, 0.f, 0.f));
  };

  if (tMode == ufg::training::Mode::Passing) {
    const auto& markers = ufg::training::GetPassingSchoolMarkers();
    ball->SetPosition(Vector3(2.f, 0.f, 0.11f));
    int mIdx = 0;
    for (size_t i = 0; i < homePlayers.size(); ++i) {
      Player* pl = homePlayers[i];
      if (pl->GetFormationEntry().role == e_PlayerRole_GK) continue;
      if (mIdx < (int)markers.size()) {
        pl->ResetPosition(Vector3(markers[mIdx].x, markers[mIdx].y, 0.f), Vector3(2.f, 0.f, 0.f));
        mIdx++;
      } else {
        parkOffPitch(pl, (int)i);
      }
    }
    for (size_t i = 0; i < awayPlayers.size(); ++i) parkOffPitch(awayPlayers[i], (int)i + 12);
    static bool discsSpawned = false;
    (void)discsSpawned;
    if (spawnProps) {
    ObjectLoader loader;
    for (size_t i = 0; i < markers.size(); ++i) {
      boost::intrusive_ptr<Node> discNode =
          loader.LoadObject(GetScene3D(), "media/objects/training/disc.object");
      if (discNode) {
        discNode->SetPosition(Vector3(markers[i].x, markers[i].y, 0.f));
        GetDynamicNode()->AddNode(discNode);
      }
    }
    }
  } else if (tMode == ufg::training::Mode::Dribbling) {
    ball->SetPosition(Vector3(4.f, 0.f, 0.11f));
    bool placed = false;
    for (size_t i = 0; i < homePlayers.size(); ++i) {
      Player* pl = homePlayers[i];
      if (!placed && pl->GetFormationEntry().role != e_PlayerRole_GK) {
        pl->ResetPosition(Vector3(2.5f, 0.f, 0.f), goalLook);
        placed = true;
      } else {
        parkOffPitch(pl, (int)i);
      }
    }
    for (size_t i = 0; i < awayPlayers.size(); ++i) parkOffPitch(awayPlayers[i], (int)i + 12);
    const auto& cones = ufg::training::GetDribbleCones();
    if (spawnProps) {
    ObjectLoader loader;
    for (size_t i = 0; i < cones.size(); ++i) {
      boost::intrusive_ptr<Node> coneNode =
          loader.LoadObject(GetScene3D(), "media/objects/training/cone.object");
      if (coneNode) {
        coneNode->SetPosition(Vector3(cones[i].x, cones[i].y, 0.f));
        GetDynamicNode()->AddNode(coneNode);
      }
    }
    }
  } else if (tMode == ufg::training::Mode::Shooting) {
    ball->SetPosition(Vector3(goalX - toward * 21.f, 0.f, 0.11f));
    bool placed = false;
    for (size_t i = 0; i < homePlayers.size(); ++i) {
      Player* pl = homePlayers[i];
      if (!placed && pl->GetFormationEntry().role != e_PlayerRole_GK) {
        pl->ResetPosition(Vector3(goalX - toward * 22.5f, 0.f, 0.f), goalLook);
        placed = true;
      } else {
        parkOffPitch(pl, (int)i);
      }
    }
    for (size_t i = 0; i < awayPlayers.size(); ++i) {
      Player* pl = awayPlayers[i];
      if (pl->GetFormationEntry().role == e_PlayerRole_GK)
        pl->ResetPosition(Vector3(goalX - toward * 1.f, 0.f, 0.f), Vector3(goalX - toward * 22.f, 0.f, 0.f));
      else
        parkOffPitch(pl, (int)i + 12);
    }
  } else if (tMode == ufg::training::Mode::FreePlay) {
    ball->SetPosition(Vector3(toward * 10.f, 0.f, 0.11f));
    for (size_t i = 0; i < awayPlayers.size(); ++i) {
      Player* pl = awayPlayers[i];
      if (pl->GetFormationEntry().role == e_PlayerRole_GK)
        pl->ResetPosition(Vector3(goalX - toward * 1.f, 0.f, 0.f), Vector3(0.f, 0.f, 0.f));
      else
        parkOffPitch(pl, (int)i + 12);
    }
  } else if (tMode == ufg::training::Mode::Penalty) {
    ball->SetPosition(Vector3(goalX - toward * 11.f, 0.f, 0.11f));
  } else if (tMode == ufg::training::Mode::FreeKick) {
    ball->SetPosition(Vector3(goalX - toward * 22.f, 0.f, 0.11f));
  }
#endif
}

void Match::PrepareGoalNetting() {
  // collect vertices into nettingMeshes[0..1]
  std::vector<MaterializedTriangleMesh>& triangleMesh =
      boost::static_pointer_cast<Geometry>(goalsNode->GetObject("goals"))
          ->GetGeometryData()
          ->GetResource()
          ->GetTriangleMeshesRef();

  for (unsigned int m = 0; m < triangleMesh.size(); m++) {
    for (int i = 0; i < triangleMesh.at(m).verticesDataSize / GetTriangleMeshElementCount();
         i += 3) {
      int goalID = -1;
      if (triangleMesh.at(m).vertices[i + 0] < -pitchHalfW - 0.06f)
        goalID = 0;  // don't catch woodwork, only netting.. DIRTY HAXX
      if (triangleMesh.at(m).vertices[i + 0] > pitchHalfW + 0.06f)
        goalID = 1;
      if (goalID >= 0) {
        nettingMeshesSrc[goalID].push_back(Vector3(triangleMesh.at(m).vertices[i + 0],
                                                   triangleMesh.at(m).vertices[i + 1],
                                                   triangleMesh.at(m).vertices[i + 2]));
        nettingMeshes[goalID].push_back(&(triangleMesh.at(m).vertices[i]));
      }
    }
  }
}

void Match::UpdateGoalNetting(bool ballTouchesNet) {
  nettingHasChanged = false;
  int sideID = (ball->GetBallGeom()->GetPosition().coords[0] < 0) ? 0 : 1;
  if (ballTouchesNet) {
    // 2027.57: the ball pushes the cord it lies in, and only that: every wall of the net gives way
    // outwards by as much as the ball stands in it, soft around the ball, nothing at the posts.
    // (The whole net used to be pulled to the ball; with the ball still inside it tore into holes.)
    const Vector3 at = ball->GetBallGeom()->GetPosition();
    constexpr float radius = .14f, reach = 1.15f;
    const float side = at.coords[0] < 0.f ? -1.f : 1.f, wing = at.coords[1] < 0.f ? -1.f : 1.f;
    const float rear = std::max(0.f, std::fabs(at.coords[0]) + radius - (pitchHalfW + goalDepth)),
                flank = std::max(0.f, std::fabs(at.coords[1]) + radius - goalHalfWidth),
                roof = std::max(0.f, at.coords[2] + radius - goalHeight);
    const auto near = [](float a, float b) {
      const float k = clamp(1.f - std::sqrt(a * a + b * b) / reach, 0.f, 1.f);
      return k * k * (3.f - 2.f * k);
    };
    for (unsigned int i = 0; i < nettingMeshes[sideID].size(); i++) {
      const Vector3& vertex = nettingMeshesSrc[sideID][i];
      float* v = nettingMeshes[sideID][i];
      const float dx = vertex.coords[0] - at.coords[0], dy = vertex.coords[1] - at.coords[1],
                  dz = vertex.coords[2] - at.coords[2];
      const float depth = std::fabs(vertex.coords[0]) - pitchHalfW;
      const float loose = clamp(depth * 2.f, 0.f, 1.f);  // stuck to the woodwork
      const auto wall = [](float distance) { return clamp(1.f - distance / .5f, 0.f, 1.f); };
      v[0] = vertex.coords[0] +
             side * rear * loose * near(dy, dz) * wall(std::fabs(depth - goalDepth));
      v[1] = vertex.coords[1] + wing * flank * loose * near(dx, dz) *
                                    wall(std::fabs(vertex.coords[1] * wing - goalHalfWidth));
      v[2] = vertex.coords[2] +
             roof * loose * near(dx, dy) * wall(std::fabs(vertex.coords[2] - goalHeight));
    }
    resetNetting = true;  // make sure to reset next time
    nettingHasChanged = true;

  } else if (resetNetting) {  // Smooth damped elastic release instead of 1-frame snap
    bool anyMoving = false;
    for (int s = 0; s < 2; s++) {
      for (unsigned int i = 0; i < nettingMeshes[s].size(); i++) {
        float* v = static_cast<float*>(nettingMeshes[s][i]);
        const Vector3& src = nettingMeshesSrc[s][i];
        const float dx = v[0] - src.coords[0];
        const float dy = v[1] - src.coords[1];
        const float dz = v[2] - src.coords[2];
        const float dist2 = dx * dx + dy * dy + dz * dz;
        if (dist2 > 0.00002f) {
          v[0] = src.coords[0] + dx * 0.84f;
          v[1] = src.coords[1] + dy * 0.84f;
          v[2] = src.coords[2] + dz * 0.84f;
          anyMoving = true;
        } else {
          v[0] = src.coords[0];
          v[1] = src.coords[1];
          v[2] = src.coords[2];
        }
      }
    }
    resetNetting = anyMoving;
    nettingHasChanged = true;
  }
}

void Match::UploadGoalNetting() {
  if (nettingHasChanged) {
    boost::static_pointer_cast<Geometry>(goalsNode->GetObject("goals"))
        ->OnUpdateGeometryData(false);
  }
}

/*
void Match::AddMissingAnim(const MissingAnim &someAnim) {
  bool found = false;
  for (unsigned int i = 0; i < missingAnims.size(); i++) {
    if (someAnim == missingAnims.at(i)) {
      missingAnims.at(i).angleDifference = (missingAnims.at(i).angleDifference *
missingAnims.at(i).timesMissed + someAnim.angleDifference) / (missingAnims.at(i).timesMissed
+ 1.0f); missingAnims.at(i).timesMissed++; found = true; break;
    }
  }
  if (!found) {
    missingAnims.push_back(someAnim);
  }
}
*/

// UFG_CAREER_CAMERA_BEGIN
// Footballer career: a steady third-person camera behind the player (2027.39, careercamera.hpp;
// the 2027.19 version rose, pulled back and swung towards a distant ball - "it flies").
// The joystick is rotated to match.
void Match::CareerChaseCamera() {
  const unsigned long now = actualTime_ms;
  const float dt = chaseInit && chasePrevious_ms && now > chasePrevious_ms
                       ? std::min(.1f, (now - chasePrevious_ms) * .001f)
                       : 0.f;
  chasePrevious_ms = now;
  if (!chaseInit) careerCamera = ufg::CareerCameraState();
  chaseInit = true;
  const float side = float(teams[careerFocusTeam]->GetSide());
  const Vector3 attack(-side, 0, 0);
  const Vector3 position = careerFocus->GetPosition();
  const Vector3 ballPosition = ball->Predict(0);
  const auto frame = ufg::CareerCameraStep(careerCamera, position.coords[0], position.coords[1],
                                           ballPosition.coords[0], ballPosition.coords[1], -side,
                                           dt, pitchHalfW, pitchHalfH);
  const Vector3 eye(frame.eye[0], frame.eye[1], frame.eye[2]);
  const Vector3 focus(frame.focus[0], frame.focus[1], frame.focus[2]);
  const Vector3 d = focus - eye;
  cameraOrientation.SetAngleAxis(std::atan2(d.Get2D().GetLength(), eye.coords[2] - focus.coords[2]),
                                 Vector3(1, 0, 0));
  cameraNodeOrientation.SetAngleAxis(d.GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
  cameraNodePosition = eye;
  cameraFOV = frame.fov;
  cameraNearCap = .5f;
  cameraFarCap = 220.f;
  // The joystick follows the camera as it is on screen (smoothed with it), so "up" is always
  // "away from the camera".
  const Vector3 look = d.Get2D().GetNormalized(attack);
  ufg::TouchInputYaw() = ufg::ChaseInputYaw(look.coords[0], look.coords[1]);
}
void Match::ApplyCoachInstruction(int call) {
  const int side = careerCoachTeam >= 0 ? careerCoachTeam : ufg::CoachTeam().load();
  if (side < 0 || side > 1 || call < 0 || call > 2)
    return;
  static const float level[3] = {.25f, .5f, .8f};
  auto& tactics = matchData->GetTeamData(side)->GetTacticsWritable().userProperties;
  tactics.Set("counter_attack", level[call]);
  tactics.Set("dribble_offensiveness", level[call]);
  tactics.Set("position_offense_depth_factor", level[call]);
  tactics.Set("position_defense_depth_factor", level[2 - call]);
  tactics.Set("team_pressure", level[call]);
  // 2027.6: the call also moves the whole block - defend sits deep and narrow, attack pushes
  // the full-backs up and presses high.
  static const float attackWidth[3] = {.80f, .90f, 1.0f}, defendWidth[3] = {.66f, .74f, .80f};
  tactics.Set("position_offense_width_factor", attackWidth[call]);
  tactics.Set("position_defense_width_factor", defendWidth[call]);
  teams[side]->GetController()->UpdateTactics();
}
void Match::TakeCoachOrders() {
  auto& orders = ufg::Orders();
  std::lock_guard<std::mutex> lock(orders.mutex);
  orders.pending = false;
  for (int t = 0; t < 2; t++) {
    auto& tactics = matchData->GetTeamData(t)->GetTacticsWritable().userProperties;
    for (const auto& kv : orders.tactics[t])
      tactics.Set(kv.first.c_str(), kv.second);
    teams[t]->GetController()->UpdateTactics();
  }
}
Match::CareerLine Match::GetCareerLine() const {
  CareerLine line;
  if (!careerFocus)
    return line;
  const int id = careerFocus->GetID();
  const auto& c = matchData->GetCounters();
  auto count = [](const std::map<int, int>& m, int key) {
    auto i = m.find(key);
    return i == m.end() ? 0 : i->second;
  };
  line.present = true;
  line.side = careerFocusTeam;
  line.goals = count(mobileScorerGoals, id);
  line.assists = count(mobileAssists, id);
  line.shots = ufg::MatchCounters::Count(c.shotsBy, id);
  line.passes = ufg::MatchCounters::Count(c.passesBy, id);
  line.completed = ufg::MatchCounters::Count(c.completedBy, id);
  line.touches = ufg::MatchCounters::Count(c.touchesBy, id);
  line.played = true;
  return line;
}
// UFG_CAREER_CAMERA_END

// 2027.57 --- the celebration of a goal: its lens and its five men for the drawn moment ---------------
void Match::PutGoalLens(unsigned long putTime_ms) {
  ufg::film::Lens lens;
  int shot = 0;
  if (!fetchedbuf_mobileGoalScene.ready ||
      !ufg::GoalLensAt(fetchedbuf_mobileGoalScene, goalReels[fetchedbuf_mobileGoalScene.joy], putTime_ms, lens, shot))
    return;
  const Vector3 delta = lens.focus - lens.eye;
  fetchedbuf_cameraOrientation.SetAngleAxis(
      std::atan2(delta.Get2D().GetLength(), lens.eye.coords[2] - lens.focus.coords[2]), Vector3(1, 0, 0));
  fetchedbuf_cameraNodeOrientation.SetAngleAxis(delta.GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
  fetchedbuf_cameraNodePosition = lens.eye;
  fetchedbuf_cameraFOV = lens.fov;
  fetchedbuf_cameraNearCap = .3f;
  fetchedbuf_cameraFarCap = 220.f;
}
void Match::PutGoalScene(unsigned long putTime_ms) {
  const auto& scene = fetchedbuf_mobileGoalScene;
  const auto& reel = goalReels[scene.joy];
  ufg::film::Lens lens;
  int shot = 0;
  if (!scene.ready || !ufg::GoalLensAt(scene, reel, putTime_ms, lens, shot))
    return;
  std::vector<PlayerBase*> everyone;
  std::vector<Player*> men;
  GetActiveTeamPlayers(0, men);
  GetActiveTeamPlayers(1, men);
  GetOfficialPlayers(everyone);
  everyone.insert(everyone.end(), men.begin(), men.end());
  for (auto* p : everyone)
    p->HideMobileBody();
  for (int i = 0; i < ufg::GoalActorCount; i++) {
    Player* p = scene.ids[i] >= 0 ? GetPlayer(scene.ids[i]) : nullptr;
    ufg::film::Pose pose;
    if (p && p->IsActive() && reel.Body(reel.motion.Find("man" + std::to_string(i)), lens.scene, pose))
      p->PutFilmPose(pose, scene.landing, scene.Yaw());
  }
}

// UFG_TRAILER_DIRECTOR
// 2027.57 --- the way of a sent-off player -------------------------------------------------------
bool Match::CanShowSentOff() {
#ifdef __ANDROID__
  if (trailer.active || ufg::training::IsTrainingActive() || ufg::room::Active())
    return false;
  if (!sentOffMotion.Loaded() && !sentOffMotion.Load("media/film/sent_off.ufm"))
    return false;
  return sentOffMotion.Find("anger") && sentOffMotion.Find("walk");
#else
  return false;
#endif
}
bool Match::SentOffSkipped() const {
  return sentOff.active && sentOff.skip >= 0;
}
void Match::SkipSentOff() {
  sentOffSkip.store(true);
}
Player* Match::GetSentOffPlayer() {
  return sentOff.active ? GetPlayer(sentOff.playerID) : nullptr;
}
void Match::UpdateSentOff() {
#ifdef __ANDROID__
  const ufg::CardSequence* cards = referee ? &referee->GetCardSequence() : nullptr;
  const bool leaving = cards && cards->phase == ufg::CardPhase::Leaving;
  if (!sentOff.active && leaving) {
    Player* man = GetPlayer(cards->offenderID);
    const Vector3 at = man->GetPosition();
    Vector3 toReferee = man->GetDirectionVec();
    if (officials && officials->GetReferee())
      toReferee = (officials->GetReferee()->GetPosition() - at).Get2D().GetNormalized(toReferee);
    sentOff.Start(cards->offenderID, cards->leavingAt_ms, at, toReferee, pitchHalfW, pitchHalfH);
    sentOffSkip.store(false);
    refereeShot = 0.f;
    ufg::SoftCut(ufg::sentoff::CutIn, ufg::sentoff::CutIn);
  }
  if (!sentOff.active)
    return;
  const int ms = int(actualTime_ms - sentOff.start_ms);
  if (leaving) {
    sentOff.dark_ms = cards->leavingAt_ms + cards->walkOff_ms;
    if (sentOffSkip.load() && sentOff.skip < 0 && ms > ufg::sentoff::SkipAfter &&
        sentOff.dark_ms > actualTime_ms + ufg::sentoff::SkipClose + 200) {
      sentOff.skip = ms;
      ufg::SoftCut(ufg::sentoff::SkipClose, ufg::sentoff::SkipClose, ufg::sentoff::DarkHold);
    } else if (sentOff.skip < 0 && actualTime_ms + ufg::sentoff::CloseTime == sentOff.dark_ms) {
      ufg::SoftCut(ufg::sentoff::CloseTime, ufg::sentoff::CloseTime, ufg::sentoff::DarkHold);
    }
  } else {
    sentOff.active = false;
  }
#endif
}
bool Match::SentOffCamera() {
#ifdef __ANDROID__
  const int ms = sentOff.active ? int(actualTime_ms - sentOff.start_ms) : 0;
  if (!sentOff.active || ms < ufg::sentoff::CutIn)
    return false;
  Player* man = GetPlayer(sentOff.playerID);
  const float height = man && man->GetPlayerData() ? man->GetPlayerData()->GetHeight() : 1.8f;
  const auto lens = sentOff.LensAt(sentOffMotion, ms, height);
  const Vector3 delta = lens.focus - lens.eye;
  cameraOrientation.SetAngleAxis(
      std::atan2(std::hypot(delta.coords[0], delta.coords[1]), lens.eye.coords[2] - lens.focus.coords[2]),
      Vector3(1, 0, 0));
  cameraNodeOrientation.SetAngleAxis(delta.GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
  cameraNodePosition = lens.eye;
  cameraFOV = lens.fov;
  cameraNearCap = .2f;
  cameraFarCap = 260.f;
  return true;
#else
  return false;
#endif
}
void Match::PutSentOff(unsigned long putTime_ms) {
#ifdef __ANDROID__
  if (!sentOff.active || putTime_ms < sentOff.start_ms + ufg::sentoff::CutIn)
    return;
  const int ms = int(putTime_ms - sentOff.start_ms), shot = sentOff.Shot(ms);
  Player* man = GetPlayer(sentOff.playerID);
  const auto* track = sentOffMotion.Find(sentOff.TrackName(shot));
  ufg::film::Pose pose;
  if (!man || !man->IsActive() || !track || !ufg::film::Motion::Sample(*track, sentOff.TrackTime(shot, ms), pose))
    return;
  man->PutFilmPose(pose, sentOff.Origin(sentOffMotion, shot), sentOff.yaw[shot]);
  // Nobody stands between the lens and him, or walks through him.
  const Vector3 eye = fetchedbuf_cameraNodePosition.Get2D();
  const Vector3 at = sentOff.Steady(sentOffMotion, shot, ms, .1f);
  const Vector3 line = at - eye;
  std::vector<PlayerBase*> others;
  std::vector<Player*> men;
  GetActiveTeamPlayers(0, men);
  GetActiveTeamPlayers(1, men);
  GetOfficialPlayers(others);
  others.insert(others.end(), men.begin(), men.end());
  for (auto* p : others) {
    if (p == man)
      continue;
    const Vector3 from = p->GetPosition().Get2D() - eye;
    const float k = std::clamp(from.GetDotProduct(line) / std::max(.01f, line.GetDotProduct(line)), 0.f, 1.f);
    if ((from - line * k).GetLength() < (k < .98f ? 1.0f : .8f))
      p->HideMobileBody();
  }
#else
  (void)putTime_ms;
#endif
}
#include "mobiletrailer_director.inc"
